/*
 * hello.c - sample user program: printf via the miniOS libc.
 */
#include <stdio.h>

int main(void)
{
    puts("Hello from a user program! (loaded from the RAM filesystem)");
    printf("hello via libc printf: %d%% done\n", 100);
    return 0;
}