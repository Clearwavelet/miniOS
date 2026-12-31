cmd_shell/hush.o := riscv64-elf-gcc -Wp,-MD,shell/.hush.o.d  -I/Users/clearwave/Desktop/miniOS/vendor/busybox-1.36.1/include -I/Users/clearwave/Desktop/miniOS/vendor/busybox-1.36.1/libbb -include /Users/clearwave/Desktop/miniOS/vendor/busybox-1.36.1/include/autoconf.h -include linux/ioctl.h -include bbver.h -I/Users/clearwave/Desktop/miniOS/libc/include -D_GNU_SOURCE -DNDEBUG -O2 -mcmodel=medany -mabi=lp64 -march=rv64imac_zicsr -ffreestanding -fno-common -fno-stack-protector -Wno-error=implicit-function-declaration -Wno-error=incompatible-pointer-types -Wno-error=int-conversion -std=gnu99    -DKBUILD_BASENAME='"hush"'  -DKBUILD_MODNAME='"hush"' -c -o shell/hush.o shell/hush.c

deps_shell/hush.o := \
  shell/hush.c \
    $(wildcard include/config/hush.h) \
    $(wildcard include/config/sh/is/hush.h) \
    $(wildcard include/config/bash/is/hush.h) \
    $(wildcard include/config/shell/hush.h) \
    $(wildcard include/config/hush/random/support.h) \
    $(wildcard include/config/hush/case.h) \
    $(wildcard include/config/feature/sh/embedded/scripts.h) \
    $(wildcard include/config/shell/ash.h) \
    $(wildcard include/config/hush/bash/compat.h) \
    $(wildcard include/config/hush/test.h) \
    $(wildcard include/config/hush/fast.h) \
    $(wildcard include/config/hush/dollar/ops.h) \
    $(wildcard include/config/feature/sh/standalone.h) \
    $(wildcard include/config/hush/interactive.h) \
    $(wildcard include/config/feature/editing.h) \
    $(wildcard include/config/feature/editing/fancy/prompt.h) \
    $(wildcard include/config/feature/editing/save/on/exit.h) \
    $(wildcard include/config/hush/if.h) \
    $(wildcard include/config/hush/loops.h) \
    $(wildcard include/config/has/keywords.h) \
    $(wildcard include/config/has/no/keywords.h) \
    $(wildcard include/config/hush/lineno/var.h) \
    $(wildcard include/config/hush/local.h) \
    $(wildcard include/config/hush/export.h) \
    $(wildcard include/config/hush/readonly.h) \
    $(wildcard include/config/hush/functions.h) \
    $(wildcard include/config/hush/job.h) \
    $(wildcard include/config/hush/mode/x.h) \
    $(wildcard include/config/hush/set.h) \
    $(wildcard include/config/hush/getopts.h) \
    $(wildcard include/config/hush/trap.h) \
    $(wildcard include/config/hush/memleak.h) \
    $(wildcard include/config/feature/editing/max/len.h) \
    $(wildcard include/config/hush/echo.h) \
    $(wildcard include/config/hush/help.h) \
    $(wildcard include/config/hush/printf.h) \
    $(wildcard include/config/hush/read.h) \
    $(wildcard include/config/hush/type.h) \
    $(wildcard include/config/hush/times.h) \
    $(wildcard include/config/hush/umask.h) \
    $(wildcard include/config/hush/unset.h) \
    $(wildcard include/config/hush/kill.h) \
    $(wildcard include/config/hush/wait.h) \
    $(wildcard include/config/hush/ulimit.h) \
    $(wildcard include/config/feature/clean/up.h) \
    $(wildcard include/config/feature/check/unicode/in/env.h) \
    $(wildcard include/config/unicode/using/locale.h) \
    $(wildcard include/config/hush/brace/expansion.h) \
    $(wildcard include/config/hush/tick.h) \
    $(wildcard include/config/feature/sh/math.h) \
    $(wildcard include/config/feature/tab/completion.h) \
    $(wildcard include/config/hush/command.h) \
    $(wildcard include/config/feature/sh/nofork.h) \
    $(wildcard include/config/hush/savehistory.h) \
    $(wildcard include/config/feature/sh/histfilesize.h) \
    $(wildcard include/config/feature/sh/extra/quiet.h) \
    $(wildcard include/config/hush/export/n.h) \
    $(wildcard include/config/hush/bash/source/curdir.h) \
  /Users/clearwave/Desktop/miniOS/libc/include/linux/ioctl.h \
  /Users/clearwave/Desktop/miniOS/libc/include/sys/ioctl.h \
  /Users/clearwave/Desktop/miniOS/libc/include/linux/sockios.h \
  /Users/clearwave/Desktop/miniOS/libc/include/bbver.h \
  /Users/clearwave/Desktop/miniOS/libc/include/malloc.h \
  /Users/clearwave/Desktop/miniOS/libc/include/stdlib.h \
  /Users/clearwave/Desktop/miniOS/libc/include/stddef.h \
  /Users/clearwave/Desktop/miniOS/libc/include/getopt.h \
  /Users/clearwave/Desktop/miniOS/libc/include/glob.h \
  /Users/clearwave/Desktop/miniOS/libc/include/sys/types.h \
  /Users/clearwave/Desktop/miniOS/libc/include/sys/times.h \
  /Users/clearwave/Desktop/miniOS/libc/include/sys/utsname.h \
  /Users/clearwave/Desktop/miniOS/vendor/busybox-1.36.1/include/busybox.h \
    $(wildcard include/config/feature/prefer/applets.h) \
    $(wildcard include/config/feature/suid.h) \
    $(wildcard include/config/feature/installer.h) \
    $(wildcard include/config/build/libbusybox.h) \
    $(wildcard include/config/feature/shared/busybox.h) \
  /Users/clearwave/Desktop/miniOS/vendor/busybox-1.36.1/include/libbb.h \
    $(wildcard include/config/feature/shadowpasswds.h) \
    $(wildcard include/config/use/bb/shadow.h) \
    $(wildcard include/config/selinux.h) \
    $(wildcard include/config/feature/utmp.h) \
    $(wildcard include/config/locale/support.h) \
    $(wildcard include/config/use/bb/pwd/grp.h) \
    $(wildcard include/config/lfs.h) \
    $(wildcard include/config/feature/buffers/go/on/stack.h) \
    $(wildcard include/config/feature/buffers/go/in/bss.h) \
    $(wildcard include/config/extra/cflags.h) \
    $(wildcard include/config/variable/arch/pagesize.h) \
    $(wildcard include/config/feature/verbose.h) \
    $(wildcard include/config/feature/etc/services.h) \
    $(wildcard include/config/feature/ipv6.h) \
    $(wildcard include/config/feature/seamless/xz.h) \
    $(wildcard include/config/feature/seamless/lzma.h) \
    $(wildcard include/config/feature/seamless/bz2.h) \
    $(wildcard include/config/feature/seamless/gz.h) \
    $(wildcard include/config/feature/seamless/z.h) \
    $(wildcard include/config/float/duration.h) \
    $(wildcard include/config/feature/check/names.h) \
    $(wildcard include/config/long/opts.h) \
    $(wildcard include/config/feature/pidfile.h) \
    $(wildcard include/config/feature/syslog.h) \
    $(wildcard include/config/feature/syslog/info.h) \
    $(wildcard include/config/warn/simple/msg.h) \
    $(wildcard include/config/feature/individual.h) \
    $(wildcard include/config/echo.h) \
    $(wildcard include/config/sleep.h) \
    $(wildcard include/config/printf.h) \
    $(wildcard include/config/test.h) \
    $(wildcard include/config/test1.h) \
    $(wildcard include/config/test2.h) \
    $(wildcard include/config/kill.h) \
    $(wildcard include/config/killall.h) \
    $(wildcard include/config/killall5.h) \
    $(wildcard include/config/chown.h) \
    $(wildcard include/config/ls.h) \
    $(wildcard include/config/xxx.h) \
    $(wildcard include/config/route.h) \
    $(wildcard include/config/feature/hwib.h) \
    $(wildcard include/config/desktop.h) \
    $(wildcard include/config/feature/crond/d.h) \
    $(wildcard include/config/feature/setpriv/capabilities.h) \
    $(wildcard include/config/run/init.h) \
    $(wildcard include/config/feature/securetty.h) \
    $(wildcard include/config/pam.h) \
    $(wildcard include/config/use/bb/crypt.h) \
    $(wildcard include/config/feature/adduser/to/group.h) \
    $(wildcard include/config/feature/del/user/from/group.h) \
    $(wildcard include/config/ioctl/hex2str/error.h) \
    $(wildcard include/config/feature/editing/history.h) \
    $(wildcard include/config/feature/username/completion.h) \
    $(wildcard include/config/feature/editing/savehistory.h) \
    $(wildcard include/config/feature/editing/vi.h) \
    $(wildcard include/config/pmap.h) \
    $(wildcard include/config/feature/show/threads.h) \
    $(wildcard include/config/feature/ps/additional/columns.h) \
    $(wildcard include/config/feature/topmem.h) \
    $(wildcard include/config/feature/top/smp/process.h) \
    $(wildcard include/config/pgrep.h) \
    $(wildcard include/config/pkill.h) \
    $(wildcard include/config/pidof.h) \
    $(wildcard include/config/sestatus.h) \
    $(wildcard include/config/unicode/support.h) \
    $(wildcard include/config/feature/mtab/support.h) \
    $(wildcard include/config/feature/devfs.h) \
  /Users/clearwave/Desktop/miniOS/vendor/busybox-1.36.1/include/platform.h \
    $(wildcard include/config/werror.h) \
    $(wildcard include/config/big/endian.h) \
    $(wildcard include/config/little/endian.h) \
    $(wildcard include/config/nommu.h) \
  /Users/clearwave/Desktop/miniOS/libc/include/limits.h \
  /Users/clearwave/Desktop/miniOS/libc/include/byteswap.h \
  /Users/clearwave/Desktop/miniOS/libc/include/endian.h \
  /Users/clearwave/Desktop/miniOS/libc/include/stdint.h \
  /Users/clearwave/Desktop/miniOS/libc/include/stdbool.h \
  /Users/clearwave/Desktop/miniOS/libc/include/unistd.h \
  /Users/clearwave/Desktop/miniOS/libc/include/stdarg.h \
  /Users/clearwave/Desktop/miniOS/libc/include/ctype.h \
  /Users/clearwave/Desktop/miniOS/libc/include/dirent.h \
  /Users/clearwave/Desktop/miniOS/libc/include/errno.h \
  /Users/clearwave/Desktop/miniOS/libc/include/fcntl.h \
  /Users/clearwave/Desktop/miniOS/libc/include/inttypes.h \
  /Users/clearwave/Desktop/miniOS/libc/include/netdb.h \
  /Users/clearwave/Desktop/miniOS/libc/include/sys/socket.h \
  /Users/clearwave/Desktop/miniOS/libc/include/setjmp.h \
  /Users/clearwave/Desktop/miniOS/libc/include/signal.h \
  /Users/clearwave/Desktop/miniOS/libc/include/paths.h \
  /Users/clearwave/Desktop/miniOS/libc/include/stdio.h \
  /Users/clearwave/Desktop/miniOS/libc/include/string.h \
  /Users/clearwave/Desktop/miniOS/libc/include/strings.h \
  /Users/clearwave/Desktop/miniOS/libc/include/libgen.h \
  /Users/clearwave/Desktop/miniOS/libc/include/poll.h \
  /Users/clearwave/Desktop/miniOS/libc/include/sys/mman.h \
  /Users/clearwave/Desktop/miniOS/libc/include/sys/resource.h \
  /Users/clearwave/Desktop/miniOS/libc/include/sys/stat.h \
  /Users/clearwave/Desktop/miniOS/libc/include/time.h \
  /Users/clearwave/Desktop/miniOS/libc/include/sys/time.h \
  /Users/clearwave/Desktop/miniOS/libc/include/sys/sysmacros.h \
  /Users/clearwave/Desktop/miniOS/libc/include/sys/wait.h \
  /Users/clearwave/Desktop/miniOS/libc/include/termios.h \
  /Users/clearwave/Desktop/miniOS/libc/include/sys/param.h \
  /Users/clearwave/Desktop/miniOS/libc/include/pwd.h \
  /Users/clearwave/Desktop/miniOS/libc/include/grp.h \
  /Users/clearwave/Desktop/miniOS/libc/include/mntent.h \
  /Users/clearwave/Desktop/miniOS/libc/include/sys/statfs.h \
  /Users/clearwave/Desktop/miniOS/libc/include/arpa/inet.h \
  /Users/clearwave/Desktop/miniOS/libc/include/netinet/in.h \
  /Users/clearwave/Desktop/miniOS/vendor/busybox-1.36.1/include/xatonum.h \
  /Users/clearwave/Desktop/miniOS/vendor/busybox-1.36.1/include/applet_metadata.h \
    $(wildcard include/config/install/no/usr.h) \
  /Users/clearwave/Desktop/miniOS/vendor/busybox-1.36.1/include/unicode.h \
    $(wildcard include/config/last/supported/wchar.h) \
    $(wildcard include/config/unicode/combining/wchars.h) \
    $(wildcard include/config/unicode/wide/wchars.h) \
    $(wildcard include/config/unicode/bidi/support.h) \
    $(wildcard include/config/unicode/neutral/table.h) \
  shell/shell_common.h \
    $(wildcard include/config/ash/bash/compat.h) \
  shell/math.h \
    $(wildcard include/config/feature/sh/math/64.h) \
  shell/match.h \
  /Users/clearwave/Desktop/miniOS/vendor/busybox-1.36.1/include/NUM_APPLETS.h \

shell/hush.o: $(deps_shell/hush.o)

$(deps_shell/hush.o):
