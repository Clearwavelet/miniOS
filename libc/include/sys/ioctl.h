#ifndef _SYS_IOCTL_H
#define _SYS_IOCTL_H
#ifdef __cplusplus
extern "C" {
#endif
#ifndef __ASSEMBLER__

#ifndef _SPEED_T_DEFINED
#define _SPEED_T_DEFINED
typedef unsigned long speed_t;
#define TIOCCONS 0x80047412
#define TIOCEXCL 0x540C
#define TIOCNXCL 0x540D
#define FIONREAD 0x541B
#define FIONBIO  0x5421
#define TIOCGSOFTCAR 0x5491
#define TIOCLINUX 0x5483
#define TIOCSERGETLSR 0x5459
#define TIOCNOTTY 0x5422
#endif

#define TCGETS   0x5401
#define TCSETS   0x5402
#define TIOCGWINSZ 0x5413
#define TIOCSWINSZ 0x5468
#define FIOCLEX  0x6601
#define BLKSZGET 0x0200

struct winsize {
    unsigned short ws_row;
    unsigned short ws_col;
    unsigned short ws_xpixel;
    unsigned short ws_ypixel;
};


extern int ioctl(int fd, unsigned long request, ...);

#define TIOCSCTTY 0x5464
#define TIOCGPGRP 0x5467
#define TIOCGWINSZ 0x5413
#define TIOCSWINSZ 0x5468
#define TIOCSPGRP 0x5466
#define TIOCCONS 0x80047412
#define TIOCEXCL 0x540C
#define TIOCNXCL 0x540D
#define FIONREAD 0x541B
#define FIONBIO  0x5421
#define TIOCGSOFTCAR 0x5491
#define TIOCLINUX 0x5483
#define TIOCSERGETLSR 0x5459
#define TIOCNOTTY 0x5422

#endif /* __ASSEMBLER__ */
#ifdef __cplusplus
}
#endif
#endif
