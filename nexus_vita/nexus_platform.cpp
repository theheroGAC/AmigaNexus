#include "nexus_compat.h"

#include <psp2/kernel/processmgr.h>
#include <psp2/sysmodule.h>
#include <psp2/net/net.h>
#include <psp2/net/netctl.h>
#include <stdlib.h>

extern bool vita_net_start(void);

static int g_http_ready = 0;

extern "C" {

void nexus_delay_ms(uint32_t ms)
{
    sceKernelDelayThread(ms * 1000u);
}

uint32_t nexus_get_ticks_ms(void)
{
    return (uint32_t)(sceKernelGetProcessTimeWide() / 1000ull);
}

uint32_t nexus_get_time_us(void)
{
    return (uint32_t)(sceKernelGetProcessTimeWide() & 0xFFFFFFFFull);
}

int nexus_net_ensure_init(void)
{
    if (!vita_net_start())
        return 0;
    if (!g_http_ready) {
        if (sceSysmoduleIsLoaded(SCE_SYSMODULE_HTTPS) != SCE_SYSMODULE_LOADED)
            sceSysmoduleLoadModule(SCE_SYSMODULE_HTTPS);
        g_http_ready = 1;
    }
    return 1;
}

}
