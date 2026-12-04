#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include <config/virtual_allocator.h>

typedef struct valloc_node_s {
    intptr_t start_addr;

    uint64_t page_booked[VALLOC_REGION_SIZE / 64];

    struct valloc_node_s * next;
    struct valloc_node_s * prev;
} valloc_node_t;

typedef struct {
    valloc_node_t head, tail;
} valloc_t;

void valloc_init(valloc_t * valloc);
void valloc_free(valloc_t * valloc);

void * valloc_locate(valloc_t * valloc, size_t size);
void * valloc_alloc(valloc_t * valloc);
void * valloc_reserve(valloc_t * valloc, void * vaddr);
int valloc_reserve_range(valloc_t * valloc, void * vaddr, size_t size);
void valloc_release(valloc_t * valloc, void * vaddr);
