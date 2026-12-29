/*
 * dir.c / unistd.c - directory iteration and thin POSIX wrappers.
 */
#include <dirent.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>

int errno_ = 0;

long write_(int fd, const char *buf, long n) { return sys_write(fd, buf, n); }
long read_(int fd, char *buf, long n)       { return sys_read(fd, buf, n); }
void  exit_(int code)                       { sys_exit(code); while (1); }
long  getpid(void)                         { return sys_getpid(); }

DIR *opendir(const char *path)
{
    int fd = (int)sys_open(path, 0, 0);
    if (fd < 0) { errno_ = 2; return 0; }
    DIR *d = malloc(sizeof(DIR));
    if (!d) { sys_close(fd); errno_ = 12; return 0; }
    d->fd = fd; d->len = 0; d->pos = 0;
    return d;
}

struct dirent *readdir(DIR *d)
{
    if (!d) return 0;
    if (d->pos >= d->len) {
        d->len = sys_getdents64(d->fd, d->buf, sizeof(d->buf));
        d->pos = 0;
        if (d->len <= 0) return 0;
    }
    struct dirent *e = (struct dirent *)(d->buf + d->pos);
    d->pos += e->d_reclen;
    return e;
}

int closedir(DIR *d)
{
    if (!d) return -1;
    sys_close(d->fd);
    free(d);
    return 0;
}

int unlink(const char *path)
{
    return (int)sys_unlink(path);
}

int stat(const char *path, struct stat *buf)
{
    long r = sys_fstatat(AT_FDCWD, path, buf, 0);
    if (r < 0) { errno = (int)-r; return -1; }
    return 0;
}

int lstat(const char *path, struct stat *buf)
{
    long r = sys_fstatat(AT_FDCWD, path, buf, AT_SYMLINK_NOFOLLOW);
    if (r < 0) { errno = (int)-r; return -1; }
    return 0;
}

int fstat(int fd, struct stat *buf)
{
    long r = sys_fstat(fd, buf);
    if (r < 0) { errno = (int)-r; return -1; }
    return 0;
}
