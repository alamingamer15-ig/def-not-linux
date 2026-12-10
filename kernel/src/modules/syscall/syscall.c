#include "arch/x86_64/syscall.h"
#include "abi/linux_x86_64_syscalls.h"
#include "mm/uaccess.h"
#include "mm/vmm.h"
#include "proc/process.h"
#include "sched/task.h"
#include "arch/x86_64/pit.h"

#define COM1 0x3f8u
#define UART_RBR 0u
#define UART_THR 0u
#define UART_LSR 5u
#define LINUX_MAX_RW_COUNT 0x7ffff000ull

static inline uint8_t syscall_inb(uint16_t port) {
    uint8_t value;
    __asm__ volatile("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static inline void syscall_outb(uint16_t port, uint8_t value) {
    __asm__ volatile("outb %0, %1" : : "a"(value), "Nd"(port));
}

static void console_write(const char *data, size_t length) {
    for (size_t i = 0; i < length; ++i) {
        if (data[i] == '\n') {
            while ((syscall_inb(COM1 + UART_LSR) & 0x20u) == 0)
                __asm__ volatile("pause");
            syscall_outb(COM1 + UART_THR, '\r');
        }
        while ((syscall_inb(COM1 + UART_LSR) & 0x20u) == 0)
            __asm__ volatile("pause");
        syscall_outb(COM1 + UART_THR, (uint8_t)data[i]);
    }
}

static int64_t linux_sys_write(uint64_t fd, uint64_t user_buffer,
                              uint64_t count) {
    if (fd != 1u && fd != 2u)
        return -9; /* -EBADF */
    if (!count)
        return 0;
    if (count > LINUX_MAX_RW_COUNT)
        count = LINUX_MAX_RW_COUNT;
    if (user_buffer > UINT64_MAX - count)
        return -14; /* -EFAULT */

    dnl_address_space_t *space =
        process_get_address_space(process_current_pid());
    if (!space || vmm_user_range_valid(space, user_buffer, count, 0) != 0)
        return -14;

    char buffer[128];
    uint64_t written = 0;
    while (written < count) {
        size_t chunk = (size_t)(count - written);
        if (chunk > sizeof(buffer))
            chunk = sizeof(buffer);
        if (copy_from_user(space, buffer, user_buffer + written, chunk) != 0)
            return written ? (int64_t)written : -14;
        console_write(buffer, chunk);
        written += chunk;
    }
    return (int64_t)written;
}

static int64_t linux_sys_read(uint64_t fd, uint64_t user_buffer,
                             uint64_t count) {
    if (fd != 0u)
        return -9; /* -EBADF */
    if (!count)
        return 0;
    if (count > LINUX_MAX_RW_COUNT)
        count = LINUX_MAX_RW_COUNT;
    if (user_buffer > UINT64_MAX - count)
        return -14;

    dnl_address_space_t *space =
        process_get_address_space(process_current_pid());
    if (!space || vmm_user_range_valid(space, user_buffer, count, 1) != 0)
        return -14;

    uint64_t received = 0;
    while (received < count) {
        /* Initial stdin backend: blocking COM1 input, newline terminates read. */
        while ((syscall_inb(COM1 + UART_LSR) & 1u) == 0)
            __asm__ volatile("pause");
        uint8_t value = syscall_inb(COM1 + UART_RBR);
        if (value == '\r')
            value = '\n';
        if (copy_to_user(space, user_buffer + received, &value, 1u) != 0)
            return received ? (int64_t)received : -14;
        ++received;
        if (value == '\n')
            break;
    }
    return (int64_t)received;
}


#define LINUX_UTS_FIELD_LEN 65u
typedef struct {
    char sysname[LINUX_UTS_FIELD_LEN], nodename[LINUX_UTS_FIELD_LEN];
    char release[LINUX_UTS_FIELD_LEN], version[LINUX_UTS_FIELD_LEN];
    char machine[LINUX_UTS_FIELD_LEN], domainname[LINUX_UTS_FIELD_LEN];
} linux_utsname_t;
typedef struct { int64_t tv_sec; int64_t tv_nsec; } linux_timespec_t;
static int64_t linux_sys_getppid(void) {
    return (int64_t)process_get_parent_pid(process_current_pid());
}
static int64_t linux_sys_gettid(void) { return (int64_t)process_current_tid(); }
static int64_t linux_sys_uname(uint64_t user_name) {
    static const linux_utsname_t name = {
        "Linux", "def-not-linux", "7.2.0-dnl", "#1 SMP", "x86_64", "(none)"
    };
    dnl_address_space_t *space = process_get_address_space(process_current_pid());
    if (!space || copy_to_user(space, user_name, &name, sizeof(name)) != 0)
        return -14;
    return 0;
}
static int64_t linux_sys_getcpu(uint64_t user_cpu, uint64_t user_node) {
    dnl_address_space_t *space = process_get_address_space(process_current_pid());
    if (!space) return -14;
    const uint32_t cpu = scheduler_current_cpu_id(), node = 0;
    if (user_cpu && copy_to_user(space, user_cpu, &cpu, sizeof(cpu)) != 0)
        return -14;
    if (user_node && copy_to_user(space, user_node, &node, sizeof(node)) != 0)
        return -14;
    return 0;
}
static int64_t linux_sys_clock_gettime(int64_t clock_id, uint64_t user_timespec) {
    if (clock_id != 1) return -22;
    dnl_address_space_t *space = process_get_address_space(process_current_pid());
    if (!space) return -14;
    const uint64_t ticks = scheduler_ticks();
    const linux_timespec_t value = {
        (int64_t)(ticks / PIT_FREQUENCY),
        (int64_t)((ticks % PIT_FREQUENCY) * (1000000000ull / PIT_FREQUENCY))
    };
    return copy_to_user(space, user_timespec, &value, sizeof(value)) == 0 ? 0 : -14;
}
static int64_t linux_sys_nanosleep(uint64_t user_request, uint64_t user_remaining) {
    (void)user_remaining;
    dnl_address_space_t *space = process_get_address_space(process_current_pid());
    if (!space) return -14;
    linux_timespec_t request;
    if (copy_from_user(space, &request, user_request, sizeof(request)) != 0)
        return -14;
    if (request.tv_sec < 0 || request.tv_nsec < 0 ||
        request.tv_nsec >= 1000000000ll) return -22;
    const uint64_t seconds = (uint64_t)request.tv_sec;
    if (seconds > UINT64_MAX / PIT_FREQUENCY) return -22;
    uint64_t ticks = seconds * PIT_FREQUENCY;
    const uint64_t fractional =
        ((uint64_t)request.tv_nsec * PIT_FREQUENCY + 999999999ull) / 1000000000ull;
    if (ticks > UINT64_MAX - fractional) return -22;
    ticks += fractional;
    if (!ticks && (request.tv_sec || request.tv_nsec)) ticks = 1;
    if (!ticks) return 0;
    return scheduler_sleep_ticks(ticks) == 0 ? 0 : -4;
}

int64_t dnl_x86_64_syscall_dispatch(
    const dnl_x86_64_syscall_frame_t *frame) {
    if (!frame)
        return -38; /* -ENOSYS */

    switch ((uint32_t)frame->rax) {
    case DNL_LINUX_X86_64_NR_READ:
        return linux_sys_read(frame->rdi, frame->rsi, frame->rdx);
    case DNL_LINUX_X86_64_NR_WRITE:
        return linux_sys_write(frame->rdi, frame->rsi, frame->rdx);
    case DNL_LINUX_X86_64_NR_SCHED_YIELD:
        scheduler_yield();
        return 0;
    case DNL_LINUX_X86_64_NR_GETPID:
        return (int64_t)process_current_pid();
    case DNL_LINUX_X86_64_NR_GETPPID: return linux_sys_getppid();
    case DNL_LINUX_X86_64_NR_GETTID: return linux_sys_gettid();
    case DNL_LINUX_X86_64_NR_UNAME: return linux_sys_uname(frame->rdi);
    case DNL_LINUX_X86_64_NR_GETCPU: return linux_sys_getcpu(frame->rdi, frame->rsi);
    case DNL_LINUX_X86_64_NR_CLOCK_GETTIME:
        return linux_sys_clock_gettime((int64_t)frame->rdi, frame->rsi);
    case DNL_LINUX_X86_64_NR_NANOSLEEP:
        return linux_sys_nanosleep(frame->rdi, frame->rsi);
    case DNL_LINUX_X86_64_NR_EXIT_GROUP:
        process_exit_current((int)(frame->rdi & 0xffu));
        __builtin_unreachable();
    case DNL_LINUX_X86_64_NR_EXIT:
        return -38; /* Per-thread Linux exit semantics are not ready yet. */
    default:
        return -38; /* -ENOSYS */
    }
}
