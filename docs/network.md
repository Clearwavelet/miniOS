# IPv4 / plain HTTP 网络

## 范围与实现

- 网络设备：legacy virtio-net MMIO；lwIP 使用 `NO_SYS=1` 的 raw callback API，不使用 socket/netconn API。
- 内核通过 socket/fd 表和调度器轮询驱动 lwIP；静态配置为 guest `10.0.2.15/24`、gateway `10.0.2.2`、DNS `10.0.2.3`。
- 当前支持 IPv4、ICMP、TCP/UDP socket 基础能力和明文 HTTP。DNS 使用 lwIP IPv4 resolver。
- 启动时创建最小 `/proc/net/dev`，供 BusyBox `ifconfig` 枚举接口；地址和标志仍通过 ioctl 读取，统计计数目前为占位零值。
- 暂不支持 IPv6、TLS/HTTPS、FTP、代理、重定向、chunked 解码，也不提供 HTTP 服务器功能。
- `grep`、`sed`、`awk` 等 regex 工具尚未开放，因为 libc 尚没有 regex 实现。

## QEMU 网络配置

需要同时提供 virtio-blk 和 virtio-net，例如：

```sh
qemu-system-riscv64 -machine virt -nographic -bios none \
  -kernel build/kernel.elf -m 512M \
  -drive id=drive0,file=build/disk.img,format=raw,if=none \
  -device virtio-blk-device,drive=drive0 \
  -netdev user,id=n0 -device virtio-net-device,netdev=n0
```

## 工具用法

第一批通用 BusyBox applet：`CP MV CHMOD CHOWN RMDIR STAT CUT SORT UNIQ TR PRINTF TEE OD HEXDUMP XXD STRINGS BASE64 MD5SUM SHA1SUM SHA256SUM CMP DIFF`。

网络工具：

```sh
ifconfig
ping 10.0.2.2
wget -O- http://10.0.2.2:18080/http-test.txt
curl http://10.0.2.2:18080/http-test.txt
curl -o result.txt http://example.com/
```

- `ifconfig` 复用 upstream BusyBox，并通过 miniOS ioctl 读取网络配置。
- 简化的 BusyBox `ping` 使用 `ping HOST`，不识别 `-c`；IPv6 和 fancy ping 保持关闭。
- `wget` 复用 upstream BusyBox。
- `curl` 是独立的最小 plain-HTTP 客户端，语法为 `curl [-o file] http://host[:port]/path`，默认端口为 80。

## 实测与限制

已验证 `ifconfig` 显示 `en0`、MAC `52:54:00:12:34:56`、IP `10.0.2.15` 和 mask `255.255.255.0`，并可执行 `ifconfig en0 down`/`up`；`ping 10.0.2.2` 和 `ping example.com` 均返回 `is alive!`。本地 HTTP 与经 DNS 解析的 `http://example.com/` 的 `wget`/`curl` 均成功。`cat /proc/net/dev` 可返回 BusyBox 要求的表头和 `en0` 记录，不再出现缺失 proc 文件的警告。

Socket 自测验证了非阻塞 `connect` 返回 `EINPROGRESS`、早期 `recv` 返回 `EAGAIN`、poll 读写就绪、20 ms 超时返回 0，以及 dup/fork/close 后 socket 引用计数和 fd 重分配正常。

完整 `make build/disk.img` 当前仍被缺失的 `gcc-port/gcc_cross_build/gcc/xgcc` 及其他 GCC artifact 阻断。网络测试使用临时 raw 磁盘；`./test.sh` 使用临时最小回归磁盘时输出 `ALL PASS`，不代表完整 GCC/sysroot 磁盘已经生成。
