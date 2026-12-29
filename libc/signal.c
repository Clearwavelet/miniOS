/* signal stubs for miniOS libc: the kernel records handlers but does not
   yet deliver asynchronous signals; sleep/hush poll instead. */
#include <signal.h>
#include <stdlib.h>
#include <sys/types.h>
#include <unistd.h>
#include <termios.h>

static sighandler_t handlers[32];

int sigaction(int sig, const struct sigaction *act, struct sigaction *old)
{
    if (sig < 0 || sig >= 32)
        return -1;
    if (old) {
        old->sa_handler = handlers[sig];
        old->sa_mask = 0;
        old->sa_flags = 0;
    }
    if (act)
        handlers[sig] = act->sa_handler;
    return 0;
}

sighandler_t signal(int sig, sighandler_t handler)
{
    if (sig < 0 || sig >= 32)
        return SIG_ERR;
    sighandler_t old = handlers[sig];
    handlers[sig] = handler;
    return old;
}

int sigemptyset(sigset_t *set) { if (set) *set = 0; return 0; }
int sigfillset(sigset_t *set)  { if (set) *set = ~0UL; return 0; }
int sigaddset(sigset_t *set, int sig)
{
    if (set && sig >= 0 && sig < 64)
        *set |= (1UL << sig);
    return 0;
}
int sigprocmask(int how, const sigset_t *set, sigset_t *old)
{
    (void)how; (void)set; (void)old;
    return 0;
}
int sigpending(sigset_t *set) { if (set) *set = 0; return 0; }

int kill(int pid, int sig)
{
    (void)pid; (void)sig;
    return 0; /* delivery TODO: kernel-side pending mask */
}

/* Process-group stubs: miniOS has no process groups, so a process is
   its own group.  ash's job control calls these but the kernel does
   not enforce group membership. */
pid_t getpgrp(void) { return getpid(); }
pid_t getpgid(pid_t pid) { return pid ? pid : getpid(); }
int setpgid(pid_t pid, pid_t pgid) { (void)pid; (void)pgid; return 0; }
int killpg(pid_t pgid, int sig) { (void)pgid; (void)sig; return 0; }
pid_t tcgetpgrp(int fd) { (void)fd; return getpid(); }
int tcsetpgrp(int fd, pid_t pgrp) { (void)fd; (void)pgrp; return 0; }