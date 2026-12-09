#ifndef DNL_X86_64_INTERRUPTS_H
#define DNL_X86_64_INTERRUPTS_H

#include <stdint.h>

typedef struct {
    uint64_t r15, r14, r13, r12, r11, r10, r9, r8;
    uint64_t rsi, rdi, rbp, rdx, rcx, rbx, rax;
    uint64_t vector;
    uint64_t error_code;
    uint64_t rip;
    uint64_t cs;
    uint64_t rflags;
} dnl_interrupt_frame_t;

void interrupts_init(void);
_Noreturn void exception_dispatch(const dnl_interrupt_frame_t *frame);

#endif
