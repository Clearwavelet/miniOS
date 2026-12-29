#include <dlfcn.h>

static const char *err_msg = "miniOS: dynamic loading not supported";

void *dlopen(const char *filename, int flags)
{
    (void)filename; (void)flags;
    return 0;
}

void *dlsym(void *handle, const char *symbol)
{
    (void)handle; (void)symbol;
    return 0;
}

int dlclose(void *handle)
{
    (void)handle;
    return -1;
}

char *dlerror(void)
{
    return (char *)err_msg;
}
