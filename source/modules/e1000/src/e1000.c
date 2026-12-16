#include <stdbool.h>

#include <e1000.h>

#include <interrupt/interrupt_registry.h>

#include <pci/pci_utils.h>

#include <pman/pman.h>

#include <sys/asm/out.h>
#include <sys/asm/in.h>

#include <sys/interrupt/interrupt_code.h>
#include <sys/pic/pic.h>

#include <mod_defs.h>

void e1000_handle_recieve(e1000_t * e1000);

void e1000_write_command(e1000_t * e1000, uint16_t address, uint32_t value) {
    if (!e1000->io_bar) {
        *(volatile uint32_t *) (e1000->mem_base + address) = value;
    }
    else {
        outl(e1000->io_base, address);
        outl(e1000->io_base + 4, value);
    }
}

uint32_t e1000_read_command(e1000_t * e1000, uint16_t address) {
    if (!e1000->io_bar) {
        return *(volatile uint32_t *) (e1000->mem_base + address);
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

void e1000_alloc_rx_descs(e1000_t * e1000, pci_device_t * pci_device) {
    pman_range_t * rx_range = pman_add_anon_map(
        pman_kernel_context(),
        NULL,
        E1000_NUM_RX_DESC * sizeof(e1000_rx_desc_t),
        PMAN_ANCHOR,
        PMAN_WRITE
    );

    e1000->rx_descs = rx_range->vaddr;

    size_t rx_paddr = rx_range->mappings[0]->source->palloc.paddrs[0];

    for (int i = 0; i < E1000_NUM_RX_DESC; i++) {
        pman_range_t * range = pman_add_anon_map(
            pman_kernel_context(),
            NULL,
            2048,
            PMAN_ANCHOR,
            PMAN_WRITE
        );

        e1000->rx_descs[i].addr = range->mappings[0]->source->palloc.paddrs[0];
        e1000->rx_descs[i].status = 0;

        e1000->rx_vaddrs[i] = range->vaddr;

        pman_range_free(range);
    }

    e1000_write_command(e1000, REG_RXDESCLO, rx_paddr & 0xFFFFFFFF);
    e1000_write_command(e1000, REG_RXDESCHI, rx_paddr >> 32);
    e1000_write_command(e1000, REG_RXDESCLEN, E1000_NUM_RX_DESC * sizeof(e1000_rx_desc_t));
    e1000_write_command(e1000, REG_RXDESCHEAD, 0);
    e1000_write_command(e1000, REG_RXDESCTAIL, E1000_NUM_RX_DESC - 1);
    e1000_write_command(e1000, REG_RCTRL, RCTL_EN | RCTL_BAM | RCTL_BSIZE_2048 | RCTL_SECRC);

    pman_range_free(rx_range);
}

void e1000_alloc_tx_descs(e1000_t * e1000, pci_device_t * pci_device) {
    pman_range_t * tx_range = pman_add_anon_map(
        pman_kernel_context(),
        NULL,
        E1000_NUM_TX_DESC * sizeof(e1000_tx_desc_t),
        PMAN_ANCHOR,
        PMAN_WRITE
    );

    e1000->tx_descs = tx_range->vaddr;

    size_t tx_paddr = tx_range->mappings[0]->source->palloc.paddrs[0];

    for (int i = 0; i < E1000_NUM_TX_DESC; i++) {
        e1000->tx_descs[i].addr = 0;
        e1000->tx_descs[i].status = TSTA_DD;
    }

    e1000_write_command(e1000, REG_TXDESCLO, tx_paddr & 0xFFFFFFFF);
    e1000_write_command(e1000, REG_TXDESCHI, tx_paddr >> 32);
    e1000_write_command(e1000, REG_TXDESCLEN, E1000_NUM_TX_DESC * sizeof(e1000_tx_desc_t));
    e1000_write_command(e1000, REG_TXDESCHEAD, 0);
    e1000_write_command(e1000, REG_TXDESCTAIL, 0);
    e1000_write_command(e1000, REG_TCTRL, TCTL_EN | TCTL_PSP | (0x10 << 4) | (0x40 << 12));

    pman_range_free(tx_range);
}

void int_handler(interrupt_code_t channel, task_state_record_t * tsr, void * interrupt_code) {
    for (size_t i = 0; i < device_count; i++) {
        e1000_write_command(&devices[i], REG_IMASK, 0x1);
        uint32_t icr = e1000_read_command(&devices[i], REG_ICR);

        if (icr & 0x04) {
            kprintf("Need to restart the link");
            // TODO: restart the link
        }
        else if (icr & 0x80) {
            e1000_handle_recieve(&devices[i]);
        }
    }
}

bool e1000_init(e1000_t * e1000, pci_device_t * pci_device) {
    e1000->pci_device = *pci_device;

    e1000->eeprom_exists = false;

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
            128 * 1024,
            PMAN_ANCHOR,
            PMAN_WRITE
        );

        e1000->mem_base = range->vaddr;

        pman_range_free(range);

        kprintf("Got memory base address: %p", e1000->mem_base);
    }

    kprintf("Setting bus mastering and memory space bits");
    pci_set_command(pci_device, pci_get_command(pci_device) | 0b110);

    kprintf("Resetting device");
    e1000_write_command(e1000, REG_CTRL, e1000_read_command(e1000, REG_CTRL) | (1 << 26));
    while (e1000_read_command(e1000, REG_CTRL) & (1 << 26));
    e1000_write_command(e1000, REG_CTRL, e1000_read_command(e1000, REG_CTRL) | (1 << 6));

    kprintf("Detecting EEPROM");
    detect_eeprom(e1000);

    kprintf("Reading MAC address");
    if (!read_mac_address(e1000)) return false;

    e1000_write_command(e1000, REG_RAL, *(uint32_t *) e1000->mac);
    e1000_write_command(e1000, REG_RAH, *(uint16_t *) (e1000->mac + 4) | (1u << 31));

    kprintf(
        "MAC address: %H:%H:%H:%H:%H:%H",
        e1000->mac[0],
        e1000->mac[1],
        e1000->mac[2],
        e1000->mac[3],
        e1000->mac[4],
        e1000->mac[5]
    );

    kprintf("Clearing MTA register");
    for (int i = 0; i < 128; i++) {
        e1000_write_command(e1000, REG_MTA + i * 4, 0);
    }

    kprintf("Allocating RX ring");
    e1000_alloc_rx_descs(e1000, pci_device);

    kprintf("Allocating TX ring");
    e1000_alloc_tx_descs(e1000, pci_device);

    kprintf("Initializing interrupts");
    e1000_read_command(e1000, REG_ICR);
    e1000_write_command(e1000, REG_IMASK, 0xDC);

    interrupt_registry_register((interrupt_code_t) IC_PERIPH0, int_handler);
    interrupt_registry_register((interrupt_code_t) IC_PERIPH1, int_handler);
    interrupt_registry_register((interrupt_code_t) IC_PERIPH2, int_handler);

    return true;
}

void e1000_handle_recieve(e1000_t * e1000) {
    while (e1000->rx_descs[e1000->rx_cur].status & 0x1) {
        char * buf = e1000->rx_vaddrs[e1000->rx_cur];
        e1000_rx_desc_t * desc = &e1000->rx_descs[e1000->rx_cur];

        uint16_t len = desc->length;

        for (uint16_t i = 0; i < len; i++) {
            printf("%c", buf[i]);
        }
        printf("\n");

        desc->status = 0;
        uint16_t old_cur = e1000->rx_cur;
        e1000->rx_cur = (e1000->rx_cur + 1) % E1000_NUM_RX_DESC;
        e1000_write_command(e1000, REG_RXDESCTAIL, old_cur);
    }
}

