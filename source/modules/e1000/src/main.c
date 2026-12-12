#include <pci/pci.h>

#include <util/heap/heap.h>

#include <e1000.h>

#include <mod_defs.h>

size_t device_count;
e1000_t * devices;

pci_probe_result_t probe(pci_device_t * pci_device, void * private) {
    if (pci_device->vendor_id == 0x8086) {
        if (
            pci_device->device_id == 0x100E ||
            pci_device->device_id == 0x153A ||
            pci_device->device_id == 0x10EA
        ) {
            kprintf(
                "Found device at address %i:%i.%i",
                pci_device->address.bus,
                pci_device->address.slot,
                pci_device->address.func
            );

            kprintf("Header type: %i", (int) pci_device->header_type);

            devices = heap_realloc(devices, ++device_count * sizeof(e1000_t));

            e1000_t * e1000 = &devices[device_count - 1];

            if (e1000_init(e1000, pci_device)) {
                return PCI_BIND;
            }
            else {
                kprintf("Failed to initialize e1000 driver\n");
            }
        }
    }

    return PCI_IGNORE;
}

int init(void) {
    devices = heap_alloc(1);
    device_count = 0;

    pci_watch(&probe, NULL);

    return 0;
}

int free(void) { return 0; }

MODULE_NAME("e1000");
MODULE_DEPS("x86_pci");

