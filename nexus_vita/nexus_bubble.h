#ifndef NEXUS_BUBBLE_H
#define NEXUS_BUBBLE_H

#include <stddef.h>
#include <stdint.h>
#include "nexus_library.h"

#ifdef __cplusplus
extern "C" {
#endif

#define NEXUS_BUBBLES_DIR "ux0:data/amiganexus/bubbles"
#define NEXUS_BUBBLE_PKG_TMP "ux0:data/amiganexus/tmp_pkg"

enum NexusBubbleIconMode {
    NEXUS_BICON_AUTO = 0,
    NEXUS_BICON_COVER_FILL = 1,
    NEXUS_BICON_BOING = 2,
    NEXUS_BICON_CUSTOM = 3,
    NEXUS_BICON_COUNT = 4
};

enum NexusBubbleBgMode {
    NEXUS_BBG_NEXUS = 0,
    NEXUS_BBG_COVER_DARK = 1,
    NEXUS_BBG_BOING_BLUE = 2,
    NEXUS_BBG_CUSTOM = 3,
    NEXUS_BBG_COUNT = 4
};

typedef struct NexusBubbleStyle {
    char title[128];
    int icon_mode;
    int bg_mode;
    int show_badge;
    char custom_icon[NEXUS_MAX_PATH];
    char custom_bg[NEXUS_MAX_PATH];
} NexusBubbleStyle;

typedef void (*NexusBubbleProgressCb)(const char *stage, int pct, void *user);

int nexus_bubble_supported(const NexusGameEntry *g);
void nexus_bubble_get_titleid(const NexusGameEntry *g, char *out_tid, size_t out_sz);
int nexus_bubble_is_installed(const NexusGameEntry *g, char *out_tid, size_t out_sz);
void nexus_bubble_style_load(const NexusGameEntry *g, NexusBubbleStyle *out_style);
int nexus_bubble_render_preview_rgba(const NexusGameEntry *g, const NexusBubbleStyle *style, uint8_t *out_rgba, int *out_from_cover);
int nexus_bubble_create(NexusGameEntry *g, const NexusBubbleStyle *style, NexusBubbleProgressCb cb, void *user, char *out_tid, size_t out_tid_sz, char *out_err, size_t out_err_sz);
int nexus_bubble_delete(const NexusGameEntry *g, char *out_err, size_t out_err_sz);
int nexus_bubble_resolve_direct(NexusLaunchContext *out_ctx);
int nexus_bubble_resolve_launch(const char *app_param, NexusLaunchContext *out_ctx);
void nexus_set_skip_bubble(void);
int nexus_take_skip_bubble(void);

#ifdef __cplusplus
}
#endif

#endif
