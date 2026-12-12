#include <stdbool.h>

#include <e1000.h>

#include <pci/pci_utils.h>

#include <pman/pman.h>

#include <sys/asm/out.h>
#include <sys/asm/in.h>

#include <mod_defs.h>

void e1000_write_command(e1000_t * e1000, uint16_t address, uint32_t value) {
    if (!e1000->io_bar) {
        *(uint32_t *) (e1000->mem_base + address) = value;
    }
    else {
        outl(e1000->io_base, address);
        outl(e1000->io_base + 4, value);
    }
}

uint32_t e1000_read_command(e1000_t * e1000, uint16_t address) {
    if (!e1000->io_bar) {
        return *(uint32_t *) (e1000->mem_base + address);
    }
    else {
        outl(e1000->io_base, address);
        return inl(e1000->io_base + 4);
    }
}

void detect_eeprom(e1000_t * e1000) {
    uint32_t val = 0;

    e1000_write_command(e1000, REG_EEPROM, 0x1);

    for (int i = 0; i < 1000 && !e1000->eeprom_exists; i++) {
        val = e1000_read_command(e1000, REG_EEPROM);
        if (val & 0x10) {
            e1000->eeprom_exists = true;
        }
        else {
            e1000->eeprom_exists = false;
        }
    }
}

uint32_t eeprom_read(e1000_t * e1000, uint8_t addr) {
    uint16_t data = 0;
    uint32_t tmp = 0;

    if (e1000->eeprom_exists) {
        e1000_write_command(e1000, REG_EEPROM, (1) | ((uint32_t)(addr) << 8));

        while (!((tmp = e1000_read_command(e1000, REG_EEPROM)) & (1 << 4)));
    }
    else {
        e1000_write_command(e1000, REG_EEPROM, (1) | ((uint32_t)(addr) << 2));

        while (!((tmp = e1000_read_command(e1000, REG_EEPROM)) & (1 << 1)));
    }

    data = (uint16_t) ((tmp >> 16) & 0xFFFF);
	return data;
}

bool read_mac_address(e1000_t * e1000) {
    if (e1000->eeprom_exists)
    {
        uint32_t temp;
        temp = eeprom_read(e1000, 0);
        e1000->mac[0] = temp & 0xff;
        e1000->mac[1] = temp >> 8;
        temp = eeprom_read(e1000, 1);
        e1000->mac[2] = temp & 0xff;
        e1000->mac[3] = temp >> 8;
        temp = eeprom_read(e1000, 2);
        e1000->mac[4] = temp & 0xff;
        e1000->mac[5] = temp >> 8;
    }
    else
    {
        uint8_t * mem_base_mac_8 = (uint8_t *) (e1000->mem_base + 0x5400);
        uint32_t * mem_base_mac_32 = (uint32_t *) (e1000->mem_base + 0x5400);
        if (mem_base_mac_32[0] != 0)
        {
            for (int i = 0; i < 6; i++)
            {
                e1000->mac[i] = mem_base_mac_8[i];
            }
        }
        else return false;
    }
    return true;
}

bool e1000_init(e1000_t * e1000, pci_device_t * pci_device) {
    switch (pci_get_bar_type(pci_device, 0)) {
        case PCI_BAR_IO: e1000->io_bar = true; break;

        case PCI_BAR_32: e1000->io_bar = false; break;

        default: return false;
    }

    if (e1000->io_bar) {
        e1000->io_base = pci_get_bar_address_io(pci_device, 0);

        kprintf("Got IO base address: %i", (int) e1000->io_base);
    }
    else {
        intptr_t paddr = (intptr_t) pci_get_bar_address_32(pci_device, 0);

        pman_range_t * range = pman_add_anon_map_paddr(
            pman_kernel_context(),
            paddr,
            NULL,
            PAGE_SIZE,
            PMAN_ANCHOR,
            PMAN_WRITE
        );

        e1000->mem_base = range->vaddr;

        pman_range_free(range);

        kprintf("Got memory base address: %p", e1000->mem_base);
    }

    pci_enable_bus_mastering(pci_device);

    kprintf("Detecting EEPROM");
    detect_eeprom(e1000);

    kprintf("Reading MAC address");
    if (!read_mac_address(e1000)) return false;

    kprintf(
        "MAC address: %i:%i:%i:%i:%i:%i",
        e1000->mac[0],
        e1000->mac[1],
        e1000->mac[2],
        e1000->mac[3],
        e1000->mac[4],
        e1000->mac[5]
    );

    kprintf("Resetting device");

    e1000_write_command(e1000, REG_CTRL, e1000_read_command(e1000, REG_CTRL) | (1 << 26));
    while (e1000_read_command(e1000, REG_CTRL) & (1 << 26));
    e1000_write_command(e1000, REG_CTRL, e1000_read_command(e1000, REG_CTRL) | (1 << 26));

    kprintf("Initializing RX ring");
    for (int i = 0; i < E1000_NUM_RX_DESC; i++) {
        /* e1000->rx_descs[i].addr = ; */
    }

    return true;
}

