/*
 * fmttest.c - printf engine probe: raw write, puts and each conversion.
 */
#include <stdio.h>
#include <unistd.h>

int main(void)
{
    char s[] = "raw write ok\n";
    write(1, s, 13);

    puts("puts of a format string: %d %% done");   /* control: string content */

    printf("1 plain: abc\n");
    printf("2 int  : %d %d\n", 42, -7);
    printf("3 long : %ld %ld\n", 479001600L, -3L);
    printf("4 str  : [%s] [%s]\n", "aa", "bb");
    printf("5 pct  : 100%% done\n");
    printf("6 char : %c\n", 'Q');
    printf("7 hex  : %x %X %o\n", 255, 255, 8);
    printf("8 width: [%5d][%-5d][%05d]\n", 42, 42, 42);
    printf("9 loop : ");
    for (long i = 0; i <= 4; i++) printf("%ld!=", i);
    printf("\n");
    return 0;
}
