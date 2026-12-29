    .section .text.entry
    .globl _start
_start:
    la   sp, __stack_top
    call main
spin:
    j spin