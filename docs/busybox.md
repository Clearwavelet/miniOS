# BusyBox 1.36.1（ash）作为 PID 1

- 配置：`configs/miniOS_defconfig`，`SH_IS_ASH=y`、`CONFIG_HUSH=y`、`FEATURE_SH_*`/`ASH_*` 开启；`CONFIG_BUSYBOX_EXEC_PATH="/busybox.elf"`；`FEATURE_SH_STANDALONE=1`（ash 命中 applet 后 `execve("busybox.elf", ...)` 自我重执行）。
- 构建：`make BOOT_IMG=busybox.elf`（`build/.trace`/`build/.boot_img` stamp 必须是规则的最后一个前置依赖）；`$(BUILD)/busybox.elf` 依赖 `libc/include/*.h`，头文件变更会重编全部 `*.o`；`libc.a` 更新时 BusyBox 链接产物强制 relink。
- 内核环境：`PATH=.:/:/bin`，`execvp` 真正按 PATH 搜索；`crt0.S` 把 `a2` 存入 `environ`。
- 基础 26 个 applet：`cat date dirname echo env false head hush kill ls mkdir printenv pwd rm seq sh sleep tail test touch true uname wc which yes`。
- 第一批通用 applet 另增：`CP MV CHMOD CHOWN RMDIR STAT CUT SORT UNIQ TR PRINTF TEE OD HEXDUMP XXD STRINGS BASE64 MD5SUM SHA1SUM SHA256SUM CMP DIFF`。
- 网络 applet：`ifconfig ping wget`；`curl` 为独立用户程序。当前仅 IPv4/plain HTTP，regex 相关工具尚未开放。
- `sh applets.sh` 探测：80 `@@BEGIN` / 65 `@@RC` / `@@SURVEY-END`；非 0 的 RC 均为预期（缺失文件、false 命令等）。
- `chmod` 不在 26 个 applet 内（`sh: chmod: Success` 是 applet 缺失，非 FS 故障）。
- `fcntl`/`dup`：真实 `SYS_FCNTL`（25）/`SYS_DUP`（23），`fdent.cloexec`，`F_DUPFD`/`F_DUPFD_CLOEXEC`（51），`SYS_EXECVE` 成功时关闭 cloexec fd。
- 已知缺口：异步信号 handler 派发未实现（`sig_handler` 已记录，致命默认动作终止进程）；进程组 stub。
