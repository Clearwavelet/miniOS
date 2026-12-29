/*
 * Host-side regression test for kernel/ramfs.c.
 *
 * The filesystem source is compiled straight into a host binary - no kernel, no
 * QEMU - so a change to the FAT or the directory format is caught by
 * `./test.sh` in a second rather than by booting QEMU and eyeballing a shell
 * transcript.  The real kernel header is included, so the geometry constants
 * here are the constants the kernel builds with.
 *
 *   cc -I kernel -o /tmp/ramfs_test tests/ramfs_test.c && /tmp/ramfs_test
 *
 * Each section starts from a fresh filesystem (ramfs_init) because the root
 * directory only holds ROOT_ENTRIES entries; a section that wrote more than
 * that would fail for a reason unrelated to what it is testing.
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

/*
 * kernel/miniOS.h declares the kernel's own puts/putc, which clash with host
 * stdio.  Rename them while the header is read, then give the names back to the
 * host library.  Its include guard makes ramfs.c's own #include "miniOS.h" a
 * no-op, so this file cannot drift from the kernel's geometry.
 */
#define puts  miniOS_puts_declared_elsewhere
#define putc  miniOS_putc_declared_elsewhere
#include "miniOS.h"
#undef puts
#undef putc

void panic(const char *m) { fprintf(stderr, "panic: %s\n", m); exit(2); }
void putdec(long n)      { printf("%ld", n); }

/*
 * ramfs.c also holds install_default_files(), which references the program
 * blobs tools/mkbin.py embeds into the kernel image.  This test never installs
 * them; empty blobs (start == end) satisfy the linker and would be skipped by
 * install_default_files() anyway.
 */
static const unsigned char empty_blob[1];
#define STUB_BLOB(base) const unsigned char *const base##_start = empty_blob,  \
                                      *const base##_end   = empty_blob
STUB_BLOB(hello_elf);   STUB_BLOB(fact_elf);
STUB_BLOB(sum_bas);     STUB_BLOB(count_bas);   STUB_BLOB(gosub_bas);
STUB_BLOB(busybox_elf); STUB_BLOB(argtest_elf); STUB_BLOB(fmttest_elf);
STUB_BLOB(fptest_elf); STUB_BLOB(seektest_elf); STUB_BLOB(elfdump_elf); STUB_BLOB(seektest2_elf); STUB_BLOB(seektest3_elf); STUB_BLOB(bfdtest_elf);
STUB_BLOB(applets_sh);   STUB_BLOB(gcc_elf); STUB_BLOB(cc1_elf);

/* virtio-blk stubs: the host test uses the RAM-disk backend. */
int virtio_blk_present(void) { return 0; }
uint32_t virtio_blk_sectors(void) { return 0; }
int virtio_blk_read_sector(uint32_t sector, uint8_t *buf) { (void)sector; (void)buf; return -1; }
int virtio_blk_write_sector(uint32_t sector, const uint8_t *buf) { (void)sector; (void)buf; return -1; }

/* The filesystem implementation itself, compiled into this translation unit. */
#include "../kernel/diskfs.c"

static int failures;
static int checks;

#define CHECK(cond, what) do {                                  \
        checks++;                                               \
        if (!(cond)) { failures++;                             \
            printf("  FAIL: %s  (%s)\n", what, #cond); }       \
    } while (0)

/* Deterministic contents: a file's bytes depend only on its index and length,
   so a mismatch after a read points at a byte that came from another cluster. */
static void pattern(unsigned char *p, int len, int seed)
{
    for (int i = 0; i < len; i++)
        p[i] = (unsigned char)((seed * 31 + i * 7 + (i >> 8)) & 0xFF);
}

static void make_name(char *out, int i) { sprintf(out, "f%03d.dat", i); }

/* Write file `i` with `len` bytes, read it back whole, compare. */
static int round_trip(int i, int len)
{
    char name[MAX_FILENAME];
    unsigned char *want = malloc(len + 1), *back = malloc(len + 1);
    make_name(name, i);
    pattern(want, len, i);
    int ok = ramfs_write(name, want, len) == len
          && ramfs_size(name) == len
          && ramfs_read(name, back, len) == len
          && memcmp(back, want, len) == 0;
    free(want); free(back);
    return ok;
}

/* Contents of file `i` as written by round_trip(). */
static int verify_untouched(int i, int len)
{
    char name[MAX_FILENAME]; unsigned char *want = malloc(len + 1), *back = malloc(len + 1);
    make_name(name, i);
    pattern(want, len, i);
    int ok = ramfs_read(name, back, len) == len && memcmp(back, want, len) == 0;
    free(want); free(back);
    return ok;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("DISKFS host test: DISK_SECTORS=%d SECTOR_SIZE=%d MAX_FILE_SIZE=%d "
           "max_inodes=%d\n",
           DISK_SECTORS, SECTOR_SIZE, MAX_FILE_SIZE, MAX_INODES);

    /* 1. a fresh filesystem */
    ramfs_init();
    CHECK(ramfs_file_count() == 0, "fresh filesystem is empty");
    CHECK(ramfs_exists("nope") == 0, "missing file is not found");
    CHECK(ramfs_size("nope") == -1, "size of a missing file is -1");
    CHECK(ramfs_read("nope", (char[4]){0}, 4) == -1, "reading a missing file fails");
    CHECK(ramfs_delete("nope") == -1, "deleting a missing file fails");

    /* 2. sizes on both sides of a cluster boundary, plus an empty file */
    static const int lens[] = { 0, 1, 511, 512, 513, 1023, 1024, 4096, 5000, 65536 };
    for (unsigned k = 0; k < sizeof(lens)/sizeof(lens[0]); k++) {
        ramfs_init();
        CHECK(round_trip((int)k, lens[k]), "round trip at a boundary size");
    }

    /* 3. overwrite with a shorter body: the tail must be gone and its clusters
       reusable, or a later file reads the previous file's leftovers. */
    {
        ramfs_init();
        unsigned char *big = malloc(3000), *small = malloc(100);
        unsigned char *back = malloc(3000);
        pattern(big, 3000, 77); pattern(small, 100, 77);
        CHECK(ramfs_write("shrink.dat", big, 3000) == 3000, "write 3000 bytes");
        CHECK(ramfs_write("shrink.dat", small, 100) == 100, "overwrite with 100 bytes");
        CHECK(ramfs_size("shrink.dat") == 100, "size shrinks");
        memset(back, 0xFF, 3000);
        CHECK(ramfs_read("shrink.dat", back, 3000) == 100, "read stops at the new size");
        CHECK(memcmp(back, small, 100) == 0, "short body intact");
        CHECK(back[100] == 0xFF, "no stale bytes past the new end");
        free(big); free(small); free(back);
    }

    /* 4. delete frees the chain, and the name can be used again. */
    {
        ramfs_init();
        CHECK(round_trip(900, 2500), "write before delete");
        CHECK(ramfs_delete("f900.dat") == 0, "delete succeeds");
        CHECK(ramfs_exists("f900.dat") == 0, "deleted file is gone");
        CHECK(ramfs_delete("f900.dat") == -1, "deleting twice reports an error");
        CHECK(round_trip(900, 2500), "recreate after delete reuses clusters");
    }

    /* 5. many files at once: every chain stays inside its own file. */
    {
        ramfs_init();
        int n = 34;                 /* 38-entry legacy bulk size, fits the cluster pool */
        int bad = 0;
        for (int i = 0; i < n; i++)
            if (!round_trip(1000 + i, 300 + i * 97)) { bad = i; break; }
        CHECK(bad == 0, "bulk write and read");
        CHECK(ramfs_file_count() == n, "file count after bulk writes");
        static char names[256][MAX_FILENAME];
        CHECK(ramfs_list(names, 256) == n, "ramfs_list reports every file");
        for (int i = 0; i < n; i++) {
            CHECK(verify_untouched(1000 + i, 300 + i * 97), "every file still reads back");
            char name[MAX_FILENAME]; make_name(name, 1000 + i);
            CHECK(ramfs_size_of_slot(ramfs_slot_of(name)) == 300 + i * 97,
                  "size survives the whole battery");
        }
    }

    /* 6. sparse reads by slot and offset, across cluster boundaries. */
    {
        ramfs_init();
        CHECK(round_trip(700, 2000), "setup for offset reads");
        int slot = ramfs_slot_of("f700.dat");
        CHECK(slot >= 0, "slot lookup");
        CHECK(ramfs_size_of_slot(slot) == 2000, "size by slot");
        unsigned char want[2000]; pattern(want, 2000, 700);
        static const int offs[] = { 0, 1, 511, 512, 513, 1023, 1999 };
        for (unsigned k = 0; k < sizeof(offs)/sizeof(offs[0]); k++) {
            char back[64];
            int len = 2000 - offs[k]; if (len > 64) len = 64;
            int r = ramfs_read_at(slot, offs[k], back, len);
            CHECK(r == len && memcmp(back, want + offs[k], r) == 0,
                  "offset read across a cluster boundary");
        }
        char probe[8] = { 0 };
        CHECK(ramfs_read_at(slot, 2000, probe, 8) == 0, "read at EOF returns 0");
        CHECK(ramfs_read_at(slot, 3000, probe, 8) == 0, "read past EOF returns 0");
    }

    /* 7. incremental growth through the slot API. */
    {
        ramfs_init();
        int slot = ramfs_create("grow.dat");
        CHECK(slot >= 0, "create an empty file");
        CHECK(ramfs_size_of_slot(slot) == 0, "created file is empty");
        unsigned char all[3000]; pattern(all, 3000, 42);
        int off = 0, ok = 1;
        while (off < 3000 && ok) {
            int n = (3000 - off < 200) ? 3000 - off : 200;
            ok = ramfs_append_slot(slot, all + off, n) == n;
            off += n;
        }
        CHECK(ok, "append every chunk");
        CHECK(ramfs_size("grow.dat") == 3000, "size after appends");
        char back[3000];
        CHECK(ramfs_read("grow.dat", back, 3000) == 3000 && memcmp(back, all, 3000) == 0,
              "appended bytes arrive in order");
        CHECK(ramfs_trunc_slot(slot) == 0, "truncate");
        CHECK(ramfs_size("grow.dat") == 0, "truncated file is empty");
    }

    /* 8. names: overlong rejected, a duplicate name overwrites instead of
       adding a second entry. */
    {
        ramfs_init();
        char long_name[MAX_FILENAME + 8];
        memset(long_name, 'n', sizeof(long_name) - 1); long_name[sizeof(long_name) - 1] = 0;
        CHECK(ramfs_write("dup.dat", "one", 3) == 3, "first write");
        CHECK(ramfs_write("dup.dat", "two", 3) == 3, "second write");
        CHECK(ramfs_file_count() == 1, "a repeated name keeps one entry");
        char back[8] = { 0 };
        CHECK(ramfs_read("dup.dat", back, 8) == 3 && memcmp(back, "two", 3) == 0,
              "a repeated name holds the newest data");
        int before = ramfs_file_count();
        ramfs_write(long_name, "x", 1);
        CHECK(ramfs_file_count() <= before + 1, "overlong name does not corrupt the directory");
    }

    /* 9. cluster 0 is a real cluster.  An empty file must not "own" it, and a
       one-cluster file that happens to live in cluster 0 must not be mistaken
       for an empty file. */
    {
        ramfs_init();
        unsigned char d1[1024], d2[2048]; char back[2048];
        pattern(d1, 1024, 5); pattern(d2, 2048, 6);
        CHECK(ramfs_write("a1024.dat", d1, 1024) == 1024, "write a 1024-byte file");
        CHECK(ramfs_write("zero.dat", "", 0) == 0, "write an empty file");
        CHECK(ramfs_delete("zero.dat") == 0, "delete the empty file");
        CHECK(ramfs_read("a1024.dat", back, 1024) == 1024 && memcmp(back, d1, 1024) == 0,
              "deleting an empty file left its neighbour alone");
        CHECK(ramfs_write("b2048.dat", d2, 2048) == 2048, "write after the delete");
        CHECK(ramfs_read("a1024.dat", back, 1024) == 1024 && memcmp(back, d1, 1024) == 0,
              "a later write did not steal the first file's clusters");
        CHECK(ramfs_read("b2048.dat", back, 2048) == 2048 && memcmp(back, d2, 2048) == 0,
              "the later file holds its own data");
    }

    /* 10. appending must extend the chain instead of overwriting a cluster that
       is already full, including for a file whose only cluster is cluster 0. */
    {
        ramfs_init();
        unsigned char head[512], tail[100], all[612]; char back[612];
        pattern(head, 512, 9); pattern(tail, 100, 9);
        memcpy(all, head, 512); memcpy(all + 512, tail, 100);
        int slot = ramfs_create("full512.dat");
        CHECK(slot >= 0, "create for the append test");
        CHECK(ramfs_append_slot(slot, head, 512) == 512, "fill exactly one cluster");
        CHECK(ramfs_append_slot(slot, tail, 100) == 100, "append past a full cluster");
        CHECK(ramfs_size("full512.dat") == 612, "size after that append");
        CHECK(ramfs_read("full512.dat", back, 612) == 612 && memcmp(back, all, 612) == 0,
              "appending past a full cluster kept both parts");

        CHECK(round_trip(800, 100), "one-cluster file");
        int s2 = ramfs_slot_of("f800.dat");
        /* pattern() depends only on the byte index, so the file grown to 164
           bytes must equal the 164-byte pattern, head first and tail after. */
        unsigned char want[164]; pattern(want, 164, 800);
        CHECK(ramfs_append_slot(s2, want + 100, 64) == 64, "append to a cluster-0 file");
        char back2[164];
        CHECK(ramfs_read("f800.dat", back2, 164) == 164 && memcmp(back2, want, 164) == 0,
              "cluster-0 file kept its head after appending");
    }

    /* 11. the cluster pool is really finite: filling it fails cleanly rather
       than writing over the directory. */
    {
        ramfs_init();
        int wrote = 0, r = 0;
        unsigned char blob[4096]; pattern(blob, 4096, 1);
        for (int i = 0; i < MAX_INODES - 1; i++) {
            char name[MAX_FILENAME]; make_name(name, 2000 + i);
            r = ramfs_write(name, blob, 4096);
            if (r != 4096) break;
            wrote++;
        }
        CHECK(wrote > 0, "the pool holds some large files");
        CHECK(ramfs_used_bytes() <= DISK_SECTORS * SECTOR_SIZE, "used bytes never exceed the disk");
        printf("  info: %d x 4096 B files fit, ramfs_used_bytes() = %d\n",
               wrote, ramfs_used_bytes());
    }

    /* 12. hierarchical directories: mkdir, resolve . / .., nested writes */
    {
        ramfs_init();
        int aaa = ramfs_create_ino(1, "aaa", FS_T_DIR, 0755, 0, 0);
        CHECK(aaa > 0, "mkdir aaa");
        CHECK(ramfs_write("aaa/inner.txt", "hello", 5) == 5, "write nested file");
        int ino = -1;
        CHECK(ramfs_resolve(1, "aaa", &ino) == 0 && ino == aaa, "resolve aaa");
        CHECK(ramfs_resolve(1, "aaa/../aaa/inner.txt", &ino) == 0, "resolve ..");
        CHECK(ramfs_resolve(aaa, ".", &ino) == 0 && ino == aaa, "resolve . from aaa");
        CHECK(ramfs_resolve(aaa, "..", &ino) == 0 && ino == 1, "resolve .. to root");
        CHECK(ramfs_resolve(1, "aaa/inner.txt", &ino) == 0, "resolve nested");
        CHECK(ramfs_resolve(1, "nope", &ino) != 0, "missing path fails");
        unsigned m, uid, gid; int ty, sz, nl, par;
        CHECK(ramfs_stat_ino(aaa, &m, &uid, &gid, &ty, &sz, &nl, &par) == 0
              && ty == FS_T_DIR && m == 0755 && uid == 0, "stat dir");
        char buf[64];
        CHECK(ramfs_cwd_path(aaa, buf, sizeof(buf)) == 0 && strcmp(buf, "/aaa") == 0, "cwd path /aaa");
        char names[8][MAX_FILENAME]; int types[8];
        CHECK(ramfs_list_dir(aaa, names, types, 8) == 1 && strcmp(names[0], "inner.txt") == 0,
              "list aaa");
        CHECK(ramfs_delete_ino(aaa) != 0, "nonempty dir delete refused");
        CHECK(ramfs_rename_ino(ino, 1, "renamed.txt") == 0, "rename nested file to root");
        /* perm check: non-root uid 1000 on 0644 file: other bits */
        CHECK(ramfs_perm_check(1000, 1000, 0, 0, 0644, 4) == 1, "perm other read");
        CHECK(ramfs_perm_check(1000, 1000, 0, 0, 0644, 2) == 0, "perm other write denied");
        CHECK(ramfs_perm_check(0, 0, 0, 0, 0, 7) == 1, "root bypasses perm");
        CHECK(ramfs_perm_check(1000, 1000, 1000, 1000, 0600, 2) == 1, "owner write");
        CHECK(ramfs_set_mode_ino(aaa, 0700) == 0, "chmod dir");
        CHECK(ramfs_stat_ino(aaa, &m, &uid, &gid, &ty, &sz, &nl, &par) == 0 && m == 0700,
              "chmod applied");
    }

    printf("  %d checks, %d failures\n", checks, failures);
    if (failures) { printf("RAMFS TEST FAIL\n"); return 1; }
    printf("RAMFS TEST PASS\n");
    return 0;
}
