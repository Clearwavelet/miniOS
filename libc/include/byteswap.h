#ifndef _BYTESWAP_H
#define _BYTESWAP_H
#ifdef __cplusplus
extern "C" {
#endif
static __inline__ unsigned short bswap_16(unsigned short x){return (x>>8)|(x<<8);}
static __inline__ unsigned int bswap_32(unsigned int x){return ((x>>24)|((x>>8)&0xff00)|((x&0xff00)<<8)|(x<<24));}
static __inline__ unsigned long long bswap_64(unsigned long long x){return ((x>>56ULL)|((x>>40ULL)&0xff00ULL)|((x>>24ULL)&0xff0000ULL)|((x>>8ULL)&0xff000000ULL)|((x&0xff000000ULL)<<8ULL)|((x&0xff0000ULL)<<24ULL)|((x&0xff00ULL)<<40ULL)|(x<<56ULL));}
#ifdef __cplusplus
}
#endif
#endif
