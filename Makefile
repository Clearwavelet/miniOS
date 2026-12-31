CC      := riscv64-elf-gcc
GCC_LIB := $(shell $(CC) -march=rv64imac -mabi=lp64 -print-libgcc-file-name 2>/dev/null)
QEMU    := qemu-system-riscv64

CFLAGS  := -mcmodel=medany -mabi=lp64d -march=rv64imacd_zicsr \
           -ffreestanding -fno-common -fno-stack-protector \
           -O2 -Ikernel/include -Ilibc/include -Wall -Wextra -nostdlib -nostartfiles \
           -Wl,-nmagic -MMD -MP $(EXTRA_CFLAGS)

PFLAGS  := -mcmodel=medany -mabi=lp64 -march=rv64imac_zicsr \
           -ffreestanding -fno-stack-protector -O2 -Wall \
           -Ilibc/include \
           -nostdlib -nostartfiles -T programs/programs.lds \
           -Wl,-nmagic -MMD -MP $(EXTRA_CFLAGS)

EXTRA_CFLAGS ?=

# lwIP is built as part of the kernel, with its port headers first in the
# include path.  The rest of the kernel keeps using its freestanding libc
# headers (in particular the static string routines in kernel/include).
LWIP_INCLUDES := -Ikernel/lwip -Ivendor/lwip/src/include

# ---- kernel diagnostics ----------------------------------------------
# Off by default: an interactive shell must not have probe lines injected
# into its output.  `make TRACE=1` puts them back when debugging.
TRACE ?= 0
ifeq ($(TRACE),1)
CFLAGS += -DMINIOS_TRACE=1
endif
# Same problem as BOOT_IMG: changing TRACE on the command line does not make
# anything stale, so `make TRACE=0` after `make TRACE=1` would reuse the traced
# objects.  The stamp file is a prerequisite of every kernel object and only
# changes its mtime when the value actually changes (see TRACE_STAMP below).

BUILD   := build

# ---- which RAMFS file becomes PID 1 ----
# Default: BusyBox (busybox.elf, ash) as PID 1; if missing, the kernel
# falls back to its own shell (shell_loop).  `make BOOT_IMG=<file>` boots
# another image instead.  Quotes are put in by the recipe's shell, not
# by the command line, so the C macro really expands to a string literal.
# The value is also written to a stamp file that main.o depends on: a make
# variable on the command line does not invalidate anything that is already
# built, so without this switching BOOT_IMG silently reuses the old main.o.
BOOT_IMG ?=
ifneq ($(BOOT_IMG),)
CFLAGS += -D'MINIOS_BOOT_IMG="$(BOOT_IMG)"'
endif
BOOT_STAMP := $(BUILD)/.boot_img
_boot_stamp := $(shell mkdir -p $(BUILD); printf '%s' '$(BOOT_IMG)' > $(BOOT_STAMP).new; \
    if [ -f $(BOOT_STAMP) ] && cmp -s $(BOOT_STAMP).new $(BOOT_STAMP); then rm -f $(BOOT_STAMP).new; \
    else mv $(BOOT_STAMP).new $(BOOT_STAMP); fi)

TRACE_STAMP := $(BUILD)/.trace
_trace_stamp := $(shell mkdir -p $(BUILD); printf '%s' '$(TRACE)' > $(TRACE_STAMP).new; \
    if [ -f $(TRACE_STAMP) ] && cmp -s $(TRACE_STAMP).new $(TRACE_STAMP); then rm -f $(TRACE_STAMP).new; \
    else mv $(TRACE_STAMP).new $(TRACE_STAMP); fi)

LWIP_SRCS := core/init.c core/mem.c core/memp.c core/pbuf.c core/netif.c \
             core/def.c core/inet_chksum.c core/raw.c core/udp.c \
             core/tcp.c core/tcp_in.c core/tcp_out.c core/timeouts.c \
             core/dns.c core/ip.c core/stats.c \
             core/ipv4/ip4.c core/ipv4/ip4_addr.c core/ipv4/icmp.c \
             core/ipv4/etharp.c netif/ethernet.c
LWIP_OBJS := $(LWIP_SRCS:%.c=$(BUILD)/lwip/%.o)

KERNEL_OBJS := $(BUILD)/start.o $(BUILD)/main.o $(BUILD)/diskfs.o \
               $(BUILD)/shell.o $(BUILD)/basic.o $(BUILD)/elf.o \
               $(BUILD)/string_impl.o $(BUILD)/virtio.o \
               $(BUILD)/virtio_blk.o $(BUILD)/virtio_net.o \
               $(BUILD)/net_port.o $(BUILD)/socket.o $(BUILD)/proc.o $(BUILD)/trap.o \
               $(LWIP_OBJS)

all: $(BUILD)/kernel.elf $(BUILD)/disk.img

$(BUILD)/kernel.elf: $(KERNEL_OBJS)
	$(CC) $(CFLAGS) -T kernel/linker.ld -o $@ $(KERNEL_OBJS)

$(BUILD)/start.o: kernel/start.S $(TRACE_STAMP)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/main.o: kernel/main.c $(BOOT_STAMP) $(TRACE_STAMP)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/diskfs.o: kernel/diskfs.c $(TRACE_STAMP)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/virtio_blk.o: kernel/virtio_blk.c $(TRACE_STAMP)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/shell.o: kernel/shell.c $(TRACE_STAMP)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/string_impl.o: kernel/string_impl.c $(TRACE_STAMP)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/virtio.o: kernel/virtio.c $(TRACE_STAMP)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/virtio_net.o: kernel/virtio_net.c $(TRACE_STAMP)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(LWIP_INCLUDES) -c $< -o $@

$(BUILD)/net_port.o: kernel/net_port.c $(TRACE_STAMP)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(LWIP_INCLUDES) -c $< -o $@

$(BUILD)/socket.o: kernel/socket.c $(TRACE_STAMP)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(LWIP_INCLUDES) -c $< -o $@

$(BUILD)/lwip/%.o: vendor/lwip/src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(LWIP_INCLUDES) -c $< -o $@

$(BUILD)/basic.o: kernel/basic.c $(TRACE_STAMP)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/elf.o: kernel/elf.c $(TRACE_STAMP)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/proc.o: kernel/proc.c $(TRACE_STAMP)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/trap.o: kernel/trap.S $(TRACE_STAMP)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

# ---- freestanding libc ----
AR      := riscv64-elf-ar
LIBC_SRCS := extra sys string stdio stdlib dir setjmp signal libgen poll ioctl net mman resource time passwd statfs getopt fnmatch sscanf mathf bbstubs alloca wchar ctype dlfcn
LIBC_OBJS := $(LIBC_SRCS:%=$(BUILD)/libc/%.o)
CRT0    := $(BUILD)/libc/crt0.o
LIBA    := $(BUILD)/libc/libc.a

$(CRT0): libc/crt0.S
	@mkdir -p $(BUILD)/libc
	$(CC) $(PFLAGS) -c $< -o $@

$(BUILD)/libc/%.o: libc/%.c
	@mkdir -p $(BUILD)/libc
	$(CC) $(PFLAGS) -c $< -o $@

-include $(wildcard $(BUILD)/*.d) $(wildcard $(BUILD)/libc/*.d) \
         $(wildcard $(BUILD)/lwip/*.d) $(wildcard $(BUILD)/lwip/*/*.d)

$(LIBA): $(LIBC_OBJS)
	$(AR) rcs $@ $(LIBC_OBJS)

# lp64d (hard-float) libc for the sysroot: `gcc -lc` links lp64d objects,
# and ld refuses to mix float ABIs.  The lp64 $(LIBA) above stays for
# BusyBox / kernel programs.
$(BUILD)/sysroot/libc_d.a: $(LIBC_SRCS:%=libc/%.c) $(wildcard libc/include/*.h) $(wildcard libc/include/*/*.h)
	@mkdir -p $(BUILD)/sysroot/libc_d
	@for n in $(LIBC_SRCS); do \
	  $(CC) -mcmodel=medany -mabi=lp64d -march=rv64imacd_zicsr -ffreestanding -fno-common -fno-stack-protector -O2 -Ilibc/include -nostdlib -nostartfiles -c libc/$$n.c -o $(BUILD)/sysroot/libc_d/$$n.o || exit 1; \
	done
	$(AR) rcs $@ $(BUILD)/sysroot/libc_d/*.o

# ---- user programs ----
$(BUILD)/argtest.elf: programs/argtest.c $(CRT0) $(LIBA)
	@mkdir -p $(BUILD)
	$(CC) $(PFLAGS) $< $(CRT0) $(LIBA) $(GCC_LIB) -o $@

$(BUILD)/hello.elf: programs/hello.c $(CRT0) $(LIBA)
	@mkdir -p $(BUILD)
	$(CC) $(PFLAGS) $< $(CRT0) $(LIBA) $(GCC_LIB) -o $@

$(BUILD)/curl.elf: programs/curl.c $(CRT0) $(LIBA)
	@mkdir -p $(BUILD)
	$(CC) $(PFLAGS) $< $(CRT0) $(LIBA) $(GCC_LIB) -o $@

$(BUILD)/editor.elf: programs/editor.c $(CRT0) $(LIBA)
	@mkdir -p $(BUILD)
	$(CC) $(PFLAGS) $< $(CRT0) $(LIBA) $(GCC_LIB) -o $@

# kilo: antirez/kilo (BSD 2-Clause), vendored at vendor/kilo/kilo.c
$(BUILD)/kilo.elf: vendor/kilo/kilo.c $(CRT0) $(LIBA)
	@mkdir -p $(BUILD)
	$(CC) $(PFLAGS) $< $(CRT0) $(LIBA) $(GCC_LIB) -o $@

$(BUILD)/fact.elf: programs/fact.c $(CRT0) $(LIBA)
	@mkdir -p $(BUILD)
	$(CC) $(PFLAGS) $< $(CRT0) $(LIBA) $(GCC_LIB) -o $@

$(BUILD)/lctest.elf: programs/lctest.c $(CRT0) $(LIBA)
	@mkdir -p $(BUILD)
	$(CC) $(PFLAGS) $< $(CRT0) $(LIBA) $(GCC_LIB) -o $@

# kernel/ramfs.c names the embedded blobs, so the generated blob table has
# to exist before it is compiled.
$(BUILD)/diskfs.o: $(TRACE_STAMP)

$(BUILD)/fmttest.elf: programs/fmttest.c $(CRT0) $(LIBA)
	@mkdir -p $(BUILD)
	$(CC) $(PFLAGS) $< $(CRT0) $(LIBA) $(GCC_LIB) -o $@

$(BUILD)/fptest.elf: programs/fptest.c $(CRT0) $(LIBA)
	@mkdir -p $(BUILD)
	$(CC) $(PFLAGS) $< $(CRT0) $(LIBA) $(GCC_LIB) -o $@

$(BUILD)/seektest.elf: programs/seektest.c $(CRT0) $(LIBA)
	@mkdir -p $(BUILD)
	$(CC) $(PFLAGS) $< $(CRT0) $(LIBA) $(GCC_LIB) -o $@

$(BUILD)/elfdump.elf: programs/elfdump.c $(CRT0) $(LIBA)
	@mkdir -p $(BUILD)
	$(CC) $(PFLAGS) $< $(CRT0) $(LIBA) $(GCC_LIB) -o $@

$(BUILD)/seektest2.elf: programs/seektest2.c $(CRT0) $(LIBA)
	@mkdir -p $(BUILD)
	$(CC) $(PFLAGS) $< $(CRT0) $(LIBA) $(GCC_LIB) -o $@

$(BUILD)/seektest3.elf: programs/seektest3.c $(CRT0) $(LIBA)
	@mkdir -p $(BUILD)
	$(CC) $(PFLAGS) $< $(CRT0) $(LIBA) $(GCC_LIB) -o $@

$(BUILD)/bfdtest.elf: programs/bfdtest.c $(CRT0) $(LIBA)
	@mkdir -p $(BUILD)
	$(CC) $(PFLAGS) $< $(CRT0) $(LIBA) $(GCC_LIB) -o $@

$(BUILD)/as.elf: gcc-port/binutils_build_r/gas/as-new
	@mkdir -p $(BUILD)
	riscv64-elf-strip $< -o $@

$(BUILD)/ld.elf: gcc-port/binutils_build_r/ld/ld-new
	@mkdir -p $(BUILD)
	riscv64-elf-strip $< -o $@

# ---- busybox cross build ----
# The source tree lives inside the project (vendor/): /tmp trees get reaped
# by the system mid-session and take the build config with them.
BBTREE  ?= $(CURDIR)/vendor/busybox-1.36.1
BB_CFLAGS := -O2 -mcmodel=medany -mabi=lp64 -march=rv64imac_zicsr \
             -ffreestanding -fno-common -fno-stack-protector \
             -Wno-error=implicit-function-declaration \
             -Wno-error=incompatible-pointer-types \
             -Wno-error=int-conversion

$(BBTREE)/.config.stamp: configs/miniOS_defconfig
	cd $(BBTREE) && $(MAKE) -s allnoconfig HOSTCC=gcc >/dev/null
	cd $(BBTREE) && while read sym; do \
	    case "$$sym" in ''|\#*) ;; *) sed -i '' "s|^# CONFIG_$$sym is not set|CONFIG_$$sym=y|" .config ;; esac; \
	done < $(CURDIR)/configs/miniOS_defconfig
	cd $(BBTREE) && yes "" | $(MAKE) -s oldconfig HOSTCC=gcc >/dev/null 2>&1
	@# hush runs external applets by re-execing busybox itself (tryexec in
	@# shell/ash.c).  The default path /proc/self/exe does not exist on
	@# miniOS; point it at the ramfs file the kernel can actually execve.
	cd $(BBTREE) && sed -i '' 's|^CONFIG_BUSYBOX_EXEC_PATH=.*|CONFIG_BUSYBOX_EXEC_PATH="/busybox.elf"|' .config
	touch $@

$(BUILD)/busybox.elf: $(BBTREE)/.config.stamp $(CRT0) $(LIBA) $(wildcard libc/include/*.h libc/include/*/*.h)
	@# BusyBox's own make only looks at its own objects: when $(LIBA) or a libc
	@# header changed it still reports busybox_unstripped as up to date, and this
	@# recipe would copy a binary linked/compiled against the previous libc.
	@# A newer libc.a only needs a relink; a newer header needs recompilation.
	@if [ -f $(BBTREE)/busybox_unstripped ] && { [ $(LIBA) -nt $(BBTREE)/busybox_unstripped ] || \
	    find libc/include -name '*.h' -newer $(BBTREE)/busybox_unstripped | grep -q .; }; then \
	    echo "  REBUILD busybox (libc.a or a libc header is newer)"; \
	    rm -f $(BBTREE)/busybox_unstripped $(BBTREE)/busybox; \
	    find $(BBTREE) -name '*.o' -delete; \
	fi
	cd $(BBTREE) && $(MAKE) -s -k -j8 busybox \
	    CC=$(CC) CROSS_COMPILE=riscv64-elf- LD=riscv64-elf-ld \
	    AR=riscv64-elf-ar STRIP=riscv64-elf-strip SKIP_STRIP=y \
	    CFLAGS="$(BB_CFLAGS) -std=gnu99" \
	    CPPFLAGS="-I$(BBTREE)/include -I$(BBTREE)/libbb -include $(BBTREE)/include/autoconf.h -include linux/ioctl.h -include bbver.h -I$(CURDIR)/libc/include -D_GNU_SOURCE -DNDEBUG" \
	    LDFLAGS="-T $(CURDIR)/programs/programs.lds -Wl,-nmagic" \
	    EXTRA_LDFLAGS="-nostdlib" \
	    cmd_busybox__='$(CC) $$(CFLAGS_busybox) $$(LDFLAGS) $$(EXTRA_LDFLAGS) $(CURDIR)/$(CRT0) -Wl,--start-group -o $$@ $$(core-y) $$(libs-y) $(CURDIR)/$(LIBA) -Wl,--end-group $(GCC_LIB) && scripts/generate_BUFSIZ.sh --post include/common_bufsiz.h'
	cp $(BBTREE)/busybox_unstripped $@

# ---- boot/rootfs image (host-built, vmlinux-style decoupling) ----
$(BUILD)/sysroot/crtbegin.o: gcc-port/empty.c
	@mkdir -p $(BUILD)/sysroot
	$(CC) $(PFLAGS) -c $< -o $@

$(BUILD)/sysroot/crt0_d.o: libc/crt0.S
	@mkdir -p $(BUILD)/sysroot
	$(CC) -mcmodel=medany -mabi=lp64d -march=rv64imacd_zicsr -ffreestanding -nostdlib -nostartfiles -c $< -o $@

$(BUILD)/sysroot/crtbegin_d.o: gcc-port/empty.c
	@mkdir -p $(BUILD)/sysroot
	$(CC) -mcmodel=medany -mabi=lp64d -march=rv64imacd_zicsr -ffreestanding -nostdlib -nostartfiles -c $< -o $@

$(BUILD)/sysroot/crtend_d.o: gcc-port/empty.c
	@mkdir -p $(BUILD)/sysroot
	$(CC) -mcmodel=medany -mabi=lp64d -march=rv64imacd_zicsr -ffreestanding -nostdlib -nostartfiles -c $< -o $@

$(BUILD)/sysroot/crtend.o: gcc-port/empty.c
	@mkdir -p $(BUILD)/sysroot
	$(CC) $(PFLAGS) -c $< -o $@

LGX_MEMBERS := _negdi2 _lshrdi3 _ashldi3 _ashrdi3 _cmpdi2 _ucmpdi2 _absvsi2 _absvdi2 _addvsi3 _addvdi3 _subvsi3 _subvdi3 _mulvsi3 _mulvdi3 _negvsi2 _negvdi2 _ffssi2 _ffsdi2 _clz _clzsi2 _clzdi2 _ctzsi2 _ctzdi2 _popcount_tab _popcountsi2 _popcountdi2 _paritysi2 _paritydi2 _bswapsi2 _bswapdi2 _clrsbsi2 _clrsbdi2 _divdi3 _moddi3 _divmoddi4 _udivdi3 _udivmoddi4 muldi3
$(BUILD)/sysroot/libgcc_min.a: gcc-port/gcc_cross_build/gcc/libgcc.a
	@mkdir -p $(BUILD)/sysroot/.lgx
	cd $(BUILD)/sysroot/.lgx && riscv64-elf-ar x ../../../gcc-port/gcc_cross_build/gcc/libgcc.a $(LGX_MEMBERS:%=%.o) && riscv64-elf-ar rcs ../libgcc_min.a $(LGX_MEMBERS:%=%.o)

$(BUILD)/gcc.elf: gcc-port/gcc_cross_build/gcc/xgcc
	@mkdir -p $(BUILD)
	riscv64-elf-strip $< -o $@

$(BUILD)/cc1.elf: gcc-port/gcc_cross_build/gcc/cc1
	@mkdir -p $(BUILD)
	riscv64-elf-strip $< -o $@

$(BUILD)/disk.img: $(BUILD)/hello.elf $(BUILD)/editor.elf $(BUILD)/kilo.elf $(BUILD)/fact.elf $(BUILD)/lctest.elf $(BUILD)/argtest.elf $(BUILD)/fmttest.elf $(BUILD)/fptest.elf $(BUILD)/seektest.elf $(BUILD)/seektest2.elf $(BUILD)/seektest3.elf $(BUILD)/bfdtest.elf $(BUILD)/elfdump.elf $(BUILD)/busybox.elf $(BUILD)/curl.elf $(BUILD)/gcc.elf $(BUILD)/cc1.elf $(BUILD)/as.elf $(BUILD)/ld.elf $(CRT0) $(LIBA) $(BUILD)/sysroot/libc_d.a $(BUILD)/sysroot/crtbegin.o $(BUILD)/sysroot/crtend.o $(BUILD)/sysroot/crt0_d.o $(BUILD)/sysroot/crtbegin_d.o $(BUILD)/sysroot/crtend_d.o $(BUILD)/sysroot/libgcc_min.a $(BUILD)/sysroot/libgloss.a programs/sum.bas programs/count.bas programs/gosub.bas programs/applets.sh tools/mkdisk.py $(wildcard libc/include/*.h libc/include/*/*.h libc/include/*/*/*.h libc/include/*/*/*/*.h)
	@mkdir -p $(BUILD)
	python3 tools/mkdisk.py $@

# ---- single distributable image (kernel + disk) ----
$(BUILD)/miniOS.img: $(BUILD)/kernel.elf $(BUILD)/disk.img tools/mkboot.py
	python3 tools/mkboot.py

boot: $(BUILD)/miniOS.img
	python3 tools/boot.py $(BUILD)/miniOS.img

# ---- run ----

run: $(BUILD)/kernel.elf $(BUILD)/disk.img
	$(QEMU) -machine virt -nographic -bios none -kernel $(BUILD)/kernel.elf -m 512M \
		-drive id=drive0,file=$(BUILD)/disk.img,format=raw,if=none \
		-device virtio-blk-device,drive=drive0

test: $(BUILD)/kernel.elf $(BUILD)/disk.img
	chmod +x test.sh && ./test.sh $(QEMU)

debug: $(BUILD)/kernel.elf $(BUILD)/disk.img
	$(QEMU) -machine virt -nographic -bios none -kernel $(BUILD)/kernel.elf -m 512M -s -S \
		-drive id=drive0,file=$(BUILD)/disk.img,format=raw,if=none \
		-device virtio-blk-device,drive=drive0

clean:
	rm -rf $(BUILD)

.PHONY: all run debug test clean