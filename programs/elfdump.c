#include <stdio.h>
#include <string.h>
static unsigned rd32(const unsigned char *p){ return p[0]|(p[1]<<8)|(p[2]<<16)|((unsigned)p[3]<<24); }
static unsigned long rd64(const unsigned char *p){ unsigned long v=0; for(int i=0;i<8;i++) v|=((unsigned long)p[i]<<8*i); return v; }
int main(void)
{
    FILE *f = fopen("test.o", "r");
    if (!f) { printf("open fail\n"); return 1; }
    unsigned char eh[64];
    if (fread(eh, 1, 64, f) != 64) { printf("ehdr short\n"); return 1; }
    printf("magic=%x %c%c%c type=%u machine=%u shoff=%lx shentsize=%u shnum=%u shstrndx=%u\n",
           eh[0], eh[1], eh[2], eh[3], rd32(eh+16)&0xffff, rd32(eh+18)&0xffff,
           rd64(eh+40), rd32(eh+58)&0xffff, rd32(eh+60)&0xffff, rd32(eh+62)&0xffff);
    unsigned long shoff = rd64(eh+40);
    unsigned shnum = rd32(eh+60)&0xffff;
    for (unsigned k = 0; k < shnum; k++) {
        unsigned char sh[64];
        if (fseek(f, shoff + (unsigned long)k*64, SEEK_SET) != 0) { printf("seek %u fail\n", k); return 1; }
        if (fread(sh, 1, 64, f) != 64) { printf("shdr %u short\n", k); return 1; }
        printf("sh %u name=%u type=%u flags=%lx addr=%lx off=%lx size=%lx link=%u align=%lx entsize=%lx\n",
               k, rd32(sh), rd32(sh+4), rd64(sh+8), rd64(sh+16), rd64(sh+24), rd64(sh+32),
               rd32(sh+40), rd64(sh+48), rd64(sh+56));
    }
    /* dump symtab (sh 7) */
    if (fseek(f, 0xe0, SEEK_SET) != 0) { printf("symtab seek fail\n"); return 1; }
    for (unsigned k = 0; k < 8; k++) {
        unsigned char s[24];
        if (fread(s, 1, 24, f) != 24) { printf("sym %u short\n", k); return 1; }
        printf("sym %u name=%u info=%x other=%x shndx=%u value=%lx size=%lx\n",
               k, rd32(s), s[4], s[5], rd32(s+6)&0xffff, rd64(s+8), rd64(s+16));
    }
    fclose(f);
    return 0;
}
