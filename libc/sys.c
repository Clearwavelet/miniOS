/*
 * sys.c - raw miniOS syscall wrappers (ecall, linux-style numbers).
 * Numbers live in the kernel's miniOS.h; mirrored here so user code
 * never needs kernel headers.
 */

#include <sys/types.h>
#include <stdint.h>
#include <stdlib.h>   /* getcwd(NULL, 0) allocates */
#include <string.h>
#include <errno.h>    /* errno_ for the exec wrappers below */
extern char **environ;

long sys_write(int fd, const char *buf, long len)
{
    register long a7 asm("a7") = 64;   /* SYS_WRITE */
    register long a0 asm("a0") = fd;
    register long a1 asm("a1") = (long)buf;
    register long a2 asm("a2") = len;
    __asm__ volatile("ecall"
                     : "+r"(a0)
                     : "r"(a7), "r"(a1), "r"(a2)
                     : "memory");
    return a0;
}

long sys_read(int fd, char *buf, long len)
{
    register long a7 asm("a7") = 63;   /* SYS_READ */
    register long a0 asm("a0") = fd;
    register long a1 asm("a1") = (long)buf;
    register long a2 asm("a2") = len;
    __asm__ volatile("ecall"
                     : "+r"(a0)
                     : "r"(a7), "r"(a1), "r"(a2)
                     : "memory");
    return a0;
}

long sys_exit(int code)
{
    register long a7 asm("a7") = 93;   /* SYS_EXIT */
    register long a0 asm("a0") = code;
    __asm__ volatile("ecall" : "+r"(a0) : "r"(a7) : "memory");
    return a0;
}

long sys_getpid(void)
{
    register long a7 asm("a7") = 172;  /* SYS_GETPID */
    register long a0 asm("a0") = 0;
    __asm__ volatile("ecall" : "+r"(a0)
                     : "r"(a7)
                     : "memory");
    return a0;
}

long sys_brk(long addr)
{
    register long a7 asm("a7") = 214;  /* SYS_BRK */
    register long a0 asm("a0") = addr;
    __asm__ volatile("ecall" : "+r"(a0) : "r"(a7) : "memory");
    return a0;
}

long sys_open(const char *path, int flags, int mode)
{
    register long a7 asm("a7") = 56;   /* SYS_OPENAT (dirfd = -1) */
    register long a0 asm("a0") = -100; /* AT_FDCWD */
    register long a1 asm("a1") = (long)path;
    register long a2 asm("a2") = flags;
    register long a3 asm("a3") = mode;
    __asm__ volatile("ecall" : "+r"(a0)
                     : "r"(a7), "r"(a1), "r"(a2), "r"(a3)
                     : "memory");
    return a0;
}

long sys_close(int fd)
{
    register long a7 asm("a7") = 57;   /* SYS_CLOSE */
    register long a0 asm("a0") = fd;
    __asm__ volatile("ecall" : "+r"(a0) : "r"(a7) : "memory");
    return a0;
}

long sys_unlink(const char *path)
{
    register long a7 asm("a7") = 35;   /* SYS_UNLINKAT */
    register long a0 asm("a0") = -100;
    register long a1 asm("a1") = (long)path;
    register long a2 asm("a2") = 0;
    __asm__ volatile("ecall" : "+r"(a0)
                     : "r"(a7), "r"(a1), "r"(a2)
                     : "memory");
    return a0;
}

long sys_getdents64(int fd, char *buf, long len)
{
    register long a7 asm("a7") = 61;   /* SYS_GETDENTS64 */
    register long a0 asm("a0") = fd;
    register long a1 asm("a1") = (long)buf;
    register long a2 asm("a2") = len;
    __asm__ volatile("ecall" : "+r"(a0)
                     : "r"(a7), "r"(a1), "r"(a2)
                     : "memory");
    return a0;
}

long sys_fstatat(int dirfd, const char *path, void *st, int flags)
{
    register long a7 asm("a7") = 79;   /* SYS_NEWFSTATAT */
    register long a0 asm("a0") = dirfd;
    register long a1 asm("a1") = (long)path;
    register long a2 asm("a2") = (long)st;
    register long a3 asm("a3") = flags;
    __asm__ volatile("ecall" : "+r"(a0)
                     : "r"(a7), "r"(a1), "r"(a2), "r"(a3)
                     : "memory");
    return a0;
}

long sys_fstat(int fd, void *st)
{
    register long a7 asm("a7") = 80;   /* SYS_FSTAT */
    register long a0 asm("a0") = fd;
    register long a1 asm("a1") = (long)st;
    __asm__ volatile("ecall" : "+r"(a0)
                     : "r"(a7), "r"(a1)
                     : "memory");
    return a0;
}

long sys_mkdirat(const char *path, int mode)
{
    register long a7 asm("a7") = 34;
    register long a0 asm("a0") = -100;
    register long a1 asm("a1") = (long)path;
    register long a2 asm("a2") = mode;
    __asm__ volatile("ecall" : "+r"(a0)
                     : "r"(a7), "r"(a1), "r"(a2)
                     : "memory");
    return a0;
}
long sys_chdir(const char *path)
{
    register long a7 asm("a7") = 49;
    register long a0 asm("a0") = (long)path;
    __asm__ volatile("ecall" : "+r"(a0) : "r"(a7) : "memory");
    return a0;
}
long sys_getcwd(char *buf, long size)
{
    register long a7 asm("a7") = 17;
    register long a0 asm("a0") = (long)buf;
    register long a1 asm("a1") = size;
    __asm__ volatile("ecall" : "+r"(a0) : "r"(a7), "r"(a1) : "memory");
    return a0;
}
long sys_fchmod(int fd, int mode)
{
    register long a7 asm("a7") = 52;
    register long a0 asm("a0") = fd;
    register long a1 asm("a1") = mode;
    __asm__ volatile("ecall" : "+r"(a0) : "r"(a7), "r"(a1) : "memory");
    return a0;
}

long sys_fchmodat(const char *path, int mode)
{
    register long a7 asm("a7") = 53;
    register long a0 asm("a0") = -100;
    register long a1 asm("a1") = (long)path;
    register long a2 asm("a2") = mode;
    __asm__ volatile("ecall" : "+r"(a0)
                     : "r"(a7), "r"(a1), "r"(a2) : "memory");
    return a0;
}
long sys_fchownat(const char *path, long uid, long gid)
{
    register long a7 asm("a7") = 54;
    register long a0 asm("a0") = -100;
    register long a1 asm("a1") = (long)path;
    register long a2 asm("a2") = uid;
    register long a3 asm("a3") = gid;
    register long a4 asm("a4") = 0;
    __asm__ volatile("ecall" : "+r"(a0)
                     : "r"(a7), "r"(a1), "r"(a2), "r"(a3), "r"(a4) : "memory");
    return a0;
}
long sys_getuid(void) { register long a7 asm("a7") = 174; register long a0 asm("a0") = 0; __asm__ volatile("ecall" : "+r"(a0) : "r"(a7) : "memory"); return a0; }
long sys_geteuid(void) { register long a7 asm("a7") = 175; register long a0 asm("a0") = 0; __asm__ volatile("ecall" : "+r"(a0) : "r"(a7) : "memory"); return a0; }
long sys_getgid(void) { register long a7 asm("a7") = 176; register long a0 asm("a0") = 0; __asm__ volatile("ecall" : "+r"(a0) : "r"(a7) : "memory"); return a0; }
long sys_getegid(void) { register long a7 asm("a7") = 177; register long a0 asm("a0") = 0; __asm__ volatile("ecall" : "+r"(a0) : "r"(a7) : "memory"); return a0; }
long sys_setuid(long uid) { register long a7 asm("a7") = 146; register long a0 asm("a0") = uid; __asm__ volatile("ecall" : "+r"(a0) : "r"(a7) : "memory"); return a0; }
long sys_setgid(long gid) { register long a7 asm("a7") = 144; register long a0 asm("a0") = gid; __asm__ volatile("ecall" : "+r"(a0) : "r"(a7) : "memory"); return a0; }
long sys_umask(long mask) { register long a7 asm("a7") = 166; register long a0 asm("a0") = mask; __asm__ volatile("ecall" : "+r"(a0) : "r"(a7) : "memory"); return a0; }
long sys_lseek(int fd, long off, int whence) { register long a7 asm("a7") = 62; register long a0 asm("a0") = fd; register long a1 asm("a1") = off; register long a2 asm("a2") = whence; __asm__ volatile("ecall" : "+r"(a0) : "r"(a7), "r"(a1), "r"(a2) : "memory"); return a0; }
long sys_ftruncate(int fd, long len) { register long a7 asm("a7") = 46; register long a0 asm("a0") = fd; register long a1 asm("a1") = len; __asm__ volatile("ecall" : "+r"(a0) : "r"(a7), "r"(a1) : "memory"); return a0; }
long sys_truncate(const char *path, long len) { register long a7 asm("a7") = 45; register long a0 asm("a0") = (long)path; register long a1 asm("a1") = len; __asm__ volatile("ecall" : "+r"(a0) : "r"(a7), "r"(a1) : "memory"); return a0; }

long sys_renameat(const char *oldpath, const char *newpath)
{
    register long a7 asm("a7") = 38;
    register long a0 asm("a0") = -100;
    register long a1 asm("a1") = (long)oldpath;
    register long a2 asm("a2") = -100;
    register long a3 asm("a3") = (long)newpath;
    __asm__ volatile("ecall" : "+r"(a0)
                     : "r"(a7), "r"(a1), "r"(a2), "r"(a3)
                     : "memory");
    return a0;
}

long sys_wait4(int pid, int *status, int options)
{
    register long a7 asm("a7") = 260;  /* SYS_WAIT4 */
    register long a0 asm("a0") = pid;
    register long a1 asm("a1") = (long)status;
    register long a2 asm("a2") = options;
    __asm__ volatile("ecall" : "+r"(a0)
                     : "r"(a7), "r"(a1), "r"(a2)
                     : "memory");
    return a0;
}

long sys_execve(const char *path, char *const argv[], char *const envp[])
{
    register long a7 asm("a7") = 221;  /* SYS_EXECVE */
    register long a0 asm("a0") = (long)path;
    register long a1 asm("a1") = (long)argv;
    register long a2 asm("a2") = (long)envp;
    __asm__ volatile("ecall" : "+r"(a0)
                     : "r"(a7), "r"(a1), "r"(a2)
                     : "memory");
    return a0;
}

long sys_pipe2(int *fds)
{
    register long a7 asm("a7") = 59;   /* SYS_PIPE2 */
    register long a0 asm("a0") = (long)fds;
    register long a1 asm("a1") = (long)(fds + 1);
    __asm__ volatile("ecall" : "+r"(a0) : "r"(a7), "r"(a1) : "memory");
    return a0;
}

long sys_fork(void)
{
    register long a7 asm("a7") = 220;  /* SYS_CLONE_FORK */
    register long a0 asm("a0") = 0;
    /* the result (parent: child pid, child: 0) comes back in a0 - a7 keeps
       the syscall number, returning THAT made fork() report a bogus
       non-zero pid to both sides */
    __asm__ volatile("ecall" : "+r"(a0)
                     : "r"(a7)
                     : "memory");
    return a0;
}

void sys_yield(void)
{
    register long a7 asm("a7") = 124;  /* SYS_SCHED_YIELD */
    __asm__ volatile("ecall" :: "r"(a7) : "memory");
}

/* --- tiny netdb/socket stubs (no networking, but busybox references them) --- */
#include <netdb.h>
#include <sys/socket.h>

struct hostent *gethostbyname(const char *name)
{
    (void)name;
    return 0; /* unknown host */
}

int gethostname(char *name, int len)
{
    const char *h = "minios";
    int i = 0;
    if (!name)
        return -1;
    while (i < len - 1 && h[i]) {
        name[i] = h[i];
        i++;
    }
    name[i] = 0;
    return 0;
}

char *inet_ntoa(struct in_addr addr)
{
    static char buf[16];
    unsigned char *b = (unsigned char *)&addr.s_addr;
    /* network order: s_addr holds bytes as stored */
    int n = 0;
    for (int i = 3; i >= 0; i--) {
        char tmp[4];
        int v = b[i];
        int k = 0;
        if (v >= 10) { tmp[k++] = '0' + v / 10; tmp[k++] = '0' + v % 10; }
        else tmp[k++] = '0' + v;
        for (int j = 0; j < k; j++)
            buf[n++] = tmp[j];
        buf[n++] = '.';
    }
    buf[n - 1] = 0;
    return buf;
}

uint32_t inet_addr(const char *cp)
{
    unsigned int parts[4];
    int np = 0;
    unsigned int cur = 0;
    int have = 0;
    if (!cp)
        return 0;
    for (const char *p = cp;; p++) {
        if (*p >= '0' && *p <= '9') {
            cur = cur * 10 + (unsigned)(*p - '0');
            have = 1;
        } else if (*p == '.' || *p == 0) {
            if (!have || np == 4)
                return 0xFFFFFFFF;
            parts[np++] = cur;
            cur = 0;
            have = 0;
            if (*p == 0)
                break;
        } else {
            return 0xFFFFFFFF;
        }
    }
    if (np != 4)
        return 0xFFFFFFFF;
    return (parts[0] << 24) | (parts[1] << 16) | (parts[2] << 8) | parts[3];
}

#ifndef SEEK_SET
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#endif

int close(int fd) { return (int)sys_close(fd); }

long lseek(int fd, long off, int whence) { return sys_lseek(fd, off, whence); }
int ftruncate(int fd, long len) { return (int)sys_ftruncate(fd, len); }
int truncate(const char *path, long len) { return (int)sys_truncate(path, len); }

int rename(const char *oldpath, const char *newpath)
{
    return (int)sys_renameat(oldpath, newpath);
}

int rmdir(const char *path)
{
    register long a7 asm("a7") = 35;   /* SYS_UNLINKAT */
    register long a0 asm("a0") = -100; /* AT_FDCWD */
    register long a1 asm("a1") = (long)path;
    register long a2 asm("a2") = 0x200;/* AT_REMOVEDIR */
    __asm__ volatile("ecall" : "+r"(a0)
                     : "r"(a7), "r"(a1), "r"(a2)
                     : "memory");
    return (int)a0;
}

int mkdir(const char *path, long mode) { return (int)sys_mkdirat(path, (int)mode); }

#include <stdarg.h>
int open(const char *path, int flags, ...)
{
    va_list ap;
    va_start(ap, flags);
    int mode = va_arg(ap, int);
    va_end(ap);
    return (int)sys_open(path, flags, mode);
}

long sys_openat(int dirfd, const char *path, int flags, int mode)
{
    register long a7 asm("a7") = 56;   /* SYS_OPENAT-ish; kernel uses 56 */
    register long a0 asm("a0") = dirfd;
    register long a1 asm("a1") = (long)path;
    register long a2 asm("a2") = flags;
    register long a3 asm("a3") = mode;
    __asm__ volatile("ecall" : "+r"(a0)
                     : "r"(a7), "r"(a1), "r"(a2), "r"(a3)
                     : "memory");
    return a0;
}

long getuid(void)  { return sys_getuid(); }
long geteuid(void) { return sys_geteuid(); }
long getgid(void)  { return sys_getgid(); }
long getegid(void) { return sys_getegid(); }
int setuid(long uid) { return (int)sys_setuid(uid); }
int setgid(long gid) { return (int)sys_setgid(gid); }
int umask(int mask) { return (int)sys_umask(mask); }
int chown(const char *path, long owner, long group)  { return (int)sys_fchownat(path, owner, group); }
int lchown(const char *path, long owner, long group) { return (int)sys_fchownat(path, owner, group); }
int chmod(const char *path, long mode) { return (int)sys_fchmodat(path, (int)mode); }
int fchmod(int fd, long mode) { return (int)sys_fchmod(fd, (int)mode); }
int chdir(const char *path) { return (int)sys_chdir(path); }
char *getcwd(char *buf, long size)
{
    if (!buf) {
        char tmp[256];
        long r = sys_getcwd(tmp, sizeof(tmp));
        if (r < 0) return 0;
        char *p = malloc(strlen(tmp) + 1);
        if (!p) return 0;
        strcpy(p, tmp);
        return p;
    }
    if (size <= 0) return 0;
    if (sys_getcwd(buf, size) < 0) return 0;
    return buf;
}

long getpagesize(void) { return 4096; }

pid_t vfork(void) { return (pid_t)sys_fork(); }   /* same as fork on miniOS */

long sys_dup3(int oldfd, int newfd, int flags)
{
    register long a7 asm("a7") = 24;   /* SYS_DUP3 */
    register long a0 asm("a0") = oldfd;
    register long a1 asm("a1") = newfd;
    register long a2 asm("a2") = flags;
    __asm__ volatile("ecall" : "+r"(a0)
                     : "r"(a7), "r"(a1), "r"(a2)
                     : "memory");
    return a0;
}

long sys_dup(int oldfd)
{
    register long a7 asm("a7") = 23;   /* SYS_DUP */
    register long a0 asm("a0") = oldfd;
    __asm__ volatile("ecall" : "+r"(a0) : "r"(a7) : "memory");
    return a0;
}
int dup(int oldfd)  { return (int)sys_dup(oldfd); }
int dup2(int o, int n) { return (int)sys_dup3(o, n, 0); }

int execv(const char *path, char *const argv[])
{
    long r = sys_execve(path, argv, (char *const []){ 0 });
    if (r < 0) { errno_ = (int)-r; return -1; }
    return (int)r;
}

int execvp(const char *file, char *const argv[])
{
    if (!file || !*file) { errno_ = 2; return -1; }
    for (const char *p = file; *p; p++) if (*p == '/') {
        long r = sys_execve(file, argv, (char *const []){ 0 });
        if (r < 0) { errno_ = (int)-r; return -1; }
        return (int)r;
    }
    const char *path_env = 0;
    if (environ) for (int i = 0; environ[i]; i++)
        if (strncmp(environ[i], "PATH=", 5) == 0) { path_env = environ[i] + 5; break; }
    if (!path_env) path_env = ".:/:/bin";
    char buf[256];
    const char *s = path_env;
    while (*s) {
        const char *seg = s;
        while (*s && *s != ':') s++;
        int slen = (int)(s - seg);
        if (slen == 0) slen = 1;
        if (slen + (int)strlen(file) + 2 > (int)sizeof(buf)) { errno_ = 36; return -1; }
        if (slen == 1 && seg[0] == 0) memcpy(buf, ".", 2);
        else memcpy(buf, seg, slen);
        buf[slen] = '/';
        strcpy(buf + slen + 1, file);
        long r = sys_execve(buf, argv, (char *const []){ 0 });
        if (r >= 0) return (int)r;
        if (*s == ':') s++;
    }
    errno_ = 2;
    return -1;
}

int execl(const char *path, const char *arg, ...)
{
    va_list ap;
    va_start(ap, arg);
    char *argv[16];
    int n = 0;
    argv[n++] = (char *)arg;
    for (;;) {
        const char *a = va_arg(ap, const char *);
        if (!a || n >= 15) break;
        argv[n++] = (char *)a;
    }
    argv[n] = 0;
    va_end(ap);
    return execv(path, argv);
}

int execlp(const char *file, const char *arg, ...)
{
    va_list ap;
    va_start(ap, arg);
    char *argv[16];
    int n = 0;
    argv[n++] = (char *)arg;
    for (;;) {
        const char *a = va_arg(ap, const char *);
        if (!a || n >= 15) break;
        argv[n++] = (char *)a;
    }
    argv[n] = 0;
    va_end(ap);
    return execvp(file, argv);
}

void _exit(int status)
{
    extern void stdout_flush(void);
    stdout_flush();      /* buffered text must reach the console even here */
    sys_exit(status);
    for (;;) ;
}
static int env_owned;  /* environ array was malloc'd by putenv/clearenv */

int clearenv(void)
{
    if (env_owned && environ) free(environ);
    environ = 0;
    env_owned = 0;
    return 0;
}

int putenv(char *str)
{
    if (!str || !*str) return -1;
    size_t n = 0;
    while (str[n] && str[n] != '=') n++;
    int count = 0;
    if (environ) while (environ[count]) count++;
    char **arr = malloc(sizeof(char *) * (count + 2));
    if (!arr) return -1;
    int i = 0;
    for (; i < count; i++) {
        size_t m = 0;
        while (environ[i][m] && environ[i][m] != '=') m++;
        if (m == n && !strncmp(environ[i], str, n)) {
            /* Do not free environ[i]: the initial entries point at the
               kernel-built stack strings, not heap allocations.  Freeing
               them corrupts the heap freelist and later pointers become
               garbage (observed as ld child trapping in a PATH scan). */
            arr[i] = 0;             /* placeholder, filled below */
            break;
        }
        arr[i] = environ[i];
    }
    char *copy = malloc(strlen(str) + 1);
    if (!copy) { free(arr); return -1; }
    strcpy(copy, str);
    if (i < count) arr[i] = copy;
    else arr[count] = copy;
    arr[count + 1] = 0;
    if (i < count) arr[count] = 0;   /* replacement keeps the count: terminator at [count] */
    /* entries after a replaced one still need copying */
    for (int j = i + 1; j < count; j++) arr[j] = environ[j];
    if (env_owned && environ) free(environ);
    environ = arr;
    env_owned = 1;
    return 0;
}

int mknod(const char *path, long mode, long dev)
{
    (void)dev;
    /* ramfs has no device files: create a regular file via open(O_CREAT) */
    return open(path, 1 | 64, (int)mode);
}
int mkfifo(const char *path, long mode) { (void)mode; return mknod(path, 0, 0); }

ssize_t read(int fd, void *buf, size_t count)
{
    return (ssize_t)sys_read(fd, (char *)buf, (long)count);
}

ssize_t write(int fd, const void *buf, size_t count)
{
    return (ssize_t)sys_write(fd, (const char *)buf, (long)count);
}

pid_t waitpid(pid_t pid, int *status, int options)
{
    return (pid_t)sys_wait4(pid, status, options);
}

pid_t wait(int *status)
{
    return waitpid(-1, status, 0);
}

/* ramfs has no symlinks; emulate by copying target's contents */
int symlink(const char *target, const char *linkpath)
{
    char buf[512];
    int n, fd;
    fd = sys_open(target, 0, 0);
    if (fd < 0) return (int)sys_mkdirat(linkpath, 0777);
    n = sys_read(fd, buf, sizeof(buf));
    if (n < 0) n = 0;
    sys_close(fd);
    fd = sys_open(linkpath, 1 | 64, 0);
    if (fd >= 0) { sys_write(fd, buf, n); sys_close(fd); }
    return 0;
}

int link(const char *oldpath, const char *newpath) { return symlink(oldpath, newpath); }
