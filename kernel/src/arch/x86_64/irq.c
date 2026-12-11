#include "arch/x86_64/interrupts.h"
#include "arch/x86_64/pic.h"
#include "arch/x86_64/apic.h"
#include "sched/task.h"
#include "cpu/local.h"
#include "mm/vmm.h"
#include "time/timer.h"
#include "compat/linux/interrupt.h"
#include "sync/spinlock.h"

#define DNL_IRQ_ACTIONS_PER_LINE 4u
#define DNL_IRQ_NAME_MAX 31u

typedef struct {
    irq_handler_t handler;
    void *dev_id;
    unsigned long flags;
    uint32_t active;
    char name[DNL_IRQ_NAME_MAX + 1u];
} dnl_irq_action_t;

typedef struct {
    dnl_irq_action_t *action;
    irq_handler_t handler;
    void *dev_id;
} dnl_irq_snapshot_t;

static dnl_irq_handler_t handlers[16];
static dnl_irq_action_t actions[16][DNL_IRQ_ACTIONS_PER_LINE];
static dnl_spinlock_t irq_action_lock = DNL_SPINLOCK_INITIALIZER;

static uint32_t bounded_name_length(const char *name) {
    uint32_t length = 0;
    if (!name) return 0;
    while (name[length] && length <= DNL_IRQ_NAME_MAX) ++length;
    return length;
}
static int irq_has_actions_locked(unsigned int irq) {
    for (uint32_t i = 0; i < DNL_IRQ_ACTIONS_PER_LINE; ++i)
        if (actions[irq][i].handler) return 1;
    return 0;
}

void irq_register_handler(uint8_t irq, dnl_irq_handler_t handler) {
    if (irq >= 16u) return;
    const uint64_t flags = dnl_spin_lock_irqsave(&irq_action_lock);
    if (!irq_has_actions_locked(irq))
        handlers[irq] = handler;
    dnl_spin_unlock_irqrestore(&irq_action_lock, flags);
}

int request_irq(unsigned int irq, irq_handler_t handler,
                unsigned long flags, const char *name, void *dev_id) {
    const uint32_t name_length = bounded_name_length(name);
    if (irq >= 16u || !handler || !name_length ||
        name_length > DNL_IRQ_NAME_MAX || (flags & ~IRQF_SHARED) ||
        ((flags & IRQF_SHARED) && !dev_id))
        return -1;

    const uint64_t irq_flags = dnl_spin_lock_irqsave(&irq_action_lock);
    if (handlers[irq]) {
        dnl_spin_unlock_irqrestore(&irq_action_lock, irq_flags);
        return -1;
    }
    dnl_irq_action_t *free_action = 0;
    for (uint32_t i = 0; i < DNL_IRQ_ACTIONS_PER_LINE; ++i) {
        dnl_irq_action_t *action = &actions[irq][i];
        if (action->handler) {
            if (action->dev_id == dev_id ||
                !(flags & IRQF_SHARED) ||
                !(action->flags & IRQF_SHARED)) {
                dnl_spin_unlock_irqrestore(&irq_action_lock, irq_flags);
                return -1;
            }
        } else if (!free_action &&
                   __atomic_load_n(&action->active, __ATOMIC_ACQUIRE) == 0u) {
            free_action = action;
        }
    }
    if (!free_action) {
        dnl_spin_unlock_irqrestore(&irq_action_lock, irq_flags);
        return -1;
    }

    free_action->handler = handler;
    free_action->dev_id = dev_id;
    free_action->flags = flags;
    for (uint32_t i = 0; i <= DNL_IRQ_NAME_MAX; ++i)
        free_action->name[i] = i < name_length ? name[i] : 0;
    pic_unmask_irq((uint8_t)irq);
    dnl_spin_unlock_irqrestore(&irq_action_lock, irq_flags);
    return 0;
}

void synchronize_irq(unsigned int irq) {
    if (irq >= 16u) return;
    for (;;) {
        uint32_t active = 0;
        const uint64_t flags = dnl_spin_lock_irqsave(&irq_action_lock);
        for (uint32_t i = 0; i < DNL_IRQ_ACTIONS_PER_LINE; ++i)
            active += __atomic_load_n(&actions[irq][i].active,
                                      __ATOMIC_ACQUIRE);
        dnl_spin_unlock_irqrestore(&irq_action_lock, flags);
        if (!active) return;
        __asm__ volatile("pause");
    }
}

void free_irq(unsigned int irq, void *dev_id) {
    if (irq >= 16u) return;
    dnl_irq_action_t *removed = 0;
    uint64_t flags = dnl_spin_lock_irqsave(&irq_action_lock);
    for (uint32_t i = 0; i < DNL_IRQ_ACTIONS_PER_LINE; ++i) {
        dnl_irq_action_t *action = &actions[irq][i];
        if (action->handler && action->dev_id == dev_id) {
            action->handler = 0;
            action->dev_id = 0;
            action->flags = 0;
            removed = action;
            break;
        }
    }
    dnl_spin_unlock_irqrestore(&irq_action_lock, flags);
    if (!removed) return;

    while (__atomic_load_n(&removed->active, __ATOMIC_ACQUIRE) != 0u)
        __asm__ volatile("pause");

    flags = dnl_spin_lock_irqsave(&irq_action_lock);
    if (!irq_has_actions_locked(irq) && !handlers[irq])
        pic_mask_irq((uint8_t)irq);
    dnl_spin_unlock_irqrestore(&irq_action_lock, flags);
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

    dnl_irq_handler_t legacy_handler;
    dnl_irq_snapshot_t snapshot[DNL_IRQ_ACTIONS_PER_LINE];
    uint32_t snapshot_count = 0;
    const uint64_t flags = dnl_spin_lock_irqsave(&irq_action_lock);
    legacy_handler = handlers[irq];
    for (uint32_t i = 0; i < DNL_IRQ_ACTIONS_PER_LINE; ++i) {
        dnl_irq_action_t *action = &actions[irq][i];
        if (!action->handler) continue;
        __atomic_add_fetch(&action->active, 1u, __ATOMIC_ACQ_REL);
        snapshot[snapshot_count++] = (dnl_irq_snapshot_t) {
            .action = action,
            .handler = action->handler,
            .dev_id = action->dev_id
        };
    }
    dnl_spin_unlock_irqrestore(&irq_action_lock, flags);

    if (legacy_handler)
        legacy_handler();
    for (uint32_t i = 0; i < snapshot_count; ++i) {
        (void)snapshot[i].handler((int)irq, snapshot[i].dev_id);
        __atomic_sub_fetch(&snapshot[i].action->active, 1u,
                           __ATOMIC_RELEASE);
    }

    pic_send_eoi(irq);
    lapic_eoi();

    if (irq == 0u) {
        dnl_timer_tick(scheduler_ticks() + 1u);
        scheduler_tick();
    }
}
