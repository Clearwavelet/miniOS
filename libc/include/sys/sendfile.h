#ifndef _SYS_SENDFILE_H
#define _SYS_SENDFILE_H
#ifdef __cplusplus
extern "C" {
#endif
#include <sys/types.h>
extern ssize_t sendfile(int out_fd, int in_fd, off_t *offset, size_t count);
#ifdef __cplusplus
}
#endif
#endif
