#ifndef _SYS_STAT_H
#define _SYS_STAT_H
#ifdef __cplusplus
extern "C" {
#endif
#include <time.h>
/* Layout mirrored by kernel/proc.c SYS_NEWFSTATAT. */
struct stat {
    unsigned long st_dev;
    unsigned long st_ino;
    unsigned int  st_mode;
    unsigned int  st_nlink;
    unsigned int  st_uid;
    unsigned int  st_gid;
    unsigned int  __pad0;
    unsigned long st_rdev;
    long          st_size;
    long          st_atime, st_atim_nsec;
    long          st_mtime, st_mtim_nsec;
    long          st_ctime, st_ctim_nsec;
    long          st_blksize;
    long          st_blocks;
    struct timespec st_atim;
    struct timespec st_mtim;
    struct timespec st_ctim;
    long          __unused[3];
};
#define S_IFMT  0170000
#define S_IFDIR  0040000
#define S_IFREG  0100000
#define S_IRUSR  0400
#define S_IWUSR  0200
#define S_IXUSR  0100
#define S_IRGRP  0040
#define S_IWGRP  0020
#define S_IXGRP  0010
#define S_IROTH  0004
#define S_IWOTH  0002
#define S_IXOTH  0001
#define S_ISDIR(m)  (((m) & 0170000) == S_IFDIR)
#define S_ISREG(m)  (((m) & 0170000) == S_IFREG)

#define S_IFLNK  0120000
#define S_IFCHR  0020000
#define S_IFBLK  0060000
#define S_IFIFO  0010000
#define S_IFSOCK 0140000

#define S_ISLNK(m)  (((m) & 0170000) == S_IFLNK)
#define S_ISCHR(m)  (((m) & 0170000) == S_IFCHR)
#define S_ISBLK(m)  (((m) & 0170000) == S_IFBLK)
#define S_ISFIFO(m) (((m) & 0170000) == S_IFIFO)
#define S_ISSOCK(m) (((m) & 0170000) == S_IFSOCK)

#define S_ISUID  04000
#define S_ISGID  02000
#define S_ISVTX  01000

#define S_IRWXU 0700
#define S_IRUSR 0400
#define S_IWUSR 0200
#define S_IXUSR 0100
#define S_IRWXG 0070
#define S_IRGRP 0040
#define S_IWGRP 0020
#define S_IXGRP 0010
#define S_IRWXO 0007
#define S_IROTH 0004
#define S_IWOTH 0002
#define S_IXOTH 0001

#include <sys/types.h>
#ifndef AT_FDCWD
#define AT_FDCWD -100          /* <fcntl.h> owns this one */
#endif
#define AT_REMOVEDIR 0x200
#define AT_SYMLINK_NOFOLLOW 0x100

int stat(const char *path, struct stat *buf);
int lstat(const char *path, struct stat *buf);
int fstat(int fd, struct stat *buf);

struct timeval;
int mknod(const char *path, long mode, long dev);
int mkfifo(const char *path, long mode);

#include <sys/types.h>
int   umask(int mask);
int   utimensat(int dirfd, const char *path, const struct timespec *times, int flags);
int   futimens(int fd, const struct timespec times[2]);

#ifdef __cplusplus
}
#endif
#endif
