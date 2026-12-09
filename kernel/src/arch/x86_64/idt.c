#include "arch/x86_64/interrupts.h"

struct __attribute__((packed)) idt_entry {
    uint16_t offset_low;
    uint16_t selector;
    uint8_t ist;
    uint8_t attributes;
    uint16_t offset_middle;
    uint32_t offset_high;
    uint32_t reserved;
};

struct __attribute__((packed)) idt_pointer {
    uint16_t limit;
    uint64_t base;
};

extern void *isr_stub_table[48];
extern void isr_default(void);
extern void isr_spurious(void);

static struct idt_entry idt[256];

static void idt_set_gate(uint8_t vector, uintptr_t handler) {
    idt[vector].offset_low = (uint16_t)(handler & 0xffffu);
    idt[vector].selector = 0x08;
    idt[vector].ist = 0;
    idt[vector].attributes = 0x8e;
    idt[vector].offset_middle = (uint16_t)((handler >> 16) & 0xffffu);
    idt[vector].offset_high = (uint32_t)(handler >> 32);
    idt[vector].reserved = 0;
}

void interrupts_init(void) {
    for (uint32_t i = 0; i < 256; ++i)
        idt_set_gate((uint8_t)i, (uintptr_t)isr_default);

    for (uint8_t i = 0; i < 48; ++i)
        idt_set_gate(i, (uintptr_t)isr_stub_table[i]);

    /* The APIC spurious vector must return without sending an EOI. */
    idt_set_gate(0xffu, (uintptr_t)isr_spurious);

    const struct idt_pointer pointer = {
        .limit = (uint16_t)(sizeof(idt) - 1),
        .base = (uint64_t)(uintptr_t)idt
    };
    __asm__ volatile("lidt %0" : : "m"(pointer) : "memory");
}
