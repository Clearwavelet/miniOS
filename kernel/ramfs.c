/*
 * ramfs.c - hierarchical RAM filesystem over a FAT cluster pool.
 *
 * Data lives in 512-byte clusters linked by a 16-bit FAT, exactly as before.
 * The directory is no longer a single flat root array: it is a tree of
 * inodes (MAX_INODES).  Ino 1 is the root directory; every other inode
 * has a parent ino and a name within that parent.  Legacy callers that
 * used bare names ("hello.elf") resolve against the root, which keeps
 * the kernel shell / ELF loader / BASIC working unchanged.
 *
 * Layout of the RAM "disk":
 *   sector 0..15 : FAT (2 bytes per cluster)
 *   sectors 16.. : data clusters (512 bytes each)
 * The inode table itself is a static RAM array (it is not on the disk).
 */
#include "miniOS.h"
#include <string.h>

static uint8_t disk[DISK_SECTORS * SECTOR_SIZE];

#define FAT_SECTORS    16
#define FAT_SECTOR     0
#define DATA_FIRST     (FAT_SECTORS)
#define CLUSTER_COUNT  (DISK_SECTORS - DATA_FIRST)
#define RAMFS_T_REG    1
#define RAMFS_T_DIR    2

_Static_assert(CLUSTER_COUNT * 2 <= FAT_SECTORS * SECTOR_SIZE,
               "ramfs: FAT sectors are too small for the cluster count");
_Static_assert(CLUSTER_COUNT < 0xFF0,
               "ramfs: too many clusters to address with 16-bit FAT entries");

typedef struct {
    int used;
    int ino;
    int parent;
    int type;              /* RAMFS_T_REG / RAMFS_T_DIR */
    unsigned mode;        /* permission bits only (0755 etc.) */
    unsigned uid, gid;
    uint32_t size;
    uint16_t start;       /* first cluster, or CHAIN_NONE */
    int nlink;
    char name[MAX_FILENAME];
} ramfs_inode_t;

static ramfs_inode_t inodes[MAX_INODES];

#define CHAIN_NONE     0xFFF
#define NO_CLUSTER     0xFFFF

static uint16_t *fat(void)
{
    return (uint16_t *)(disk + FAT_SECTOR * SECTOR_SIZE);
}

static ramfs_inode_t *inode_ptr(int ino)
{
    if (ino < 1 || ino > MAX_INODES) return NULL;
    ramfs_inode_t *e = &inodes[ino - 1];
    return e->used ? e : NULL;
}

static void *cluster_ptr(uint16_t c)
{
    return disk + (DATA_FIRST + c) * SECTOR_SIZE;
}

static uint16_t alloc_cluster(void)
{
    for (int i = 0; i < CLUSTER_COUNT; i++)
        if (fat()[i] == 0) { fat()[i] = 0xFFF; return (uint16_t)i; }
    return 0xFFFF;
}

static void free_chain(uint16_t start)
{
    uint16_t c = start;
    while (c != CHAIN_NONE && c != NO_CLUSTER) {
        uint16_t next = fat()[c];
        fat()[c] = 0;
        c = next;
    }
}

static int alloc_inode(void)
{
    for (int i = 0; i < MAX_INODES; i++)
        if (!inodes[i].used) return i + 1;
    return -ENOSPC;
}

static int find_child(int parent, const char *name)
{
    for (int i = 0; i < MAX_INODES; i++)
        if (inodes[i].used && inodes[i].parent == parent &&
            strcmp(inodes[i].name, name) == 0)
            return inodes[i].ino;
    return -1;
}

static int is_dir_ino(int ino)
{
    ramfs_inode_t *e = inode_ptr(ino);
    return e && e->type == RAMFS_T_DIR;
}

void ramfs_init(void)
{
    memset(disk, 0, sizeof(disk));
    memset(inodes, 0, sizeof(inodes));
    for (int i = 0; i < CLUSTER_COUNT; i++) fat()[i] = 0;
    /* root directory, ino 1, parent itself */
    ramfs_inode_t *r = &inodes[0];
    r->used = 1; r->ino = 1; r->parent = 1; r->type = RAMFS_T_DIR;
    r->mode = 0755; r->uid = 0; r->gid = 0; r->size = 0;
    r->start = CHAIN_NONE; r->nlink = 2; r->name[0] = 0;
}

/* Permission check for `need` (R_OK=4, W_OK=2, X_OK=1).  Root bypasses. */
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

/* ---- path resolution ---- */

/* Resolve `path` starting from base_ino (ignored for absolute paths).
   Returns 0 and *ino_out on success, else a negative errno. */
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
        /* is there another real component after this one? */
        const char *q = p;
        while (*q == '/') q++;
        int has_next = (*q && !(q[0] == '.' && (q[1] == 0 || q[1] == '/'))) ||
                       (*q && q[0] == '.' && q[1] == '.' &&
                        (q[2] == 0 || q[2] == '/'));
        if (seglen == 1 && seg[0] == '.') {
            last_seen = 1; continue;
        }
        if (seglen == 2 && seg[0] == '.' && seg[1] == '.') {
            ramfs_inode_t *e = inode_ptr(cur);
            cur = e ? e->parent : 1;
            last_seen = 1; continue;
        }
        if (seglen >= MAX_FILENAME) return -36; /* ENAMETOOLONG */
        char name[MAX_FILENAME];
        memcpy(name, seg, seglen); name[seglen] = 0;
        int child = find_child(cur, name);
        if (child < 0) return -ENOENT;
        if (has_next && !is_dir_ino(child)) return -ENOTDIR;
        if (!has_next && *p) { /* trailing slashes after a file */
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

/* Split path into parent dir + final name.  Parent resolved from base. */
int ramfs_resolve_parent(int base_ino, const char *path,
                         int *parent_out, char *name_out, int name_sz)
{
    if (!path || !*path) return -ENOENT;
    /* strip trailing slashes */
    int len = (int)strlen(path);
    while (len > 1 && path[len - 1] == '/') len--;
    if (len <= 0) return -ENOENT;
    int slash = -1;
    for (int i = len - 1; i >= 0; i--)
        if (path[i] == '/') { slash = i; break; }
    char name[MAX_FILENAME];
    const char *namep = (slash >= 0) ? path + slash + 1 : path;
    int nlen = len - (slash >= 0 ? slash + 1 : 0);
    if (nlen <= 0 || nlen >= MAX_FILENAME) return -36;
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
{
    return find_child(parent, name);
}

int ramfs_create_ino(int parent, const char *name, int type,
                     unsigned mode, unsigned uid, unsigned gid)
{
    if (!is_dir_ino(parent)) return -ENOTDIR;
    if (find_child(parent, name) >= 0) return -17; /* EEXIST */
    int ino = alloc_inode();
    if (ino < 0) return ino;
    ramfs_inode_t *e = &inodes[ino - 1];
    memset(e, 0, sizeof(*e));
    e->used = 1; e->ino = ino; e->parent = parent; e->type = type;
    e->mode = mode & 07777; e->uid = uid; e->gid = gid;
    e->size = 0; e->start = CHAIN_NONE;
    e->nlink = (type == RAMFS_T_DIR) ? 2 : 1;
    memcpy(e->name, name, strlen(name));
    e->name[MAX_FILENAME - 1] = 0;
    ramfs_inode_t *par = inode_ptr(parent);
    if (par && type == RAMFS_T_DIR) par->nlink++;
    return ino;
}

int ramfs_stat_ino(int ino, unsigned *mode, unsigned *uid, unsigned *gid,
                   int *type, int *size, int *nlink, int *parent)
{
    ramfs_inode_t *e = inode_ptr(ino);
    if (!e) return -ENOENT;
    if (mode) *mode = e->mode;
    if (uid) *uid = e->uid;
    if (gid) *gid = e->gid;
    if (type) *type = e->type;
    if (size) *size = (int)e->size;
    if (nlink) *nlink = e->nlink;
    if (parent) *parent = e->parent;
    return 0;
}

int ramfs_set_mode_ino(int ino, unsigned mode)
{
    ramfs_inode_t *e = inode_ptr(ino);
    if (!e) return -ENOENT;
    e->mode = mode & 07777;
    return 0;
}

int ramfs_set_owner_ino(int ino, unsigned uid, unsigned gid)
{
    ramfs_inode_t *e = inode_ptr(ino);
    if (!e) return -ENOENT;
    if (uid != (unsigned)-1) e->uid = uid;
    if (gid != (unsigned)-1) e->gid = gid;
    return 0;
}

int ramfs_is_dir_ino(int ino) { return is_dir_ino(ino); }

int ramfs_dir_nonempty(int ino)
{
    for (int i = 0; i < MAX_INODES; i++)
        if (inodes[i].used && inodes[i].ino != 1 && inodes[i].parent == ino) return 1;
    return 0;
}

int ramfs_list_dir(int ino, char names[][MAX_FILENAME], int types[], int max)
{
    if (!is_dir_ino(ino)) return -ENOTDIR;
    int n = 0;
    for (int i = 0; i < MAX_INODES && n < max; i++)
        if (inodes[i].used && inodes[i].ino != 1 && inodes[i].parent == ino) {
            memcpy(names[n], inodes[i].name, MAX_FILENAME);
            if (types) types[n] = inodes[i].type;
            n++;
        }
    return n;
}

int ramfs_delete_ino(int ino)
{
    ramfs_inode_t *e = inode_ptr(ino);
    if (!e) return -ENOENT;
    if (e->type == RAMFS_T_DIR && ramfs_dir_nonempty(ino)) return -39; /* ENOTEMPTY */
    free_chain(e->start);
    int parent = e->parent;
    memset(e, 0, sizeof(*e));
    ramfs_inode_t *par = inode_ptr(parent);
    if (par && par->nlink > 0) par->nlink--;
    return 0;
}

int ramfs_rename_ino(int old_ino, int new_parent, const char *new_name)
{
    ramfs_inode_t *e = inode_ptr(old_ino);
    if (!e) return -ENOENT;
    if (!is_dir_ino(new_parent)) return -ENOTDIR;
    if (e->type == RAMFS_T_DIR) {
        /* refuse moving a directory into itself or a descendant */
        int q = new_parent;
        while (q != 1) {
            if (q == old_ino) return -EINVAL;
            ramfs_inode_t *pe = inode_ptr(q);
            if (!pe) break;
            q = pe->parent;
        }
        if (new_parent == old_ino) return -EINVAL;
    }
    int dest = find_child(new_parent, new_name);
    if (dest >= 0 && dest != old_ino) {
        ramfs_inode_t *d = inode_ptr(dest);
        if (d->type == RAMFS_T_DIR) {
            if (e->type != RAMFS_T_DIR) return -ENOTDIR;
            if (ramfs_dir_nonempty(dest)) return -39;
        } else if (e->type == RAMFS_T_DIR) return -EISDIR;
        ramfs_delete_ino(dest);
    }
    int old_parent = e->parent;
    if (old_parent == new_parent && strcmp(e->name, new_name) == 0) return 0;
    if (e->type == RAMFS_T_DIR) {
        ramfs_inode_t *op = inode_ptr(old_parent);
        ramfs_inode_t *np = inode_ptr(new_parent);
        if (op && op->nlink > 0) op->nlink--;
        if (np) np->nlink++;
    }
    e->parent = new_parent;
    memcpy(e->name, new_name, strlen(new_name));
    e->name[MAX_FILENAME - 1] = 0;
    return 0;
}

/* Build absolute path of ino into buf (e.g. "/aaa/bbb"). */
int ramfs_cwd_path(int ino, char *buf, int sz)
{
    if (!inode_ptr(ino) || sz <= 0) return -ENOENT;
    /* collect names from ino up to root */
    char parts[MAX_INODES][MAX_FILENAME];
    int depth = 0;
    int cur = ino;
    while (cur != 1) {
        ramfs_inode_t *e = inode_ptr(cur);
        if (!e) return -ENOENT;
        memcpy(parts[depth], e->name, strlen(e->name) + 1);
        depth++;
        cur = e->parent;
        if (depth >= MAX_INODES) return -36;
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

/* ---- data operations on an inode ---- */

static int write_inode_data(ramfs_inode_t *e, const void *data, int len)
{
    if (len > MAX_FILE_SIZE) return -1;
    free_chain(e->start);
    e->size = 0; e->start = CHAIN_NONE;
    const uint8_t *src = data;
    int remaining = len;
    uint16_t prev = 0; int first = 1;
    while (remaining > 0) {
        uint16_t c = alloc_cluster();
        if (c == 0xFFFF) { free_chain(e->start); return -1; }
        if (first) { e->start = c; first = 0; } else fat()[prev] = c;
        prev = c;
        int n = remaining < SECTOR_SIZE ? remaining : SECTOR_SIZE;
        memcpy(cluster_ptr(c), src, n);
        src += n; remaining -= n;
    }
    e->size = (uint32_t)len;
    return len;
}

int ramfs_write_ino(int ino, const void *data, int len)
{
    ramfs_inode_t *e = inode_ptr(ino);
    if (!e || e->type != RAMFS_T_REG) return -1;
    return write_inode_data(e, data, len);
}

int ramfs_read_ino(int ino, void *buf, int maxlen)
{
    ramfs_inode_t *e = inode_ptr(ino);
    if (!e) return -1;
    int n = (int)e->size < maxlen ? (int)e->size : maxlen;
    uint8_t *out = buf; int copied = 0; uint16_t c = e->start;
    while (c != CHAIN_NONE && c != NO_CLUSTER && copied < n) {
        int take = n - copied; if (take > SECTOR_SIZE) take = SECTOR_SIZE;
        memcpy(out + copied, cluster_ptr(c), take);
        copied += take; c = fat()[c];
    }
    return copied;
}

int ramfs_read_at_ino(int ino, long off, void *buf, int maxlen)
{
    ramfs_inode_t *e = inode_ptr(ino);
    if (!e) return -1;
    if (off < 0) off = 0;
    if (off > (long)e->size) off = (long)e->size;
    if (maxlen < 0) maxlen = 0;
    int n = (int)((long)e->size - off);
    if (n > maxlen) n = maxlen;
    uint8_t *out = buf; int copied = 0; uint16_t c = e->start; long pos = 0;
    while (c != CHAIN_NONE && c != NO_CLUSTER && copied < n) {
        if (pos + SECTOR_SIZE > off + copied) {
            int in_cluster = (int)(off + copied - pos);
            int take = SECTOR_SIZE - in_cluster;
            if (take > n - copied) take = n - copied;
            memcpy(out + copied, cluster_ptr(c) + in_cluster, take);
            copied += take;
        }
        pos += SECTOR_SIZE; c = fat()[c];
    }
    return copied;
}

int ramfs_append_ino(int ino, const void *data, int len)
{
    ramfs_inode_t *e = inode_ptr(ino);
    if (!e || e->type != RAMFS_T_REG) return -1;
    if (len <= 0) return 0;
    uint16_t c = e->start, prev = 0;
    int have_last = (c != CHAIN_NONE && c != NO_CLUSTER);
    while (have_last) {
        uint16_t nx = fat()[c];
        if (nx == CHAIN_NONE || nx == NO_CLUSTER || nx == 0) break;
        prev = c; c = nx;
    }
    if (!have_last) c = 0;
    int fill = have_last ? (int)(e->size % SECTOR_SIZE) : 0;
    if (!have_last || fill == 0) {
        uint16_t nc = alloc_cluster();
        if (nc == NO_CLUSTER) return -1;
        if (have_last) fat()[prev] = nc; else e->start = nc;
        c = nc; fill = 0;
    }
    const uint8_t *src = data; int left = len;
    while (left > 0) {
        int take = SECTOR_SIZE - fill;
        if (take > left) take = left;
        memcpy(cluster_ptr(c) + fill, src, take);
        e->size += (uint32_t)take; src += take; left -= take; fill += take;
        if (left > 0) {
            uint16_t nc = alloc_cluster();
            if (nc == NO_CLUSTER) { fat()[c] = CHAIN_NONE; return -1; }
            fat()[c] = nc; c = nc; fill = 0;
        } else fat()[c] = CHAIN_NONE;
    }
    return len;
}

/* Write at an absolute offset (fseek/fwrite semantics): extend the chain
   as needed, zero-fill any gap between the old size and off. */
int ramfs_write_at_ino(int ino, long off, const void *data, int len)
{
    ramfs_inode_t *e = inode_ptr(ino);
    if (!e || e->type != RAMFS_T_REG) return -1;
    if (len <= 0) return 0;
    if (off < 0) off = 0;
    uint16_t c = e->start, prev = 0;
    long pos = 0;
    for (;;) {
        if (c == CHAIN_NONE || c == NO_CLUSTER) {
            uint16_t nc = alloc_cluster();
            if (nc == NO_CLUSTER) return -1;
            if (prev) fat()[prev] = nc; else e->start = nc;
            c = nc;
            memset(cluster_ptr(c), 0, SECTOR_SIZE);
        }
        if (pos + SECTOR_SIZE > off) break;   /* this cluster contains off */
        prev = c; c = fat()[c]; pos += SECTOR_SIZE;
    }
    int in_cluster = (int)(off - pos);
    if (off > (long)e->size && in_cluster > 0) {
        long from = (long)e->size > pos ? (long)e->size - pos : 0;
        if (from < in_cluster)
            memset(cluster_ptr(c) + from, 0, (size_t)(in_cluster - from));
    }
    const uint8_t *src = data; int left = len;
    while (left > 0) {
        int take = SECTOR_SIZE - in_cluster;
        if (take > left) take = left;
        memcpy(cluster_ptr(c) + in_cluster, src, take);
        src += take; left -= take; in_cluster += take;
        if (left > 0) {
            uint16_t nc = alloc_cluster();
            if (nc == NO_CLUSTER) { fat()[c] = CHAIN_NONE; return -1; }
            fat()[c] = nc; c = nc; in_cluster = 0;
        }
    }
    fat()[c] = CHAIN_NONE;
    if (off + len > (long)e->size) e->size = (uint32_t)(off + len);
    return len;
}

int ramfs_trunc_ino(int ino)
{
    ramfs_inode_t *e = inode_ptr(ino);
    if (!e || e->type != RAMFS_T_REG) return -1;
    free_chain(e->start);
    e->size = 0; e->start = CHAIN_NONE;
    return 0;
}

/* ---- legacy root-relative API (kernel shell / loaders) ---- */

static int legacy_lookup(const char *name)
{
    int ino;
    if (ramfs_resolve(1, name, &ino) != 0) return -1;
    return ino;
}

int ramfs_write(const char *name, const void *data, int len)
{
    int ino = legacy_lookup(name);
    if (ino >= 0) {
        ramfs_inode_t *e = inode_ptr(ino);
        if (!e || e->type != RAMFS_T_REG) return -1;
        return write_inode_data(e, data, len);
    }
    int parent; char namebuf[MAX_FILENAME];
    if (ramfs_resolve_parent(1, name, &parent, namebuf, sizeof(namebuf)) != 0)
        return -1;
    ino = ramfs_create_ino(parent, namebuf, RAMFS_T_REG, 0644, 0, 0);
    if (ino < 0) return -1;
    return write_inode_data(inode_ptr(ino), data, len);
}

int ramfs_read(const char *name, void *buf, int maxlen)
{
    int ino = legacy_lookup(name);
    if (ino < 0) return -1;
    return ramfs_read_ino(ino, buf, maxlen);
}

int ramfs_size(const char *name)
{
    int ino = legacy_lookup(name);
    if (ino < 0) return -1;
    ramfs_inode_t *e = inode_ptr(ino);
    return e ? (int)e->size : -1;
}

int ramfs_exists(const char *name)
{
    return legacy_lookup(name) >= 0;
}

int ramfs_delete(const char *name)
{
    int ino = legacy_lookup(name);
    if (ino < 0) return -1;
    return ramfs_delete_ino(ino);
}

int ramfs_list(char names[][MAX_FILENAME], int max)
{
    int types[64];
    return ramfs_list_dir(1, names, types, max);
}

int ramfs_file_count(void)
{
    int n = 0;
    for (int i = 0; i < MAX_INODES; i++)
        if (inodes[i].used && inodes[i].ino != 1 && inodes[i].parent == 1) n++;
    return n;
}

int file_size(const char *name) { return ramfs_size(name); }

/* Slot API: slot == ino (ino 1 is root; ino 0 unused). */
int ramfs_slot_of(const char *name) { return legacy_lookup(name); }

int ramfs_size_of_slot(int slot)
{
    ramfs_inode_t *e = inode_ptr(slot);
    return e ? (int)e->size : -1;
}

int ramfs_read_at(int slot, long off, void *buf, int maxlen)
{
    return ramfs_read_at_ino(slot, off, buf, maxlen);
}

int ramfs_delete_slot(int slot) { return ramfs_delete_ino(slot); }

int ramfs_create(const char *name)
{
    int parent; char namebuf[MAX_FILENAME];
    if (ramfs_resolve_parent(1, name, &parent, namebuf, sizeof(namebuf)) != 0)
        return -1;
    return ramfs_create_ino(parent, namebuf, RAMFS_T_REG, 0644, 0, 0);
}

int ramfs_trunc_slot(int slot) { return ramfs_trunc_ino(slot); }

const char *ramfs_name_of_slot(int slot)
{
    ramfs_inode_t *e = inode_ptr(slot);
    return e ? e->name : 0;
}

int ramfs_append_slot(int slot, const void *data, int len)
{
    return ramfs_append_ino(slot, data, len);
}

uintptr_t ramfs_disk_base(void) { return (uintptr_t)disk; }

int ramfs_used_bytes(void)
{
    int used = 0;
    for (int i = 0; i < CLUSTER_COUNT; i++)
        if (fat()[i] != 0) used += SECTOR_SIZE;
    return used;
}

static void install_blob(const char *name, const uint8_t *start, const uint8_t *end)
{
    int len = (const uint8_t *)end - start;
    if (ramfs_write(name, start, len) < 0) {
        puts("ramfs: failed to install "); puts(name); puts("\n");
    } else {
        puts(name); puts(" ("); putdec(len); puts(" bytes)\n");
    }
}

void install_default_files(void)
{
    install_blob("hello.elf", hello_elf_start, hello_elf_end);
    install_blob("fact.elf", fact_elf_start, fact_elf_end);
    install_blob("sum.bas", sum_bas_start, sum_bas_end);
    install_blob("count.bas", count_bas_start, count_bas_end);
    install_blob("gosub.bas", gosub_bas_start, gosub_bas_end);
    if (busybox_elf_end != busybox_elf_start)
        install_blob("busybox.elf", busybox_elf_start, busybox_elf_end);
    if (argtest_elf_end != argtest_elf_start)
        install_blob("argtest.elf", argtest_elf_start, argtest_elf_end);
    if (fmttest_elf_end != fmttest_elf_start)
        install_blob("fmttest.elf", fmttest_elf_start, fmttest_elf_end);
    if (fptest_elf_end != fptest_elf_start)
        install_blob("fptest.elf", fptest_elf_start, fptest_elf_end);
    if (seektest_elf_end != seektest_elf_start)
        install_blob("seektest.elf", seektest_elf_start, seektest_elf_end);
    if (elfdump_elf_end != elfdump_elf_start)
        install_blob("elfdump.elf", elfdump_elf_start, elfdump_elf_end);
    if (seektest2_elf_end != seektest2_elf_start)
        install_blob("seektest2.elf", seektest2_elf_start, seektest2_elf_end);
    if (seektest3_elf_end != seektest3_elf_start)
        install_blob("seektest3.elf", seektest3_elf_start, seektest3_elf_end);
    if (bfdtest_elf_end != bfdtest_elf_start)
        install_blob("bfdtest.elf", bfdtest_elf_start, bfdtest_elf_end);
    if (applets_sh_end != applets_sh_start)
        install_blob("applets.sh", applets_sh_start, applets_sh_end);
    /* gcc.elf / cc1.elf are too large for the RAMFS; execve loads them
       directly from the embedded blobs (see proc.c SYS_EXECVE). */
    const char *readme =
        "Welcome to miniOS!\n"
        "This is a RAM-backed filesystem.\n"
        "Files live only in memory - reboot wipes them.\n"
        "Try: run hello.elf\n";
    ramfs_write("readme.txt", readme, strlen(readme));
}
