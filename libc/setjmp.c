/* setjmp/longjmp for miniOS libc: saves sp, ra and callee-saved regs. */
#include <setjmp.h>

int setjmp(jmp_buf env)
{
    asm volatile(
        "sd  sp,   0(%0)\n\t"
        "sd  ra,   8(%0)\n\t"
        "sd  s0,  16(%0)\n\t"
        "sd  s1,  24(%0)\n\t"
        "sd  s2,  32(%0)\n\t"
        "sd  s3,  40(%0)\n\t"
        "sd  s4,  48(%0)\n\t"
        "sd  s5,  56(%0)\n\t"
        "sd  s6,  64(%0)\n\t"
        "sd  s7,  72(%0)\n\t"
        "sd  s8,  80(%0)\n\t"
        "sd  s9,  88(%0)\n\t"
        "sd  s10, 96(%0)\n\t"
        "sd  s11, 104(%0)\n\t"
        :
        : "r"(env)
        : "memory");
    return 0;
}

void longjmp(jmp_buf env, int val)
{
    asm volatile(
        "ld  sp,   0(%0)\n\t"
        "ld  ra,   8(%0)\n\t"
        "ld  s0,  16(%0)\n\t"
        "ld  s1,  24(%0)\n\t"
        "ld  s2,  32(%0)\n\t"
        "ld  s3,  40(%0)\n\t"
        "ld  s4,  48(%0)\n\t"
        "ld  s5,  56(%0)\n\t"
        "ld  s6,  64(%0)\n\t"
        "ld  s7,  72(%0)\n\t"
        "ld  s8,  80(%0)\n\t"
        "ld  s9,  88(%0)\n\t"
        "ld  s10, 96(%0)\n\t"
        "ld  s11, 104(%0)\n\t"
        "mv  a0, %1\n\t"
        "jr  ra\n\t"
        :
        : "r"(env), "r"(val)
        : "memory");
    __builtin_unreachable();
}