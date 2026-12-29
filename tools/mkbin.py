#!/usr/bin/env python3
"""Embed files into a generated C source as byte arrays.

Usage: mkbin.py output.c file1 file2 ...
For input "foo.elf" emits arrays foo_elf_start[] / foo_elf_end[].
For input "sum.bas"   emits arrays sum_bas_start[] / sum_bas_end[].
"""
import sys, os, re

def emit(f, path):
    base = os.path.basename(path)
    tag = re.sub(r'[^A-Za-z0-9]', '_', base)
    with open(path, 'rb') as fh:
        data = fh.read()
    f.write(f'/* generated from {path} - do not edit */\n')
    f.write(f'static const uint8_t {tag}_data[] = {{\n')
    for i in range(0, len(data), 16):
        f.write('  ' + ', '.join(f'0x{b:02x}' for b in data[i:i+16]) + ',\n')
    f.write('};\n')
    f.write(f'const uint8_t *const {tag}_start = {tag}_data;\n')
    f.write(f'const uint8_t *const {tag}_end = {tag}_data + {len(data)};\n\n')

def main():
    out_path, inputs = sys.argv[1], sys.argv[2:]
    with open(out_path, 'w') as f:
        f.write('/* auto-generated embedded files - do not edit */\n')
        f.write('#include <stdint.h>\n\n')
        for p in inputs:
            emit(f, p)

if __name__ == '__main__':
    main()