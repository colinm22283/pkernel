#include <scheduler/scheduler.h>
#include <scheduler/core.h>

#include <timer/timer.h>

#include <filesystem/sysfs/sysfs.h>

#include <sys/interrupt/wait_for_interrupt.h>

#include <util/heap/heap.h>
#include <util/memory/memcpy.h>
#include <util/string/writestr.h>

#include <sys/tsr/store_tsr_and_yield.h>
#include <sys/tsr/tsr_set_stack.h>
#include <sys/tsr/tsr_load_task.h>
#include <sys/tsr/tsr_load_return.h>
#include <sys/paging/page_size.h>
#include <sys/stack/set_stack_segment.h>

#include <debug/printf.h>

#include <config/scheduler.h>

#ifdef SCHEDULER_DEBUG
#define DEBUG_LOGGER_ENABLED
#endif
#include <debug/debug_logger.h>

DEFINE_KERNEL_PRINTF("scheduler");

enum {
    SYSFS_PROCESS_COUNT,
    SYSFS_THREADS_COUNT,
};

typedef struct {
    thread_t head, tail;
} scheduler_queue_t;

scheduler_queue_t scheduler_queues[TP_COUNT];

int64_t scheduler_sysfs_read(uint64_t id, char * data, uint64_t size, uint64_t offset) {
    if (offset != 0) return 0;

    switch (id) {
        case SYSFS_PROCESS_COUNT: {
            size_t proc_count = 0;

            for (process_t * proc = process_head.global_next; proc != &process_tail; proc = proc->global_next) proc_count++;

            return (int64_t) writestr(data, size, offset, proc_count);
        } break;

        case SYSFS_THREADS_COUNT: {
            size_t thread_count = 0;

            for (process_t * proc = process_head.global_next; proc != &process_tail; proc = proc->global_next) thread_count += proc->thread_count;

            return (int64_t) writestr(data, size, offset, thread_count);
        } break;

        default: break;
    }
    return 0;
}

int64_t scheduler_sysfs_write(uint64_t id, const char * data, uint64_t size, uint64_t offset) {
    switch (id) {
        default: break;
    }

    return 0;
}

void scheduler_init(void) {
    scheduler_cores_init();

    for (size_t i = 0; i < TP_COUNT; i++) {
        scheduler_queues[i].head.next = &scheduler_queues[i].tail;
        scheduler_queues[i].head.prev = NULL;
        scheduler_queues[i].tail.next = NULL;
        scheduler_queues[i].tail.prev = &scheduler_queues[i].head;
    }
}

void scheduler_init_sysfs(void) {
    fs_sysfs_add_entry("sched/processes", SYSFS_PROCESS_COUNT, scheduler_sysfs_read, scheduler_sysfs_write);
    fs_sysfs_add_entry("sched/threads", SYSFS_THREADS_COUNT, scheduler_sysfs_read, scheduler_sysfs_write);
}

void scheduler_queue(thread_t * thread) {
    kprintf("scheduler_queue()");

    if (thread->state == TS_RUNNING || thread->state == TS_DEAD) {
        scheduler_queue_t * queue = &scheduler_queues[thread->priority];

        bool is_duplicate = false;
        for (
            thread_t * t = queue->head.next;
            t != &queue->tail;
            t = t->next
        ) {
            if (t == thread) {
                is_duplicate = true;
                break;
            }
        }

        if (!is_duplicate) {
            kprintf("queue accepted %p, %i", (void *) thread->tsr.rip, thread->priority);

            thread->prev = queue->tail.prev;
            thread->next = &queue->tail;

            queue->tail.prev->next = thread;
            queue->tail.prev = thread;
        }
    }

    size_t proc_count = 0;
    for (size_t i = 0; i < TP_COUNT; i++) {
        thread_t * t = scheduler_queues[i].head.next;
        while (t != &scheduler_queues[i].tail) {
            proc_count++;

            t = t->next;
        }
    }
    kprintf("proc_count %i", proc_count);
}

int _scheduler_await(event_t * event) {
    if (!event->has_signal) {
        scheduler_core_t * current_core = scheduler_current_core();
        thread_t * thread = current_core->current_thread;

        thread->state = TS_UNINTERRUPTABLE_WAIT;

        waiter_t * waiter = heap_alloc_debug(sizeof(waiter_t), "waiter");

        waiter->thread = thread;

        waiter->next = &event->waiter_tail;
        waiter->prev = event->waiter_tail.prev;
        event->waiter_tail.prev->next = waiter;
        event->waiter_tail.prev = waiter;

        thread->waiter = waiter;
        thread->event = event;

        event_add_ref(event);

        kprintf("await %p, %p", event, thread);

        store_tsr_and_yield(&thread->tsr);

        kprintf("done");

        return 0;
    }
    else {
        event->has_signal = false;

        return 0;
    }
}

int _scheduler_await_interruptable(event_t * event) {
    if (!event->has_signal) {
        scheduler_core_t * current_core = scheduler_current_core();
        thread_t * thread = current_core->current_thread;

        thread->state = TS_INTERRUPTABLE_WAIT;

        waiter_t * waiter = heap_alloc_debug(sizeof(waiter_t), "waiter");

        waiter->thread = thread;

        waiter->next = &event->waiter_tail;
        waiter->prev = event->waiter_tail.prev;
        event->waiter_tail.prev->next = waiter;
        event->waiter_tail.prev = waiter;

        thread->next->prev = thread->prev;
        thread->prev->next = thread->next;

        thread->waiter = waiter;
        thread->event = event;

        store_tsr_and_yield(&thread->tsr);

        if (thread->state == TS_INTERRUPTED) return ERROR_INTERRUPTED;
        else return 0;
    }
    else {
        event->has_signal = false;

        return 0;
    }
}

void scheduler_load_tsr(task_state_record_t * tsr) {
    scheduler_core_t * current_core = scheduler_current_core();

    memcpy(&current_core->current_thread->tsr, tsr, sizeof(task_state_record_t));
}

void scheduler_start_twin(void (*task_handler)(task_state_record_t * tsr)) {
    scheduler_core_t * current_core = scheduler_current_core();

    current_core->current_thread->state = TS_WAITING;

    thread_t * twin = current_core->current_thread->twin_thread;
    thread_t * user_thread = current_core->current_thread;

    current_core->current_thread = NULL;

    tsr_load_task(&twin->tsr, &user_thread->tsr, task_handler);
    tsr_set_stack(
        &twin->tsr,
        twin->stack_vaddr,
        twin->stack_size
    );

    thread_run(twin);
}

__NORETURN void scheduler_return_twin0(void) {
    scheduler_core_t * current_core = scheduler_current_core();

    current_core->current_thread->state = TS_STOPPED;

    thread_t * twin = current_core->current_thread->twin_thread;

    current_core->current_thread = NULL;

    if (twin->state == TS_DEAD) {
        scheduler_queue(twin);
        scheduler_yield();
    }
    else {
        thread_run(twin);
        scheduler_yield();
    }
}

__NORETURN void scheduler_return_twin1(uint64_t ret_val) {
    scheduler_core_t * current_core = scheduler_current_core();

    current_core->current_thread->state = TS_STOPPED;

    thread_t * twin = current_core->current_thread->twin_thread;

    current_core->current_thread = NULL;

    if (twin->state == TS_DEAD) {
        scheduler_queue(twin);
        scheduler_yield();
    }
    else {
        tsr_load_return(&twin->tsr, ret_val);

        thread_run(twin);
        scheduler_yield();
    }
}

__NORETURN void scheduler_yield_new_stack(void) {
    scheduler_core_t * current_core = scheduler_current_core();

    if (current_core->current_thread != NULL) {
        scheduler_queue(current_core->current_thread);

        current_core->current_thread = NULL;
    }

    while (1) {
        for (size_t i = 0; i < TP_COUNT; i++) {
            while (scheduler_queues[i].head.next != &scheduler_queues[i].tail) {
                thread_t * thread = scheduler_queues[i].head.next;

                thread->prev->next = thread->next;
                thread->next->prev = thread->prev;

                switch (thread->state) {
                    case TS_RUNNING: case TS_INTERRUPTED: {
                        current_core->current_thread = thread;

                        thread_resume(thread);
                    } break;

                    case TS_WAITING: case TS_INTERRUPTABLE_WAIT: case TS_UNINTERRUPTABLE_WAIT: case TS_STOPPED: break;

                    case TS_DEAD: {
                        kprintf("kill thread");

                        thread_free(thread);

                        kprintf("done");
                    } break;
                }
            }
        }

        wait_for_interrupt();
    }
}

__NORETURN void scheduler_yield(void) {
    // size_t proc_count = 0;
    // for (size_t i = 0; i < TP_COUNT; i++) {
    //     thread_t * thread = scheduler_queues[i].head.next;
    //     while (thread != &scheduler_queues[i].tail) {
    //         proc_count++;
    //
    //         thread = thread->next;
    //     }
    // }
    // kprintf("yield %i", proc_count);

    scheduler_core_t * current_core = scheduler_current_core();

    set_stack_segment(current_core->stack_vaddr, SCHEDULER_STACK_SIZE);

    scheduler_yield_new_stack();
}
