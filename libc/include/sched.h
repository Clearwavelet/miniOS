#ifndef _SCHED_H
#define _SCHED_H
#ifdef __cplusplus
extern "C" {
#endif
#include <sys/types.h>
int sched_yield(void);
int sched_getpriority(int which, int who);
int sched_setpriority(int which, int who, int prio);
#ifdef __cplusplus
}
#endif
#endif
