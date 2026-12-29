#ifndef _LINUX_VT_H
#define _LINUX_VT_H
#ifdef __cplusplus
extern "C" {
#endif
#include <stdint.h>
#define VT_OPENQRY 0x5600
#define VT_GETMODE 0x5601
#define VT_SETMODE 0x5602
#define VT_GETSTATE 0x5603
#define VT_SCANSTATE 0x560C
#define VT_RELDISP 0x5604
#define VT_ACTIVATE 0x5605
#define VT_WAITACTIVE 0x5606
#define VT_DISALLOCATE 0x5608
#define VT_RESIZE 0x5609
#define VT_RESIZEX 0x560A
struct vt_consign { uint16_t vcn; uint16_t fg; uint16_t bg; };
struct vt_stat { uint16_t v_active; uint16_t v_signal; uint16_t v_state; };
#define VT_AUTO 0
#define VT_PROCESS 1
#ifdef __cplusplus
}
#endif
#endif
