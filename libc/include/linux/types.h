#ifndef _LINUX_TYPES_H
#define _LINUX_TYPES_H
#ifdef __cplusplus
extern "C" {
#endif
#include <stdint.h>
typedef uint8_t __u8; typedef int8_t __s8;
typedef uint16_t __u16; typedef int16_t __s16;
typedef uint32_t __u32; typedef int32_t __s32;
typedef uint64_t __u64; typedef int64_t __s64;
typedef __u32 uid_t; typedef __u32 gid_t;
#define __kernel_dev_t __u64
typedef __u64 __off64_t;
#ifdef __cplusplus
}
#endif
#endif
