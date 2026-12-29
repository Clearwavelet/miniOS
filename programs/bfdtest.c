#include <stdio.h>
static unsigned rd32(const unsigned char *p){ return p[0]|(p[1]<<8)|(p[2]<<16)|((unsigned)p[3]<<24); }
static unsigned long rd64(const unsigned char *p){ unsigned long v=0; for(int i=0;i<8;i++) v|=((unsigned long)p[i]<<8*i); return v; }
int main(void)
{
    FILE *f = fopen("test.o", "r");
    if (!f) { printf("open fail\n"); return 1; }
    unsigned char eh[64];
    printf("hdr fread=%d magic=%x %c%c%c\n", fread(eh, 1, 64, f), eh[0], eh[1], eh[2], eh[3]);
    unsigned long shoff = rd64(eh+40);
    unsigned shnum = rd32(eh+60)&0xffff;
    printf("shoff=%lx shnum=%u\n", shoff, shnum);
    printf("seek shoff=%d\n", fseek(f, (long)shoff, SEEK_SET));
    for (unsigned k = 0; k < shnum; k++) {
        unsigned char sh[64];
        int r = fread(sh, 1, 64, f);
        printf("sh %u fread=%d name=%u type=%u off=%lx size=%lx link=%u entsize=%lx\n",
               k, r, rd32(sh), rd32(sh+4), rd64(sh+24), rd64(sh+32), rd32(sh+40), rd64(sh+56));
    }
    /* sequential: attributes at 105 (74 bytes), then symtab 224 (240) */
    unsigned char attr[74];
    printf("seek 105=%d\n", fseek(f, 105, SEEK_SET));
    printf("attr fread=%d first=%x %x\n", fread(attr, 1, 74, f), attr[0], attr[1]);
    printf("pos after attr (ftell)=%ld\n", ftell(f));
    unsigned char sym[240];
    printf("sym fread=%d\n", fread(sym, 1, 240, f));
    for (unsigned k = 0; k < 10; k++) {
        unsigned char *s = sym + k*24;
        printf("sym %u name=%u info=%x shndx=%u value=%lx size=%lx\n",
               k, rd32(s), s[4], rd32(s+6)&0xffff, rd64(s+8), rd64(s+16));
    }
    fclose(f);
    return 0;
}
