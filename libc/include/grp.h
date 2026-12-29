#ifndef _GRP_H
#define _GRP_H
#ifdef __cplusplus
extern "C" {
#endif

struct group {
    char  *gr_name;
    char  *gr_passwd;
    int    gr_gid;
    char **gr_mem;
};

extern struct group *getgrgid(int gid);
extern struct group *getgrnam(const char *name);

#ifdef __cplusplus
}
#endif
#endif
