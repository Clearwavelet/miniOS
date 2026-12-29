#ifndef _PATHS_H
#define _PATHS_H
#ifdef __cplusplus
extern "C" {
#endif

/* miniOS ramfs layout constants busybox may reference */
#define _PATH_DEV          "/dev/"
#define _PATH_DEVTTY       "/dev/tty"
#define _PATH_DEV_CONSOLE  "/dev/console"
#define _PATH_DEV_NULL     "/dev/null"
#define _PATH_DEVRANDOM    "/dev/random"
#define _PATH_DEVURANDOM   "/dev/urandom"
#define _PATH_DEV_ZERO     "/dev/zero"
#define _PATH_DEV_FULL     "/dev/full"
#define _PATH_TTY          "/dev/tty"
#define _PATH_TMP          "/tmp/"

#define _PATH_WTMP         "/var/log/wtmp"
#define _PATH_UTMP          "/var/run/utmp"
#define _PATH_LOG           "/var/log/messages"
#define _PATH_BTMP          "/var/log/btmp"
#define _PATH_LASTLOG       "/var/log/lastlog"

#ifdef __cplusplus
}
#endif
#endif
