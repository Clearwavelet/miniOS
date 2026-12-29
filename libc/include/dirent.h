#ifndef _DIRENT_H
#define _DIRENT_H
#ifdef __cplusplus
extern "C" {
#endif
#include <sys/types.h>
/* linux_dirent64: d_ino u64, d_off s64, d_reclen u16, d_type u8, d_name */
struct dirent {
    unsigned long long d_ino;
    long long          d_off;
    unsigned short     d_reclen;
    unsigned char      d_type;
    char               d_name[256];
};
typedef struct DIR {
    int  fd;
    char buf[4096];
    long len;
    long pos;
} DIR;
DIR *opendir(const char *path);
struct dirent *readdir(DIR *d);
int  closedir(DIR *d);
#ifdef __cplusplus
}
#endif
#endif
