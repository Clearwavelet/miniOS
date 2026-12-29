# 文件系统：diskfs + virtio-blk

## 后端：`kernel/virtio_blk.c`
- Legacy virtio-mmio，设备 id 2；单队列、3 描述符请求（header/data/status）。
- 队列设置顺序：`QUEUE_ALIGN` → `QUEUE_PFN` → `QUEUE_NUM`（最后）。
- `blk_wait` 每次只推进 `last_used_idx` 一个（避免丢事件批次）。
- 容量从配置空间偏移 `0x100` 读取；无设备时 `virtio_blk_present()==0`，回落 RAM 磁盘数组。

## 磁盘格式：`kernel/diskfs.c`（ext2 风格，单组）
- 块 = 1024 字节 = 2 个 512 字节扇区。
- 布局：0 保留，1 超级块，2 组描述符，3 inode 位图，4 块位图，5..36 inode 表（256 × 128 字节），37+ 数据块。
- 超级块：`magic 0xEF53`、`block_size 1024`、`num_blocks`（最多 8192，8 MB `build/disk.img`）、`num_inodes 256`、`inode_size 128`、`first_data_block 37`。
- On-disk inode：mode/type/uid/gid/size/nlink/parent/`name[32]`/`direct[12]`/`indirect`（单级间接）。
- 目录：变长 dirent（`ino`/`rec_len`/`name_len`/`type`，8 字节对齐）；`dir_add` 只在上一条目保留其自身最小长度且仍有余量时缩短上一条目，否则分配新块（曾因缩短到 8 字节截断邻居名字）。
- inode 缓存写穿（每次变更写回磁盘）；位图同样写穿。
- `ramfs_init`：`blk_read` 成功返回 `0`，必须用 `ok != 0` 判定（曾误用 `!ok` 导致每次开机格式化，持久性失效）。
- `ramfs_*` API 保留不变（90 处调用点）：`ramfs_write/read/delete/lookup/create_ino/delete_ino/rename_ino/stat_ino/...`。
- 权限：`ramfs_perm_check` 按 uid/gid 与 mode 位判定；per-inode mode/uid/gid。
- `ramfs_write_at_ino`：偏移写，空洞清零、链扩展；`do_write` 用它（`fseek` 后的写正确落位）。

## 测试
- 宿主测试 `tests/ramfs_test.c`（virtio-blk stub，RAM 后端）：`157 checks, 0 failures`。
- `make test` 使用 `build/disk.img` + `virtio-blk-device`，验证 `Disk filesystem mounted`。
- 持久性：`printf ... > persist.txt` 后重启，文件仍在（17 文件）。
