#include "arch/x86_64/pci.h"
#include "sync/spinlock.h"

#define PCI_CONFIG_ADDRESS 0x0cf8u
#define PCI_CONFIG_DATA    0x0cfcu
#define PCI_CONFIG_ENABLE  0x80000000u

static dnl_pci_device_t devices[DNL_PCI_MAX_DEVICES];
static uint32_t device_count;
static uint32_t initialized;
static dnl_spinlock_t config_lock = DNL_SPINLOCK_INITIALIZER;
#define DNL_PCI_MAX_DRIVERS 16u
static dnl_pci_driver_t *drivers[DNL_PCI_MAX_DRIVERS];
static uint32_t driver_count;
static dnl_spinlock_t driver_lock = DNL_SPINLOCK_INITIALIZER;

static inline void outl(uint16_t port, uint32_t value) {
    __asm__ volatile("outl %0, %1" : : "a"(value), "Nd"(port));
}

static inline uint32_t inl(uint16_t port) {
    uint32_t value;
    __asm__ volatile("inl %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static inline void outw(uint16_t port, uint16_t value) {
    __asm__ volatile("outw %0, %1" : : "a"(value), "Nd"(port));
}

static int valid_bdf(uint8_t device, uint8_t function) {
    return device < 32u && function < 8u;
}

static uint32_t config_read32_unchecked(uint8_t bus, uint8_t device,
                                        uint8_t function, uint8_t offset) {
    const uint32_t address = PCI_CONFIG_ENABLE |
        ((uint32_t)bus << 16) | ((uint32_t)device << 11) |
        ((uint32_t)function << 8) | ((uint32_t)offset & 0xfcu);
    outl(PCI_CONFIG_ADDRESS, address);
    return inl(PCI_CONFIG_DATA);
}

static void config_write32_unchecked(uint8_t bus, uint8_t device,
                                     uint8_t function, uint8_t offset,
                                     uint32_t value) {
    const uint32_t address = PCI_CONFIG_ENABLE |
        ((uint32_t)bus << 16) | ((uint32_t)device << 11) |
        ((uint32_t)function << 8) | ((uint32_t)offset & 0xfcu);
    outl(PCI_CONFIG_ADDRESS, address);
    outl(PCI_CONFIG_DATA, value);
}

int dnl_pci_config_read8(uint8_t bus, uint8_t device, uint8_t function,
                         uint8_t offset, uint8_t *value) {
    if (!value || !valid_bdf(device, function)) return -1;
    const uint64_t flags = dnl_spin_lock_irqsave(&config_lock);
    const uint32_t word = config_read32_unchecked(bus, device, function,
                                                   offset);
    dnl_spin_unlock_irqrestore(&config_lock, flags);
    *value = (uint8_t)(word >> ((offset & 3u) * 8u));
    return 0;
}

int dnl_pci_config_read16(uint8_t bus, uint8_t device, uint8_t function,
                          uint8_t offset, uint16_t *value) {
    if (!value || !valid_bdf(device, function) ||
        (offset & 1u) || offset > 254u) return -1;
    const uint64_t flags = dnl_spin_lock_irqsave(&config_lock);
    const uint32_t word = config_read32_unchecked(bus, device, function,
                                                   offset);
    dnl_spin_unlock_irqrestore(&config_lock, flags);
    *value = (uint16_t)(word >> ((offset & 2u) * 8u));
    return 0;
}

int dnl_pci_config_read32(uint8_t bus, uint8_t device, uint8_t function,
                          uint8_t offset, uint32_t *value) {
    if (!value || !valid_bdf(device, function) ||
        (offset & 3u) || offset > 252u) return -1;
    const uint64_t flags = dnl_spin_lock_irqsave(&config_lock);
    *value = config_read32_unchecked(bus, device, function, offset);
    dnl_spin_unlock_irqrestore(&config_lock, flags);
    return 0;
}

int dnl_pci_config_write16(uint8_t bus, uint8_t device, uint8_t function,
                           uint8_t offset, uint16_t value) {
    if (!valid_bdf(device, function) ||
        (offset & 1u) || offset > 254u) return -1;
    const uint64_t flags = dnl_spin_lock_irqsave(&config_lock);
    const uint32_t address = PCI_CONFIG_ENABLE |
        ((uint32_t)bus << 16) | ((uint32_t)device << 11) |
        ((uint32_t)function << 8) | ((uint32_t)offset & 0xfcu);
    outl(PCI_CONFIG_ADDRESS, address);
    /*
     * Use a real 16-bit I/O write. A read/modify/write of the containing
     * dword can accidentally write ones to adjacent write-one-to-clear
     * status bits (notably PCI_STATUS at offset 0x06).
     */
    outw((uint16_t)(PCI_CONFIG_DATA + (offset & 2u)), value);
    dnl_spin_unlock_irqrestore(&config_lock, flags);
    return 0;
}

int dnl_pci_config_write32(uint8_t bus, uint8_t device, uint8_t function,
                           uint8_t offset, uint32_t value) {
    if (!valid_bdf(device, function) || (offset & 3u) || offset > 252u)
        return -1;
    const uint64_t flags = dnl_spin_lock_irqsave(&config_lock);
    config_write32_unchecked(bus, device, function, offset, value);
    dnl_spin_unlock_irqrestore(&config_lock, flags);
    return 0;
}

static int append_device(uint8_t bus, uint8_t device, uint8_t function) {
    if (device_count >= DNL_PCI_MAX_DEVICES) return -1;

    uint32_t id = config_read32_unchecked(bus, device, function, 0x00u);
    if ((uint16_t)id == 0xffffu) return 0;

    uint32_t class_reg = config_read32_unchecked(bus, device, function, 0x08u);
    uint32_t header_reg = config_read32_unchecked(bus, device, function, 0x0cu);
    uint32_t interrupt_reg = config_read32_unchecked(bus, device, function, 0x3cu);

    dnl_pci_device_t *out = &devices[device_count];
    out->bus = bus;
    out->device = device;
    out->function = function;
    out->vendor_id = (uint16_t)id;
    out->device_id = (uint16_t)(id >> 16);
    out->revision_id = (uint8_t)class_reg;
    out->programming_interface = (uint8_t)(class_reg >> 8);
    out->subclass = (uint8_t)(class_reg >> 16);
    out->class_code = (uint8_t)(class_reg >> 24);
    out->header_type = (uint8_t)(header_reg >> 16);
    out->interrupt_line = (uint8_t)interrupt_reg;
    out->interrupt_pin = (uint8_t)(interrupt_reg >> 8);
    out->driver = 0;
    out->driver_data = 0;
    out->binding = 0;

    const uint32_t bar_count = (out->header_type & 0x7fu) == 0u ? 6u :
                               (out->header_type & 0x7fu) == 1u ? 2u : 0u;
    for (uint32_t i = 0; i < DNL_PCI_BAR_COUNT; ++i)
        out->bars[i] = i < bar_count
            ? config_read32_unchecked(bus, device, function,
                                      (uint8_t)(0x10u + i * 4u))
            : 0u;
    ++device_count;
    return 0;
}

int dnl_pci_init(void) {
    if (__atomic_load_n(&initialized, __ATOMIC_ACQUIRE)) return 0;
    device_count = 0;

    for (uint32_t bus = 0; bus < 256u; ++bus) {
        for (uint32_t dev = 0; dev < 32u; ++dev) {
            const uint32_t id = config_read32_unchecked(
                (uint8_t)bus, (uint8_t)dev, 0u, 0x00u);
            if ((uint16_t)id == 0xffffu) continue;
            if (append_device((uint8_t)bus, (uint8_t)dev, 0u) != 0)
                return -1;

            const uint32_t header = config_read32_unchecked(
                (uint8_t)bus, (uint8_t)dev, 0u, 0x0cu);
            if (((header >> 16) & 0x80u) == 0u) continue;
            for (uint32_t fn = 1; fn < 8u; ++fn) {
                if (append_device((uint8_t)bus, (uint8_t)dev,
                                  (uint8_t)fn) != 0)
                    return -1;
            }
        }
    }
    __atomic_store_n(&initialized, 1u, __ATOMIC_RELEASE);
    return 0;
}

uint32_t dnl_pci_device_count(void) {
    return __atomic_load_n(&initialized, __ATOMIC_ACQUIRE)
        ? device_count : 0u;
}

int dnl_pci_device_get(uint32_t index, dnl_pci_device_t *out) {
    if (!out || !__atomic_load_n(&initialized, __ATOMIC_ACQUIRE) ||
        index >= device_count) return -1;
    *out = devices[index];
    return 0;
}


int dnl_pci_bar_decode(const dnl_pci_device_t *device, uint32_t index,
                      dnl_pci_bar_t *out) {
    if (!device || !out || index >= DNL_PCI_BAR_COUNT)
        return -1;

    out->type = DNL_PCI_BAR_NONE;
    out->base = 0;
    out->prefetchable = 0;
    out->valid = 0;

    const uint32_t header_kind = device->header_type & 0x7fu;
    const uint32_t bar_count = header_kind == 0u ? 6u :
                               header_kind == 1u ? 2u : 0u;
    if (index >= bar_count)
        return -1;

    /* A 64-bit BAR consumes the following slot as its upper dword. */
    for (uint32_t i = 0; i < index; ++i) {
        const uint32_t previous = device->bars[i];
        if (!(previous & 1u) && ((previous >> 1) & 3u) == 2u) {
            if (i + 1u == index)
                return -1;
            ++i;
        }
    }

    const uint32_t raw = device->bars[index];
    if (!raw) {
        out->valid = 1;
        return 0;
    }

    if (raw & 1u) {
        out->type = DNL_PCI_BAR_IO;
        out->base = (uint64_t)(raw & ~3u);
        out->valid = 1;
        return 0;
    }

    const uint32_t memory_type = (raw >> 1) & 3u;
    out->prefetchable = (uint8_t)((raw >> 3) & 1u);
    if (memory_type == 3u)
        return -1;

    if (memory_type == 2u) {
        if (index + 1u >= bar_count)
            return -1;
        out->type = DNL_PCI_BAR_MEMORY64;
        out->base = ((uint64_t)device->bars[index + 1u] << 32) |
                    (uint64_t)(raw & ~0x0fu);
    } else {
        out->type = DNL_PCI_BAR_MEMORY32;
        out->base = memory_type == 1u
            ? (uint64_t)(raw & 0x000ffff0u)
            : (uint64_t)(raw & ~0x0fu);
    }

    out->valid = 1;
    return 0;
}

static int pci_id_matches(const dnl_pci_device_t *device,
                          const dnl_pci_device_id_t *id) {
    if (id->vendor != DNL_PCI_ANY_ID && id->vendor != device->vendor_id)
        return 0;
    if (id->device != DNL_PCI_ANY_ID && id->device != device->device_id)
        return 0;
    const uint32_t class_id =
        ((uint32_t)device->class_code << 16) |
        ((uint32_t)device->subclass << 8) |
        (uint32_t)device->programming_interface;
    if (((class_id ^ id->class_code) & id->class_mask) != 0u)
        return 0;
    return 1;
}

static int pci_driver_name_equal(const char *left,
                                  const char *right) {
    if (!left || !right)
        return 0;
    for (uint32_t i = 0; i < 64u; ++i) {
        if (left[i] != right[i])
            return 0;
        if (!left[i])
            return 1;
    }
    return 0;
}

static int pci_driver_name_valid(const char *name) {
    if (!name || !name[0])
        return 0;
    for (uint32_t i = 0; i < 64u; ++i)
        if (!name[i])
            return i != 0u;
    return 0;
}

static int pci_driver_matches(const dnl_pci_driver_t *driver,
                              const dnl_pci_device_t *device) {
    for (uint32_t i = 0; i < driver->id_count; ++i)
        if (pci_id_matches(device, &driver->id_table[i]))
            return 1;
    return 0;
}

int dnl_pci_bind_all(void) {
    if (!__atomic_load_n(&initialized, __ATOMIC_ACQUIRE))
        return 0;

    for (uint32_t n = 0; n < device_count; ++n) {
        dnl_pci_device_t *device = &devices[n];
        uint64_t flags = dnl_spin_lock_irqsave(&driver_lock);
        if (device->driver || device->binding) {
            dnl_spin_unlock_irqrestore(&driver_lock, flags);
            continue;
        }
        device->binding = 1u;
        dnl_spin_unlock_irqrestore(&driver_lock, flags);

        int bound = 0;
        for (uint32_t d = 0; d < driver_count; ++d) {
            dnl_pci_driver_t *driver = drivers[d];
            if (!driver || !pci_driver_matches(driver, device))
                continue;
            if (driver->probe(device) == 0) {
                flags = dnl_spin_lock_irqsave(&driver_lock);
                device->driver = driver;
                device->binding = 0u;
                dnl_spin_unlock_irqrestore(&driver_lock, flags);
                bound = 1;
                break;
            }
        }

        if (!bound) {
            flags = dnl_spin_lock_irqsave(&driver_lock);
            device->binding = 0u;
            dnl_spin_unlock_irqrestore(&driver_lock, flags);
        }
    }
    return 0;
}

int dnl_pci_register_driver(dnl_pci_driver_t *driver) {
    if (!driver || !pci_driver_name_valid(driver->name) ||
        !driver->id_table || !driver->id_count || !driver->probe)
        return -1;

    const uint64_t flags = dnl_spin_lock_irqsave(&driver_lock);
    for (uint32_t i = 0; i < driver_count; ++i) {
        if (drivers[i] == driver ||
            (drivers[i] && pci_driver_name_equal(drivers[i]->name, driver->name))) {
            dnl_spin_unlock_irqrestore(&driver_lock, flags);
            return -1;
        }
    }
    if (driver_count >= DNL_PCI_MAX_DRIVERS) {
        dnl_spin_unlock_irqrestore(&driver_lock, flags);
        return -1;
    }
    drivers[driver_count++] = driver;
    dnl_spin_unlock_irqrestore(&driver_lock, flags);
    return dnl_pci_bind_all();
}

int dnl_pci_unregister_driver(dnl_pci_driver_t *driver) {
    if (!driver)
        return -1;

    uint64_t flags = dnl_spin_lock_irqsave(&driver_lock);
    uint32_t slot = DNL_PCI_MAX_DRIVERS;
    for (uint32_t i = 0; i < driver_count; ++i) {
        if (drivers[i] == driver) {
            slot = i;
            break;
        }
    }
    if (slot == DNL_PCI_MAX_DRIVERS) {
        dnl_spin_unlock_irqrestore(&driver_lock, flags);
        return -1;
    }
    for (uint32_t i = slot; i + 1u < driver_count; ++i)
        drivers[i] = drivers[i + 1u];
    drivers[--driver_count] = 0;
    dnl_spin_unlock_irqrestore(&driver_lock, flags);

    for (uint32_t i = 0; i < device_count; ++i) {
        dnl_pci_device_t *device = &devices[i];
        flags = dnl_spin_lock_irqsave(&driver_lock);
        if (device->driver != driver) {
            dnl_spin_unlock_irqrestore(&driver_lock, flags);
            continue;
        }
        device->binding = 1u;
        dnl_spin_unlock_irqrestore(&driver_lock, flags);

        if (driver->remove)
            driver->remove(device);

        flags = dnl_spin_lock_irqsave(&driver_lock);
        device->driver = 0;
        device->driver_data = 0;
        device->binding = 0u;
        dnl_spin_unlock_irqrestore(&driver_lock, flags);
    }
    return 0;
}
