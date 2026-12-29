/* _start for cc1/xgcc on miniOS: no crt0, so the kernel jumps straight
   to the entry point.  Run the ELF .init_array constructors (C++ static
   initializers such as riscv_vector::mode_vtype_infos, whose constructor
   fills tables that otherwise stay zero) before calling main.

   The section headers are not loaded by the kernel (they lie past the
   last LOAD segment), so the .init_array link address and size are
   baked in via -DINIT_ARRAY_ADDR=... -DINIT_ARRAY_SIZE=... (from
   riscv64-elf-readelf -S).  The window VA is derived from the minimum
   LOAD p_vaddr read from the program headers, which are loaded.  The
   kernel's data-pointer relocation scan already remaps the entry
   pointers to window VAs. */
#include <stdio.h>
#include <stdlib.h>

extern int main(int argc, char **argv, char **envp);

#define WINDOW_BASE 0x80400000UL

#ifndef INIT_ARRAY_ADDR
#error "INIT_ARRAY_ADDR not defined"
#endif
#ifndef INIT_ARRAY_SIZE
#error "INIT_ARRAY_SIZE not defined"
#endif

struct Elf64_Ehdr {
    unsigned char e_ident[16];
    unsigned short e_type, e_machine;
    unsigned int e_version;
    unsigned long e_entry, e_phoff, e_shoff;
    unsigned int e_flags;
    unsigned short e_ehsize, e_phentsize, e_phnum;
    unsigned short e_shentsize, e_shnum, e_shstrndx;
};

struct Elf64_Phdr {
    unsigned int p_type, p_flags;
    unsigned long p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_align;
};

static void run_init_array(void)
{
    const struct Elf64_Ehdr *eh = (const struct Elf64_Ehdr *)WINDOW_BASE;
    if (eh->e_ident[0] != 0x7f || eh->e_ident[1] != 'E' ||
        eh->e_ident[2] != 'L' || eh->e_ident[3] != 'F')
        return;
    if (!eh->e_phoff || !eh->e_phnum)
        return;
    const struct Elf64_Phdr *ph =
        (const struct Elf64_Phdr *)(WINDOW_BASE + eh->e_phoff);
    unsigned long base_va = 0;
    for (unsigned i = 0; i < eh->e_phnum; i++)
        if (ph[i].p_type == 1 && (!base_va || ph[i].p_vaddr < base_va))
            base_va = ph[i].p_vaddr;
    if (!base_va)
        return;
    unsigned long *p =
        (unsigned long *)(WINDOW_BASE + ((unsigned long)INIT_ARRAY_ADDR - base_va));
    for (unsigned long off = 0; off < (unsigned long)INIT_ARRAY_SIZE; off += 8)
        ((void (*)(void))p[off / 8])();
}

void _start(int argc, char **argv, char **envp)
{
    run_init_array();
    exit(main(argc, argv, envp));
}
