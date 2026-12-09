#ifndef DNL_PROC_PROCESS_H
#define DNL_PROC_PROCESS_H

#include <stdint.h>
#include "exec/elf64.h"

#ifdef __cplusplus
extern "C" {
#ifdef __cplusplus
}
#endif

#endif

#define DNL_PROCESS_KERNEL_PID 1ull
#define DNL_PROCESS_WAIT_RUNNING 1

int process_init(void);
int process_create_user(uint64_t parent_pid, const uint8_t *image,
                        uint64_t image_size, uint8_t priority,
                        uint64_t *pid_out);
int process_create_user_elf(uint64_t parent_pid, const uint8_t *image,
                            uint64_t image_size,
                            const dnl_elf64_load_segment_t *segments,
                            uint32_t segment_count, uint64_t entry,
                            uint8_t priority, uint64_t *pid_out);
int process_terminate(uint64_t pid, int exit_status);
int process_wait(uint64_t parent_pid, uint64_t child_pid, int *exit_status);
int process_read_u32(uint64_t pid, uint64_t user_address, uint32_t *value);

#endif
