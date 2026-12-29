#include <stdio.h>
#include <string.h>
int main(void){
    FILE *f = fopen("lib/gcc/riscv64-elf/15.2.0/libc.a", "r");
    if (!f) { printf("open fail\n"); return 1; }
    char m[16];
    size_t r = fread(m, 1, 8, f);
    printf("first fread=%zu magic=%c%c%c%c\n", r, m[0], m[1], m[2], m[3]);
    int s = fseek(f, 0, SEEK_SET);
    printf("fseek=%d ftell=%ld\n", s, ftell(f));
    r = fread(m, 1, 8, f);
    printf("second fread=%zu magic=%c%c%c%c\n", r, m[0], m[1], m[2], m[3]);
    char h[60];
    r = fread(h, 1, 60, f);
    printf("hdr fread=%zu name=%.*s\n", r, 16, h);
    fclose(f);
    return 0;
}
