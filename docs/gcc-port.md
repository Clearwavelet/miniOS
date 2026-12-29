# GCC / Binutils 移植

全部产物位于 `gcc-port/`（不放 `/tmp`）：`gcc_src15/`、`gcc_cross_build/`、`gcc_build15/`、`riscv_gmp/`、`riscv_mpfr/`、`riscv_mpc/`、`mpc_inst/`、`riscv_wrap/`、`riscv_std/`、`riscv_supc/`、`riscv_stdlib/`、`binutils_build_r/`、`binutils-2.47/`、`startup.c`、`logs/`。

## 目标与配置
- GCC 15.2.0，`--target=riscv64-elf --enable-languages=c`，freestanding（`--with-c-library=none`、`--disable-libstdc++ --disable-libgomp --disable-libquadmath --disable-multilib --disable-shared --disable-nls --disable-threads --disable-bootstrap --disable-libcody`、`--enable-lto=no`）。
- 主机工具：brew `gcc-16`/`g++-16`（`CC_FOR_BUILD`/`CXX_FOR_BUILD`）。
- 交叉库：GMP 6.3.0 / MPFR 4.2.2 / MPC 1.3.1 先为 RISC-V 构建（`riscv_wrap` 包装器，`-mcmodel=medany`、`-mabi=lp64`、`-nostdlib`、链接 `build/libc/libc.a` + libgcc）。
- `libiberty` 的 `HAVE_*_H` 宏（`LIMITS_H`、`FCNTL_H`、`SYS_TIME_H`、`FNMATCH_H`）手动补入 `gcc_cross_build/libiberty/config.h`（configure 的 `-E` 探针不匹配 wrapper）。
- libstdc++ 运行时手工构建：`riscv_supc/libsupc++.a`（`libsupc++/*.cc`）+ `riscv_stdlib/libstd_stub.a`（`src/c++98`/`c++11`，ABI 1 与 ABI 0 双版本）；wrapper 链接时 `libc.a libsupc++.a libstd_stub.a` 各列两次（单次归档搜索需重复）。

## 链接与启动
- `xgcc`/`cc1`/`as`/`ld` 重链：`-Wl,-Ttext=0x80401000 -Wl,-e,_start`，first `LOAD` VA = `0x80400000`（与 `PROC_VA_BASE` 一致，数据指针扫描为恒等映射，避免 vtable 指针错位 0x1000）。
- `gcc-port/startup.c` 的 `_start`：解析程序头找最小 LOAD `base_va`，运行 `.init_array`（地址/大小经 `-DINIT_ARRAY_ADDR`/`-DINIT_ARRAY_SIZE` 注入，须与上一次重链的地址匹配），再调 `main`。`as`/`ld` 用 `INIT_ARRAY_ADDR=0`/`SIZE=0`（带 `>=16` 守卫）。
- 产物手动 `riscv64-elf-strip` 到 `build/gcc.elf`/`build/cc1.elf`/`build/as.elf`/`build/ld.elf`（`make clean` 后须重新 strip）。
- `gcc.elf`/`cc1.elf` 直接从内核嵌入 blob 加载（绕过 `loadbuf`/`MAX_FILE_SIZE`）。

## 已验证
- `gcc --version` → `gcc (GCC) 15.2.0`。
- `gcc -c test.c -o test.o`：cc1/as 均退出 0。
- `gcc -nostartfiles -nostdlib -Wl,-e,_start test2.c -o test2`（`test2.c` 自带 `_start` 调 `main` 后 `ecall` SYS_EXIT）：`./test2; echo rc=$?` → `rc=42`。
- 注意：默认 `gcc test.c -o test` 会因缺 `crt0.o`/`crtbegin.o` 而失败（driver 默认添加）；freestanding 程序须用 `-nostartfiles` 或自带 `_start`。
