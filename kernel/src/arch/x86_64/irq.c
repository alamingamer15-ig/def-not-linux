#include "arch/x86_64/interrupts.h"
#include "arch/x86_64/pic.h"
#include "arch/x86_64/apic.h"
#include "sched/task.h"

static dnl_irq_handler_t handlers[16];

void irq_register_handler(uint8_t irq, dnl_irq_handler_t handler) {
    if (irq < 16u)
        handlers[irq] = handler;
}

void *irq_dispatch(const dnl_interrupt_frame_t *frame) {
    if (!frame || frame->vector < 32u || frame->vector > 47u)
        return (void *)frame;

    const uint8_t irq = (uint8_t)(frame->vector - 32u);

    if (pic_is_spurious(irq)) {
        lapic_eoi();
        return (void *)frame;
    }

    if (handlers[irq])
        handlers[irq]();

    void *resume_frame = (void *)frame;
    if (irq == 0u)
        resume_frame = scheduler_tick((void *)frame);

    pic_send_eoi(irq);
    /* Required when legacy PIC interrupts arrive through LAPIC ExtINT. */
    lapic_eoi();
    return resume_frame;
}
