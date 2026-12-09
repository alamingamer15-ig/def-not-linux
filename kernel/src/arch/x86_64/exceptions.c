#include "arch/x86_64/interrupts.h"
#include "mm/vmm.h"
#include <stdint.h>

#define COM1 0x3f8

static inline uint8_t inb(uint16_t port) {
    uint8_t value;
    __asm__ volatile("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static inline void outb(uint16_t port, uint8_t value) {
    __asm__ volatile("outb %0, %1" : : "a"(value), "Nd"(port));
}

static void serial_char(char c) {
    while ((inb(COM1 + 5) & 0x20u) == 0)
        __asm__ volatile("pause");
    outb(COM1, (uint8_t)c);
}

static void serial_text(const char *s) {
    while (*s) {
        if (*s == '\n') serial_char('\r');
        serial_char(*s++);
    }
}

static void serial_hex(uint64_t value) {
    static const char digits[] = "0123456789ABCDEF";
    serial_text("0x");
    for (int shift = 60; shift >= 0; shift -= 4)
        serial_char(digits[(value >> shift) & 0xfu]);
}

void exception_dispatch(const dnl_interrupt_frame_t *frame) {
    static const char *const names[32] = {
        "Divide Error", "Debug", "NMI", "Breakpoint",
        "Overflow", "Bound Range", "Invalid Opcode", "Device Not Available",
        "Double Fault", "Coprocessor Segment Overrun", "Invalid TSS",
        "Segment Not Present", "Stack-Segment Fault", "General Protection",
        "Page Fault", "Reserved", "x87 Floating-Point", "Alignment Check",
        "Machine Check", "SIMD Floating-Point", "Virtualization",
        "Control Protection", "Reserved", "Reserved", "Reserved",
        "Reserved", "Reserved", "Reserved", "Hypervisor Injection",
        "VMM Communication", "Security", "Reserved"
    };

    if (frame && frame->vector == 14u) {
        uint64_t fault_address;
        __asm__ volatile("mov %%cr2, %0" : "=r"(fault_address));
        if (vmm_handle_page_fault(fault_address, frame->error_code,
                                  (frame->cs & 3u) == 3u) == 0) {
            serial_text("Page fault: demand-zero mapping recovered\n");
            return;
        }
    }

    serial_text("\n*** KERNEL EXCEPTION ***\nVector: ");
    serial_hex(frame->vector);
    if (frame->vector < 32) {
        serial_text(" (");
        serial_text(names[frame->vector]);
        serial_text(")");
    }
    serial_text("\nError: ");
    serial_hex(frame->error_code);
    serial_text("\nRIP: ");
    serial_hex(frame->rip);
    if (frame->vector == 14) {
        uint64_t cr2;
        __asm__ volatile("mov %%cr2, %0" : "=r"(cr2));
        serial_text("\nCR2: ");
        serial_hex(cr2);
    }
    serial_text("\nSystem halted.\n");
    __asm__ volatile("cli" ::: "memory");
    for (;;) __asm__ volatile("hlt");
}
