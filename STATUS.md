# STATUS.md — BusyBox 移植进展（更新至 2026-12-23）

构建：`make BOOT_IMG=busybox.elf`（带诊断：`make BOOT_IMG=busybox.elf TRACE=1`，必须查 `MAKE_EXIT=0`；
模式切换靠 `build/.trace`、`build/.boot_img` 两个 stamp，且 stamp 必须是该规则的最后一个前置依赖）。
最近一次成功构建：`/tmp/build_log61.txt`，`build/kernel.elf` 371168 B。
单条命令测试：`python3 <T>/feed.py "<cmd>" | timeout 15 qemu-system-riscv64 -machine virt -display none
-serial stdio -monitor none -bios none -kernel build/kernel.elf -m 128M > /tmp/q_NAME.log 2>&1`
（`QEMU_EXIT=124` 才是预期正常结局；多条命令可并行开多个 QEMU，日志分开存）。`<T>` =
`/private/var/folders/pp/4p74fz9s49bgk284yqqj96th0000gn/T/opencode`。

---

## A. 本轮（12-23）核心修复：execve 的 exec hand-off（已实测闭环）

**根因（已用日志证实）**：`SYS_EXECVE` 把 argc/argv 写进 `p->frame_sp`，而 `trap_dispatch` 在
syscall 前后各做一次 `p->frame_sp = frame_sp;`（frame_sp = 触发本次 ecall 的**活帧**）。于是新镜像
被从"旧 shell 的 syscall 帧"复活：`a0 = execve 的返回值 0`、`ra = 旧 ash 的 ra`。ash 拿到
`argc=0 / argv=NULL` → `procargs()` 判 `*xargv == NULL` → `sflag=1`，又 `isatty(0)&&isatty(1)` →
自动 `iflag=1`，于是 `sh -c "…"`/`sh file` 全部变成**交互式 shell**（再打一遍 banner + `#` 提示符）。

**修复（`kernel/proc.c`）**：
1. `load_elf_slot` 的 `stack_top` 改为 **WINDOW 地址** `PROC_VA_BASE + PROC_SIZE - 4096`
   （原来用 slot 物理地址 `region + PROC_SIZE - 4096`，slot>0 落在 **U=0 的 identity 页**上）。
   `brk`/`heap_top` 早就是 window 语义，现在三者一致。
2. `SYS_EXECVE` 自己在新栈顶按标准 execve 布局搭 argv，并搭一帧**全新 trap 帧**：
   `stack_top` → argv 字符串 → argv 指针数组(`arr`) → 空帧(`fbase`)；
   帧槽 `fr[8]/fr[9]/fr[10] = argc / arr / envp(=0)`（对应 a0/a1/a2，`libc/crt0.S` 直接
   `call main`）。`trap.S` 恢复后 `sp = fbase + 272`，正好落在 `arr` 之下，字符串/数组存活。
   写入前取 `live_frame = p->frame_sp`（内核 C 帧都在它**以下**），若 `fbase < live_frame` 或
   `fbase < heap_top` 直接返回 `-E2BIG`（宁可报错也不覆盖内核活动帧）。
3. 新增 `struct proc` 字段 `just_execved` + `exec_frame`；`trap_dispatch` 在第二次
   `p->frame_sp = frame_sp` 之后、挑选/恢复之前，若 `just_execved` 则 `p->frame_sp = p->exec_frame`
   （`p->sepc` 已由 `load_elf_slot` 设为新 entry）。`trap.S` 的 `csrw satp; sfence.vma` 在
   `trap_handler` 返回之后、`ld sp, g_next_sp` 之前，所以新帧按新进程自己的页表取用。

**验证（同一批并行 boot，`/tmp/q_{shc3,script3,argtest3,cat3,echo3}.log`）**：
- `sh -c "echo nested"` → 打印 **nested**，`pid=2 exit code=0`，`[w4] reap pid=2 status=00`。
  新帧自检行：`new argc=3 copy[0]=sh copy[1]=-c copy[2]=echo nested envp=0 arr=807fefc0
  frame=807feea0 live=807fe9b0 stack_top=807ff000`（fbase 比 live 高约 1.2 KB，未踩内核帧）。
- `./argtest.elf a b c` → 输出 `argv[0]=. argv[1]=a argv[2]=b argv[3]=c`，退出码 0。
  → **U 模式读 window 地址的 argv 字符串正常**。
- `cat readme.txt`、`echo plain` 仍正常（回归）。
- 顺带解开了之前的"identity 页没有 U 位却没有 cause 12-15"悖论：旧代码里那些 identity 地址
  （`argv=0x80bfefd6`、`stack_top=0x80bff000`）**从未被真正访问**——因为复活用的是 window 活帧、
  argc=0 使 ash 从不解引用 argv。修完后用户态只碰 window 地址，符合页表约定。

**页表约定（已核对源码 `kernel/proc.c` build_pt/satp_of/kread_long）**：
`satp_of(slot) = (8L<<60) | (l1_tab[slot]>>12)`（Sv39）；每 slot 的 L1 = identity GiB 页
（`pte_mega` = 0xCF，**无 U 位**）；`l1[2]` 非叶 → `l2_tab[slot]`；该 L2 覆盖
`[0x80000000,0x81000000)`，其中 index 2、3（即 VA `[0x80400000,0x80800000)`）指向 slot 物理区且
**U=1**（`pte_mega(...) | 0x10`），其余 identity 段 U=0。结论：**用户态可见地址必须落在
`[PROC_VA_BASE, PROC_VA_BASE+4MiB)` 这个 window 内**；≥0x80800000 的 identity 地址只有内核能用。

---

## B. 之前几轮已闭环的结论（保留，勿回退）

1. BusyBox 确实进入用户态跑到 ash 主循环，运行的 shell 是 **ash/hush**，不是内核 shell
   （回落标志：`[boot] PID 1 … -> kernel shell`，现已不再出现）。
2. 调度器已事件化：`blocked_on` ∈ {BLK_CONSOLE, BLK_CHILD, BLK_PIPE_RD, BLK_PIPE_WR} +
   `wake_blocked_events()`；只有"无人 runnable 且无人可被事件唤醒"才接管进程世界；
   deadlock 报告只在 `!console_waiter` 时触发并把阻塞进程按 128+9(137) 杀掉。
3. `do_read(fd=0)`：每进程行缓冲 `inbuf[256]`/`in_off`/`in_len` + 内核回显（实测 ash 确实
   `read(0,&c,1)` 逐字节读 tty，与真实 ash 一致）。
4. `SYS_WAIT4` 阻塞化：`BLK_CHILD` + `syscall_restart` 重放；状态 `((exit_status & 0xff) << 8)`；
   无孩子时 `-ECHILD`；重放前把原始 a0 塞回帧槽（否则重放的 `waitpid(-1,…)` 变成 `waitpid(0,…)`）。
5. 子进程复活 cause=12 的根因是 `frame_sp`/`stack_top` 混用 window/identity；修复方式：C 侧发布
   `g_next_satp`，`trap.S` 在 `trap_handler` 返回后 `csrw satp; sfence.vma` 再从 `g_next_sp` 重装 sp。
6. libc 侧修复（不改 busybox 源码）：`vformat` 支持 `'*'` 字段宽度；stdout/stderr 共用行缓冲
   `out_buf`（`std_stream_write()`）；`_exit()` 会 flush。
7. 诊断探针全部包在编译期 `MINIOS_TRACE` 里（`make TRACE=1`）；真正的错误日志始终开启。
8. BusyBox 树在项目内 `vendor/busybox-1.36.1`（官方 1.36.1）；Makefile
   `BBTREE ?= $(CURDIR)/vendor/busybox-1.36.1`；`CONFIG_BUSYBOX_EXEC_PATH="/busybox.elf"`（绝对路径）；
   `FEATURE_SH_STANDALONE=1`（`include/autoconf.h:4699`）——ash 就是靠它命中 applet 后
   `execve("busybox.elf", argv, envp)` 自我重执行。

---

## C. 26 个 applet 清单与执行类别（权威来源，未链 `busybox` applet）

`vendor/busybox-1.36.1/include/applet_tables.h`：`NUM_APPLETS 26` =
cat date dirname echo env false head hush kill ls mkdir printenv pwd rm seq sh sleep tail test touch
true uname wc which yes。
按源码 `//applet:` 标志分类（决定它走不走 fork+execve）：
- **NOEXEC**（ash 内直接跑完并 exit）：date env head ls rm seq yes
- **NOFORK**（ash `tryexec` 里 `run_noexec_applet_and_exit`）：basename dirname echo false kill
  mkdir printenv pwd test/`[` touch true uname which
- **EXEC**（fork + `execve busybox.elf`）：cat sleep tail wc

**初步可用性判定（单命令并行探测）**：
- 工作：`echo`、`pwd`、`ls`、`cat file`、`sh -c "…"`（本轮修复后）。
- 有问题：`head -c 5` → 退出 1，因为 `ENABLE_FEATURE_FANCY_HEAD=0`（autoconf.h:1040）使
  `head_opts` 只剩 `"n:"`，`-c` 是非法选项（`coreutils/head.c:157-205` 用 plain getopt）；
  `head -n 2 readme.txt` → 子进程卡在读（`pstate=2`）；`basename /a/b/c.txt` → 无输出但退出 0；
  `seq 3` → 参数正确但 libc `vformat` 解析不了 busybox 的 `%.*Lf`，打印字面 `%f`；
  非 applet 的 ramfs 程序必须写 `./name`（envp=NULL → ash 用编译期默认 PATH，找不到裸名，
  报错文案因 libc 不填 errno 而显示成 `sh: argtest.elf: Success`）。

---

## D. 仍未解决（下一个接手者从这里开始）

1. **`sh applets.sh` 不执行脚本**（探测脚本已进 ramfs，4572 B，`install_blob("applets.sh", …)`，
   入口 `applets_sh_start/_end`，`programs/applets.sh`）。实测 syscall 序列：
   `exec busybox.elf argv[0]=sh argv[1]=applets.sh` → `openat("applets.sh") -> fd 3` →
   `close(3)` → `read(fd=0)` 阻塞（`pstate=2`, sepc=0x80411f0e, nx=-1），**没有任何 `[rd] fd=3`**。
   即脚本被打开后立刻关闭、ash 转去读控制台。需查 ash `procargs()`/`setinputfile()`
   （`shell/ash.c:14526+`）在这条路径上为什么 close 掉脚本 fd——尚未定论，不要凭猜改。
2. **`<` / `>` 重定向坏**：`cat < readme.txt` 读的是控制台并把喂进去的行吞掉（`/tmp/run54.log`）。
   挡住了"重定向/管道形态"的探测。
3. `head -n 2`、`basename`、`seq` 的具体失效原因未定（见 C 节现象）。
4. libc 不传播 `errno`（`libc/sys.c` 的 wrapper 直接返回负值）→ 用户层错误文案失真。
5. libc `vformat` 不支持 `%Lf`（`seq`）；`SYS_IOCTL(29)`/`SYS_LSEEK(62)`/`SYS_KILL(129)`/
   `SYS_UNAME(160)`/chdir 未实现，libc 的假 `lseek()` 静默返回 off（对 `tail` 是错的）。
6. 干扰噪声 `SIG0`：来自 libc `strsignal()`（`libc/extra.c:240-257`），被 ash 的
   `WTERMSIG`/`strsignal` 作业状态路径（`shell/ash.c:4281/4291`）调到；用户已同意先搁置。
7. `envp=NULL`：环境变量传不进子进程（`libc/crt0.S` 也没把 a2 存进 `environ`）。

**已实现的 syscall**：WRITE 64, READ 63, GETPID, GETPPID, EXIT 93/EXIT_GROUP 94, SCHED_YIELD,
CLONE_FORK 220, EXECVE 221, PIPE2 59, BRK 214, MMAP, WAIT4 260, OPENAT 56, CLOSE 57, DUP3,
UNLINKAT 35, MKDIRAT, RENAMEAT, GETDENTS64, NEWFSTATAT, CLOCK_GETTIME。
日志里大量 `sys 214` 是 malloc 的 brk 试探，不是错误。非 cause=8 的异常按 `128+cause` 终止该进程。

---

## E. 失败/弯路记录

- 把 argv 写进 `p->frame_sp` 指望 exec 后生效：被 `trap_dispatch` 的 `p->frame_sp = frame_sp`
  覆盖（这就是本轮修掉的 bug）。
- `load_elf_slot` 用 slot 物理地址当 `stack_top`：slot>0 落在 U=0 identity 页（旧日志里的
  `stack_top=0x80bff000`），语义上错，只是当时恰好没被解引用所以没炸。
- 用 `head -c` 判断 head 可用性：选项本身非法（无 FANCY_HEAD），结论无效，须用 `head -n`。
- 用喂 stdin 的交互式会话做批量探测：受 stdin 时序耦合，改成"每 boot 一条命令"的并行探测才稳。

---

## F. 下一步（按序）

1. 查 `sh applets.sh` 的 `open→close→read(0)`：读 ash `setinputfile()`/`procargs()` 源码定位为什么
   脚本 fd 被关，修好后跑完整 `sh applets.sh` 探测，用 `@@BEGIN/@@RC` 解析器产出
   26 个 applet 的 works / broken / hung 表（`echo`/`read`/`yes` 必须排除：它们读控制台或永不退出）。
2. 修 `<`/`>` 重定向（`ash.c` 的 redirection → open，内核侧 OPENAT flags/creat 语义）。
3. 修 libc `errno` 传播与 `vformat` 的 `%Lf`；再处理 `SIG0` 噪声。
4. 回归：`./test.sh` 全套 + 不带 busybox 的内核 shell 启动路径（确认老的
   `trap_handler`/`g_next_sp`/`g_next_satp` 发布路径仍工作）+ `make BOOT_IMG=busybox.elf` 的
   `echo/pwd/ls/cat` 验收。

## G. 已知缺口（不伪造、不禁用功能）

- 信号：libc 本地表，内核无异步派发，`kill()` 是显式 TODO stub。
- 管道 EOF 语义：读端在写端退出后阻塞，现靠 deadlock 检测兜底，真实修复需 fd 引用计数。
- `INIT_ENV` 环境页未接 `environ`（README 已记录），ash 环境为空但可运行。
- ramfs 文件：`hello.elf fact.elf sum.bas count.bas gosub.bas busybox.elf argtest.elf fmttest.elf
  applets.sh readme.txt`（readme.txt 118 B，以 `Welcome to miniOS!` 开头）。
- 所有改动尚未提交（工作目录不是 git 仓库）。

---

## H. 2026-12-23 后续：层级文件系统 / GUI（已实测）

- **层级 inode 文件系统**（`kernel/ramfs.c` + `kernel/proc.c`）：`MAX_INODES=256`、root inode 1、
  parent 链接；`mkdir aaa; cd aaa; pwd` → `/aaa`，`cd ..` → `/`，嵌套 `echo > inner.txt` /
  `ls` / `cat aaa/inner.txt` 均通过；`tests/ramfs_test.c` 157 checks PASS。
- **权限/多用户**：per-inode mode/uid/gid、`ramfs_perm_check`、`SYS_CHDIR/GETCWD/FACCESSAT/
  FCHMOD/FCHMODAT/FCHOWN/FCHOWNAT/GETUID/GETEUID/GETGID/GETEGID/SETUID/SETGID/UMASK` 已实现。
  注意 `chmod` 不在 26 个 applet 里（`sh: chmod: Success` 是 applet 缺失，非 FS 故障）。
- **PATH**：内核 env 与 libc `execvp` 默认改为 `PATH=.:/:/bin`；`execvp` 真正按 PATH 搜索；
  `CONFIG_BUSYBOX_EXEC_PATH="/busybox.elf"` 修复 `cd` 后 `cat` 找不到。
- **`sh applets.sh` 回归**：80 `@@BEGIN` / 65 `@@RC` / `@@SURVEY-END`；非 0 的 RC 均为预期
  （`cat-missing`/`false-cmd`/`ls-missing`/`ls-after-rm`/`bracket-false`/`which-*` 为 1，
  `shell-c-status` 为 7）。
- **GUI**（`kernel/gui.c`，`gui`/`desktop` 命令）：串口 TUI 桌面——菜单栏、文件管理器
  （浏览目录/读文件）、终端（复用 `shell_run_line`）、计算器（`12+3*4=24`）、About。
  实测通过。无 framebuffer：QEMU `virt` 默认 DTB 无 GPU；`virtio-gpu`/`ramfb` 需 PCI ECAM
  扫描 + virtqueue 驱动，故先做 TUI 版，图形 framebuffer 驱动列为后续。
- **framebuffer GUI（已实测）**：legacy virtio-MMIO 驱动（`kernel/virtio.c` /
  `virtio_gpu.c` / `virtio_input.c`，`-device virtio-gpu-device -device virtio-tablet-device`）。
  关键修复：ring 内存须 4096 对齐（PFN 丢低 12 位）、`QUEUE_NUM` 须在
  `QUEUE_ALIGN`/`QUEUE_PFN` 之后写、`TRANSFER_TO_HOST_2D` 后再 `FLUSH`。
  Cocoa 下显示 1280×800（上限 1024×768），`screendump` 可见菜单/桌面/图标；
  QEMU monitor `mouse_move`+`mouse_button` 点击 File Manager 图标打开窗口。
  `kernel/gui.c` 已改为 framebuffer 桌面（文件管理器、终端、计算器、About，
  鼠标拖动窗口、串口键盘）。
- **仍未完成**：异步信号 handler 派发（`sig_handler` 已记录，`deliver_pending` 只处理致命
  默认动作）；`kill -l` 已能输出信号表。
- 回归：默认 `make` + `./test.sh` → `ALL PASS`；`make BOOT_IMG=busybox.elf TRACE=1` → `MAKE_EXIT=0`。

## I. 2026-12-28：磁盘 FS 持久性与 GCC 全链打通（已实测）

- **持久性修复**：`ramfs_init` 用 `!ok` 判 `blk_read`（成功返回 `0`）导致每次开机格式化；改 `ok != 0` 后 `printf ... > persist.txt` 跨重启存活（17 文件）。RAM 后端（宿主测试）仍每次格式化（`!blk_virtio` 分支），宿主测试 `157 checks, 0 failures`。
- **`dir_add` 缩短 bug**：只在上一条目保留自身最小 `dirent_len` 且仍有余量时缩短（`last_rec >= dirent_len(last_nl) + dirent_len(nl)`），否则开新块。
- **`as` 重链**：`build/as.elf` 原入口 `0x10158`（link-space，未重映射）；在 `gas/` 用 `make as-new LIBS=startup_as.o LDFLAGS='-static-libstdc++ -static-libgcc -Wl,-Ttext=0x80401000 -Wl,-e,_start'` 重链（first LOAD `0x80400000`），`ld` 已是同样布局。之后 `gcc -c` 的 `as` 退出 0。
- **GCC 全链**：`gcc -nostartfiles -nostdlib -Wl,-e,_start test2.c -o test2`（`test2.c` 自带 `_start` 调 `main` 后 `ecall` SYS_EXIT），`./test2; echo rc=$?` → **`rc=42`**（cc1/as/ld 均退出 0）。默认 `gcc test.c -o test` 仍因缺 `crt0.o`/`crtbegin.o` 失败（driver 默认添加），属预期 freestanding 限制。
- **`docs/`** 已创建：`kernel.md`、`filesystem.md`、`libc.md`、`gui.md`、`busybox.md`、`gcc-port.md`、`build-test.md` 与索引 `README.md`。
- 回归：`make test` → `ALL PASS`；`make BOOT_IMG=busybox.elf TRACE=1` → `MAKE_EXIT=0`。

## J. 2026-12-29：普通 `gcc` 全链打通（已实测）

- **内核纯化 + 磁盘镜像**：`kernel.elf` 约 91 KB 纯内核；`build/disk.img`（128 MiB，ext2 风格，
  `tools/mkdisk.py` 宿主构建）装 busybox/gcc/cc1/as/ld 与 sysroot；`load_elf_slot_from_ino` 流式
  加载（4096 字节块）。双间接、16 块位图、`FS_MAX_FILE` 70 MiB；`INODE_SIZE` 用 `sizeof` 修复。
- **`strncasecmp` 边界修复**：前 `n` 字符相等应返回 0（`gas` `%hi`/`%lo` 解析依赖此）。
- **`strtol` base 16 跳过 `0x` 前缀**：否则 `ld -Ttext=0x…` 报 `invalid hex number`。
- **默认 `gcc` 用 `medany`**：`HI20` 有符号 20 位上限使 `0x80400000` 绝对地址溢出，故把
  `-mcmodel=medany` 烤进 `*cc1_options` spec（PC 相对寻址，链接基址无关），并把补丁后的
  `specs`（含插件调用移除）装入磁盘。实测：`gcc --version` → `gcc (GCC) 15.2.0`；
  `gcc hello.c -lc -o hello` → `gcc_rc=0`，`./hello` 输出 `hi`、`rc=7`；
  `gcc test.c -o test` → `gcc_rc=0`，`./test` → `rc=42`。
- **诊断清理**：`tc-riscv.c`/`bfd/archive.c` 的 `DBG` 打印、`kernel/proc.c` 的 `[s0]`/`trace2`/
  `[rd]` 诊断、`startup.c` 的 `PH`/`STARTUP` 打印与 `riscv.cc` 的 `DEBUG nregs` 均已移除；
  `xgcc`/`cc1`/`as`/`ld` 用当前 `libc.a` 重新强制重链（`init_array`：xgcc `0x806ee000`、
  cc1 `0x843395c8`）。
- 回归：`make` → `MAKE_EXIT=0`；`./test.sh` → `ALL PASS`；`make BOOT_IMG=busybox.elf TRACE=1`
  → `MAKE_EXIT=0`，`echo hello`/`pwd`/`ls`/`cat readme.txt` 正常。

## K. 2026-12-29：默认 BusyBox、单镜像引导、GUI 输入修复、编辑器（已实测）

- **默认 shell = BusyBox**：`shell_boot()` 无条件调用 `proc_boot()`（默认 `busybox.elf`，
  `ash` 为 PID 1）；磁盘缺失时 `proc_boot` 回落 `shell_loop()`。`test.sh` 改为 busybox
  命令集 → `ALL PASS`。
- **单镜像引导**：`tools/mkboot.py` 把 `kernel.elf` + `disk.img` 打包为 `build/miniOS.img`
  （`MINIOSIM` 头 + 两个长度）；`tools/boot.py` 解包并启动 QEMU；`make boot` 目标。
  实测：`make build/miniOS.img` → 134305408 字节，`--extract` 正确解出两部分。
- **GUI 输入修复**：根因是 `mu_begin` 重置 `key_pressed`/`input_text`/`mouse_pressed`，
  而 `gui_loop` 在 `draw_frame` 前喂事件（全部丢失）。改为待处理队列在 `mu_begin`
  与 `draw_ui` 之间 flush。菜单栏改为可点击（`menu_id_at` 命中区：File→文件管理器、
  Help/miniOS 7→About、Calculator→计算器，悬停高亮）。screendump 实测渲染正常。
- **编辑器**：`programs/editor.c`（nano 式精简版，`build/editor.elf`，磁盘含 `editor`
  硬链接别名）：插入/退格/回车、方向键/Home/End/Delete、Ctrl-K 删行、Ctrl-S 保存、
  Ctrl-Q 放弃。实测：`editor test.txt` 输入 `hello` 后 Ctrl-S，`cat test.txt` 显示 `hello`。
  （此后用户认为不可用，改用现成的 `kilo`，见 L 节。）

## L. 2026-12-29：换用现成编辑器 kilo（已实测）

- **kilo**（antirez/kilo，BSD 2-Clause，1308 行，nano 风格，Ctrl-S/Ctrl-Q/Ctrl-F）
   vendored 到 `vendor/kilo/kilo.c` + `LICENSE`；`build/kilo.elf`，磁盘含 `kilo` 别名。
- **raw 模式支持**：内核新增 `p->tty_raw` 与 `SYS_IOCTL`（TCGETS/TCSETS/TIOCGWINSZ）；
  raw 模式下 `do_read` 逐字节立即返回（无回显、无行纪律）；`libc/ioctl.c` 经
  syscall 29 转发，`tcgetattr`/`tcsetattr` 走 ioctl。`libc` 补 `getline`，`fopen`
  失败时设置 `errno`（否则 kilo 误判 `errno != ENOENT` 而退出）。
- 实测：`kilo test.txt` 输入 `hello` 后 Ctrl-S、Ctrl-Q，`cat test.txt` 显示 `hello`；
  `./test.sh` → `ALL PASS`。

## M. 2026-12-29：性能诊断（fork 为主瓶颈）

- **实测**：启动 0.07 秒；`echo` 秒回；但 `ls`/`gcc --version`/`fact.elf` 各约
  1.8–2.0 秒。诊断内核定位：单次 `fork` 耗时 1.72 秒——`SYS_CLONE_FORK` 把整个
  80 MiB 窗口 `memcpy`。`blk_wait` 每次只转 ~8 千次（磁盘请求本身很快）。
- **磁盘优化（保留）**：virtio-blk 一次请求多扇区（最多 7 块/16 描述符上限）；
  `ramfs_read_at_ino` 批量连续块；`map_block` 间接块缓存（单/双间接）。
- **fork 部分复制（已修复）**：`brk`/`frame_sp`/`stack_top` 都是窗口地址，
  `pbase`/`cbase` 是物理基址——按窗口偏移复制 `[0, brk)`（镜像+堆）、
  `[mmap_next, heap_top)`（mmap 区）、栈顶 1 MiB（整个活调用栈），并把
  子进程 `a0=0` 写在窗口偏移 `frame_sp - PROC_VA_BASE` 处。早期失败是
  把 `brk` 偏移误用于 `memcpy` 起始地址（复制了 `[brk, 2·brk)`）和
  栈只复制 `frame_sp-4096`（漏深栈）。
- **实测**：`ls` 1.77 秒 → 0.04 秒；`gcc --version` 1.9 秒 → 0.11 秒；
  `fact.elf` 0.06 秒。回归：`make` → `MAKE_EXIT=0`；`./test.sh` → `ALL PASS`；
  `gcc hello.c -lc -o hello` → `gcc_rc=0`，`./hello` 输出 `hi`、`rc=7`。

## N. 2026-12-29：删除图形界面

- 删除：`kernel/gui.c`、`kernel/virtio_gpu.c`、`kernel/virtio_input.c`、
  `kernel/microui_compat.c`、`vendor/microui/`、`docs/gui.md`。
- `Makefile` 不再编译 gui/microui/virtio_gpu/virtio_input；
  `virtio_init_all()` 只初始化 virtio-blk；`main()` 直接 `shell_boot()`；
  `shell.c` 删除 `gui`/`desktop` 命令；`main.c`/`miniOS.h` 删除
  `fb_capture` 终端捕获；`virtio.h`/`miniOS.h` 删除 GPU/鼠标声明。
- 回归：`make` → `MAKE_EXIT=0`；`./test.sh` → `ALL PASS`。

## O. 2026-12-30：第一批 applet 与 IPv4/plain HTTP

- 第一批通用 applet 和 `ifconfig`/`ping`/`wget` 已构建；`curl` 作为最小 plain-HTTP 用户程序加入磁盘列表。
- 网络路径为 legacy virtio-net → lwIP `NO_SYS=1` raw API → kernel socket/fd → 调度器轮询；静态 IPv4/DNS 配置见 `docs/network.md`。
- 清理临时 virtio-net/socket Trace 后重建并复测：`ifconfig`、`ping`、numeric `wget`/`curl`、DNS `curl` 及 socket dup/fork/poll/timeout 自测均通过。
- 最终 `TRACE=0` 构建通过；使用临时最小回归磁盘运行 `./test.sh` → `ALL PASS`（含 RAMFS TEST PASS）。
- 完整 `build/disk.img` 仍被缺失的 GCC cross-build artifact（首先是 `gcc-port/gcc_cross_build/gcc/xgcc`）阻断，尚未声称完整磁盘构建成功。

## P. 2026-12-31：BusyBox 网络 applet 可用性

- 重新生成 BusyBox 配置，确认 `PING`、`WGET`、`IFCONFIG` 和 `FEATURE_IFCONFIG_STATUS` 均为 `y`；`make build/busybox.elf` 构建成功。
- 在 `kernel/main.c` 启动路径增加最小 `/proc/net/dev`，消除 `ifconfig` 的 `/proc/net/dev: ENOENT` 警告；接口地址和标志仍由网络 ioctl 提供，统计计数目前为占位零值。
- `make build/kernel.elf` 构建成功。使用临时 raw 磁盘和本地 HTTP 服务实测：`ifconfig`、`ifconfig en0 down`/`up`、数字与 DNS `ping`、数字与 DNS `wget`、`curl` 均通过。
- 完整 GCC/sysroot 磁盘镜像仍未生成，网络验收使用临时最小磁盘，不代表完整 `make` 已通过。
