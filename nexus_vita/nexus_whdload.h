#ifndef NEXUS_WHDLOAD_H
#define NEXUS_WHDLOAD_H

#include "nexus_library.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*NexusProgressCb)(const char *stage, int done_kb, int total_kb, int pct, void *user);

int nexus_whdload_has_sys(void);
int nexus_whdload_has_skick(void);
int nexus_whdload_has_openkick(void);
int nexus_whdload_download_sys(NexusProgressCb cb, volatile int *cancel_flag, void *user);
int nexus_whdload_download_skick(NexusProgressCb cb, volatile int *cancel_flag, void *user);
int nexus_whdload_download_openkick(NexusProgressCb cb, volatile int *cancel_flag, void *user);
int nexus_whdload_download_all(NexusProgressCb cb, volatile int *cancel_flag, void *user);

int nexus_whdload_prepare_game(NexusLaunchContext *ctx, NexusProgressCb cb, volatile int *cancel_flag, void *user);
int nexus_whdload_extract_archive(const char *archive_path, const char *dest_dir, NexusProgressCb cb, volatile int *cancel_flag, void *user);

int nexus_cover_download(NexusGameEntry *g, char *out_msg, size_t out_msg_sz);
void nexus_whdload_sync_legacy(void);

#ifdef __cplusplus
}
#endif

#endif
