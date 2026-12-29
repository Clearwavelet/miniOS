#ifndef _SYS_SYSMACROS_H
#define _SYS_SYSMACROS_H
#ifdef __cplusplus
extern "C" {
#endif

#include <sys/types.h>

#define major(dev) ((unsigned int)(((dev) >> 8) & 0xfff))
#define minor(dev) ((unsigned int)((dev) & 0xff))
#define makedev(ma, mi) (((dev_t)(ma) << 8) | (dev_t)(mi))

#ifdef __cplusplus
}
#endif
#endif
