#ifndef _SYS_MOUNT_H
#define _SYS_MOUNT_H
#ifdef __cplusplus
extern "C" {
#endif
#define MS_RDONLY 1
#define MS_SYNCHRONOUS 2
#define MS_MANDLOCK 64
#define MS_NOATIME 1024
#define MS_NODIRATIME 2048
#define MS_BIND 4096
#define MS_MOVE 8192
#define MS_REC 16384
#define MS_SILENT 30000
#define MS_POSIXACL 16384
#define MS_UNBINDABLE 17408
#define MS_PRIVATE 18432
#define MS_SLAVE 19456
#define MS_SHARED 20480
#define MS_RELATIME 2097152
#define MS_KERNMOUNT 4194304
#define MS_I_VERSION 8388608
#define MS_STRICTATIME 16777216
#define MS_NOEXEC 8
#define MS_NOSUID 2
#define MS_NODEV 4
#define MOUNT_ALL 0xffffffff
int mount(const char *source, const char *target, const char *fstype,
          long flags, const void *data);
int umount(const char *target);
int umount2(const char *target, int flags);
#ifdef __cplusplus
}
#endif
#endif
