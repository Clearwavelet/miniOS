#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
int main(void){
    printf("initial: ");
    for (char **e = environ; e && *e; e++) printf("[%s] ", *e);
    printf("\n");
    putenv("LIBRARY_PATH=../lib");
    printf("after putenv LIBRARY_PATH: ");
    for (char **e = environ; e && *e; e++) printf("[%s] ", *e);
    printf("\n");
    putenv("PATH=.:/:/bin");
    printf("after putenv PATH: ");
    for (char **e = environ; e && *e; e++) printf("[%s] ", *e);
    printf("\n");
    setenv("FOO", "bar", 1);
    printf("after setenv FOO: ");
    for (char **e = environ; e && *e; e++) printf("[%s] ", *e);
    printf("\n");
    char *p = getenv("PATH");
    printf("getenv PATH=%s\n", p ? p : "(null)");
    char *b = malloc(100);
    if (b) { strcpy(b, "heap-ok"); printf("malloc after: %s\n", b); }
    return 0;
}
