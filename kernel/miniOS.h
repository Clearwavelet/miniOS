#pragma once
#include <stdint.h>
#include <stddef.h>

/* ---- console ---- */
void uart_init(void);
void putc(char c);
void puts(const char *s);
void putdec(long n);
void puthex(uint64_t v, int digits);
void printmem(const void *p, int len);
int  getc_blocking(void);
int  getc_nowait(void);
int  cons_get(void);                  /* next queued console byte, -1 if none */
int  cons_pending(void);
void uart_drain(void);                /* receiver FIFO -> console queue */
int  uart_input_ready(void);
void clear_screen(void);
/* ---- traps ---- */
void trap_init(void);
void trap_handler(long frame_sp);
extern void trap_entry(void);
extern long g_next_sp;          /* trap.S reloads sp from here */
extern long g_next_satp;        /* trap.S loads this satp before that */

/* ---- kernel diagnostics ----
   Every probe line (ecall traces, scheduler picks, page-table dumps, sret
   snapshots) is compiled only with `make TRACE=1`.  An interactive shell
   cannot share its console with them. */
#ifndef MINIOS_TRACE
#define MINIOS_TRACE 0
#endif

/* ---- RAM filesystem ---- */
#define MAX_FILENAME   32
#define MAX_FILE_SIZE  (256 * 1024)
#define DISK_SECTORS   2048          /* 2048 * 512B = 1MB RAM disk */
#define SECTOR_SIZE    512

void   ramfs_init(void);
int    ramfs_write(const char *name, const void *data, int len);
int    ramfs_read(const char *name, void *buf, int maxlen);
int    ramfs_exists(const char *name);
int    ramfs_size(const char *name);
int    ramfs_delete(const char *name);
int    ramfs_list(char names[][MAX_FILENAME], int max);
int    ramfs_file_count(void);
int    ramfs_slot_of(const char *name);
int    ramfs_size_of_slot(int slot);
int    ramfs_read_at(int slot, long off, void *buf, int maxlen);
int    ramfs_delete_slot(int slot);
int    ramfs_create(const char *name);
int    ramfs_trunc_slot(int slot);
int    ramfs_append_slot(int slot, const void *data, int len);
const char *ramfs_name_of_slot(int slot);
int    file_size(const char *name);
uintptr_t ramfs_disk_base(void);
int    ramfs_used_bytes(void);
/* hierarchical inode API (see ramfs.c) */
#define MAX_INODES 256
#define RAMFS_T_REG 1
#define RAMFS_T_DIR 2
int    ramfs_resolve(int base_ino, const char *path, int *ino_out);
int    ramfs_resolve_parent(int base_ino, const char *path,
                            int *parent_out, char *name_out, int name_sz);
int    ramfs_create_ino(int parent, const char *name, int type,
                        unsigned mode, unsigned uid, unsigned gid);
int    ramfs_stat_ino(int ino, unsigned *mode, unsigned *uid, unsigned *gid,
                      int *type, int *size, int *nlink, int *parent);
int    ramfs_set_mode_ino(int ino, unsigned mode);
int    ramfs_set_owner_ino(int ino, unsigned uid, unsigned gid);
int    ramfs_is_dir_ino(int ino);
int    ramfs_dir_nonempty(int ino);
int    ramfs_list_dir(int ino, char names[][MAX_FILENAME], int types[], int max);
int    ramfs_delete_ino(int ino);
int    ramfs_rename_ino(int old_ino, int new_parent, const char *new_name);
int    ramfs_cwd_path(int ino, char *buf, int sz);
int    ramfs_read_ino(int ino, void *buf, int maxlen);
int    ramfs_write_ino(int ino, const void *data, int len);
int    ramfs_read_at_ino(int ino, long off, void *buf, int maxlen);
int    ramfs_append_ino(int ino, const void *data, int len);
int    ramfs_write_at_ino(int ino, long off, const void *data, int len);
int    ramfs_trunc_ino(int ino);
int    ramfs_perm_check(unsigned uid, unsigned gid, unsigned ino_uid,
                        unsigned ino_gid, unsigned mode, int need);

/* ---- ELF loader ---- */
int elf_load_and_run(const char *filename);
/* Heap window of the legacy single-task loader (see kernel/elf.c): brk
   starts above the image and may grow toward the user stack. */
extern long legacy_brk, legacy_brk_top;

/* ---- shell ---- */
void shell_loop(void);

/* ---- BASIC interpreter ---- */
void basic_run_file(const char *filename);
void basic_interactive(void);

/* ---- globals shared between modules ---- */
extern int g_exit_flag;
extern char __stack_top;
extern char __bss_end;

/* ---- syscall numbers (Linux riscv64 / asm-generic) ---- */
#define SYS_GETCWD        17
#define SYS_DUP           23
#define SYS_DUP3          24
#define SYS_FCNTL         25
#define SYS_IOCTL         29
#define SYS_MKDIRAT       34
#define SYS_UNLINKAT      35
#define SYS_SYMLINKAT     36
#define SYS_LINKAT        37
#define SYS_RENAMEAT      38
#define SYS_ACCESSAT      48
#define SYS_CHDIR         49
#define SYS_FCHDIR        50
#define SYS_OPENAT        56
#define SYS_CLOSE         57
#define SYS_PIPE2         59
#define SYS_READ          63
#define SYS_WRITE         64
#define SYS_READV         65
#define SYS_WRITEV        66
#define SYS_PREAD64       67
#define SYS_PWRITE64      68
#define SYS_PSELECT6      72
#define SYS_PPOLL         73
#define SYS_READLINKAT    78
#define SYS_NEWFSTATAT    79
#define SYS_FSTAT         80
#define SYS_UTIMENSAT     88
#define SYS_WAITID        95
#define SYS_EXIT          93
#define SYS_NANOSLEEP     101
#define SYS_CLOCK_GETTIME 113
#define SYS_CLOCK_GETRES  114
#define SYS_CLOCK_NANOSLEEP 115
#define SYS_SCHED_YIELD   124
#define SYS_KILL          129
#define SYS_TKILL         130
#define SYS_SIGALTSTACK   132
#define SYS_RT_SIGACTION  134
#define SYS_RT_SIGPROCMASK 135
#define SYS_RT_SIGPENDING 136
#define SYS_RT_SIGTIMEDWAIT 137
#define SYS_RT_SIGRETURN  139
#define SYS_TIMES         153
#define SYS_SETPGID       154
#define SYS_GETPGID       155
#define SYS_GETSID        156
#define SYS_SETSID        157
#define SYS_UNAME         160
#define SYS_FCHMOD       52
#define SYS_FCHMODAT     53
#define SYS_FCHOWNAT     54
#define SYS_FCHOWN       55
#define SYS_SETUID       146
#define SYS_SETGID      144
#define SYS_SETREUID    145
#define SYS_SETREGID    143
#define SYS_UMASK       166
#define SYS_GETGROUPS   158
#define SYS_SETGROUPS   159
#define SYS_RENAMEAT2   276
#define SYS_FACCESSAT   48
#define SYS_GETRLIMIT     163
#define SYS_SETRLIMIT     164
#define SYS_GETRUSAGE     165
#define SYS_GETTIMEOFDAY  169
#define SYS_GETPID        172
#define SYS_GETPPID       173
#define SYS_GETUID        174
#define SYS_GETEUID       175
#define SYS_GETGID        176
#define SYS_GETEGID       177
#define SYS_SYSINFO       179
#define SYS_BRK           214
#define SYS_MUNMAP        215
#define SYS_CLONE_FORK    220   /* riscv64 has no fork; libc fork() -> clone */
#define SYS_EXECVE        221
#define SYS_MMAP          222
#define SYS_EXECVEAT      281
#define SYS_STATX         291
#define SYS_WAIT4         260
#define SYS_EXIT_GROUP    231
#define SYS_PRCTL         167
#define SYS_TRUNCATE      45
#define SYS_FTRUNCATE     46
#define SYS_LSEEK         62
#define SYS_GETDENTS64    61
#define SYS_SOCKET        198
#define SYS_BIND          200
#define SYS_LISTEN        201
#define SYS_ACCEPT        202
#define SYS_CONNECT       203
#define SYS_GETSOCKNAME   204
#define SYS_GETPEERNAME   205
#define SYS_SENDTO        206
#define SYS_RECVFROM      207
#define SYS_SETSOCKOPT    208
#define SYS_GETSOCKOPT    209
#define SYS_SHUTDOWN      210
#define SYS_RESOLVE       300   /* miniOS-internal IPv4 DNS resolver */

/* errno values returned by sys_entry */
#define ENOERR   0
#define ENOENT   2
#define EIO      5
#define EBADF    9
#define EAGAIN  11
#define ENOMEM  12
#define E2BIG   7
#define ENOSPC  28
#define EFAULT  14
#define EINVAL  22
#define ECHILD  10
#define ENOTDIR 20
#define EISDIR  21
#define EPIPE   32
#define EPERM   1
#define EACCES  13
#define EEXIST  17
#define ENOTEMPTY 39
#define ENAMETOOLONG 36
#define ERANGE 34


/* ---- process subsystem (proc.c) ---- */
int  proc_active(void);
void trap_dispatch(long frame_sp, long sepc, long cause,
                   long a7, long a0, long a1, long a2,
                   long a3, long a4, long a5);
void proc_boot(void);
#define MAX_PROCS    4
#define PROC_SIZE    (80 * 1024 * 1024)    /* per-process physical region (cc1 span ~71 MiB) */
#define PROC_VA_BASE 0x80400000UL         /* user window base (= programs.lds) */
#define MAX_FD       8
#define PIPE_CAP     4096
#define MAX_PIPES    8

/* signal numbers (Linux) */
#define SIGHUP     1
#define SIGINT     2
#define SIGQUIT    3
#define SIGKILL    9
#define SIGSEGV   11
#define SIGPIPE   13
#define SIGALRM   14
#define SIGTERM   15
#define SIGUSR1   10
#define SIGUSR2   12
#define SIGCHLD   17
#define SIGCONT   18
#define SIGSTOP   19
#define SIGTSTP   20
#define NSIG      32

typedef struct {
    void (*handler)(int);
    unsigned long mask;
    int flags;
} sigaction_t;

#define SA_RESTART 0x10000000
#define SA_NOCLDSTOP 0x08000000

/* syscall entry: a7 = number, a0..a5 = args; result returned via a0 slot */
long sys_entry(long a7, long a0, long a1, long a2, long a3, long a4, long a5);

/* load ELF `filename` into proc slot `idx` (fresh region) */
int  proc_load_elf(int idx, const char *filename);
/* run a program synchronously from kernel context (old-style `run`) */
int  proc_run_sync(const char *filename);
void proc_exit_current(int code);
int  proc_schedule(void);
void sched_init(void);
void proc_info_dump(void);
