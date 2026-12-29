/*
 * extra.c - remaining libc surface needed by BusyBox.
 * Mostly thin syscall wrappers plus simple stubs.
 */
#include <sys/types.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>      /* struct timespec for settimeofday */
#include <termios.h>
#include <sys/ioctl.h>
#include <locale.h>
#include <limits.h>

extern long sys_open(const char *, int, int);
extern long sys_write(int, const char *, long);
extern long sys_fork(void);
extern long sys_execve(const char *, char *const [], char *const []);
extern long sys_pipe2(int *);

/* ---------------- raw syscalls referenced by libc internals --------- */

long sys_clock_gettime(long ts_ptr)
{
    register long a7 asm("a7") = 113;   /* SYS_CLOCK_GETTIME */
    register long a0 asm("a0") = ts_ptr;
    __asm__ volatile("ecall" : "+r"(a0) : "r"(a7) : "memory");
    return a0;
}

long sys_mmap(long len)
{
    register long a7 asm("a7") = 222;   /* SYS_MMAP */
    register long a0 asm("a0") = len;
    __asm__ volatile("ecall" : "+r"(a0) : "r"(a7) : "memory");
    return a0;
}

pid_t fork(void) { return (pid_t)sys_fork(); }

int execve(const char *path, char *const argv[], char *const envp[])
{
    long r = sys_execve(path, argv, envp);
    if (r < 0) { errno = (int)-r; return -1; }
    return (int)r;
}

static long sys_settimeofday_stub(const void *tv) { (void)tv; return 0; }

static long sys_fchdir(int fd)
{
    register long a7 asm("a7") = 50;    /* SYS_FCHDIR */
    register long a0 asm("a0") = fd;
    __asm__ volatile("ecall" : "+r"(a0) : "r"(a7) : "memory");
    return a0;
}

#include <sys/times.h>

static long sys_times(void *buf)
{
    register long a7 asm("a7") = 153;  /* SYS_TIMES */
    register long a0 asm("a0") = (long)buf;
    __asm__ volatile("ecall" : "+r"(a0) : "r"(a7) : "memory");
    return a0;
}

static long sys_setuid_stub(long u) { (void)u; return 0; }

/* ---------------- process -------------------------------------------- */


void exit(int code)
{
    stdout_flush();
    sys_exit(code);
    for (;;) ;
}

void abort(void)
{
    sys_exit(134);
    for (;;) ;
}

static struct lconv _mini_lconv = { (char *)".", (char *)"" };

char *setlocale(int category, const char *locale)
{
    (void)category; (void)locale;
    return (char *)".";
}

struct lconv *localeconv(void) { return &_mini_lconv; }

int atexit(void (*fn)(void)) { (void)fn; return 0; }
unsigned alarm(unsigned seconds) { (void)seconds; return 0; }

int abs(int x) { return x < 0 ? -x : x; }

int remove(const char *path) { return (int)sys_unlink(path); }

long pathconf(const char *path, int name)
{
    (void)path;
    if (name == _PC_PATH_MAX) return PATH_MAX;
    return -1;
}

pid_t getppid(void)
{
    register long a7 asm("a7") = 173;  /* SYS_GETPPID */
    register long a0 asm("a0") = 0;
    __asm__ volatile("ecall" : "+r"(a0)
                     : "r"(a7)
                     : "memory");
    return (pid_t)a0;
}

int pipe(int fds[2]) { return (int)sys_pipe2(fds); }

int chroot(const char *path) { (void)path; return 0; }
int fchdir(int fd) { return (int)sys_fchdir(fd); }
int seteuid(uid_t u) { return (int)sys_setuid_stub(u); }
int setegid(gid_t g) { return (int)sys_setuid_stub(g); }

clock_t times(struct tms *buf) { return (clock_t)sys_times(buf); }

int settimeofday(const struct timeval *tv, const void *tz)
{
    (void)tz;
    return (int)sys_settimeofday_stub(tv);
}

/* ---------------- environment ---------------------------------------- */

char **environ;

char *getenv(const char *name)
{
    size_t n = strlen(name);
    for (char **e = environ; e && *e; e++) {
        if (!strncmp(*e, name, n) && (*e)[n] == '=')
            return *e + n + 1;
    }
    return 0;
}

/* environ is an array of pointers into the table below; whenever the table
   changes the array has to point at it again. */
static int env_rebuild(char **table, int count)
{
    char **arr = malloc(sizeof(char *) * (count + 1));
    if (!arr) return -1;
    for (int i = 0; i < count; i++) arr[i] = table[i];
    arr[count] = 0;
    environ = arr;
    return 0;
}

int setenv(const char *name, const char *value, int overwrite)
{
    /* ramfs has no env storage of its own, so the list lives here, seeded once
       from the environment the program started with.  nstores used to be a
       local counter beside the static table: every call started from zero, the
       lookup never saw an earlier entry, and the rebuilt environ held only the
       variable being set - `export A=1; export B=2` lost A. */
    static char *stored[32];
    static int nstores;
    size_t n = strlen(name);

    if (!nstores && environ)
        for (int i = 0; environ[i] && nstores < 32; i++)
            stored[nstores++] = environ[i];

    for (int i = 0; i < nstores; i++) {
        if (!strncmp(stored[i], name, n) && stored[i][n] == '=') {
            if (overwrite) {
                size_t vl = strlen(value) + 1;
                char *nv = malloc(n + 1 + vl);
                if (!nv) return -1;
                memcpy(nv, name, n);
                nv[n] = '=';
                memcpy(nv + n + 1, value, vl);
                stored[i] = nv;
            }
            return env_rebuild(stored, nstores);
        }
    }
    if (nstores == 32) return -1;
    size_t vl = strlen(value) + 1;
    char *e = malloc(n + 1 + vl);
    if (!e) return -1;
    memcpy(e, name, n);
    e[n] = '=';
    memcpy(e + n + 1, value, vl);
    stored[nstores++] = e;
    return env_rebuild(stored, nstores);
}

int unsetenv(const char *name)
{
    size_t n = strlen(name);
    if (!environ) return 0;
    for (int i = 0; environ[i]; i++) {
        if (!strncmp(environ[i], name, n) && environ[i][n] == '=') {
            /* compact array in place */
            for (int j = i; environ[j]; j++) environ[j] = environ[j + 1];
            return 0;
        }
    }
    return 0;
}

/* ---------------- stdlib extras --------------------------------------- */

static unsigned long rng_state = 0;

int rand(void)
{
    rng_state = rng_state * 1103515245UL + 12345UL;
    return (int)((rng_state >> 16) & 0x7fff);
}

void srand(unsigned seed) { rng_state = seed ? seed : 1; }

int raise(int sig)
{
    extern int kill(int, int);
    extern long sys_getpid(void);
    return kill((int)sys_getpid(), sig);
}

int mkstemp(char *tmpl)
{
    /* replace trailing XXXXXX with a pid-ish suffix */
    extern size_t strnlen(const char *, size_t);
    char tmp[256];
    size_t n = strlen(tmpl);
    if (n > 6 && tmpl[n-1] == 'X' && tmpl[n-2] == 'X' && tmpl[n-3] == 'X') {
        memcpy(tmp, tmpl, n - 6);
        tmp[n - 6] = 0;
    } else {
        strncpy(tmp, tmpl, sizeof(tmp) - 1);
        tmp[sizeof(tmp) - 1] = 0;
    }
    char suffix[8];
    unsigned s = (unsigned)getppid() * 7 + (unsigned)(rng_state & 0xff);
    const char *d = "0123456789abcdefghijklmnopqrstuvwxyz";
    for (int i = 5; i >= 0; i--) { suffix[i] = d[s % 36]; s /= 36; }
    suffix[6] = 0;
    /* concatenate tmp + suffix without strncat */
    size_t tl = strlen(tmp);
    memcpy(tmp + tl, suffix, 7);
    tmp[tl + 7] = 0;
    int fd = (int)sys_open(tmp, 1 | 64 | 512, 0600); /* O_WRONLY|O_CREAT|O_TRUNC */
    if (fd >= 0) strcpy(tmpl, tmp);
    return fd;
}

char *mktemp(char *tmpl)
{
    size_t n = strlen(tmpl);
    if (n > 6 && tmpl[n-1] == 'X' && tmpl[n-2] == 'X' && tmpl[n-3] == 'X') {
        unsigned s = (unsigned)getppid() * 7 + 1;
        const char *d = "0123456789abcdefghijklmnopqrstuvwxyz";
        for (int i = n - 1; i >= (int)n - 6; i--) { tmpl[i] = d[s % 36]; s /= 36; }
        return tmpl;
    }
    return 0;
}

const char *strsignal(int sig)
{
    static const char *names[] = {
        [1] = "SIGHUP", [2] = "SIGINT", [3] = "SIGQUIT", [4] = "SIGILL",
        [6] = "SIGABRT", [7] = "SIGBUS", [8] = "SIGFPE", [9] = "SIGKILL",
        [10] = "SIGUSR1", [11] = "SIGSEGV", [12] = "SIGUSR2", [13] = "SIGPIPE",
        [14] = "SIGALRM", [15] = "SIGTERM", [17] = "SIGCHLD",
        [18] = "SIGCONT", [19] = "SIGSTOP", [20] = "SIGTSTP", [25] = "SIGTRAP"
    };
    static char buf[24];
    if (sig >= 0 && sig < 32 && names[sig]) return names[sig];
    /* "SIG<n>" */
    unsigned v = (unsigned)sig;
    buf[0] = 'S'; buf[1] = 'I'; buf[2] = 'G';
    int i = 3;
    if (!v) { buf[i++] = '0'; }
    else { char t[8]; int k = 0; while (v) { t[k++] = '0' + v % 10; v /= 10; } while (k) buf[i++] = t[--k]; }
    buf[i] = 0;
    return buf;
}

/* ---------------- string extras --------------------------------------- */

void *mempcpy(void *dst, const void *src, size_t n)
{
    char *d = dst;
    while (n--) *d++ = *(const char *)src++;
    return d;
}

char *stpcpy(char *dst, const char *src)
{
    while (*src) *dst++ = *src++;
    *dst = 0;
    return dst;
}

char *stpncpy(char *dst, const char *src, size_t n)
{
    size_t i = 0;
    for (; i < n && src[i]; i++) dst[i] = src[i];
    for (; i < n; i++) dst[i] = 0;
    return dst + i;
}

char *strchrnul(const char *s, int c)
{
    while (*s && *s != (char)c) s++;
    return (char *)s;
}

int strcasecmp(const char *a, const char *b)
{
    while (*a && *a == *b) {
        char ca = *a, cb = *b;
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return (unsigned char)ca - (unsigned char)cb;
        a++; b++;
    }
    char ca = *a, cb = *b;
    if (ca >= 'A' && ca <= 'Z') ca += 32;
    if (cb >= 'A' && cb <= 'Z') cb += 32;
    return (unsigned char)ca - (unsigned char)cb;
}

int strncasecmp(const char *a, const char *b, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (a[i] == 0 || b[i] == 0) return (unsigned char)a[i] - (unsigned char)b[i];
        char ca = a[i], cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return (unsigned char)ca - (unsigned char)cb;
    }
    return 0;   /* first n characters match */
}

char *strpbrk(const char *s, const char *accept)
{
    for (; *s; s++)
        for (const char *a = accept; *a; a++)
            if (*s == *a) return (char *)s;
    return 0;
}

char *strdup(const char *s)
{
    size_t n = strlen(s) + 1;
    char *d = malloc(n);
    if (d) memcpy(d, s, n);
    return d;
}

char *strndup(const char *s, size_t n)
{
    size_t l = 0;
    while (l < n && s[l]) l++;
    char *d = malloc(l + 1);
    if (d) { memcpy(d, s, l); d[l] = 0; }
    return d;
}

int strerror_r(int err, char *buf, size_t n)
{
    char *m = strerror(err);
    size_t i = 0;
    while (m[i] && i + 1 < n) { buf[i] = m[i]; i++; }
    if (n) buf[i] = 0;
    return 0;
}

void perror(const char *s)
{
    extern FILE *stderr;
    if (s && *s) fprintf(stderr, "%s: %s\n", s, strerror(errno));
    else fprintf(stderr, "%s\n", strerror(errno));
}

char *strerror(int err)
{
    static char *msgs[] = {
        [0]  = "Success",
        [1]  = "EPERM",
        [2]  = "ENOENT",
        [3]  = "ESRCH",
        [4]  = "EINTR",
        [5]  = "EIO",
        [9]  = "EBADF",
        [10] = "ECHILD",
        [11] = "EAGAIN",
        [12] = "ENOMEM",
        [13] = "EACCES",
        [14] = "EFAULT",
        [16] = "EBUSY",
        [17] = "EEXIST",
        [18] = "EXDEV",
        [20] = "ENOTDIR",
        [21] = "EISDIR",
        [22] = "EINVAL",
        [23] = "ENFILE",
        [24] = "EMFILE",
        [26] = "ENOTTY",
        [27] = "ETXTBSY",
        [28] = "EFBIG",
        [32] = "EPIPE",
        [34] = "ERANGE",
        [36] = "ENAMETOOLONG",
    };
    static char buf[24];
    if (err >= 0 && err < 40 && msgs[err]) return msgs[err];
    buf[0] = 'E'; buf[1] = 'r'; buf[2] = 'r'; buf[3] = 0;
    return buf;   /* callers rarely print unknown codes */
}

/* ---------------- stdio extras ---------------------------------------- */

/* mirror of struct _FILE defined in stdio.c */
struct _FILE_mirror {
    int   fd;
    int   writing;
    int   eof;
    char  buf[1024];
    int   pos, len;
};

int clearerr(FILE *f)
{
    if (f) ((struct _FILE_mirror *)f)->eof = 0;
    return 0;
}

int ferror_unlocked(FILE *f) { (void)f; return 0; }  /* EOF is not an error */
int ferror(FILE *f) { return ferror_unlocked(f); }

int putc_unlocked(int c, FILE *f) { return fputc(c, f); }
int putc(int c, FILE *f) { return fputc(c, f); }

int putchar_unlocked(int c) { return putchar(c); }


int vprintf(const char *fmt, va_list ap)
{
    return vfprintf(0, fmt, ap);
}

/* FILE layout mirror (struct _FILE is defined in stdio.c) */
typedef struct _FILE_x FILE_x;
struct _FILE_x {
    int   fd;
    int   writing;
    int   eof;
    char  buf[1024];
    int   pos, len;
};

int dprintf(int fd, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    struct _FILE_x f;
    f.fd = fd; f.writing = 1; f.eof = 0; f.pos = f.len = 0;
    int r = vfprintf((FILE *)&f, fmt, ap);
    va_end(ap);
    if (f.len) sys_write(fd, f.buf, f.len);
    return r;
}

int vasprintf(char **strp, const char *fmt, va_list ap)
{
    char scratch[1024];
    int n = vsnprintf(scratch, sizeof(scratch), fmt, ap);
    char *s = malloc(strlen(scratch) + 1);
    if (s) strcpy(s, scratch);
    *strp = s;
    return n;
}

/* ---------------- time extras ----------------------------------------- */

#include <time.h>

/* ---------------- glob ------------------------------------------------- */

#include <glob.h>
#include <dirent.h>
#include <fnmatch.h>

static int has_magic(const char *p)
{
    for (; *p; p++)
        if (*p == '*' || *p == '?' || *p == '[') return 1;
    return 0;
}

int glob(const char *pattern, int flags,
         int (*errfunc)(const char *, glob_t *), glob_t *pglob)
{
    (void)errfunc;
    size_t base = 0;
    if ((flags & GLOB_APPEND) && pglob && pglob->gl_pathv) base = pglob->gl_pathc;
    char **arr = NULL;
    size_t count = 0;

    const char *slash = NULL;
    for (const char *p = pattern; *p; p++)
        if (*p == '/') slash = p;
    char *dir = NULL;
    const char *base_pat = pattern;
    if (slash) {
        size_t dlen = (size_t)(slash - pattern);
        if (dlen == 0) { dir = strdup("/"); }
        else { dir = malloc(dlen + 1); if (!dir) return GLOB_NOSPACE; memcpy(dir, pattern, dlen); dir[dlen] = 0; }
        base_pat = slash + 1;
    } else {
        dir = strdup(".");
    }
    if (!dir) return GLOB_NOSPACE;

    DIR *d = opendir(dir);
    if (d) {
        struct dirent *e;
        while ((e = readdir(d)) != NULL) {
            if (fnmatch(base_pat, e->d_name, 0) != 0) continue;
            char *full;
            if (strcmp(dir, ".") == 0) full = strdup(e->d_name);
            else {
                size_t dl = strlen(dir);
                int need_slash = dl && dir[dl - 1] != '/';
                full = malloc(dl + (need_slash ? 1 : 0) + strlen(e->d_name) + 1);
                if (!full) { closedir(d); free(dir); return GLOB_NOSPACE; }
                strcpy(full, dir);
                size_t off = dl + (need_slash ? 1 : 0);
                if (need_slash) full[dl] = '/';
                memcpy(full + off, e->d_name, strlen(e->d_name) + 1);
            }
            if (!full) { closedir(d); free(dir); return GLOB_NOSPACE; }
            char **na = realloc(arr, (base + count + 2) * sizeof(char *));
            if (!na) { free(full); closedir(d); free(dir); return GLOB_NOSPACE; }
            arr = na;
            arr[base + count] = full;
            count++;
        }
        closedir(d);
    } else if (!has_magic(base_pat)) {
        /* literal path: verify it exists via opendir failing is not enough;
           fall through to NOCHECK / NOMATCH handling below */
    }
    free(dir);

    if (count == 0 && !has_magic(base_pat) && !d) {
        /* no directory listing available; treat literal as a match only
           if the caller asked for NOCHECK, else NOMATCH */
        if (flags & GLOB_NOCHECK) {
            char *full = strdup(pattern);
            if (!full) return GLOB_NOSPACE;
            arr = malloc(2 * sizeof(char *));
            if (!arr) { free(full); return GLOB_NOSPACE; }
            arr[0] = full; arr[1] = NULL;
            pglob->gl_pathv = arr; pglob->gl_pathc = 1;
            return 0;
        }
        pglob->gl_pathv = NULL; pglob->gl_pathc = 0;
        return GLOB_NOMATCH;
    }
    if (count == 0) {
        if (flags & GLOB_NOCHECK) {
            char *full = strdup(pattern);
            if (!full) return GLOB_NOSPACE;
            arr = malloc(2 * sizeof(char *));
            if (!arr) { free(full); return GLOB_NOSPACE; }
            arr[0] = full; arr[1] = NULL;
            pglob->gl_pathv = arr; pglob->gl_pathc = base + 1;
            return 0;
        }
        pglob->gl_pathv = NULL; pglob->gl_pathc = 0;
        return GLOB_NOMATCH;
    }
    arr[base + count] = NULL;
    pglob->gl_pathv = arr;
    pglob->gl_pathc = base + count;
    return 0;
}

int globfree(glob_t *pglob)
{
    if (!pglob || !pglob->gl_pathv) { if (pglob) pglob->gl_pathc = 0; return 0; }
    for (size_t i = 0; i < pglob->gl_pathc; i++) free(pglob->gl_pathv[i]);
    free(pglob->gl_pathv);
    pglob->gl_pathv = NULL;
    pglob->gl_pathc = 0;
    return 0;
}

/* ---------------- sockets (no network, but referenced) --------------- */

int socket(int domain, int type, int protocol)
{
    (void)domain; (void)type; (void)protocol;
    return -1;   /* ENOTSUP-ish */
}

int bind(int fd, const void *addr, unsigned len)
{ (void)fd; (void)addr; (void)len; return 0; }

int listen(int fd, int backlog) { (void)fd; (void)backlog; return 0; }

ssize_t sendto(int fd, const void *buf, size_t len, int flags,
               const void *addr, unsigned addrlen)
{
    (void)fd; (void)flags; (void)addr; (void)addrlen;
    return sys_write(1, buf, (long)len);
}

/* ---------------- misc ------------------------------------------------ */

int ttyname_r(int fd, char *buf, size_t buflen)
{
    (void)fd;
    if (!buf || buflen < 8) return ENAMETOOLONG;
    strcpy(buf, "/dev/console");
    return 0;
}

int sigsuspend(const void *mask)
{
    (void)mask;
    /* block until a signal arrives; toy OS: yield until one is pending */
    register long a7 asm("a7") = 136;  /* SYS_RT_SIGPENDING */
    for (;;) {
        register long a0 asm("a0") = 0;
        __asm__ volatile("ecall" : "+r"(a0)
                         : "r"(a7)
                         : "memory");
        if (a0 != 0) return -1;
        register long y asm("a7") = 124;  /* SYS_SCHED_YIELD */
        __asm__ volatile("ecall" :: "r"(y) : "memory");
    }
}

/* termios: delegated to the kernel via ioctl (TCGETS/TCSETS), which
   tracks canonical vs raw mode per process. */
int tcgetattr(int fd, struct termios *t)
{
    if (!t) return ENOTTY;
    return ioctl(fd, TCGETS, t);
}

int tcsetattr(int fd, int opt, const struct termios *t)
{
    if (!t) return ENOTTY;
    return ioctl(fd, TCSETS, (void *)t);
}

/* alloca() as an ordinary function would hand back a pointer to its own
   dead frame; callers get the builtin through <alloca.h> instead. */
unsigned int arc4random(void) { return 12345u; }
