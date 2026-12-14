#ifndef UAE_GUI_SWITCH_H
#define UAE_GUI_SWITCH_H

#ifdef __SWITCH__

#include <switch.h>
#include <SDL.h>
#include <SDL_image.h>
#include <SDL_ttf.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SWITCH_SCREEN_W 960
#define SWITCH_SCREEN_H 544
#define SWITCH_FOOTER_H 42.0f
#define SWITCH_LIST_START_Y 60.0f
#define SWITCH_LIST_ITEM_H 46.0f
#define SWITCH_LIST_ITEM_GAP 6.0f
#define SWITCH_LIST_BOTTOM_Y ((float)SWITCH_SCREEN_H - SWITCH_FOOTER_H - 4.0f)

#define SWITCH_VISION_LIST_X      10.0f
#define SWITCH_VISION_LIST_Y      10.0f
#define SWITCH_VISION_LIST_W      364.0f
#define SWITCH_VISION_LIST_H      524.0f
#define SWITCH_VISION_LIST_PAD_X  18.0f
#define SWITCH_VISION_LIST_PAD_Y  20.0f
#define SWITCH_VISION_ROW_H       24.0f
#define SWITCH_VISION_ROW_GAP     1.0f
#define SWITCH_VISION_ROWS        20
#define SWITCH_VISION_ITEM_W      346.0f

#define SWITCH_PREVIEW_X   384.0f
#define SWITCH_PREVIEW_Y   16.0f
#define SWITCH_PREVIEW_W   452.0f
#define SWITCH_PREVIEW_H   296.0f

#define SWITCH_SIDE_X      844.0f
#define SWITCH_SIDE_Y      16.0f
#define SWITCH_SIDE_W      102.0f
#define SWITCH_SIDE_H      290.0f

#define SWITCH_INFO_X      386.0f
#define SWITCH_INFO_Y      340.0f
#define SWITCH_INFO_W      556.0f
#define SWITCH_INFO_H      190.0f

#ifndef RGBA8
#define RGBA8(r,g,b,a) ((((a)&0xFF)<<24) | (((b)&0xFF)<<16) | (((g)&0xFF)<<8) | (((r)&0xFF)<<0))
#endif

#define SWITCH_COLOR_BG            RGBA8(2, 4, 10, 255)
#define SWITCH_COLOR_HEADER        RGBA8(6, 13, 26, 255)
#define SWITCH_COLOR_FOOTER        RGBA8(5, 11, 22, 255)
#define SWITCH_COLOR_CARD          RGBA8(8, 16, 30, 240)
#define SWITCH_COLOR_CARD_FOCUSED  RGBA8(14, 34, 62, 255)
#define SWITCH_COLOR_CARD_BORDER   RGBA8(28, 128, 184, 255)
#define SWITCH_COLOR_FOCUS_BORDER  RGBA8(40, 196, 255, 255)
#define SWITCH_COLOR_ACTIVE_PILL   RGBA8(40, 196, 255, 255)
#define SWITCH_COLOR_CYAN          RGBA8(40, 196, 255, 255)
#define SWITCH_COLOR_CYAN_BRIGHT   RGBA8(110, 232, 255, 255)
#define SWITCH_COLOR_CYAN_DIM      RGBA8(20, 88, 132, 255)
#define SWITCH_COLOR_AMIGA_RED     RGBA8(239, 68, 68, 255)
#define SWITCH_COLOR_AMIGA_BLUE    RGBA8(40, 196, 255, 255)
#define SWITCH_COLOR_AMIGA_ORANGE  RGBA8(245, 158, 11, 255)
#define SWITCH_COLOR_AMIGA_GREEN   RGBA8(34, 197, 94, 255)
#define SWITCH_COLOR_TEXT_WHITE    RGBA8(226, 239, 255, 255)
#define SWITCH_COLOR_TEXT_FOLDER   RGBA8(120, 214, 255, 255)
#define SWITCH_COLOR_TEXT_DARK     RGBA8(4, 10, 22, 255)
#define SWITCH_COLOR_TEXT_MUTED    RGBA8(136, 170, 206, 255)
#define SWITCH_COLOR_TEXT_DIM      RGBA8(82, 112, 146, 255)
#define SWITCH_COLOR_ACCENT_GOLD   RGBA8(250, 204, 21, 255)
#define SWITCH_COLOR_SUCCESS       RGBA8(16, 185, 129, 255)
#define SWITCH_COLOR_DANGER        RGBA8(239, 68, 68, 255)
#define SWITCH_COLOR_OVERLAY_BG    RGBA8(3, 6, 14, 232)

typedef enum {
    SWITCH_TAB_LIBRARY = 0,
    SWITCH_TAB_FLOPPY,
    SWITCH_TAB_HARD_DISK,
    SWITCH_TAB_WHDLOAD,
    SWITCH_TAB_PRESETS,
    SWITCH_TAB_HARDWARE,
    SWITCH_TAB_DISPLAY,
    SWITCH_TAB_CONTROLS,
    SWITCH_TAB_SAVESTATES,
    SWITCH_TAB_SYSTEM,
    SWITCH_TAB_COUNT
} SwitchGuiTab;

typedef enum {
    SWITCH_SCREEN_LIBRARY = 0,
    SWITCH_SCREEN_SYSTEM_HUB,
    SWITCH_SCREEN_MEDIA,
    SWITCH_SCREEN_ADVANCED,
    SWITCH_SCREEN_PRESETS,
    SWITCH_SCREEN_FLOPPY,
    SWITCH_SCREEN_HARD_DISK,
    SWITCH_SCREEN_HDF_MANAGER,
    SWITCH_SCREEN_HDF_CREATE,
    SWITCH_SCREEN_WHDLOAD,
    SWITCH_SCREEN_CD32,
    SWITCH_SCREEN_HARDWARE,
    SWITCH_SCREEN_DISPLAY,
    SWITCH_SCREEN_CONTROLS,
    SWITCH_SCREEN_CUSTOM_REMAP,
    SWITCH_SCREEN_SAVESTATES,
    SWITCH_SCREEN_SYSTEM,
    SWITCH_SCREEN_FTP,
    SWITCH_SCREEN_COUNT
} SwitchMenuScreen;

#define SWITCH_BTN_A        (1 << 0)
#define SWITCH_BTN_B        (1 << 1)
#define SWITCH_BTN_X        (1 << 2)
#define SWITCH_BTN_Y        (1 << 3)
#define SWITCH_BTN_L        (1 << 4)
#define SWITCH_BTN_R        (1 << 5)
#define SWITCH_BTN_ZL       (1 << 6)
#define SWITCH_BTN_ZR       (1 << 7)
#define SWITCH_BTN_PLUS     (1 << 8)
#define SWITCH_BTN_MINUS    (1 << 9)
#define SWITCH_BTN_UP       (1 << 10)
#define SWITCH_BTN_DOWN     (1 << 11)
#define SWITCH_BTN_LEFT     (1 << 12)
#define SWITCH_BTN_RIGHT    (1 << 13)

typedef struct {
    unsigned int buttons;
    int lx;
    int ly;
    int rx;
    int ry;
} SwitchPadData;

typedef struct {
    SwitchPadData pad;
    SwitchPadData prev_pad;
    unsigned int pressed;
    unsigned int released;
    unsigned int held;
    int touch_x;
    int touch_y;
    int touch_active;
    int touch_tap;
    int touch_hold_frames;
} SwitchInputState;

typedef struct {
    int battery_percent;
    bool is_charging;
    char time_str[16];
    char date_str[32];
} SwitchSystemInfo;

int  switch_set_kickstart(int index, int load_rom);
int  switch_select_kickstart_with_fallback(int preferred);
int  switch_kickstart_available(int index);
void switch_sync_hardware_for_kickstart(int ks_idx);
int  switch_kickstart_compatible(const char *path, int index);
const char *switch_shader_label(int s);
int  switch_shader_cycle(int s, int dir);
void switch_invalidate_cover_cache(void);
void switch_invalidate_kickstart_cache(void);
int  switch_kickstart_ready(void);
int  switch_confirm_eject_for_hard_disk_launch(void);
int  switch_gui_init(void);
void switch_gui_shutdown(void);
void switch_gui_shutdown_final(void);
void switch_gui_prepare_exit(void);
void switch_gui_update_input(SwitchInputState *input);
void switch_gui_update_system_info(SwitchSystemInfo *sysinfo);
void switch_gui_save_as_started(void);

void switch_gui_set_screen(SwitchMenuScreen screen);
SwitchMenuScreen switch_gui_get_screen(void);
void switch_draw_vision_frame(const char *section_label);
void switch_draw_vision_row(int row_slot, const char *label, const char *tag, bool selected, bool is_folder, bool is_fav);
void switch_draw_vision_scrollbar(int selected_item, int total_items, int visible_items);
void switch_draw_vision_info_line(float y, const char *key, const char *val, unsigned int val_color);
void switch_draw_vision_side_panel(const SwitchSystemInfo *sysinfo, const char *badge_top, const char *badge_mid, const char *quick_label, const char *seed_str, bool highlight_matrix);
void switch_draw_preview_panel_box(const char *header_label);
void switch_draw_sub_header(const char *screen_title, const SwitchSystemInfo *sysinfo);
void switch_draw_sub_footer(SwitchMenuScreen scr);

void switch_draw_rounded_rect(float x, float y, float w, float h, float r, unsigned int color);
void switch_draw_rounded_rect_outline(float x, float y, float w, float h, float r, float thickness, unsigned int color);
void switch_draw_card(float x, float y, float w, float h, bool focused, bool active);
void switch_draw_card_custom(float x, float y, float w, float h, unsigned int bg_col, unsigned int border_col);
void switch_draw_header(const char *title, SwitchGuiTab current_tab, const SwitchSystemInfo *sysinfo);
void switch_draw_footer(const char *left_hint, const char *right_hint);
void switch_draw_tab_bar(SwitchGuiTab current_tab, float y);

typedef enum {
    SWITCH_GLYPH_A = 0,
    SWITCH_GLYPH_B,
    SWITCH_GLYPH_X,
    SWITCH_GLYPH_Y,
    SWITCH_GLYPH_L,
    SWITCH_GLYPH_R,
    SWITCH_GLYPH_ZL,
    SWITCH_GLYPH_ZR,
    SWITCH_GLYPH_PLUS,
    SWITCH_GLYPH_MINUS,
    SWITCH_GLYPH_DPAD,
    SWITCH_GLYPH_STICK
} SwitchButtonGlyph;

void switch_draw_text(float x, float y, unsigned int color, float scale, const char *text);
void switch_draw_textf(float x, float y, unsigned int color, float scale, const char *fmt, ...);
void switch_draw_text_centered(float cx, float y, unsigned int color, float scale, const char *text);
void switch_draw_text_right(float rx, float y, unsigned int color, float scale, const char *text);
void switch_draw_text_wrapped(float x, float y, float max_w, unsigned int color, float scale, const char *text);
void switch_truncate_text(const char *in_text, float max_w, float scale, char *out_buf, size_t out_size);
int  switch_get_text_width(float scale, const char *text);
int  switch_get_text_height(float scale);

void switch_draw_button_glyph(float x, float y, SwitchButtonGlyph glyph);
void switch_draw_hint_item(float x, float y, SwitchButtonGlyph glyph, const char *label);
float switch_hint_item_end_x(float x, SwitchButtonGlyph glyph, const char *label);
void switch_draw_info_hints_3(SwitchButtonGlyph b1, const char *l1, SwitchButtonGlyph b2, const char *l2, SwitchButtonGlyph b3, const char *l3);
void switch_draw_badge(float x, float y, const char *label, unsigned int bg_col, unsigned int text_col);
void switch_draw_boing_ball_icon(float cx, float cy, float radius, float rot_angle);
void switch_draw_led(float x, float y, const char *label, bool state, unsigned int led_col);
void switch_draw_button_item(float x, float y, float w, float h, const char *title, const char *subtitle, const char *badge, bool focused, bool active);
void switch_draw_button_item_custom(float x, float y, float w, float h, const char *title, const char *subtitle, const char *badge, unsigned int badge_col, bool focused, bool active);
void switch_draw_selector_item(float x, float y, float w, float h, const char *title, const char *current_value, bool focused);
int  switch_list_visible_rows(float start_y, float item_h, float gap);
void switch_draw_list_page_indicator(int selected_item, int total_items, int visible_items);
void switch_draw_switch_item(float x, float y, float w, float h, const char *title, bool enabled, bool focused);
void switch_draw_slider_item(float x, float y, float w, float h, const char *title, int val, int min, int max, const char *suffix, bool focused);

void switch_show_message_box(const char *title, const char *message, const char *btn_label);
int  switch_show_kickstart_missing_box(const char *subtitle, const char *required_hint, int highlight_model);
void switch_show_about_box(void);
bool switch_show_confirm_box(const char *title, const char *message, const char *yes_label, const char *no_label);
int  switch_show_choice3_box(const char *title, const char *message, const char *b1_label, const char *b2_label, const char *b3_label);
int  switch_show_choice4_box(const char *title, const char *message, const char *b1_label, const char *b2_label, const char *b3_label, const char *b4_label);
int  switch_show_disk_swap_dialog(const char *disk_title, int current_model);
int  switch_show_library_options_dialog(const char *current_folder);
void switch_gui_show_splash(void);
void switch_gui_show_boot_splash(const char *stage, float progress);
void switch_gui_show_launch_loading(const char *game_name);
void switch_gui_draw_splash_progress(float progress, const char *status_text, float ball_angle, float bounce);
void switch_gui_draw_progress(const char *title, const char *subtitle, float fraction, const char *item_name);
bool switch_gui_scan_skip_requested(void);
void switch_library_initial_load(void);
void switch_scan_poll_skip(void);

void switch_mark_config_preserved(void);
void switch_reset_config_preserved(void);
int  switch_is_config_preserved(void);
int  switch_start_action(void);

void switch_render_active_screen(SwitchInputState *input, const SwitchSystemInfo *sysinfo, int *selected_item);
void switch_view_library_vision(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo);
void switch_view_system_hub(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo);
void switch_view_library(SwitchInputState *input, int *selected_item);
void switch_library_mark_dirty(void);
void switch_view_floppy(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo);
void switch_view_hard_disk(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo);
void switch_view_hdf_manager(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo);
void switch_view_hdf_create(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo);
void switch_view_whdload(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo);
void switch_view_cd32(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo);
void switch_view_presets(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo);
void switch_view_hardware(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo);
void switch_view_display(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo);
void switch_view_controls(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo);
void switch_view_custom_remap(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo);
void switch_view_savestates(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo);
void switch_view_system(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo);
void switch_view_ftp(SwitchInputState *input, int *selected_item, const SwitchSystemInfo *sysinfo);
bool switch_view_has_active_modal(SwitchMenuScreen scr);

int  switch_gui_run_browser(char *out_path, const char *start_dir, int disk_drive_idx);

bool switch_gui_is_ftp_active(void);
void switch_gui_stop_ftp(void);
int  switch_ftp_start(void);
void switch_ftp_stop(void);
int  switch_ftp_is_running(void);
void switch_ftp_get_ip(char *buf, size_t sz);
int  switch_ftp_get_port(void);

int  run_mainMenu_switch(void);
int  run_overlay_switch(void);

extern volatile int vita_cover_shot_request;

#ifdef __cplusplus
}
#endif

#endif
#endif
