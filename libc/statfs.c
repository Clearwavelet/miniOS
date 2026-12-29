/* statfs/statvfs/sysconf for miniOS libc: fixed ramfs geometry. */
#include <sys/statfs.h>
#include <unistd.h>
#include <fcntl.h>
#include <limits.h>

#define RAMFS_TOTAL_KB 4096UL

static void fill_statfs(struct statfs *s)
{
    s->f_type = 0x524653;
    s->f_bsize = 4096;
    s->f_frsize = 4096;
    s->f_blocks = RAMFS_TOTAL_KB * 1024 / 4096;
    s->f_bfree = s->f_blocks / 2;
    s->f_bavail = s->f_bfree;
    s->f_files = 64;
    s->f_ffree = 60;
    s->f_fsid = 0;
    s->f_namelen = NAME_MAX;
    s->f_flags = ST_RDONLY;
}

int statfs(const char *path, struct statfs *buf)
{
    (void)path;
    if (!buf) return -1;
    fill_statfs(buf);
    return 0;
}

int fstatfs(int fd, struct statfs *buf)
{
    (void)fd;
    if (!buf) return -1;
    fill_statfs(buf);
    return 0;
}

int statvfs(const char *path, struct statvfs *buf)
{
    struct statfs s;
    statfs(path, &s);
    if (!buf) return -1;
    buf->f_bsize = s.f_bsize;
    buf->f_frsize = s.f_frsize;
    buf->f_blocks = s.f_blocks;
    buf->f_bfree = s.f_bfree;
    buf->f_bavail = s.f_bavail;
    buf->f_files = s.f_files;
    buf->f_ffree = s.f_ffree;
    buf->f_fsid = s.f_fsid;
    buf->f_namemax = s.f_namelen;
    buf->f_flag = s.f_flags;
    return 0;
}

int fstatvfs(int fd, struct statvfs *buf)
{
    struct statfs s;
    fstatfs(fd, &s);
    if (!buf) return -1;
    buf->f_bsize = s.f_bsize;
    buf->f_frsize = s.f_frsize;
    buf->f_blocks = s.f_blocks;
    buf->f_bfree = s.f_bfree;
    buf->f_bavail = s.f_bavail;
    buf->f_files = s.f_files;
    buf->f_ffree = s.f_ffree;
    buf->f_fsid = s.f_fsid;
    buf->f_namemax = s.f_namelen;
    buf->f_flag = s.f_flags;
    return 0;
}

long sysconf(int name)
{
    switch (name) {
#ifdef _SC_PAGESIZE
    case _SC_PAGESIZE: return 4096;
#endif
#ifdef _SC_NPROCESSORS_ONLN
    case _SC_NPROCESSORS_ONLN: return 1;
#endif
#ifdef _SC_OPEN_MAX
    case _SC_OPEN_MAX: return 64;
#endif
#ifdef _SC_HOST_NAME_MAX
    case _SC_HOST_NAME_MAX: return 64;
#endif
    default: return -1;
    }
}