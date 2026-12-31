/* net.c - IPv4 socket syscalls, address conversion and the small netdb
 * surface used by BusyBox.  Only AF_INET and plain IPv4 protocols are
 * exposed; unsupported families fail rather than being emulated. */
#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdint.h>

static long net_syscall6(long number, long v0, long v1, long v2,
                         long v3, long v4, long v5)
{
    register long a7 asm("a7") = number;
    register long r0 asm("a0") = v0;
    register long r1 asm("a1") = v1;
    register long r2 asm("a2") = v2;
    register long r3 asm("a3") = v3;
    register long r4 asm("a4") = v4;
    register long r5 asm("a5") = v5;
    __asm__ volatile("ecall"
                     : "+r"(r0)
                     : "r"(a7), "r"(r1), "r"(r2), "r"(r3), "r"(r4), "r"(r5)
                     : "memory");
    return r0;
}

static int net_result(long r)
{
    if (r < 0) {
        errno_ = (int)-r;
        return -1;
    }
    return (int)r;
}

int socket(int domain, int type, int protocol)
{
    return net_result(net_syscall6(198, domain, type, protocol, 0, 0, 0));
}

int bind(int fd, const struct sockaddr *addr, socklen_t len)
{
    return net_result(net_syscall6(200, fd, (long)addr, len, 0, 0, 0));
}

int connect(int fd, const struct sockaddr *addr, socklen_t len)
{
    return net_result(net_syscall6(203, fd, (long)addr, len, 0, 0, 0));
}

int listen(int fd, int backlog)
{
    (void)backlog;
    return net_result(net_syscall6(201, fd, 0, 0, 0, 0, 0));
}

int accept(int fd, struct sockaddr *addr, socklen_t *len)
{
    (void)addr; (void)len;
    return net_result(net_syscall6(202, fd, 0, 0, 0, 0, 0));
}

ssize_t sendto(int fd, const void *buf, size_t len, int flags,
               const struct sockaddr *addr, socklen_t addrlen)
{
    long r = net_syscall6(206, fd, (long)buf, (long)len, flags,
                          (long)addr, (long)addrlen);
    if (r < 0) { errno_ = (int)-r; return -1; }
    return (ssize_t)r;
}

ssize_t recvfrom(int fd, void *buf, size_t len, int flags,
                 struct sockaddr *addr, socklen_t *addrlen)
{
    long r = net_syscall6(207, fd, (long)buf, (long)len, flags,
                          (long)addr, (long)addrlen);
    if (r < 0) { errno_ = (int)-r; return -1; }
    return (ssize_t)r;
}

ssize_t send(int fd, const void *buf, size_t len, int flags)
{
    return sendto(fd, buf, len, flags, NULL, 0);
}

ssize_t recv(int fd, void *buf, size_t len, int flags)
{
    return recvfrom(fd, buf, len, flags, NULL, NULL);
}

int getsockname(int fd, struct sockaddr *addr, socklen_t *len)
{
    return net_result(net_syscall6(204, fd, (long)addr, (long)len, 0, 0, 0));
}

int getpeername(int fd, struct sockaddr *addr, socklen_t *len)
{
    return net_result(net_syscall6(205, fd, (long)addr, (long)len, 0, 0, 0));
}

int setsockopt(int fd, int level, int option, const void *value, socklen_t len)
{
    return net_result(net_syscall6(208, fd, level, option,
                                   (long)value, (long)len, 0));
}

int getsockopt(int fd, int level, int option, void *value, socklen_t *len)
{
    return net_result(net_syscall6(209, fd, level, option,
                                   (long)value, (long)len, 0));
}

int shutdown(int fd, int how)
{
    return net_result(net_syscall6(210, fd, how, 0, 0, 0, 0));
}

/* ---- IPv4 text/address conversion ---- */

int inet_aton(const char *cp, struct in_addr *addr)
{
    unsigned part[4];
    int n = 0;
    const char *p = cp;
    if (!cp || !addr) return 0;
    while (n < 4) {
        unsigned value = 0;
        int digits = 0;
        while (*p >= '0' && *p <= '9') {
            value = value * 10 + (unsigned)(*p - '0');
            if (value > 255) return 0;
            digits++;
            p++;
        }
        if (!digits) return 0;
        part[n++] = value;
        if (n < 4) {
            if (*p != '.') return 0;
            p++;
        }
    }
    if (*p) return 0;
    addr->s_addr = htonl((part[0] << 24) | (part[1] << 16) |
                         (part[2] << 8) | part[3]);
    return 1;
}

uint32_t inet_addr(const char *cp)
{
    struct in_addr addr;
    if (!inet_aton(cp, &addr)) return 0xFFFFFFFFU;
    return addr.s_addr;
}

int inet_pton(int af, const char *src, void *dst)
{
    struct in_addr addr;
    if (af != AF_INET) {
        errno_ = EAFNOSUPPORT;
        return -1;
    }
    if (!src || !dst || !inet_aton(src, &addr)) return 0;
    *(struct in_addr *)dst = addr;
    return 1;
}

const char *inet_ntop(int af, const void *src, char *dst, socklen_t size)
{
    const unsigned char *b = src;
    if (af != AF_INET) {
        errno_ = EAFNOSUPPORT;
        return NULL;
    }
    if (!src || !dst || size < INET_ADDRSTRLEN) {
        errno_ = ENOSPC;
        return NULL;
    }
    sprintf(dst, "%u.%u.%u.%u", b[0], b[1], b[2], b[3]);
    return dst;
}

char *inet_ntoa(struct in_addr addr)
{
    static char buf[INET_ADDRSTRLEN];
    return (char *)inet_ntop(AF_INET, &addr, buf, sizeof(buf));
}

/* ---- DNS-backed getaddrinfo ---- */

static long resolve_syscall(const char *name, uint32_t *addr)
{
    return net_syscall6(300, (long)name, (long)addr, 0, 0, 0, 0);
}

static struct addrinfo *make_addrinfo(const char *node,
                                      const struct addrinfo *hints,
                                      const struct in_addr *addr)
{
    struct addrinfo *ai = malloc(sizeof(*ai));
    struct sockaddr_in *sin = malloc(sizeof(*sin));
    if (!ai || !sin) {
        free(ai);
        free(sin);
        return NULL;
    }
    memset(ai, 0, sizeof(*ai));
    memset(sin, 0, sizeof(*sin));
    ai->ai_family = AF_INET;
    ai->ai_socktype = hints && hints->ai_socktype ? hints->ai_socktype : SOCK_STREAM;
    ai->ai_protocol = hints ? hints->ai_protocol : 0;
    if (!ai->ai_protocol) {
        if (ai->ai_socktype == SOCK_STREAM) ai->ai_protocol = IPPROTO_TCP;
        else if (ai->ai_socktype == SOCK_DGRAM) ai->ai_protocol = IPPROTO_UDP;
    }
    ai->ai_addrlen = sizeof(*sin);
    ai->ai_addr = (struct sockaddr *)sin;
    sin->sin_family = AF_INET;
    sin->sin_addr = *addr;
    if (hints && (hints->ai_flags & AI_CANONNAME) && node) {
        ai->ai_canonname = malloc(strlen(node) + 1);
        if (ai->ai_canonname) strcpy(ai->ai_canonname, node);
    }
    return ai;
}

int getaddrinfo(const char *node, const char *service,
                const struct addrinfo *hints, struct addrinfo **res)
{
    struct in_addr addr;
    struct addrinfo *ai;
    unsigned port = 0;

    if (!res) return EAI_BADFLAGS;
    *res = NULL;
    if (hints && hints->ai_family != AF_UNSPEC && hints->ai_family != AF_INET)
        return EAI_NONAME;
    if (hints && (hints->ai_flags & AI_NUMERICHOST) && node &&
        !inet_aton(node, &addr))
        return EAI_NONAME;

    if (node && !inet_aton(node, &addr)) {
        if (resolve_syscall(node, &addr.s_addr) < 0)
            return EAI_NONAME;
    } else if (!node) {
        addr.s_addr = 0; /* AI_PASSIVE/unspecified local address */
    }

    if (service) {
        char *end = NULL;
        port = (unsigned)strtoul(service, &end, 10);
        if (!end || *end || port > 65535) return EAI_NONAME;
    }
    ai = make_addrinfo(node, hints, &addr);
    if (!ai) return EAI_NONAME;
    ((struct sockaddr_in *)ai->ai_addr)->sin_port = htons((uint16_t)port);
    *res = ai;
    return 0;
}

void freeaddrinfo(struct addrinfo *ai)
{
    while (ai) {
        struct addrinfo *next = ai->ai_next;
        free(ai->ai_addr);
        free(ai->ai_canonname);
        free(ai);
        ai = next;
    }
}

int h_errno;

struct hostent *gethostbyname(const char *name)
{
    static struct hostent he;
    static char *aliases[1];
    static char *addresses[2];
    static struct in_addr address;
    static char namebuf[256];
    struct addrinfo hints;
    struct addrinfo *ai = NULL;
    size_t n;

    if (!name || strlen(name) >= sizeof(namebuf)) return NULL;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(name, NULL, &hints, &ai) != 0 || !ai) return NULL;
    address = ((struct sockaddr_in *)ai->ai_addr)->sin_addr;
    n = strlen(name);
    memcpy(namebuf, name, n + 1);
    aliases[0] = NULL;
    addresses[0] = (char *)&address;
    addresses[1] = NULL;
    he.h_name = namebuf;
    he.h_aliases = aliases;
    he.h_addrtype = AF_INET;
    he.h_length = sizeof(address);
    he.h_addr_list = addresses;
    freeaddrinfo(ai);
    return &he;
}

int gethostname(char *name, int len)
{
    const char *host = "minios";
    int n = 0;
    if (!name || len <= 0) { errno_ = EINVAL; return -1; }
    while (host[n] && n < len - 1) { name[n] = host[n]; n++; }
    name[n] = 0;
    return 0;
}

int getnameinfo(const struct sockaddr *sa, socklen_t salen,
                char *node, socklen_t nodelen,
                char *service, socklen_t servlen, int flags)
{
    const struct sockaddr_in *sin = (const struct sockaddr_in *)sa;
    (void)salen;
    if (!sa || sin->sin_family != AF_INET) return EAI_NONAME;
    if (node && nodelen) {
        if (flags & NI_NUMERICHOST) {
            if (!inet_ntop(AF_INET, &sin->sin_addr, node, nodelen))
                return EAI_NONAME;
        } else {
            /* miniOS has no reverse DNS database; numeric output is the
             * honest fallback used by BusyBox's interface display. */
            if (!inet_ntop(AF_INET, &sin->sin_addr, node, nodelen))
                return EAI_NONAME;
        }
    }
    if (service && servlen) {
        if (flags & NI_NUMERICSERV)
            sprintf(service, "%u", (unsigned)ntohs(sin->sin_port));
        else
            sprintf(service, "%u", (unsigned)ntohs(sin->sin_port));
    }
    return 0;
}

char *gai_strerror(int error)
{
    (void)error;
    return "address resolution failed";
}

char *hstrerror(int error)
{
    (void)error;
    return "host resolution failed";
}

struct servent *getservbyname(const char *name, const char *proto)
{
    static struct servent service;
    static char *aliases[1];
    unsigned port = 0;
    (void)proto;
    if (!name) return NULL;
    if (strcmp(name, "http") == 0) port = 80;
    else if (strcmp(name, "https") == 0) port = 443;
    else if (strcmp(name, "domain") == 0) port = 53;
    else if (strcmp(name, "ftp") == 0) port = 21;
    else return NULL;
    aliases[0] = NULL;
    service.s_name = (char *)name;
    service.s_aliases = aliases;
    service.s_port = (int)htons((uint16_t)port);
    service.s_proto = 0;
    return &service;
}
