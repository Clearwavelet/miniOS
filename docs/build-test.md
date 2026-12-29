# 构建与测试

## 构建
```sh
make                        # 默认内核 shell（无 BusyBox）
make BOOT_IMG=busybox.elf  # BusyBox 作为 PID 1
make BOOT_IMG=busybox.elf TRACE=1   # 带诊断打印
```
- 必须查 `MAKE_EXIT=0`（`echo $?` 在管道后无效，用 `make ...; echo MAKE=$?`）。
- `build/gcc.elf`/`build/cc1.elf`/`build/as.elf`/`build/ld.elf` 无 Makefile 规则，须手动 `riscv64-elf-strip` 后再 `make`。
- `build/disk.img` 由 `dd` 生成 8 MB 零文件（`make` 目标）。

## 运行
```sh
make run      # 内核 shell；退出 QEMU：Ctrl-A x
make test     # QEMU 冒烟 + 宿主 FS 单元测试
```
`run`/`test`/`debug` 均挂 `-drive id=drive0,file=build/disk.img,format=raw,if=none -device virtio-blk-device,drive=drive0`，`-m 512M`。

## 单条命令测试
```sh
python3 /tmp/feed5.py | timeout 150 qemu-system-riscv64 -machine virt -display none \
  -serial stdio -monitor none -bios none -kernel build/kernel.elf -m 512M \
  -drive id=drive0,file=build/disk.img,format=raw,if=none -device virtio-blk-device,drive=drive0 \
  > /tmp/q_NAME.log 2>&1
```
- `feed.py`（2s 等待）偶尔丢输入；`/tmp/feed5.py`（5s 等待）更可靠。
- `QEMU_EXIT=124`（timeout）是预期正常结局。
- NS16550 FIFO 只有 16 字节，喂输入须逐字符间隔 2ms。

## 回归结果（实测）
- `make BOOT_IMG=busybox.elf TRACE=1` → `MAKE_EXIT=0`。
- `make test` → `ALL PASS`（含 `RAMFS TEST PASS`，157 checks）。
- BusyBox：`echo hello`、`pwd`、`ls`、`cat readme.txt`、`sh applets.sh` 均通过。
- GCC：`gcc --version`、`gcc -c`、`gcc -nostartfiles -nostdlib -Wl,-e,_start` → `./test2` 返回 `rc=42`。
