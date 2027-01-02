#ifndef NEXUS_VKBD_H
#define NEXUS_VKBD_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum NexusVkbdTheme {
    NEXUS_VKBD_A500 = 0,
    NEXUS_VKBD_A1200 = 1,
    NEXUS_VKBD_WB13 = 2,
    NEXUS_VKBD_CDTV = 3,
    NEXUS_VKBD_THEME_COUNT = 4
};

void nexus_vkbd_init(void);
void nexus_vkbd_set_theme(int theme);
void nexus_vkbd_set_lang(int lang);
void nexus_vkbd_set_mod_hold(int hold);
int nexus_vkbd_get_mod_hold(void);
void nexus_vkbd_toggle(void);
void nexus_vkbd_set_visible(int vis);
int nexus_vkbd_is_visible(void);
int nexus_vkbd_is_top(void);
void nexus_vkbd_update(uint32_t newly_pressed, uint32_t held, int touch_down, int tx, int ty, uint32_t now_ms);
void nexus_vkbd_update_multi(uint32_t newly_pressed, uint32_t held, int touch_count, const int *tx, const int *ty, uint32_t now_ms);
void nexus_vkbd_draw(void *pgf_font, uint32_t now_ms);
void nexus_vkbd_release_all(void);

#ifdef __cplusplus
}
#endif

#endif
