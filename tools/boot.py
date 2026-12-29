#!/usr/bin/env python3
"""Boot program for a miniOS single image.

Reads the miniOS.img header, extracts kernel.elf and disk.img into
build/boot/, then launches QEMU with the extracted kernel and disk.
Usage: python3 tools/boot.py [image] [extra qemu args...]
"""
import os, subprocess, sys
from mkboot import extract

img = sys.argv[1] if len(sys.argv) > 1 else "build/miniOS.img"
out_dir = "build/boot"
extract(img, out_dir)
extra = sys.argv[2:]
cmd = ["qemu-system-riscv64", "-machine", "virt", "-display", "none",
       "-serial", "stdio", "-monitor", "none", "-bios", "none",
       "-kernel", os.path.join(out_dir, "kernel.elf"), "-m", "512M",
       "-drive", f"id=drive0,file={os.path.join(out_dir, 'disk.img')},format=raw,if=none",
       "-device", "virtio-blk-device,drive=drive0"] + extra
print("boot: running", " ".join(cmd))
os.execvp(cmd[0], cmd)
