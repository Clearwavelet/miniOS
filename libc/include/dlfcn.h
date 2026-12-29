#ifndef _DLFCN_H
#define _DLFCN_H
#ifdef __cplusplus
extern "C" {
#endif
typedef void *Dl_info;
void *dlopen(const char *, int);
void *dlsym(void *, const char *);
int dlclose(void *);
char *dlerror(void);
#define RTLD_LAZY 1
#define RTLD_NOW 2
#ifdef __cplusplus
}
#endif
#endif
