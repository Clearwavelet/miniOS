#include <stdio.h>
int main(void)
{
    FILE *f = fopen("t.txt", "w");
    if (!f) { printf("fopen failed\n"); return 1; }
    fprintf(f, "\t.globl %s\n", "main");
    fprintf(f, "\t.type %s, @function\n", "main");
    fprintf(f, "%s:\n", "main");
    fprintf(f, "\taddi sp,sp,%d\n", -32);
    fprintf(f, "\tli a5,%d\n", 42);
    fprintf(f, "\tli a5,%ld\n", (long)12345);
    fprintf(f, "\t%s %s\n", "mv", "a0,a5");
    fputs("\tfputs line\n", f);
    fclose(f);
    printf("done\n");
    return 0;
}
