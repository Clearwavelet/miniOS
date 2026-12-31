#ifndef _TERMIOS_H
#define _TERMIOS_H
#ifdef __cplusplus
extern "C" {
#endif

#include <sys/ioctl.h>
#include <sys/types.h>

typedef unsigned long tcflag_t;
typedef unsigned long ccflag_t;
#ifndef _SPEED_T_DEFINED
#define _SPEED_T_DEFINED
typedef unsigned long speed_t;

#define PARENB 0000400
#define PARODD 0002000
#define CSTOPB 0000100
#ifndef CSIZE
#define CSIZE  0000060
#endif
#ifndef CS5
#define CS5 0000000
#endif
#ifndef CS6
#define CS6 0000020
#endif
#ifndef CS7
#define CS7 0000040
#endif
#ifndef CS8
#define CS8 0000060
#endif
#define FLUSHO 10
#define VFLUSHO 10
#define ECHOCTL 0010000
#define ECHOKE  0020000

#endif

#define NCCS 32

struct termios {
    tcflag_t c_iflag;
    tcflag_t c_oflag;
    tcflag_t c_cflag;
    tcflag_t c_lflag;
    ccflag_t c_cc[NCCS];
    speed_t c_ispeed;
    speed_t c_ospeed;
};

/* input flags */
#define IGNBRK  0x0001
#define BRKINT  0x0002
#define IGNPAR  0x0004
#define PARMRK  0x0008
#define INPCK   0x0010
#define ISTRIP  0x0020
#define INLCR   0x0040
#define IGNCR   0x0080
#define ICRNL   0x0100
#define IXON    0x0400
#define IXANY   0x0800
#define IXOFF   0x1000
#define IMAXELB 0x2000

/* output flags */
#define OPOST   0x0001
#define ONLCR   0x0004

/* control flags */
#define CLOCAL  0x0800
#define CREAD   0x0080
#define CSIZE   0x0030
#define CS5     0x0000
#define CS6     0x0010
#define CS7     0x0020
#define CS8     0x0030
#define HUPCL   0x0400
#define CBAUD   0x0017
#define CBAUDEX 0x0010
#define B0      0000000
#define B50     0000001
#define B75     0000002
#define B110    0000003
#define B134    0000004
#define B150    0000005
#define B200    0000006
#define B300    0000007
#define B600    0000010
#define B1200   0000011
#define B1800   0000012
#define B2400   0000013
#define B4800   0000014
#define B9600   0000015
#define B19200  0000016
#define B38400  0000017

/* local flags */
#define ISIG    0x0001
#define ICANON  0x0002
#define ECHO    0x0008
#define ECHOE   0x0010
#define ECHOK   0x0020
#define ECHONL  0x0040
#define NOFLSH  0x0080
#define TOSTOP  0x0100
#define IEXTEN  0x8000

#define VINTR  0
#define VQUIT  1
#define VERASE 2
#define VKILL  3
#define VEOF   4
#define VSTART 7
#define VSTOP  6
#define VSUSP  8
#define VMIN   6
#define VDISCARD 17
#define VREPRINT 16
#define VWERASE 15
#define VSTATUS 14
#define VDSUSP 13
#define VLNXT 9
#define VEOL2 12
#define VEOL 11
#define VTIME  5

#define TCIFLUSH  0
#define TCOFLUSH  1
#define TCIOFLUSH 2
#define TCSANOW   0
#define TCSADRAIN 1
#define TCSAFLUSH 2

int tcgetattr(int fd, struct termios *t);
int tcsetattr(int fd, int optional, const struct termios *t);
speed_t cfgetospeed(const struct termios *t);
speed_t cfgetispeed(const struct termios *t);
int cfsetospeed(struct termios *t, speed_t speed);
int cfsetispeed(struct termios *t, speed_t speed);
pid_t tcgetpgrp(int fd);
int tcsetpgrp(int fd, pid_t pgrp);
int tcflush(int fd, int queue_selector);


#define PARENB 0000400
#define PARODD 0002000
#define CSTOPB 0000100
#ifndef CSIZE
#define CSIZE  0000060
#endif
#ifndef CS5
#define CS5 0000000
#endif
#ifndef CS6
#define CS6 0000020
#endif
#ifndef CS7
#define CS7 0000040
#endif
#ifndef CS8
#define CS8  0000060
#endif
#define FLUSHO 10
#define VFLUSHO 10
#define ECHOCTL 0010000
#define ECHOKE  0020000

#ifdef __cplusplus
}
#endif
#endif
