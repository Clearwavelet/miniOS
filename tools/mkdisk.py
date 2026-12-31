#!/usr/bin/env python3
"""Build a pre-populated disk.img in the kernel/diskfs.c format.

Usage: mkdisk.py output.img
The image is a pure host artifact (like a boot/rootfs image): the
kernel (vmlinux-like) only mounts it.  All programs, BusyBox, GCC
binaries and the sysroot live here, not embedded in kernel.elf.

Layout must match kernel/diskfs.c exactly:
  block 1 superblock, 2 group descriptor, 3 inode bitmap,
  4..7 block bitmap (4 KiB), 8..39 inode table (256 x 128),
  40.. data.  Block = 1024 bytes, NUM_BLOCKS = 32768 (128 MiB).
"""
import os, struct, sys

BLK = 1024
SB, GD, IBITMAP, BBITMAP, ITABLE, FIRST_DATA = 1, 2, 3, 4, 20, 52
NUM_INODES, INODE_SIZE, NUM_BLOCKS, MAGIC = 256, 128, 131072, 0xEF53
T_REG, T_DIR = 1, 2
MAX_FILENAME = 32

class Image:
    def __init__(self, path):
        self.data = bytearray(NUM_BLOCKS * BLK)
        self.next_block = FIRST_DATA
        self.next_ino = 2
        self.inodes = {}   # ino -> dict

    def _write_block(self, b, buf):
        self.data[b * BLK:(b + 1) * BLK] = buf

    def alloc_block(self):
        b = self.next_block
        if b >= NUM_BLOCKS:
            raise SystemExit("disk full")
        self.next_block += 1
        return b

    def alloc_ino(self):
        if self.next_ino > NUM_INODES:
            raise SystemExit("too many inodes")
        ino = self.next_ino
        self.next_ino += 1
        return ino

    def _map_block(self, ino, logical):
        e = self.inodes[ino]
        if logical < 12:
            if e['direct'][logical] == 0:
                e['direct'][logical] = self.alloc_block()
            return e['direct'][logical]
        idx = logical - 12
        if idx < 256:
            if e['indirect'] == 0:
                e['indirect'] = self.alloc_block()
            if e['indirect_map'].get(idx, 0) == 0:
                e['indirect_map'][idx] = self.alloc_block()
            return e['indirect_map'][idx]
        idx2 = idx - 256
        if e['double_indirect'] == 0:
            e['double_indirect'] = self.alloc_block()
        top = idx2 // 256
        sub = idx2 % 256
        if e['double_map'].get(top, 0) == 0:
            e['double_map'][top] = self.alloc_block()
        if e['double_sub'].get((top, sub), 0) == 0:
            e['double_sub'][(top, sub)] = self.alloc_block()
        return e['double_sub'][(top, sub)]

    def _flush_inode(self, ino):
        e = self.inodes[ino]
        packed = struct.pack(
            '<HH' + 'I'*5 + '32s' + 'I'*12 + 'II',
            e['mode'], e['type'], e['uid'], e['gid'], e['size'],
            e['nlink'], e['parent'],
            e['name'].encode().ljust(32, b'\x00')[:32],
            *e['direct'], e['indirect'], e['double_indirect'])
        off = (ino - 1) * INODE_SIZE
        base = ITABLE * BLK + off
        self.data[base:base + 112] = packed
        # remainder of the 128-byte slot stays zero
        self.data[base + 112:base + INODE_SIZE] = b'\x00' * (INODE_SIZE - 112)

    def _flush_indirect(self, ino):
        e = self.inodes[ino]
        if e['indirect']:
            buf = bytearray(BLK)
            for k, v in e['indirect_map'].items():
                struct.pack_into('<I', buf, k * 4, v)
            self._write_block(e['indirect'], bytes(buf))
        if e['double_indirect']:
            top_buf = bytearray(BLK)
            for k, v in e['double_map'].items():
                struct.pack_into('<I', top_buf, k * 4, v)
            self._write_block(e['double_indirect'], bytes(top_buf))
            by_top = {}
            for (top, sub), v in e['double_sub'].items():
                by_top.setdefault(top, bytearray(BLK))
                struct.pack_into('<I', by_top[top], sub * 4, v)
            for top, buf in by_top.items():
                self._write_block(e['double_map'][top], bytes(buf))

    def _flush_all_inodes(self):
        for ino in self.inodes:
            self._flush_indirect(ino)
            self._flush_inode(ino)

    def _dirent_len(self, nl):
        return (8 + nl + 7) & ~7

    def _write_dir_block(self, parent, entries):
        """entries: list of (ino, name, type); first block has . and .."""
        buf = bytearray(BLK)
        off = 0
        for ino, name, typ in entries:
            nl = len(name)
            d = struct.pack('<IHBB', ino, self._dirent_len(nl), nl, typ)
            buf[off:off + 8] = d
            buf[off + 8:off + 8 + nl] = name.encode()
            off += self._dirent_len(nl)
        # last entry takes the rest of the block
        last_start = off - self._dirent_len(len(entries[-1][1]))
        struct.pack_into('<H', buf, last_start + 4, BLK - last_start)
        return bytes(buf)

    def _mkdir(self, parent, name):
        ino = self.alloc_ino()
        self.inodes[ino] = dict(mode=0o755, type=T_DIR, uid=0, gid=0,
                                size=BLK, nlink=2, parent=parent,
                                name=name, direct=[0]*12, indirect=0,
                                double_indirect=0, indirect_map={},
                                double_map={}, double_sub={})
        b = self._map_block(ino, 0)
        self._write_block(b, self._write_dir_block(ino, [
            (ino, '.', T_DIR), (parent, '..', T_DIR)]))
        self.inodes[parent]['nlink'] += 1
        return ino

    def _add_entry(self, parent, name, ino, typ):
        # One fresh block per entry: valid format, kernel dir_add can
        # later shrink the last entry when it adds more.
        e = self.inodes[parent]
        logical = e['size'] // BLK
        b = self._map_block(parent, logical)
        buf = bytearray(BLK)
        nl = len(name)
        struct.pack_into('<IHBB', buf, 0, ino, BLK, nl, typ)
        buf[8:8 + nl] = name.encode()
        self._write_block(b, bytes(buf))
        e['size'] = (logical + 1) * BLK

    def _add_file(self, parent, name, data, mode=0o644):
        ino = self.alloc_ino()
        self.inodes[ino] = dict(mode=mode, type=T_REG, uid=0, gid=0,
                                size=len(data), nlink=1, parent=parent,
                                name=name, direct=[0]*12, indirect=0,
                                double_indirect=0, indirect_map={},
                                double_map={}, double_sub={})
        nb = (len(data) + BLK - 1) // BLK
        for logical in range(nb):
            b = self._map_block(ino, logical)
            chunk = data[logical * BLK:(logical + 1) * BLK]
            buf = bytearray(BLK)
            buf[:len(chunk)] = chunk
            self._write_block(b, bytes(buf))
        self._add_entry(parent, name, ino, T_REG)
        return ino

    def mkdir_p(self, path):
        parts = path.split('/')
        cur = 1
        for part in parts:
            # find existing child
            found = None
            e = self.inodes[cur]
            # scan dir blocks (we store entries implicitly via _add_entry
            # blocks; easier: keep a name->ino map per parent)
            found = self.dir_map.get((cur, part))
            if found is None:
                found = self._mkdir(cur, part)
                self.dir_map[(cur, part)] = found
                self._add_entry(cur, part, found, T_DIR)
            cur = found
        return cur

    def add_hardlink(self, path, existing_path):
        parts = path.split('/')
        parent = self.mkdir_p('/'.join(parts[:-1])) if len(parts) > 1 else 1
        src_parts = existing_path.split('/')
        src_parent = self.mkdir_p('/'.join(src_parts[:-1])) if len(src_parts) > 1 else 1
        ino = self.dir_map[(src_parent, src_parts[-1])]
        self.inodes[ino]['nlink'] += 1
        self._add_entry(parent, parts[-1], ino, T_REG)
        self.dir_map[(parent, parts[-1])] = ino

    def add_file(self, path, data, mode=0o644):
        parts = path.split('/')
        parent = self.mkdir_p('/'.join(parts[:-1])) if len(parts) > 1 else 1
        if self.dir_map.get((parent, parts[-1])) is not None:
            raise SystemExit(f"duplicate {path}")
        ino = self._add_file(parent, parts[-1], data, mode)
        self.dir_map[(parent, parts[-1])] = ino
        return ino

    def finish(self):
        self._flush_all_inodes()
        # bitmaps
        blk_bitmap = bytearray(NUM_BLOCKS // 8)
        for b in range(FIRST_DATA):
            blk_bitmap[b >> 3] |= 1 << (b & 7)
        for b in range(FIRST_DATA, self.next_block):
            blk_bitmap[b >> 3] |= 1 << (b & 7)
        # indirect/double blocks are also allocated via alloc_block, so
        # next_block covers them all.
        ino_bitmap = bytearray(NUM_INODES // 8)
        for ino in range(1, self.next_ino):
            ino_bitmap[ino >> 3] |= 1 << (ino & 7)
        for i in range(16):
            self._write_block(BBITMAP + i,
                             bytes(blk_bitmap[i*BLK:(i+1)*BLK].ljust(BLK, b'\x00')))
        self._write_block(IBITMAP, bytes(ino_bitmap.ljust(BLK, b'\x00')))
        sb = struct.pack('<HH' + 'I'*11,
                         MAGIC, BLK, NUM_BLOCKS, NUM_INODES, INODE_SIZE,
                         FIRST_DATA, ITABLE, IBITMAP, BBITMAP, GD, 1,
                         NUM_BLOCKS - FIRST_DATA, NUM_INODES - 1)
        self._write_block(SB, sb.ljust(BLK, b'\x00'))
        gd = struct.pack('<IIIII', BBITMAP, IBITMAP, ITABLE,
                         NUM_BLOCKS - FIRST_DATA, NUM_INODES - 1)
        self._write_block(GD, gd.ljust(BLK, b'\x00'))
        # root inode: keep the size / block mappings built while adding
        # top-level entries; only fix the first block's "." / ".." entries.
        root = self.inodes[1]
        root['direct'][0] = FIRST_DATA
        self._write_block(FIRST_DATA,
                         self._write_dir_block(1, [(1, '.', T_DIR), (1, '..', T_DIR)]))
        self._flush_inode(1)

    def __init__(self, path):
        pass

def main():
    out = sys.argv[1]
    img = Image.__new__(Image)
    img.data = bytearray(NUM_BLOCKS * BLK)
    img.next_block = FIRST_DATA + 1   # FIRST_DATA is the root dir block
    img.next_ino = 2
    img.inodes = {}
    img.dir_map = {}
    # root placeholder so _mkdir can increment parent nlink; finish()
    # overwrites it with the real root inode.
    img.inodes[1] = dict(mode=0o755, type=T_DIR, uid=0, gid=0,
                         size=BLK, nlink=2, parent=1, name='',
                         direct=[0]*12, indirect=0, double_indirect=0,
                         indirect_map={}, double_map={}, double_sub={})

    def read(p):
        with open(p, 'rb') as f:
            return f.read()

    files = [
        ('hello.elf', 'build/hello.elf'), ('fact.elf', 'build/fact.elf'),
        ('lctest.elf', 'build/lctest.elf'), ('argtest.elf', 'build/argtest.elf'),
        ('fmttest.elf', 'build/fmttest.elf'), ('fptest.elf', 'build/fptest.elf'),
        ('seektest.elf', 'build/seektest.elf'), ('seektest2.elf', 'build/seektest2.elf'),
        ('seektest3.elf', 'build/seektest3.elf'), ('bfdtest.elf', 'build/bfdtest.elf'),
        ('elfdump.elf', 'build/elfdump.elf'), ('envtest.elf', 'build/envtest.elf'), ('archtest.elf', 'build/archtest.elf'), ('archtest2.elf', 'build/archtest2.elf'),
        ('editor.elf', 'build/editor.elf'),
        ('kilo.elf', 'build/kilo.elf'),
        ('busybox.elf', 'build/busybox.elf'),
        ('curl.elf', 'build/curl.elf'),
        ('gcc.elf', 'build/gcc.elf'), ('cc1.elf', 'build/cc1.elf'),
        ('as.elf', 'build/as.elf'), ('ld.elf', 'build/ld.elf'),
        ('sum.bas', 'programs/sum.bas'), ('count.bas', 'programs/count.bas'),
        ('gosub.bas', 'programs/gosub.bas'), ('applets.sh', 'programs/applets.sh'),
    ]
    for dest, src in files:
        if not os.path.exists(src):
            raise SystemExit(f"mkdisk: missing input {src}")
        img.add_file(dest, read(src), 0o755 if dest.endswith('.elf') else 0o644)

    for alias, target in [('gcc', 'gcc.elf'), ('xgcc', 'gcc.elf'),
                         ('cc1', 'cc1.elf'), ('as', 'as.elf'), ('ld', 'ld.elf'),
                         ('editor', 'editor.elf'), ('kilo', 'kilo.elf'),
                         ('curl', 'curl.elf')]:
        img.add_hardlink(alias, target)

    img.add_file('readme.txt', (
        b"Welcome to miniOS!\n"
        b"This is a real on-disk filesystem (ext2-style).\n"
        b"Files live on a disk image - reboot keeps them.\n"
        b"Try: run hello.elf\n"), 0o644)

    # sysroot
    sysroot = [
        ('lib/gcc/riscv64-elf/15.2.0/crt0.o', 'build/sysroot/crt0_d.o'),
        ('lib/gcc/riscv64-elf/15.2.0/crtbegin.o', 'build/sysroot/crtbegin_d.o'),
        ('lib/gcc/riscv64-elf/15.2.0/crtend.o', 'build/sysroot/crtend_d.o'),
        ('libexec/gcc/riscv64-elf/15.2.0/crt0.o', 'build/sysroot/crt0_d.o'),
        ('libexec/gcc/riscv64-elf/15.2.0/crtbegin.o', 'build/sysroot/crtbegin_d.o'),
        ('libexec/gcc/riscv64-elf/15.2.0/crtend.o', 'build/sysroot/crtend_d.o'),
        ('lib/gcc/riscv64-elf/15.2.0/libgcc.a', 'build/sysroot/libgcc_min.a'),
        ('lib/gcc/riscv64-elf/15.2.0/libc.a', 'build/sysroot/libc_d.a'),
        ('lib/libc.a', 'build/libc/libc.a'),
        ('lib/gcc/riscv64-elf/15.2.0/libgloss.a', 'build/sysroot/libgloss.a'),
        ('usr/lib/libgloss.a', 'build/sysroot/libgloss.a'),
        ('lib/libgloss.a', 'build/sysroot/libgloss.a'),
        ('lib/gcc/riscv64-elf/15.2.0/specs', 'gcc-port/gcc_cross_build/gcc/specs'),
        ('libexec/gcc/riscv64-elf/15.2.0/specs', 'gcc-port/gcc_cross_build/gcc/specs'),
    ]
    for dest, src in sysroot:
        if not os.path.exists(src):
            raise SystemExit(f"mkdisk: missing sysroot input {src}")
        img.add_file(dest, read(src), 0o644)

    for root, _, names in os.walk('libc/include'):
        for n in sorted(names):
            src = os.path.join(root, n)
            rel = os.path.relpath(src, 'libc/include')
            img.add_file(f'lib/gcc/riscv64-elf/15.2.0/include/{rel}',
                         read(src), 0o644)

    img.finish()
    with open(out, 'wb') as f:
        f.write(img.data)
    print(f"mkdisk: wrote {out} ({len(img.data)} bytes, "
          f"{img.next_ino - 1} inodes, {img.next_block} blocks)")

if __name__ == '__main__':
    main()
