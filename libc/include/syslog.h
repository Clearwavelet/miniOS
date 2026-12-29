#ifndef _SYSLOG_H
#define _SYSLOG_H
#ifdef __cplusplus
extern "C" {
#endif
#define LOG_EMERG 0
#define LOG_ALERT 1
#define LOG_CRIT 2
#define LOG_ERR 3
#define LOG_WARNING 4
#define LOG_NOTICE 5
#define LOG_INFO 6
#define LOG_DEBUG 7
#define LOG_PID 0x01
#define LOG_CONS 0x02
void openlog(const char *ident, int logopt, int facility);
void closelog(void);
void syslog(int priority, const char *fmt, ...);
#define LOG_DAEMON 9
#define LOG_AUTH 4
#define LOG_LOCAL0 16
#define LOG_LOCAL7 23
#define LOG_USER 8
#define LOG_KERN 0

#ifdef __cplusplus
}
#endif
#endif
