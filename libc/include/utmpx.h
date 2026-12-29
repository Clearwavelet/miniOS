#ifndef _UTMPX_H
#define _UTMPX_H
#ifdef __cplusplus
extern "C" {
#endif

#include <utmp.h>

struct utmpx {
    char  ut_line[UT_IDSIZE];
    long  ut_type;
    struct {
        int tv_sec;
        int tv_usec;
    } ut_tv;
    char  ut_id[4];
    char  ut_user[UT_NAMESIZE];
    char  ut_host[16];
    int   ut_pid;
    short ut_pad[6];
};

extern struct utmpx *getutxent(void);
extern int pututxline(struct utmpx *ut);
extern void endutxent(void);
extern void setutxent(void);

#ifdef __cplusplus
}
#endif
#endif
