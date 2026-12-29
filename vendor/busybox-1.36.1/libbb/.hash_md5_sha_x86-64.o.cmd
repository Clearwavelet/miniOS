cmd_libbb/hash_md5_sha_x86-64.o := riscv64-elf-gcc -Wp,-MD,libbb/.hash_md5_sha_x86-64.o.d  -I/Users/clearwave/Desktop/miniOS/vendor/busybox-1.36.1/include -I/Users/clearwave/Desktop/miniOS/vendor/busybox-1.36.1/libbb -include /Users/clearwave/Desktop/miniOS/vendor/busybox-1.36.1/include/autoconf.h -include linux/ioctl.h -include bbver.h -I/Users/clearwave/Desktop/miniOS/libc/include -D_GNU_SOURCE -DNDEBUG -O2 -mcmodel=medany -mabi=lp64 -march=rv64imac_zicsr -ffreestanding -fno-common -fno-stack-protector -Wno-error=implicit-function-declaration -Wno-error=incompatible-pointer-types -Wno-error=int-conversion -std=gnu99       -c -o libbb/hash_md5_sha_x86-64.o libbb/hash_md5_sha_x86-64.S

deps_libbb/hash_md5_sha_x86-64.o := \
  libbb/hash_md5_sha_x86-64.S \
    $(wildcard include/config/sha1/small.h) \
  /Users/clearwave/Desktop/miniOS/libc/include/linux/ioctl.h \
  /Users/clearwave/Desktop/miniOS/libc/include/sys/ioctl.h \
  /Users/clearwave/Desktop/miniOS/libc/include/bbver.h \

libbb/hash_md5_sha_x86-64.o: $(deps_libbb/hash_md5_sha_x86-64.o)

$(deps_libbb/hash_md5_sha_x86-64.o):
