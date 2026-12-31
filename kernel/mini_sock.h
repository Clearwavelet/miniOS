#pragma once

#include <stdint.h>
#include <stddef.h>

/* A small, kernel-owned IPv4 socket table.  The user-visible sockaddr_in
 * layout is the Linux layout: family is host byte order, while port and
 * address are network byte order. */
#define MINI_SOCK_MAX          8
#define MINI_SOCK_RX_SLOTS     8
#define MINI_SOCK_RX_SLOT_SIZE 2048

#define MINI_SOCK_STREAM 1
#define MINI_SOCK_DGRAM  2
#define MINI_SOCK_RAW    3

#define MINI_SOCK_EVENT_READ  0x01
#define MINI_SOCK_EVENT_WRITE 0x02
#define MINI_SOCK_EVENT_ERROR 0x04
#define MINI_SOCK_EVENT_HUP   0x08

#define MINI_SOCK_WAIT_CONNECT 1
#define MINI_SOCK_WAIT_READ    2
#define MINI_SOCK_WAIT_WRITE   3

#define MINI_MSG_PEEK     0x02
#define MINI_MSG_DONTWAIT 0x40

struct mini_sockaddr_in {
    uint16_t family;
    uint16_t port;                 /* network byte order */
    uint32_t addr;                 /* network byte order */
    uint8_t zero[8];
};

void mini_sock_init(void);
int  mini_sock_create(int domain, int type, int protocol);
void mini_sock_addref(int idx);
void mini_sock_release(int idx);

int  mini_sock_bind(int idx, const struct mini_sockaddr_in *addr);
int  mini_sock_connect(int idx, const struct mini_sockaddr_in *addr);
long mini_sock_send(int idx, const void *buf, long len, int flags,
                    const struct mini_sockaddr_in *dst);
long mini_sock_recv(int idx, void *buf, long len, int flags,
                    struct mini_sockaddr_in *src);

int  mini_sock_ready(int idx, int events);
int  mini_sock_wait_ready(int idx, int operation);
int  mini_sock_ioctl(int idx, unsigned long request, void *arg);
int  mini_sock_getsockname(int idx, struct mini_sockaddr_in *addr);
int  mini_sock_getpeername(int idx, struct mini_sockaddr_in *addr);
int  mini_sock_setsockopt(int idx, int level, int option,
                          const void *value, unsigned len);
int  mini_sock_getsockopt(int idx, int level, int option,
                          void *value, unsigned *len);
int  mini_sock_shutdown(int idx, int how);
