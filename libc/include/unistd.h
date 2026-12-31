#ifndef _UNISTD_H
#define _UNISTD_H
#ifdef __cplusplus
extern "C" {
#endif
#include <stddef.h>
#include <sys/types.h>
long sys_write(int, const char *, long);
long sys_read(int, char *, long);
#include <sys/types.h>
ssize_t read(int fd, void *buf, size_t count);
ssize_t write(int fd, const void *buf, size_t count);
long sys_exit(int);
long sys_getpid(void);
long sys_brk(long);
long sys_open(const char *, int, int);
long sys_close(int);
long sys_unlink(const char *);
long sys_getdents64(int, char *, long);
long sys_fstatat(int, const char *, void *, int);
long sys_fstat(int, void *);
long sys_wait4(int, int *, int);
long sys_execve(const char *, char *const [], char *const []);
long sys_pipe2(int *);
long sys_fork(void);
void sys_yield(void);
long write_(int, const char *, long);
long read_(int, char *, long);
void exit_(int);
long getpid(void);
#define STDIN_FILENO  0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2

#define R_OK 4
#define W_OK 2
#define X_OK 1
#define F_OK 0

#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2

int isatty(int fd);

int open(const char *path, int flags, ...);
long sys_openat(int dirfd, const char *path, int flags, int mode);
int close(int fd);
unsigned alarm(unsigned seconds);
long pathconf(const char *path, int name);
#define _PC_PATH_MAX 20
int dup(int oldfd);
int dup2(int oldfd, int newfd);
long sys_dup3(int, int, int);
long lseek(int fd, long off, int whence);
int ftruncate(int fd, long len);
int truncate(const char *path, long len);
pid_t fork(void);
pid_t vfork(void);
#include <stdarg.h>
int symlink(const char *target, const char *linkpath);
int link(const char *oldpath, const char *newpath);
void _exit(int status);
int putenv(char *str);
int execl(const char *path, const char *arg, ...);
int execlp(const char *file, const char *arg, ...);
int execv(const char *path, char *const argv[]);
int execvp(const char *file, char *const argv[]);
int execve(const char *path, char *const argv[], char *const envp[]);
int pipe(int fds[2]);
int rmdir(const char *path);
int mkdir(const char *path, long mode);
long sys_mkdirat(const char *, int);
long getuid(void);
long geteuid(void);
long getgid(void);
long getegid(void);
int getpagesize(void);
long sysconf(int name);
int chown(const char *path, uid_t owner, gid_t group);
int lchown(const char *path, uid_t owner, gid_t group);
int chmod(const char *path, long mode);
int fchmod(int fd, long mode);
int chdir(const char *path);
char *getcwd(char *buf, size_t size);
int system(const char *cmd);
int rename(const char *oldpath, const char *newpath);
long sys_renameat(const char *, const char *);

int unlink(const char *path);
extern char **environ;
int access(const char *path, int mode);
ssize_t readlink(const char *path, char *buf, ssize_t size);
char *realpath(const char *path, char *resolved);
unsigned sleep(unsigned seconds);
int getgroups(int size, gid_t list[]);
int clearenv(void);
pid_t getpid_(void);


#define PRIO_PROCESS 0
#define PRIO_PGRP 1
#define PRIO_USER 2
#define PRIO_MAX 20
extern int nice(int inc);
extern int getpriority(int which, int who);
extern int setpriority(int which, int who, int prio);
extern pid_t getpgrp(void);
extern int setpgid(pid_t pid, pid_t pgid);
extern pid_t getpgid(pid_t pid);
extern int killpg(pid_t pgid, int sig);
extern pid_t setsid(void);
extern pid_t getsid(pid_t pid);

#define _SC_CLK_TCK 2
#ifdef __cplusplus
}
#endif
#endif

pid_t getppid(void);
int   chroot(const char *path);
int   fchdir(int fd);
int   setuid(uid_t uid);
int   setgid(gid_t gid);
int   seteuid(uid_t uid);
int   setegid(gid_t gid);
int   ttyname_r(int fd, char *buf, size_t buflen);
