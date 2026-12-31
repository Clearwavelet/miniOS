#ifndef _NETINET_IP_ICMP_H
#define _NETINET_IP_ICMP_H
#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <netinet/ip.h>

#define ICMP_ECHOREPLY      0
#define ICMP_DEST_UNREACH   3
#define ICMP_SOURCE_QUENCH  4
#define ICMP_REDIRECT       5
#define ICMP_ECHO           8
#define ICMP_TIME_EXCEEDED 11
#define ICMP_PARAMETERPROB 12
#define ICMP_TIMESTAMP      13
#define ICMP_TIMESTAMPREPLY 14
#define ICMP_INFO_REQUEST   15
#define ICMP_INFO_REPLY     16
#define ICMP_ADDRESS        17
#define ICMP_ADDRESSREPLY   18
#define ICMP_MINLEN         8

struct icmp {
    uint8_t icmp_type;
    uint8_t icmp_code;
    uint16_t icmp_cksum;
    union {
        struct {
            uint16_t icd_id;
            uint16_t icd_seq;
        } icd_echo;
        uint32_t icd_unused;
        uint8_t icd_data[4];
    } icmp_dun;
};
#define icmp_id  icmp_dun.icd_echo.icd_id
#define icmp_seq icmp_dun.icd_echo.icd_seq
#define icmp_data icmp_dun.icd_data

#ifdef __cplusplus
}
#endif
#endif
