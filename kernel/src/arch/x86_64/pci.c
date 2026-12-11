#include "arch/x86_64/pci.h"
#include "sync/spinlock.h"

#define PCI_CONFIG_ADDRESS 0x0cf8u
#define PCI_CONFIG_DATA    0x0cfcu
#define PCI_CONFIG_ENABLE  0x80000000u

static dnl_pci_device_t devices[DNL_PCI_MAX_DEVICES];
static uint32_t device_count;
static uint32_t initialized;
static dnl_spinlock_t config_lock = DNL_SPINLOCK_INITIALIZER;

static inline void outl(uint16_t port, uint32_t value) {
    __asm__ volatile("outl %0, %1" : : "a"(value), "Nd"(port));
}

static inline uint32_t inl(uint16_t port) {
    uint32_t value;
    __asm__ volatile("inl %1, %0" : "=a"(value) : "Nd"(port));
    return value;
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
    const uint8_t aligned = (uint8_t)(offset & 0xfcu);
    const uint32_t shift = (uint32_t)(offset & 2u) * 8u;
    uint32_t word = config_read32_unchecked(bus, device, function, aligned);
    word = (word & ~(0xffffu << shift)) | ((uint32_t)value << shift);
    config_write32_unchecked(bus, device, function, aligned, word);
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
