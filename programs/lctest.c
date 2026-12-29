/*
 * lctest.c - libc smoke test: FILE layer, fopen/fgets/fwrite, dirs.
 */
#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include <unistd.h>

int main(void)
{
    FILE *f = fopen("lctest.txt", "w");
    if (!f) { puts("lctest: fopen(w) failed"); return 1; }
    fputs("line one\n", f);
    fwrite("line two\n", 1, 9, f);
    fprintf(f, "num %d\n", 42);
    fclose(f);

    f = fopen("lctest.txt", "r");
    if (!f) { puts("lctest: fopen(r) failed"); return 1; }
    char buf[64];
    int lines = 0;
    while (fgets(buf, sizeof(buf), f)) { lines++; printf("[%d] %s", lines, buf); }
    fclose(f);
    printf("read %d lines\n", lines);

    DIR *d = opendir(".");
    int n = 0;
    struct dirent *e;
    while ((e = readdir(d))) n++;
    closedir(d);
    printf("dir entries: %d\n", n);

    unlink("lctest.txt");
    return 0;
}