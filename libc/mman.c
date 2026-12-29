/* mmap/munmap for miniOS libc: thin syscall wrappers. */
#include <sys/mman.h>
#include <unistd.h>
#include <errno.h>

extern long sys_mmap(long);
extern long sys_brk(long);

void *mmap(void *addr, unsigned long len, int prot, int flags, int fd, long offset)
{
    (void)addr; (void)fd; (void)offset;
    long r = sys_mmap((long)len);
    return (r < 0) ? MAP_FAILED : (void *)r;
}

int munmap(void *addr, unsigned long len)
{
    (void)addr; (void)len; /* kernel keeps the slab; TODO free */
    return 0;
}

int mprotect(void *addr, unsigned long len, int prot)
{
    (void)addr; (void)len; (void)prot;
    return 0;
}

int msync(void *addr, unsigned long len, int flags)
{
    (void)addr; (void)len; (void)flags;
    return 0;
}