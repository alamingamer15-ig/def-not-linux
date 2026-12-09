#include "sync/wait_queue.h"
#include "sched/task.h"

static uint64_t irq_save(void) {
    uint64_t flags;
    __asm__ volatile("pushfq; popq %0; cli" : "=r"(flags) : : "memory");
    return flags;
}
static void irq_restore(uint64_t flags) {
    if (flags & (1ull << 9)) __asm__ volatile("sti" ::: "memory");
}
void wait_queue_init(dnl_wait_queue_t *queue) {
    if (!queue) return;
    uint64_t flags = irq_save();
    queue->head = 0;
    queue->count = 0;
    irq_restore(flags);
}
int wait_queue_sleep(dnl_wait_queue_t *queue) {
    if (!queue || queue->count >= DNL_WAIT_QUEUE_CAPACITY) return -1;
    uint64_t flags = irq_save();
    uint64_t id = scheduler_current_id();
    if (!id || queue->count >= DNL_WAIT_QUEUE_CAPACITY) {
        irq_restore(flags);
        return -1;
    }
    uint32_t tail = (queue->head + queue->count) % DNL_WAIT_QUEUE_CAPACITY;
    queue->task_ids[tail] = id;
    ++queue->count;
    int result = scheduler_block_current();
    irq_restore(flags);
    return result;
}
int wait_queue_wake_one(dnl_wait_queue_t *queue) {
    if (!queue) return -1;
    uint64_t flags = irq_save();
    if (!queue->count) { irq_restore(flags); return -1; }
    uint64_t id = queue->task_ids[queue->head];
    queue->head = (queue->head + 1u) % DNL_WAIT_QUEUE_CAPACITY;
    --queue->count;
    int result = scheduler_wake(id);
    irq_restore(flags);
    return result;
}
uint32_t wait_queue_wake_all(dnl_wait_queue_t *queue) {
    if (!queue) return 0;
    uint32_t woken = 0;
    while (wait_queue_wake_one(queue) == 0) ++woken;
    return woken;
}
