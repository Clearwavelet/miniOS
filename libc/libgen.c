/* POSIX basename/dirname for miniOS libc. */
#include <libgen.h>
#include <string.h>

char *basename(char *path)
{
    char *p;
    if (!path || !*path)
        return path;
    p = path + strlen(path);
    while (p > path && p[-1] == '/')
        *--p = 0;
    if (p == path)
        return path;               /* all slashes -> whole thing */
    while (p > path && p[-1] != '/')
        p--;
    return p;
}

char *dirname(char *path)
{
    char *p, *q;
    if (!path || !*path)
        return path;
    p = path + strlen(path);
    while (p > path && p[-1] == '/')
        *--p = 0;
    if (p == path)
        return path;
    while (p > path && p[-1] != '/')
        p--;
    if (p == path) {
        *path = 0;
        return path;              /* no slash: empty dir name */
    }
    q = p;
    while (q > path && q[-1] == '/')
        *--q = 0;
    if (q == path) {
        *path = 0;
        return path;              /* leading slash: "/" */
    }
    *q = 0;
    return path;
}