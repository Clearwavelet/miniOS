#include "miniOS.h"
#include "virtio.h"
#include "mini_net.h"

/* NS16550A UART at 0x10000000 (QEMU virt) */
#define UART_BASE   0x10000000UL
#define UART_RBR     0   /* receive buffer */
#define UART_THR     0   /* transmit holding */
#define UART_LSR     5   /* line status */
#define UART_LSR_DR  0x01   /* data ready */
#define UART_LSR_THRE 0x20 /* transmitter empty */

static inline void uart_reg_write(int reg, uint8_t v)
{
    *(volatile uint8_t *)(UART_BASE + reg) = v;
}

static uint8_t uart_reg_read(int reg)
{
    return *(volatile uint8_t *)(UART_BASE + reg);
}

/* ---------- console input queue ----------
 *
 * The 16550 holds at most 16 received bytes, and whatever the receiver
 * already buffered is discarded by the "clear receiver FIFO" write in
 * uart_init().  Characters typed while QEMU and the boot code are still
 * running are the first to arrive, so a kernel that only touches the UART
 * when a process calls read(0) loses exactly those: "ls" reached the shell
 * as "s", "echo hi" as "cho hi".  Draining the receiver into this queue
 * whenever the kernel gets a chance (every scheduler pass) means a byte
 * cannot be overwritten or reset away before the shell reads it.
 */
#define CONSQ_SIZE 512
static unsigned char consq[CONSQ_SIZE];
static int cons_head, cons_count;

static void cons_put(int c)
{
#if MINIOS_TRACE
    static int logged = 8;             /* trace mode: log the first bytes */
#endif
    if (cons_count < CONSQ_SIZE) {
        consq[(cons_head + cons_count) % CONSQ_SIZE] = (unsigned char)c;
        cons_count++;
#if MINIOS_TRACE
        if (logged-- > 0) { puts("[rx] "); puthex((unsigned char)c, 2); puts("\n"); }
#endif
    }
}

/* Move everything the receiver currently holds into the queue. */
void uart_drain(void)
{
    while (uart_reg_read(UART_LSR) & UART_LSR_DR)
        cons_put(uart_reg_read(UART_RBR));
}

int cons_get(void)
{
    if (cons_count == 0)
        return -1;
    int c = consq[cons_head];
    cons_head = (cons_head + 1) % CONSQ_SIZE;
    cons_count--;
    return (char)c;
}

int cons_pending(void) { return cons_count; }

void uart_init(void)
{
    /* Pre-init state straight from the device: IIR bits 7:6 say whether the
       FIFO was already on when QEMU started the guest. */
#if MINIOS_TRACE
    puts("[uart] pre: LSR="); puthex(uart_reg_read(UART_LSR), 2);
    puts(" IIR="); puthex(uart_reg_read(2), 2); puts("\n");
#endif

    /* Rescue anything the device already holds *before* reconfiguring it:
       those bytes were typed during boot and would otherwise be cleared. */
    uart_drain();

    /* 16550A register map: 0=DLL/THR, 1=IER/DLM, 2=FCR, 3=LCR, 4=MCR, 5=LSR */
    uart_reg_write(1, 0x00);  /* IER: disabled interrupts */
    uart_reg_write(3, 0x80);  /* LCR: DLAB = 1 */
    uart_reg_write(0, 0x03);  /* DLL: divisor 3 -> 115200 baud @ 1.8432MHz */
    uart_reg_write(1, 0x00);  /* DLM */
    uart_reg_write(3, 0x03);  /* LCR: DLAB = 0, 8N1 */
    /* FCR bit0 enable FIFO, bits6:5 = 00 -> 1-byte RX trigger.  The
       self-clearing bits 1 ("clear receiver FIFO") and 2 are deliberately
       NOT set: this kernel has already rescued, and will keep rescuing,
       whatever the receiver holds, and a clear throws away the byte that
       happens to land in between - which is exactly how the newline that
       terminated the first typed line disappeared.
       The trigger is 1 rather than 14 because the kernel polls LSR.DR and
       has no interrupts: with a higher trigger the received bytes stay
       invisible in the FIFO until enough of them pile up, and a line typed
       a few milliseconds apart looks like it lost its newline. */
    uart_reg_write(2, 0x01);  /* FCR: enable FIFO, 1-byte trigger, no clear */
    uart_reg_write(4, 0x0B);  /* MCR: DTR, RTS, OUT2 */

    /* Anything that arrived while the registers were being set up. */
    uart_drain();
#if MINIOS_TRACE
    puts("[uart] post: LSR="); puthex(uart_reg_read(UART_LSR), 2);
    puts(" queued="); putdec(cons_pending()); puts("\n");
#endif
}

static void uart_wait_tx(void)
{
    while (!(uart_reg_read(UART_LSR) & UART_LSR_THRE))
        ;
}

void putc(char c)
{
    uart_wait_tx();
    uart_reg_write(UART_THR, c);
}

void puts(const char *s)
{
    while (*s)
        putc(*s++);
}

void putdec(long n)
{
    char buf[24];
    int i = 0;
    unsigned long un;
    if (n < 0) { putc('-'); un = (unsigned long)-(n + 1) + 1; }
    else un = (unsigned long)n;
    if (un == 0) { putc('0'); return; }
    while (un > 0) { buf[i++] = '0' + (un % 10); un /= 10; }
    while (i > 0) putc(buf[--i]);
}

void puthex(uint64_t v, int digits)
{
    for (int i = digits - 1; i >= 0; i--) {
        int d = (v >> (i * 4)) & 0xF;
        putc(d < 10 ? '0' + d : 'a' + d - 10);
    }
}

void printmem(const void *p, int len)
{
    const uint8_t *b = p;
    for (int i = 0; i < len; i++) putdec(b[i]);
}

int getc_blocking(void)
{
    int c;
    for (;;) {
        uart_drain();
        c = cons_get();
        if (c >= 0)
            return c;
    }
}

int getc_nowait(void)
{
    uart_drain();
    return cons_get();
}

/* Can a process blocked on console input be woken? */
int uart_input_ready(void)
{
    uart_drain();
    return cons_pending() > 0;
}

void clear_screen(void)
{
    puts("\033[2J\033[H");
}

/* ---------- trap handling ----------
 *
 * Privilege layout:
 *   M-mode : boot code + trap_entry (stvec and mtvec both point here)
 *   S-mode : the kernel proper (main, shell, ramfs, elf loader, BASIC)
 *   U-mode : user programs loaded by elf.c
 *
 * medeleg delegates U-mode ecalls, load/store access faults (PMP
 * violations) and illegal instructions to the S-mode handler, so user
 * programs interact with the kernel through ordinary S-mode traps.
 * All traps here therefore arrive in S-mode via stvec with fresh
 * sepc/scause/stval; the handler must only use S-mode CSRs (mepc etc.
 * are M-mode CSRs and fault from S-mode).  M-mode always bypasses PMP,
 * and S-mode is granted everything by pmpcfg1, so only U-mode sees a
 * restricted address space.
 */

void trap_handler(long frame_sp)
{
    uintptr_t epc, cause, tval;
    /* a7/a0..a2 live in the trap frame (trap.S layout: a0@64, a7@120) */
    long a7 = *(long *)(frame_sp + 120);
    long a0 = *(long *)(frame_sp + 64);
    long a1 = *(long *)(frame_sp + 72);
    long a2 = *(long *)(frame_sp + 80);
    long a3 = *(long *)(frame_sp + 88);
    long a4 = *(long *)(frame_sp + 96);
    long a5 = *(long *)(frame_sp + 104);
    __asm__ volatile(
        "csrr %0, sepc\n\t"
        "csrr %1, scause\n\t"
        "csrr %2, stval\n\t"
        : "=&r"(epc), "=&r"(cause), "=&r"(tval)
        :: "memory"
    );

    uintptr_t cause_code = cause & 0x7fffffffUL;


    /* Multi-process path: a process is resident, hand the frame to
       proc.c which runs the syscall and picks the next process.
       trap.S reloads sp from g_next_sp before restoring registers. */
    if (proc_active()) {
        trap_dispatch(frame_sp, (long)epc, (long)cause_code,
                      a7, a0, a1, a2, a3, a4, a5);
        return;
    }
    /* Legacy path: keep the reload target equal to the live frame so
       trap.S's sp reload lands back on this same frame. */
    g_next_sp = frame_sp;
    __asm__ volatile ("csrr %0, satp" : "=r"(g_next_satp));

    /* Legacy single-task path (run <file.elf> without proc slots):
       were we trapped from U-mode?  Hardware sets sstatus.SPP. */
    int from_u;
    __asm__ volatile("csrr %0, sstatus" : "=r"(from_u));
    from_u = (from_u >> 8) & 1;   /* SPP: 0 = U */

    if (cause_code == 8 || cause_code == 9 || cause_code == 11) { /* ecall */
        switch (a7) {
        case SYS_EXIT:
            puts("[user program exited, code ");
            putdec(a0);
            puts("]\n");
            /* Return to the kernel: restore the saved kernel stack pointer
               and sret directly to the resume point stored by enter_user.
               We must NOT go through trap_entry's register restore path,
               because sp has already been switched to the kernel stack
               and the saved frame lives on the (now abandoned) user stack.
               enter_user restores ra/s-registers itself at the resume label.
               Set sstatus.SPP=1 so that sret lands back in S-mode kernel
               code (SPP=0 would return to U-mode). */
            __asm__ volatile(
                "la   t0, g_kernel_sp\n\t"
                "ld   t1, 0(t0)\n\t"
                "mv   sp, t1\n\t"
                "la   t0, g_kernel_resume\n\t"
                "ld   t1, 0(t0)\n\t"
                "csrw sepc, t1\n\t"
                "li   t2, 0x120\n\t"      /* SPIE | SPP */
                "csrs sstatus, t2\n\t"    /* set (not overwrite): keep SUM */
                "sret\n\t"
                ::: "memory"
            );
            return; /* unreachable */
        case SYS_BRK: {
            /* Same rule as the multi-process path: nb <= 0 queries the
               break, growth beyond the heap ceiling is refused. */
            long nb = a0;
            if (nb > 0 && nb <= legacy_brk_top) legacy_brk = nb;
            *(long *)(frame_sp + 64) = legacy_brk;
            break;
        }
        case SYS_WRITE: {
            /* Same ABI as libc sys_write(): a0 = fd, a1 = buf, a2 = len.
               (An older convention passed the string in a0; doing that here
               makes the handler dereference the fd and fault inside the
               trap handler itself.)  This path has no fd table, so the
               standard descriptors go to the console. */
            long ret = -38;                       /* ENOSYS */
            if ((a0 == 1 || a0 == 2) && a1 && a2 >= 0) {
                const char *buf = (const char *)a1;
                for (long i = 0; i < a2; i++) putc(buf[i]);
                ret = a2;
            }
            *(long *)(frame_sp + 64) = ret;       /* a0 seen by the user */
            break;
        }
        default:
            puts("[unknown ecall "); putdec(a7); puts("]\n");
            *(long *)(frame_sp + 64) = -38;       /* ENOSYS */
            break;
        }
        epc += 4; /* skip the ecall */
    } else if (from_u == 0) {
        /* faults from U-mode: report and skip the offending instruction
           so a runaway user program doesn't wedge the shell */
        puts("\n[user trap] cause="); putdec((long)cause_code);
        puts(" epc="); puthex(epc, 16);
        puts(" tval="); puthex(tval, 16);
        puts("\n");
        epc += 4;
    } else {
        puts("\n[trap] cause="); putdec((long)cause_code);
        puts(" epc="); puthex(epc, 16);
        puts(" tval="); puthex(tval, 16);
        puts("\n");
    }
    __asm__ volatile("csrw sepc, %0" :: "r"(epc));
}

void trap_init(void)
{
    /* PMP (RV64: pmpcfg0 is 64-bit and holds all 8 entries):
       entry 0 = TOR [0, user_region_end): RWX for S and U
                 (kernel RAM + UART + user program region + user stack)
       entry 1 = TOR [0, dram_end):        RWX for S and M
       U-mode accesses above user_region_end match no entry -> fault.
       M-mode bypasses PMP entirely (no lock bit), so boot code is safe. */
    __asm__ volatile(
        "la   t0, user_region_end\n\t"
        "srli t0, t0, 2\n\t"          /* TOR: address >> 2 */
        "csrw pmpaddr0, t0\n\t"
        "la   t1, dram_end\n\t"
        "srli t1, t1, 2\n\t"
        "csrw pmpaddr1, t1\n\t"
        "li   t2, 0x0F0F\n\t"        /* entry0 TOR|RWX, entry1 TOR|RWX */
        "csrw pmpcfg0, t2\n\t"
    );

    /* Delegate to S-mode: U ecall (8), load/store access faults (5,7),
       illegal instruction (2), and the three page-fault causes
       (12 instruction, 13 load, 15 store) needed by Sv32 windows. */
    __asm__ volatile("li   t0, 0xF1A4\n\t"
                     "csrw medeleg, t0");
    __asm__ volatile("csrw mideleg, zero");

    __asm__ volatile("la   t0, trap_entry\n\t"
                     "csrw mtvec, t0\n\t"
                     "csrw stvec, t0\n\t"
                     "csrw mie, zero");     /* poll ecalls only, for now */

    /* SUM (bit 18): the kernel deliberately touches user pages - the trap
       frame lives on the user stack (trap.S), argv strings go onto it, and
       syscall helpers read/write user buffers.  Without SUM every such
       S-mode access to a U page faults with cause 13/15. */
    __asm__ volatile("li   t0, 0x40000\n\t"
                     "csrs sstatus, t0");
}

/* Linker-provided symbols (see linker.ld) */
extern char user_region_end[];
extern char dram_end[];

static void shell_boot(void);

/* BusyBox ifconfig first looks for /proc/net/dev.  Keep a small procfs
 * compatible file so interface enumeration does not depend on a full procfs
 * implementation.  The address and flags still come from the kernel ioctl. */
static void install_proc_net_dev(void)
{
    int proc, net, dev;

    if (ramfs_resolve(1, "/proc", &proc) != 0) {
        proc = ramfs_create_ino(1, "proc", RAMFS_T_DIR, 0755, 0, 0);
        if (proc < 0) return;
    }
    if (ramfs_resolve(1, "/proc/net", &net) != 0) {
        net = ramfs_create_ino(proc, "net", RAMFS_T_DIR, 0755, 0, 0);
        if (net < 0) return;
    }
    if (ramfs_resolve(1, "/proc/net/dev", &dev) == 0) return;

    dev = ramfs_create_ino(net, "dev", RAMFS_T_REG, 0444, 0, 0);
    if (dev < 0) return;

    static const char header[] =
        "Inter-|   Receive                                                |  Transmit\n"
        " face |bytes    packets errs drop fifo frame compressed multicast|bytes    packets errs drop fifo colls carrier compressed\n";
    static const char interface[] =
        "    en0: 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0\n";
    if (ramfs_write_ino(dev, header, sizeof(header) - 1) < 0) return;
    if (mini_net_present())
        ramfs_append_ino(dev, interface, sizeof(interface) - 1);
}

void main(void)
{
    uart_init();
    trap_init();
    /* Probe virtio devices in M-mode (PMP bypassed), then bring up the
       polled IPv4 stack.  A missing network device is not a boot failure. */
    virtio_init_all();
    mini_net_init();

    puts("\n=========================================\n");
    puts("  miniOS - RISC-V toy operating system\n");
    puts("  M-mode boot | S-mode kernel | U-mode user\n");
    puts("=========================================\n");

    ramfs_init();
    install_proc_net_dev();

    puts("Disk filesystem mounted: "); putdec(ramfs_file_count());
    puts(" files\n");
    puts("Type 'help' for commands.\n\n");

    /* Drop from M-mode to S-mode for the rest of the OS.
       mepc must point at the resume label right after the mret, else
       mret jumps to the reset default (0) and fault-walks low memory.
       mstatus.MPP = 01 (S) and mret enters S-mode at the resume point. */
    __asm__ volatile(
        "la   t0, 1f\n\t"
        "csrw mepc, t0\n\t"
        "li   t1, 0x800\n\t"      /* MPP = 01 << 11 = 0x800 (bits[12:11]) */
        "csrs mstatus, t1\n\t"
        "mret\n\t"
        "1:\n\t"
        ::: "memory"
    );

    shell_boot();

    /* should not reach here */
    while (1) __asm__ volatile("wfi");
}

/* Boot the process system: BusyBox (ash) as PID 1 by default.  If the
   boot image (MINIOS_BOOT_IMG, default "busybox.elf") is missing from the
   disk, proc_boot falls back to the legacy kernel shell (shell_loop). */
static void shell_boot(void)
{
    proc_boot();
}