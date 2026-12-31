#ifndef _GRP_H
#define _GRP_H
#ifdef __cplusplus
extern "C" {
#endif
#include <sys/types.h>

struct group {
    char  *gr_name;
    char  *gr_passwd;
    int    gr_gid;
    char **gr_mem;
};

extern struct group *getgrgid(int gid);
extern struct group *getgrnam(const char *name);
extern int initgroups(const char *user, gid_t group);
extern void endgrent(void);

#ifdef __cplusplus
}
#endif
#endif
