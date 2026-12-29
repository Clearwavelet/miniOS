#ifndef _SYS_MMAN_H
#define _SYS_MMAN_H
#ifdef __cplusplus
extern "C" {
#endif

#define PROT_NONE  0
#define PROT_READ  1
#define PROT_WRITE 2
#define PROT_EXEC  4

#define MAP_SHARED    0x01
#define MAP_PRIVATE   0x02
#define MAP_FAILED    ((void *)-1)
#define MAP_ANONYMOUS 0x20
#define MAP_GROWSDOWN 0x0100

#define MS_ASYNC 1
#define MS_SYNC  2

extern void *mmap(void *addr, unsigned long len, int prot, int flags, int fd, long offset);
extern int munmap(void *addr, unsigned long len);
extern int mprotect(void *addr, unsigned long len, int prot);
extern int msync(void *addr, unsigned long len, int flags);

#ifdef __cplusplus
}
#endif
#endif
