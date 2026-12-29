     .section .text
     .globl trap_entry
     .align 2
trap_entry:
#if MINIOS_TRACE
     csrr t0, sepc                    /* raw CSR snapshot before anything moves:
                                        lets the C dispatcher verify what the
                                        hardware actually reported */
     la   t1, g_trap_sepc
     sd   t0, 0(t1)
     csrr t0, scause
     la   t1, g_trap_cause
     sd   t0, 0(t1)
     csrr t0, satp
     la   t1, g_trap_satp
     sd   t0, 0(t1)
     csrr t0, sstatus
     la   t1, g_trap_sstatus
     sd   t0, 0(t1)
     csrr t0, stval
     la   t1, g_trap_stval
     sd   t0, 0(t1)
#endif
     /* save all registers on the current stack */
     addi sp, sp, -272
     sd   ra,   0(sp)
     sd   t0,   8(sp)
     sd   t1,   16(sp)
     sd   t2,   24(sp)
     sd   t3,   32(sp)
     sd   t4,   40(sp)
     sd   t5,   48(sp)
     sd   t6,   56(sp)
     sd   a0,   64(sp)
     sd   a1,   72(sp)
     sd   a2,   80(sp)
     sd   a3,   88(sp)
     sd   a4,   96(sp)
     sd   a5,   104(sp)
     sd   a6,   112(sp)
     sd   a7,   120(sp)
     sd   s1,   128(sp)
     sd   s2,   136(sp)
     sd   s3,   144(sp)
     sd   s4,   152(sp)
     sd   s5,   160(sp)
     sd   s6,   168(sp)
     sd   s7,   176(sp)
     sd   s8,   184(sp)
     sd   s9,   192(sp)
     sd   s10,  200(sp)
     sd   s11,  208(sp)
     /* s0 belongs here.  The block below it used to save t0-t6 a second time,
        which is harmless but leaves s0 unsaved: the C trap handler and every
        syscall helper may use s0, and a user program that keeps a pointer in
        s0 across a syscall gets back whatever the kernel left there. */
     sd   s0,   216(sp)
     sd   gp,   224(sp)   /* gp is not a callee-saved register, but user
                            images built without crt0 (xgcc/cc1) rely on the
                            kernel setting it at execve; save/restore it so
                            the value survives traps and forks. */
     sd   tp,   232(sp)   /* thread pointer: TLS base, set at execve;
                            binutils (as/ld) uses TLS variables via tp. */
     sd   zero, 240(sp)
     sd   zero, 248(sp)
     sd   zero, 256(sp)
     sd   zero, 264(sp)

     mv   a0, sp              /* frame base for trap_handler */
     call trap_handler

     /* trap_handler may have switched to another process.  Switch the page
        table HERE, not inside C: trap_handler's own frame (saved ra and
        s-registers) lives on the trapped process's user stack, and a satp
        switch while that C code is still running remaps those frame slots
        into another process's slot - the kernel then "returns" through the
        copy that fork made of the OTHER slot's stale stack.  Until this
        point satp still maps the trapped process's memory, so the C
        epilogue reads back exactly what it wrote. */
     la   t0, g_next_satp
     ld   t0, 0(t0)
     csrw satp, t0
     sfence.vma

     /* reload sp from g_next_sp (the next process's frame base, or the
        kernel resume frame) - now translated by the next process's tables */
     la   t0, g_next_sp
     ld   sp, 0(t0)

     /* restore all registers */
     ld   ra,   0(sp)
     ld   t0,   8(sp)
     ld   t1,   16(sp)
     ld   t2,   24(sp)
     ld   t3,   32(sp)
     ld   t4,   40(sp)
     ld   t5,   48(sp)
     ld   t6,   56(sp)
     ld   a0,   64(sp)
     ld   a1,   72(sp)
     ld   a2,   80(sp)
     ld   a3,   88(sp)
     ld   a4,   96(sp)
     ld   a5,  104(sp)
     ld   a6,  112(sp)
     ld   a7,  120(sp)
     ld   s1,  128(sp)
     ld   s2,  136(sp)
     ld   s3,  144(sp)
     ld   s4,  152(sp)
     ld   s5,  160(sp)
     ld   s6,  168(sp)
     ld   s7,  176(sp)
     ld   s8,  184(sp)
     ld   s9,  192(sp)
     ld   s10, 200(sp)
     ld   s11, 208(sp)
     ld   s0,  216(sp)
     ld   gp,  224(sp)
     ld   tp,  232(sp)
     addi sp, sp, 272

#if MINIOS_TRACE
     /* Snapshot exactly what sret is about to use (sepc CSR, satp, target
        sp) and jump to a probe stub that stores them.  The stub lives in
        kernel .text (always fetchable) and then performs the real sret, so
        the log shows the true hardware hand-off. */
     csrr t0, sepc
     la   t1, g_sret_sepc
     sd   t0, 0(t1)
     csrr t0, satp
     la   t1, g_sret_satp
     sd   t0, 0(t1)
     la   t1, g_sret_sp
     sd   sp, 0(t1)
     j    sret_probe
#else
     sret
#endif

#if MINIOS_TRACE
     .section .text
     .globl sret_probe
     .align 2
sret_probe:
     /* ra/sp/registers already hold the restored target-process values;
        store them, then perform the real sret. */
     la   t1, g_sret_count
     ld   t0, 0(t1)
     addi t0, t0, 1
     sd   t0, 0(t1)
     la   t1, g_sret_ra
     sd   ra, 0(t1)
     csrr t0, sstatus
     la   t1, g_sret_sstatus
     sd   t0, 0(t1)
     sret
#endif

     .bss
     .globl g_kernel_sp
     .globl g_kernel_ra
     .globl g_kernel_resume
g_kernel_sp:     .dword 0
g_kernel_ra:     .dword 0
g_kernel_resume: .dword 0
#if MINIOS_TRACE
     .globl g_trap_sepc
     .globl g_trap_cause
     .globl g_trap_satp
     .globl g_trap_sstatus
     .globl g_trap_stval
     .globl g_sret_sepc
     .globl g_sret_satp
     .globl g_sret_sp
     .globl g_sret_ra
     .globl g_sret_sstatus
     .globl g_sret_count
g_trap_sepc:     .dword 0
g_trap_cause:    .dword 0
g_trap_satp:     .dword 0
g_trap_sstatus:  .dword 0
g_trap_stval:    .dword 0
g_sret_sepc:     .dword 0
g_sret_satp:     .dword 0
g_sret_sp:       .dword 0
g_sret_ra:       .dword 0
g_sret_sstatus:  .dword 0
g_sret_count:    .dword 0
#endif
