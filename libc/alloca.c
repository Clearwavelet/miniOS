/*
 * alloca() for miniOS.
 *
 * A C body like `return __builtin_alloca(n);` is wrong: the block belongs to
 * alloca()'s own frame and is dead the instant it returns (gcc warns about
 * exactly that).  BusyBox's hush and getopt32 call alloca() for real, so this
 * is the ABI version: the callee lowers sp - it is *not* restored on return -
 * keeps it 16-byte aligned, and hands the new sp back to the caller, which is
 * what glibc's riscv64 __alloca does.
 */
__asm__(
    ".globl alloca\n"
    ".type alloca, @function\n"
"alloca:\n"
    "   sub  sp, sp, a0\n"      /* lower sp to make room for n bytes */
    "   li   t0, -16\n"
    "   and  sp, sp, t0\n"      /* keep the stack 16-byte aligned */
    "   mv   a0, sp\n"          /* pointer to the new scratch area */
    "   ret\n"
);
