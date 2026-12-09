#ifndef DNL_SCHED_TASK_H
#define DNL_SCHED_TASK_H

#include <stdint.h>

#define DNL_TASK_MAX 16u
#define DNL_TASK_STACK_SIZE 4096u
#define DNL_TASK_PRIORITY_IDLE 0u
#define DNL_TASK_PRIORITY_NORMAL 1u

typedef enum {
    DNL_TASK_UNUSED = 0,
    DNL_TASK_READY,
    DNL_TASK_RUNNING,
    DNL_TASK_BLOCKED,
    DNL_TASK_TERMINATED
} dnl_task_state_t;

typedef void (*dnl_task_entry_t)(void *argument);

typedef struct {
    uint64_t id;
    dnl_task_state_t state;
    uint8_t priority;
    uint8_t cpu_id;
    uint64_t affinity;
    uint64_t stack_physical;
    uint64_t saved_stack_pointer;
    uint64_t wake_deadline;
    dnl_task_entry_t entry;
    void *argument;
} dnl_task_t;

void scheduler_init(void);
int scheduler_create_task(dnl_task_entry_t entry, void *argument,
                          uint8_t priority, uint64_t affinity);
void scheduler_tick(void);
int scheduler_block_current(void);
int scheduler_wake(uint64_t task_id);
int scheduler_sleep_ticks(uint64_t ticks);
void scheduler_yield(void);
uint64_t scheduler_current_id(void);
uint64_t scheduler_ticks(void);
uint64_t scheduler_task_count(void);
uint64_t scheduler_completed_count(void);
uint64_t scheduler_reaped_count(void);
int scheduler_terminate_task(uint64_t task_id);
_Noreturn void scheduler_task_trampoline(void);

#endif
