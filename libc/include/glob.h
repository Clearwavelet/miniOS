#ifndef _GLOB_H
#define _GLOB_H
#ifdef __cplusplus
extern "C" {
#endif
#include <sys/types.h>
typedef struct glob_t {
    size_t gl_pathc;
    char **gl_pathv;
    size_t gl_flags_unused;
} glob_t;
#define GLOB_APPEND 0x1
#define GLOB_ERR 0x4
#define GLOB_NOCHECK 0x10
int glob(const char *, int, int (*)(const char *, struct glob_t *), glob_t *);
int globfree(glob_t *);
#define GLOB_NOMATCH 1
#define GLOB_NOSPACE 2
#define GLOB_ABORTED 3
#define GLOB_NOSORT 4
#ifdef __cplusplus
}
#endif
#endif
