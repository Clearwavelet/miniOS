/*
 * shell.c - interactive command-line shell.
 */
#include "miniOS.h"
#include <string.h>

#define LINE_MAX 256

int g_exit_flag = 0;

static char line[LINE_MAX];
static int  line_len = 0;

static void read_line(void)
{
    line_len = 0;
    for (;;) {
        int c = getc_blocking();
        if (c == '\r' || c == '\n') {
            putc('\n');
            line[line_len] = '\0';
            return;
        }
        if (c == 127 || c == 8) {        /* backspace */
            if (line_len > 0) {
                line_len--;
                puts("\b \b");
            }
            continue;
        }
        if (c >= 32 && c < 127 && line_len < LINE_MAX - 1) {
            line[line_len++] = c;
            putc(c);
        }
    }
}

/* split line into argv (NUL-separated in a scratch buffer) */
static int split_args(char *out, int outmax, const char *in)
{
    int argc = 0;
    const char *p = in;
    char *w = out;          /* write cursor */
    out[0] = '\0';
    while (*p && argc < 16) {
        while (*p == ' ') p++;
        if (!*p) break;
        const char *start = p;
        while (*p && *p != ' ') p++;
        int len = p - start;
        if (argc + len + 2 > outmax) break;
        memcpy(w, start, len);
        w += len;
        *w++ = '\0';
        argc++;
        while (*p == ' ') p++;
    }
    *w = '\0';
    return argc;
}

static void cmd_help(void)
{
    puts("miniOS shell commands:\n");
    puts("  help              show this help\n");
    puts("  ls                list files in the RAM filesystem\n");
    puts("  cat <file>        print a text file\n");
    puts("  echo <text>       write text into <file> (see: echo hello.txt hi there)\n");
    puts("                    form: echo <name> <words...>\n");
    puts("  rm <file>         delete a file\n");
    puts("  info <file>       show file size\n");
    puts("  run <file.elf>    run an ELF executable from the filesystem\n");
    puts("  basic <file.bas>  run a BASIC program from the filesystem\n");
    puts("  basic             enter interactive BASIC mode\n");
    puts("  mem               show memory layout info\n");
    puts("  clear             clear the screen\n");
    puts("  reboot            reboot the system (exit qemu)\n");
}

static void cmd_ls(void)
{
    char names[32][MAX_FILENAME];
    int n = ramfs_list(names, 32);
    if (n == 0) {
        puts("(empty)\n");
        return;
    }
    for (int i = 0; i < n; i++) {
        puts(names[i]);
        puts("  ");
        putdec(file_size(names[i]));
        puts(" bytes\n");
    }
}

static void cmd_cat(const char *name)
{
    static char buf[MAX_FILE_SIZE];
    int n = ramfs_read(name, buf, MAX_FILE_SIZE);
    if (n < 0) {
        puts("cat: no such file: ");
        puts(name);
        puts("\n");
        return;
    }
    for (int i = 0; i < n; i++) putc(buf[i]);
}

static void cmd_info(const char *name)
{
    int sz = file_size(name);
    if (sz < 0) {
        puts("info: no such file: "); puts(name); puts("\n");
        return;
    }
    puts(name);
    puts(": ");
    putdec(sz);
    puts(" bytes\n");
}

static void cmd_echo(char **args, int argc)
{
    /* usage: echo <filename> <text...> */
    if (argc < 2) {
        puts("usage: echo <name> <words...>\n");
        return;
    }
    char text[LINE_MAX];
    text[0] = '\0';
    for (int i = 2; i < argc; i++) {
        if (i > 2) strcat(text, " ");
        strcat(text, args[i]);
    }
    strcat(text, "\n");
    if (ramfs_write(args[1], text, strlen(text)) < 0) {
        puts("echo: write failed (disk full?)\n");
    } else {
        puts("wrote "); puts(args[1]); puts("\n");
    }
}

static void cmd_rm(const char *name)
{
    if (ramfs_delete(name) < 0) {
        puts("rm: no such file: "); puts(name); puts("\n");
    } else {
        puts("deleted "); puts(name); puts("\n");
    }
}

static void cmd_mem(void)
{
    puts("kernel text : 0x80000000, data/bss : 0x90000000\n");
    puts("kernel stack top          : "); puthex((uintptr_t)&__stack_top, 16); puts("\n");
    puts("RAM disk                 : "); putdec(DISK_SECTORS * SECTOR_SIZE); puts(" bytes at "); puthex((uintptr_t)ramfs_disk_base(), 16); puts("\n");
    puts("RAM disk usage           : "); putdec(ramfs_used_bytes()); puts(" bytes\n");
}

static void cmd_run(char **args, int argc)
{
    if (argc < 2) {
        puts("usage: run <file.elf>\n");
        return;
    }
    elf_load_and_run(args[1]);
}

static void execute(char *input)
{
    /* strip trailing spaces */
    int n = strlen(input);
    while (n > 0 && input[n - 1] == ' ') input[--n] = '\0';
    if (n == 0) return;

    char args[512];
    args[0] = '\0';
    int argc = split_args(args, sizeof(args), input);
    if (argc == 0) return;

    /* argv pointers */
    char *argv[16];
    int ai = 0;
    char *p = args;
    while (ai < argc && *p) {
        argv[ai++] = p;
        p += strlen(p) + 1;
    }

    if (strcmp(argv[0], "help") == 0)   cmd_help();
    else if (strcmp(argv[0], "ls") == 0)   cmd_ls();
    else if (strcmp(argv[0], "cat") == 0) {
        if (argc < 2) puts("usage: cat <file>\n");
        else cmd_cat(argv[1]);
    }
    else if (strcmp(argv[0], "info") == 0) {
        if (argc < 2) puts("usage: info <file>\n");
        else cmd_info(argv[1]);
    }
    else if (strcmp(argv[0], "echo") == 0) cmd_echo(argv, argc);
    else if (strcmp(argv[0], "rm") == 0) {
        if (argc < 2) puts("usage: rm <file>\n");
        else cmd_rm(argv[1]);
    }
    else if (strcmp(argv[0], "run") == 0)  cmd_run(argv, argc);
    else if (strcmp(argv[0], "mem") == 0)  cmd_mem();
    else if (strcmp(argv[0], "clear") == 0) clear_screen();
    else if (strcmp(argv[0], "reboot") == 0) {
        puts("QEMU virt has no reset device; spinning. (quit qemu with Ctrl-A x)\n");
        while (1) __asm__ volatile("wfi");
    }
    else if (strcmp(argv[0], "basic") == 0) {
        if (argc >= 2) basic_run_file(argv[1]);
        else basic_interactive();
    }
    else {
        puts("unknown command: "); puts(argv[0]);
        puts(" (type 'help')\n");
    }
}

void shell_run_line(char *input) { execute(input); }

void shell_loop(void)
{
    for (;;) {
        puts("mini> ");
        read_line();
        execute(line);
    }
}