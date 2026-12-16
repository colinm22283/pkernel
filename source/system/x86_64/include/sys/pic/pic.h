#pragma once

#include <stdint.h>

#include <sys/asm/out.h>

enum {
    MAPPED_IRQ_TIMER    = 0,
    MAPPED_IRQ_KEYBOARD = 1,
    MAPPED_IRQ_CASCADE  = 2,
    MAPPED_IRQ_COM2     = 3,
    MAPPED_IRQ_COM1     = 4,

    MAPPED_IRQ_PERIPH0  = 9,
    MAPPED_IRQ_PERIPH1  = 10,
    MAPPED_IRQ_PERIPH2  = 11,

    MAPPED_IRQ_MOUSE    = 12,
};

void interrupt_pic_init(void);

void interrupt_pic_remap(uint8_t master_offset, uint8_t slave_offset);

void interrupt_pic_mask_all(void);
void interrupt_pic_set_mask(unsigned char irq_line);
void interrupt_pic_clear_mask(unsigned char irq_line);

static inline void interrupt_pic1_clear(void) {
    outb(0x20, 0x20);
}

static inline void interrupt_pic2_clear(void) {
    outb(0x20, 0x20);
    outb(0xA0, 0x20);
}

