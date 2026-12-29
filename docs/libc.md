# libc（自研 freestanding）

- 源码：`libc/*.c` + `libc/include/*.h`；构建为 `build/libc/libc.a`，链接 `PFLAGS`（`rv64imac`/`lp64`）与 medany 目标（内核用 `rv64imacd`/`lp64d`）。
- `libc/crt0.S`：`_start` 把 `a0/a1/a2`（argc/argv/envp）存入 `environ` 后调用 `main`。
- 系统调用封装在 `libc/sys.c`（`sys_openat`、`sys_lseek`、`sys_mmap`/`sys_brk`、`sys_fstatat` 等）；`SYS_FSTAT`（80）而非 `sys_fstatat(fd, "", ...)`。
- `stdio`：`fopen` 的 `w`/`a`/`+` 标志与 `writing` 判定；`vfprintf` 的 `sink` 路由到目标 `FILE`；`fseek` 的 `SEEK_CUR` 用逻辑位置（`fd_off - (len - pos)`）；`tmpfile`/`rewind` 已实现。
- `malloc`/`calloc`/`heap_init`/`heap_grow`：chunk 头在堆内、`inuse` 立刻置位；`SYS_BRK`/`SYS_MMAP` 分区（见 kernel.md）。
- `glob`/`globfree`：基于 `opendir`/`readdir`/`fnmatch`，`GLOB_NOCHECK` 返回 pattern，无匹配返回 `GLOB_NOMATCH`。
- `signal`：进程组 stub（进程即自身组）；`killpg` stub。
- `getc_unlocked(FILE *f)` 调用 `fgetc(f)`（不是 `getchar()`）。
- BusyBox 需要的缺口已补：`inttypes.h` `SCN*` 集、`stdint.h` `*_C` 宏、`elf.h`（`Elf32/Elf64` 类型与 `STT/STB/SHF/SHN/SHT/ET/EM/PT/PF` 宏）、`mbstowcs`、`strncat`、`dlopen/dlsym/dlclose/dlerror` stub、`sys_fchmod`/`fchmod`、`opterr`、`strsignal`。
- `wait` 状态编码：内核返回 `exit_status << 8`；`WIFEXITED`/`WEXITSTATUS` 按标准定义。
