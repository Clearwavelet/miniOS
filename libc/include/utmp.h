#ifndef _UTMP_H
#define _UTMP_H
#ifdef __cplusplus
extern "C" {
#endif

#define UT_NAMESIZE 32
#define UT_IDSIZE   6

struct utmp {
    char  ut_line[UT_IDSIZE];
    long  ut_type;
    struct {
        int tv_sec;
        int tv_usec;
    } ut_tv;
    char  ut_id[4];
    char  ut_user[UT_NAMESIZE];
    short ut_pad[6];
};

#define EMPTY 7
#define USER_PROCESS 7
#define INIT_PROCESS 5
#define LOGIN_PROCESS 6
#define DEAD_PROCESS 8
#define BOOT_TIME 2
#define RUN_LVL 1
#define NEW_TIME 6

extern struct utmp *getutent(void);
extern int pututline(struct utmp *ut);
extern void endutent(void);
extern void setutent(void);

#ifdef __cplusplus
}
#endif
#endif
