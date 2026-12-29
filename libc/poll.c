/* poll for miniOS libc: checks UART line-status for tty fds and reports
   open fds as ready otherwise (kernel has no async notification yet). */
#include <poll.h>
#include <unistd.h>
#include <sys/stat.h>

#define UART0 0x10000000UL
#define UART_LSR 5

static int uart_ready(void)
{
    volatile unsigned char *lsr = (volatile unsigned char *)(UART0 + UART_LSR);
    return (*lsr & 0x1) ? 1 : 0;
}

int poll(struct pollfd *fds, unsigned long nfds, int timeout)
{
    (void)timeout;
    int n = 0;
    for (unsigned long i = 0; i < nfds; i++) {
        fds[i].revents = 0;
        if (fds[i].fd < 0) {
            fds[i].revents = POLLNVAL;
            n++;
            continue;
        }
        if (fds[i].events & POLLIN) {
            /* tty: data in receive register; everything else: assume ready */
            if (uart_ready())
                fds[i].revents |= POLLIN;
            else if (fds[i].fd != 0)
                fds[i].revents |= POLLIN | POLLRDNORM;
        }
        if (fds[i].events & POLLOUT)
            fds[i].revents |= POLLOUT | POLLWRNORM;
        if (fds[i].revents)
            n++;
    }
    return n;
}