#ifndef _NET_IF_H
#define _NET_IF_H
#ifdef __cplusplus
extern "C" {
#endif
#include <sys/socket.h>
#define IFNAMSIZ 16
#define IFF_UP 0x1
#define IFF_LOOPBACK 0x8
#define IFF_RUNNING 0x40
#define IF_NAMESIZE 16
struct ifreq { char ifr_name[16]; union { char data[4096]; } ifr_ifru; };
#ifdef __cplusplus
}
#endif
#endif
