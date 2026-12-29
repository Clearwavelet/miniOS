# 内核

入口：`kernel/start.S`（M 模式启动）→ `kernel/main.c` → `shell_boot()`（内核 shell 或 BusyBox PID 1）。

## 模式与特权
- M 模式：仅 boot 代码与 `trap_entry`（`mtvec`/`stvec` 均指向它）。
- S 模式：内核主体（`main`、`shell`、`proc`、文件系统）。
- U 模式：用户程序（ELF 加载器、libc 封装）。
- `medeleg` 委托 U 模式 ecall、load/store 访问故障与页故障到 S 模式；`SUM` 开启以便内核访问用户页。
- PMP：entry 0 为 `[0, user_region_end)` RWX（S/U），entry 1 为 `[0, dram_end)`（S/M）。

## Trap 帧（`kernel/trap.S`）
- `addi sp, sp, -272`，寄存器保存：`ra@0`、`t0..t6@8..56`、`a0..a7@64..120`、`s1..s11@128..208`、`s0@216`、`gp@224`、`tp@232`。
- `trap_handler` 把帧交给 `trap_dispatch`（`kernel/proc.c`），调度器选下一个进程，`trap.S` 在 C 返回后先切 `satp` 再从 `g_next_sp` 装 `sp`。

## 页表与窗口
- Sv39（`satp` MODE=8）；每进程 4 个 slot × `PROC_SIZE`（80 MiB），物理基址 `PROC_VA_BASE + slot*PROC_SIZE`。
- 用户代码链接于 `0x80400000`（`PROC_VA_BASE`）；L2 将窗口 `[0x80400000, +PROC_SIZE)`（索引 2..41）按 slot 映射为 U 页，其余为 identity 页（U=0）。
- 内核 `.text` 位于 `0x80000000`，`.rodata`/`.data`/`.bss` 位于 `0x90000000`（L1 bucket 7，identity）。

## 进程（`kernel/proc.c`）
- `load_elf_slot`：按最小 LOAD `p_vaddr`（`base_va`）重映射；非可执行段做数据指针扫描（`p_flags` 在偏移 4）；从 `.sdata` 推导 `gp`；设置 `stack_top`/`brk`/`heap_top`/`mmap_next`/`tp`（`heap_top-4096`）。
- `SYS_EXECVE`：为新镜像重建 argv/envp（`PATH=.:/:/bin`）与全新 trap 帧；`just_execved` 标志保证不从旧 shell 的活帧复活；嵌入式 `gcc.elf`/`cc1.elf`/`as`/`ld` 直接从内核 blob 加载（绕过 `loadbuf`/`MAX_FILE_SIZE`）。
- 堆与 mmap 分区：`SYS_BRK` 只在 `heap_top` 以下增长；`SYS_MMAP` 从 `mmap_next` 顶向下切页面对齐、清零的 slab，不动 `brk`。
- 调度：轮询 `READY` 进程；阻塞状态 `BLK_CONSOLE`/`BLK_CHILD`/`BLK_PIPE_RD`/`BLK_PIPE_WR`，`syscall_restart` 重放被阻塞的 ecall。
- 信号：`pending`/`masked` 位图与 `sig_handler` 记录；致命默认动作通过 `deliver_pending` 终止进程，异步 handler 派发尚未实现。
- 管道：`pipefd.nwr` 统计写端，`close`/`dup3` 替换/`exec` 关闭 cloexec/`exit` 时递减，读端在 `nwr==0` 时看到 EOF。
- `SYS_NEWFSTATAT`/`SYS_FSTAT` 对 NULL `st` 返回 `-EFAULT`。

## 系统调用
号码定义在 `kernel/miniOS.h`（`SYS_READ 63`、`SYS_WRITE 64`、`SYS_OPENAT 56`、`SYS_BRK 214`、`SYS_EXECVE 221`、`SYS_MMAP 222` 等）。`do_read`/`do_write` 处理 TTY、文件（`ramfs_write_at_ino` 偏移写）、管道与 `/dev/null`。

## 内核 shell 与 BASIC
- `kernel/shell.c`：`help/ls/cat/echo/rm/info/run/basic/mem`。
- `kernel/basic.c`：BASIC 解释器（文件与交互模式）。
- `kernel/elf.c`：legacy 单任务 ELF 加载（`run <file.elf>`）。
