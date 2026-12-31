#ifndef _TIME_H
#define _TIME_H
#ifdef __cplusplus
extern "C" {
#endif

typedef long time_t;
typedef long clock_t;

struct timespec { long tv_sec; long tv_nsec; };
/* here, not in <sys/time.h>: <time.h> prototypes use it, and a struct first named
   inside a parameter list is a different (incomplete) type in that scope. */
struct timeval { long tv_sec; long tv_usec; };
struct tm {
    int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday;
    int tm_isdst, tm_gmtoff;
    char *tm_zonename;
};

#define CLOCK_REALTIME 0

extern long clock_gettime(int clk_id, struct timespec *ts);
extern time_t time(time_t *t);
extern clock_t clock(void);
extern struct tm *localtime(const time_t *timer);

#include <stddef.h>
size_t strftime(char *s, size_t max, const char *fmt, const struct tm *tm);

struct tm *localtime_r(const time_t *, struct tm *);
struct tm *gmtime(const time_t *);
char *asctime(const struct tm *);
struct tm *gmtime_r(const time_t *, struct tm *);
char *ctime_r(const time_t *, char *);
char *asctime_r(const struct tm *, char *);


int   clock_settime(int clk_id, const struct timespec *ts);
char *strptime(const char *s, const char *fmt, struct tm *tm);
int settimeofday(const struct timeval *tv, const void *tz);
double difftime(time_t, time_t);
time_t mktime(struct tm *);
char *ctime(const time_t *);
int timespec_get(struct timespec *, int);
int nanosleep(const struct timespec *, struct timespec *);
int utimes(const char *, const struct timeval *);

#ifdef __cplusplus
}
#endif
#endif
