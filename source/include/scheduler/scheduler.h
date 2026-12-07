#pragma once

#include <process/process.h>

#include <scheduler/core.h>
#include <scheduler/event.h>

#include <defs.h>

void scheduler_init(void);
void scheduler_init_sysfs(void);

void scheduler_queue(thread_t * thread);

int _scheduler_await(event_t * event);
int __scheduler_await_interruptable(event_t * event);
#define scheduler_await(_event) do { _scheduler_await((_event)); asm volatile ("" ::: "memory"); } while (0)
#define scheduler_await_interruptable(_event) do { _scheduler_await_interruptable((_event)); asm volatile ("" ::: "memory"); } while (0)

void scheduler_load_tsr(task_state_record_t * tsr);

void scheduler_start_twin(void (*task_handler)(task_state_record_t * tsr));
__NORETURN void scheduler_return_twin0(void);
__NORETURN void scheduler_return_twin1(uint64_t ret_val);

__NORETURN void scheduler_yield(void);

static inline thread_t * scheduler_current_thread(void) {
    return scheduler_current_core()->current_thread;
}

static inline process_t * scheduler_current_process(void) {
    return scheduler_current_thread()->process;
}
