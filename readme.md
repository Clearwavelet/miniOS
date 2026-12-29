# miniOS — RISC-V 玩具操作系统（交接文档）

> 本文件用于跨会话交接。**上次更新：本次会话结束时。**
> 阅读顺序：`当前状态` → `本会话修复的真实 bug` → `未解决 / 下一步` → 其余为背景资料。
> 约定：中文解释 + 英文代码。工程规则见 `AGENT.md`（编译一次取首个错误、QEMU 必须设 timeout、不要无脑重试 make）。

---

## 当前状态（全部为本次会话实测结果）

| 项目 | 命令 | 结果 |
|---|---|---|
| 构建 | `make clean && make` | 通过；`nm build/kernel.elf \| grep _start` → `T _start` |
| 全量回归 | `./test.sh` | **ALL PASS**（含 `ok : RAMFS TEST PASS`） |
| 文件系统单元测试 | `./test.sh`（内部先跑）或 `cc -I kernel -std=gnu11 -O1 -w -o /tmp/t tests/ramfs_test.c && /tmp/t` | **138 checks, 0 failures → RAMFS TEST PASS** |
| 默认启动 | `make run` | 内核自带 shell（`mini>`）正常：`ls/cat/run/basic/echo/rm` 均可用 |
| BusyBox 作为 PID 1 | `make clean && make BOOT_IMG=busybox.elf` 然后 `make BOOT_IMG=busybox.elf run` | **仍然失败**（hush/ash 崩溃，内核回落到内核 shell）；但本次会话新修的 malloc **还没真正进入 BusyBox 二进制**，见"下一步 1" |

一句话结论：**内核 + RAMFS + libc + 内核 shell + BASIC 是绿的；BusyBox 作为 PID 1 是红的，且它的红目前不能归因到已修好的任何一项。**

---

## 本会话修复的真实 bug（都有可复现证据）

### 1. RAMFS（`kernel/ramfs.c`）— 新写的宿主端测试当场抓出 5 个真实缺陷

先说明：上一轮摘要声称"RAMFS TEST PASS"是**不可靠**的——仓库里当时并没有可重复的 RAMFS 测试。本次新增 `tests/ramfs_test.c`（把 `kernel/ramfs.c` 直接编进宿主二进制，用真实 `kernel/miniOS.h` 的几何常量：`clusters=2029, root_entries=38`），第一次运行即 **10 项失败**，修完 **0 失败**。

修复内容：

1. **`ramfs_read_at` 部分读之后又从同一 cluster 的 0 偏移重读**
   非簇对齐的偏移全部读错（实测 offset 1/511/513/1023/1999 全错，0/512 对）。
   改为 `pos`（该 cluster 起始的字节偏移）单调推进的干净走查。
   **重要**：`exec` 加载 ELF 就是走 `ramfs_read_at`，这个 bug 直接影响用户程序加载。
2. **空文件用 `start = 0` 表示"无簇"，但簇 0 是真实簇**
   `alloc_cluster()` 第一个发出去的簇就是 0。空文件的 `start=0` 意味着它"拥有"簇 0：
   删除该空文件 → `free_chain(0)` 把邻居文件的簇链整条释放掉 → 数据损坏。
   修法：统一哨兵 `#define CHAIN_NONE 0xFFF`（同时是链尾标记）与 `#define NO_CLUSTER 0xFFFF`（分配失败值），
   `ramfs_write`（覆盖分支与新条目）、`free_chain`、`ramfs_read` 全部按哨兵处理。
3. **`ramfs_append_slot` 把"真的住在簇 0 的单簇文件"当成空文件**
   → 旧簇被孤立、文件起始内容丢失。
4. **`ramfs_append_slot` 在"最后一个簇正好写满"时从偏移 0 覆写**
   实测 512B + append 100B 的文件被写坏。修法：`fill = size % SECTOR_SIZE`，
   `fill == 0` 时先分配新簇再写。
5. **`ramfs_append_slot` 找链尾的循环对单簇链判定错误**（`have_last` 语义）。

### 2. libc 分配器（`libc/stdlib.c`）— 两个结构性错误（**已在内核里编译验证，未在 BusyBox 场景验证**）

- `malloc` 的复用分支**从不设置 `walk->inuse = 1`**：刚发出去的块在下次 `malloc` 眼里仍然是空闲的
  → 同一个内存被反复发出（堆别名）。
- 新簇是从 `walk - sizeof(struct chunk)` 切出来的；对**第一次分配**来说这个地址在 `heap_base` **之下**
  → 第 0 个簇的头部写在堆外面，之后每次走查都把"簇头部"读成第 0 簇的 payload；
  另外还在 `heap_end` 处/之上写了 tail 哨兵。
- 重写：`heap_grow()`（返回成功与否）、`malloc()`（走查边界检查 `walk+16+size <= end`、
  `inuse=1`、新簇切在旧 `heap_end`）、`free()`（先校验 chunk 真在堆内再解引用、向后合并、
  尾部空闲块用 `sys_brk` 归还）。

### 3. libc 缺函数原型（系统性问题，会影响 BusyBox 正确性）

方法：`nm build/libc/libc.a` 的实际被调用符号 vs `libc/include/*.h` 全量比对。
BusyBox 调用的 263 个 libc 符号里 **51 个没有任何原型** → 编译器假定返回 `int`
→ `strerror/mempcpy/strdup/strndup/strpbrk` 这些返回指针的函数被截断成整数，
之后被 `free`/解引用/打印。已补原型：

- `libc/include/string.h`：`mempcpy` `strpbrk` `strdup` `strndup` `strerror`
- `libc/include/stdio.h`：`clearerr` `vprintf` `vasprintf`
- `libc/include/unistd.h`：`getppid` `chroot` `fchdir` `setuid/setgid/seteuid/setegid` `ttyname_r`
- `libc/include/stdlib.h`：`rand` `srand` `mkstemp`
- `libc/include/signal.h`：`raise` `sigsuspend`
- `libc/include/time.h`：`settimeofday`
- `libc/include/sys/stat.h`：`umask` `utimensat`
- `libc/extra.c`：`strerror` 返回类型改为 POSIX 的 `char *`；`settimeofday` 签名与原型对齐；加 `#include <time.h>`
- `struct timeval` 从 `<sys/time.h>` **移到 `<time.h>`**：原来它只在参数列表里第一次出现，
  那是一个该作用域内的不完整类型 → `conflicting types for 'settimeofday'`。

BusyBox 全量重编后剩下的 implicit-declaration 警告（`futimens tcflush alarm nanosleep initgroups
endgrent fseeko freopen alloca`）对应的函数**没有被真正调用**（`--gc-sections` 后 busybox.elf 里
没有这些符号，`nm` 已确认），属于无害噪声。

### 4. `getcwd(NULL, 0)`（`libc/sys.c`）

BusyBox ash 的 `getpwd()` 直接就是 `getcwd(NULL, 0)`（`shell/ash.c:2856`，源码注释
`/* huh, using glibc extension? */`）。原来我们直接把传入的 NULL 返回。已实现分配版本。

### 5. `kernel/trap.S` 不保存 `s0`

保存区把 `t0-t6` 存了两遍，`s0` 一个字节都没存。C trap handler 与所有 syscall helper 都可能用 `s0`，
用户程序只要在 syscall 期间把指针保存在 `s0`（libc 的 `fgets`/`fgetc` 正是如此）回来就拿到大话数据。
现 `sd s0,216(sp)` / `ld s0,216(sp)`（帧大小不变，多余槽写 0）。

### 6. `[proc-trap]` 现场信息（`kernel/proc.c`）

现在打印 `epc stval ra sp a0 a1 a2`。定位方法（本会话反复用到）：

```sh
riscv64-elf-nm -n build/busybox.elf | awk '$1 <= "0000000080413320"' | tail -3   # epc 落在哪个符号
riscv64-elf-objdump -d --start-address=0x804027d4 --stop-address=0x804028b0 build/busybox.elf
```

### 7. 构建系统两个坑（这两个坑会让"修了但没生效"）

- **`EXTRA_CFLAGS='-DMINIOS_BOOT_IMG="busybox.elf"'` 这个写法是坏的**（旧 README 里就是这么写的）：
  recipe 的 shell 把引号吃掉 → GCC 收到 `-DMINIOS_BOOT_IMG=busybox.elf` →
  `error: 'busybox' undeclared`。而且命令行传 make 变量**不会让已构建的 main.o 失效**，
  于是"打开 BusyBox"实际上什么都没变。
  现改为：`make BOOT_IMG=busybox.elf`（`CFLAGS += -D'MINIOS_BOOT_IMG="$(BOOT_IMG)"'`），
  并把取值写进 stamp 文件 `build/.boot_img`，`build/main.o` 依赖它 —— 取值真的变了才重编。
  实测：编译行里出现 `-D'MINIOS_BOOT_IMG="busybox.elf"'`，hush 确实作为 PID 1 启动。
- **`build/busybox.elf` 一直在复制陈旧的链接结果**：BusyBox 自己的 make 只认自己的 .o，
  我们的 `libc.a` 变了它仍说 `busybox_unstripped` 是最新的，recipe 就 `cp` 了旧二进制。
  证据：新编译的 `build/libc/stdlib.o` 里 `malloc→free` 相距 **340** 字节，
  而 `build/busybox.elf` 里是 **308** 字节 → 链进去的还是旧分配器。
  已加守卫：`libc.a` 比 `busybox_unstripped` 新就删掉链接产物强制 relink（实测打印
  `RELINK busybox …`，`free` 从 `0x8041331e` 移到 `0x80413326`，距离变 316）。
  **结论：本次会话之前所有"BusyBox 崩溃地址"的证据，都是在没带新 libc 的二进制上取的。**

---

## BusyBox 崩溃：已确认的定位（不依赖旧摘要，全部本会话重新查证）

现象（`make clean && make BOOT_IMG=busybox.elf`，喂入几条命令）：

```
[proc-trap] cause=5 pid=1 epc=0000000080413320 stval=00000000000000f0
            ra=0000000080402888 sp=00000000807fec60
            a0=0000000000000100 a1=0000000080422020 a2=0000000080422022
[boot] PID 1 (hush) exited, code 133 -> kernel shell
```

已核实的链条（`nm -n` + `objdump -d` + BusyBox 1.36.1 源码 `/private/tmp/busybox-1.36.1`）：

1. BusyBox 的 shell applet "hush" 实际编译自 **`shell/ash.c`**（不是 `shell/hush.c`）。
2. `epc` 在 `free+0x2`（`free` 起于 `0x8041331e`）；`ra` 在 `setpwd+0xb4`（`setpwd` 起于 `0x804027d4`）。
3. 出错调用是 `shell/ash.c:2863 setpwd(const char *val, int setold)` 里的
   `if (oldcur != dir && oldcur != nullstr) free(oldcur);`，
   其中 `oldcur = curdir`，而 `curdir == 0x100`（一个被当作指针的小整数）。
   我们的 chunk 头部是 16 字节，所以读头部就是 `stval = 0x100 - 16 = 0xf0` → `cause=5` Load access fault。
4. 结构体偏移与反汇编完全对上（`shell/ash.c:408-425`）：`globals+40 = curdir`、
   `+48 = physdir`、`+92 = nullstr[1]`、`+72 = INT_OFF 计数器`。
5. 触发路径是 ash 启动段 `shell/ash.c:14510-14517`：
   `p = lookupvar("PWD"); … setpwd(p, 0);`，其中 `getpwd() = getcwd(NULL, 0)`。
6. `0x100` 出现在指针槽里，形状正是"分配器的 chunk size/inuse 字写进了别的对象"，
   与本会话修掉的 malloc 别名 bug 一致 —— **但这一点尚未证实**：上面这些地址来自的还是旧 libc 链接的二进制。

---

## 未解决 / 下一步（按优先级，第 1 步没做完之前别碰第 2 步之后）

1. **用真正 relink 过的 BusyBox 重跑一次**（上一步刚加好 relink 守卫，最后一次运行被中断，没有结论）：
   ```sh
   make clean && make BOOT_IMG=busybox.elf
   python3 /tmp/feed.py "echo hi" "ls" | timeout 18 qemu-system-riscv64 -machine virt \
       -display none -serial stdio -monitor none -bios none -kernel build/kernel.elf -m 128M
   ```
   （`/tmp/feed.py` 见文末"喂 stdin 的办法"；若不存在就照那段三行 python 重建。）
   只需看崩溃签名是否变化（`epc` 是否还在 `free`、`ra` 是否还在 `setpwd`、`a0` 是否还是 `0x100`）。
2. **给分配器加"运行在 miniOS 里"的回归测试**（现在只有宿主端 RAMFS 测试，分配器没有任何测试）：
   新建 `programs/heaptest.c`：大量 malloc 检查指针互不重叠、写入 pattern 后再全部读回校验、
   free/realloc 之后旧数据不被踩。需要改 4 处：Makefile 规则 + `tools/mkbin.py` 的 blob 列表
   + `kernel/miniOS.h` 的 `extern const uint8_t *const *_start/_end` + `kernel/ramfs.c install_default_files()`，
   最后在 `test.sh` 里加一条 `check`。（顺手可把 blob 名单改成表驱动，避免每加一个程序改四处。）
3. **给分配器加宿主端测试** `tests/heap_test.c`：把 `libc/stdlib.c` 编进宿主二进制，
   用静态数组伪造 `sys_brk`；注意用 `-Dmalloc=mmalloc -Dfree=mfree …` 避免和宿主 libc 撞符号，
   然后照 `test.sh` 里 RAMFS 那段接进去。
4. **如果 BusyBox 仍然崩**：剩余嫌疑，按值得查的顺序
   - `environ` 从来没有从内核传的环境接上：`libc/extra.c` 里 `environ` 起始为 NULL，
     内核 `INIT_ENV`（`kernel/proc.c`）那页没人读 → ash 的 `lookupvar("PWD")`/env 导入看到空环境。
     这是明确的已知缺口，不是猜测。
   - 堆上限：`kernel/proc.c` 里 `p->heap_top = p->stack_top - 0x80000`（512 KB，之前为 hush 调大过）
     与 BusyBox 的实际胃口/`sys_brk` 夹紧行为。
   - BusyBox applet 需要的 syscall/stub 缺失（`libc/bbstubs.c` 是本项目的 stub 汇聚点）。
5. **`install_default_files()` 硬编码 blob 名**（`kernel/ramfs.c:389+`）：新增用户程序要改四处，容易漏。

---

## 测试与手动运行

```sh
make clean && make          # 构建全部（内核 + 用户程序 + BusyBox 可选）
./test.sh                   # 全量回归：先跑宿主端 RAMFS 单元测试，再跑 QEMU 冒烟测试
make run                    # 交互内核 shell（退出 QEMU：Ctrl-A x）
make BOOT_IMG=busybox.elf run   # BusyBox hush 作为 PID 1（当前仍崩，会回落内核 shell）
make debug                  # gdb
```

`tests/ramfs_test.c` 单独跑：

```sh
cc -I kernel -std=gnu11 -O1 -w -o /tmp/ramfs_test tests/ramfs_test.c && /tmp/ramfs_test
```

**喂 stdin 的办法**（QEMU 的 NS16550 FIFO 只有 16 字节，一次性 pipe 会丢输入；
`test.sh` 内部已经用逐字符 2ms 的方式）：

```python
# /tmp/feed.py
import sys, time
time.sleep(0.3)
for ln in sys.argv[1:]:
    for ch in ln + "\n":
        sys.stdout.write(ch); sys.stdout.flush(); time.sleep(0.002)
```

注意：QEMU 会话靠 `timeout` 结束（内核 `reboot` 只是 `wfi` 死循环），**任何 QEMU 命令都要带 timeout**。

---

## 目标

在 RV64 bare-metal（QEMU virt，`-kernel` 直接加载 ELF）上实现：RAM 文件系统（FAT 式）、
ELF64 加载器、交互式 shell、BASIC 解释器（文件 + 交互模式），以及可选的 BusyBox 作为 PID 1。

约束：freestanding C 内核（无 libc）、machine mode、轮询 trap（无中断）、UART 16550A @ `0x10000000`。

## 工具链（已验证可用）

- `/opt/homebrew/bin/riscv64-elf-gcc`（注意：**不是** `riscv64-unknown-elf-gcc`）
- CFLAGS 关键项：`-mcmodel=medany -mabi=lp64 -march=rv64imac_zicsr`
- `riscv64-elf-nm` / `riscv64-elf-objdump` 是本项目最主要的调试手段（崩溃地址 → 符号 → 反汇编）
- BusyBox 源码树：`BBTREE ?= /private/tmp/busybox-1.36.1`，最小配置 `configs/miniOS_defconfig`

## 目录结构

```
kernel/    start.S main.c ramfs.c shell.c basic.c elf.c proc.c trap.S miniOS.h include/
libc/      crt0.S sys.c stdlib.c extra.c bbstubs.c dir.c ioctl.c libgen.c mman.c
           passwd.c poll.c resource.c setjmp.c signal.c sscanf.c statfs.c mathf.c
           fnmatch.c getopt.c alloca.c time.c include/
programs/  hello.c fact.c lctest.c argtest.c fmttest.c sum.bas count.bas gosub.bas
           start.S programs.lds
tools/     mkbin.py            # 把用户程序/脚本嵌进内核镜像
configs/   miniOS_defconfig    # BusyBox 最小配置
tests/     ramfs_test.c        # 宿主端文件系统单元测试（test.sh 会自动跑）
Makefile   test.sh  AGENT.md  NOTES.md
```

## 内存布局

- `PROC_VA_BASE = 0x80400000`，`PROC_SIZE = 4MB`（用户进程镜像）
- `p->stack_top` 往下 `0x80000`（512 KB）是 `heap_top`（为 BusyBox hush 调大过）
- RAM disk：`DISK_SECTORS=2048`（1 MB），`SECTOR_SIZE=512`，`MAX_FILE_SIZE=256 KB`，
  `MAX_FILENAME=32`；ramfs 内部 `FAT_SECTORS=16`、`ROOT_ENTRIES=38`（目录项 `sizeof` = 40 字节）

## 系统调用约定（用户程序）

`a7` = 调用号，`a0..` = 参数，返回值在 `a0`。用到：`SYS_READ 63`、`SYS_WRITE 64`、
`SYS_EXIT 93`、`SYS_BRK`、`SYS_EXECVE`、`SYS_WAIT4` 等（号码在 `kernel/miniOS.h`）。
`argc/argv` 通过 `a0/a1` 传入 `_start`。

## 已知的小限制（可接受，除非要求修）

- `reboot` 命令只是 `wfi` 死循环（QEMU virt 无 reset 设备），提示 Ctrl-A x。
- BASIC 无运算符优先级（`+ - * /` 同级左结合）、无数组，变量名 A..ZZ。
- RAM disk 重启即清空（设计如此）；`MAX_FILE_SIZE` 256 KB，整盘 1 MB。
- `libc/extra.c` 里有若干"返回 0 的假成功"stub（例如 `chdir` 恒成功：单根 ramfs）。
- 内核传给进程的 `INIT_ENV` 环境页目前没有接到 libc 的 `environ`（见"下一步 4"）。
- BusyBox 里那些未被调用的 implicit-declaration 警告仍在（gc-sections 掉了，无害）。

## 关键设计决策备忘

- 所有 trap 留在 machine mode（`medeleg = mideleg = 0`，`mie = 0`），轮询 ecall。
- 用户程序退出时**不能**走 `trap.S` 的寄存器恢复路径（栈已切换），必须在 `trap_handler` 里
  直接 `mret` 到 `enter_user` 存的 resume 点；`enter_user` 把 `sp/ra` 存进
  `g_kernel_sp/g_kernel_ra`，resume 地址存进 `g_kernel_resume`。
- 默认 PID 1 是内核 shell；BusyBox 作为 PID 1 是显式 opt-in（`make BOOT_IMG=busybox.elf`）。
  `proc_boot()` 回落条件是 `if (pid <= 0)`（原来写成 `!pid`，PID 0 在内核里不存在，条件恒真，
  导致 `shell_boot()` 被调用两次、把 init image 又跑一遍）。
- ramfs 的"无簇"必须用哨兵而不是 0：**簇 0 是合法簇**（`CHAIN_NONE 0xFFF` / `NO_CLUSTER 0xFFFF`）。
- 分配器的每个 chunk 头部必须在 `[heap_base, heap_end)` 内部，且分配时必须立刻 `inuse = 1`。
- 改了 `libc.a` 一定要确认 BusyBox 真的 relink（看 `nm` 里 `malloc→free` 的字节距离是否变化）。

## 本会话改动过的文件

```
kernel/ramfs.c        CHAIN_NONE/NO_CLUSTER 哨兵、ramfs_read_at 重写、ramfs_append_slot 重写
libc/stdlib.c         heap_grow / malloc / free 重写
libc/sys.c            getcwd(NULL,0) 分配版本
libc/extra.c          strerror 返回 char*、settimeofday 签名、#include <time.h>
libc/include/string.h stdio.h unistd.h stdlib.h signal.h time.h sys/stat.h   补原型；struct timeval 移到 time.h
kernel/trap.S         保存/恢复 s0
kernel/proc.c         [proc-trap] 打印 ra/sp/a0-a2（早前调大 heap_top 到 512 KB）
kernel/main.c         shell_boot()/MINIOS_BOOT_IMG、回落条件 pid <= 0
Makefile              BOOT_IMG 开关 + build/.boot_img stamp + BusyBox relink 守卫
tests/ramfs_test.c    新增（138 checks）
test.sh               接入宿主端 RAMFS 测试
```
