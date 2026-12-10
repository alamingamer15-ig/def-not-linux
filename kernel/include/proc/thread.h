#ifndef DNL_PROC_THREAD_H
#define DNL_PROC_THREAD_H

#include <stdint.h>

#define DNL_THREAD_MAX 16u

typedef void (*dnl_thread_entry_t)(void *argument);

int dnl_thread_create(uint64_t owner_pid, dnl_thread_entry_t entry,
                      void *argument, uint8_t priority, uint64_t *tid_out);
int dnl_thread_join(uint64_t tid, int *exit_code);
int dnl_thread_terminate(uint64_t tid);
void dnl_thread_terminate_process(uint64_t owner_pid);
uint32_t dnl_thread_count(uint64_t owner_pid);
uint64_t dnl_thread_owner_pid(uint64_t tid);

#endif
