#ifndef _SYS_SOCKET_H
#define _SYS_SOCKET_H
#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <sys/types.h>

#define AF_UNSPEC 0
#define AF_UNIX   1
#define AF_INET   2
#define AF_INET6  10
#define AF_NETLINK 16
#define PF_INET   AF_INET
#define PF_UNIX   AF_UNIX
#define PF_INET6  AF_INET6
#define PF_NETLINK AF_NETLINK

#define SOCK_STREAM 1
#define SOCK_DGRAM  2
#define SOCK_RAW    3
#define SOCK_RDM    4
#define SOCK_SEQPACKET 5

#define SOL_SOCKET 1
#define SHUT_RD 0
#define SHUT_WR 1
#define SHUT_RDWR 2

#define SO_REUSEADDR 2
#define SO_KEEPALIVE 9
#define SO_BROADCAST 6
#define SO_LINGER   13
#define SO_SNDBUF   0x1001
#define SO_RCVBUF   0x1002
#define SO_SNDTIMEO 0x1005
#define SO_RCVTIMEO 0x1006
#define SO_ERROR    0x1007
#define SO_TYPE     0x1008
#define SO_RCVBUFFORCE 33
#define SO_SNDBUFFORCE 32

#define MSG_PEEK   0x02
#define MSG_DONTWAIT 0x40
#define MSG_NOSIGNAL 0x4000

typedef int socklen_t;
typedef unsigned short sa_family_t;

#ifndef _IN_ADDR_DEFINED
#define _IN_ADDR_DEFINED
struct in_addr { unsigned int s_addr; };
#endif

struct sockaddr {
    unsigned short sa_family;
    char           sa_data[14];
};

struct sockaddr_in {
    unsigned short  sin_family;
    unsigned short  sin_port;
    struct in_addr  sin_addr;
    unsigned char   sin_zero[8];
};

struct in6_addr {
    union {
        uint8_t  u6_addr8[16];
        uint16_t u6_addr16[8];
        uint32_t u6_addr32[4];
    } u;
};

struct sockaddr_in6 {
    unsigned short  sin6_family;
    unsigned short  sin6_port;
    uint32_t        sin6_flowinfo;
    struct in6_addr sin6_addr;
    uint32_t        sin6_scope_id;
};

struct sockaddr_un {
    unsigned short sun_family;
    char           sun_path[108];
};

struct msghdr {
    void  *msg_name;
    socklen_t msg_namelen;
    struct iovec *msg_iov;
    size_t msg_iovlen;
    void  *msg_control;
    socklen_t msg_controllen;
    int    msg_flags;
};

struct cmsghdr {
    socklen_t cmsg_len;
    int    cmsg_level;
    int    cmsg_type;
};

#define SCM_RIGHTS 0x01

extern int socket(int domain, int type, int protocol);
extern int bind(int fd, const struct sockaddr *addr, socklen_t len);
extern int connect(int fd, const struct sockaddr *addr, socklen_t len);
extern int listen(int fd, int backlog);
extern int accept(int fd, struct sockaddr *addr, socklen_t *len);
extern int getsockname(int fd, struct sockaddr *addr, socklen_t *len);
extern int getpeername(int fd, struct sockaddr *addr, socklen_t *len);
extern int setsockopt(int fd, int level, int opt, const void *val, socklen_t len);
extern int getsockopt(int fd, int level, int opt, void *val, socklen_t *len);
extern int shutdown(int fd, int how);
extern ssize_t send(int fd, const void *buf, size_t len, int flags);
extern ssize_t recv(int fd, void *buf, size_t len, int flags);
extern ssize_t sendto(int fd, const void *buf, size_t nbytes, int flags, const struct sockaddr *addr, socklen_t addrlen);
extern ssize_t recvfrom(int fd, void *buf, size_t nbytes, int flags, struct sockaddr *addr, socklen_t *addrlen);
extern ssize_t sendmsg(int fd, const struct msghdr *msg, int flags);
extern ssize_t recvmsg(int fd, struct msghdr *msg, int flags);
extern char *inet_ntoa(struct in_addr addr);

#ifdef __cplusplus
}
#endif
#endif
