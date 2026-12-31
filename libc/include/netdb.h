#ifndef _NETDB_H
#define _NETDB_H
#ifdef __cplusplus
extern "C" {
#endif

#include <sys/socket.h>

struct hostent {
    char  *h_name;
    char **h_aliases;
    int   h_addrtype;
    int   h_length;
    char **h_addr_list;
};

#define H_ERRNO_NETDB "netdb stub"

extern struct hostent *gethostbyname(const char *name);
extern int gethostname(char *name, int len);

extern int h_errno;
struct addrinfo {
    int ai_flags;
    int ai_family;
    int ai_socktype;
    int ai_protocol;
    socklen_t ai_addrlen;
    struct sockaddr *ai_addr;
    char *ai_canonname;
    struct addrinfo *ai_next;
};
#define AI_PASSIVE 0x0001
#define AI_CANONNAME 0x0002
#define AI_NUMERICHOST 0x0004
#define AI_V4MAPPED 0x0008
#define AI_ALL 0x0010
#define EAI_BADFLAGS -1
#define EAI_NONAME -2
extern int getaddrinfo(const char *node, const char *service, const struct addrinfo *hints, struct addrinfo **res);
extern void freeaddrinfo(struct addrinfo *res);
extern char *gai_strerror(int errcode);
extern char *hstrerror(int err);
extern int getnameinfo(const struct sockaddr *sa, socklen_t salen,
                       char *node, socklen_t nodelen,
                       char *service, socklen_t servlen, int flags);
#define EAFNOSUPPORT 97

struct servent {
    char *s_name;
    char **s_aliases;
    int   s_port;
    char  s_proto;
};
extern struct servent *getservbyname(const char *name, const char *proto);
#define NI_NOFQDN 0x01
#define NI_NAMEREQD 0x02
#define NI_NUMERICHOST 0x04
#define NI_NUMERICSERV 0x08
#define NI_NUMERICSCOPE 0x10

#ifdef __cplusplus
}
#endif
#endif
