/* diskfs.c - a real on-disk filesystem (ext2-style format, single group).
 *
 * Layout (block = 1024 bytes = 2 sectors):
 *   0      boot/reserved
 *   1      superblock
 *   2      group descriptor
 *   3      inode bitmap (256 inodes)
 *   4..19  block bitmap (131072 blocks max, 16 KiB)
 *   20..51 inode table (256 x 128 bytes)
 *   52..   data blocks (files and directories)
 *
 * Metadata lives on disk: superblock, group descriptor, allocation
 * bitmaps, the inode table and directory entries.  Inodes are cached
 * in RAM and written through on every mutation; bitmaps likewise.
 * The block backend is virtio-blk when present, else a RAM disk array.
 * The ramfs_* API is preserved for the rest of the kernel.
 */
#include "miniOS.h"
#include "virtio.h"
#include <string.h>

#define BLK_SIZE        1024
#define SB_BLOCK       1
#define GD_BLOCK      2
#define IBITMAP_BLOCK 3
#define BBITMAP_BLOCK 4
#define BBITMAP_BLOCKS 16
#define ITABLE_BLOCK  20
#define ITABLE_BLOCKS 32
#define FIRST_DATA    52
#define NUM_INODES    256
#define INODE_SIZE    128
#define MAX_BLOCKS    131072
#define FS_MAX_FILE   (70 * 1024 * 1024)
#define FS_MAGIC      0xEF53
#define FS_T_REG     1
#define FS_T_DIR    2

typedef struct __attribute__((packed)) {
    uint16_t magic;
    uint16_t block_size;
    uint32_t num_blocks;
    uint32_t num_inodes;
    uint32_t inode_size;
    uint32_t first_data_block;
    uint32_t inode_table_block;
    uint32_t inode_bitmap_block;
    uint32_t block_bitmap_block;
    uint32_t group_desc_block;
    uint32_t root_ino;
    uint32_t free_blocks;
    uint32_t free_inodes;
} fs_sb_t;

typedef struct __attribute__((packed)) {
    uint32_t block_bitmap;
    uint32_t inode_bitmap;
    uint32_t inode_table;
    uint32_t free_blocks;
    uint32_t free_inodes;
} fs_gd_t;

typedef struct __attribute__((packed)) {
    uint16_t mode;
    uint16_t type;
    uint32_t uid, gid;
    uint32_t size;
    uint32_t nlink;
    uint32_t parent;
    char name[MAX_FILENAME];
    uint32_t direct[12];
    uint32_t indirect;
    uint32_t double_indirect;
} fs_inode_t;

typedef struct __attribute__((packed)) {
    uint32_t ino;
    uint16_t rec_len;
    uint8_t name_len;
    uint8_t type;
} fs_dirent_t;

/* ---- block backend ---- */
static uint8_t ram_disk[DISK_SECTORS * SECTOR_SIZE];
static int blk_virtio;
static uint32_t fs_num_blocks;

static int blk_read(uint32_t blk, uint8_t *buf)
{
    if (blk >= fs_num_blocks) return -1;
    if (blk_virtio) {
        if (virtio_blk_read_sectors(blk * 2, 2, buf) != 0) return -1;
        return 0;
    }
    memcpy(buf, ram_disk + (size_t)blk * BLK_SIZE, BLK_SIZE);
    return 0;
}

/* Read `count` consecutive blocks (count <= 7) into buf in one request. */
static int blk_read_multi(uint32_t first, int count, uint8_t *buf)
{
    if (count < 1 || count > 7) return -1;
    if (first + (uint32_t)count > fs_num_blocks) return -1;
    if (blk_virtio) {
        if (virtio_blk_read_blocks(first, count, buf) != 0) return -1;
        return 0;
    }
    memcpy(buf, ram_disk + (size_t)first * BLK_SIZE, (size_t)count * BLK_SIZE);
    return 0;
}

static int blk_write(uint32_t blk, const uint8_t *buf)
{
    if (blk >= fs_num_blocks) return -1;
    if (blk_virtio) {
        if (virtio_blk_write_sectors(blk * 2, 2, buf) != 0) return -1;
        return 0;
    }
    memcpy(ram_disk + (size_t)blk * BLK_SIZE, buf, BLK_SIZE);
    return 0;
}

/* ---- bitmaps ---- */
static uint8_t blk_bitmap[MAX_BLOCKS / 8];
static uint8_t ino_bitmap[NUM_INODES / 8];

static int bit_get(const uint8_t *b, uint32_t i) { return (b[i >> 3] >> (i & 7)) & 1; }
static void bit_set(uint8_t *b, uint32_t i, int v)
{
    if (v) b[i >> 3] |= (uint8_t)(1u << (i & 7));
    else b[i >> 3] &= (uint8_t)~(1u << (i & 7));
}

static void write_blk_bitmap(void)
{
    for (int i = 0; i < BBITMAP_BLOCKS; i++) {
        uint8_t buf[BLK_SIZE]; memset(buf, 0, BLK_SIZE);
        size_t off = (size_t)i * BLK_SIZE;
        size_t avail = sizeof(blk_bitmap) - off;
        if (avail > BLK_SIZE) avail = BLK_SIZE;
        memcpy(buf, blk_bitmap + off, avail);
        blk_write(BBITMAP_BLOCK + i, buf);
    }
}

static void read_blk_bitmap(void)
{
    memset(blk_bitmap, 0, sizeof(blk_bitmap));
    for (int i = 0; i < BBITMAP_BLOCKS; i++) {
        uint8_t buf[BLK_SIZE];
        if (blk_read(BBITMAP_BLOCK + i, buf) == 0) {
            size_t off = (size_t)i * BLK_SIZE;
            size_t avail = sizeof(blk_bitmap) - off;
            if (avail > BLK_SIZE) avail = BLK_SIZE;
            memcpy(blk_bitmap + off, buf, avail);
        }
    }
}

static int blk_alloc(void)
{
    for (uint32_t i = FIRST_DATA; i < fs_num_blocks; i++)
        if (!bit_get(blk_bitmap, i)) {
            bit_set(blk_bitmap, i, 1);
            uint8_t buf[BLK_SIZE]; memset(buf, 0, BLK_SIZE);
            blk_write(i, buf);
            write_blk_bitmap();
            return (int)i;
        }
    return -1;
}

static void blk_free(uint32_t b)
{
    if (b < FIRST_DATA || b >= fs_num_blocks) return;
    bit_set(blk_bitmap, b, 0);
    write_blk_bitmap();
}

static int ino_alloc(void)
{
    for (int i = 1; i <= NUM_INODES; i++)
        if (!bit_get(ino_bitmap, i)) {
            bit_set(ino_bitmap, i, 1);
            uint8_t buf[BLK_SIZE]; memcpy(buf, ino_bitmap, sizeof(ino_bitmap));
            blk_write(IBITMAP_BLOCK, buf);
            return i;
        }
    return -1;
}

static void ino_free(int ino)
{
    bit_set(ino_bitmap, ino, 0);
    uint8_t buf[BLK_SIZE]; memcpy(buf, ino_bitmap, sizeof(ino_bitmap));
    blk_write(IBITMAP_BLOCK, buf);
}

/* ---- inode cache ---- */
static fs_inode_t inodes[NUM_INODES + 1];
static uint8_t ino_used[NUM_INODES + 1];

static fs_inode_t *inode_ptr(int ino)
{
    if (ino < 1 || ino > NUM_INODES || !ino_used[ino]) return 0;
    return &inodes[ino];
}

static int inode_block(int ino)
{ return ITABLE_BLOCK + ((ino - 1) * INODE_SIZE) / BLK_SIZE; }
static int inode_off(int ino)
{ return ((ino - 1) * INODE_SIZE) % BLK_SIZE; }

static void write_inode(int ino)
{
    uint8_t buf[BLK_SIZE];
    if (blk_read(inode_block(ino), buf) != 0) memset(buf, 0, BLK_SIZE);
    memset(buf + inode_off(ino), 0, INODE_SIZE);
    memcpy(buf + inode_off(ino), &inodes[ino], sizeof(fs_inode_t));
    blk_write(inode_block(ino), buf);
}

/* ---- block mapping ---- */
/* Indirect-block caches: map_block used to re-read the indirect block
   from disk on every call, which made sequential reads of a large file
   (e.g. loading busybox.elf) do two disk requests per data block.
   Cached by (ino, block); cleared on any blk_write. */
static int ind_cache_ino = -1, ind_cache_blk = -1;
static uint8_t ind_cache_buf[BLK_SIZE];
static int dbl_top_cache_ino = -1, dbl_top_cache_blk = -1;
static uint8_t dbl_top_cache_buf[BLK_SIZE];
static int sub_cache_ino = -1, sub_cache_blk = -1;
static uint8_t sub_cache_buf[BLK_SIZE];

static uint32_t map_block(int ino, uint32_t logical, int create)
{
    fs_inode_t *e = &inodes[ino];
    if (logical < 12) {
        if (!e->direct[logical] && create) {
            int b = blk_alloc();
            if (b < 0) return 0;
            e->direct[logical] = (uint32_t)b;
            write_inode(ino);
        }
        return e->direct[logical];
    }
    uint32_t idx = logical - 12;
    if (idx < BLK_SIZE / 4) {
        if (!e->indirect && create) {
            int b = blk_alloc();
            if (b < 0) return 0;
            e->indirect = (uint32_t)b;
            write_inode(ino);
        }
        if (!e->indirect) return 0;
        uint8_t *buf;
        if (ind_cache_ino == ino && ind_cache_blk == (int)e->indirect)
            buf = ind_cache_buf;
        else {
            if (blk_read(e->indirect, ind_cache_buf) != 0) return 0;
            ind_cache_ino = ino; ind_cache_blk = (int)e->indirect;
            buf = ind_cache_buf;
        }
        uint32_t *slots = (uint32_t *)buf;
        if (!slots[idx] && create) {
            int b = blk_alloc();
            if (b < 0) return 0;
            slots[idx] = (uint32_t)b;
            blk_write(e->indirect, buf);
            return (uint32_t)b;
        }
        return slots[idx];
    }
    /* Double indirect: 256 sub-blocks of 256 entries each. */
    uint32_t idx2 = idx - BLK_SIZE / 4;
    if (idx2 >= (BLK_SIZE / 4) * (BLK_SIZE / 4)) return 0;
    if (!e->double_indirect && create) {
        int b = blk_alloc();
        if (b < 0) return 0;
        e->double_indirect = (uint32_t)b;
        write_inode(ino);
    }
    if (!e->double_indirect) return 0;
    uint8_t *top_buf;
    if (dbl_top_cache_ino == ino && dbl_top_cache_blk == (int)e->double_indirect)
        top_buf = dbl_top_cache_buf;
    else {
        if (blk_read(e->double_indirect, dbl_top_cache_buf) != 0) return 0;
        dbl_top_cache_ino = ino; dbl_top_cache_blk = (int)e->double_indirect;
        top_buf = dbl_top_cache_buf;
    }
    uint32_t *tops = (uint32_t *)top_buf;
    uint32_t sub_idx = idx2 / (BLK_SIZE / 4);
    uint32_t sub_off = idx2 % (BLK_SIZE / 4);
    if (!tops[sub_idx] && create) {
        int b = blk_alloc();
        if (b < 0) return 0;
        tops[sub_idx] = (uint32_t)b;
        blk_write(e->double_indirect, top_buf);
    }
    if (!tops[sub_idx]) return 0;
    uint8_t *buf;
    if (sub_cache_ino == ino && sub_cache_blk == (int)tops[sub_idx])
        buf = sub_cache_buf;
    else {
        if (blk_read(tops[sub_idx], sub_cache_buf) != 0) return 0;
        sub_cache_ino = ino; sub_cache_blk = (int)tops[sub_idx];
        buf = sub_cache_buf;
    }
    uint32_t *slots = (uint32_t *)buf;
    if (!slots[sub_off] && create) {
        int b = blk_alloc();
        if (b < 0) return 0;
        slots[sub_off] = (uint32_t)b;
        blk_write(tops[sub_idx], buf);
        return (uint32_t)b;
    }
    return slots[sub_off];
}

static uint32_t nblocks_for(uint32_t size)
{ return (size + BLK_SIZE - 1) / BLK_SIZE; }

static void free_inode_blocks(int ino)
{
    fs_inode_t *e = &inodes[ino];
    uint32_t nb = nblocks_for(e->size);
    for (uint32_t i = 0; i < nb; i++) {
        uint32_t b = map_block(ino, i, 0);
        if (b) blk_free(b);
    }
    if (e->indirect) { blk_free(e->indirect); e->indirect = 0; }
    if (e->double_indirect) {
        uint8_t top_buf[BLK_SIZE];
        if (blk_read(e->double_indirect, top_buf) == 0) {
            uint32_t *tops = (uint32_t *)top_buf;
            for (int i = 0; i < BLK_SIZE / 4; i++)
                if (tops[i]) blk_free(tops[i]);
        }
        blk_free(e->double_indirect); e->double_indirect = 0;
    }
    memset(e->direct, 0, sizeof(e->direct));
    e->size = 0;
}

/* ---- directory entries ---- */
static int dirent_len(int name_len)
{
    int l = 8 + name_len;
    return (l + 7) & ~7;
}

static int dir_lookup(int parent, const char *name)
{
    fs_inode_t *e = inode_ptr(parent);
    if (!e || e->type != FS_T_DIR) return -1;
    uint32_t nb = nblocks_for(e->size);
    for (uint32_t bi = 0; bi < nb; bi++) {
        uint32_t b = map_block(parent, bi, 0);
        if (!b) continue;
        uint8_t buf[BLK_SIZE];
        if (blk_read(b, buf) != 0) continue;
        int off = 0;
        while (off + 8 <= BLK_SIZE) {
            fs_dirent_t *d = (fs_dirent_t *)(buf + off);
            if (d->rec_len == 0) break;
            if (d->ino && d->name_len == (int)strlen(name) &&
                memcmp(buf + off + 8, name, d->name_len) == 0)
                return (int)d->ino;
            off += d->rec_len;
        }
    }
    return -1;
}

static void dir_append_entry(uint8_t *buf, int *off, uint32_t ino,
                             const char *name, uint16_t type)
{
    int nl = (int)strlen(name);
    int rl = dirent_len(nl);
    fs_dirent_t *d = (fs_dirent_t *)(buf + *off);
    d->ino = ino; d->rec_len = (uint16_t)rl; d->name_len = (uint8_t)nl;
    d->type = type;
    memcpy(buf + *off + 8, name, nl);
    *off += rl;
}

static int dir_add(int parent, const char *name, int ino, uint16_t type)
{
    fs_inode_t *e = inode_ptr(parent);
    if (!e || e->type != FS_T_DIR) return -ENOTDIR;
    int nl = (int)strlen(name);
    if (nl >= MAX_FILENAME) return -36;
    uint32_t nb = nblocks_for(e->size);
    for (uint32_t bi = 0; bi < nb; bi++) {
        uint32_t b = map_block(parent, bi, 0);
        if (!b) continue;
        uint8_t buf[BLK_SIZE];
        if (blk_read(b, buf) != 0) continue;
        int last_start = 0, last_rec = 0, last_nl = 0;
        int off = 0;
        while (off + 8 <= BLK_SIZE) {
            fs_dirent_t *d = (fs_dirent_t *)(buf + off);
            if (d->rec_len == 0) break;
            last_start = off; last_rec = d->rec_len; last_nl = d->name_len;
            off += d->rec_len;
        }
        /* Only shrink the last entry if it keeps its own minimal size
           and still leaves room for the new entry. */
        if (last_rec >= dirent_len(last_nl) + dirent_len(nl)) {
            fs_dirent_t *last = (fs_dirent_t *)(buf + last_start);
            last->rec_len = (uint16_t)(last_rec - dirent_len(nl));
            int start = last_start + last->rec_len;
            int new_off = start;
            dir_append_entry(buf, &new_off, (uint32_t)ino, name, type);
            fs_dirent_t *nd = (fs_dirent_t *)(buf + start);
            nd->rec_len = (uint16_t)(BLK_SIZE - start);
            blk_write(b, buf);
            return 0;
        }
    }
    uint32_t logical = nb;
    uint32_t b2 = map_block(parent, logical, 1);
    if (!b2) return -ENOSPC;
    uint8_t buf[BLK_SIZE]; memset(buf, 0, BLK_SIZE);
    int off = 0;
    dir_append_entry(buf, &off, (uint32_t)ino, name, type);
    fs_dirent_t *d = (fs_dirent_t *)buf;
    d->rec_len = BLK_SIZE;
    blk_write(b2, buf);
    e->size = (logical + 1) * BLK_SIZE;
    write_inode(parent);
    return 0;
}

/* Rewrite a directory without one entry (correct, simple). */
static int dir_remove(int parent, const char *name)
{
    fs_inode_t *e = inode_ptr(parent);
    if (!e || e->type != FS_T_DIR) return -ENOTDIR;
    struct { uint32_t ino; char name[MAX_FILENAME]; uint16_t type; } kept[64];
    int n = 0;
    uint32_t nb = nblocks_for(e->size);
    for (uint32_t bi = 0; bi < nb && n < 64; bi++) {
        uint32_t b = map_block(parent, bi, 0);
        if (!b) continue;
        uint8_t buf[BLK_SIZE];
        if (blk_read(b, buf) != 0) continue;
        int off = 0;
        while (off + 8 <= BLK_SIZE) {
            fs_dirent_t *d = (fs_dirent_t *)(buf + off);
            if (d->rec_len == 0) break;
            if (d->ino && !(d->name_len == 1 && buf[off + 8] == '.') &&
                !(d->name_len == 2 && memcmp(buf + off + 8, "..", 2) == 0)) {
                int nl = d->name_len;
                if (!(nl == (int)strlen(name) &&
                      memcmp(buf + off + 8, name, nl) == 0)) {
                    kept[n].ino = d->ino; kept[n].type = d->type;
                    memcpy(kept[n].name, buf + off + 8, nl);
                    kept[n].name[nl] = 0; n++;
                }
            }
            off += d->rec_len;
        }
    }
    /* free all blocks, then rebuild */
    uint32_t old_nb = nb;
    for (uint32_t bi = 0; bi < old_nb; bi++) {
        uint32_t b = map_block(parent, bi, 0);
        if (b) blk_free(b);
    }
    memset(e->direct, 0, sizeof(e->direct));
    e->indirect = 0; e->size = 0;
    /* first block: "." and ".." */
    uint8_t buf[BLK_SIZE]; memset(buf, 0, BLK_SIZE);
    int off = 0;
    dir_append_entry(buf, &off, (uint32_t)parent, ".", FS_T_DIR);
    int dotdot_start = off;
    dir_append_entry(buf, &off, (uint32_t)e->parent, "..", FS_T_DIR);
    ((fs_dirent_t *)(buf + dotdot_start))->rec_len = (uint16_t)(BLK_SIZE - dotdot_start);
    uint32_t b0 = map_block(parent, 0, 1);
    if (!b0) return -ENOSPC;
    blk_write(b0, buf);
    e->size = BLK_SIZE;
    for (int i = 0; i < n; i++)
        dir_add(parent, kept[i].name, (int)kept[i].ino, kept[i].type);
    write_inode(parent);
    return 0;
}

static int dir_list(int ino, char names[][MAX_FILENAME], int types[], int max)
{
    fs_inode_t *e = inode_ptr(ino);
    if (!e || e->type != FS_T_DIR) return -ENOTDIR;
    int n = 0;
    uint32_t nb = nblocks_for(e->size);
    for (uint32_t bi = 0; bi < nb && n < max; bi++) {
        uint32_t b = map_block(ino, bi, 0);
        if (!b) continue;
        uint8_t buf[BLK_SIZE];
        if (blk_read(b, buf) != 0) continue;
        int off = 0;
        while (off + 8 <= BLK_SIZE) {
            fs_dirent_t *d = (fs_dirent_t *)(buf + off);
            if (d->rec_len == 0) break;
            if (d->ino && !(d->name_len == 1 && buf[off + 8] == '.') &&
                !(d->name_len == 2 && memcmp(buf + off + 8, "..", 2) == 0)) {
                memcpy(names[n], buf + off + 8, d->name_len);
                names[n][d->name_len] = 0;
                if (types) types[n] = d->type;
                n++;
            }
            off += d->rec_len;
        }
    }
    return n;
}

/* ---- format / mount ---- */
static void fs_format(void)
{
    uint8_t buf[BLK_SIZE];
    memset(buf, 0, BLK_SIZE);
    fs_sb_t *sb = (fs_sb_t *)buf;
    sb->magic = FS_MAGIC; sb->block_size = BLK_SIZE;
    sb->num_blocks = fs_num_blocks; sb->num_inodes = NUM_INODES;
    sb->inode_size = INODE_SIZE; sb->first_data_block = FIRST_DATA;
    sb->inode_table_block = ITABLE_BLOCK;
    sb->inode_bitmap_block = IBITMAP_BLOCK;
    sb->block_bitmap_block = BBITMAP_BLOCK;
    sb->group_desc_block = GD_BLOCK;
    sb->root_ino = 1;
    sb->free_blocks = fs_num_blocks - FIRST_DATA;
    sb->free_inodes = NUM_INODES - 1;
    blk_write(SB_BLOCK, buf);
    fs_gd_t *gd = (fs_gd_t *)buf;
    memset(buf, 0, BLK_SIZE);
    gd->block_bitmap = BBITMAP_BLOCK; gd->inode_bitmap = IBITMAP_BLOCK;
    gd->inode_table = ITABLE_BLOCK;
    gd->free_blocks = sb->free_blocks; gd->free_inodes = NUM_INODES - 1;
    blk_write(GD_BLOCK, buf);
    memset(blk_bitmap, 0, sizeof(blk_bitmap));
    memset(ino_bitmap, 0, sizeof(ino_bitmap));
    for (uint32_t i = 0; i < FIRST_DATA; i++) bit_set(blk_bitmap, i, 1);
    bit_set(blk_bitmap, FIRST_DATA, 1);   /* root dir block */
    bit_set(ino_bitmap, 1, 1);
    write_blk_bitmap();
    memset(buf, 0, BLK_SIZE);
    memcpy(buf, ino_bitmap, sizeof(ino_bitmap));
    blk_write(IBITMAP_BLOCK, buf);
    for (uint32_t i = 0; i < ITABLE_BLOCKS; i++) {
        memset(buf, 0, BLK_SIZE);
        blk_write(ITABLE_BLOCK + i, buf);
    }
    /* root inode */
    memset(&inodes[1], 0, sizeof(inodes[1]));
    inodes[1].mode = 0755; inodes[1].type = FS_T_DIR;
    inodes[1].nlink = 2; inodes[1].parent = 1;
    inodes[1].direct[0] = FIRST_DATA;
    inodes[1].size = BLK_SIZE;
    ino_used[1] = 1;
    write_inode(1);
    /* root dir block: "." and ".." */
    memset(buf, 0, BLK_SIZE);
    int off = 0;
    dir_append_entry(buf, &off, 1, ".", FS_T_DIR);
    int dotdot_start = off;
    dir_append_entry(buf, &off, 1, "..", FS_T_DIR);
    ((fs_dirent_t *)(buf + dotdot_start))->rec_len = (uint16_t)(BLK_SIZE - dotdot_start);
    blk_write(FIRST_DATA, buf);
}

void ramfs_init(void)
{
    blk_virtio = virtio_blk_present();
#if MINIOS_TRACE
    puts("[diskfs] blk_virtio="); putdec(blk_virtio);
    puts(" sectors="); putdec(virtio_blk_sectors()); puts("\n");
#endif
    uint32_t cap = blk_virtio ? virtio_blk_sectors() / 2 : DISK_SECTORS / 2;
    if (cap > MAX_BLOCKS) cap = MAX_BLOCKS;
    fs_num_blocks = cap;
    memset(ino_used, 0, sizeof(ino_used));
    memset(inodes, 0, sizeof(inodes));
    if (!blk_virtio) { /* RAM fallback is volatile: always format fresh */
        fs_format();
        return;
    }
    uint8_t buf[BLK_SIZE];
    int ok = blk_read(SB_BLOCK, buf);   /* 0 = success */
    fs_sb_t *sb = (fs_sb_t *)buf;
    if (ok != 0 || sb->magic != FS_MAGIC || sb->block_size != BLK_SIZE ||
        sb->num_blocks != fs_num_blocks || sb->num_inodes != NUM_INODES) {
        fs_format();
        return;
    }
    /* load bitmaps */
    read_blk_bitmap();
    memset(ino_bitmap, 0, sizeof(ino_bitmap));
    if (blk_read(IBITMAP_BLOCK, buf) == 0)
        memcpy(ino_bitmap, buf, sizeof(ino_bitmap));
    /* load inode table */
    for (uint32_t i = 0; i < ITABLE_BLOCKS; i++) {
        if (blk_read(ITABLE_BLOCK + i, buf) != 0) memset(buf, 0, BLK_SIZE);
        for (int k = 0; k < BLK_SIZE / INODE_SIZE; k++) {
            int ino = (int)(i * (BLK_SIZE / INODE_SIZE) + k) + 1;
            if (ino > NUM_INODES) break;
            memcpy(&inodes[ino], buf + k * INODE_SIZE, sizeof(fs_inode_t));
            ino_used[ino] = bit_get(ino_bitmap, ino);
        }
    }
}

/* ---- API (same surface as the old ramfs) ---- */
int ramfs_perm_check(unsigned uid, unsigned gid, unsigned ino_uid,
                     unsigned ino_gid, unsigned mode, int need)
{
    if (uid == 0) return 1;
    int bits;
    if (uid == ino_uid) bits = (mode >> 6) & 7;
    else if (gid == ino_gid) bits = (mode >> 3) & 7;
    else bits = mode & 7;
    return (bits & need) == need;
}

static int is_dir_ino(int ino)
{
    fs_inode_t *e = inode_ptr(ino);
    return e && e->type == FS_T_DIR;
}

int ramfs_resolve(int base_ino, const char *path, int *ino_out)
{
    if (!path || !*path) return -ENOENT;
    int cur;
    const char *p = path;
    if (p[0] == '/') { cur = 1; while (*p == '/') p++; }
    else {
        if (!is_dir_ino(base_ino)) return -ENOTDIR;
        cur = base_ino;
    }
    if (!*p) { *ino_out = cur; return 0; }
    int last_seen = 0;
    while (*p) {
        while (*p == '/') p++;
        if (!*p) break;
        const char *seg = p;
        while (*p && *p != '/') p++;
        int seglen = (int)(p - seg);
        const char *q = p;
        while (*q == '/') q++;
        int has_next = (*q && !(q[0] == '.' && (q[1] == 0 || q[1] == '/'))) ||
                       (*q && q[0] == '.' && q[1] == '.' &&
                        (q[2] == 0 || q[2] == '/'));
        if (seglen == 1 && seg[0] == '.') { last_seen = 1; continue; }
        if (seglen == 2 && seg[0] == '.' && seg[1] == '.') {
            fs_inode_t *e = inode_ptr(cur);
            cur = e ? (int)e->parent : 1;
            last_seen = 1; continue;
        }
        if (seglen >= MAX_FILENAME) return -36;
        char name[MAX_FILENAME];
        memcpy(name, seg, seglen); name[seglen] = 0;
        int child = dir_lookup(cur, name);
        if (child < 0) return -ENOENT;
        if (has_next && !is_dir_ino(child)) return -ENOTDIR;
        if (!has_next && *p) {
            const char *t = p;
            while (*t == '/') t++;
            if (*t == 0 && !is_dir_ino(child)) return -ENOTDIR;
        }
        cur = child; last_seen = 1;
    }
    if (!last_seen) return -ENOENT;
    *ino_out = cur;
    return 0;
}

int ramfs_resolve_parent(int base_ino, const char *path,
                         int *parent_out, char *name_out, int name_sz)
{
    if (!path || !*path) return -ENOENT;
    int len = (int)strlen(path);
    while (len > 1 && path[len - 1] == '/') len--;
    if (len <= 0) return -ENOENT;
    int slash = -1;
    for (int i = len - 1; i >= 0; i--)
        if (path[i] == '/') { slash = i; break; }
    const char *namep = (slash >= 0) ? path + slash + 1 : path;
    int nlen = len - (slash >= 0 ? slash + 1 : 0);
    if (nlen <= 0 || nlen >= MAX_FILENAME) return -36;
    char name[MAX_FILENAME];
    memcpy(name, namep, nlen); name[nlen] = 0;
    if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) return -EINVAL;
    int parent;
    if (slash < 0) {
        if (!is_dir_ino(base_ino)) return -ENOTDIR;
        parent = base_ino;
    } else if (slash == 0) {
        parent = 1;
    } else {
        char prefix[256];
        if (slash >= (int)sizeof(prefix)) return -36;
        memcpy(prefix, path, slash); prefix[slash] = 0;
        if (ramfs_resolve(base_ino, prefix, &parent) != 0) return -ENOENT;
        if (!is_dir_ino(parent)) return -ENOTDIR;
    }
    if (nlen >= name_sz) return -36;
    memcpy(name_out, name, nlen + 1);
    *parent_out = parent;
    return 0;
}

int ramfs_lookup(int parent, const char *name)
{ return dir_lookup(parent, name); }

int ramfs_create_ino(int parent, const char *name, int type,
                     unsigned mode, unsigned uid, unsigned gid)
{
    if (!is_dir_ino(parent)) return -ENOTDIR;
    if (dir_lookup(parent, name) >= 0) return -17;
    int ino = ino_alloc();
    if (ino < 0) return -ENOSPC;
    memset(&inodes[ino], 0, sizeof(inodes[ino]));
    inodes[ino].mode = mode & 07777;
    inodes[ino].type = (uint16_t)type;
    inodes[ino].uid = uid; inodes[ino].gid = gid;
    inodes[ino].nlink = (type == FS_T_DIR) ? 2 : 1;
    inodes[ino].parent = (uint32_t)parent;
    memcpy(inodes[ino].name, name, strlen(name));
    inodes[ino].name[MAX_FILENAME - 1] = 0;
    ino_used[ino] = 1;
    write_inode(ino);
    if (type == FS_T_DIR) {
        uint8_t buf[BLK_SIZE]; memset(buf, 0, BLK_SIZE);
        int off = 0;
        dir_append_entry(buf, &off, (uint32_t)ino, ".", FS_T_DIR);
        int dotdot_start = off;
        dir_append_entry(buf, &off, (uint32_t)parent, "..", FS_T_DIR);
        ((fs_dirent_t *)(buf + dotdot_start))->rec_len = (uint16_t)(BLK_SIZE - dotdot_start);
        uint32_t b = map_block(ino, 0, 1);
        if (!b) { ino_free(ino); ino_used[ino] = 0; return -ENOSPC; }
        blk_write(b, buf);
        inodes[ino].size = BLK_SIZE;
        write_inode(ino);
        fs_inode_t *par = inode_ptr(parent);
        if (par) { par->nlink++; write_inode(parent); }
    }
    if (dir_add(parent, name, ino, (uint16_t)type) != 0) {
        ino_free(ino); ino_used[ino] = 0;
        return -ENOSPC;
    }
    return ino;
}

int ramfs_stat_ino(int ino, unsigned *mode, unsigned *uid, unsigned *gid,
                   int *type, int *size, int *nlink, int *parent)
{
    fs_inode_t *e = inode_ptr(ino);
    if (!e) return -ENOENT;
    if (mode) *mode = e->mode;
    if (uid) *uid = e->uid;
    if (gid) *gid = e->gid;
    if (type) *type = e->type;
    if (size) *size = (int)e->size;
    if (nlink) *nlink = (int)e->nlink;
    if (parent) *parent = (int)e->parent;
    return 0;
}

int ramfs_set_mode_ino(int ino, unsigned mode)
{
    fs_inode_t *e = inode_ptr(ino);
    if (!e) return -ENOENT;
    e->mode = mode & 07777;
    write_inode(ino);
    return 0;
}

int ramfs_set_owner_ino(int ino, unsigned uid, unsigned gid)
{
    fs_inode_t *e = inode_ptr(ino);
    if (!e) return -ENOENT;
    if (uid != (unsigned)-1) e->uid = uid;
    if (gid != (unsigned)-1) e->gid = gid;
    write_inode(ino);
    return 0;
}

int ramfs_is_dir_ino(int ino) { return is_dir_ino(ino); }

int ramfs_dir_nonempty(int ino)
{
    char names[8][MAX_FILENAME]; int types[8];
    return dir_list(ino, names, types, 8) > 0;
}

int ramfs_list_dir(int ino, char names[][MAX_FILENAME], int types[], int max)
{ return dir_list(ino, names, types, max); }

int ramfs_delete_ino(int ino)
{
    fs_inode_t *e = inode_ptr(ino);
    if (!e) return -ENOENT;
    if (e->type == FS_T_DIR && ramfs_dir_nonempty(ino)) return -39;
    int parent = (int)e->parent;
    uint32_t sz = e->size;
    e->size = sz; /* free via size before clearing */
    free_inode_blocks(ino);
    dir_remove(parent, e->name);
    ino_used[ino] = 0;
    memset(&inodes[ino], 0, sizeof(inodes[ino]));
    write_inode(ino);
    ino_free(ino);
    fs_inode_t *par = inode_ptr(parent);
    if (par && par->nlink > 0) { par->nlink--; write_inode(parent); }
    return 0;
}

int ramfs_rename_ino(int old_ino, int new_parent, const char *new_name)
{
    fs_inode_t *e = inode_ptr(old_ino);
    if (!e) return -ENOENT;
    if (!is_dir_ino(new_parent)) return -ENOTDIR;
    if (e->type == FS_T_DIR) {
        int q = new_parent;
        while (q != 1) {
            if (q == old_ino) return -EINVAL;
            fs_inode_t *pe = inode_ptr(q);
            if (!pe) break;
            q = (int)pe->parent;
        }
        if (new_parent == old_ino) return -EINVAL;
    }
    int dest = dir_lookup(new_parent, new_name);
    if (dest >= 0 && dest != old_ino) {
        fs_inode_t *d = inode_ptr(dest);
        if (d->type == FS_T_DIR) {
            if (e->type != FS_T_DIR) return -ENOTDIR;
            if (ramfs_dir_nonempty(dest)) return -39;
        } else if (e->type == FS_T_DIR) return -EISDIR;
        ramfs_delete_ino(dest);
    }
    int old_parent = (int)e->parent;
    if (old_parent == new_parent && strcmp(e->name, new_name) == 0) return 0;
    if (e->type == FS_T_DIR) {
        fs_inode_t *op = inode_ptr(old_parent);
        fs_inode_t *np = inode_ptr(new_parent);
        if (op && op->nlink > 0) { op->nlink--; write_inode(old_parent); }
        if (np) { np->nlink++; write_inode(new_parent); }
    }
    char old_name[MAX_FILENAME];
    memcpy(old_name, e->name, MAX_FILENAME);
    dir_remove(old_parent, old_name);
    e->parent = (uint32_t)new_parent;
    memcpy(e->name, new_name, strlen(new_name));
    e->name[MAX_FILENAME - 1] = 0;
    write_inode(old_ino);
    return dir_add(new_parent, new_name, old_ino, e->type);
}

int ramfs_cwd_path(int ino, char *buf, int sz)
{
    if (!inode_ptr(ino) || sz <= 0) return -ENOENT;
    char parts[NUM_INODES][MAX_FILENAME];
    int depth = 0, cur = ino;
    while (cur != 1) {
        fs_inode_t *e = inode_ptr(cur);
        if (!e) return -ENOENT;
        memcpy(parts[depth], e->name, strlen(e->name) + 1);
        depth++; cur = (int)e->parent;
        if (depth >= NUM_INODES) return -36;
    }
    int pos = 0;
    if (depth == 0) {
        if (sz < 2) return -ENOSPC;
        buf[0] = '/'; buf[1] = 0; return 0;
    }
    for (int i = depth - 1; i >= 0; i--) {
        int l = (int)strlen(parts[i]);
        if (pos + 1 + l + 1 > sz) return -ENOSPC;
        buf[pos++] = '/';
        memcpy(buf + pos, parts[i], l); pos += l;
    }
    buf[pos] = 0;
    return 0;
}

int ramfs_write_ino(int ino, const void *data, int len)
{
    fs_inode_t *e = inode_ptr(ino);
    if (!e || e->type != FS_T_REG) return -1;
    if (len > FS_MAX_FILE) return -1;
    free_inode_blocks(ino);
    return ramfs_write_at_ino(ino, 0, data, len);
}

int ramfs_read_ino(int ino, void *buf, int maxlen)
{ return ramfs_read_at_ino(ino, 0, buf, maxlen); }

int ramfs_read_at_ino(int ino, long off, void *buf, int maxlen)
{
    fs_inode_t *e = inode_ptr(ino);
    if (!e) return -1;
    if (off < 0) off = 0;
    if (off > (long)e->size) off = (long)e->size;
    if (maxlen < 0) maxlen = 0;
    int n = (int)((long)e->size - off);
    if (n > maxlen) n = maxlen;
    uint8_t *out = buf; int copied = 0;
    while (copied < n) {
        uint32_t logical = (uint32_t)(off + copied) / BLK_SIZE;
        int in_blk = (int)((off + copied) % BLK_SIZE);
        uint32_t b = map_block(ino, logical, 0);
        if (!b) break;
        /* Batch up to 7 consecutive physical blocks in one request. */
        int batch = 1;
        while (batch < 7 && copied + batch * BLK_SIZE <= n) {
            uint32_t nb = map_block(ino, logical + batch, 0);
            if (nb != b + (uint32_t)batch) break;
            batch++;
        }
        uint8_t blks[7 * BLK_SIZE];
        if (blk_read_multi(b, batch, blks) != 0) break;
        int take = batch * BLK_SIZE - in_blk;
        if (take > n - copied) take = n - copied;
        memcpy(out + copied, blks + in_blk, take);
        copied += take;
    }
    return copied;
}

int ramfs_append_ino(int ino, const void *data, int len)
{
    fs_inode_t *e = inode_ptr(ino);
    if (!e || e->type != FS_T_REG) return -1;
    return ramfs_write_at_ino(ino, (long)e->size, data, len);
}

int ramfs_write_at_ino(int ino, long off, const void *data, int len)
{
    fs_inode_t *e = inode_ptr(ino);
    if (!e || e->type != FS_T_REG) return -1;
    if (len <= 0) return 0;
    if (off < 0) off = 0;
    if (off + len > FS_MAX_FILE) return -1;
    uint32_t old_size = e->size;
    const uint8_t *src = data; int left = len;
    long pos = off;
    while (left > 0) {
        uint32_t logical = (uint32_t)pos / BLK_SIZE;
        int in_blk = (int)(pos % BLK_SIZE);
        uint32_t b = map_block(ino, logical, 1);
        if (!b) return -1;
        uint8_t blk[BLK_SIZE];
        blk_read(b, blk);
        if (pos > (long)old_size && in_blk > 0) {
            int from = (int)((long)old_size > (long)logical * BLK_SIZE ?
                             (long)old_size - (long)logical * BLK_SIZE : 0);
            if (from < in_blk) memset(blk + from, 0, (size_t)(in_blk - from));
        }
        int take = BLK_SIZE - in_blk;
        if (take > left) take = left;
        memcpy(blk + in_blk, src, take);
        blk_write(b, blk);
        src += take; left -= take; pos += take;
    }
    if (off + len > (long)e->size) e->size = (uint32_t)(off + len);
    write_inode(ino);
    return len;
}

int ramfs_trunc_ino(int ino)
{
    fs_inode_t *e = inode_ptr(ino);
    if (!e) return -ENOENT;
    free_inode_blocks(ino);
    write_inode(ino);
    return 0;
}

/* ---- legacy root-relative API ---- */
int ramfs_write(const char *name, const void *data, int len)
{
    int ino;
    if (ramfs_resolve(1, name, &ino) == 0) {
        if (!inode_ptr(ino) || inode_ptr(ino)->type != FS_T_REG) return -1;
        return ramfs_write_ino(ino, data, len);
    }
    int parent; char nm[MAX_FILENAME];
    if (ramfs_resolve_parent(1, name, &parent, nm, sizeof(nm)) != 0) return -1;
    ino = ramfs_create_ino(parent, nm, FS_T_REG, 0644, 0, 0);
    if (ino < 0) return -1;
    return ramfs_write_ino(ino, data, len);
}

int ramfs_read(const char *name, void *buf, int maxlen)
{
    int ino;
    if (ramfs_resolve(1, name, &ino) != 0) return -1;
    return ramfs_read_ino(ino, buf, maxlen);
}

int ramfs_size(const char *name)
{
    int ino;
    if (ramfs_resolve(1, name, &ino) != 0) return -1;
    fs_inode_t *e = inode_ptr(ino);
    return e ? (int)e->size : -1;
}

int ramfs_exists(const char *name)
{
    int ino;
    return ramfs_resolve(1, name, &ino) == 0;
}

int ramfs_delete(const char *name)
{
    int ino;
    if (ramfs_resolve(1, name, &ino) != 0) return -1;
    return ramfs_delete_ino(ino);
}

int ramfs_list(char names[][MAX_FILENAME], int max)
{ return dir_list(1, names, 0, max); }

int ramfs_file_count(void)
{
    char names[64][MAX_FILENAME]; int types[64];
    return dir_list(1, names, types, 64);
}

int file_size(const char *name) { return ramfs_size(name); }

int ramfs_slot_of(const char *name) { return dir_lookup(1, name); }

int ramfs_size_of_slot(int slot)
{
    fs_inode_t *e = inode_ptr(slot);
    return e ? (int)e->size : -1;
}

int ramfs_read_at(int slot, long off, void *buf, int maxlen)
{ return ramfs_read_at_ino(slot, off, buf, maxlen); }

int ramfs_delete_slot(int slot) { return ramfs_delete_ino(slot); }

int ramfs_create(const char *name)
{
    int parent; char nm[MAX_FILENAME];
    if (ramfs_resolve_parent(1, name, &parent, nm, sizeof(nm)) != 0) return -1;
    return ramfs_create_ino(parent, nm, FS_T_REG, 0644, 0, 0);
}

int ramfs_trunc_slot(int slot) { return ramfs_trunc_ino(slot); }

const char *ramfs_name_of_slot(int slot)
{
    fs_inode_t *e = inode_ptr(slot);
    return e ? e->name : 0;
}

int ramfs_append_slot(int slot, const void *data, int len)
{ return ramfs_append_ino(slot, data, len); }

uintptr_t ramfs_disk_base(void) { return (uintptr_t)ram_disk; }

int ramfs_used_bytes(void)
{
    int used = 0;
    for (uint32_t i = 0; i < fs_num_blocks; i++)
        if (bit_get(blk_bitmap, i)) used += BLK_SIZE;
    return used;
}
