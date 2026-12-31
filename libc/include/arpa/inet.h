#ifndef _ARPA_INET_H
#define _ARPA_INET_H
#ifdef __cplusplus
extern "C" {
#endif

#include <netinet/in.h>
#include <sys/socket.h>
#include <stdint.h>

#define INET_ADDRSTRLEN 16

static inline uint32_t htonl(uint32_t x)
{
    return ((x << 24) | ((x << 8) & 0xFF0000) | ((x >> 8) & 0xFF00) | (x >> 24));
}
static inline uint32_t ntohl(uint32_t x) { return htonl(x); }
static inline uint16_t htons(uint16_t x) { return (uint16_t)((x >> 8) | (x << 8)); }
static inline uint16_t ntohs(uint16_t x) { return htons(x); }

extern uint32_t inet_addr(const char *cp);
extern int inet_aton(const char *cp, struct in_addr *addr);
extern int inet_pton(int af, const char *src, void *dst);
extern const char *inet_ntop(int af, const void *src, char *dst, socklen_t size);

#ifdef __cplusplus
}
#endif
#endif
