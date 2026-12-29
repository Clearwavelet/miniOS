#ifndef _LINUX_FS_H
#define _LINUX_FS_H
#ifdef __cplusplus
extern "C" {
#endif
#include <linux/types.h>
#define BLKSSZGET 0x1268
#define BLKGETSIZE64 0x80081272
#define BLKROSET 0x125D
#define BLKROGET 0x125E
#define FS_IOC_GETFLAGS 0x80086601
#define FS_IOC_SETFLAGS 0x40086602
#define FS_IOC_FSGETXATTR 0x801C6603
#define FS_IOC_FSSETXATTR 0x401C6604
#ifdef __cplusplus
}
#endif
#endif
