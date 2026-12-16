#include <scheduler/scheduler.h>

#include <paging/kernel_translation.h>

#include <pman/pman.h>

#include <interrupt/interrupt_registry.h>

#include <debug/printf.h>

#include <sys/tsr/tsr.h>

#include <sys/paging/read_page_table.h>
#include <sys/paging/load_page_table.h>

#include <sys/interrupt/interrupt_code.h>

#include <sys/pic/pic.h>

#include <defs.h>

__NORETURN void pic1_keyboard_handler(task_state_record_t * tsr) {
    uint64_t old_pml4t_paddr = read_page_table();
    uint64_t new_pml4t_paddr = pman_kernel_context()->tlt_paddr;

    load_page_table(new_pml4t_paddr);

    if (old_pml4t_paddr != new_pml4t_paddr) scheduler_load_tsr(tsr);

    interrupt_registry_invoke((interrupt_code_t) IC_KEYBOARD, tsr, NULL);

    interrupt_pic1_clear();

    scheduler_yield();
}

__NORETURN void pic1_com2_handler(task_state_record_t * tsr) {
    uint64_t old_pml4t_paddr = read_page_table();
    uint64_t new_pml4t_paddr = pman_kernel_context()->tlt_paddr;

    load_page_table(new_pml4t_paddr);

    if (old_pml4t_paddr != new_pml4t_paddr) scheduler_load_tsr(tsr);

    interrupt_registry_invoke((interrupt_code_t) IC_COM2, tsr, NULL);

    interrupt_pic1_clear();

    scheduler_yield();
}

__NORETURN void pic1_com1_handler(task_state_record_t * tsr) {
    uint64_t old_pml4t_paddr = read_page_table();
    uint64_t new_pml4t_paddr = pman_kernel_context()->tlt_paddr;

    load_page_table(new_pml4t_paddr);

    if (old_pml4t_paddr != new_pml4t_paddr) scheduler_load_tsr(tsr);

    interrupt_registry_invoke((interrupt_code_t) IC_COM1, tsr, NULL);

    interrupt_pic1_clear();

    scheduler_yield();
}

__NORETURN void pic1_timer_handler(task_state_record_t * tsr) {
    uint64_t old_pml4t_paddr = read_page_table();
    uint64_t new_pml4t_paddr = pman_kernel_context()->tlt_paddr;

    load_page_table(new_pml4t_paddr);

    if (old_pml4t_paddr != new_pml4t_paddr) scheduler_load_tsr(tsr);

    interrupt_registry_invoke((interrupt_code_t) IC_TIMER, tsr, NULL);

    interrupt_pic1_clear();

    scheduler_yield();
}

__NORETURN void pic2_periph0_handler(task_state_record_t * tsr) {
    uint64_t old_pml4t_paddr = read_page_table();
    uint64_t new_pml4t_paddr = pman_kernel_context()->tlt_paddr;

    load_page_table(new_pml4t_paddr);

    if (old_pml4t_paddr != new_pml4t_paddr) scheduler_load_tsr(tsr);

    interrupt_registry_invoke((interrupt_code_t) IC_PERIPH0, tsr, NULL);

    interrupt_pic2_clear();

    scheduler_yield();
}

__NORETURN void pic2_periph1_handler(task_state_record_t * tsr) {
    uint64_t old_pml4t_paddr = read_page_table();
    uint64_t new_pml4t_paddr = pman_kernel_context()->tlt_paddr;

    load_page_table(new_pml4t_paddr);

    if (old_pml4t_paddr != new_pml4t_paddr) scheduler_load_tsr(tsr);

    interrupt_registry_invoke((interrupt_code_t) IC_PERIPH1, tsr, NULL);

    interrupt_pic2_clear();

    scheduler_yield();
}

__NORETURN void pic2_periph2_handler(task_state_record_t * tsr) {
    uint64_t old_pml4t_paddr = read_page_table();
    uint64_t new_pml4t_paddr = pman_kernel_context()->tlt_paddr;

    load_page_table(new_pml4t_paddr);

    if (old_pml4t_paddr != new_pml4t_paddr) scheduler_load_tsr(tsr);

    interrupt_registry_invoke((interrupt_code_t) IC_PERIPH2, tsr, NULL);

    interrupt_pic2_clear();

    scheduler_yield();
}

__NORETURN void pic2_mouse_handler(task_state_record_t * tsr) {
    uint64_t old_pml4t_paddr = read_page_table();
    uint64_t new_pml4t_paddr = pman_kernel_context()->tlt_paddr;

    load_page_table(new_pml4t_paddr);

    if (old_pml4t_paddr != new_pml4t_paddr) scheduler_load_tsr(tsr);

    interrupt_registry_invoke((interrupt_code_t) IC_MOUSE, tsr, NULL);

    interrupt_pic2_clear();

    scheduler_yield();
}

