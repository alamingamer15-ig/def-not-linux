#include "arch/x86_64/apic.h"

#define IA32_APIC_BASE_MSR 0x1bu
#define APIC_BASE_ENABLE (1ull << 11)
#define APIC_BASE_X2APIC (1ull << 10)
#define APIC_SVR 0x0f0u
#define APIC_TPR 0x080u
#define APIC_EOI 0x0b0u
#define APIC_LVT_TIMER 0x320u
#define APIC_LVT_THERMAL 0x330u
#define APIC_LVT_PERF 0x340u
#define APIC_LVT_ERROR 0x370u
#define APIC_LVT_MASKED (1u << 16)
#define APIC_SPURIOUS_VECTOR 0xffu

static volatile uint32_t *lapic;
static int available;

static inline void cpuid(uint32_t leaf, uint32_t subleaf,
                         uint32_t *a, uint32_t *b,
                         uint32_t *c, uint32_t *d) {
    __asm__ volatile("cpuid"
        : "=a"(*a), "=b"(*b), "=c"(*c), "=d"(*d)
        : "a"(leaf), "c"(subleaf));
}

static inline uint64_t rdmsr(uint32_t msr) {
    uint32_t low, high;
    __asm__ volatile("rdmsr" : "=a"(low), "=d"(high) : "c"(msr));
    return ((uint64_t)high << 32) | low;
}

static inline void wrmsr(uint32_t msr, uint64_t value) {
    __asm__ volatile("wrmsr" : : "c"(msr), "a"((uint32_t)value),
                     "d"((uint32_t)(value >> 32)));
}

static inline uint32_t lapic_read(uint32_t offset) {
    return lapic[offset / 4u];
}

static inline void lapic_write(uint32_t offset, uint32_t value) {
    lapic[offset / 4u] = value;
    (void)lapic_read(APIC_TPR);
}

int lapic_init(void) {
    uint32_t a, b, c, d;
    cpuid(1, 0, &a, &b, &c, &d);
    if (!(d & (1u << 9))) return 0;

    uint64_t base = rdmsr(IA32_APIC_BASE_MSR);
    if (base & APIC_BASE_X2APIC) return 0;
    base |= APIC_BASE_ENABLE;
    wrmsr(IA32_APIC_BASE_MSR, base);

    const uint64_t physical = base & 0x000ffffffffff000ull;
    /* The bootstrap page tables identity-map the first 4 GiB. */
    if (physical >= 0x100000000ull) return 0;

    lapic = (volatile uint32_t *)(uintptr_t)physical;
    lapic_write(APIC_TPR, 0);
    lapic_write(APIC_LVT_TIMER, APIC_LVT_MASKED);
    lapic_write(APIC_LVT_THERMAL, APIC_LVT_MASKED);
    lapic_write(APIC_LVT_PERF, APIC_LVT_MASKED);
    lapic_write(APIC_LVT_ERROR, APIC_LVT_MASKED);

    /*
     * Preserve firmware's LINT0/LINT1 routing. In PIC virtual-wire mode,
     * LINT0 may carry ExtINT; masking it would silently stop legacy IRQs.
     */
    lapic_write(APIC_SVR, (1u << 8) | APIC_SPURIOUS_VECTOR);
    available = 1;
    return 1;
}

int lapic_is_available(void) { return available; }

void lapic_eoi(void) {
    if (available) lapic_write(APIC_EOI, 0);
}
