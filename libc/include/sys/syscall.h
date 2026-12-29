#ifndef _SYS_SYSCALL_H
#define _SYS_SYSCALL_H
#ifdef __cplusplus
extern "C" {
#endif
#include <unistd.h>
long syscall(long num, ...);
#ifdef __cplusplus
}
#endif
#endif
