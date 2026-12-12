#pragma once

#include <pci/pci.h>

typedef enum {
    PCI_BAR_IO,
    PCI_BAR_32,
    PCI_BAR_64,
    PCI_BAR_OTHER,
} pci_bar_type_t;

static inline pci_bar_type_t pci_get_bar_type(pci_device_t * pci_device, int bar_num) {
    if (pci_device->bar[bar_num] & 1) {
        return PCI_BAR_IO;
    }
    else {
        uint8_t type = (pci_device->bar[bar_num] >> 1) & 0b11;

        switch (type) {
            case 0x0: return PCI_BAR_32;
            case 0x2: return PCI_BAR_64;
            default:  return PCI_BAR_OTHER;
        }
    }
}

static inline uint16_t pci_get_bar_address_io(pci_device_t * pci_device, int bar_num) {
    return pci_read_bar(pci_device->address, bar_num) & ~0x3L;
}

static inline uint32_t pci_get_bar_address_32(pci_device_t * pci_device, int bar_num) {
    return pci_read_bar(pci_device->address, bar_num) & ~0xFL;
}

static inline uint64_t pci_get_bar_address_64(pci_device_t * pci_device, int bar_num) {
    return
        ((uint64_t) pci_read_bar(pci_device->address, bar_num) & ~0xFL) |
        ((uint64_t) pci_read_bar(pci_device->address, bar_num + 1) << 32);
}

static inline uint16_t pci_get_command(pci_device_t * pci_device) {
    return pci_read_word(pci_device->address, 4);
}

static inline void pci_set_command(pci_device_t * pci_device, uint16_t value) {
    pci_write_word(pci_device->address, 4, value);
}

static inline void pci_enable_bus_mastering(pci_device_t * pci_device) {
    pci_set_command(pci_device, pci_get_command(pci_device) | (1 << 2));
}

