#pragma once

#include <stddef.h>

#include <sys/stack/set_stack_pointer.h>

__ALWAYS_INLINE static inline void set_stack_segment(void * stack_base, size_t size) {
    set_stack_pointer((void *)((intptr_t) stack_base + size));
}

