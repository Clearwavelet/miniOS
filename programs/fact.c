/*
 * fact.c - sample user program: factorials with libc printf + qsort.
 */
#include <stdio.h>
#include <stdlib.h>

static long fact(long n)
{
    return n <= 1 ? 1 : n * fact(n - 1);
}

int cmp(const void *a, const void *b)
{
    long x = *(const long *)a, y = *(const long *)b;
    return (x > y) - (x < y);
}

int main(void)
{
    long v[8];
    puts("Factorials:");
    for (long i = 0; i <= 12; i++)
        printf("%ld! = %ld\n", i, fact(i));

    /* exercise malloc + qsort */
    v[0] = 5; v[1] = 2; v[2] = 9; v[3] = 1;
    long *p = malloc(4 * sizeof(long));
    for (int i = 0; i < 4; i++) p[i] = v[i];
    qsort(p, 4, sizeof(long), cmp);
    printf("sorted: %ld %ld %ld %ld\n", p[0], p[1], p[2], p[3]);
    free(p);
    return 0;
}