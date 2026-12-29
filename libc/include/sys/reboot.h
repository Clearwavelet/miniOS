#ifndef _SYS_REBOOT_H
#define _SYS_REBOOT_H
#ifdef __cplusplus
extern "C" {
#endif
extern int reboot(int magic);
#define RB_AUTOBOOT     0x01234567U
#define RB_HALT_SYSTEM  0xcdef0123U
#define RB_ENABLE_CAD   0x89abcdefU
#define RB_DISABLE_CAD  0
#define RB_POWER_OFF    0x4321fedcU
#ifdef __cplusplus
}
#endif
#endif
