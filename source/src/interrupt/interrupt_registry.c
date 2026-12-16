#include <stdint.h>
#include <stddef.h>

#include <interrupt/interrupt_registry.h>

#include <util/heap/heap.h>

#include <sys/interrupt/interrupt_code.h>

#include <entry_error.h>

typedef struct {
    size_t handler_count;
    interrupt_handler_t ** handlers;
} interrupt_registry_node_t;

interrupt_registry_node_t interrupt_registry_nodes[IC_MAX];

void interrupt_registry_init(void) {
    for (uint64_t i = 0; i < IC_MAX; i++) {
        interrupt_registry_nodes[i].handler_count = 0;
        interrupt_registry_nodes[i].handlers = heap_alloc(1);
    }
}

bool interrupt_registry_register(interrupt_code_t channel, interrupt_handler_t * handler) {
    interrupt_registry_nodes[channel].handler_count++;

    interrupt_registry_nodes[channel].handlers = heap_realloc(
        interrupt_registry_nodes[channel].handlers,
        interrupt_registry_nodes[channel].handler_count * sizeof(interrupt_handler_t *)
    );

    interrupt_registry_nodes[channel].handlers[
        interrupt_registry_nodes[channel].handler_count - 1
    ] = handler;

    return true;
}

bool interrupt_registry_free(interrupt_code_t channel) { // TODO
    return false;

    /* if (!interrupt_registry_nodes[channel].active) return false; */

    /* interrupt_registry_nodes[channel].handler = NULL; */

    /* interrupt_registry_nodes[channel].active = false; */

    /* return true; */
}

void interrupt_registry_invoke(interrupt_code_t channel, task_state_record_t * isr, void * interrupt_code) {
    for (size_t i = 0; i < interrupt_registry_nodes[channel].handler_count; i++) {
        interrupt_registry_nodes[channel].handlers[i](channel, isr, interrupt_code);
    }
}
