#include <stddef.h>

#include <paging/virtual_allocator.h>

#include <util/heap/heap.h>
#include <util/math/div_up.h>
#include <sys/paging/page_size.h>

#include <debug/printf.h>

#include <entry_error.h>

#ifdef VALLOC_DEBUG
#define DEBUG_LOGGER_ENABLED
#endif
#include <debug/debug_logger.h>

DEFINE_KERNEL_PRINTF("valloc");


void valloc_init(valloc_t * valloc) {
    kprintf("valloc_init(%p)", valloc);
    valloc_node_t * node = heap_alloc(sizeof(valloc_node_t));

    node->start_addr = VALLOC_MAX_ADDR;

    for (int i = 0; i < VALLOC_REGION_SIZE / 64; i++) {
        node->page_booked[i] = 0xFFFFFFFFFFFFFFFF;
    }

    node->next = &valloc->tail;
    node->prev = &valloc->head;

    valloc->head.next = node;
    valloc->head.prev = NULL;
    valloc->tail.next = NULL;
    valloc->tail.prev = node;

    valloc_reserve_range(valloc, (void *) 0x0, 0x100000);
}

void valloc_free(valloc_t * valloc) {
    kprintf("valloc_free(%p)", valloc);
    valloc_node_t * node = valloc->head.next;

    while (node != &valloc->tail) {
        valloc_node_t * next = node->next;

        heap_free(node);

        node = next;
    }
}

void * valloc_locate(valloc_t * valloc, size_t size) {
    size_t size_pages = DIV_UP(size, PAGE_SIZE);

    size_t region_count = DIV_UP(size_pages, VALLOC_REGION_SIZE);

    intptr_t vaddr = 0;

    valloc_node_t * node = valloc->head.next;

    size_t found_regions = 0;

    while (node != &valloc->tail) {
        if (node->start_addr > (intptr_t) (vaddr + found_regions * VALLOC_REGION_SIZE * PAGE_SIZE)) {
            found_regions++;

            if (found_regions == region_count) {
                kprintf("valloc_locate(%p, %i) -> %p", valloc, (int) size, vaddr);

                return (void *) vaddr;
            }
        }
        else {
            node = node->next;
            vaddr += (found_regions + 1) * VALLOC_REGION_SIZE * PAGE_SIZE;
            found_regions = 0;
        }
    }

    kprintf("valloc_locate(%p, %i) -> NULL", valloc, (int) size);

    return NULL;
}

void * valloc_alloc(valloc_t * valloc) {
    kprintf("valloc_alloc(%p)", valloc);

    void * vaddr = valloc_locate(valloc, PAGE_SIZE);
    if (vaddr == NULL) return NULL;
    return valloc_reserve(valloc, vaddr);
}

void * valloc_reserve(valloc_t * valloc, void * _vaddr) {
    intptr_t vaddr = (intptr_t) _vaddr;
    intptr_t vaddr_floor = vaddr / (VALLOC_REGION_SIZE * PAGE_SIZE) * (VALLOC_REGION_SIZE * PAGE_SIZE);

    for (
        valloc_node_t * node = valloc->head.next;
        node != &valloc->tail;
        node = node->next
    ) {
        if (node->start_addr > vaddr) { // no node yet
            valloc_node_t * new_node = heap_alloc(sizeof(valloc_node_t));

            new_node->start_addr = vaddr_floor;
            for (int i = 0; i < VALLOC_REGION_SIZE / 64; i++) {
                new_node->page_booked[i] = 0;
            }

            new_node->prev = node->prev;
            new_node->next = node;

            node->prev->next = new_node;
            node->prev = new_node;

            node = new_node;
        }

        if (node->start_addr == vaddr_floor) {
            size_t book_index = (vaddr / PAGE_SIZE) % VALLOC_REGION_SIZE;

            if (
                !((node->page_booked[book_index / 64] >> (book_index % 64)) & 1)
            ) {
                node->page_booked[book_index / 64] |= 1UL << (book_index % 64);

                kprintf("valloc_reserve(%p, %p) -> %p", valloc, _vaddr, _vaddr);

                return _vaddr;
            }
            else break;
        }
    }

    kprintf("valloc_reserve(%p, %p) -> NULL", valloc, _vaddr);

    return NULL;
}

int valloc_reserve_range(valloc_t * valloc, void * _vaddr, size_t size) {
    size_t size_pages = DIV_UP(size, PAGE_SIZE);

    intptr_t vaddr = (intptr_t) _vaddr;

    int result = 0;

    for (size_t i = 0; i < size_pages; i++) {
        if (valloc_reserve(valloc, (void *) vaddr) == NULL) result = 1;
        vaddr += PAGE_SIZE;
    }

    return result;
}

void valloc_release(valloc_t * valloc, void * _vaddr) {
    intptr_t vaddr = (intptr_t) _vaddr;
    intptr_t vaddr_floor = vaddr / (VALLOC_REGION_SIZE * PAGE_SIZE) * (VALLOC_REGION_SIZE * PAGE_SIZE);

    for (
        valloc_node_t * node = valloc->head.next;
        node != &valloc->tail;
        node = node->next
    ) {
        if (node->start_addr == vaddr_floor) {
            size_t book_index = (vaddr / PAGE_SIZE) % VALLOC_REGION_SIZE;

            node->page_booked[book_index / 64] &= ~(1UL << (book_index % 64));

            for (int i = 0; i < VALLOC_REGION_SIZE / 64; i++) {
                if (node->page_booked[i] != 0) {
                    return;
                }
            }

            node->next->prev = node->prev;
            node->prev->next = node->next;
            
            heap_free(node);

            return;
        }
    }
}
