#include "nexus_ftp.h"
#include "nexus_lang.h"

extern "C" {
#include <ftpvita.h>
}
#include <psp2/net/netctl.h>
#include <stdio.h>
#include <string.h>

extern "C" int nexus_net_ensure_init(void);

static int g_ftp_running = 0;
static char g_ftp_ip[64] = {0};
static unsigned short g_ftp_port = 1337;
static char g_ftp_status[160] = {0};

static void ftp_info_cb(const char *msg)
{
    if (msg && msg[0]) {
        snprintf(g_ftp_status, sizeof(g_ftp_status), "%s", msg);
    }
}

int nexus_ftp_start(void)
{
    if (g_ftp_running)
        return 1;
    nexus_net_ensure_init();
    int state = 0;
    if (sceNetCtlInetGetState(&state) < 0 || state != SCE_NETCTL_STATE_CONNECTED) {
        snprintf(g_ftp_status, sizeof(g_ftp_status), "%s", nexus_tr(STR_FTP_NOWIFI));
        return 0;
    }
    ftpvita_set_file_buf_size(512 * 1024);
    ftpvita_set_info_log_cb(ftp_info_cb);
    if (ftpvita_init(g_ftp_ip, &g_ftp_port) < 0) {
        snprintf(g_ftp_status, sizeof(g_ftp_status), "%s", nexus_tr(STR_FTP_NOWIFI));
        return 0;
    }
    ftpvita_add_device("ux0:");
    ftpvita_add_device("uma0:");
    g_ftp_running = 1;
    snprintf(g_ftp_status, sizeof(g_ftp_status), "ftp://%s:%u", g_ftp_ip, (unsigned)g_ftp_port);
    return 1;
}

void nexus_ftp_stop(void)
{
    if (!g_ftp_running)
        return;
    ftpvita_fini();
    g_ftp_running = 0;
    g_ftp_ip[0] = '\0';
    snprintf(g_ftp_status, sizeof(g_ftp_status), "%s", nexus_tr(STR_FTP_STOPPED));
}

int nexus_ftp_is_running(void)
{
    return g_ftp_running;
}

const char *nexus_ftp_ip(void)
{
    return g_ftp_ip;
}

unsigned short nexus_ftp_port(void)
{
    return g_ftp_port;
}

const char *nexus_ftp_status(void)
{
    return g_ftp_status;
}
