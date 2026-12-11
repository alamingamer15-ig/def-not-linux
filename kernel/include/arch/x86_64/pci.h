#ifndef DNL_X86_64_PCI_H
#define DNL_X86_64_PCI_H

#include <stdint.h>

#define DNL_PCI_MAX_DEVICES 256u
#define DNL_PCI_BAR_COUNT 6u

typedef struct {
    uint8_t bus;
    uint8_t device;
    uint8_t function;
    uint8_t header_type;
    uint16_t vendor_id;
    uint16_t device_id;
    uint8_t revision_id;
    uint8_t programming_interface;
    uint8_t subclass;
    uint8_t class_code;
    uint8_t interrupt_line;
    uint8_t interrupt_pin;
    uint32_t bars[DNL_PCI_BAR_COUNT];
} dnl_pci_device_t;

/* Legacy PCI configuration mechanism #1 (CF8/CFC), x86_64 only. */
int dnl_pci_config_read8(uint8_t bus, uint8_t device, uint8_t function,
                         uint8_t offset, uint8_t *value);
int dnl_pci_config_read16(uint8_t bus, uint8_t device, uint8_t function,
                          uint8_t offset, uint16_t *value);
int dnl_pci_config_read32(uint8_t bus, uint8_t device, uint8_t function,
                          uint8_t offset, uint32_t *value);
int dnl_pci_config_write16(uint8_t bus, uint8_t device, uint8_t function,
                           uint8_t offset, uint16_t value);
int dnl_pci_config_write32(uint8_t bus, uint8_t device, uint8_t function,
                           uint8_t offset, uint32_t value);

/* Scans all buses without changing BARs, command bits, or bridge routing. */
int dnl_pci_init(void);
uint32_t dnl_pci_device_count(void);
int dnl_pci_device_get(uint32_t index, dnl_pci_device_t *out);

#endif
