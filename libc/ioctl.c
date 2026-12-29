/* ioctl for miniOS libc: forwarded to the kernel (SYS_IOCTL = 29),
   which owns the termios state (canonical vs raw) and terminal size. */
#include <sys/ioctl.h>
#include <termios.h>
#include <stdarg.h>
#include <errno.h>

long sys_ioctl(int fd, unsigned long request, void *arg)
{
    register long a7 asm("a7") = 29;   /* SYS_IOCTL */
    register long a0 asm("a0") = fd;
    register long a1 asm("a1") = (long)request;
    register long a2 asm("a2") = (long)arg;
    __asm__ volatile("ecall" : "+r"(a0)
                     : "r"(a7), "r"(a1), "r"(a2)
                     : "memory");
    return a0;
}

int ioctl(int fd, unsigned long request, ...)
{
    va_list ap;
    va_start(ap, request);
    void *arg = va_arg(ap, void *);
    va_end(ap);
    long r = sys_ioctl(fd, request, arg);
    if (r < 0) { errno_ = (int)-r; return -1; }
    return (int)r;
}

int isatty(int fd)
{
    /* fds 0,1,2 are the UART; others are files/pipes. */
    struct termios t;
    return ioctl(fd, TCGETS, &t) == 0;
}

long sys_fcntl(int fd, int cmd, long arg)
{
    register long a7 asm("a7") = 25;   /* SYS_FCNTL */
    register long a0 asm("a0") = fd;
    register long a1 asm("a1") = cmd;
    register long a2 asm("a2") = arg;
    __asm__ volatile("ecall" : "+r"(a0)
                     : "r"(a7), "r"(a1), "r"(a2)
                     : "memory");
    return a0;
}

int fcntl(int fd, int cmd, ...)
{
    /* The variadic argument is an int for every command we support
       (F_DUPFD/F_DUPFD_CLOEXEC minimum, F_SETFD flag, F_SETFL flags);
       dropping it (as the old stub did) made F_DUPFD return 0, which
       ash's savefd() then mistook for a dup and closed the original fd. */
    va_list ap;
    va_start(ap, cmd);
    long arg = 0;
    if (cmd != 1 && cmd != 3)            /* F_GETFD / F_GETFL take no argument */
        arg = (long)va_arg(ap, int);
    va_end(ap);
    long r = sys_fcntl(fd, cmd, arg);
    if (r < 0) { errno_ = (int)-r; return -1; }
    return (int)r;
}
