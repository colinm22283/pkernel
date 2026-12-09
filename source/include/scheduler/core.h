#pragma once

#include <stddef.h>

#include <process/process.h>

typedef struct {
    thread_t * current_thread;

    void * stack_vaddr;
} scheduler_core_t;

extern size_t core_count;
extern scheduler_core_t * cores;

void scheduler_cores_init(void);

scheduler_core_t * scheduler_current_core(void);
