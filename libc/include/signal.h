#ifndef _SIGNAL_H
#define _SIGNAL_H
#ifdef __cplusplus
extern "C" {
#endif

typedef unsigned long sigset_t;

typedef void (*sighandler_t)(int);

#define SIGHUP    1
#define SIGINT    2
#define SIGQUIT   3
#define SIGILL    4
#define SIGABRT   6
#define SIGFPE    8
#define SIGKILL   9
#define SIGSEGV  11
#define SIGPIPE  13
#define SIGALRM  14
#define SIGTERM  15
#define SIGCHLD  17
#define SIGCONT  18
#define SIGSTOP  19
#define SIGTSTP  20
#define SIGUSR1  10
#define SIGUSR2  12
#define SIGVTALRM 26
#define SIGPROF   27
#define SIGWINCH  28
#define SIGIO     29
#define SIGXCPU   24
#define SIGXFSZ   25
#define SIGSTKFLT 16
#define SIGPWR    30
#define SIGSYS    31
#define SIG_DFL  ((sighandler_t)0)
#define SIG_IGN  ((sighandler_t)1)
#define SIG_ERR  ((sighandler_t)-1)

struct sigaction {
    sighandler_t sa_handler;
    sigset_t     sa_mask;
    unsigned long sa_flags;
};

#define SA_RESTART  0x10000000
#define SA_NOCLDSTOP 0x00000008

extern int sigaction(int sig, const struct sigaction *act, struct sigaction *old);
extern sighandler_t signal(int sig, sighandler_t handler);
extern int kill(int pid, int sig);
extern int sigemptyset(sigset_t *set);
extern int sigfillset(sigset_t *set);
extern int sigaddset(sigset_t *set, int sig);
extern int sigprocmask(int how, const sigset_t *set, sigset_t *old);
extern int sigpending(sigset_t *set);
extern const char *strsignal(int sig);
extern int sigismember(const sigset_t *set, int sig);
extern int sigdelset(sigset_t *set, int sig);
extern int sigisemptyset(const sigset_t *set);

#define SIGTTOU 22
#define SIGTTIN 21
#define SIG_BLOCK 0
#define SIG_UNBLOCK 1
#define SIG_SETMASK 2

#define NSIG 65
int raise(int sig);
int sigsuspend(const void *mask);
#ifdef __cplusplus
}
#endif
#endif
