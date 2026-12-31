# miniOS 文档索引

本目录记录各模块的实际实现状态（以源码为准），供后续维护参考。

| 文档 | 内容 |
|---|---|
| [kernel.md](kernel.md) | 内核：M/S/U 模式、trap 帧、页表、进程调度、系统调用 |
| [filesystem.md](filesystem.md) | `kernel/diskfs.c` 磁盘文件系统与 `kernel/virtio_blk.c` |
| [libc.md](libc.md) | 自研 freestanding libc，系统调用封装与缺口 |
| [busybox.md](busybox.md) | BusyBox 1.36.1（ash）作为 PID 1 |
| [gcc-port.md](gcc-port.md) | GCC 15.2.0 / Binutils 2.47 交叉移植到 miniOS |
| [build-test.md](build-test.md) | 构建、QEMU 运行与回归测试 |
| [network.md](network.md) | IPv4、virtio-net、lwIP、socket 与 plain HTTP 工具 |

关键入口：`Makefile`、`kernel/main.c`、`kernel/miniOS.h`、`test.sh`。
当前状态摘要见项目根目录 `STATUS.md`（历史记录，可能滞后）。
