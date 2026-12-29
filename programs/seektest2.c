#include <stdio.h>
int main(void)
{
    FILE *f = fopen("seek2.bin", "w");
    if (!f) { printf("open fail\n"); return 1; }
    unsigned char b[64];
    for (int i = 0; i < 64; i++) b[i] = (unsigned char)i;
    fwrite(b, 1, 64, f);
    int s = fseek(f, 16, SEEK_SET);
    printf("fseek(16)=%d\n", s);
    unsigned char v[8] = {0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff, 0x11, 0x22};
    fwrite(v, 1, 8, f);
    fclose(f);
    FILE *g = fopen("seek2.bin", "r");
    if (!g) { printf("reopen fail\n"); return 1; }
    unsigned char r[64];
    int n = fread(r, 1, 64, g);
    printf("read=%d bytes 0..31: ", n);
    for (int i = 0; i < 32; i++) printf("%02x ", r[i]);
    printf("\nbytes 16..23: ");
    for (int i = 16; i < 24; i++) printf("%02x ", r[i]);
    printf("\n");
    fclose(g);
    return 0;
}
