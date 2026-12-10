/* x86_64 ring-3 transition and a tiny position-independent user test. */
.section .text
.code64
.global dnl_x86_64_enter_user_mode
.type dnl_x86_64_enter_user_mode, @function
dnl_x86_64_enter_user_mode:
    cli
    cld
    movw $0x1b, %ax
    movw %ax, %ds
    movw %ax, %es
    xorw %ax, %ax
    movw %ax, %fs
    movw %ax, %gs
    pushq $0x1b
    pushq %rsi
    pushq $0x202
    pushq $0x23
    pushq %rdi
    iretq
.size dnl_x86_64_enter_user_mode, .-dnl_x86_64_enter_user_mode

.section .rodata.user_test,"a"
.balign 16
.global dnl_user_test_start
.global dnl_user_test_end
dnl_user_test_start:
    movq $0x12345678, -8(%rsp)
    movl $39, %eax
    syscall
    movabsq $0x0000000100001000, %rdi
    movl %eax, 4(%rdi)

    /* Linux write(1, message, 16). */
    movl $1, %edi
    leaq .Luser_write_message(%rip), %rsi
    movl $.Luser_write_message_end-.Luser_write_message, %edx
    movl $1, %eax
    syscall
    movabsq $0x0000000100001008, %rdi
    movl %eax, (%rdi)

    /* Linux getppid(110). */
    movl $110, %eax
    syscall
    movabsq $0x0000000100001000, %rdi
    movl %eax, 12(%rdi)

    /* Linux gettid(186). */
    movl $186, %eax
    syscall
    movabsq $0x0000000100001000, %rdi
    movl %eax, 16(%rdi)

    /* Linux uname(63). */
    movabsq $0x0000000100001100, %rdi
    movl $63, %eax
    syscall
    movabsq $0x0000000100001000, %rdi
    movl %eax, 20(%rdi)

    /* Linux getcpu(309). */
    movabsq $0x0000000100001180, %rdi
    leaq 4(%rdi), %rsi
    xorl %edx, %edx
    movl $309, %eax
    syscall
    movabsq $0x0000000100001000, %rdi
    movl %eax, 24(%rdi)
    movabsq $0x0000000100001180, %rsi
    movl (%rsi), %eax
    movl %eax, 28(%rdi)
    movl 4(%rsi), %eax
    movl %eax, 32(%rdi)

    /* Linux clock_gettime(CLOCK_MONOTONIC, ...). */
    movl $1, %edi
    movabsq $0x0000000100001200, %rsi
    movl $228, %eax
    syscall
    movabsq $0x0000000100001000, %rdi
    movl %eax, 36(%rdi)

    movabsq $0x0000000100001000, %rdi
1:
    incl (%rdi)
    pause
    jmp 1b
.Luser_write_message:
    .ascii "RING3: WRITE OK\n"
.Luser_write_message_end:
dnl_user_test_end:

.section .note.GNU-stack,"",@progbits
