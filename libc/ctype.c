#include <ctype.h>

int __istype(int c, unsigned long mask)
{
    return (__ctype_table(c) & mask) != 0;
}

unsigned char __maskrune(char c, unsigned long mask)
{
    return (unsigned char)(__ctype_table(c) & mask);
}
