#ifndef NEXUS_UI_H
#define NEXUS_UI_H

#include <stdint.h>
#include "nexus_library.h"

#ifdef __cplusplus
extern "C" {
#endif

enum NexusPsBtn {
    NEXUS_PS_CROSS = 0,
    NEXUS_PS_CIRCLE,
    NEXUS_PS_SQUARE,
    NEXUS_PS_TRIANGLE,
    NEXUS_PS_L,
    NEXUS_PS_R,
    NEXUS_PS_SELECT,
    NEXUS_PS_START,
    NEXUS_PS_DPAD
};

enum NexusUiAction {
    NEXUS_ACT_NONE = 0,
    NEXUS_ACT_LAUNCH_GAME,
    NEXUS_ACT_QUIT_LIVEAREA
};

enum NexusPauseAction {
    NEXUS_PAUSE_NONE = 0,
    NEXUS_PAUSE_RESUME,
    NEXUS_PAUSE_SAVE_SLOT,
    NEXUS_PAUSE_LOAD_SLOT,
    NEXUS_PAUSE_SWAP_DF0,
    NEXUS_PAUSE_SWAP_DF1,
    NEXUS_PAUSE_SWAP_DF2,
    NEXUS_PAUSE_SWAP_DF3,
    NEXUS_PAUSE_CAPTURE_COVER,
    NEXUS_PAUSE_VKBD,
    NEXUS_PAUSE_RESET,
    NEXUS_PAUSE_EXIT_MENU,
    NEXUS_PAUSE_QUIT_VITA
};

typedef struct {
    int btn_type;
    const char *label;
    float gap_after;
} NexusPsHintItem;

float nexus_draw_ps_btn(void *pgf_font, float x, float y, int btn_type, float scale);
float nexus_draw_ps_hint(void *pgf_font, float x, float y, int btn_type, const char *label, uint32_t text_col, float text_scale);
float nexus_draw_ps_hint_row(void *pgf_font, float x, float max_x, float y, uint32_t text_col, float text_scale, const NexusPsHintItem *items, int count);
void nexus_draw_boing_ball_3d(void *tex_ptr, float cx, float cy, float radius, float rot_x, float rot_y);

void nexus_ui_set_font(void *pgf_font);
void nexus_ui_apply_font_settings(void);
void nexus_font_draw(void *pgf_font, int x, int y, uint32_t color, float scale, const char *text);
void nexus_font_draw_fitted(void *pgf_font, int x, int y, float max_w, int align, uint32_t color, float scale, const char *text);
int nexus_font_width(void *pgf_font, float scale, const char *text);
void nexus_ui_init(void *pgf_font);
void nexus_ui_shutdown(void);
void nexus_ui_reset_state(void);
int nexus_ui_run_frame(uint32_t newly_pressed, uint32_t held, int lx, int ly, int touch_down, int touch_click, int tx, int ty, uint32_t now_ms, int *out_game_idx);
void nexus_ui_draw(uint32_t now_ms);
void nexus_ui_toast(const char *msg, uint32_t duration_ms);

void nexus_ui_pause_open(const NexusLaunchContext *ctx);
void nexus_ui_pause_set_drives(const char *df0_path, const char *df1_path);
void nexus_ui_pause_set_drives4(const char *df0_path, const char *df1_path, const char *df2_path, const char *df3_path);
int nexus_ui_pause_update(uint32_t newly_pressed, uint32_t held, int touch_click, int tx, int ty, int *out_slot, const char **out_disk_path, int *out_turbo);
void nexus_ui_pause_draw(const NexusLaunchContext *ctx, int turbo_on, uint32_t now_ms);
void nexus_ui_pause_set_status(const char *msg);
int nexus_ui_slot_exists(const NexusLaunchContext *ctx, int slot);
void nexus_ui_draw_exit_overlay(const char *msg);

#ifdef __cplusplus
}
#endif

#endif
