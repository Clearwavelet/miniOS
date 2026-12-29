/* resource limits for miniOS libc: fixed generous defaults. */
#include <sys/resource.h>

int getrlimit(int resource, struct rlimit *rlim)
{
    if (!rlim)
        return -1;
    rlim->rlim_cur = (resource == RLIMIT_NOFILE) ? 64 : RLIM_INFINITY;
    rlim->rlim_max = rlim->rlim_cur;
    return 0;
}

int setrlimit(int resource, const struct rlimit *rlim)
{
    (void)resource; (void)rlim;
    return 0;
}