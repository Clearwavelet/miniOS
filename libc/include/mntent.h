#ifndef _MNTENT_H
#define _MNTENT_H
#ifdef __cplusplus
extern "C" {
#endif

#include <stdio.h>

struct mntent {
    char *mnt_fsname;
    char *mnt_dir;
    char *mnt_type;
    char *mnt_opts;
    int   mnt_freq;
    int   mnt_passno;
};

extern FILE *setmntent(const char *filename, const char *mode);
extern struct mntent *getmntent(FILE *fp);
extern int endmntent(FILE *fp);
extern char *hasmntopt(struct mntent *mnt, const char *opt);

#ifdef __cplusplus
}
#endif
#endif
