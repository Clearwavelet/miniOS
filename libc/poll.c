/* poll for miniOS libc.  The kernel performs an immediate readiness query
 * (SYS_PPOLL); this wrapper adds the timeout/yield loop because miniOS has
 * no asynchronous poll notification interrupt. */
#include <poll.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>

static long poll_now(struct pollfd *fds, unsigned long nfds)
{
    register long a7 asm("a7") = 73; /* SYS_PPOLL */
    register long a0 asm("a0") = (long)fds;
    register long a1 asm("a1") = (long)nfds;
    __asm__ volatile("ecall" : "+r"(a0) : "r"(a7), "r"(a1) : "memory");
    return a0;
}

static long millis(const struct timespec *ts)
{
    return ts->tv_sec * 1000L + ts->tv_nsec / 1000000L;
}

int poll(struct pollfd *fds, unsigned long nfds, int timeout)
{
    struct timespec start, now;
    long started = 0;

    if (timeout >= 0) {
        clock_gettime(CLOCK_REALTIME, &start);
        started = millis(&start);
    }
    for (;;) {
        long n = poll_now(fds, nfds);
        if (n < 0) {
            errno_ = (int)-n;
            return -1;
        }
        if (n > 0 || timeout == 0)
            return (int)n;
        if (timeout >= 0) {
            clock_gettime(CLOCK_REALTIME, &now);
            if (millis(&now) - started >= timeout)
                return 0;
        }
        sys_yield();
    }
}
