#ifndef _LINUX_KD_H
#define _LINUX_KD_H
#ifdef __cplusplus
extern "C" {
#endif
#define KDSETMODE 0x533A
#define KDGETMODE 0x533B
#define KDSKBMODE 0x4B45
#define KDGKBMODE 0x44B3
#define KDGKBTYPE 0x44B4
#define KDSKBTYPE 0x44B5
#define KD_TEXT 0
#define KD_GRAPHICS 1
#define KD_ALPHA_LOCK 97
#define K_RAW 0
#define K_XLATE 1
#define K_MEDIUMRAW 2
#define K_UNICODE 3
#define KB_8BIT 0
#define KB_DEL 1
#include <stdint.h>
struct unipair { uint16_t unicode; int16_t fontpos; };
struct console_uniattr { uint32_t flags; uint16_t charnb; struct unipair *map; };
#define PIO_FONT 0x4B0C
#define PIO_FONTRESET 0x4B0D
#define PIO_UNIMAP 0x4B61
#define PIO_UNIMAPCLR 0x4B68
#define KIOCCMD 0x4B06
#define FDGETPRM 0x80045413
#define FDSETPRM 0x40045414
struct unimapinit { int advised_hashsize; int advised_hashstep; int advised_hashlevel; };
struct console_font_op {
    unsigned int op; unsigned int chardata; unsigned int width;
    unsigned int height; unsigned short charcount; unsigned int flags;
    unsigned char *data;
};
struct unimapdesc { uint16_t entry_ct; struct unipair *entries; };
#define PIO_SCRNMAP 0x4B66
#define PIO_UNISCRNMAP 0x4B69
#define E_TABSZ 256
#define KDFONTOP 0x4B72
#define KD_FONT_OP_GET 0
#define KD_FONT_OP_SET 1
#define KD_FONT_OP_SET_DEFAULT 2
#define KD_FONT_OP_COPY 3
#ifdef __cplusplus
}
#endif
#endif
