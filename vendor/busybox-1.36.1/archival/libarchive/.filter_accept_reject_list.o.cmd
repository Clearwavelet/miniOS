cmd_archival/libarchive/filter_accept_reject_list.o := riscv64-elf-gcc -Wp,-MD,archival/libarchive/.filter_accept_reject_list.o.d  -I/Users/clearwave/Desktop/miniOS/vendor/busybox-1.36.1/include -I/Users/clearwave/Desktop/miniOS/vendor/busybox-1.36.1/libbb -include /Users/clearwave/Desktop/miniOS/vendor/busybox-1.36.1/include/autoconf.h -include linux/ioctl.h -include bbver.h -I/Users/clearwave/Desktop/miniOS/libc/include -D_GNU_SOURCE -DNDEBUG -O2 -mcmodel=medany -mabi=lp64 -march=rv64imac_zicsr -ffreestanding -fno-common -fno-stack-protector -Wno-error=implicit-function-declaration -Wno-error=incompatible-pointer-types -Wno-error=int-conversion -std=gnu99    -DKBUILD_BASENAME='"filter_accept_reject_list"'  -DKBUILD_MODNAME='"filter_accept_reject_list"' -c -o archival/libarchive/filter_accept_reject_list.o archival/libarchive/filter_accept_reject_list.c

deps_archival/libarchive/filter_accept_reject_list.o := \
  archival/libarchive/filter_accept_reject_list.c \
  /Users/clearwave/Desktop/miniOS/libc/include/linux/ioctl.h \
  /Users/clearwave/Desktop/miniOS/libc/include/sys/ioctl.h \
  /Users/clearwave/Desktop/miniOS/libc/include/linux/sockios.h \
  /Users/clearwave/Desktop/miniOS/libc/include/bbver.h \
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
    $(wildcard include/config/feature/prefer/applets.h) \
    $(wildcard include/config/long/opts.h) \
    $(wildcard include/config/feature/pidfile.h) \
    $(wildcard include/config/feature/syslog.h) \
    $(wildcard include/config/feature/syslog/info.h) \
    $(wildcard include/config/warn/simple/msg.h) \
    $(wildcard include/config/feature/individual.h) \
    $(wildcard include/config/shell/ash.h) \
    $(wildcard include/config/shell/hush.h) \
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
    $(wildcard include/config/feature/editing.h) \
    $(wildcard include/config/feature/editing/history.h) \
    $(wildcard include/config/feature/tab/completion.h) \
    $(wildcard include/config/feature/username/completion.h) \
    $(wildcard include/config/feature/editing/fancy/prompt.h) \
    $(wildcard include/config/feature/editing/savehistory.h) \
    $(wildcard include/config/feature/editing/vi.h) \
    $(wildcard include/config/feature/editing/save/on/exit.h) \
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
    $(wildcard include/config/feature/clean/up.h) \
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
  /Users/clearwave/Desktop/miniOS/libc/include/stddef.h \
  /Users/clearwave/Desktop/miniOS/libc/include/sys/types.h \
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
  /Users/clearwave/Desktop/miniOS/libc/include/stdlib.h \
  /Users/clearwave/Desktop/miniOS/libc/include/getopt.h \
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
  /Users/clearwave/Desktop/miniOS/vendor/busybox-1.36.1/include/bb_archive.h \
    $(wildcard include/config/feature/tar/uname/gname.h) \
    $(wildcard include/config/feature/tar/long/options.h) \
    $(wildcard include/config/tar.h) \
    $(wildcard include/config/dpkg.h) \
    $(wildcard include/config/dpkg/deb.h) \
    $(wildcard include/config/feature/tar/gnu/extensions.h) \
    $(wildcard include/config/feature/tar/to/command.h) \
    $(wildcard include/config/feature/tar/selinux.h) \
    $(wildcard include/config/cpio.h) \
    $(wildcard include/config/rpm2cpio.h) \
    $(wildcard include/config/rpm.h) \
    $(wildcard include/config/feature/ar/create.h) \
    $(wildcard include/config/feature/ar/long/filenames.h) \
    $(wildcard include/config/zcat.h) \

archival/libarchive/filter_accept_reject_list.o: $(deps_archival/libarchive/filter_accept_reject_list.o)

$(deps_archival/libarchive/filter_accept_reject_list.o):
