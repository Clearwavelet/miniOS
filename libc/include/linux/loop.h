#ifndef _LINUX_LOOP_H
#define _LINUX_LOOP_H
#ifdef __cplusplus
extern "C" {
#endif
#include <linux/types.h>
#include <linux/ioctl.h>
struct loop_info {
    unsigned long lo_device;
    unsigned long lo_inode;
    unsigned long lo_rdevice;
    unsigned long lo_offset;
    unsigned long lo_sizelimit;
    unsigned long lo_number;
    unsigned short lo_encrypt_type;
    unsigned short lo_encrypt_key_size;
    int lo_flags;
    unsigned char lo_encrypt_key[64];
    unsigned char lo_name[32];
};
#define LO_NAME_SIZE 64
#define LO_KEY_SIZE 32
#define LO_FLAGS_READ_ONLY 1
#define LO_FLAGS_AUTOCLEAR 4
#define LO_FLAGS_PARTSCAN 8
#define LO_FLAGS_DIRECT_IO 16
#define LO_SETUP   _IOW(0x4C, 64, int)
#define LO_GET     _IOR(0x4C, 65, struct loop_info)
#define LO_SET     _IOW(0x4C, 66, struct loop_info)
#define LO_CRYPT_INFO _IOR(0x4C, 69, struct loop_info)
#define LO_CHANGE  _IOW(0x4C, 70, struct loop_info)
#define LO_RELEASE _IO(0x4C, 71)
#define LO_SET_SIZE _IOR(0x4C, 72, unsigned long)
#define LO_GET_SIZE _IOR(0x4C, 73, unsigned long)
#define LO_SET_PARTSCAN _IOW(0x4C, 74, unsigned long)
struct loop_info64 {
    unsigned long long lo_device;
    unsigned long long lo_inode;
    unsigned long long lo_rdevice;
    unsigned long long lo_offset;
    unsigned long long lo_sizelimit;
    unsigned long long lo_number;
    unsigned int lo_encrypt_type;
    unsigned int lo_encrypt_key_size;
    unsigned int lo_flags;
    unsigned char lo_file_name[64];
    unsigned char lo_encrypt_key[32];
    unsigned long long lo_init[2];
    unsigned short lo_reserved0[17];
};
#define LOOP_SET_FD     _IO(0x4C, 0)
#define LOOP_CLR_FD     _IO(0x4C, 1)
#define LOOP_SET_STATUS _IOW(0x4C, 2, struct loop_info)
#define LOOP_GET_STATUS _IOR(0x4C, 3, struct loop_info)
#define LOOP_SET_STATUS64 _IOW(0x4C, 4, struct loop_info64)
#define LOOP_GET_STATUS64 _IOR(0x4C, 5, struct loop_info64)
#ifdef __cplusplus
}
#endif
#endif
