#ifndef _FNMATCH_H
#define _FNMATCH_H
#ifdef __cplusplus
extern "C" {
#endif
#include <stddef.h>

#define FNM_PATHNAME  0x0001
#define FNM_NOESCAPE  0x0002
#define FNM_CASEFOLD  0x0004
#define FNM_PERIOD    0x0008
#define FNM_NOMATCH   1
#define FNM_FILE_NAME 0x0010
#define FNM_LEADING_DIR 0x0020
#define FNM_SYMB_LINKS 0x0040

int fnmatch(const char *pattern, const char *string, int flags);

#ifdef __cplusplus
}
#endif
#endif
