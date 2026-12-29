OUTPUT_ARCH(riscv)
ENTRY(_start)

SECTIONS
{
    /* .text stays at 0x80000000 (QEMU -kernel loads there and starts
       there).  .rodata/.data/.bss go above all process slots
       (0x80400000..0x9c400000, 4 x 80 MiB): the 80 MiB window remap
       (L2 indices 2..41) must never cover kernel .rodata/.bss, or
       under slot>=1 tables those VAs would be remapped into the slot's
       physical copy and kernel globals would be stale fork snapshots.
       L1 bucket 7 is an identity gigapage. */
    . = 0x80000000;

    .text : {
        *(.text.entry)
        *(.text .text.*)
    }

    . = 0x90000000;
    .rodata : { *(.rodata .rodata.*) }

    .data : { *(.data .data.*) }

    .bss : {
        *(.bss .bss.*)
        *(.sbss .sbss.*)
    }

    . = ALIGN(16);
    __bss_end = .;
    __stack_top = . + 0x40000;   /* 256KB kernel stack */

    /* PMP bounds used by trap_init (main.c):
       U-mode may access [0, user_region_end); M-mode bypasses PMP. */
    user_region_end = 0x90000000;   /* PMP bound: kernel .rodata base (process slots end 0x9c400000) */
    dram_end = 0x100000000;        /* 512MB DRAM (QEMU -m 512M) */
}