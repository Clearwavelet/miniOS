    .section .text.entry
    .globl _start
_start:
    /* programs run on the stack the kernel gave us; just call main */
    call main
spin:
    j spin