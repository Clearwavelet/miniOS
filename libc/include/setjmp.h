#ifndef _SETJMP_H
#define _SETJMP_H
#ifdef __cplusplus
extern "C" {
#endif

typedef long jmp_buf[16];

extern int setjmp(jmp_buf env);
extern void longjmp(jmp_buf env, int val);

typedef struct __jmp_buf_tag { long __jb[16]; int __mask_was_saved; long __saved_mask[16]; } sigjmp_buf;
extern int sigsetjmp(sigjmp_buf env, int savmsk);
extern void siglongjmp(sigjmp_buf env, int val);
#define __sigsetjmp(env, savmsk) sigsetjmp(env, savmsk)
#ifdef __cplusplus
}
#endif
#endif
