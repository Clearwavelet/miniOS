#ifndef _SYS_WAIT_H
#define _SYS_WAIT_H
#ifdef __cplusplus
extern "C" {
#endif
#include <sys/types.h>
#define WIFEXITED(s)   (((s) & 0x7f) == 0)
#define WEXITSTATUS(s) (((s) >> 8) & 0xff)
#define WTERMSIG(s)    ((s) & 0x7f)
#define WIFSIGNALED(s) (((s) & 0x7f) != 0 && ((s) & 0xff00) != 0xff00)
#define WIFSTOPPED(s)  (((s) & 0xff) == 0x7f)
#define WSTOPSIG(s)    (((s) >> 8) & 0xff)
#define WCOREDUMP(s)   (((s) & 0x80) != 0)
pid_t wait(int *status);
pid_t waitpid(pid_t pid, int *status, int options);

#define WNOHANG 1
#define WUNTRACED 2
#ifdef __cplusplus
}
#endif
#endif
