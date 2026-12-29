/*
 * bbstubs.c - libc surface required by BusyBox applets that we do not
 * fully implement yet.  Thin wrappers over syscalls plus simple stubs.
 */
#include <sys/types.h>
#include <sys/stat.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <time.h>
#include <sys/time.h>
#include <sys/utsname.h>

extern char **environ;

extern long sys_read(int fd, char *buf, long len);
extern long sys_fstatat(int dirfd, const char *path, void *st, int flags);
extern long sys_clock_gettime(long ts_ptr);
extern void sys_yield(void);

/* ---------------- stdio ---------------------------------------------- */

int getc_unlocked(FILE *f) { return fgetc(f); }   /* was getchar(): read fd 0 regardless of f, hanging head/tail on files */

FILE *fdopen(int fd, const char *mode)
{
    /* reuse the fopen-style allocation inside stdio.c */
    extern FILE *stdio_fdopen(int fd, const char *mode);
    return stdio_fdopen(fd, mode);
}

/* ---------------- access / stat helpers ------------------------------- */

int access(const char *path, int mode)
{
    struct stat st;
    if (sys_fstatat(AT_FDCWD, path, &st, AT_SYMLINK_NOFOLLOW) < 0) {
        if (mode == F_OK) return -1;
        /* nonexistent: only R_OK fails meaningfully otherwise */
        return -1;
    }
    if (mode == F_OK) return 0;
    unsigned long m = st.st_mode;
    if (mode == R_OK && !(m & 0444)) return -1;
    if (mode == W_OK && !(m & 0222)) return -1;
    if (mode == X_OK && !(m & 0111)) return -1;
    return 0;
}

/* ---------------- signals --------------------------------------------- */

int sigismember(const sigset_t *set, int sig)
{
    if (!set) return -1;
    return (*set >> sig) & 1UL ? 1 : 0;
}

int sigdelset(sigset_t *set, int sig)
{
    if (!set) return -1;
    int had = (*set >> sig) & 1UL;
    *set &= ~(1UL << sig);
    return had;
}

int sigisemptyset(const sigset_t *set)
{
    return set && *set == 0 ? 1 : 0;
}

/* ---------------- groups / users --------------------------------------- */

int getgroups(int size, gid_t list[])
{
    (void)size; (void)list;
    return 0;   /* single-group system */
}

/* FEATURE_SH_STANDALONE pulls vfork_daemon_rexec.o into the link (ash
   calls its run_noexec_applet_and_exit), and that object references
   setsid() from bb_daemonize_or_rexec.  miniOS has no sessions/groups
   yet, so this honestly issues SYS_SETSID and lets the kernel answer
   ENOSYS; no applet path enabled in this configuration ever calls it. */
pid_t setsid(void)
{
    register long a7 asm("a7") = 157;  /* SYS_SETSID (kernel/miniOS.h) */
    register long a0 asm("a0") = 0;
    __asm__ volatile("ecall" : "+r"(a0)
                     : "r"(a7)
                     : "memory");
    if (a0 < 0) { errno = (int)-a0; return -1; }
    return (pid_t)a0;
}

/* ---------------- time -------------------------------------------------- */

unsigned sleep(unsigned seconds)
{
    struct timespec a, b;
    sys_clock_gettime((long)&a);
    for (;;) {
        sys_clock_gettime((long)&b);
        if (b.tv_sec - a.tv_sec >= (long)seconds) return 0;
        sys_yield();
    }
}

int clock_settime(int clk_id, const struct timespec *tp)
{
    (void)clk_id; (void)tp;
    return 0;
}

int utimensat(int dirfd, const char *path, const struct timespec *times,
              int flags)
{
    (void)times; (void)flags;
    struct stat st;
    long r = sys_fstatat(dirfd, path, &st, 0);
    if (r < 0) { errno = (int)-r; return -1; }  /* ENOENT: touch creates it */
    return 0;   /* ramfs keeps no timestamps */
}

/* ---------------- utsname ---------------------------------------------- */

int uname(struct utsname *u)
{
    if (!u) return -1;
    strcpy(u->sysname,  "miniOS");
    strcpy(u->nodename, "miniOS");
    strcpy(u->release,  "0.1");
    strcpy(u->version,  "miniOS");
    strcpy(u->machine,  "riscv64");
    return 0;
}

/* ---------------- env ---------------------------------------------------- */

/* clearenv lives in sys.c (it also frees a putenv-owned environ array) */

/* ---------------- paths -------------------------------------------------- */

ssize_t readlink(const char *path, char *buf, ssize_t size)
{
    (void)path; (void)buf; (void)size;
    return -1;   /* ramfs has no symlinks yet */
}

char *realpath(const char *path, char *resolved)
{
    if (!resolved) resolved = (char *)malloc(PATH_MAX);
    if (!resolved) return 0;
    strncpy(resolved, path, PATH_MAX - 1);
    resolved[PATH_MAX - 1] = 0;
    return resolved;
}

/* ---------------- strtod ---------------------------------------------- */

double strtod(const char *nptr, char **endptr)
{
    const char *s = nptr;
    double sign = 1.0, val = 0.0;
    while (*s == ' ' || *s == '\t') s++;
    if (*s == '-') { sign = -1.0; s++; }
    else if (*s == '+') s++;
    while (*s >= '0' && *s <= '9') { val = val * 10.0 + (*s - '0'); s++; }
    if (*s == '.') {
        s++;
        double frac = 0.1;
        while (*s >= '0' && *s <= '9') { val += (*s - '0') * frac; frac *= 0.1; s++; }
    }
    if (*s == 'e' || *s == 'E') {
        s++;
        int esign = 1;
        if (*s == '-') { esign = -1; s++; }
        else if (*s == '+') s++;
        int exp = 0;
        while (*s >= '0' && *s <= '9') { exp = exp * 10 + (*s - '0'); s++; }
        double p = 1.0;
        for (int i = 0; i < exp; i++) p *= (esign > 0 ? 10.0 : 0.1);
        val *= p;
    }
    if (endptr) *endptr = (char *)s;
    return sign * val;
}

float strtof(const char *nptr, char **endptr) { return (float)strtod(nptr, endptr); }
long double strtold(const char *nptr, char **endptr) { return (long double)strtod(nptr, endptr); }
double atof(const char *s) { return strtod(s, 0); }
