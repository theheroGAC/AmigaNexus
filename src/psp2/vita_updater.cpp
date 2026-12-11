#include "vita_updater.h"

#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/net/net.h>
#include <psp2/net/netctl.h>
#include <psp2/sysmodule.h>

#include <malloc.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

static pthread_mutex_t s_net_mutex = PTHREAD_MUTEX_INITIALIZER;
static int s_net_ready = 0;
static void *s_net_pool = NULL;

int vita_net_ensure_init(void)
{
	pthread_mutex_lock(&s_net_mutex);
	if (s_net_ready) {
		pthread_mutex_unlock(&s_net_mutex);
		return 0;
	}

	sceSysmoduleLoadModule(SCE_SYSMODULE_NET);
	sceSysmoduleLoadModule(SCE_SYSMODULE_HTTP);
	sceSysmoduleLoadModule(SCE_SYSMODULE_SSL);

	if (!s_net_pool) {
		s_net_pool = memalign(64, 0x100000);
		if (!s_net_pool)
			s_net_pool = malloc(0x100000);
	}
	if (!s_net_pool) {
		pthread_mutex_unlock(&s_net_mutex);
		return -1;
	}

	SceNetInitParam param;
	memset(&param, 0, sizeof(param));
	param.memory = s_net_pool;
	param.size = 0x100000;
	param.flags = 0;

	int nr = sceNetInit(&param);
	if (nr < 0) {
		int probe = 0;
		if (sceNetCtlInetGetState(&probe) < 0) {
			sceNetCtlInit();
			if (sceNetCtlInetGetState(&probe) < 0) {
				pthread_mutex_unlock(&s_net_mutex);
				return -1;
			}
		}
		s_net_ready = 1;
		pthread_mutex_unlock(&s_net_mutex);
		return 0;
	}

	int cr = sceNetCtlInit();
	if (cr < 0) {
		int probe = 0;
		if (sceNetCtlInetGetState(&probe) < 0) {
			pthread_mutex_unlock(&s_net_mutex);
			return -1;
		}
	}

	s_net_ready = 1;
	pthread_mutex_unlock(&s_net_mutex);
	return 0;
}

int vita_net_is_connected(void)
{
	if (vita_net_ensure_init() < 0)
		return 0;
	int state = 0;
	if (sceNetCtlInetGetState(&state) < 0)
		return 0;
	return state == SCE_NETCTL_STATE_CONNECTED;
}

void vita_updater_boot_start(void) {}
int vita_updater_poll(void) { return 0; }
int vita_updater_check_now(void) { return VITA_UPD_UP_TO_DATE; }
int vita_updater_get_status(void) { return VITA_UPD_UP_TO_DATE; }
int vita_updater_has_update(void) { return 0; }
const char *vita_updater_current_version(void) { return UAE4ALL_VITA_VERSION; }
const char *vita_updater_latest_version(void) { return UAE4ALL_VITA_VERSION; }
const char *vita_updater_tag_name(void) { return "v" UAE4ALL_VITA_VERSION; }
const char *vita_updater_release_notes(void) { return ""; }
const char *vita_updater_download_url(void) { return ""; }
const char *vita_updater_last_error(void) { return ""; }
int vita_updater_was_seen(const char *ver) { (void)ver; return 1; }
void vita_updater_mark_seen(const char *ver) { (void)ver; }
int vita_updater_download_vpk(char *out_path, int out_path_size, char *err_msg, int err_msg_size)
{
	if (out_path && out_path_size > 0) out_path[0] = '\0';
	if (err_msg && err_msg_size > 0) err_msg[0] = '\0';
	return 0;
}
