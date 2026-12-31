#ifndef _LINUX_IOCTL_H
#define _LINUX_IOCTL_H
#ifdef __cplusplus
extern "C" {
#endif
#include <sys/ioctl.h>
#include <linux/sockios.h>
#define _IOC_NRBITS 8
#define _IOC_TYPEBITS 8
#define _IOC_SIZEBITS 14
#define _IOC_DIRBITS 2
#define _IOC_NRSHIFT 0
#define _IOC_TYPESHIFT (_IOC_NRSHIFT+_IOC_NRBITS)
#define _IOC_SIZESHIFT (_IOC_TYPESHIFT+_IOC_TYPEBITS)
#define _IOC_DIRSHIFT (_IOC_SIZESHIFT+_IOC_SIZEBITS)
#define _IOC_NONE  0U
#define _IOC_WRITE 1U
#define _IOC_READ  2U
#define _IOC(dir,type,nr,size) (((unsigned)(dir) << _IOC_DIRSHIFT) | \
    ((unsigned)(type) << _IOC_TYPESHIFT) | ((unsigned)(nr) << _IOC_NRSHIFT) | \
    ((unsigned)(size) << _IOC_SIZESHIFT))
#define _IO(type,nr)         _IOC(_IOC_NONE,(type),(nr),0)
#define _IOR(type,nr,size)   _IOC(_IOC_READ,(type),(nr),sizeof(size))
#define _IOW(type,nr,size)   _IOC(_IOC_WRITE,(type),(nr),sizeof(size))
#define _IOWR(type,nr,size)  _IOC(_IOC_READ|_IOC_WRITE,(type),(nr),sizeof(size))
#ifdef __cplusplus
}
#endif
#endif
