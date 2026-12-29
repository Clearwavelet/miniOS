# miniOS — BusyBox porting plan (2026-07-29)

Goal: run BusyBox 1.36.1 (hush shell + applets) on miniOS as a U-mode ELF.

## Architecture decisions
- **Processes**: 4 slots × 4MB regions at 0x80400000 + i*4MB (contiguous, PMP TOR covers all).
  Per-proc Sv32 page tables: L1 root (identity megapages for buckets 0..512,
  per-proc L2 for bucket 0x80400000 mapping va->region_i). satp MODE=8 (Sv32).
- **Scheduler**: round-robin over READY procs; BLOCKED/STOPPED skipped.
  Cooperative: a RUNNING proc only yields on syscall/block/exit/stop.
- **Syscalls** (Linux riscv64 numbers): read/write/open/close/lseek/getdents64/fstat/stat?
  (use fstat only)/fcntl/dup/dup2/pipe/brk?/fork(57)/execve(221)/wait4(260)/exit(93)/exit_group(231)/
  kill(129? no—129 is rt_sigpending; kill=62)/sigaltstack/sigaction(134)/rt_sigprocmask(135)/
  rt_sigpending(129)/rt_sigreturn(139)/ioctl(29)/poll(108)? (hush uses poll via lineedit? yes)/
  nanosleep(101)/clock_gettime(113)/gettimeofday(169)/times(100)? (sysinfo? times=100? riscv: times=100)/
  uname(163)/getpid(172)/getppid(173)/sched_yield(124)/getuid? (0)/geteuid(175)/mmap? (skip, brk only)/
  lstat? skip. malloc_trim? libc-side no-op.
- **TTY**: fd 0 = UART stdin with \r\n translation + line buffer (canonical mode),
  fd 1/2 = UART stdout/stderr. ^C -> SIGINT pending (consumed). Line editing done by
  hush lineedit when ICANON|ECHO present in termios (TCGETS returns ICANON|ECHO so
  lineedit takes raw path? NO: lineedit checks (lflag&(ECHO|ICANON))==ICANON -> fgets path
  when ECHO off? decide: return ICANON|ECHO -> not equal ICANON -> raw path w/ own echo.
  Kernel also echoes bytes it passes? To avoid double echo: kernel does NOT echo;
  lineedit echoes. For non-lineedit readers (cat stdin) kernel echoes? -> keep simple:
  kernel echoes every stdin byte EXCEPT ^C; lineedit raw path then... double echo problem.
  RESOLVE: TCGETS returns c_lflag = ICANON (no ECHO) -> lineedit uses fgets path (kernel echo,
  kernel canonical line buffering) -- simplest and robust for QEMU serial.
- **Signals**: per-proc pending bitmap + mask; sa[32]; delivery on return-to-user:
  pick lowest pending&~mask&handler!=SIG_IGN; set sepc=handler, a0=signo, push sigreturn
  frame addr on user stack; SIG_DFL actions: INT->exit? (hush catches), TERM->exit,
  KILL->exit, STOP->stopped, CONT->resume.
- **pipes**: ring buffers (4KB), fd table entries {kind,idx,off}; blocking read/write.
- **/proc synthetic**: ramfs dir "proc" with entries per pid; files "proc/N/stat",
  "proc/N/cmdline" generated on open/read.
- **libc**: hand-written freestanding libc (libc/): string/stdlib(malloc via brk)/stdio(FILE
  with printf engine + fopen/fread/fgets over fd)/unistd(fd table+syscall wrappers)/
  dirent/fnmatch/glob/signal/termios/ctype/time. crt0.S: _start calls main(argc,argv,envp).
- **BusyBox build**: vendor/busybox (source copy), hand-written .config, link with libc.a
  + libgcc; LDFLAGS="-T programs.lds"? busybox uses its own link via trylink; set
  CONFIG_EXTRA_LDLIBS="gcc" and pass LDFLAGS via config? use `make LDFLAG`? -> trylink uses
  LDFLAGS var ✓ pass LDFLAGS="-T programs.lds -nostdlib"? trylink appends libs.
  busybox.elf embedded via mkbin.py -> ramfs at boot; PID 1 = hush.
- **shell.elf / basic.elf**: miniOS shell + BASIC become U-mode ELFs callable from hush
  (`mini`, `basic sum.bas`). Keep kernel fallback if busybox missing.

## Boot flow
main.c: init ramfs/elf/embed -> install busybox.elf, shell.elf, basic.elf, data files ->
fork/exec busybox.elf as PID1 -> scheduler loop forever. Old `enter_user/mini shell` path
kept as fallback (no busybox.elf).

## Tests (test.sh) — new expectations
- hush prompt + `echo`, `ls`, `cat`, `ps`, `hello.elf`, `fact.elf`, `basic.elf sum.bas`,
  pipes `echo hi | wc`, `mini` + help/exit, signals ^C.

---

## Fix log (2026-12-21): user programs run cleanly again

Symptoms that were fixed, in the order they were uncovered:

1. **Truncated/corrupted file reads** (`kernel/ramfs.c`).
   Two separate causes, both fixed:
   - the FAT was smaller than the cluster count, so cluster links were written
     past the end of the FAT and landed *in the root directory*, pointing a
     file's chain at another file's clusters. `FAT_SECTORS` is now 16 (8 KiB)
     and two `_Static_assert`s keep the FAT big enough for every cluster and
     the cluster count inside the 16-bit end-of-chain/free markers.
   - reads are now byte-accurate: each hop copies at most `SECTOR_SIZE` bytes,
     `ramfs_read_at(slot, off, buf, len)` skips whole sectors before `off`, then
     copies the tail of the partially-consumed sector before moving to the next,
     and a read at or past the stored size returns 0. `ramfs_read()` clamps to
     the directory size, and `ramfs_size()` lets callers (ELF loader, `cat`,
     `info`, the shell) detect a short read instead of trusting a whole-sector
     read. The shell's read buffer is 256 KB, the largest file the fs accepts.
   Verified on the host: random files round-trip byte-for-byte, a 256 KB file
   round-trips, and a 1000-byte sliding window across `ramfs_read_at()` matches.

2. **Legacy `ecall` ABI mismatch** (`kernel/main.c`, path used by `run <file.elf>`).
   The handler expected the buffer in `a0` while libc passes
   `a0=fd, a1=buf, a2=len`, so every `puts`/`printf` flush printed kernel
   addresses and then took a store/AMO fault (`[user trap] cause=7`) that
   killed the program. The dispatcher now matches libc: `SYS_READ`,
   `SYS_WRITE`, `SYS_EXIT` (returns the program's exit code to the shell),
   and `SYS_BRK` (ecall 214) so `malloc()`/`getchar()` work in `run`-ed
   programs. Kernel context is restored with the saved `g_user_ctx`/
   `g_kernel_resume` pair instead of a bogus `sret` from kernel code.
   `SYS_OPEN`/`SYS_CLOSE`/`SYS_GETDENTS` are still only implemented in the
   `execve`/process path, so `lctest.elf` (fopen/opendir) is not installed for
   the legacy `run` path.

3. **libc `printf` swallowed one character after every conversion**
   (`libc/stdio.c`). `vformat()` used `for (; *fmt; fmt++)` while the
   conversion branch already advanced `fmt` past the specifier, so the
   character after each `%...` was consumed without being printed -
   `"100%% done"` came out as garbage and `%ld! = %ld` lost its separators.
   The loop is now a `while (*fmt)`, and `emit_num()` takes the left flag so
   `%-5d` pads on the right. `programs/fmttest.c` is installed as the probe:
   it prints raw `write()`, a `puts()` of a format string, and every
   conversion (`%d %ld %s %% %c %x %X %o %5d %-5d %05d`) plus a printf loop.

4. **No `argc`/`argv` in the legacy path** (`kernel/elf.c`).
   `enter_user()` never set `a0`/`a1`, so `argtest.elf` reported random
   registers. The loader now lays `argv = { name, NULL }` at the top of the
   fresh user stack and starts `sp` below it - the same layout `SYS_EXECVE`
   builds - and enters with `a0 = 1`, `a1 = argv`.

5. **Debug scaffolding removed** (`libc/crt0.S`, `kernel/proc.c`,
   `kernel/shell.c`): the register-dump block in `_start` (it clobbered `t0`,
   which crt0 needs to find its stack pointer) and the per-trap/per-input
   debug prints. `getc_blocking()` keeps the NS16550 "no bytes in the FIFO"
   quirk but no longer logs every poll.

6. **Makefile ordering**: `$(BUILD)/ramfs.o` now depends on the generated
   `$(BUILD)/programs.c`, because `ramfs.c` names the embedded blob symbols
   (`fmttest_elf_start` etc.) that the generator emits.
7. **`alloca()` was a lie** (`libc/extra.c` -> `libc/alloca.c`).
   The libc defined `alloca()` as `return __builtin_alloca(n);`, which hands back
   a pointer into `alloca()`'s own dead frame (gcc warns about exactly that).
   BusyBox's `hush` and `getopt32` call it for real, so it is now a rv64 asm
   definition in its own translation unit: lower `sp`, keep it 16-byte aligned,
   return the new `sp` - the same thing glibc's riscv64 `__alloca` does.
   A header-only builtin is not enough for a freestanding libc; without the
   symbol `busybox_unstripped` fails to link (`undefined reference to alloca`).

Result: a clean `make` (no warnings from kernel or libc) and `./test.sh` reports
`ALL PASS`; `run hello.elf` prints both the `puts` line and
`hello via libc printf: 100% done`, `run fact.elf` prints 0!..12!,
`run fmttest.elf` prints every format correctly, `argtest.elf` reports
`argc=1 argv[0]=argtest.elf`, and each program returns with
`[user program exited, code 0]`. BusyBox builds against this libc with
`CONFIG_HUSH=y` and is installed as `busybox.elf` (PID 1 shell when present).
