#ifndef _LINUX_CAPABILITY_H
#define _LINUX_CAPABILITY_H
#ifdef __cplusplus
extern "C" {
#endif
#include <stdint.h>
struct __user_cap_header_struct {
    uint32_t version;
    int pid;
};
struct __user_cap_data_struct {
    uint32_t effective;
    uint32_t permitted;
    uint32_t inheritable;
};
#define _LINUX_CAPABILITY_VERSION_1 0x19980330
#define _LINUX_CAPABILITY_VERSION_2 0x20071117
#define _LINUX_CAPABILITY_VERSION_3 0x20080522
typedef struct __user_cap_header_struct *cap_user_header_t;
typedef struct __user_cap_data_struct *cap_user_data_t;
#define _LINUX_CAPABILITY_U32S_1 1
#define _LINUX_CAPABILITY_U32S_2 2
#define _LINUX_CAPABILITY_U32S_3 2
#ifdef __cplusplus
}
#endif
#endif
