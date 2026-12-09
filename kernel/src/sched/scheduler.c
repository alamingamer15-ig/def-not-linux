#include "sched/task.h"
#include "cpu/scheduler.h"
#include "mm/pmm.h"

static dnl_task_t tasks[DNL_TASK_MAX];
static dnl_task_t bootstrap_task;
static dnl_task_t *current_task;
static dnl_task_t *retired_task;
static uint64_t next_task_id;
static uint64_t tick_count;
static uint64_t created_count;
static uint64_t completed_count;
static uint32_t scan_cursor;

extern void dnl_x86_64_context_switch(uint64_t *old_stack, uint64_t new_stack);

static uint64_t irq_save(void) {
    uint64_t flags;
    __asm__ volatile("pushfq; popq %0; cli" : "=r"(flags) : : "memory");
    return flags;
}

static void irq_restore(uint64_t flags) {
    if (flags & (1ull << 9))
        __asm__ volatile("sti" ::: "memory");
}

static void reclaim_retired_stack(void) {
    if (retired_task && retired_task->stack_physical) {
        (void)pmm_free_page(retired_task->stack_physical);
        retired_task->stack_physical = 0;
        retired_task->saved_stack_pointer = 0;
        retired_task->entry = 0;
        retired_task->argument = 0;
        retired_task->state = DNL_TASK_UNUSED;
        retired_task = 0;
    }
}

void scheduler_init(void) {
    const uint64_t flags = irq_save();
    for (uint32_t i = 0; i < DNL_TASK_MAX; ++i) {
        tasks[i].state = DNL_TASK_UNUSED;
        tasks[i].stack_physical = 0;
        tasks[i].saved_stack_pointer = 0;
    }

    bootstrap_task.id = 0;
    bootstrap_task.state = DNL_TASK_RUNNING;
    bootstrap_task.priority = DNL_TASK_PRIORITY_IDLE;
    bootstrap_task.cpu_id = 0;
    bootstrap_task.affinity = 1;
    bootstrap_task.stack_physical = 0;
    bootstrap_task.saved_stack_pointer = 0;
    bootstrap_task.entry = 0;
    bootstrap_task.argument = 0;

    current_task = &bootstrap_task;
    retired_task = 0;
    next_task_id = 1;
    tick_count = 0;
    created_count = 0;
    completed_count = 0;
    scan_cursor = 0;
    irq_restore(flags);
}

int scheduler_create_task(dnl_task_entry_t entry, void *argument,
                          uint8_t priority, uint64_t affinity) {
    if (!entry)
        return -1;

    const uint64_t flags = irq_save();
    int slot = -1;
    for (uint32_t i = 0; i < DNL_TASK_MAX; ++i) {
        if (tasks[i].state == DNL_TASK_UNUSED) {
            slot = (int)i;
            break;
        }
    }
    if (slot < 0) {
        irq_restore(flags);
        return -1;
    }

    const int cpu = cpu_scheduler_choose(affinity ? affinity : 1ull);
    if (cpu < 0) {
        irq_restore(flags);
        return -1;
    }

    const uint64_t stack = pmm_alloc_page();
    if (!stack) {
        irq_restore(flags);
        return -1;
    }

    dnl_task_t *task = &tasks[slot];
    task->id = next_task_id++;
    task->state = DNL_TASK_READY;
    task->priority = priority;
    task->cpu_id = (uint8_t)cpu;
    task->affinity = affinity ? affinity : 1ull;
    task->stack_physical = stack;
    task->entry = entry;
    task->argument = argument;

    /*
     * context_switch.S pops six callee-saved registers and then RETs.
     * The synthetic frame makes that RET enter the trampoline with the
     * SysV AMD64 function-entry alignment (RSP % 16 == 8).
     */
    uintptr_t stack_top = (uintptr_t)stack + DNL_TASK_STACK_SIZE - sizeof(uint64_t);
    uint64_t *initial = (uint64_t *)stack_top;
    initial -= 7;
    for (uint32_t i = 0; i < 6; ++i)
        initial[i] = 0;
    initial[6] = (uint64_t)(uintptr_t)scheduler_task_trampoline;
    task->saved_stack_pointer = (uint64_t)(uintptr_t)initial;

    ++created_count;
    const int id = (int)task->id;
    irq_restore(flags);
    return id;
}

static dnl_task_t *choose_next(void) {
    dnl_task_t *selected = 0;
    uint8_t best_priority = 0;

    for (uint32_t offset = 0; offset < DNL_TASK_MAX; ++offset) {
        const uint32_t index = (scan_cursor + offset) % DNL_TASK_MAX;
        dnl_task_t *candidate = &tasks[index];
        if (candidate->state != DNL_TASK_READY)
            continue;
        if (!selected || candidate->priority > best_priority) {
            selected = candidate;
            best_priority = candidate->priority;
        }
    }

    if (selected) {
        scan_cursor = (uint32_t)(selected - tasks + 1u) % DNL_TASK_MAX;
        return selected;
    }

    return &bootstrap_task;
}

void scheduler_tick(void) {
    if (!current_task)
        return;

    ++tick_count;
    reclaim_retired_stack();

    dnl_task_t *previous = current_task;
    if (previous->state == DNL_TASK_RUNNING)
        previous->state = DNL_TASK_READY;

    if (previous != &bootstrap_task &&
        previous->state == DNL_TASK_TERMINATED &&
        previous->stack_physical)
        retired_task = previous;

    dnl_task_t *next = choose_next();
    next->state = DNL_TASK_RUNNING;
    current_task = next;

    if (next != previous)
        dnl_x86_64_context_switch(&previous->saved_stack_pointer,
                                  next->saved_stack_pointer);
}

uint64_t scheduler_ticks(void) { return tick_count; }
uint64_t scheduler_task_count(void) { return created_count; }
uint64_t scheduler_completed_count(void) { return completed_count; }
uint64_t scheduler_current_id(void) { return current_task ? current_task->id : 0; }

_Noreturn void scheduler_task_trampoline(void) {
    /* New tasks start outside an IRET frame, so enable IRQs explicitly. */
    __asm__ volatile("sti" ::: "memory");

    dnl_task_t *task = current_task;
    if (task && task->entry)
        task->entry(task->argument);

    const uint64_t flags = irq_save();
    if (current_task && current_task != &bootstrap_task &&
        current_task->state == DNL_TASK_RUNNING) {
        current_task->state = DNL_TASK_TERMINATED;
        ++completed_count;
    }
    irq_restore(flags);

    /* A timer interrupt switches away; the stack is reclaimed on a later tick. */
    for (;;) {
        __asm__ volatile("sti; hlt" ::: "memory");
    }
}
