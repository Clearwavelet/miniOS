#!/usr/bin/env python3
"""Embed sysroot files (crt objects, libc.a, libgcc_min.a, headers) into
a generated C source, plus a table the kernel installs at boot.

Usage: mk_sysroot.py output.c DEST:SRC [DEST:SRC ...]
DEST is the on-disk path (e.g. lib/gcc/riscv64-elf/15.2.0/include/stdio.h).
"""
import sys, os, re

def tag_of(dest):
    return re.sub(r'[^A-Za-z0-9]', '_', dest)

def main():
    out_path = sys.argv[1]
    entries = []
    with open(out_path, 'w') as f:
        f.write('/* auto-generated sysroot - do not edit */\n')
        f.write('#include <stdint.h>\n\n')
        f.write('typedef struct { const char *path;\n')
        f.write('    const uint8_t *start; const uint8_t *end; } sysroot_blob;\n\n')
        for spec in sys.argv[2:]:
            dest, src = spec.split(':', 1)
            tag = tag_of(dest)
            with open(src, 'rb') as fh:
                data = fh.read()
            f.write(f'static const uint8_t {tag}_data[] = {{\n')
            for i in range(0, len(data), 16):
                f.write('  ' + ', '.join(f'0x{b:02x}' for b in data[i:i+16]) + ',\n')
            f.write('};\n')
            f.write(f'const uint8_t *const {tag}_start = {tag}_data;\n')
            f.write(f'const uint8_t *const {tag}_end = {tag}_data + {len(data)};\n\n')
            entries.append((dest, tag))
        f.write('const sysroot_blob sysroot_blobs[] = {\n')
        for dest, tag in entries:
            f.write(f'    {{ "{dest}", {tag}_start, {tag}_end }},\n')
        f.write('};\n')
        f.write(f'const int sysroot_blob_count = {len(entries)};\n')

if __name__ == '__main__':
    main()
