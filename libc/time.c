/* time for miniOS libc: clock_gettime via kernel syscall; time/clock derived. */
#include <time.h>
#include <sys/time.h>

extern long sys_clock_gettime(long);

long clock_gettime(int clk_id, struct timespec *ts)
{
    (void)clk_id;
    return sys_clock_gettime((long)ts);
}

time_t time(time_t *t)
{
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    if (t)
        *t = ts.tv_sec;
    return ts.tv_sec;
}

clock_t clock(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    return ts.tv_sec * 100 + ts.tv_nsec / 10000000;
}

int gettimeofday(struct timeval *tv, void *tz)
{
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    if (tv) {
        tv->tv_sec = ts.tv_sec;
        tv->tv_usec = ts.tv_nsec / 1000;
    }
    (void)tz;
    return 0;
}

static struct tm the_tm;

struct tm *localtime(const time_t *timer)
{
    /* epoch seconds -> broken time (UTC), proleptic Gregorian */
    long t = timer ? *timer : 0;
    long days = t / 86400;
    the_tm.tm_hour = (t % 86400) / 3600;
    the_tm.tm_min  = (t % 3600) / 60;
    the_tm.tm_sec  = t % 60;
    the_tm.tm_wday = (int)((days + 4) % 7);       /* 1970-01-01 = Thursday */
    /* days since 1970-01-01 -> y/m/d */
    long y = 1970;
    for (;;) {
        long leap = (y % 4 == 0 && (y % 100 != 0 || y % 400 == 0));
        long yearlen = 365 + leap;
        if (days >= yearlen) { days -= yearlen; y++; }
        else break;
    }
    the_tm.tm_year = (int)(y - 1900);
    static const int mdays[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
    int m = 0;
    int leap = (y % 4 == 0 && (y % 100 != 0 || y % 400 == 0));
    for (;;) {
        int dm = mdays[m] + (m == 1 && leap ? 1 : 0);
        if (days >= dm) { days -= dm; m++; }
        else break;
    }
    the_tm.tm_mon = m;
    the_tm.tm_mday = (int)(days + 1);
    the_tm.tm_yday = (int)(days);
    the_tm.tm_zonename = "UTC";
    return &the_tm;
}
int utimes(const char *path, const struct timeval *tv)
{
    (void)path; (void)tv;
    return 0;   /* miniOS ramfs keeps mtime from creation */
}

/* strptime: the slice of the format engine `date -d` needs.  %Y %m %d %e %H
   %M %S %j and %% are understood, whitespace runs match any amount, everything
   else must match literally.  Returns the first character not consumed, or 0
   on a mismatch. */
static int scan_num(const char **pp, int *out, int maxdig)
{
    const char *p = *pp;
    int v = 0, n = 0;
    while (*p >= '0' && *p <= '9' && n < maxdig) { v = v * 10 + (*p - '0'); p++; n++; }
    if (!n) return 0;
    *out = v; *pp = p;
    return 1;
}

char *strptime(const char *s, const char *fmt, struct tm *tm)
{
    const char *p = s;
    while (*fmt) {
        if (*fmt == '%') {
            int v;
            fmt++;
            switch (*fmt) {
            case 'Y': if (!scan_num(&p, &v, 4)) return 0; tm->tm_year = v - 1900; break;
            case 'm': if (!scan_num(&p, &v, 2)) return 0; tm->tm_mon  = v - 1;    break;
            case 'd': case 'e':
                     if (!scan_num(&p, &v, 2)) return 0; tm->tm_mday = v;        break;
            case 'H': if (!scan_num(&p, &v, 2)) return 0; tm->tm_hour = v;        break;
            case 'M': if (!scan_num(&p, &v, 2)) return 0; tm->tm_min  = v;        break;
            case 'S': if (!scan_num(&p, &v, 2)) return 0; tm->tm_sec  = v;        break;
            case 'j': if (!scan_num(&p, &v, 3)) return 0; tm->tm_yday = v - 1;    break;
            case '%': if (*p != '%') return 0; break;
            default: return 0;                    /* specifier not supported */
            }
            fmt++;
            continue;
        }
        if (*fmt == ' ' || *fmt == '\t') {
            while (*fmt == ' ' || *fmt == '\t') fmt++;
            while (*p == ' ' || *p == '\t') p++;
            continue;
        }
        if (*p != *fmt) return 0;
        p++; fmt++;
    }
    return (char *)p;
}

static const char *months[] = {
    "January","February","March","April","May","June","July",
    "August","September","October","November","December"
};
static const char *days[] = {
    "Sunday","Monday","Tuesday","Wednesday","Thursday","Friday","Saturday"
};

static char *emit(char *dst, const char *src)
{
    while (*src) *dst++ = *src++;
    return dst;
}

static char *emitnum(char *dst, long v, int width)
{
    char buf[24];
    int n = 0;
    long x = v < 0 ? -v : v;
    do { buf[n++] = '0' + (x % 10); x /= 10; } while (x);
    while (n < width) buf[n++] = '0';
    if (v < 0) *dst++ = '-';
    while (n > 0) *dst++ = buf[--n];
    return dst;
}

size_t strftime(char *s, size_t max, const char *fmt, const struct tm *tm)
{
    char *dst = s;
    const char *f = fmt;
    while (*f) {
        if (*f != '%') { *dst++ = *f++; continue; }
        f++;
        switch (*f) {
        case '\0': *dst++ = '%'; f++; continue;
        case '%':  *dst++ = '%'; break;
        case 'A':  dst = emit(dst, days[tm->tm_wday]); break;
        case 'a':  dst = emit(dst, days[tm->tm_wday]); dst -= 3; break; /* Mon-style */
        case 'B':  dst = emit(dst, months[tm->tm_mon]); break;
        case 'b':  dst = emit(dst, months[tm->tm_mon]); dst -= 8; break;
        case 'Y':  dst = emitnum(dst, tm->tm_year + 1900, 4); break;
        case 'C':  dst = emitnum(dst, (tm->tm_year + 1900) / 100, 2); break;
        case 'm':  dst = emitnum(dst, tm->tm_mon + 1, 2); break;
        case 'd':  dst = emitnum(dst, tm->tm_mday, 2); break;
        case 'e':  dst = emitnum(dst, tm->tm_mday, 1); break;
        case 'j':  dst = emitnum(dst, tm->tm_yday + 1, 3); break;
        case 'H':  dst = emitnum(dst, tm->tm_hour, 2); break;
        case 'I':  {
            long h = tm->tm_hour % 12;
            if (!h) h = 12;
            dst = emitnum(dst, h, 2);
            break;
        }
        case 'M':  dst = emitnum(dst, tm->tm_min, 2); break;
        case 'S':  dst = emitnum(dst, tm->tm_sec, 2); break;
        case 'T':
            dst = emitnum(dst, tm->tm_hour, 2); *dst++ = ':';
            dst = emitnum(dst, tm->tm_min, 2);  *dst++ = ':';
            dst = emitnum(dst, tm->tm_sec, 2);
            break;
        case 'X':
            dst = emitnum(dst, tm->tm_hour, 2); *dst++ = ':';
            dst = emitnum(dst, tm->tm_min, 2);
            break;
        case 'Z':  dst = emit(dst, "UTC"); break;
        case 'z':  dst = emit(dst, "+0000"); break;
        case 'n':  *dst++ = '\n'; break;
        case 't':  *dst++ = '\t'; break;
        default:   *dst++ = '%'; *dst++ = *f; break;
        }
        f++;
    }
    *dst = '\0';
    return (size_t)(dst - s);
}

struct tm *localtime_r(const time_t *timer, struct tm *out)
{
    struct tm *r = localtime(timer);
    if (out && r) *out = *r;
    return out ? out : r;
}

static struct tm _gmtime_buf;
struct tm *gmtime(const time_t *timer) { return gmtime_r(timer, &_gmtime_buf); }
static char _asctime_buf[32];
char *asctime(const struct tm *tm) { return asctime_r(tm, _asctime_buf); }

double difftime(time_t t1, time_t t0) { return (double)(t1 - t0); }

time_t mktime(struct tm *tm)
{
    static const int mdays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    long y = tm->tm_year + 1900;
    long days = 0;
    for (long yy = 1970; yy < y; yy++)
        days += (yy % 4 == 0 && (yy % 100 != 0 || yy % 400 == 0)) ? 366 : 365;
    for (int m = 0; m < tm->tm_mon; m++)
        days += mdays[m] + ((m == 1 && (y % 4 == 0 && (y % 100 != 0 || y % 400 == 0))) ? 1 : 0);
    days += tm->tm_mday - 1;
    return days * 86400L + tm->tm_hour * 3600L + tm->tm_min * 60L + tm->tm_sec;
}

char *ctime(const time_t *timer)
{
    static char _ctime_buf[32];
    return ctime_r(timer, _ctime_buf);
}

int timespec_get(struct timespec *ts, int base)
{
    if (base != 0) return 0; /* only CLOCK_REALTIME (0) supported */
    return clock_gettime(0, ts) == 0 ? 1 : 0;
}

struct tm *gmtime_r(const time_t *timer, struct tm *out)
{
    return localtime_r(timer, out);
}

char *ctime_r(const time_t *timer, char *buf)
{
    struct tm *t = localtime(timer);
    strftime(buf, 26, "%a %b %d %H:%M:%S %Y", t);
    return buf;
}

char *asctime_r(const struct tm *tm, char *buf)
{
    static const char *mdays[] = {"Jan","Feb","Mar","Apr","May","Jun",
        "Jul","Aug","Sep","Oct","Nov","Dec"};
    static const char *wdays[] = {"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
    char *p = buf;
    /* "Www Mmm dd hh:mm:ss yyyy\n\0" */
    for (const char *s = wdays[tm->tm_wday]; *s; ) *p++ = *s++;
    *p++ = ' ';
    for (const char *s = mdays[tm->tm_mon]; *s; ) *p++ = *s++;
    *p++ = ' ';
    { char n[16]; strftime(n, 16, "%2d", tm); for (const char *s=n;*s;) *p++=*s++; }
    *p++ = ' ';
    { char n[16]; strftime(n, 16, "%02T", tm); for (const char *s=n;*s;) *p++=*s++; }
    *p++ = ' ';
    { char n[16]; strftime(n, 16, "%4Y", tm); for (const char *s=n;*s;) *p++=*s++; }
    *p++ = '\n';
    *p = '\0';
    return buf;
}
