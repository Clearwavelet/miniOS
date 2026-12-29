#!/usr/bin/env python3
"""Pack miniOS into a single distributable image.

Format (little-endian):
  header: magic b"MINIOSIMG", u32 kernel_len, u32 disk_len
  then kernel.elf bytes, then build/disk.img bytes.

Usage:
  python3 tools/mkboot.py                      -> build/miniOS.img
  python3 tools/mkboot.py --extract miniOS.img -> build/boot/kernel.elf
                                                 build/boot/disk.img
The "boot program" (tools/boot.py) reads the header, extracts both
parts, and launches QEMU with -kernel and a virtio-blk disk.
"""
import os, struct, sys

MAGIC = b"MINIOSIM"
HEADER = struct.Struct("<8sII")  # magic, kernel_len, disk_len

def pack(kernel_path, disk_path, out_path):
    kernel = open(kernel_path, "rb").read()
    disk = open(disk_path, "rb").read()
    with open(out_path, "wb") as f:
        f.write(HEADER.pack(MAGIC, len(kernel), len(disk)))
        f.write(kernel)
        f.write(disk)
    print(f"mkboot: wrote {out_path} ({os.path.getsize(out_path)} bytes, "
          f"kernel {len(kernel)}, disk {len(disk)})")

def extract(img_path, out_dir):
    with open(img_path, "rb") as f:
        magic, klen, dlen = HEADER.unpack(f.read(HEADER.size))
        if magic != MAGIC:
            raise SystemExit(f"mkboot: bad magic in {img_path}")
        kernel = f.read(klen)
        disk = f.read(dlen)
    os.makedirs(out_dir, exist_ok=True)
    kp = os.path.join(out_dir, "kernel.elf")
    dp = os.path.join(out_dir, "disk.img")
    open(kp, "wb").write(kernel)
    open(dp, "wb").write(disk)
    print(f"mkboot: extracted {kp} ({klen} bytes) and {dp} ({dlen} bytes)")

def main():
    if len(sys.argv) >= 3 and sys.argv[1] == "--extract":
        extract(sys.argv[2], sys.argv[3] if len(sys.argv) > 3 else "build/boot")
    else:
        pack("build/kernel.elf", "build/disk.img", "build/miniOS.img")

if __name__ == "__main__":
    main()
