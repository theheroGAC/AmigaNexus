#ifndef NEXUS_COMPAT_DLFCN_H
#define NEXUS_COMPAT_DLFCN_H

#define RTLD_NOW 0

#ifdef __cplusplus
extern "C" {
#endif

void *dlopen(const char *path, int mode);
const char *dlerror(void);
void *dlsym(void *handle, const char *name);
int dlclose(void *handle);

#ifdef __cplusplus
}
#endif

#endif
