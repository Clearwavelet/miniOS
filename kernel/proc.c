/*
 * proc.c - multi-process support: process table, round-robin scheduler,
 * Sv32 page tables, pipes, and the syscall dispatcher.
 *
 * Address map (QEMU virt, -m 512M):
 *   0x80400000  process slots, 80 MiB each; slot i at
 *               PROC_VA_BASE + i * PROC_SIZE (physical, 0x80400000..0x9c400000)
 *   0x90000000  kernel image (above all slots, so the window remap
 *               never covers kernel .rodata/.bss)
 *
 * Sv39 paging: every page table maps all gigapages identically
 * EXCEPT L1 bucket 2, whose L2 (indices 2..33, VA [0x80400000,0x84400000))
 * is a per-slot window over that slot's region. U-mode therefore always
 * sees its own region at VA 0x80400000 (the link address of programs.lds),
 * while the kernel can still reach every slot through the identity buckets.
 */

#include "miniOS.h"
#include "mini_net.h"
#include "mini_sock.h"
#include <sys/stat.h>
#include <poll.h>
#include <sys/socket.h>
#include <time.h>
#include <errno.h>
#include "string.h"

/* wall clock from CLINT mtime: QEMU virt CLINT base is 0x02000000
   (not 0x20000000); mtimer starts at +0x4000 and mtime at +0xBFF8
   within it, i.e. 0x0200BFF8.  10 MHz on qemu virt. */
static long boot_mtime = -1;
#define MTIME_ADDR 0x0200bff8UL
#define MTIME_FREQ 10000000L

typedef char dir_names_t[MAX_FILENAME];
#define MAX_RAMFS_FILES 64

#define NPROCS   4
#define FRAME_SZ 272                 /* trap.S push block */
#define FD_NONE  0
#define FD_TTY   1
#define FD_PIPE  2
#define FD_FILE  3
#define FD_DIR   4
#define FD_NULL  5        /* /dev/null: reads EOF, writes discarded */
#define FD_SOCKET 6       /* kernel-owned IPv4 socket table entry */

/* Why a state-2 process sleeps; the scheduler wakes it only when the
   event itself happened (uart input, a zombie child, pipe space/data). */
#define BLK_CONSOLE 1
#define BLK_CHILD   2
#define BLK_PIPE_RD 3
#define BLK_PIPE_WR 4
#define BLK_SOCKET  5

#define BLK_OP_CONNECT 1
#define BLK_OP_READ    2
#define BLK_OP_WRITE   3

struct fdent {
    int type;
    int pipe_idx;        /* pipe index for FD_PIPE */
    int sock_idx;        /* socket index for FD_SOCKET */
    int ino;             /* inode for FD_FILE / FD_DIR */
    int off;             /* file offset */
    int cloexec;        /* close on execve (O_CLOEXEC / F_SETFD) */
    int nonblock;       /* O_NONBLOCK for socket/pipe reads and writes */
    int pipe_wr;        /* 1 if this FD_PIPE entry is the write end */
};

struct proc {
    int  used;
    int  pid;
    int  ppid;
    int  state;              /* 0 ready, 1 running, 2 blocked, 3 zombie */
    char name[16];
    long frame_sp;           /* trap frame base (trap.S layout) */
    long sepc;
    long stack_top;          /* WINDOW address: every slot maps the window onto
                                its own region, so this is the same value in
                                every process (a slot-based address is only
                                identity-mapped, i.e. U=0: user code faults) */
    int  just_execved;       /* set by SYS_EXECVE: the new image gets a brand
                                new frame/stack, so the frame that trapped
                                this syscall must not be resumed */
    long exec_frame;         /* that fresh frame, handed over by trap_dispatch */
    long gp;                /* window VA of __global_pointer$ (0 = unset) */
    long exit_status;
    long brk, heap_top;
    long mmap_next;           /* top-down mmap arena: SYS_MMAP carves pages
                               below this, SYS_BRK may not grow past it */
    struct fdent fd[16];
    unsigned pending, masked;
    long sig_handler[32];          /* user handler VA, 0 = default, -1 = ignore */
    int  cwd_ino;                  /* current directory inode (1 = root) */
    unsigned uid, euid, gid, egid;
    unsigned umask;
    int  blocked_on;                 /* BLK_* above, 0 = not waiting */
    int  blk_op;                     /* socket operation for BLK_SOCKET */
    long blk_arg;                    /* pipe index, socket index or pid */
    char inbuf[256];                 /* buffered console line for fd 0 */
    int  in_off, in_len;
    int  in_collecting;             /* 1 while a line is being assembled */
    int  tty_raw;                  /* 1: fd 0 read returns bytes immediately */
    unsigned long seen_sys;          /* bitmask: report each unknown syscall once */
    int  sys_ring[16];               /* last 16 syscall numbers, for fault logs */
    unsigned sys_seq;
};

/* Per-slot page tables: L1 (root) and L2 (bucket-513 window).
   Both must be 4-KiB aligned for Sv32 PPN encoding. */
static long l1_tab[NPROCS][512] __attribute__((aligned(4096)));
static long l2_tab[NPROCS][512] __attribute__((aligned(4096)));
static long kroot_l1[512]       __attribute__((aligned(4096)));

static struct proc procs[NPROCS];
static struct proc *cur = 0;
static int next_pid = 1;

/* pipes */
struct pipefd {
    int  used;
    char buf[PIPE_CAP];
    int  head, tail, cap_used;
    int  rpid, wpid;         /* pid blocked reading / writing */
    int  nwr;                /* number of open write ends */
};
static struct pipefd pipes[MAX_PIPES];

/* read by trap.S after trap_handler returns */
long g_next_sp;
long g_next_satp;   /* page table trap.S must load before it touches
                       g_next_sp: switching satp inside C would remap
                       trap_handler's own stack frame (it lives on the
                       trapped process's user stack) into another slot */

/* Why the scheduler gave up: the last process to leave, and its status. */
static int  last_exit_pid;
static int  last_exit_status;
static const char *last_exit_name;

/* A read that found nothing pending blocks its caller; that must not look
   like EOF (read() == 0), or a shell such as BusyBox hush treats the console
   as closed and exits after its first read.  Handlers that block the caller
   set this flag and trap_dispatch rewinds sepc, so the ecall runs again when
   the process is woken with data waiting. */
static int syscall_restart;

static void kernel_resume(void);

/* ================= page tables ================= */

/* Sv32 PTE: PPN = phys[33:12] in bits[53:10]; flags V|R|W|X|A|D = 0xCF */
static inline long pte_mega(long phys)
{
    return ((phys & ~0xFFFUL) >> 2) | 0xCF;     /* V R W X A D megapage */
}
static inline long pte_page(long phys)
{
    return ((phys & ~0xFFFUL) >> 2) | 0xCF | 1; /* + bit0 V (already set) */
}

/* Sv39 walk: VA[38:30] picks L1, VA[29:21] picks L2, VA[20:12] picks L3.
   An L1 leaf is 1 GiB, an L2 leaf is 2 MiB; pte_mega encodes a leaf whose
   PPN is 4 KiB-shifted like any other PTE. */
static void build_kroot(void)
{
    /* Kernel view: pure identity gigapages, VA == PA everywhere. */
    for (int b = 0; b < 512; b++)
        kroot_l1[b] = pte_mega((long)b << 30);
}

static void build_pt(int slot)
{
    long region = (long)PROC_VA_BASE + (long)slot * PROC_SIZE;
    long *l1 = l1_tab[slot], *l2 = l2_tab[slot];
    /* L1 default: identity gigapages. */
    for (int b = 0; b < 512; b++)
        l1[b] = pte_mega((long)b << 30);
    /* L1 bucket 2 (VA 0x80000000-0xBFFFFFFF, including every process
       slot) is resolved through this slot's L2, so the window below can
       remap it per process.  The kernel image itself is at 0x90000000
       (L1 bucket 7, an identity gigapage), so it is never remapped. */
    l1[2] = (((long)l2 & ~0xFFFUL) >> 2) | 1;    /* non-leaf: V only */
    for (int i = 0; i < 512; i++)
        l2[i] = pte_mega(0x80000000L + ((long)i << 21));  /* identity 2 MiB */
    /* The window: [0x80400000, 0x80400000+PROC_SIZE) = L2 indices 2..33
       remapped to this slot's own region, 2 MiB per leaf.  User code links
       at 0x80400000 (or at a low base, remapped by the ELF loader); the
       hardware lands it on this slot's physical copy.
       U (bit 4) is required: these pages hold user text/data/stack, and a
       U-mode fetch from a kernel page faults with cause 12.  Everything
       outside the window stays a kernel page, so a stray user pointer
       faults instead of wandering through RAM. */
    for (int i = 0; i < PROC_SIZE / 0x200000; i++)
        l2[2 + i] = pte_mega(region + (long)i * 0x200000) | 0x10;
}

static long satp_of(int slot)
{
    /* Sv39 (mode 8): satp = MODE(8) in bits 63:60 | root-table PPN (pa>>12)
       in bits 43:0.  The old encoding shifted the PA left like a PTE field,
       which left MODE=0 (Bare): translation OFF, every slot ran
       identity-mapped, and forked children silently mutated the parent's
       memory instead of their own copy. */
    return (8L << 60) | ((long)l1_tab[slot] >> 12);
}

static void use_satp(long sa)
{
    __asm__ volatile ("csrw satp, %0; sfence.vma" :: "r"(sa) : "memory");
}

#if MINIOS_TRACE
/* Read a PHYSICAL address safely.  Bucket 513 (the window at 0x80400000) is
   remapped per slot, so a slot region address is NOT identity-mapped while a
   process's own satp is loaded: reading another slot's region under the
   current process's page tables silently reads the current slot instead.
   Switch to the kernel's all-identity root table for the read, then restore
   EXACTLY the satp that was in use: the live C frame of the trap handler is
   stored on the trapped process's user stack, so any other restoration
   corrupts it. */
static long kread_long(long pa)
{
    long save;
    __asm__ volatile ("csrr %0, satp" : "=r"(save));
    use_satp((8L << 60) | ((long)kroot_l1 >> 12));
    long v = *(volatile long *)pa;
    use_satp(save);
    return v;
}
#endif

/* ================= fd helpers ================= */

static int alloc_fd(struct proc *p)
{
    for (int i = 0; i < 16; i++)
        if (p->fd[i].type == FD_NONE) return i;
    return -1;
}

/* Lowest free fd >= min (F_DUPFD / F_DUPFD_CLOEXEC semantics). */
static int alloc_fd_from(struct proc *p, int min)
{
    if (min < 0) min = 0;
    for (int i = min; i < 16; i++)
        if (p->fd[i].type == FD_NONE) return i;
    return -1;
}

static void fd_close_one(struct proc *p, int f)
{
    if (p->fd[f].type == FD_PIPE && p->fd[f].pipe_wr &&
        p->fd[f].pipe_idx >= 0 && p->fd[f].pipe_idx < MAX_PIPES &&
        pipes[p->fd[f].pipe_idx].used &&
        pipes[p->fd[f].pipe_idx].nwr > 0)
        pipes[p->fd[f].pipe_idx].nwr--;
    if (p->fd[f].type == FD_SOCKET)
        mini_sock_release(p->fd[f].sock_idx);
    p->fd[f].type = FD_NONE;
    p->fd[f].pipe_idx = -1;
    p->fd[f].sock_idx = -1;
    p->fd[f].pipe_wr = 0;
    p->fd[f].cloexec = 0;
    p->fd[f].nonblock = 0;
}

static void fd_dup_inc(struct proc *p, int dst)
{
    if (p->fd[dst].type == FD_PIPE && p->fd[dst].pipe_wr &&
        p->fd[dst].pipe_idx >= 0 && p->fd[dst].pipe_idx < MAX_PIPES &&
        pipes[p->fd[dst].pipe_idx].used)
        pipes[p->fd[dst].pipe_idx].nwr++;
    if (p->fd[dst].type == FD_SOCKET)
        mini_sock_addref(p->fd[dst].sock_idx);
}

static void fd_inherit(struct proc *dst, struct proc *src)
{
    for (int i = 0; i < 16; i++) {
        dst->fd[i] = src->fd[i];
        if (dst->fd[i].type == FD_PIPE && dst->fd[i].pipe_wr &&
            dst->fd[i].pipe_idx >= 0 && dst->fd[i].pipe_idx < MAX_PIPES &&
            pipes[dst->fd[i].pipe_idx].used)
            pipes[dst->fd[i].pipe_idx].nwr++;
        if (dst->fd[i].type == FD_SOCKET)
            mini_sock_addref(dst->fd[i].sock_idx);
    }
#if MINIOS_TRACE
    puts("[fdinherit] child pid="); putdec(dst->pid);
    for (int i = 0; i < 6; i++) {
        puts(" fd"); putdec(i); puts("=t"); putdec(dst->fd[i].type);
        puts(" idx"); putdec(dst->fd[i].pipe_idx); puts(" wr"); putdec(dst->fd[i].pipe_wr);
        puts(" ");
    }
    puts("\n");
#endif
}

/* ================= process table ================= */

static struct proc *new_proc(const char *name)
{
    for (int i = 0; i < NPROCS; i++) {
        if (procs[i].used) continue;
        struct proc *p = &procs[i];
        p->used = 1;
        p->pid  = next_pid++;
        p->ppid = cur ? cur->pid : 0;
        p->state = 0;
        memcpy(p->name, name, sizeof(p->name));
        for (int f = 0; f < 16; f++) { p->fd[f].type = FD_NONE; p->fd[f].pipe_idx = -1; p->fd[f].sock_idx = -1; p->fd[f].ino = -1; p->fd[f].off = 0; p->fd[f].cloexec = 0; p->fd[f].nonblock = 0; p->fd[f].pipe_wr = 0; }
        /* stdin/stdout/stderr are the console */
        for (int f = 0; f < 3; f++) { p->fd[f].type = FD_TTY; p->fd[f].pipe_idx = -1; p->fd[f].sock_idx = -1; p->fd[f].ino = -1; p->fd[f].off = 0; p->fd[f].cloexec = 0; p->fd[f].nonblock = 0; p->fd[f].pipe_wr = 0; }
        p->pending = 0; p->masked = 0;
        for (int s = 0; s < 32; s++) p->sig_handler[s] = 0;
        p->cwd_ino = 1; p->uid = p->euid = p->gid = p->egid = 0;
        p->umask = 022;
        p->exit_status = 0;
        p->blocked_on = 0; p->blk_arg = 0; p->blk_op = 0;
        p->in_off = p->in_len = 0;
        p->seen_sys = 0;
        p->sys_seq = 0;
        build_pt(i);
        return p;
    }
    return 0;
}

/* Load an ELF file (by inode) into slot `idx`, streaming segments from
   the disk FS in 4 KiB chunks instead of loading the whole file.
   Returns 0 on success, -1 on bad magic, -2 on segment overflow. */
static int load_elf_slot_from_ino(int idx, int ino, int file_size)
{
    unsigned char eh[64];
    if (ramfs_read_at_ino(ino, 0, eh, 64) != 64 ||
        eh[0] != 0x7f || eh[1] != 'E' || eh[2] != 'L' || eh[3] != 'F') {
        puts("[dbg] load: bad magic\n");
        return -1;
    }
    unsigned long entry  = *(const unsigned long *)(eh + 24);
    unsigned long phoff  = *(const unsigned long *)(eh + 32);
    unsigned short phnum = *(const unsigned short *)(eh + 56);
    if (phnum == 0 || (unsigned long)phnum * 56 > 4096) return -1;
    unsigned char phbuf[4096];
    if (ramfs_read_at_ino(ino, (long)phoff, phbuf, (int)((unsigned long)phnum * 56))
        != (int)((unsigned long)phnum * 56)) return -1;

    struct proc *p = &procs[idx];
    long region = (long)PROC_VA_BASE + (long)idx * PROC_SIZE;
    long max_end = 0;
    unsigned long base_va = 0;
    for (int i = 0; i < phnum; i++) {
        const unsigned char *pt = phbuf + (long)i * 56;
        if ((*(const unsigned long *)(pt + 0) & 0xffffffffUL) != 1) continue;
        unsigned long va = *(const unsigned long *)(pt + 16);
        if (base_va == 0 || va < base_va) base_va = va;
    }
    unsigned char chunk[4096];
    for (int i = 0; i < phnum; i++) {
        const unsigned char *pt = phbuf + (long)i * 56;
        unsigned long ptype = *(const unsigned long *)(pt + 0) & 0xffffffffUL;
        if (ptype != 1) continue;                 /* PT_LOAD only */
        unsigned long off = *(const unsigned long *)(pt + 8);
        unsigned long va  = *(const unsigned long *)(pt + 16);
        unsigned long fsz = *(const unsigned long *)(pt + 32);
        unsigned long sz  = *(const unsigned long *)(pt + 40);
        if (va - base_va + sz > PROC_SIZE) {
            puts("[dbg] load: seg out of range va="); puthex(va, 8);
            puts(" sz="); putdec(sz); putc('\n');
            return -2;
        }
        if (off + fsz > (unsigned long)file_size) {
            puts("[dbg] load: file too short for segment off="); putdec(off);
            puts(" fsz="); putdec(fsz); puts("\n");
            return -3;
        }
        long dst = region + (va - base_va);
        unsigned long done = 0;
        while (done < fsz) {
            int want = (int)(fsz - done); if (want > 4096) want = 4096;
            if (ramfs_read_at_ino(ino, (long)(off + done), chunk, want) != want)
                return -3;
            memcpy((char *)dst + done, chunk, want);
            done += want;
        }
        if (sz > fsz) memset((char *)dst + fsz, 0, sz - fsz);
        /* Relocate absolute pointers in non-executable segments (images
           linked at 0x10000 embed link-space addresses). */
        {
            unsigned long flags = *(const unsigned long *)(pt + 4); /* p_flags */
            if (!(flags & 1) && fsz >= 8) {
                long *q = (long *)dst;
                for (unsigned long k = 0; k + 8 <= fsz; k += 8) {
                    long v = q[k / 8];
                    if (v >= (long)base_va && v < (long)base_va + (long)PROC_SIZE)
                        q[k / 8] = (long)PROC_VA_BASE + (v - (long)base_va);
                }
            }
        }
        long end = (va - base_va) + sz;
        if (end > max_end) max_end = end;
    }

    p->stack_top = (long)PROC_VA_BASE + PROC_SIZE - 4096;
    p->frame_sp  = p->stack_top - FRAME_SZ;
    long *fr = (long *)p->frame_sp;
    for (int i = 0; i < FRAME_SZ / 8; i++) fr[i] = 0;
    /* __global_pointer$ = .sdata base + 2048. */
    p->gp = 0;
    {
        unsigned long shoff = *(const unsigned long *)(eh + 40);
        unsigned short shnum = *(const unsigned short *)(eh + 60);
        unsigned short shstrndx = *(const unsigned short *)(eh + 62);
        if (shoff && shnum && shstrndx < shnum) {
            unsigned char shstr[64];
            if (ramfs_read_at_ino(ino, (long)(shoff + (unsigned long)shstrndx * 64),
                                  shstr, 64) == 64) {
                unsigned long str_off = *(const unsigned long *)(shstr + 24);
                unsigned long str_sz  = *(const unsigned long *)(shstr + 32);
                if (str_sz <= 4096 && str_off + str_sz <= (unsigned long)file_size) {
                    char names[4096];
                    if (ramfs_read_at_ino(ino, (long)str_off, names, (int)str_sz)
                        == (int)str_sz) {
                        for (int i = 0; i < shnum; i++) {
                            unsigned char sh[64];
                            if (ramfs_read_at_ino(ino, (long)(shoff + (unsigned long)i * 64),
                                                  sh, 64) != 64) break;
                            unsigned nm = *(const unsigned *)(sh + 0);
                            unsigned long addr = *(const unsigned long *)(sh + 16);
                            if (nm < str_sz && strcmp(names + nm, ".sdata") == 0) {
                                p->gp = (long)PROC_VA_BASE + (long)(addr - base_va) + 2048;
                                break;
                            }
                        }
                    }
                }
            }
        }
    }
    fr[28] = p->gp;
    p->sepc      = (long)PROC_VA_BASE + (entry - base_va);
    p->just_execved = 0;
    p->brk       = (long)PROC_VA_BASE + ((max_end + 4095) & ~4095UL);
    p->heap_top  = (long)PROC_VA_BASE + PROC_SIZE - 4096 - 0x80000;
    p->mmap_next = p->heap_top - 4096;
    memset((char *)(p->heap_top - 4096), 0, 4096);
    fr[29] = p->heap_top - 4096;
    /* Exit stub in the unused 512 KiB above heap_top: li a7,93; ecall;
       j self.  A bare `main` that simply returns jumps here (a0 = return
       value) instead of jumping to ra=0. */
    {
        unsigned int *q = (unsigned int *)(p->heap_top + 256);
        q[0] = 0x05d00893UL; /* li a7, 93 (SYS_EXIT) */
        q[1] = 0x00000073UL; /* ecall */
        q[2] = 0x0000006fUL; /* jal x0, 0 */
        fr[0] = p->heap_top + 256;
    }
    p->pending = 0;
    p->blocked_on = 0; p->blk_arg = 0;
    p->in_off = p->in_len = 0;
    p->seen_sys = 0;
    p->sys_seq = 0;
    return 0;
}

/* ================= syscalls ================= */

#ifdef MINIOS_DEBUG_WRITE
static int dbg_write_left = 40;
#endif

static long do_write(struct proc *p, long fd, const char *buf, long len)
{
#ifdef MINIOS_DEBUG_WRITE
    if (dbg_write_left > 0) {
        dbg_write_left--;
        puts("[w] pid="); putdec(p->pid);
        puts(" fd="); putdec(fd);
        puts(" buf="); puthex((long)buf, 10);
        puts(" len="); putdec(len);
        puts(" data=");
        for (int k = 0; k < 16 && k < len; k++) putc(buf[k]);
        puts("\n");
    }
#endif
    if (fd >= 0 && fd < 16 && p->fd[fd].type == FD_TTY) {
        for (long i = 0; i < len; i++) putc(buf[i]);
        return len;
    }
    if (fd >= 0 && fd < 16 && p->fd[fd].type == FD_NULL) return len;
    if (fd >= 0 && fd < 16 && p->fd[fd].type == FD_FILE) {
        int n = ramfs_write_at_ino(p->fd[fd].ino, p->fd[fd].off, buf, (int)len);
        if (n < 0) return -ENOSPC;
        p->fd[fd].off += n;
        return n;
    }
    if (fd >= 0 && fd < 16 && p->fd[fd].type == FD_SOCKET) {
        long r = mini_sock_send(p->fd[fd].sock_idx, buf, len, 0, NULL);
        if (r == -EAGAIN && !p->fd[fd].nonblock) {
            p->state = 2;
            p->blocked_on = BLK_SOCKET;
            p->blk_op = BLK_OP_WRITE;
            p->blk_arg = p->fd[fd].sock_idx;
            syscall_restart = 1;
        }
        return r;
    }
    if (fd >= 0 && fd < 16 && p->fd[fd].type == FD_PIPE) {
        struct pipefd *pi = &pipes[p->fd[fd].pipe_idx];
        long i = 0;
        for (; i < len; i++) {
            if (pi->cap_used == PIPE_CAP) {          /* full */
                pi->wpid = p->pid;
                p->state = 2;                        /* block writer */
                p->blocked_on = BLK_PIPE_WR;
                p->blk_arg = p->fd[fd].pipe_idx;
                if (i == 0) syscall_restart = 1;     /* nothing went in yet */
                return i;
            }
            pi->buf[pi->tail] = buf[i];
            pi->tail = (pi->tail + 1) % PIPE_CAP;
            pi->cap_used++;
        }
        if (pi->rpid) {                              /* wake reader */
            for (int k = 0; k < NPROCS; k++)
                if (procs[k].used && procs[k].pid == pi->rpid &&
                    procs[k].state == 2) {
                    procs[k].state = 0;
                    procs[k].blocked_on = 0;
                    pi->rpid = 0;
                }
        }
        return len;
    }
    return -EBADF;
}

static long do_read(struct proc *p, long fd, char *buf, long len)
{
    if (fd == 0 && fd < 16 && p->fd[fd].type == FD_TTY && p->tty_raw) {
        /* Raw mode (TCSETS without ICANON): byte-at-a-time, no echo,
           no line discipline - for editors like kilo. */
        int c = getc_nowait();
        if (c < 0) {
            p->state = 2;
            p->blocked_on = BLK_CONSOLE;
            syscall_restart = 1;
            return 0;
        }
        buf[0] = (char)c;
        return 1;
    }
    if (fd == 0 && fd < 16 && p->fd[fd].type == FD_TTY) {  /* console line input */
        /* Shell reads are often one byte at a time (ash's xread_char does
           read(0, &c, 1)).  A whole line must NOT be memcpy'd into such a
           1-byte buffer: the kernel keeps the line in the proc's own buffer
           and hands it out `len` bytes at a time. */
        long got = 0;
        if (!p->in_collecting) {                    /* serve leftover line */
            while (got < len && p->in_off < p->in_len)
                buf[got++] = p->inbuf[p->in_off++];
            if (got)
                return got;
            if (len <= 0)
                return 0;
            p->in_off = p->in_len = 0;
            p->in_collecting = 1;
        }
        /* Assemble a whole line, blocking (not returning a partial line)
           when the console queue is empty.  inbuf/in_len survive the
           blocked replay, so a slow typist cannot split a line. */
        for (;;) {
            int c = getc_nowait();
            if (c < 0) {                            /* wait for more input */
                p->state = 2;
                p->blocked_on = BLK_CONSOLE;
                syscall_restart = 1;
                return 0;
            }
            if (c == '\r') c = '\n';
            if (c == '\n') { putc('\n'); p->inbuf[p->in_len++] = '\n'; break; }
            if (c == 0x08 || c == 0x7f) {          /* backspace: delete */
                if (p->in_len > 0) {
                    p->in_len--;
                    putc('\b'); putc(' '); putc('\b');
                }
                continue;
            }
            if (c == 0x03) {                       /* Ctrl-C: discard line */
                p->in_len = 0;
                putc('^'); putc('C'); putc('\n');
                continue;
            }
            putc((char)c);                          /* echo */
            if (p->in_len < 255) p->inbuf[p->in_len++] = (char)c;
        }
        p->in_collecting = 0;
#if MINIOS_TRACE
        /* temporary: what line did the kernel actually assemble? */
        puts("[in] n="); putdec(p->in_len); puts(" <");
        for (int i = 0; i < p->in_len; i++)
            putc(p->inbuf[i] == '\n' ? '@' : p->inbuf[i]);
        puts("> queue="); putdec(cons_pending()); puts("\n");
#endif
        while (got < len && p->in_off < p->in_len)
            buf[got++] = p->inbuf[p->in_off++];
        return got;
    }
    if (fd >= 0 && fd < 16 && p->fd[fd].type == FD_NULL) return 0;
    if (fd >= 0 && fd < 16 && p->fd[fd].type == FD_FILE) {
        int got = ramfs_read_at_ino(p->fd[fd].ino, p->fd[fd].off,
                                buf, (int)len);
        if (got > 0) p->fd[fd].off += got;
return got;
    }
    if (fd >= 0 && fd < 16 && p->fd[fd].type == FD_SOCKET) {
        long r = mini_sock_recv(p->fd[fd].sock_idx, buf, len, 0, NULL);
        if (r == -EAGAIN && !p->fd[fd].nonblock) {
            p->state = 2;
            p->blocked_on = BLK_SOCKET;
            p->blk_op = BLK_OP_READ;
            p->blk_arg = p->fd[fd].sock_idx;
            syscall_restart = 1;
        }
        return r;
    }
    if (fd >= 0 && fd < 16 && p->fd[fd].type == FD_PIPE) {
        struct pipefd *pi = &pipes[p->fd[fd].pipe_idx];
        long got = 0;
        while (got < len && pi->cap_used > 0) {
            buf[got++] = pi->buf[pi->head];
            pi->head = (pi->head + 1) % PIPE_CAP;
            pi->cap_used--;
        }
        if (got == 0 && pi->nwr == 0)     /* all writers closed: EOF */
            return 0;
        if (got == 0) {        /* empty pipe: block, then replay the read */
            pi->rpid = p->pid;
            p->state = 2;
            p->blocked_on = BLK_PIPE_RD;
            p->blk_arg = p->fd[fd].pipe_idx;
            syscall_restart = 1;
            return 0;
        }
        if (pi->wpid) {                            /* wake writer */
            for (int k = 0; k < NPROCS; k++)
                if (procs[k].used && procs[k].pid == pi->wpid &&
                    procs[k].state == 2) {
                    procs[k].state = 0;
                    procs[k].blocked_on = 0;
                    pi->wpid = 0;
                }
        }
        return got;
    }
    return -EBADF;
}

/* Immediate readiness query used by libc's poll(2).  The libc side supplies
 * the timeout loop; keeping the kernel operation non-blocking also lets it
 * inspect several fds without holding a process to sleep here. */
static long do_ppoll(struct proc *p, struct pollfd *fds, unsigned long nfds)
{
    long ready = 0;
    if (!fds && nfds) return -EFAULT;
    for (unsigned long i = 0; i < nfds; i++) {
        int fd = fds[i].fd;
        short events = fds[i].events;
        fds[i].revents = 0;
        if (fd < 0 || fd >= 16 || p->fd[fd].type == FD_NONE) {
            fds[i].revents = POLLNVAL;
            ready++;
            continue;
        }
        if (p->fd[fd].type == FD_SOCKET) {
            int want = 0, got;
            if (events & (POLLIN | POLLPRI)) want |= MINI_SOCK_EVENT_READ;
            if (events & POLLOUT) want |= MINI_SOCK_EVENT_WRITE;
            got = mini_sock_ready(p->fd[fd].sock_idx, want);
            if (got & MINI_SOCK_EVENT_READ)
                fds[i].revents |= POLLIN | POLLRDNORM;
            if (got & MINI_SOCK_EVENT_WRITE)
                fds[i].revents |= POLLOUT | POLLWRNORM;
            if (got & MINI_SOCK_EVENT_ERROR) fds[i].revents |= POLLERR;
            if (got & MINI_SOCK_EVENT_HUP) fds[i].revents |= POLLHUP;
        } else if (p->fd[fd].type == FD_TTY) {
            if ((events & POLLIN) && uart_input_ready())
                fds[i].revents |= POLLIN | POLLRDNORM;
            if (events & POLLOUT)
                fds[i].revents |= POLLOUT | POLLWRNORM;
        } else if (p->fd[fd].type == FD_PIPE) {
            struct pipefd *pi = &pipes[p->fd[fd].pipe_idx];
            if ((events & POLLIN) && (pi->cap_used > 0 || pi->nwr == 0))
                fds[i].revents |= POLLIN | POLLRDNORM;
            if ((events & POLLOUT) && pi->cap_used < PIPE_CAP)
                fds[i].revents |= POLLOUT | POLLWRNORM;
        } else {
            /* Regular files and /dev/null are always ready for their
             * supported operations; this is not a socket readiness claim. */
            if (events & POLLIN) fds[i].revents |= POLLIN | POLLRDNORM;
            if (events & POLLOUT) fds[i].revents |= POLLOUT | POLLWRNORM;
        }
        if (fds[i].revents) ready++;
    }
    return ready;
}

/* ---------- path resolution (hierarchical inode tree) ----------
 * Relative paths resolve from the process cwd (dfd -100) or from a
 * directory fd.  Absolute paths start at the root (ino 1).  ramfs_resolve
 * handles ".", "..", repeated slashes and trailing slashes. */
static int base_ino_for(struct proc *p, long dfd, int *err)
{
    if (dfd == -100) return p->cwd_ino;
    if (dfd < 0 || dfd >= 16 || p->fd[dfd].type == FD_NONE) { *err = -EBADF; return -1; }
    if (p->fd[dfd].type != FD_DIR) { *err = -ENOTDIR; return -1; }
    return p->fd[dfd].ino;
}
static int resolve_path(struct proc *p, long dfd, const char *path, int *ino_out)
{
    int err = 0;
    int base = base_ino_for(p, dfd, &err);
    if (base < 0) return err;
    return ramfs_resolve(base, path, ino_out);
}
static int resolve_parent_path(struct proc *p, long dfd, const char *path,
                              int *parent_out, char *name_out, int name_sz)
{
    int err = 0;
    int base = base_ino_for(p, dfd, &err);
    if (base < 0) return err;
    return ramfs_resolve_parent(base, path, parent_out, name_out, name_sz);
}
static int perm_ok(struct proc *p, int ino, int need)
{
    unsigned mode, uid, gid; int type, size, nlink, parent;
    if (ramfs_stat_ino(ino, &mode, &uid, &gid, &type, &size, &nlink, &parent) != 0)
        return 0;
    return ramfs_perm_check(p->uid, p->gid, uid, gid, mode, need);
}
static int parent_perm_ok(struct proc *p, int parent, int need)
{
    return perm_ok(p, parent, need);
}
static void fill_stat(int ino, struct stat *st)
{
    unsigned mode, uid, gid; int type, size, nlink, parent;
    memset(st, 0, sizeof(*st));
    if (ramfs_stat_ino(ino, &mode, &uid, &gid, &type, &size, &nlink, &parent) != 0) return;
    st->st_dev = 0;
    st->st_ino = (unsigned long)ino;
    st->st_mode = (type == RAMFS_T_DIR ? S_IFDIR : S_IFREG) | mode;
    st->st_nlink = (unsigned)nlink;
    st->st_uid = uid;
    st->st_gid = gid;
    st->st_size = size;
    st->st_blksize = SECTOR_SIZE;
    st->st_blocks = (size + SECTOR_SIZE - 1) / SECTOR_SIZE;
}
static void kill_proc(struct proc *q, int sig)
{
    if (!q || q->state == 3) return;
    for (int f = 0; f < 16; f++)
        if (q->fd[f].type != FD_NONE) fd_close_one(q, f);
    q->exit_status = sig;               /* wait4 encodes below; shell shows 128+sig */
    q->state = 3;
    q->blocked_on = 0;
}
static void deliver_pending(struct proc *p)
{
    /* Fatal default signals terminate; handled/ignored ones are dropped
       (handlers are recorded but not yet invoked from kernel context). */
    for (int s = 1; s < 32; s++) {
        if (!(p->pending & (1UL << (s - 1)))) continue;
        if (p->masked & (1UL << (s - 1))) continue;
        p->pending &= ~(1UL << (s - 1));
        if (p->sig_handler[s] != 0) continue;          /* handler installed */
        if (s == SIGKILL || s == SIGTERM || s == SIGSEGV ||
            s == SIGINT || s == SIGQUIT || s == SIGHUP) {
            kill_proc(p, 128 + s);
            return;
        }
        /* SIGCHLD / SIGPIPE / SIGUSR / ... : ignore for now */
    }
}
#if MINIOS_TRACE

/* TEMP diagnostic: ash's job globals (curjob/njobs/jobtab are three
   consecutive .bss slots; the address comes from `nm build/busybox.elf`
   and has to be re-read after every relink).  Reading them answers
   whether a job list was already torn down when a job free faults. */
static void ash_dump_slot(int slot, const char *tag)
{
    long region = (long)PROC_VA_BASE + (long)slot * PROC_SIZE;
    long g = region + (0x80421760 - (long)PROC_VA_BASE);
    long curjob_v = kread_long(g);
    long njobs_v  = kread_long(g + 8);
    long jobtab_v = kread_long(g + 16);
    puts("[ash] "); puts(tag);
    puts(" slot="); putdec(slot);
    puts(" curjob="); puthex(curjob_v, 16);
    puts(" njobs="); putdec((int)njobs_v);
    puts(" tab="); puthex(jobtab_v, 16);
    if (jobtab_v >= (long)PROC_VA_BASE &&
        jobtab_v < (long)PROC_VA_BASE + PROC_SIZE) {
        long j = region + (jobtab_v - (long)PROC_VA_BASE);
        long np_fl = kread_long(j + 32);
        puts(" j0[pid="); putdec(kread_long(j));
        puts(" st="); puthex((unsigned)kread_long(j + 8), 8);
        puts(" np="); putdec((int)(np_fl & 0xffffffff));
        puts(" fl="); puthex((unsigned)(np_fl >> 32), 8);
        puts(" prev="); puthex(kread_long(j + 40), 16);
        puts("]\n");
    } else {
        puts("\n");
    }
}

static void ash_job_snapshot(struct proc *p, const char *tag)
{
    if (p->pid != 1)
        return;
    ash_dump_slot((int)(p - procs), tag);
}

static void run_probe(struct proc *x, const char *tag)
{
    long sa;
    __asm__ volatile("csrr %0, satp" : "=r"(sa));
    puts("[run] "); puts(tag);
    puts(" pid="); putdec(x->pid);
    puts(" sepc="); puthex(x->sepc, 16);
    puts(" sp="); puthex(x->frame_sp, 16);
    puts(" a0="); puthex(*(long *)(x->frame_sp + 64), 16);
    puts(" ra="); puthex(*(long *)(x->frame_sp + 0), 16);
    puts(" satp="); puthex(sa, 16);
    puts("\n");
}
#endif

long sys_entry(long a7, long a0, long a1, long a2, long a3, long a4, long a5)
{
    struct proc *p = cur;
    (void)a3; (void)a4; (void)a5;

    /* remember the recent syscall trail: a user-mode fault is far easier to
       place when you know which calls the process made just before it */
    p->sys_ring[p->sys_seq & 15] = (int)a7;
    p->sys_seq++;

    switch (a7) {
    case SYS_WRITE:
        return do_write(p, a0, (const char *)a1, a2);
    case SYS_READ:
        return do_read(p, a0, (char *)a1, a2);
    case SYS_PPOLL:
        return do_ppoll(p, (struct pollfd *)a0, (unsigned long)a1);
    case SYS_SOCKET: {
        int idx = mini_sock_create((int)a0, (int)a1, (int)a2);
        int f;
        if (idx < 0) return idx;
        f = alloc_fd(p);
        if (f < 0) {
            mini_sock_release(idx);
            return -ENFILE;
        }
        p->fd[f].type = FD_SOCKET;
        p->fd[f].sock_idx = idx;
        p->fd[f].pipe_idx = -1;
        p->fd[f].ino = -1;
        p->fd[f].off = 0;
        p->fd[f].cloexec = 0;
        p->fd[f].nonblock = 0;
        p->fd[f].pipe_wr = 0;
        return f;
    }
    case SYS_BIND:
    case SYS_CONNECT: {
        int fd = (int)a0;
        int rc;
        if (fd < 0 || fd >= 16 || p->fd[fd].type != FD_SOCKET) return -EBADF;
        if (a2 < (long)sizeof(struct mini_sockaddr_in)) return -EINVAL;
        if (a7 == SYS_BIND)
            rc = mini_sock_bind(p->fd[fd].sock_idx,
                                (const struct mini_sockaddr_in *)a1);
        else
            rc = mini_sock_connect(p->fd[fd].sock_idx,
                                   (const struct mini_sockaddr_in *)a1);
        if (a7 == SYS_CONNECT && rc == -EINPROGRESS && !p->fd[fd].nonblock) {
            p->state = 2;
            p->blocked_on = BLK_SOCKET;
            p->blk_op = BLK_OP_CONNECT;
            p->blk_arg = p->fd[fd].sock_idx;
            syscall_restart = 1;
        }
        return rc;
    }
    case SYS_SENDTO:
    case SYS_RECVFROM: {
        int fd = (int)a0;
        int flags = (int)a3;
        long rc;
        if (fd < 0 || fd >= 16 || p->fd[fd].type != FD_SOCKET) return -EBADF;
        if (a7 == SYS_SENDTO) {
            const struct mini_sockaddr_in *dst = NULL;
            if (a4 && a5 >= (long)sizeof(struct mini_sockaddr_in))
                dst = (const struct mini_sockaddr_in *)a4;
            rc = mini_sock_send(p->fd[fd].sock_idx, (const void *)a1, a2,
                                flags, dst);
            if (rc == -EAGAIN && !(flags & MINI_MSG_DONTWAIT) &&
                !p->fd[fd].nonblock) {
                p->state = 2;
                p->blocked_on = BLK_SOCKET;
                p->blk_op = BLK_OP_WRITE;
                p->blk_arg = p->fd[fd].sock_idx;
                syscall_restart = 1;
            }
        } else {
            struct mini_sockaddr_in *src = NULL;
            if (a4 && a5)
                src = (struct mini_sockaddr_in *)a4;
            rc = mini_sock_recv(p->fd[fd].sock_idx, (void *)a1, a2,
                                flags, src);
            if (src && a5) *(socklen_t *)a5 = sizeof(struct mini_sockaddr_in);
            if (rc == -EAGAIN && !(flags & MINI_MSG_DONTWAIT) &&
                !p->fd[fd].nonblock) {
                p->state = 2;
                p->blocked_on = BLK_SOCKET;
                p->blk_op = BLK_OP_READ;
                p->blk_arg = p->fd[fd].sock_idx;
                syscall_restart = 1;
            }
        }
        return rc;
    }
    case SYS_GETSOCKNAME:
    case SYS_GETPEERNAME: {
        int fd = (int)a0;
        int rc;
        if (fd < 0 || fd >= 16 || p->fd[fd].type != FD_SOCKET) return -EBADF;
        if (!a1 || !a2) return -EFAULT;
        if (a7 == SYS_GETSOCKNAME)
            rc = mini_sock_getsockname(p->fd[fd].sock_idx,
                                       (struct mini_sockaddr_in *)a1);
        else
            rc = mini_sock_getpeername(p->fd[fd].sock_idx,
                                       (struct mini_sockaddr_in *)a1);
        if (rc == 0) *(socklen_t *)a2 = sizeof(struct mini_sockaddr_in);
        return rc;
    }
    case SYS_SETSOCKOPT:
        if (a0 < 0 || a0 >= 16 || p->fd[a0].type != FD_SOCKET) return -EBADF;
        return mini_sock_setsockopt(p->fd[a0].sock_idx, (int)a1, (int)a2,
                                    (const void *)a3, (unsigned)a4);
    case SYS_GETSOCKOPT:
        if (a0 < 0 || a0 >= 16 || p->fd[a0].type != FD_SOCKET) return -EBADF;
        return mini_sock_getsockopt(p->fd[a0].sock_idx, (int)a1, (int)a2,
                                    (void *)a3, (unsigned *)a4);
    case SYS_SHUTDOWN:
        if (a0 < 0 || a0 >= 16 || p->fd[a0].type != FD_SOCKET) return -EBADF;
        return mini_sock_shutdown(p->fd[a0].sock_idx, (int)a1);
    case SYS_LISTEN:
    case SYS_ACCEPT:
        return -EOPNOTSUPP;
    case SYS_IOCTL: {
        /* Termios layout (libc/include/termios.h): four 8-byte flags,
           then c_cc[32] (8-byte), then two speeds: 288 bytes total.
           TCGETS 0x5401 / TCSETS 0x5402 / TCSETSW 0x5403. */
        if (a0 >= 0 && a0 < 16 && p->fd[a0].type == FD_SOCKET)
            return mini_sock_ioctl(p->fd[a0].sock_idx, (unsigned long)a1,
                                   (void *)a2);
        if (a0 != 0 && a0 != 1 && a0 != 2) return -23;   /* ENOTTY */
        if (a1 == 0x5401) {                             /* TCGETS */
            if (!a2) return -14;
            memset((void *)a2, 0, 288);
            *(long *)(a2 + 24) = p->tty_raw ? 0 : 0x2;  /* c_lflag: ICANON */
            return 0;
        }
        if (a1 == 0x5402 || a1 == 0x5403) {            /* TCSETS/TCSETSW */
            if (!a2) return -14;
            p->tty_raw = !(*(long *)(a2 + 24) & 0x2);
            return 0;
        }
        if (a1 == 0x5413) {                             /* TIOCGWINSZ */
            if (!a2) return -14;
            *(unsigned short *)(a2 + 0) = 24;          /* ws_row */
            *(unsigned short *)(a2 + 2) = 80;          /* ws_col */
            *(unsigned short *)(a2 + 4) = 0;
            *(unsigned short *)(a2 + 6) = 0;
            return 0;
        }
        return -38;                                     /* ENOSYS */
    }
    case SYS_GETPID:
        return p->pid;
    case SYS_GETPPID:
        return p->ppid;
    case SYS_EXIT_GROUP:
    case SYS_EXIT:
        p->exit_status = a0;
        for (int f = 0; f < 16; f++)
            if (p->fd[f].type != FD_NONE) fd_close_one(p, f);
        p->state = 3;                              /* zombie */
#if MINIOS_TRACE
        if (p->pid != 1) {                         /* temp: who died, and when */
            puts("[proc] pid="); putdec(p->pid);
            puts(" exit code="); putdec(a0);
            puts("\n");
            for (int s = 0; s < NPROCS; s++)       /* temp: every slot's job state */
                if (procs[s].used)
                    ash_dump_slot(s, "at exit");
        }
#endif
        return 0;
    case SYS_SCHED_YIELD:
        return 0;
    case SYS_CLONE_FORK: {
        struct proc *child = new_proc(p->name);
        if (!child) return -ENOMEM;
        int ps = (int)(p - procs), cs = (int)(child - procs);
        long pbase = (long)PROC_VA_BASE + (long)ps * PROC_SIZE;
        long cbase = (long)PROC_VA_BASE + (long)cs * PROC_SIZE;
        /* Copy only what is used, as offsets from PROC_VA_BASE
           (brk/frame_sp/stack_top are window addresses; pbase/cbase are
           the physical bases).  The stack copy must span the whole live
           call stack, not just the trap frame: copy the top 1 MiB
           below stack_top.  Whole-window copy cost ~1.7 s per fork. */
        if (p->brk > (long)PROC_VA_BASE)
            memcpy((char *)cbase, (char *)pbase,
                   (size_t)(p->brk - (long)PROC_VA_BASE));
        if (p->mmap_next > p->brk && p->mmap_next < p->heap_top)
            memcpy((char *)(cbase + (p->mmap_next - (long)PROC_VA_BASE)),
                   (char *)(pbase + (p->mmap_next - (long)PROC_VA_BASE)),
                   (size_t)(p->heap_top - p->mmap_next));
        {
            long soff = (long)PROC_SIZE - 4096 - 0x100000; /* stack top 1 MiB */
            if (soff < 0) soff = 0;
            memcpy((char *)(cbase + soff), (char *)(pbase + soff),
                   (size_t)((long)PROC_SIZE - 4096 - soff));
        }
        child->ppid = p->pid;
        child->state = 0;                         /* ready */
        child->blocked_on = 0; child->blk_arg = 0;
        child->in_off = child->in_len = 0;
        child->seen_sys = 0;
        child->sys_seq = 0;
        /* child resumes exactly after the parent's fork ecall with a0=0.
           frame_sp/stack_top stay WINDOW addresses: every slot's page
           table maps [PROC_VA_BASE, PROC_VA_BASE+4 MiB) onto its own
           physical copy, so the child reaches its copy through the same
           VA the parent used.  A slot-based address (cbase + ...) would
           sit outside the child's window and be identity-only (U=0): the
           child would fault on its very first push. */
        child->sepc    = p->sepc;               /* already ecall+4 */
        child->frame_sp = p->frame_sp;
        *(long *)(cbase + (p->frame_sp - (long)PROC_VA_BASE) + 64) = 0;
        /* a0 = 0 in the child's copy, via window offset on the
           physical base (identity-mapped in every slot table). */
        /* new_proc() never touched these, so a freshly forked child had
           brk=heap_top=0: every libc heap_grow was refused and BusyBox
           applets died with "out of memory".  The heap numbers are
           window-frame values (identical in every slot), so they copy
           verbatim; only the kernel-side stack location is region-based. */
        child->brk       = p->brk;
        child->heap_top  = p->heap_top;
        child->mmap_next = p->mmap_next;
        child->stack_top = p->stack_top;   /* window address, see above */
        child->cwd_ino = p->cwd_ino;
        child->uid = p->uid; child->euid = p->euid;
        child->gid = p->gid; child->egid = p->egid;
        child->umask = p->umask;
        for (int s = 0; s < 32; s++) child->sig_handler[s] = p->sig_handler[s];
        child->masked = p->masked;
        fd_inherit(child, p);
#if MINIOS_TRACE
        puts("[proc] pid="); putdec(p->pid);
        puts(" fork -> pid="); putdec(child->pid);
        puts(" slots "); putdec(ps); puts("/"); putdec(cs);
        puts(" copy "); puthex((unsigned long)pbase, 8);
        puts("->"); puthex((unsigned long)cbase, 8);
        puts("\n");
        ash_job_snapshot(p, "after fork");
#endif
        /* POSIX: fork() returns the CHILD pid to the parent.  Returning
           p->pid made ash record ps_pid=parent-pid, so waitone could never
           match the reaped child and job bookkeeping went wrong. */
        return child->pid;
        (void)a3;
    }
    case SYS_EXECVE: {
        char *const *argv = (char *const *)a1;
        int ino = 0;
        /* Snapshot argv strings BEFORE load_elf_slot overwrites the
           calling image's memory (argv pointers live in the old image). */
        char savebuf[4096];
        char *saveptrs[64];
        int save_argc = 0;
        size_t save_off = 0;
        if (argv) {
            while (argv[save_argc] && save_argc < 64) {
                size_t l = strlen(argv[save_argc]) + 1;
                if (save_off + l > sizeof(savebuf)) break;
                memcpy(savebuf + save_off, argv[save_argc], l);
                saveptrs[save_argc] = savebuf + save_off;
                save_off += l;
                save_argc++;
            }
        }
        int rc0 = resolve_path(p, -100, (const char *)a0, &ino);
        if (rc0 != 0) return rc0;
        unsigned mode, uid, gid; int type, size, nlink, parent;
        if (ramfs_stat_ino(ino, &mode, &uid, &gid, &type, &size, &nlink, &parent) != 0)
            return -ENOENT;
        if (type == RAMFS_T_DIR) return -EISDIR;
        if (!perm_ok(p, ino, 1)) return -EACCES;
        int idx = (int)(p - procs);
        long live_frame = p->frame_sp;
        int rc = load_elf_slot_from_ino(idx, ino, size);
        if (rc < 0) return rc;
        for (int f = 0; f < 16; f++)
            if (p->fd[f].cloexec) fd_close_one(p, f);
#if MINIOS_TRACE
        puts("[proc] pid="); putdec(p->pid);
        puts(" exec ino="); putdec(ino);
        puts("\n");
#endif
        struct proc *np = &procs[idx];
        int argc = save_argc;
        size_t total = 0;
        for (int i = 0; i < argc; i++)
            total += strlen(saveptrs[i]) + 1;
        long arr = ((long)np->stack_top - (long)total
                    - (long)(argc + 1) * 8) & ~15L;
        const char env_str[] = "PATH=.:/:/bin";
        long env_arr = (arr - 16) & ~15L;
        long env_str_addr = (env_arr - (long)strlen(env_str) - 1) & ~15L;
        long fbase = (env_str_addr - FRAME_SZ - 16) & ~15L;
        if (fbase < live_frame || fbase < np->heap_top) {
            puts("[proc] pid="); putdec(np->pid);
            puts(" exec argv too big for the new stack\n");
            return -E2BIG;
        }
        char *w = (char *)np->stack_top - (long)total;
        long *ap = (long *)arr;
        for (int i = 0; i < argc; i++) {
            size_t l = strlen(saveptrs[i]);
            memcpy(w, saveptrs[i], l + 1);
            ap[i] = (long)w;
            w += (long)l + 1;
        }
        ap[argc] = 0;
        memcpy((char *)env_str_addr, env_str, strlen(env_str) + 1);
        long *eap = (long *)env_arr;
        eap[0] = env_str_addr;
        eap[1] = 0;
        long *fr = (long *)fbase;
        for (int i = 0; i < FRAME_SZ / 8; i++) fr[i] = 0;
        /* Bare `main` returning jumps to this exit stub (see load_elf_slot). */
        {
            unsigned int *q = (unsigned int *)(np->heap_top + 256);
            q[0] = 0x05d00893UL; q[1] = 0x00000073UL; q[2] = 0x0000006fUL;
            fr[0] = np->heap_top + 256;
        }
        fr[28] = np->gp;           /* gp slot, restored by trap.S */
        fr[29] = np->heap_top - 4096;  /* tp slot, restored by trap.S */
        fr[8]  = argc;
        fr[9]  = arr;
        fr[10] = env_arr;
        np->exec_frame = fbase;
        np->just_execved = 1;
        if (argc > 0) {
            const char *s = (const char *)ap[0];
            int o = 0;
            while (s[o] && o < 15) { np->name[o] = s[o]; o++; }
            np->name[o] = 0;
        }
        return 0;
    }
    case SYS_PIPE2: {
        int idx = -1;
        for (int i = 0; i < MAX_PIPES; i++)
            if (!pipes[i].used) { idx = i; break; }
        if (idx < 0) return -ENOMEM;
        pipes[idx].used = 1;
        pipes[idx].head = pipes[idx].tail = pipes[idx].cap_used = 0;
        pipes[idx].rpid = pipes[idx].wpid = 0;
        pipes[idx].nwr = 1;
        int f0 = alloc_fd(p);
        if (f0 < 0) return -ENOMEM;
        p->fd[f0].type = FD_PIPE; p->fd[f0].pipe_idx = idx; p->fd[f0].cloexec = 0; p->fd[f0].pipe_wr = 0;
        int f1 = alloc_fd(p);
        if (f1 < 0) return -ENOMEM;
        p->fd[f1].type = FD_PIPE; p->fd[f1].pipe_idx = idx; p->fd[f1].cloexec = 0; p->fd[f1].pipe_wr = 1;
        /* return the two fd numbers through U-memory pointers */
        if (a0) *(int *)a0 = f0;
        if (a1) *(int *)a1 = f1;
        return 0;
    }
    case SYS_BRK: {
        long nb = a0;
        if (nb <= 0) return p->brk;               /* query */
        /* Heap grows up; mmap carves down from mmap_next, so the two
           must never meet.  (The old SYS_MMAP advanced p->brk, which
           desynced libc heap_end and let malloc overwrite GGC pages.) */
        if (nb > p->heap_top || nb > p->mmap_next) return p->brk;
        p->brk = nb;
        return p->brk;
    }
    case SYS_MMAP: {
        long len = a0;
        if (len <= 0) return -EINVAL;
        long sz = (len + 4095) & ~4095L;
        /* Carve a page-aligned slab below mmap_next, never overlapping
           the current brk heap.  Anonymous memory must be zeroed. */
        long base = (p->mmap_next - sz) & ~4095L;
        if (base < p->brk) return -ENOMEM;
        long region = (long)PROC_VA_BASE + (long)(p - procs) * PROC_SIZE;
        memset((char *)(region + (base - (long)PROC_VA_BASE)), 0, sz);
        p->mmap_next = base;
        return base;
    }
    case SYS_WAIT4: {
        int want = (int)a0;
        int *status = (int *)a1;
        int live = 0;
        int traced = MINIOS_TRACE && (p->pid == 1);                /* temp: follow the shell's waits */
#if MINIOS_TRACE
        if (traced) {
            puts("[w4] pid=1 a0="); putdec(want);
            puts("\n");
            ash_job_snapshot(p, "wait4 entry");
        }
#endif
        for (int i = 0; i < NPROCS; i++) {
            struct proc *c = &procs[i];
            if (!c->used) continue;
            if (want > 0 ? c->pid != want : c->ppid != p->pid) continue;
            if (c->state == 3) {
                /* wait(2) status encoding: exit code lives in bits 8-15,
                   a bare code would look like "killed by signal N" to a shell */
                if (status) *status = ((int)c->exit_status & 0xff) << 8;
                int reaped = c->pid;
                c->used = 0;
                if (traced) {
                    puts("[w4] reap pid="); putdec(reaped);
                    puts(" status="); puthex((unsigned)(c->exit_status & 0xff), 2);
                    puts("\n");
                }
                return reaped;
            }
            live = 1;                              /* child still running */
        }
        if (live) {
            /* A child exists but is not done: block and replay the wait
               when the scheduler sees one of our children turn zombie
               (see wake_blocked_events).  Returning -ECHILD here used to
               make hush believe it had no children while they were running. */
            p->state = 2;
            p->blocked_on = BLK_CHILD;
            p->blk_arg = want;
            syscall_restart = 1;
            if (traced)
                puts("[w4] block (child alive)\n");
            return 0;
        }
        if (traced)
            puts("[w4] -> ECHILD\n");
        return -ECHILD;
    }
    case SYS_OPENAT: {
        const char *path = (const char *)a1;
        int flags = (int)a2;
        int mode_arg = (int)a3;
        int f = alloc_fd(p);
        if (f < 0) return -ENOMEM;
        p->fd[f].cloexec = (flags & 2097152) != 0;
        p->fd[f].nonblock = (flags & 2048) != 0;
        p->fd[f].sock_idx = -1;
        p->fd[f].ino = -1; p->fd[f].pipe_idx = -1; p->fd[f].off = 0;
        if (path && path[0] == '/' && strcmp(path, "/dev/null") == 0) {
            p->fd[f].type = FD_NULL; return f;
        }
        int ino; int rc = resolve_path(p, a0, path, &ino);
        if (rc == 0) {
            unsigned m, uid, gid; int type, size, nlink, parent;
            ramfs_stat_ino(ino, &m, &uid, &gid, &type, &size, &nlink, &parent);
            if (type == RAMFS_T_DIR) {
                if (flags & (1 | 2 | 512)) return -EISDIR;
                if (!perm_ok(p, ino, 1)) return -EACCES;
                p->fd[f].type = FD_DIR; p->fd[f].ino = ino; return f;
            }
            if ((flags & 64) && (flags & 128)) return -17; /* O_CREAT|O_EXCL */
            int need = 0;
            if ((flags & 3) == 0) need = 4;                 /* O_RDONLY */
            else if ((flags & 3) == 1) need = 2;           /* O_WRONLY */
            else if ((flags & 3) == 2) need = 6;           /* O_RDWR */
            if (flags & 512) need |= 2;                    /* O_TRUNC needs W */
            if (!perm_ok(p, ino, need)) return -EACCES;
            if (flags & 512) ramfs_trunc_ino(ino);
            p->fd[f].type = FD_FILE; p->fd[f].ino = ino;
            p->fd[f].off = (flags & 1024) ? size : 0;
            return f;
        }
        if (rc != -ENOENT || !(flags & 64)) return rc;
        /* O_CREAT: create in the resolved parent */
        int parent; char namebuf[MAX_FILENAME];
        int prc = resolve_parent_path(p, a0, path, &parent, namebuf, sizeof(namebuf));
        if (prc != 0) return prc;
        if (!parent_perm_ok(p, parent, 3)) return -EACCES;
        unsigned cmode = mode_arg ? (unsigned)mode_arg : 0666;
        cmode &= ~p->umask;
        ino = ramfs_create_ino(parent, namebuf, RAMFS_T_REG, cmode, p->uid, p->gid);
        if (ino < 0) return ino;
        p->fd[f].type = FD_FILE; p->fd[f].ino = ino; p->fd[f].off = 0;
        return f;
    }
    case SYS_CLOSE: {
        if (a0 < 0 || a0 >= 16 || p->fd[a0].type == FD_NONE) return -EBADF;
        fd_close_one(p, (int)a0);
        return 0;
    }
    case SYS_DUP: {                       /* dup(old): lowest free fd */
        if (a0 < 0 || a0 >= 16 || p->fd[a0].type == FD_NONE)
            return -EBADF;
        int dst = alloc_fd(p);
        if (dst < 0) return -ENOMEM;
        p->fd[dst] = p->fd[a0];
        p->fd[dst].cloexec = 0;
        fd_dup_inc(p, dst);
        return dst;
    }
    case SYS_FCNTL: {
        int fd = (int)a0, cmd = (int)a1;
        long arg = a2;
        if (fd < 0 || fd >= 16 || p->fd[fd].type == FD_NONE)
            return -EBADF;
        switch (cmd) {
        case 0: case 51: {               /* F_DUPFD / F_DUPFD_CLOEXEC */
            int dst = alloc_fd_from(p, (int)arg);
            if (dst < 0) return -ENOMEM;
            p->fd[dst] = p->fd[fd];
            p->fd[dst].cloexec = (cmd == 51);
            fd_dup_inc(p, dst);
            return dst;
        }
        case 1: return p->fd[fd].cloexec ? 1 : 0;        /* F_GETFD */
        case 2: p->fd[fd].cloexec = (arg & 1) != 0; return 0;  /* F_SETFD */
        case 3: return p->fd[fd].nonblock ? 2048 : 0;  /* F_GETFL */
        case 4: p->fd[fd].nonblock = (arg & 2048) != 0; return 0; /* F_SETFL */
        default: return -38;                           /* ENOSYS */
        }
    }
    case SYS_DUP3: {                       /* dup2(old, new) */
        int src = (int)a0, dst = (int)a1;
        if (src < 0 || src >= 16 || dst < 0 || dst >= 16 || p->fd[src].type == FD_NONE)
            return -EBADF;
        if (dst == src) return dst;
        if (p->fd[dst].type != FD_NONE) fd_close_one(p, dst);
        p->fd[dst] = p->fd[src];
        /* dup3's flags, not the source's, decide close-on-exec */
        p->fd[dst].cloexec = (a2 & 33554432L) != 0;  /* O_CLOEXEC */
        fd_dup_inc(p, dst);
        return dst;
    }
    case SYS_UNLINKAT: {
        int ino; int rc = resolve_path(p, a0, (const char *)a1, &ino);
        if (rc != 0) return rc;
        unsigned m, uid, gid; int type, size, nlink, parent;
        ramfs_stat_ino(ino, &m, &uid, &gid, &type, &size, &nlink, &parent);
        if (type == RAMFS_T_DIR) {
            if (!(a2 & 0x200)) return -EISDIR;        /* AT_REMOVEDIR */
            if (!parent_perm_ok(p, parent, 3)) return -EACCES;
            return ramfs_delete_ino(ino);
        }
        if (!parent_perm_ok(p, parent, 3)) return -EACCES;
        return ramfs_delete_ino(ino);
    }
    case SYS_MKDIRAT: {
        int parent; char namebuf[MAX_FILENAME];
        int rc = resolve_parent_path(p, a0, (const char *)a1, &parent, namebuf, sizeof(namebuf));
        if (rc != 0) return rc;
        if (!parent_perm_ok(p, parent, 3)) return -EACCES;
        unsigned cmode = (unsigned)a2 & ~p->umask;
        if (!cmode) cmode = 0777 & ~p->umask;
        return ramfs_create_ino(parent, namebuf, RAMFS_T_DIR, cmode, p->uid, p->gid);
    }
    case SYS_RENAMEAT: {
        /* a0 oldfd, a1 oldpath, a2 newfd, a3 newpath */
        int old_ino; int rc = resolve_path(p, a0, (const char *)a1, &old_ino);
        if (rc != 0) return rc;
        int new_parent; char namebuf[MAX_FILENAME];
        rc = resolve_parent_path(p, a2, (const char *)a3, &new_parent, namebuf, sizeof(namebuf));
        if (rc != 0) return rc;
        unsigned m, uid, gid; int type, size, nlink, parent;
        ramfs_stat_ino(old_ino, &m, &uid, &gid, &type, &size, &nlink, &parent);
        if (!parent_perm_ok(p, parent, 3)) return -EACCES;
        if (!parent_perm_ok(p, new_parent, 3)) return -EACCES;
        return ramfs_rename_ino(old_ino, new_parent, namebuf);
    }
    case SYS_RENAMEAT2: {
        int old_ino; int rc = resolve_path(p, a0, (const char *)a1, &old_ino);
        if (rc != 0) return rc;
        int new_parent; char namebuf[MAX_FILENAME];
        rc = resolve_parent_path(p, a2, (const char *)a3, &new_parent, namebuf, sizeof(namebuf));
        if (rc != 0) return rc;
        return ramfs_rename_ino(old_ino, new_parent, namebuf);
    }
    case SYS_GETDENTS64: {
        if (a0 < 0 || a0 >= 16 || p->fd[a0].type == FD_NONE)
            return -EBADF;
        if (p->fd[a0].type != FD_DIR) return -ENOTDIR;
        char *buf = (char *)a1;
        long cap = a2;
        long pos = p->fd[a0].off;
        dir_names_t names[MAX_RAMFS_FILES];
        int types[MAX_RAMFS_FILES];
        int nfiles = ramfs_list_dir(p->fd[a0].ino, names, types, MAX_RAMFS_FILES);
        if (nfiles < 0) return nfiles;
        long written = 0; int emitted = 0;
        /* entries: "." (index 0), ".." (index 1), then children */
        for (long idx = pos; idx < (long)nfiles + 2; idx++) {
            const char *nm;
            int ty;
            if (idx == 0) { nm = "."; ty = 4; }
            else if (idx == 1) { nm = ".."; ty = 4; }
            else { nm = names[idx - 2]; ty = (types[idx - 2] == RAMFS_T_DIR) ? 4 : 1; }
            long reclen = 19 + (long)strlen(nm) + 1;
            reclen = (reclen + 7) & ~7L;
            if (written + reclen > cap) break;
            char *e = buf + written;
            *(unsigned long long *)e = (unsigned long long)idx + 1;
            *(long long *)(e + 8) = idx + 1;
            *(unsigned short *)(e + 16) = (unsigned short)reclen;
            e[18] = (unsigned char)ty;
            memcpy(e + 19, nm, strlen(nm) + 1);
            written += reclen; emitted++;
        }
        p->fd[a0].off = pos + emitted;
        return written;
    }
    case SYS_NEWFSTATAT: {
        struct stat *st = (struct stat *)a2;
        if (!st) return -EFAULT;
        int ino;
        int rc = resolve_path(p, a0, (const char *)a1, &ino);
        if (rc != 0) return rc;
        fill_stat(ino, st);
        return 0;
    }
    case SYS_FSTAT: {
        if (a0 < 0 || a0 >= 16 || p->fd[a0].type == FD_NONE || p->fd[a0].ino < 0)
            return -EBADF;
        if (!a1) return -EFAULT;
        fill_stat(p->fd[a0].ino, (struct stat *)a1);
        return 0;
    }
    case SYS_CHDIR: {
        int ino; int rc = resolve_path(p, -100, (const char *)a0, &ino);
        if (rc != 0) return rc;
        if (!ramfs_is_dir_ino(ino)) return -ENOTDIR;
        if (!perm_ok(p, ino, 1)) return -EACCES;
        p->cwd_ino = ino;
        return 0;
    }
    case SYS_FCHDIR: {
        if (a0 < 0 || a0 >= 16 || p->fd[a0].type != FD_DIR) return -ENOTDIR;
        if (!perm_ok(p, p->fd[a0].ino, 1)) return -EACCES;
        p->cwd_ino = p->fd[a0].ino;
        return 0;
    }
    case SYS_GETCWD: {
        char *buf = (char *)a0;
        long sz = a1;
        if (!buf || sz <= 0) return -EINVAL;
        char tmp[256];
        if (ramfs_cwd_path(p->cwd_ino, tmp, sizeof(tmp)) != 0) return -ENOENT;
        if ((long)strlen(tmp) + 1 > sz) return -ERANGE;
        memcpy(buf, tmp, strlen(tmp) + 1);
        return sz;
    }
    case SYS_FACCESSAT: {
        int ino; int rc = resolve_path(p, a0, (const char *)a1, &ino);
        if (rc != 0) return rc;
        int mode = (int)a2;
        int need = 0;
        if (mode & 4) need |= 4;
        if (mode & 2) need |= 2;
        if (mode & 1) need |= 1;
        if (mode == 0) return 0;
        return perm_ok(p, ino, need) ? 0 : -EACCES;
    }
    case SYS_FCHMOD: {
        if (a0 < 0 || a0 >= 16 || p->fd[a0].type == FD_NONE || p->fd[a0].ino < 0)
            return -EBADF;
        unsigned m, uid, gid; int type, size, nlink, parent;
        ramfs_stat_ino(p->fd[a0].ino, &m, &uid, &gid, &type, &size, &nlink, &parent);
        if (p->uid != 0 && p->uid != uid) return -EPERM;
        return ramfs_set_mode_ino(p->fd[a0].ino, (unsigned)a1);
    }
    case SYS_FCHMODAT: {
        int ino; int rc = resolve_path(p, a0, (const char *)a1, &ino);
        if (rc != 0) return rc;
        unsigned m, uid, gid; int type, size, nlink, parent;
        ramfs_stat_ino(ino, &m, &uid, &gid, &type, &size, &nlink, &parent);
        if (p->uid != 0 && p->uid != uid) return -EPERM;
        return ramfs_set_mode_ino(ino, (unsigned)a2);
    }
    case SYS_FCHOWN: {
        if (a0 < 0 || a0 >= 16 || p->fd[a0].type == FD_NONE || p->fd[a0].ino < 0)
            return -EBADF;
        if (p->uid != 0) return -EPERM;
        return ramfs_set_owner_ino(p->fd[a0].ino, (unsigned)a1, (unsigned)a2);
    }
    case SYS_FCHOWNAT: {
        /* a0 dfd, a1 path, a2 uid, a3 gid, a4 flags */
        int ino; int rc = resolve_path(p, a0, (const char *)a1, &ino);
        if (rc != 0) return rc;
        if (p->uid != 0) return -EPERM;
        return ramfs_set_owner_ino(ino, (unsigned)a2, (unsigned)a3);
    }
    case SYS_GETUID: return p->uid;
    case SYS_GETEUID: return p->euid;
    case SYS_GETGID: return p->gid;
    case SYS_GETEGID: return p->egid;
    case SYS_SETUID: {
        if (p->uid != 0 && (unsigned)a0 != p->uid && (unsigned)a0 != p->euid)
            return -EPERM;
        p->uid = (unsigned)a0; p->euid = (unsigned)a0; return 0;
    }
    case SYS_SETGID: {
        if (p->gid != 0 && (unsigned)a0 != p->gid && (unsigned)a0 != p->egid)
            return -EPERM;
        p->gid = (unsigned)a0; p->egid = (unsigned)a0; return 0;
    }
    case SYS_SETREUID: {
        if (p->uid != 0) return -EPERM;
        p->uid = (unsigned)a0; p->euid = (unsigned)a1; return 0;
    }
    case SYS_SETREGID: {
        if (p->gid != 0) return -EPERM;
        p->gid = (unsigned)a0; p->egid = (unsigned)a1; return 0;
    }
    case SYS_UMASK: {
        unsigned old = p->umask;
        p->umask = (unsigned)a0 & 0777;
        return old;
    }
    case SYS_TRUNCATE: {
        int ino; int rc = resolve_path(p, -100, (const char *)a0, &ino);
        if (rc != 0) return rc;
        unsigned m, uid, gid; int type, size, nlink, parent;
        ramfs_stat_ino(ino, &m, &uid, &gid, &type, &size, &nlink, &parent);
        if (type == RAMFS_T_DIR) return -EISDIR;
        if (!perm_ok(p, ino, 2)) return -EACCES;
        if (a1 < 0) return -EINVAL;
        return ramfs_trunc_ino(ino);
    }
    case SYS_FTRUNCATE: {
        if (a0 < 0 || a0 >= 16 || p->fd[a0].type != FD_FILE) return -EBADF;
        if (a1 < 0) return -EINVAL;
        return ramfs_trunc_ino(p->fd[a0].ino);
    }
    case SYS_UTIMENSAT: {
        /* a0 dfd, a1 path, a2 times, a3 flags; existence check only */
        int ino; int rc = resolve_path(p, a0, (const char *)a1, &ino);
        if (rc != 0) return rc;
        return 0;
    }
    case SYS_KILL: {
        int sig = (int)a1;
        if (sig < 1 || sig >= 32) return -EINVAL;
        struct proc *q = 0;
        for (int i = 0; i < NPROCS; i++)
            if (procs[i].used && procs[i].pid == (int)a0) { q = &procs[i]; break; }
        if (!q) return -ENOENT;
        if (p->uid != 0 && p->uid != q->uid && p->uid != q->euid) return -EPERM;
        if (sig == SIGKILL) { kill_proc(q, 128 + sig); return 0; }
        q->pending |= (1UL << (sig - 1));
        if (q == p) deliver_pending(p);
        return 0;
    }
    case SYS_TKILL: {
        int sig = (int)a1;
        struct proc *q = 0;
        for (int i = 0; i < NPROCS; i++)
            if (procs[i].used && procs[i].pid == (int)a0) { q = &procs[i]; break; }
        if (!q) return -ENOENT;
        if (sig == SIGKILL) { kill_proc(q, 128 + sig); return 0; }
        q->pending |= (1UL << (sig - 1));
        if (q == p) deliver_pending(p);
        return 0;
    }
    case SYS_RT_SIGACTION: {
        int sig = (int)a0;
        if (sig < 1 || sig >= 32) return -EINVAL;
        if (a1) {
            /* struct sigaction layout on riscv64: handler(8), flags(8),
               rest(8), mask... read handler only */
            p->sig_handler[sig] = *(long *)a1;
        }
        if (a2) *(long *)a2 = p->sig_handler[sig];
        return 0;
    }
    case SYS_RT_SIGPROCMASK: {
        /* a0 how, a1 newmask, a2 oldmask */
        if (a2) *(unsigned long *)a2 = p->masked;
        if (a1) {
            if (a0 == 1) p->masked = *(unsigned long *)a1;       /* SETMASK */
            else if (a0 == 2) p->masked |= *(unsigned long *)a1; /* ADD */
            else if (a0 == 3) p->masked &= ~*(unsigned long *)a1; /* DEL */
        }
        return 0;
    }
    case SYS_LSEEK: {
        if (a0 < 0 || a0 >= 16 || p->fd[a0].type == FD_NONE) return -EBADF;
        long off = a1; int wh = (int)a2;
        if (p->fd[a0].type == FD_FILE) {
            unsigned m, uid, gid; int type, size, nlink, parent;
            ramfs_stat_ino(p->fd[a0].ino, &m, &uid, &gid, &type, &size, &nlink, &parent);
            if (wh == 1) off = p->fd[a0].off + off;
            else if (wh == 2) off = size + off;
            if (off < 0) off = 0;
            p->fd[a0].off = (int)off;
            return off;
        }
        if (wh == 1) off = p->fd[a0].off + off;
        if (off < 0) off = 0;
        p->fd[a0].off = (int)off;
        return off;
    }
    case SYS_RESOLVE:
        return mini_net_resolve((const char *)a0, (uint32_t *)a1) == 0 ? 0 : -EIO;
    case SYS_CLOCK_GETTIME: {
        struct timespec *ts = (struct timespec *)a0;
        volatile long *mt = (volatile long *)MTIME_ADDR;
        long now = *mt;
        if (boot_mtime < 0)
            boot_mtime = now;
        if (ts) {
            long delta = now - boot_mtime;
            ts->tv_sec = delta / MTIME_FREQ;
            ts->tv_nsec = (delta % MTIME_FREQ) * (1000000000L / MTIME_FREQ);
#if MINIOS_TRACE
            puts("[clk] now="); putdec(now); puts(" boot="); putdec(boot_mtime);
            puts(" sec="); putdec(ts->tv_sec); puts(" nsec="); putdec(ts->tv_nsec); puts("\n");
#endif
        }
        return 0;
    }
    default:
        /* Report each unknown syscall number once per process: honest
           ENOSYS, but visible enough to map ash's startup path against
           what the kernel actually implements. */
#if MINIOS_TRACE
        if (a7 >= 0 && a7 < 64 && !(p->seen_sys & (1UL << a7))) {
            p->seen_sys |= 1UL << a7;
            puts("[proc] pid="); putdec(p->pid);
            puts(" unknown syscall #"); putdec(a7);
            puts(" -> ENOSYS\n");
        }
#endif
        return -38;                               /* ENOSYS */
    }
}

/* ================= trap dispatch ================= */

int proc_active(void) { return cur != 0; }

/* Wake every sleeper whose wait event has actually happened.
   Returns how many processes were woken. */
static int wake_blocked_events(void)
{
    mini_net_poll();
    int woke = 0;
    for (int i = 0; i < NPROCS; i++) {
        struct proc *q = &procs[i];
        if (!q->used || q->state != 2) continue;
        int wake = 0;
        switch (q->blocked_on) {
        case BLK_CONSOLE:
            if (uart_input_ready() || q->in_len > q->in_off) wake = 1;
            break;
        case BLK_CHILD:
            for (int k = 0; k < NPROCS; k++) {
                struct proc *z = &procs[k];
                if (!z->used || z->state != 3) continue;
                if (z->ppid != q->pid) continue;
                if (q->blk_arg > 0 && z->pid != q->blk_arg) continue;
                wake = 1;
                break;
            }
            break;
        case BLK_PIPE_RD:
            if (q->blk_arg >= 0 && q->blk_arg < MAX_PIPES && pipes[q->blk_arg].used &&
                (pipes[q->blk_arg].cap_used > 0 || pipes[q->blk_arg].nwr == 0)) wake = 1;
            break;
        case BLK_PIPE_WR:
            if (pipes[q->blk_arg].used && pipes[q->blk_arg].cap_used < PIPE_CAP) wake = 1;
            break;
        case BLK_SOCKET:
            if (q->blk_arg >= 0 && q->blk_arg < MINI_SOCK_MAX) {
                int operation = q->blk_op == BLK_OP_CONNECT ? MINI_SOCK_WAIT_CONNECT :
                                q->blk_op == BLK_OP_WRITE ? MINI_SOCK_WAIT_WRITE :
                                MINI_SOCK_WAIT_READ;
                if (mini_sock_wait_ready((int)q->blk_arg, operation)) wake = 1;
            }
            break;
        }
        if (wake) {
            q->state = 0;
            q->blocked_on = 0;
            woke++;
        }
    }
    return woke;
}

void trap_dispatch(long frame_sp, long sepc, long cause,
                  long a7, long a0, long a1, long a2,
                  long a3, long a4, long a5)
{
    struct proc *p = cur;
    long result;

    /* Default hand-off: the trapped process's own tables (the same ones
       already loaded, so trap.S's switch is a no-op).  Every resume path
       that picks a DIFFERENT process overwrites g_next_satp; C code must
       never call use_satp for another slot while this frame is live. */
    g_next_satp = satp_of((int)(cur - procs));

#if MINIOS_TRACE
    /* TEMP diagnostics: trap_handler's saved return-address slot sits at
       (trap frame base - 8): sd ra,72(sp) with sp=frame-80.  Dump it at
       entry and at exit of dispatch; if it changes, something corrupts the
       kernel's own return address and the kernel then "returns" into the
       user frame. */
    {
        extern long g_next_sp, g_trap_stval;
        puts("[raslot] entry want="); puthex((long)__builtin_return_address(0), 16);
        puts(" slot="); puthex(*(long *)(frame_sp - 8), 16);
        puts(" stval="); puthex(g_trap_stval, 16);
        puts(" g_next_sp="); puthex(g_next_sp, 16);
        puts("\n");
    }
#endif

#if MINIOS_TRACE
    puts("[disp] cur="); putdec(p ? p->pid : -1);
    puts(" cause="); putdec(cause);
    puts(" sepc="); puthex(sepc, 16);
    puts(" a7="); putdec((int)a7);
    {
        extern long g_trap_sepc, g_trap_cause, g_trap_satp, g_trap_sstatus;
        extern long g_sret_sepc, g_sret_satp, g_sret_sp, g_sret_ra, g_sret_sstatus;
        extern long g_trap_stval, g_sret_count;
        puts(" raw(sepc="); puthex(g_trap_sepc, 16);
        puts(" cause="); putdec(g_trap_cause);
        puts(" stval="); puthex(g_trap_stval, 16);
        puts(" satp="); puthex(g_trap_satp, 16);
        puts(" spp="); putdec((int)((g_trap_sstatus >> 8) & 1));
        puts(" sretcnt="); putdec((int)g_sret_count);
        puts(" prev-sret(sepc="); puthex(g_sret_sepc, 16);
        puts(" sp="); puthex(g_sret_sp, 16);
        puts(" ra="); puthex(g_sret_ra, 16);
        puts(" satp="); puthex(g_sret_satp, 16);
        puts(" sst="); puthex(g_sret_sstatus, 16);
        puts(")");
    }
    puts("\n");
#endif

    /* There is no UART interrupt, so every trap is the kernel's chance to
       move received bytes out of the 16-byte hardware FIFO and into the
       console queue.  Without this, bytes that arrive while a child process
       is busy can be overwritten in the receiver before anyone reads them. */
    uart_drain();
    mini_net_poll();

    /* Must happen BEFORE sys_entry: a fork() inside sys_entry copies the
       trap frame using p->frame_sp; if that field still holds the location
       saved when the process last yielded, the child restores its registers
       from the wrong stack region and resumes with garbage. */
    p->frame_sp = frame_sp;

    if (cause == 8) {                            /* ecall from U-mode */
        p->sepc = sepc + 4;
        result = sys_entry(a7, a0, a1, a2, a3, a4, a5);
        if (syscall_restart && p->state == 2) {
            syscall_restart = 0;
            p->sepc = sepc;                     /* replay the blocked ecall */
            /* The replay must see the ORIGINAL argument: storing the blocking
               result (0) into the a0 slot made the replayed wait4() look like
               waitpid(0, ...).  Stash the argument back. */
            *(long *)(frame_sp + 64) = a0;
        } else {
            *(long *)(frame_sp + 64) = result;  /* a0 slot */
            if (p->state == 1) deliver_pending(p);
        }
    } else {
        puts("[proc-trap] cause="); putdec(cause);
        puts(" pid="); putdec(p->pid);
        puts(" epc="); puthex(sepc, 16);
        long tv;
        __asm__ volatile("csrr %0, stval" : "=r"(tv));
        puts(" stval="); puthex(tv, 16);
        /* Where it died is only half the story.  ra says which function called
           the one that faulted, and a0-a2 are the arguments it was handed, so
           a fault inside e.g. free() can be traced back to its caller without
           a debugger: look up ra in the program's symbol table. */
        puts(" ra=");  puthex(*(long *)(frame_sp + 0), 16);
        puts(" sp=");  puthex(frame_sp, 16);
        puts(" a0=");  puthex(a0, 16);
        puts(" a1=");  puthex(a1, 16);
        puts(" a2=");  puthex(a2, 16);
        /* callee-saved slots of the faulting frame: a C function that dies
           mid-loop usually still holds its list pointers in s0/s1 and the
           walk cursor in a4/a5 (see trap.S for the frame layout) */
        long *fr = (long *)frame_sp;
        puts(" s0=");  puthex(fr[27], 16);
        puts(" s1=");  puthex(fr[16], 16);
        puts(" a4=");  puthex(fr[12], 16);
        puts(" a5=");  puthex(fr[13], 16);
        puts("\n");
#if MINIOS_TRACE
        puts(" frame:");
        for (int w = 0; w < 34; w++) { puts(" "); puthex(fr[w], 16); }
        puts("\n stack:");
        {
            long *stk = (long *)(frame_sp + 272);
            for (int w = 0; w < 128; w++) { puts(" "); puthex(stk[w], 16); }
        }
        if (sepc >= (long)PROC_VA_BASE && sepc < (long)PROC_VA_BASE + PROC_SIZE) {
            puts("\n sepc_phys:");
            long region = (long)PROC_VA_BASE + (long)(p - procs) * PROC_SIZE;
            long pa = region + (sepc - (long)PROC_VA_BASE);
            for (int w = 0; w < 8; w++) { puts(" "); puthex(kread_long(pa + w * 8), 16); }
        }
        puts("\n obstack_a5[");
        {
            long v = fr[13];
            if (v >= (long)PROC_VA_BASE && v < (long)PROC_VA_BASE + PROC_SIZE) {
                puthex(v, 16); puts("]: base=v:");
                long region = (long)PROC_VA_BASE + (long)(p - procs) * PROC_SIZE;
                long pa = region + (v - (long)PROC_VA_BASE);
                for (int w = 0; w < 16; w++) { puts(" "); puthex(*(long *)(pa + w * 8), 16); }
                puts("\n obstack_flags_byte="); putdec(*(char *)(pa + 80)); puts("\n");
            } else {
                puts(" out-of-window\n");
            }
        }
        puts("\n");
#endif
        /* If a saved register points into the faulting process's own window,
           dump the first 64 bytes there: a job/list header tells whether the
           structure was already freed (ash sets a used-bit in a bitfield). */
        {
            long v = fr[16];
            if (v >= (long)PROC_VA_BASE && v < (long)PROC_VA_BASE + PROC_SIZE) {
                long region = (long)PROC_VA_BASE + (long)(p - procs) * PROC_SIZE;
                long pa = region + (v - (long)PROC_VA_BASE);
                puts(" window["); puthex(v, 16); puts("]:");
                for (int w = 0; w < 16; w++) {
                    puts(" ");
                    puthex(*(long *)(pa + w * 8), 16);
                }
                puts("\n");
            }
        }
#if MINIOS_TRACE
        /* TEMP diagnostic: ash's job globals (curjob/njobs/jobtab are three
           consecutive .bss slots; the address comes from `nm build/busybox.elf`
           and has to be re-read after every relink).  Reading them answers
           whether a job list was already torn down when a job free faults. */
        ash_job_snapshot(p, "fault");
        if (p->pid == 2) {                        /* temp: poisoned-page experiment */
            ash_dump_slot(0, "pid2 fault s0");
            ash_dump_slot(1, "pid2 fault s1");
        }
#endif
        puts(" recent syscalls:");
        {
            unsigned n = p->sys_seq < 16 ? p->sys_seq : 16;
            for (unsigned i = p->sys_seq - n; i < p->sys_seq; i++) {
                puts(" ");
                putdec(p->sys_ring[i & 15]);
            }
        }
        puts("\n");
        /* Replaying a user-mode fault is a livelock: nothing done here changes
           the offending instruction, so it faults again forever - which is what
           happened the first time BusyBox hush ran (cause=7 thousands of times).
           Kill the process instead and report it the way a shell does, 128+n,
           so the exit line says which fault took it down. */
        p->exit_status = 128 + (int)cause;
        for (int f = 0; f < 16; f++)
            if (p->fd[f].type != FD_NONE) fd_close_one(p, f);
        p->state = 3;                      /* zombie, reaped by the scheduler */
    }
    p->frame_sp = frame_sp;

    /* execve replaced this process image.  SYS_EXECVE built a fresh trap frame
       below the new argv, and load_elf_slot published the new entry point in
       p->sepc.  The frame that trapped the syscall must NOT be resumed: its a0
       slot holds execve's return value (0) and its ra is the old shell's, so an
       exec'd "sh -c ..." resumed that frame ran main() with argc=0/argv=NULL and
       became an interactive shell instead of executing its command line. */
    if (p->just_execved) {
        p->just_execved = 0;
        p->frame_sp = p->exec_frame;
    }

    if (p->state == 1) {
        /* this process still has work: resume it directly */
        g_next_sp = p->frame_sp;
        g_next_satp = satp_of((int)(p - procs));
        __asm__ volatile ("csrw sepc, %0" :: "r"(p->sepc) : "memory");
#if MINIOS_TRACE
        run_probe(p, "direct");
#endif
        return;
    }

    struct proc *nx = 0;
    if (p->state == 2 || p->state == 3) {
        wake_blocked_events();
        for (int i = 0; i < NPROCS; i++)
            if (procs[i].used && procs[i].state == 0) { nx = &procs[i]; break; }
#if MINIOS_TRACE
        puts("[pick] parent="); putdec(p->pid);
        puts(" pstate="); putdec(p->state);
        puts(" p_sepc="); puthex(p->sepc, 16);
        puts(" nx="); putdec(nx ? nx->pid : -1);
        puts(" nx_sepc="); puthex(nx ? nx->sepc : 0, 16);
        puts("\n");
#endif
        if (!nx) {
            /* Nobody ready.  Sleepers must only be woken by their own
               event (UART byte, zombie child, pipe space/data).  Only when
               NOTHING is runnable and nothing alive can be woken may the
               process world be called over: a PID 1 shell that is merely
               blocked waiting for console input is ALIVE, and an earlier
               version of this scheduler mistook that for "everything
               exited" and abandoned it to the kernel shell. */
            for (;;) {
                int alive_blocked = 0, console_waiter = 0;
                for (int i = 0; i < NPROCS; i++) {
                    if (!procs[i].used || procs[i].state != 2) continue;
                    alive_blocked = 1;
                    if (procs[i].blocked_on == BLK_CONSOLE) console_waiter = 1;
                }
                if (!alive_blocked) {
                    /* only zombies left (nobody waits for them): reap so
                       their slots free up */
                    for (int i = 0; i < NPROCS; i++)
                        if (procs[i].used && procs[i].state == 3) procs[i].used = 0;
                    break;
                }
                /* Something alive is blocked with no event yet.  The kernel
                   has no interrupts by design, so console waiters are served
                   by polling the UART right here. */
                long spins = 0;
                for (;;) {
                    mini_net_poll();
                    if (console_waiter && uart_input_ready()) break;
                    if (wake_blocked_events()) break;
                    /* No event for ~1 s at QEMU speed.  A BLK_CONSOLE waiter
                       is NOT a deadlock: it is a shell at its prompt, and the
                       wake event is a human typing.  Only processes blocked on
                       each other (e.g. a pipe reader whose writer exited
                       before the reader started) can be truly deadlocked, so
                       the timeout applies only when nothing is waiting for
                       console input. */
                    if (!console_waiter && ++spins > 20000000L) {
                        puts("[proc] deadlock: remaining processes blocked\n");
                        for (int i = 0; i < NPROCS; i++)
                            if (procs[i].used && procs[i].state == 2) {
                                puts("  pid="); putdec(procs[i].pid);
                                puts(" name="); puts(procs[i].name);
                                puts(" blocked_on="); putdec(procs[i].blocked_on);
                                puts(" recent syscalls:");
                                {
                                    unsigned n = procs[i].sys_seq < 16 ? procs[i].sys_seq : 16;
                                    for (unsigned k = procs[i].sys_seq - n; k < procs[i].sys_seq; k++) {
                                        puts(" ");
                                        putdec(procs[i].sys_ring[k & 15]);
                                    }
                                }
                                puts("\n");
                            }
                        for (int i = 0; i < NPROCS; i++)
                            if (procs[i].used && procs[i].state == 2) {
                                procs[i].exit_status = 128 + 9;
                                procs[i].state = 3;
                                procs[i].blocked_on = 0;
                            }
                        break;
                    }
                }
                wake_blocked_events();
                for (int i = 0; i < NPROCS; i++)
                    if (procs[i].used && procs[i].state == 0) { nx = &procs[i]; break; }
                if (nx) break;
            }
        }
    }
    if (nx) {
        cur = nx;
        nx->state = 1;
        g_next_sp = nx->frame_sp;
        g_next_satp = satp_of((int)(nx - procs));
        /* sret uses the CSR, not the saved copy: publish the new sepc */
        __asm__ volatile ("csrw sepc, %0" :: "r"(nx->sepc) : "memory");
#if MINIOS_TRACE
        /* TEMP: what trap.S will actually restore from the child's frame */
        {
            long cbase = (long)PROC_VA_BASE + (long)(nx - procs) * PROC_SIZE;
            long *cf = (long *)(cbase + (nx->frame_sp - (long)PROC_VA_BASE));
            puts("[kidframe] ra="); puthex(cf[0], 16);
            puts(" a0="); puthex(cf[8], 16);
            puts(" a7="); puthex(cf[15], 16);
            puts(" s0="); puthex(cf[27], 16);
            puts(" frame="); puthex(nx->frame_sp, 16);
            puts("\n");
        }
#endif
#if MINIOS_TRACE
        run_probe(nx, "sched");
#endif
#if MINIOS_TRACE
        if (nx->pid == 2) {                       /* temp: first switch to the child */
            static int once;
            if (!once) {
                once = 1;
                ash_dump_slot(0, "pre-resume slot0");
                ash_dump_slot(1, "pre-resume slot1");
                puts("[pgtbl] l1[0][2]="); puthex(l1_tab[0][2], 16);
                puts(" l1[1][2]="); puthex(l1_tab[1][2], 16);
                puts(" l2[0][2]="); puthex(l2_tab[0][2], 16);
                puts(" l2[1][2]="); puthex(l2_tab[1][2], 16);
                puts(" l2[0][3]="); puthex(l2_tab[0][3], 16);
                puts(" l2[1][3]="); puthex(l2_tab[1][3], 16);
                puts("\n");
            }
        }
#endif
    } else if (p->state == 1) {
        /* this process still has work: resume it directly */
        g_next_sp = p->frame_sp;
        g_next_satp = satp_of((int)(p - procs));
        __asm__ volatile ("csrw sepc, %0" :: "r"(p->sepc) : "memory");
#if MINIOS_TRACE
        run_probe(p, "tail");
#endif
    } else {
        /* all processes done: back to the kernel shell, but remember who
           finished last so kernel_resume() can say why we are here.  Without
           this a PID 1 shell that dies on its first syscall looks identical
           to one that exited cleanly. */
        last_exit_pid = p->pid;
        last_exit_status = p->exit_status;
        last_exit_name = p->name;
        cur = 0;
        g_next_sp = (long)&__stack_top - FRAME_SZ;

        long *fr = (long *)g_next_sp;
        for (int i = 0; i < FRAME_SZ / 8; i++) fr[i] = 0;
        g_next_satp = (8L << 60) | ((long)kroot_l1 >> 12);
        /* sret must land in S-mode: SPP=1 selects S-mode */
        __asm__ volatile ("li t0, 0x100\n\t csrs sstatus, t0" ::: "t0");
        __asm__ volatile ("csrw sepc, %0" :: "r"((long)kernel_resume) : "memory");
    }

#if MINIOS_TRACE
    {
        extern long g_next_sp;
        long sa;
        __asm__ volatile ("csrr %0, satp" : "=r"(sa));
        long sp_;
        __asm__ volatile ("csrr %0, sepc" : "=r"(sp_));
        puts("[raslot] exit slot="); puthex(*(long *)(frame_sp - 8), 16);
        puts(" g_next_sp="); puthex(g_next_sp, 16);
        puts(" csr(sepc="); puthex(sp_, 16);
        puts(" satp="); puthex(sa, 16);
        puts(")\n");
    }
#endif
}

/* ================= boot ================= */

void sched_init(void)
{
    build_kroot();
    for (int i = 0; i < MAX_PIPES; i++) pipes[i].used = 0;
    mini_sock_init();
    next_pid = 1;
    cur = 0;
}

/* Resume point used when every process has finished: run the kernel
   shell with the kernel page table active. */
static void kernel_resume(void)
{
    if (last_exit_pid) {
        puts("[boot] PID "); putdec(last_exit_pid);
        puts(" ("); puts(last_exit_name ? last_exit_name : "?");
        puts(") exited, code "); putdec(last_exit_status);
        puts(" -> kernel shell\n");
        last_exit_pid = 0;
    }
    shell_loop();
    for (;;) __asm__ volatile("wfi");
}

void proc_boot(void)
{
    /* PID 1 image and the argv[0] it is started with.  Override at build
       time, e.g. -DMINIOS_BOOT_IMG='"argtest.elf"', to boot a diagnostic
       program instead of the shell. */
#ifndef MINIOS_BOOT_IMG
#define MINIOS_BOOT_IMG "busybox.elf"
#endif
#ifndef MINIOS_BOOT_ARGV0
#define MINIOS_BOOT_ARGV0 "sh"
#endif
    const char *img = MINIOS_BOOT_IMG;
    const char *arg0 = MINIOS_BOOT_ARGV0;
    int arg0_len = 0;
    while (arg0[arg0_len]) arg0_len++;

    sched_init();
    struct proc *p = new_proc("hush");

    if (!p) { puts("[dbg] proc_boot: new_proc failed\n"); shell_loop(); return; }
    if (!ramfs_exists(img)) {
        puts("[dbg] proc_boot: no "); puts(img); puts("\n");
        shell_loop(); return;
    }

    int ino;
    if (ramfs_resolve(1, img, &ino) != 0) {
        puts("[dbg] proc_boot: resolve failed\n");
        shell_loop(); return;
    }
    unsigned mode, uid, gid; int type, size, nlink, parent;
    if (ramfs_stat_ino(ino, &mode, &uid, &gid, &type, &size, &nlink, &parent) != 0) {
        puts("[dbg] proc_boot: stat failed\n");
        shell_loop(); return;
    }
    if (load_elf_slot_from_ino(0, ino, size) < 0) {
        puts("[dbg] proc_boot: load_elf_slot failed\n");
        shell_loop();
        return;
    }

    cur = p;
    p->state = 1;
    use_satp(satp_of(0));
    g_next_satp = satp_of(0);
    /* argv = { arg0, NULL } just below stack_top, the pointer array below
       that; a0 = argc, a1 = argv per the execve convention. */
    /* argv = { arg0, NULL } at the very top of the user stack, the pointer
       array just below them, and the initial sp below that: a trap frame is
       saved on the user stack, so starting sp below the argv area keeps the
       strings alive for the life of the process.  a0 = argc, a1 = argv per
       the execve convention. */
    char *top = (char *)p->stack_top;
    memcpy(top - arg0_len - 1, arg0, arg0_len + 1);
    long *arr = (long *)(top - arg0_len - 17);
    arr[0] = (long)(top - arg0_len - 1);
    arr[1] = 0;
    const char env_str[] = "PATH=.:/:/bin";
    long env_arr = ((long)arr - 16) & ~15L;
    long env_str_addr = (env_arr - (long)strlen(env_str) - 1) & ~15L;
    memcpy((char *)env_str_addr, env_str, strlen(env_str) + 1);
    long *eap = (long *)env_arr;
    eap[0] = env_str_addr;
    eap[1] = 0;
    long sp0 = ((long)env_str_addr - 64) & ~15L;
#if MINIOS_TRACE
    puts("[boot] env_arr="); puthex(env_arr, 16);
    puts(" str="); puthex(env_str_addr, 16);
    puts(" sp0="); puthex(sp0, 16);
    puts(" env_str="); puts((char *)env_str_addr);
    puts("\n");
#endif
    /* Enter U-mode with a plain sret.  Jumping into trap_entry instead would
       run trap_handler *before* sret, dispatching a phantom trap with a stale
       scause (cause=0 at the entry point).  argc/argv follow the execve
       convention (a0/a1); sp becomes the user stack top. */
    register long a0 asm("a0") = 1;
    register long a1 asm("a1") = (long)arr;
    register long a2 asm("a2") = env_arr;
    __asm__ volatile (
        "mv   sp, %0\n"
        "csrw sepc, %4\n"
        "li   t0, 0x100\n"              /* clear SPP -> return to U-mode */
        "csrc sstatus, t0\n"
        "li   t0, 0x2\n"                /* SPIE=1 (keep SUM) */
        "csrs sstatus, t0\n"
        "sret\n"
        :: "r"(sp0), "r"(a0), "r"(a1), "r"(a2), "r"(p->sepc)
        : "t0", "memory"
    );
    /* unreachable: traps take over from here */
    for (;;) __asm__ volatile("wfi");
}

void proc_info_dump(void)
{
    for (int i = 0; i < NPROCS; i++) {
        struct proc *p = &procs[i];
        if (!p->used) continue;
        puts("pid "); putdec(p->pid);
        puts(" ppid "); putdec(p->ppid);
        puts(" state "); putdec(p->state);
        puts(" name "); puts(p->name);
        puts("\n");
    }
}