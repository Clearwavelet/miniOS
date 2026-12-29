#ifndef _NETINET_IP_H
#define _NETINET_IP_H
#ifdef __cplusplus
extern "C" {
#endif
#include <stdint.h>
#include <netinet/in.h>
struct iphdr {
#if defined(__LITTLE_ENDIAN_BITFIELD)
    unsigned int ihl:4, version:4;
#elif defined(__BIG_ENDIAN_BITFIELD)
    unsigned int version:4, ihl:4;
#else
    unsigned int ihl:4, version:4;
#endif
    uint8_t  tos;
    uint16_t tot_len;
    uint16_t id;
    uint16_t frag_off;
    uint8_t  ttl;
    uint8_t  protocol;
    uint16_t check;
    uint32_t saddr;
    uint32_t daddr;
};
#define IPPROTO_ICMP 1
#define IPPROTO_TCP 6
#define IPPROTO_UDP 17
#ifdef __cplusplus
}
#endif
#endif
