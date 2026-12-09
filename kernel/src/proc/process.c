#include "proc/process.h"

#include "arch/x86_64/user_mode.h"
#include "mm/pmm.h"
#include "mm/vmm.h"
#include "sched/task.h"

#define PROCESS_MAX 16u

typedef enum {
    PROCESS_FREE = 0,
    PROCESS_RUNNING,
    PROCESS_EXITED
} process_state_t;

typedef struct {
    uint64_t pid;
    uint64_t parent_pid;
    uint64_t task_id;
    uint64_t kernel_stack_physical;
    uint64_t entry;
    uint64_t user_stack_top;
    int exit_status;
    process_state_t state;
    dnl_address_space_t address_space;
} process_t;

static process_t processes[PROCESS_MAX];
static uint64_t next_pid = DNL_PROCESS_KERNEL_PID + 1u;

static uint64_t irq_save(void) {
    uint64_t flags;
    __asm__ volatile("pushfq; popq %0; cli" : "=r"(flags) : : "memory");
    return flags;
}

static void irq_restore(uint64_t flags) {
    if (flags & (1ull << 9))
        __asm__ volatile("sti" ::: "memory");
}

static process_t *find_process(uint64_t pid) {
    if (!pid)
        return 0;
    for (uint32_t i = 0; i < PROCESS_MAX; ++i)
        if (processes[i].state != PROCESS_FREE && processes[i].pid == pid)
            return &processes[i];
    return 0;
}

static void clear_process(process_t *process) {
    if (!process)
        return;
    process->pid = 0;
    process->parent_pid = 0;
    process->task_id = 0;
    process->kernel_stack_physical = 0;
    process->entry = 0;
    process->user_stack_top = 0;
    process->exit_status = 0;
    process->state = PROCESS_FREE;
    process->address_space.root_physical = 0;
    process->address_space.region_count = 0;
    process->address_space.reserved = 0;
}

static _Noreturn void process_task_entry(void *argument) {
    process_t *process = (process_t *)argument;
    if (!process || process->state != PROCESS_RUNNING ||
        !process->address_space.root_physical)
        for (;;) __asm__ volatile("cli; hlt");
    dnl_x86_64_enter_user_mode(process->entry, process->user_stack_top);
}

int process_init(void) {
    const uint64_t flags = irq_save();
    for (uint32_t i = 0; i < PROCESS_MAX; ++i)
        clear_process(&processes[i]);
    processes[0].pid = DNL_PROCESS_KERNEL_PID;
    processes[0].parent_pid = 0;
    processes[0].state = PROCESS_RUNNING;
    next_pid = DNL_PROCESS_KERNEL_PID + 1u;
    irq_restore(flags);
    return 0;
}

int process_create_user(uint64_t parent_pid, const uint8_t *image,
                        uint64_t image_size, uint8_t priority,
                        uint64_t *pid_out) {
    if (!image || !image_size || image_size > DNL_PAGE_SIZE || !pid_out)
        return -1;

    const uint64_t flags = irq_save();
    process_t *parent = find_process(parent_pid);
    if (!parent || parent->state != PROCESS_RUNNING) {
        irq_restore(flags);
        return -1;
    }

    process_t *process = 0;
    for (uint32_t i = 1; i < PROCESS_MAX; ++i) {
        if (processes[i].state == PROCESS_FREE) {
            process = &processes[i];
            break;
        }
    }
    if (!process) {
        irq_restore(flags);
        return -1;
    }
    clear_process(process);
    process->pid = next_pid++;
    process->parent_pid = parent_pid;
    process->state = PROCESS_RUNNING;
    process->entry = DNL_USER_VIRTUAL_BASE;
    process->user_stack_top = DNL_USER_VIRTUAL_BASE + 3u * DNL_PAGE_SIZE;

    const uint64_t code_page = pmm_alloc_page();
    process->kernel_stack_physical = pmm_alloc_page();
    if (!code_page || !process->kernel_stack_physical) {
        if (code_page) (void)pmm_free_page(code_page);
        if (process->kernel_stack_physical)
            (void)pmm_free_page(process->kernel_stack_physical);
        clear_process(process);
        irq_restore(flags);
        return -1;
    }

    volatile uint64_t *zero = (volatile uint64_t *)(uintptr_t)code_page;
    for (uint32_t i = 0; i < 512u; ++i)
        zero[i] = 0;
    uint8_t *destination = (uint8_t *)(uintptr_t)code_page;
    for (uint64_t i = 0; i < image_size; ++i)
        destination[i] = image[i];

    if (vmm_address_space_create(&process->address_space) != 0 ||
        vmm_address_space_map_page(&process->address_space,
            DNL_USER_VIRTUAL_BASE, code_page,
            DNL_VM_PRESENT | DNL_VM_USER | DNL_VM_EXECUTABLE | DNL_VM_OWNED) != 0 ||
        vmm_address_space_add_region(&process->address_space,
            DNL_USER_VIRTUAL_BASE + DNL_PAGE_SIZE, DNL_PAGE_SIZE,
            DNL_VM_USER | DNL_VM_WRITABLE | DNL_VM_DEMAND_ZERO) != 0 ||
        vmm_address_space_add_region(&process->address_space,
            DNL_USER_VIRTUAL_BASE + 2u * DNL_PAGE_SIZE, DNL_PAGE_SIZE,
            DNL_VM_USER | DNL_VM_WRITABLE | DNL_VM_DEMAND_ZERO) != 0) {
        if (process->address_space.root_physical)
            vmm_address_space_destroy(&process->address_space);
        else
            (void)pmm_free_page(code_page);
        (void)pmm_free_page(process->kernel_stack_physical);
        clear_process(process);
        irq_restore(flags);
        return -1;
    }

    const int task_id = scheduler_create_task(process_task_entry, process,
                                               priority, 1ull);
    if (task_id < 0 ||
        scheduler_configure_task((uint64_t)task_id, &process->address_space,
            process->kernel_stack_physical + DNL_PAGE_SIZE) != 0) {
        if (task_id > 0)
            (void)scheduler_terminate_task((uint64_t)task_id);
        vmm_address_space_destroy(&process->address_space);
        (void)pmm_free_page(process->kernel_stack_physical);
        clear_process(process);
        irq_restore(flags);
        return -1;
    }

    process->task_id = (uint64_t)task_id;
    *pid_out = process->pid;
    irq_restore(flags);
    return 0;
}

int process_terminate(uint64_t pid, int exit_status) {
    if (!pid || pid == DNL_PROCESS_KERNEL_PID)
        return -1;
    const uint64_t flags = irq_save();
    process_t *process = find_process(pid);
    if (!process || process->state != PROCESS_RUNNING ||
        scheduler_terminate_task(process->task_id) != 0) {
        irq_restore(flags);
        return -1;
    }

    vmm_address_space_destroy(&process->address_space);
    if (process->kernel_stack_physical)
        (void)pmm_free_page(process->kernel_stack_physical);
    process->kernel_stack_physical = 0;
    process->task_id = 0;
    process->state = PROCESS_EXITED;
    process->exit_status = exit_status;

    /* Reparent live children to the kernel reaper before the parent disappears. */
    for (uint32_t i = 1; i < PROCESS_MAX; ++i) {
        if (processes[i].state != PROCESS_FREE &&
            processes[i].parent_pid == pid)
            processes[i].parent_pid = DNL_PROCESS_KERNEL_PID;
    }

    process_t *parent = find_process(process->parent_pid);
    if (!parent || parent->state != PROCESS_RUNNING)
        clear_process(process);

    irq_restore(flags);
    return 0;
}

int process_wait(uint64_t parent_pid, uint64_t child_pid, int *exit_status) {
    if (!parent_pid || !child_pid || !exit_status)
        return -1;
    const uint64_t flags = irq_save();
    process_t *parent = find_process(parent_pid);
    process_t *child = find_process(child_pid);
    if (!parent || parent->state != PROCESS_RUNNING || !child ||
        child->parent_pid != parent_pid) {
        irq_restore(flags);
        return -1;
    }
    if (child->state == PROCESS_RUNNING) {
        irq_restore(flags);
        return DNL_PROCESS_WAIT_RUNNING;
    }
    *exit_status = child->exit_status;
    clear_process(child);
    irq_restore(flags);
    return 0;
}

int process_read_u32(uint64_t pid, uint64_t user_address, uint32_t *value) {
    if (!value)
        return -1;
    const uint64_t flags = irq_save();
    process_t *process = find_process(pid);
    if (!process || process->state != PROCESS_RUNNING ||
        vmm_user_range_valid(&process->address_space, user_address,
                             sizeof(uint32_t), 0) != 0) {
        irq_restore(flags);
        return -1;
    }
    const uint64_t physical =
        vmm_address_space_translate(&process->address_space, user_address);
    if (!physical) {
        irq_restore(flags);
        return -1;
    }
    *value = *(volatile uint32_t *)(uintptr_t)physical;
    irq_restore(flags);
    return 0;
}
