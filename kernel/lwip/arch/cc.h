#ifndef MINIOS_LWIP_CC_H
#define MINIOS_LWIP_CC_H

/* lwIP's architecture shim for the freestanding RISC-V kernel.  In
 * particular, do not let arch.h add a second, incompatible ssize_t: the
 * project's stddef.h already provides the 64-bit type. */
#include <stddef.h>
#include <stdint.h>
#include <limits.h>
#include <errno.h>

#ifndef SSIZE_MAX
#define SSIZE_MAX 0x7fffffffffffffffL
#endif
#define LWIP_NO_UNISTD_H 1
#define LWIP_NO_CTYPE_H 1
#define LWIP_NO_INTTYPES_H 1

#define X8_F  "02x"
#define U16_F "u"
#define S16_F "d"
#define X16_F "04x"
#define U32_F "u"
#define S32_F "d"
#define SZT_F "lu"

#define LWIP_PLATFORM_DIAG(x) do { } while (0)
#define LWIP_PLATFORM_ASSERT(x) __builtin_trap()
#define LWIP_RAND() ((unsigned int)mini_os_lwip_rand())
unsigned int mini_os_lwip_rand(void);

#endif
