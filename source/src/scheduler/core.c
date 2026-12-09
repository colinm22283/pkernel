#include <scheduler/core.h>

#include <pman/pman.h>

#include <config/scheduler.h>

#include <util/heap/heap.h>

#include <sys/threading/hardware_concurrency.h>

size_t core_count;
scheduler_core_t * cores;

void scheduler_cores_init(void) {
    core_count = hardware_concurrency();

    cores = heap_alloc_debug(core_count * sizeof(scheduler_core_t), "cores");

    for (size_t i = 0; i < core_count; i++) {
        cores[i].current_thread = NULL;

        pman_range_t * stack_range = pman_add_anon_map(
            pman_kernel_context(),
            NULL,
            SCHEDULER_STACK_SIZE,
            PMAN_ANCHOR,
            PMAN_WRITE
        );
        cores[i].stack_vaddr = stack_range->vaddr;
        pman_range_free(stack_range);
    }
}

scheduler_core_t * scheduler_current_core(void) {
    return &cores[0];
}
