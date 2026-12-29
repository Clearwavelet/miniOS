#include <stdio.h>
int main(void)
{
    FILE *f = fopen("test.o", "r");
    if (!f) { printf("open fail\n"); return 1; }
    unsigned char b[64];
    int r1 = fread(b, 1, 64, f);
    printf("first fread=%d magic=%x %c%c%c\n", r1, b[0], b[1], b[2], b[3]);
    int s = fseek(f, 0, SEEK_SET);
    printf("fseek(0)=%d\n", s);
    int r2 = fread(b, 1, 64, f);
    printf("second fread=%d magic=%x %c%c%c\n", r2, b[0], b[1], b[2], b[3]);
    int s2 = fseek(f, 664, SEEK_SET);
    printf("fseek(664)=%d\n", s2);
    int r3 = fread(b, 1, 8, f);
    printf("at664 fread=%d bytes=%x %x %x %x\n", r3, b[0], b[1], b[2], b[3]);
    fclose(f);
    return 0;
}
