#include <stdio.h>
int main(void)
{
    FILE *f = fopen("seek3.bin", "w");
    if (!f) { printf("open fail\n"); return 1; }
    unsigned char b[512];
    for (int i = 0; i < 512; i++) b[i] = (unsigned char)(i & 0xff);
    fwrite(b, 1, 512, f);
    int s = fseek(f, 600, SEEK_SET);
    printf("fseek(600)=%d\n", s);
    unsigned char v[64];
    for (int i = 0; i < 64; i++) v[i] = (unsigned char)(0x80 + i);
    fwrite(v, 1, 64, f);
    fclose(f);
    FILE *g = fopen("seek3.bin", "r");
    if (!g) { printf("reopen fail\n"); return 1; }
    unsigned char r[664];
    int n = fread(r, 1, 664, g);
    printf("read=%d\n", n);
    printf("0..15: "); for (int i = 0; i < 16; i++) printf("%02x ", r[i]); printf("\n");
    printf("600..663: "); for (int i = 600; i < 664; i++) printf("%02x ", r[i]); printf("\n");
    printf("512..519: "); for (int i = 512; i < 520; i++) printf("%02x ", r[i]); printf("\n");
    fclose(g);
    return 0;
}
