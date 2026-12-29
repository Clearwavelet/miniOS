/*
 * crt0.S - freestanding entry point for miniOS user programs.
 *
 * The kernel's ELF loader enters the program at `entry` with a fresh
 * stack.  By convention execve() stores argc in a0 and the argv array
 * address in a1 (see kernel/proc.c SYS_EXECVE), so main() receives
 * them per the C ABI and the return value becomes the exit status.
 */
    .section .text.entry
    .globl _start
_start:
    mv   t0, a2              /* save envp before clobbering */
    la   t1, environ
    sd   t0, 0(t1)
    call main                 /* a0/a1 already hold argc/argv */
    li   a7, 93               /* SYS_EXIT */
    ecall
1:  j   1b
