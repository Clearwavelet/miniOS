#ifndef _PWD_H
#define _PWD_H
#ifdef __cplusplus
extern "C" {
#endif

struct passwd {
    char *pw_name;
    char *pw_passwd;
    int   pw_uid;
    int   pw_gid;
    char *pw_gecos;
    char *pw_dir;
    char *pw_shell;
};

extern struct passwd *getpwuid(int uid);
extern struct passwd *getpwnam(const char *name);

#ifdef __cplusplus
}
#endif
#endif
