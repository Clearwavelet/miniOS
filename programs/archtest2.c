#include <stdio.h>
#include <string.h>
#include <stdlib.h>
int main(void){
    FILE *f = fopen("lib/gcc/riscv64-elf/15.2.0/libc.a", "rb");
    if (!f) { printf("open fail\n"); return 1; }
    char m[8];
    printf("magic fread=%zu [%c%c%c%c%c%c%c%c]\n", fread(m,1,8,f), m[0],m[1],m[2],m[3],m[4],m[5],m[6],m[7]);
    char h[60];
    printf("hdr fread=%zu name=[%.*s] size=[%.*s]\n", fread(h,1,60,f), 16, h, 10, h+48);
    int sz = atoi(h+48);
    printf("parsed size=%d\n", sz);
    char *buf = malloc(sz + 1);
    printf("symdef fread=%zu first4=%02x%02x%02x%02x\n", fread(buf,1,sz,f), (unsigned char)buf[0],(unsigned char)buf[1],(unsigned char)buf[2],(unsigned char)buf[3]);
    printf("ftell=%ld\n", ftell(f));
    fclose(f);
    return 0;
}
