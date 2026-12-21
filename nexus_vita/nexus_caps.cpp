#ifndef __cdecl
#define __cdecl
#endif
#include "CapsLibAll.h"
#include "dlfcn.h"
#include <string.h>

static int g_caps_handle = 1;
static const char *g_dl_err = NULL;

extern "C" void *dlopen(const char *path, int)
{
    if (path && (strstr(path, "capsimg") || strstr(path, "CAPSImg") || strstr(path, "capsimage"))) {
        g_dl_err = NULL;
        return &g_caps_handle;
    }
    g_dl_err = "not supported";
    return NULL;
}

extern "C" const char *dlerror(void)
{
    const char *e = g_dl_err;
    g_dl_err = NULL;
    return e;
}

extern "C" void *dlsym(void *handle, const char *name)
{
    if (handle != &g_caps_handle || !name) {
        g_dl_err = "symbol not found";
        return NULL;
    }
    g_dl_err = NULL;
    if (!strcmp(name, "CAPSInit")) return (void *)&CAPSInit;
    if (!strcmp(name, "CAPSAddImage")) return (void *)&CAPSAddImage;
    if (!strcmp(name, "CAPSLockImageMemory")) return (void *)&CAPSLockImageMemory;
    if (!strcmp(name, "CAPSUnlockImage")) return (void *)&CAPSUnlockImage;
    if (!strcmp(name, "CAPSLoadImage")) return (void *)&CAPSLoadImage;
    if (!strcmp(name, "CAPSGetImageInfo")) return (void *)&CAPSGetImageInfo;
    if (!strcmp(name, "CAPSLockTrack")) return (void *)&CAPSLockTrack;
    if (!strcmp(name, "CAPSUnlockTrack")) return (void *)&CAPSUnlockTrack;
    if (!strcmp(name, "CAPSUnlockAllTracks")) return (void *)&CAPSUnlockAllTracks;
    if (!strcmp(name, "CAPSGetVersionInfo")) return (void *)&CAPSGetVersionInfo;
    if (!strcmp(name, "CAPSGetInfo")) return (void *)&CAPSGetInfo;
    if (!strcmp(name, "CAPSSetRevolution")) return (void *)&CAPSSetRevolution;
    if (!strcmp(name, "CAPSGetImageTypeMemory")) return (void *)&CAPSGetImageTypeMemory;
    return NULL;
}

extern "C" int dlclose(void *)
{
    g_dl_err = NULL;
    return 0;
}
