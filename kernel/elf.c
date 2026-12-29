/*
 * elf.c - minimal ELF64 loader for RV64 executables.
 *
 * Loads PT_LOAD segments to their physical addresses, sets up a
 * dedicated user stack, and jumps to the entry point. The program
 * exits via ecall (a7 = 93 SYS_EXIT / 64 SYS_WRITE), which is
 * handled by the machine-mode trap handler in main.c.
 */
#include "miniOS.h"
#include <string.h>

typedef struct {
    uint8_t ident[16];
    uint16_t type;
    uint16_t machine;
    uint32_t version;
    uint64_t entry;
    uint64_t phoff;
    uint64_t shoff;
    uint32_t flags;
    uint16_t ehsize;
    uint16_t phentsize;
    uint16_t phnum;
    uint16_t shentsize;
    uint16_t shnum;
    uint16_t shstrndx;
} elf64_ehdr_t;

typedef struct {
    uint32_t type;
    uint32_t flags;
    uint64_t offset;
    uint64_t vaddr;
    uint64_t paddr;
    uint64_t filesz;
    uint64_t memsz;
    uint64_t align;
} elf64_phdr_t;

#define PT_LOAD 1

static int file_buffer[64 * 1024]; /* 256KB scratch buffer for ELF files */

typedef void (*entry_fn)(void);

extern uintptr_t g_kernel_sp;
extern uintptr_t g_kernel_resume;

/* Saved caller context for enter_user: ra, gp and s1-s11.
   The user program is free to clobber ALL of these, and the exit path in
   trap_handler (SYS_EXIT) does an sret directly to the resume label WITHOUT
   going through trap_entry's register restore (its frame lives on the
   abandoned user stack).  So enter_user must save the callee-saved registers
   itself and restore them at the resume point; otherwise shell_loop's
   inlined read_line keeps using a clobbered s2 (the line-buffer pointer)
   and faults with cause=7. */
uint64_t g_user_ctx[13]; /* [0]=ra, [1]=gp, [2..12]=s1..s11 */

static void enter_user(uintptr_t entry, uintptr_t stack_top,
                       long argc, uintptr_t argv)
{
    /* Save kernel context, switch to the user stack, then sret into
       U-mode at the entry point (SPP=0 selects U-mode on sret).
       When the program exits via ecall, the trap handler restores sp and
       srets (SPP=1) to g_kernel_resume, the instruction right after the
       sret below.
       enter_user runs in S-mode (kernel), so it must use the S-mode CSRs
       sepc/sstatus -- mepc/mstatus are M-mode CSRs and fault when read
       or written from S-mode. */
    __asm__ volatile(
        "la   t0, g_kernel_sp\n\t"
        "sd   sp, 0(t0)\n\t"
        "la   t0, g_user_ctx\n\t"
        "sd   ra,   0(t0)\n\t"
        "sd   gp,   8(t0)\n\t"
        "sd   s1,  16(t0)\n\t"
        "sd   s2,  24(t0)\n\t"
        "sd   s3,  32(t0)\n\t"
        "sd   s4,  40(t0)\n\t"
        "sd   s5,  48(t0)\n\t"
        "sd   s6,  56(t0)\n\t"
        "sd   s7,  64(t0)\n\t"
        "sd   s8,  72(t0)\n\t"
        "sd   s9,  80(t0)\n\t"
        "sd   s10, 88(t0)\n\t"
        "sd   s11, 96(t0)\n\t"
        "mv   sp, %0\n\t"
        "mv   a0, %2\n\t"         /* argc, as execve leaves it */
        "mv   a1, %3\n\t"         /* argv */
        "la   t1, g_kernel_resume\n\t"
        "la   t2, 1f\n\t"
        "sd   t2, 0(t1)\n\t"
        /* sepc = entry; SPP = 0 (U-mode), SPIE = 1; sret -> U-mode */
        "mv   t3, %1\n\t"
        "csrw sepc, t3\n\t"
        "li   t3, 0x20\n\t"     /* SPIE = 1 */
        "csrs sstatus, t3\n\t"
        "li   t3, 0x100\n\t"   /* SPP bit mask */
        "csrc sstatus, t3\n\t" /* SPP = 0 -> return to U-mode */
        "sret\n\t"
        "1:\n\t"
        /* restore everything the user program may have clobbered */
        "la   t0, g_user_ctx\n\t"
        "ld   ra,   0(t0)\n\t"
        "ld   gp,   8(t0)\n\t"
        "ld   s1,  16(t0)\n\t"
        "ld   s2,  24(t0)\n\t"
        "ld   s3,  32(t0)\n\t"
        "ld   s4,  40(t0)\n\t"
        "ld   s5,  48(t0)\n\t"
        "ld   s6,  56(t0)\n\t"
        "ld   s7,  64(t0)\n\t"
        "ld   s8,  72(t0)\n\t"
        "ld   s9,  80(t0)\n\t"
        "ld   s10, 88(t0)\n\t"
        "ld   s11, 96(t0)\n\t"
        :: "r"(stack_top), "r"(entry), "r"(argc), "r"(argv)
        : "memory"
    );
}

/* Dedicated user stack, placed well above the program load address so it
   never collides with the loaded ELF segments. 32 KB is plenty for the
   toy programs. Must stay below `user_region_end` (linker.ld) or the
   PMP entry bounding U-mode will fault. */
#define USER_STACK_TOP 0x80480000

long legacy_brk;          /* current program break (legacy path) */
long legacy_brk_top;      /* highest address that break may reach */

int elf_load_and_run(const char *filename)
{
    int len = ramfs_read(filename, file_buffer, sizeof(file_buffer));
    if (len < 0) {
        puts("run: file not found: ");
        puts(filename);
        puts("\n");
        return -1;
    }

    elf64_ehdr_t *ehdr = (elf64_ehdr_t *)file_buffer;

    /* sanity checks */
    if (!(ehdr->ident[0] == 0x7f && ehdr->ident[1] == 'E' &&
          ehdr->ident[2] == 'L' && ehdr->ident[3] == 'F')) {
        puts("run: not an ELF file\n");
        return -1;
    }
    if (ehdr->machine != 243 /* RISC-V */) {
        puts("run: not a RISC-V executable\n");
        return -1;
    }

    elf64_phdr_t *phdr = (elf64_phdr_t *)((uint8_t *)file_buffer + ehdr->phoff);

    extern char user_region_end[];        /* PMP bound, see linker.ld */
    long max_end = 0;

    for (int i = 0; i < ehdr->phnum; i++) {
        if (phdr[i].type != PT_LOAD)
            continue;
        /* A segment outside the user region would let a malformed image write
           over the kernel, so refuse it instead of copying blindly. */
        if (phdr[i].paddr < PROC_VA_BASE ||
            phdr[i].paddr + phdr[i].memsz > (uintptr_t)user_region_end) {
            puts("run: segment outside the user region: paddr=");
            puthex(phdr[i].paddr, 10);
            puts(" memsz=");
            puthex(phdr[i].memsz, 10);
            puts("\n");
            return -1;
        }
        uint8_t *dst = (uint8_t *)phdr[i].paddr;
        const uint8_t *src = (const uint8_t *)file_buffer + phdr[i].offset;
        if (phdr[i].filesz > 0)
            memcpy(dst, src, phdr[i].filesz);
        /* zero-fill .bss portion */
        if (phdr[i].memsz > phdr[i].filesz)
            memset(dst + phdr[i].filesz, 0, phdr[i].memsz - phdr[i].filesz);
        if ((long)(phdr[i].paddr + phdr[i].memsz) > max_end)
            max_end = (long)(phdr[i].paddr + phdr[i].memsz);
    }

    /* Heap bookkeeping for the legacy single-task path; brk starts above the
       image and may grow toward the user stack (same rule as struct proc). */
    legacy_brk     = (max_end + 4095) & ~4095L;
    legacy_brk_top = USER_STACK_TOP - 0x10000;

    puts("[loaded ");
    puts(filename);
    puts(", entry=");
    puthex(ehdr->entry, 16);
    puts("]\n");

    /* argv = { name, NULL } at the top of the fresh user stack and the
       initial sp just below it - the same layout SYS_EXECVE builds, so
       main() gets a real argc/argv instead of leftover registers. */
    size_t name_len = strlen(filename) + 1;
    uintptr_t name = ((uintptr_t)USER_STACK_TOP - name_len) & ~7UL;
    memcpy((void *)name, filename, name_len);
    uintptr_t argv = (name - 16) & ~7UL;
    *(uintptr_t *)argv       = name;
    *(uintptr_t *)(argv + 8) = 0;

    enter_user((uintptr_t)ehdr->entry, argv, 1, argv);
    return 0;
}