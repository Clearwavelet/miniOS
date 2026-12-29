#ifndef _UTIME_H
#define _UTIME_H
#ifdef __cplusplus
extern "C" {
#endif
#include <sys/types.h>
#include <sys/time.h>
struct utimbuf { time_t actime; time_t modtime; };
#define UTIME_NOW  ((1l << 30) - 1l)
#define UTIME_OMIT ((1l << 30) - 2l)
extern int utimes(const char *path, const struct timeval *times);
extern int utime(const char *path, const struct utimbuf *times);
#ifdef __cplusplus
}
#endif
#endif
