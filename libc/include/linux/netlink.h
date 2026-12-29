#ifndef _LINUX_NETLINK_H
#define _LINUX_NETLINK_H
#ifdef __cplusplus
extern "C" {
#endif
#include <sys/socket.h>
#include <stdint.h>
struct sockaddr_nl {
    unsigned short nl_family;
    unsigned short nl_pad;
    uint32_t nl_pid;
    uint32_t nl_groups;
};
#define NETLINK_ROUTE 0
#define NETLINK_KOBJECT_UEVENT 15
#define NLM_F_REQUEST 1
#ifdef __cplusplus
}
#endif
#endif
