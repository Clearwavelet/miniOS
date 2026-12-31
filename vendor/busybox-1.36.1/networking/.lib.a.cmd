cmd_networking/lib.a := rm -f networking/lib.a; riscv64-elf-ar  rcs networking/lib.a networking/ifconfig.o networking/interface.o networking/parse_pasv_epsv.o networking/ping.o networking/wget.o
