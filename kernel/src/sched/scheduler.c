#include "sched/task.h"
#include "cpu/scheduler.h"
#include "mm/pmm.h"
#include "mm/vmm.h"
#include "arch/x86_64/gdt.h"

static dnl_task_t tasks[DNL_TASK_MAX];
static dnl_task_t bootstrap_task;
static dnl_task_t *current_task;
static uint64_t next_task_id, tick_count, created_count, completed_count, reaped_count;
static uint32_t scan_cursor;

extern void dnl_x86_64_context_switch(uint64_t *old_stack, uint64_t new_stack);
extern uint8_t boot_stack_top[];

static uint64_t irq_save(void) {
    uint64_t flags;
    __asm__ volatile("pushfq; popq %0; cli" : "=r"(flags) : : "memory");
    return flags;
}
static void irq_restore(uint64_t flags) {
    if (flags & (1ull << 9))
        __asm__ volatile("sti" ::: "memory");
}
static void reclaim_terminated_tasks(void) {
    for (uint32_t i = 0; i < DNL_TASK_MAX; ++i) {
        dnl_task_t *task = &tasks[i];
        if (task == current_task || task->state != DNL_TASK_TERMINATED ||
            !task->stack_physical)
            continue;

        if (pmm_free_page(task->stack_physical) != 0)
            continue;
        task->id = 0;
        task->stack_physical = 0;
        task->privilege_stack_top = 0;
        task->saved_stack_pointer = 0;
        task->address_space = 0;
        task->entry = 0;
        task->argument = 0;
        task->wake_deadline = 0;
        task->state = DNL_TASK_UNUSED;
        ++reaped_count;
    }
}
static dnl_task_t *choose_next(void) {
    dnl_task_t *selected = 0;
    uint8_t best_priority = 0;
    for (uint32_t n = 0; n < DNL_TASK_MAX; ++n) {
        uint32_t i = (scan_cursor + n) % DNL_TASK_MAX;
        dnl_task_t *candidate = &tasks[i];
        if (candidate->state != DNL_TASK_READY) continue;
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
/* Caller has interrupts disabled. */
static void switch_from_current(void) {
    dnl_task_t *previous = current_task;
    dnl_task_t *next = choose_next();
    next->state = DNL_TASK_RUNNING;
    current_task = next;
    if (next != previous) {
        const uint64_t kernel_stack_top = next->privilege_stack_top
            ? next->privilege_stack_top
            : (next->stack_physical
                ? next->stack_physical + DNL_TASK_STACK_SIZE
                : (uint64_t)(uintptr_t)boot_stack_top);
        gdt_set_kernel_stack(kernel_stack_top);
        if (next->address_space) {
            if (vmm_address_space_activate(next->address_space) != 0)
                for (;;) __asm__ volatile("cli; hlt");
        } else {
            vmm_activate_kernel();
        }
        dnl_x86_64_context_switch(&previous->saved_stack_pointer,
                                  next->saved_stack_pointer);
    }
}

void scheduler_init(void) {
    uint64_t flags = irq_save();
    for (uint32_t i = 0; i < DNL_TASK_MAX; ++i) {
        tasks[i].state = DNL_TASK_UNUSED;
        tasks[i].stack_physical = 0;
        tasks[i].privilege_stack_top = 0;
        tasks[i].saved_stack_pointer = 0;
        tasks[i].address_space = 0;
        tasks[i].wake_deadline = 0;
    }
    bootstrap_task.id = 0;
    bootstrap_task.state = DNL_TASK_RUNNING;
    bootstrap_task.priority = DNL_TASK_PRIORITY_IDLE;
    bootstrap_task.cpu_id = 0;
    bootstrap_task.affinity = 1;
    bootstrap_task.stack_physical = 0;
    bootstrap_task.privilege_stack_top = (uint64_t)(uintptr_t)boot_stack_top;
    bootstrap_task.saved_stack_pointer = 0;
    bootstrap_task.address_space = 0;
    bootstrap_task.wake_deadline = 0;
    bootstrap_task.entry = 0;
    bootstrap_task.argument = 0;
    current_task = &bootstrap_task;
    next_task_id = 1;
    tick_count = created_count = completed_count = reaped_count = 0;
    scan_cursor = 0;
    irq_restore(flags);
}

int scheduler_create_task(dnl_task_entry_t entry, void *argument,
                          uint8_t priority, uint64_t affinity) {
    if (!entry) return -1;
    uint64_t flags = irq_save();
    int slot = -1;
    for (uint32_t i = 0; i < DNL_TASK_MAX; ++i)
        if (tasks[i].state == DNL_TASK_UNUSED) { slot = (int)i; break; }
    if (slot < 0) { irq_restore(flags); return -1; }
    int cpu = cpu_scheduler_choose(affinity ? affinity : 1ull);
    if (cpu < 0) { irq_restore(flags); return -1; }
    uint64_t stack = pmm_alloc_page();
    if (!stack) { irq_restore(flags); return -1; }

    dnl_task_t *task = &tasks[slot];
    task->id = next_task_id++;
    task->state = DNL_TASK_READY;
    task->priority = priority;
    task->cpu_id = (uint8_t)cpu;
    task->affinity = affinity ? affinity : 1ull;
    task->stack_physical = stack;
    task->privilege_stack_top = stack + DNL_TASK_STACK_SIZE;
    task->address_space = 0;
    task->entry = entry;
    task->argument = argument;
    task->wake_deadline = 0;

    uintptr_t top = (uintptr_t)stack + DNL_TASK_STACK_SIZE - sizeof(uint64_t);
    uint64_t *initial = (uint64_t *)top - 7;
    for (uint32_t i = 0; i < 6; ++i) initial[i] = 0;
    initial[6] = (uint64_t)(uintptr_t)scheduler_task_trampoline;
    task->saved_stack_pointer = (uint64_t)(uintptr_t)initial;
    ++created_count;
    int id = (int)task->id;
    irq_restore(flags);
    return id;
}

void scheduler_tick(void) {
    if (!current_task) return;
    ++tick_count;
    for (uint32_t i = 0; i < DNL_TASK_MAX; ++i) {
        dnl_task_t *task = &tasks[i];
        if (task->state == DNL_TASK_BLOCKED && task->wake_deadline &&
            tick_count >= task->wake_deadline) {
            task->wake_deadline = 0;
            task->state = DNL_TASK_READY;
        }
    }
    reclaim_terminated_tasks();
    if (current_task->state == DNL_TASK_RUNNING)
        current_task->state = DNL_TASK_READY;
    switch_from_current();
}

int scheduler_block_current(void) {
    uint64_t flags = irq_save();
    if (!current_task || current_task == &bootstrap_task ||
        current_task->state != DNL_TASK_RUNNING) {
        irq_restore(flags);
        return -1;
    }
    current_task->state = DNL_TASK_BLOCKED;
    current_task->wake_deadline = 0;
    switch_from_current();
    irq_restore(flags);
    return 0;
}

int scheduler_wake(uint64_t task_id) {
    if (!task_id) return -1;
    uint64_t flags = irq_save();
    for (uint32_t i = 0; i < DNL_TASK_MAX; ++i) {
        if (tasks[i].id == task_id && tasks[i].state == DNL_TASK_BLOCKED &&
            tasks[i].wake_deadline == 0) {
            tasks[i].state = DNL_TASK_READY;
            irq_restore(flags);
            return 0;
        }
    }
    irq_restore(flags);
    return -1;
}

int scheduler_sleep_ticks(uint64_t ticks) {
    if (!ticks) { scheduler_yield(); return 0; }
    uint64_t flags = irq_save();
    if (!current_task || current_task == &bootstrap_task ||
        current_task->state != DNL_TASK_RUNNING) {
        irq_restore(flags);
        return -1;
    }
    current_task->wake_deadline = tick_count + ticks;
    current_task->state = DNL_TASK_BLOCKED;
    switch_from_current();
    irq_restore(flags);
    return 0;
}

void scheduler_yield(void) {
    uint64_t flags = irq_save();
    if (current_task && current_task->state == DNL_TASK_RUNNING) {
        current_task->state = DNL_TASK_READY;
        switch_from_current();
    }
    irq_restore(flags);
}

uint64_t scheduler_current_id(void) { return current_task ? current_task->id : 0; }
uint64_t scheduler_ticks(void) { return tick_count; }
uint64_t scheduler_task_count(void) { return created_count; }
uint64_t scheduler_completed_count(void) { return completed_count; }
uint64_t scheduler_reaped_count(void) { return reaped_count; }

int scheduler_configure_task(uint64_t task_id, dnl_address_space_t *space,
                             uint64_t kernel_stack_top) {
    if (!task_id || !kernel_stack_top ||
        (kernel_stack_top & 0x0full) ||
        (space && !space->root_physical))
        return -1;
    const uint64_t flags = irq_save();
    for (uint32_t i = 0; i < DNL_TASK_MAX; ++i) {
        dnl_task_t *task = &tasks[i];
        if (task->id != task_id)
            continue;
        if (task->state != DNL_TASK_READY) {
            irq_restore(flags);
            return -1;
        }
        task->address_space = space;
        task->privilege_stack_top = kernel_stack_top;
        irq_restore(flags);
        return 0;
    }
    irq_restore(flags);
    return -1;
}

int scheduler_terminate_task(uint64_t task_id) {
    if (!task_id)
        return -1;
    const uint64_t flags = irq_save();
    for (uint32_t i = 0; i < DNL_TASK_MAX; ++i) {
        dnl_task_t *task = &tasks[i];
        if (task->id != task_id)
            continue;
        if (task == current_task ||
            (task->state != DNL_TASK_READY && task->state != DNL_TASK_BLOCKED)) {
            irq_restore(flags);
            return -1;
        }
        task->state = DNL_TASK_TERMINATED;
        task->wake_deadline = 0;
        ++completed_count;
        irq_restore(flags);
        return 0;
    }
    irq_restore(flags);
    return -1;
}

_Noreturn void scheduler_task_trampoline(void) {
    __asm__ volatile("sti" ::: "memory");
    dnl_task_t *task = current_task;
    if (task && task->entry) task->entry(task->argument);
    uint64_t flags = irq_save();
    if (current_task && current_task != &bootstrap_task &&
        current_task->state == DNL_TASK_RUNNING) {
        current_task->state = DNL_TASK_TERMINATED;
        ++completed_count;
    }
    irq_restore(flags);
    for (;;) __asm__ volatile("sti; hlt" ::: "memory");
}
