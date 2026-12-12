#include <stdint.h>
#include <stddef.h>

#include <pci/pci.h>

#include <mod_defs.h>

#include <util/heap/heap.h>

#include <errno.h>

uint64_t pci_device_count;
pci_device_t ** pci_devices;

pci_watcher_t pci_watcher_head, pci_watcher_tail;

static inline void add_pci_device(pci_address_t address) {
    kprintf("Adding pci device at %i:%i.%i", address.bus, address.slot, address.func);
    pci_devices[pci_device_count] = heap_alloc_debug(sizeof(pci_device_t), "x86_pci device");
    pci_device_t * pci_device = pci_devices[pci_device_count];

    pci_device->binder = NULL;

    pci_device->address = address;

    uint16_t class_pair = pci_get_class_pair(address);

    // TODO
    pci_device->device_id       = pci_get_device_id(address);
    pci_device->vendor_id       = pci_get_vendor_id(address);
    pci_device->class           = (class_pair >> 8) & 0xFF;
    pci_device->subclass        = (class_pair >> 0) & 0xFF;
    pci_device->prog_if         = 0;
    pci_device->rev_id          = 0;
    pci_device->bist_id         = 0;
    pci_device->header_type     = pci_get_header_type(address);
    pci_device->latency         = 0;
    pci_device->cache_line_size = 0;

    for (int i = 0; i < 6; i++) pci_device->bar[i] = pci_read_bar(pci_device->address, i);

    pci_device_count++;
    pci_devices = heap_realloc(pci_devices, (pci_device_count + 1) * sizeof(pci_device_t));
}

static inline void pci_bind(pci_watcher_t * watcher, pci_device_t * device) {
    device->binder = watcher;

    watcher->bound_devices[watcher->bound_count] = device;

    watcher->bound_count++;
    watcher->bound_devices = heap_realloc(watcher->bound_devices, (watcher->bound_count + 1) * sizeof(pci_watcher_t));
}

__MOD_EXPORT pci_watcher_t * pci_watch(pci_probe_t * probe, void * private) {
    pci_watcher_t * watcher = heap_alloc_debug(sizeof(pci_watcher_t), "x86_pci pci_watcher");

    watcher->probe = probe;
    watcher->private = private;

    watcher->bound_count = 0;
    watcher->bound_devices = heap_alloc_debug(sizeof(pci_device_t *), "x86_pci bound_devices");

    watcher->next = pci_watcher_head.next;
    watcher->prev = &pci_watcher_head;
    pci_watcher_head.next->prev = watcher;
    pci_watcher_head.next = watcher;

    for (uint64_t i = 0; i < pci_device_count; i++) {
        if (pci_devices[i]->binder == NULL) {
            if (watcher->probe(pci_devices[i], watcher->private) == PCI_BIND) {
                pci_bind(watcher, pci_devices[i]);
            }
        }
    }

    return watcher;
}

__MOD_EXPORT void pci_unwatch(pci_watcher_t * watcher) {
    for (uint64_t i = 0; i < watcher->bound_count; i++) {
        watcher->bound_devices[i]->binder = NULL;
    }

    heap_free(watcher->bound_devices);

    watcher->prev->next = watcher->next;
    watcher->next->prev = watcher->prev;
}

int init(void) {
    pci_device_count = 0;
    pci_devices = heap_alloc_debug(sizeof(pci_device_t), "x86_pci pci_devices");

    pci_watcher_head.next = &pci_watcher_tail;
    pci_watcher_head.prev = NULL;
    pci_watcher_tail.next = NULL;
    pci_watcher_tail.prev = &pci_watcher_head;

    for (uint64_t bus = 0; bus < PCI_BUS_MAX; bus++) {
        for (uint64_t slot = 0; slot < PCI_SLOT_MAX; slot++) {
            pci_address_t base_address = PCI_ADDRESS(bus, slot, 0);

            if (pci_exists(base_address)) {
                uint64_t func_max;

                if (pci_is_multifunction(base_address)) func_max = PCI_FUNC_MAX;
                else func_max = 1;

                for (uint64_t func = 0; func < func_max; func++) {
                    pci_address_t address = PCI_ADDRESS(bus, slot, func);

                    if (pci_exists(address)) {
                        add_pci_device(address);
                    }
                }
            }
        }
    }

    return 0;
}

int free(void) { return 0; }

MODULE_NAME("x86_pci");
MODULE_DEPS_NONE();
