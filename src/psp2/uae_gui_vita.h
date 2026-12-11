#ifndef UAE_GUI_VITA_H
#define UAE_GUI_VITA_H

#ifdef __PSP2__

#include <psp2/types.h>
#include <psp2/ctrl.h>
#include <psp2/touch.h>
#include <psp2/power.h>
#include <psp2/rtc.h>
#include "vita2d_fbo/includes/vita2d.h"

#ifdef __cplusplus
extern "C" {
#endif

#define VITA_SCREEN_W 960
#define VITA_SCREEN_H 544

#define VITA_LIST_X      10.0f
#define VITA_LIST_Y      10.0f
#define VITA_LIST_W      364.0f
#define VITA_LIST_H      524.0f
#define VITA_LIST_PAD_X  18.0f
#define VITA_LIST_PAD_Y  20.0f
#define VITA_LIST_ROW_H  24.0f
#define VITA_LIST_ROW_GAP 1.0f
#define VITA_LIST_ROWS   20
#define VITA_LIST_ITEM_W 346.0f

#define VITA_PREVIEW_X   384.0f
#define VITA_PREVIEW_Y   16.0f
#define VITA_PREVIEW_W   452.0f
#define VITA_PREVIEW_H   296.0f

#define VITA_SIDE_X      844.0f
#define VITA_SIDE_Y      16.0f
#define VITA_SIDE_W      102.0f
#define VITA_SIDE_H      290.0f

#define VITA_INFO_X      386.0f
#define VITA_INFO_Y      340.0f
#define VITA_INFO_W      556.0f
#define VITA_INFO_H      190.0f

#ifndef RGBA8
#define RGBA8(r,g,b,a) ((((a)&0xFF)<<24) | (((b)&0xFF)<<16) | (((g)&0xFF)<<8) | (((r)&0xFF)<<0))
#endif

#define VITA_COLOR_BG            RGBA8(2, 4, 10, 255)
#define VITA_COLOR_HEADER        RGBA8(6, 13, 26, 255)
#define VITA_COLOR_FOOTER        RGBA8(5, 11, 22, 255)
#define VITA_COLOR_CARD          RGBA8(8, 16, 30, 240)
#define VITA_COLOR_CARD_FOCUSED  RGBA8(14, 34, 62, 255)
#define VITA_COLOR_CARD_BORDER   RGBA8(28, 128, 184, 255)
#define VITA_COLOR_FOCUS_BORDER  RGBA8(40, 196, 255, 255)
#define VITA_COLOR_ACTIVE_PILL   RGBA8(40, 196, 255, 255)
#define VITA_COLOR_CYAN          RGBA8(40, 196, 255, 255)
#define VITA_COLOR_CYAN_BRIGHT   RGBA8(110, 232, 255, 255)
#define VITA_COLOR_CYAN_DIM      RGBA8(20, 88, 132, 255)
#define VITA_COLOR_AMIGA_RED     RGBA8(239, 68, 68, 255)
#define VITA_COLOR_AMIGA_BLUE    RGBA8(40, 196, 255, 255)
#define VITA_COLOR_AMIGA_ORANGE  RGBA8(245, 158, 11, 255)
#define VITA_COLOR_AMIGA_GREEN   RGBA8(34, 197, 94, 255)
#define VITA_COLOR_TEXT_WHITE    RGBA8(226, 239, 255, 255)
#define VITA_COLOR_TEXT_FOLDER   RGBA8(120, 214, 255, 255)
#define VITA_COLOR_TEXT_DARK     RGBA8(4, 10, 22, 255)
#define VITA_COLOR_TEXT_MUTED    RGBA8(136, 170, 206, 255)
#define VITA_COLOR_TEXT_DIM      RGBA8(82, 112, 146, 255)
#define VITA_COLOR_ACCENT_GOLD   RGBA8(250, 204, 21, 255)
#define VITA_COLOR_SUCCESS       RGBA8(16, 185, 129, 255)
#define VITA_COLOR_DANGER        RGBA8(239, 68, 68, 255)
#define VITA_COLOR_OVERLAY_BG    RGBA8(3, 6, 14, 232)

typedef enum {
    VITA_SCREEN_LIBRARY = 0,
    VITA_SCREEN_SYSTEM_HUB,
    VITA_SCREEN_PRESETS,
    VITA_SCREEN_FLOPPY,
    VITA_SCREEN_HARD_DISK,
    VITA_SCREEN_HDF_MANAGER,
    VITA_SCREEN_HDF_CREATE,
    VITA_SCREEN_WHDLOAD,
    VITA_SCREEN_CD32,
    VITA_SCREEN_HARDWARE,
    VITA_SCREEN_DISPLAY,
    VITA_SCREEN_CONTROLS,
    VITA_SCREEN_CUSTOM_REMAP,
    VITA_SCREEN_SAVESTATES,
    VITA_SCREEN_SYSTEM_TOOLS,
    VITA_SCREEN_FTP,
    VITA_SCREEN_COUNT
} VitaMenuScreen;

typedef struct {
    SceCtrlData pad;
    SceCtrlData prev_pad;
    unsigned int pressed;
    unsigned int released;
    unsigned int held;
    int hold_frames[4];
    int touch_x;
    int touch_y;
    int touch_active;
    int touch_tap;
    int touch_hold_frames;
} VitaInputState;

typedef struct {
    int battery_percent;
    bool is_charging;
    char time_str[16];
    char date_str[32];
} VitaSystemInfo;

int  vita_set_kickstart(int index, int load_rom);
int  vita_kickstart_available(int index);
int  vita_apply_media_preset(int media_type);
int  vita_kickstart_ready(void);
int  vita_prepare_floppy_media(int fresh_start);
int  vita_confirm_eject_for_hard_disk_launch(void);
int  vita_confirm_eject_for_floppy_launch(void);
int  vita_gui_init(void);
void vita_gui_shutdown(void);
void vita_gui_shutdown_final(void);
void vita_gui_prepare_exit(void);
void vita_gui_update_input(VitaInputState *input);
void vita_gui_update_system_info(VitaSystemInfo *sysinfo);
void vita_gui_save_as_started(void);

void vita_draw_vision_frame(const char *section_label);
void vita_draw_vision_row(int row_slot, const char *label, const char *tag, bool selected, bool is_folder, bool is_fav);
void vita_draw_vision_scrollbar(int selected_item, int total_items, int visible_items);
void vita_draw_vision_info_line(float y, const char *key, const char *val, unsigned int val_color);
void vita_draw_vision_side_panel(const VitaSystemInfo *sysinfo, const char *badge_top, const char *badge_mid, const char *quick_label, const char *seed_str, bool highlight_matrix);

void vita_draw_rounded_rect(float x, float y, float w, float h, float r, unsigned int color);
void vita_draw_rounded_rect_outline(float x, float y, float w, float h, float r, float thickness, unsigned int color);
void vita_draw_card(float x, float y, float w, float h, bool focused, bool active);
void vita_draw_card_custom(float x, float y, float w, float h, unsigned int bg_col, unsigned int border_col);

typedef enum {
    VITA_BTN_CROSS = 0,
    VITA_BTN_CIRCLE,
    VITA_BTN_SQUARE,
    VITA_BTN_TRIANGLE,
    VITA_BTN_L,
    VITA_BTN_R,
    VITA_BTN_START,
    VITA_BTN_SELECT,
    VITA_BTN_DPAD,
    VITA_BTN_ANALOG
} VitaButtonGlyph;

void vita_draw_text(float x, float y, unsigned int color, float scale, const char *text);
void vita_draw_textf(float x, float y, unsigned int color, float scale, const char *fmt, ...);
void vita_draw_text_centered(float cx, float y, unsigned int color, float scale, const char *text);
void vita_draw_text_right(float rx, float y, unsigned int color, float scale, const char *text);
void vita_draw_text_wrapped(float x, float y, float max_w, unsigned int color, float scale, const char *text);
void vita_truncate_text(const char *in_text, float max_w, float scale, char *out_buf, size_t out_size);
int  vita_get_text_width(float scale, const char *text);
int  vita_get_text_height(float scale);

void vita_draw_button_glyph(float x, float y, VitaButtonGlyph glyph);
void vita_draw_hint_item(float x, float y, VitaButtonGlyph glyph, const char *label);
float vita_hint_item_end_x(float x, VitaButtonGlyph glyph, const char *label);
void vita_draw_badge(float x, float y, const char *label, unsigned int bg_col, unsigned int text_col);
void vita_draw_boing_ball_icon(float cx, float cy, float radius, float rot_angle);
void vita_draw_led(float x, float y, const char *label, bool state, unsigned int led_col);
void vita_draw_button_item(float x, float y, float w, float h, const char *title, const char *subtitle, const char *badge, bool focused, bool active);
void vita_draw_button_item_custom(float x, float y, float w, float h, const char *title, const char *subtitle, const char *badge, unsigned int badge_col, bool focused, bool active);
void vita_draw_selector_item(float x, float y, float w, float h, const char *title, const char *current_value, bool focused);
int vita_list_visible_rows(float start_y, float item_h, float gap);
void vita_draw_list_page_indicator(int selected_item, int total_items, int visible_items);
void vita_draw_switch_item(float x, float y, float w, float h, const char *title, bool enabled, bool focused);
void vita_draw_slider_item(float x, float y, float w, float h, const char *title, int val, int min, int max, const char *suffix, bool focused);

void vita_show_message_box(const char *title, const char *message, const char *btn_label);
int  vita_show_kickstart_missing_box(const char *subtitle, const char *required_hint, int highlight_model);
void vita_show_about_box(void);
bool vita_show_confirm_box(const char *title, const char *message, const char *yes_label, const char *no_label);
int  vita_show_choice3_box(const char *title, const char *message, const char *b1_label, const char *b2_label, const char *b3_label);
int  vita_show_choice4_box(const char *title, const char *message, const char *b1_label, const char *b2_label, const char *b3_label, const char *b4_label);
void vita_gui_draw_progress(const char *title, const char *subtitle, float fraction, const char *item_name);
void vita_gui_show_launch_loading(const char *game_name);
void vita_gui_show_boot_splash(const char *stage, float progress);
int  vita_start_action(void);
int  vita_start_action_restart(void);
void vita_set_launch_media(int media);
void vita_mark_config_preserved(void);
void vita_reset_config_preserved(void);
int  vita_is_config_preserved(void);

const char *vita_get_custom_action_name(int action_id);
int  vita_cycle_custom_action(int current_id, int direction);
const char *vita_cd32_source_name(int src);
int  vita_cd32_cycle_source(int cur, int dir);

void vita_gui_set_screen(VitaMenuScreen screen);
VitaMenuScreen vita_gui_get_screen(void);
void vita_render_active_screen(VitaInputState *input, const VitaSystemInfo *sysinfo, int *selected_item);

int  vita_gui_run_browser(char *out_path, const char *start_dir, int disk_drive_idx);
void vita_invalidate_cover_cache(void);
void vita_invalidate_kickstart_cache(void);

int  run_mainMenu_vita(void);
int  run_overlay_vita(void);

#ifdef __cplusplus
}
extern volatile int vita_cover_shot_request;
void vita_apply_cpu_clock(void);
void vita_remap_apply_for_active_game(void);
int  vita_remap_browse_and_load(void);
void vita_remap_get_active_name(char *out, size_t out_size);
void vita_record_active_recent(void);
#endif

#endif
#endif
