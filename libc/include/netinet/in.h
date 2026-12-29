#ifndef _NETINET_IN_H
#define _NETINET_IN_H
#ifdef __cplusplus
extern "C" {
#endif
#include <stdint.h>
#ifndef _IN_ADDR_DEFINED
#define _IN_ADDR_DEFINED
typedef uint32_t in_addr_t;
struct in_addr { in_addr_t s_addr; };
#endif
#define AF_INET 2
#define AF_INET6 10
#define AF_UNSPEC 0
#define INADDR_ANY 0
#define INADDR_LOOPBACK 0x7f000001
#define IPPROTO_TCP 6
#define IPPROTO_UDP 17
#define IPTOS_LOWDELAY 0x10
#ifdef __cplusplus
}
#endif
#endif
