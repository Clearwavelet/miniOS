#ifndef _SYS_RESOURCE_H
#define _SYS_RESOURCE_H
#ifdef __cplusplus
extern "C" {
#endif

#define RLIMIT_CPU    0
#define RLIMIT_FSIZE  1
#define RLIMIT_DATA   2
#define RLIMIT_STACK  3
#define RLIMIT_CORE   4
#define RLIMIT_NOFILE 5
#define RLIM_INFINITY (-1UL)

#ifndef rlim_t
typedef unsigned long rlim_t;
#endif
struct rlimit {
    rlim_t rlim_cur;
    rlim_t rlim_max;
};

extern int getrlimit(int resource, struct rlimit *rlim);
extern int setrlimit(int resource, const struct rlimit *rlim);

#ifdef __cplusplus
}
#endif
#endif
