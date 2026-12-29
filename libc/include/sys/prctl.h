#ifndef _SYS_PRCTL_H
#define _SYS_PRCTL_H
#ifdef __cplusplus
extern "C" {
#endif
#define PR_SET_PDEATHSIG 1
#define PR_GET_PDEATHSIG 2
int prctl(int option, ...);
#ifdef __cplusplus
}
#endif
#endif
