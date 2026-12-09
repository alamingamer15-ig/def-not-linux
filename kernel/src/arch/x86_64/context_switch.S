/* Explicit cooperative context primitive for future blocking/yield paths.
 * Preemptive switching currently returns an interrupt-frame pointer from C
 * and restores it in isr.S, so this routine is not yet on the hot path.
 */
.section .text
.code64
.global dnl_x86_64_context_switch
.type dnl_x86_64_context_switch, @function
dnl_x86_64_context_switch:
    /* rdi = address of old RSP slot, rsi = new RSP */
    pushq %rbp
    pushq %rbx
    pushq %r12
    pushq %r13
    pushq %r14
    pushq %r15
    movq %rsp, (%rdi)
    movq %rsi, %rsp
    popq %r15
    popq %r14
    popq %r13
    popq %r12
    popq %rbx
    popq %rbp
    ret
.size dnl_x86_64_context_switch, .-dnl_x86_64_context_switch
