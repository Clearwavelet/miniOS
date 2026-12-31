#ifndef _SYS_TYPES_H
#define _SYS_TYPES_H
#ifdef __cplusplus
extern "C" {
#endif
#include <stddef.h>
typedef long pid_t;
typedef char *caddr_t;
typedef int  mode_t;
typedef unsigned long ino_t;
typedef long off_t;
typedef unsigned int uid_t;
typedef unsigned int gid_t;
typedef long dev_t;
typedef unsigned long nlink_t;
typedef long blkcnt_t;
typedef unsigned long blksize_t;
typedef int useconds_t;
typedef unsigned int suseconds_t;
typedef long off_t;
typedef long ssize_t2_;
#define off_t_defined
typedef long clock_t;
#ifdef __cplusplus
}
#endif
#endif
