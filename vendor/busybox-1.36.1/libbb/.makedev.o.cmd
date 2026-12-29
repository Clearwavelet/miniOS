cmd_libbb/makedev.o := riscv64-elf-gcc -Wp,-MD,libbb/.makedev.o.d  -I/Users/clearwave/Desktop/miniOS/vendor/busybox-1.36.1/include -I/Users/clearwave/Desktop/miniOS/vendor/busybox-1.36.1/libbb -include /Users/clearwave/Desktop/miniOS/vendor/busybox-1.36.1/include/autoconf.h -include linux/ioctl.h -include bbver.h -I/Users/clearwave/Desktop/miniOS/libc/include -D_GNU_SOURCE -DNDEBUG -O2 -mcmodel=medany -mabi=lp64 -march=rv64imac_zicsr -ffreestanding -fno-common -fno-stack-protector -Wno-error=implicit-function-declaration -Wno-error=incompatible-pointer-types -Wno-error=int-conversion -std=gnu99    -DKBUILD_BASENAME='"makedev"'  -DKBUILD_MODNAME='"makedev"' -c -o libbb/makedev.o libbb/makedev.c

deps_libbb/makedev.o := \
  libbb/makedev.c \
  /Users/clearwave/Desktop/miniOS/libc/include/linux/ioctl.h \
  /Users/clearwave/Desktop/miniOS/libc/include/sys/ioctl.h \
  /Users/clearwave/Desktop/miniOS/libc/include/bbver.h \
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
  /Users/clearwave/Desktop/miniOS/libc/include/features.h \
  /Users/clearwave/Desktop/miniOS/libc/include/sys/sysmacros.h \

libbb/makedev.o: $(deps_libbb/makedev.o)

$(deps_libbb/makedev.o):
