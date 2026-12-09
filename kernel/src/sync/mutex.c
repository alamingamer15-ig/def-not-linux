#include "sync/mutex.h"

static uint64_t irq_save(void) {
    uint64_t flags;
    __asm__ volatile("pushfq; popq %0; cli" : "=r"(flags) : : "memory");
    return flags;
}
static void irq_restore(uint64_t flags) {
    if (flags & (1ull << 9)) __asm__ volatile("sti" ::: "memory");
}
void mutex_init(dnl_mutex_t *mutex) {
    if (!mutex) return;
    mutex->locked = 0;
    wait_queue_init(&mutex->waiters);
}
void mutex_lock(dnl_mutex_t *mutex) {
    if (!mutex) return;
    for (;;) {
        uint64_t flags = irq_save();
        if (!mutex->locked) {
            mutex->locked = 1;
            irq_restore(flags);
            return;
        }
        /* Enqueue and block with interrupts disabled to prevent lost wakeups. */
        if (wait_queue_sleep(&mutex->waiters) != 0) {
            irq_restore(flags);
            __asm__ volatile("pause");
        } else {
            irq_restore(flags);
        }
    }
}
void mutex_unlock(dnl_mutex_t *mutex) {
    if (!mutex) return;
    uint64_t flags = irq_save();
    mutex->locked = 0;
    (void)wait_queue_wake_one(&mutex->waiters);
    irq_restore(flags);
}
