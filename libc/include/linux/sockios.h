#ifndef _LINUX_SOCKIOS_H
#define _LINUX_SOCKIOS_H
#ifdef __cplusplus
extern "C" {
#endif

#define SIOCADDRT          0x8900
#define SIOCDELRT          0x8901
#define SIOCRTMSG          0x8902
#define SIOCGIFNAME        0x8910
#define SIOCSIFLINK        0x8911
#define SIOCGIFCONF        0x8912
#define SIOCGIFFLAGS       0x8913
#define SIOCSIFFLAGS       0x8914
#define SIOCGIFADDR        0x8915
#define SIOCSIFADDR        0x8916
#define SIOCGIFDSTADDR     0x8917
#define SIOCSIFDSTADDR     0x8918
#define SIOCGIFBRDADDR     0x8919
#define SIOCSIFBRDADDR     0x891a
#define SIOCGIFNETMASK     0x891b
#define SIOCSIFNETMASK     0x891c
#define SIOCGIFMETRIC      0x891d
#define SIOCSIFMETRIC      0x891e
#define SIOCGIFMTU         0x8921
#define SIOCSIFMTU         0x8922
#define SIOCSIFHWADDR      0x8924
#define SIOCGIFHWADDR      0x8927
#define SIOCGIFMAP         0x8928
#define SIOCSIFMAP         0x8929
#define SIOCGIFTXQLEN      0x8942
#define SIOCSIFTXQLEN      0x8943

#ifdef __cplusplus
}
#endif
#endif
