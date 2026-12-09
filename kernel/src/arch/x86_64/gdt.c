#include "arch/x86_64/gdt.h"

#include <stddef.h>

#define GDT_KERNEL_CODE 0x08u
#define GDT_KERNEL_DATA 0x10u
#define GDT_USER_DATA   0x18u
#define GDT_USER_CODE   0x20u
#define GDT_TSS         0x28u

typedef struct __attribute__((packed)) {
    uint32_t reserved0;
    uint64_t rsp0;
    uint64_t rsp1;
    uint64_t rsp2;
    uint64_t reserved1;
    uint64_t ist1;
    uint64_t ist2;
    uint64_t ist3;
    uint64_t ist4;
    uint64_t ist5;
    uint64_t ist6;
    uint64_t ist7;
    uint64_t reserved2;
    uint16_t reserved3;
    uint16_t iomap_base;
} x86_64_tss_t;

typedef struct __attribute__((packed)) {
    uint16_t limit;
    uint64_t base;
} x86_64_gdt_pointer_t;

static uint64_t gdt[7] __attribute__((aligned(16)));
static x86_64_tss_t tss __attribute__((aligned(16)));
static uint8_t double_fault_stack[16384] __attribute__((aligned(16)));
static uint8_t nmi_stack[16384] __attribute__((aligned(16)));
static uint8_t machine_check_stack[16384] __attribute__((aligned(16)));
static int gdt_ready;

extern uint8_t boot_stack_top[];
extern void dnl_x86_64_load_gdt(const x86_64_gdt_pointer_t *pointer);

static void set_tss_descriptor(uint64_t base, uint32_t limit) {
    gdt[5] = ((uint64_t)(limit & 0xffffu)) |
             ((base & 0xffffffull) << 16) |
             (0x89ull << 40) |
             ((uint64_t)((limit >> 16) & 0x0fu) << 48) |
             (((base >> 24) & 0xffull) << 56);
    gdt[6] = base >> 32;
}

void gdt_init(void) {
    for (unsigned i = 0; i < 7; ++i)
        gdt[i] = 0;

    gdt[1] = 0x00af9a000000ffffull;
    gdt[2] = 0x00cf92000000ffffull;
    gdt[3] = 0x00cff2000000ffffull;
    gdt[4] = 0x00affa000000ffffull;

    tss.rsp0 = (uint64_t)(uintptr_t)boot_stack_top;
    tss.ist1 = (uint64_t)(uintptr_t)(double_fault_stack + sizeof(double_fault_stack));
    tss.ist2 = (uint64_t)(uintptr_t)(nmi_stack + sizeof(nmi_stack));
    tss.ist3 = (uint64_t)(uintptr_t)(machine_check_stack + sizeof(machine_check_stack));
    tss.iomap_base = (uint16_t)sizeof(tss);
    set_tss_descriptor((uint64_t)(uintptr_t)&tss, (uint32_t)sizeof(tss) - 1u);

    const x86_64_gdt_pointer_t pointer = {
        .limit = (uint16_t)(sizeof(gdt) - 1u),
        .base = (uint64_t)(uintptr_t)gdt
    };
    dnl_x86_64_load_gdt(&pointer);
    gdt_ready = 1;
}

void gdt_set_kernel_stack(uint64_t stack_top) {
    if (gdt_ready && stack_top)
        tss.rsp0 = stack_top;
}
