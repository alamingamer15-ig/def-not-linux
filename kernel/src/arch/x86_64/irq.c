#include "arch/x86_64/interrupts.h"
#include "arch/x86_64/pic.h"
#include "arch/x86_64/apic.h"
#include "sched/task.h"
#include "cpu/local.h"
#include "mm/vmm.h"
#include "time/timer.h"

static dnl_irq_handler_t handlers[16];

void irq_register_handler(uint8_t irq, dnl_irq_handler_t handler) {
    if (irq < 16u)
        handlers[irq] = handler;
}

void irq_dispatch(const dnl_interrupt_frame_t *frame) {
    if (!frame)
        return;
    if (frame->vector == 0xf0u) {
        vmm_tlb_shootdown_ipi();
        lapic_eoi();
        return;
    }
    if (frame->vector == 0xf1u) {
        dnl_cpu_local_t *local = cpu_local_get(cpu_local_current_id());
        if (local)
            __atomic_store_n(&local->reschedule_pending, 0u,
                             __ATOMIC_RELEASE);
        lapic_eoi();
        scheduler_yield();
        return;
    }
    if (frame->vector < 32u || frame->vector > 47u)
        return;

    const uint8_t irq = (uint8_t)(frame->vector - 32u);
    if (pic_is_spurious(irq)) {
        lapic_eoi();
        return;
    }

    if (handlers[irq])
        handlers[irq]();

    pic_send_eoi(irq);
    /* Acknowledge the hardware interrupt before a task context switch. */
    lapic_eoi();

    if (irq == 0u) {
        dnl_timer_tick(scheduler_ticks() + 1u);
        scheduler_tick();
    }
}
