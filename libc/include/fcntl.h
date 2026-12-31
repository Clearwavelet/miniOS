#ifndef _FCNTL_H
#define _FCNTL_H
#ifdef __cplusplus
extern "C" {
#endif
#include <sys/types.h>
#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR   2
#define O_CREAT  64
#define O_EXCL   128
#define O_TRUNC  512
#define O_APPEND 1024
#define O_NOFOLLOW   131072
#define O_NONBLOCK   2048
#define O_SYNC      1052672
#define O_DSYNC     4096
#define O_DIRECTORY 65536
#define O_CLOEXEC  2097152
#define O_NOATIME  1048576

#define F_DUPFD 0
#define F_DUPFD_CLOEXEC 51
#define F_GETFL 3
#define F_SETFL 4

int fcntl(int fd, int cmd, ...);
long sys_fcntl(int, int, long);
#define AT_FDCWD (-100)
#define O_NOCTTY 000000256
#define F_RDLCK 0
#define F_WRLCK 1
#define F_UNLCK 2
/* record locking: the asm-generic numbers Linux/riscv uses (the old
   7/8/9 values here disagreed with these further down) */
#define F_GETLK 5
#define F_SETLK 6
#define F_SETLKW 7

struct flock {
    short l_type;
    short l_whence;
    off_t l_start;
    off_t l_len;
    int   l_pid;
};
extern int fcntl(int fd, int cmd, ...);
#define F_DUPFD 0
#define F_GETFD 1
#define F_SETFD 2
#define F_GETFL 3
#define F_SETFL 4
#define FD_CLOEXEC 1

#ifdef __cplusplus
}
#endif
#endif
