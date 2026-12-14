#ifdef __SWITCH__

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>
#include <time.h>
#include <SDL.h>
#include <SDL_image.h>
#include <SDL_ttf.h>

#include "sysconfig.h"
#include "sysdeps.h"
#include "config.h"
#include "options.h"
#include "uae.h"
#include "sound.h"
#include "disk.h"
#include "memory-uae.h"
#include "custom.h"
#include "xwin.h"
#include "drawing.h"
#include "menu.h"
#include "menu_config.h"
#include "savestate.h"
#include "gui.h"
#include "cdrom.h"

#include "uae_gui_switch.h"
#include "cover_manager_switch.h"
#include "game_metadata_switch.h"
#include "switch_kbd.h"
#include "m3u_manager.h"
#include "sdl2_to_sdl1.h"
#include "auto_display.h"
#include <switch.h>


static void ttf_shutdown_cleanup(void);

extern int screenWidth;
extern int mainMenu_case;
extern int bReloadKickstart;
extern int oldkickstart;
extern int kickstart;
extern int emulating;
extern int inside_menu;
extern bool resetOnStartingApp;
extern char launchDir[300];
extern char currentDir[300];
extern char uae4all_image_file0[256];
extern char uae4all_image_file1[256];
extern char uae4all_image_file2[256];
extern char uae4all_image_file3[256];
extern char uae4all_hard_file0[256];
extern char uae4all_hard_file1[256];
extern char uae4all_hard_file2[256];
extern char uae4all_hard_file3[256];
extern char uae4all_hard_dir[256];
extern void setCpuSpeed(void);
extern int displaying_menu;
extern int kickstart_warning;
extern int mainMenu_autoCrop;
extern int mainMenu_displayAuto;
extern void switch_auto_unblock(void);
extern void switch_auto_guard_disarm(void);
extern void switch_reset_autocrop(void);
extern int mainMenu_singleJoycons;
extern void update_joycon_mode(void);
extern void update_display(void);
extern char romfile[256];
extern int uae4all_init_rom(const char *romfile);

extern int vkbd_mode;
extern int mainMenu_joyPort;
extern int mainMenu_customControls;
extern int mainMenu_custom_controlSet;
extern int mainMenu_shader;
extern int mainMenu_soundStereoSep;
extern int vita_turbo_toggle;
extern int switch_fast_forward;
extern int switch_turbo_toggle;
extern volatile int vita_screenshot_request;
extern void remap_custom_controls(void);

extern SDL_Surface *prSDLScreen;
static SDL_Surface *s_vision_bg_surf = NULL;
static SDL_Surface *s_highlight_bar_surf = NULL;
static SDL_Surface *s_rom_chip_surf = NULL;
static SDL_Surface *s_boing3d_surf = NULL;
static PadState s_switch_pad;
static bool s_pad_inited = false;
static bool s_touch_inited = false;
static bool s_psm_inited = false;

static void switch_gui_free_screen(void)
{
    if (prSDLScreen == NULL)
        return;
    SDL_FreeSurface(prSDLScreen);
    prSDLScreen = NULL;
}

static void switch_free_cached_surfaces(void)
{
    if (s_vision_bg_surf) { SDL_FreeSurface(s_vision_bg_surf); s_vision_bg_surf = NULL; }
    if (s_highlight_bar_surf) { SDL_FreeSurface(s_highlight_bar_surf); s_highlight_bar_surf = NULL; }
    if (s_rom_chip_surf) { SDL_FreeSurface(s_rom_chip_surf); s_rom_chip_surf = NULL; }
    if (s_boing3d_surf) { SDL_FreeSurface(s_boing3d_surf); s_boing3d_surf = NULL; }
}

static bool s_gui_initialized = false;
static float s_boing_angle = 0.0f;
static SwitchGuiTab s_active_tab = SWITCH_TAB_LIBRARY;
static int s_tab_selected_item[SWITCH_TAB_COUNT] = {0};
static SwitchMenuScreen s_active_screen = SWITCH_SCREEN_LIBRARY;
static int s_screen_selected[SWITCH_SCREEN_COUNT] = {0};
static int s_save_as_ime_active = 0;
static int s_save_as_ime_result = 0;
static char s_save_as_ime_name[100];
void switch_gui_save_as_started(void) { s_save_as_ime_active = 1; }
extern char *config_filename;
extern const char *config_save_as_name;
extern int buttonSelect[4];

void switch_gui_set_screen(SwitchMenuScreen screen)
{
    if (screen >= 0 && screen < SWITCH_SCREEN_COUNT)
        s_active_screen = screen;
}

SwitchMenuScreen switch_gui_get_screen(void)
{
    return s_active_screen;
}

static const unsigned char s_font_8x8[96][8] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    {0x18,0x3C,0x3C,0x18,0x18,0x00,0x18,0x00},
    {0x66,0x66,0x24,0x00,0x00,0x00,0x00,0x00},
    {0x6C,0x6C,0xFE,0x6C,0xFE,0x6C,0x6C,0x00},
    {0x18,0x7E,0x18,0x3C,0x66,0x3C,0x18,0x7E},
    {0x00,0xC6,0xCC,0x18,0x30,0x66,0xC6,0x00},
    {0x38,0x6C,0x38,0x76,0xDC,0xCC,0x76,0x00},
    {0x18,0x18,0x30,0x00,0x00,0x00,0x00,0x00},
    {0x0C,0x18,0x30,0x30,0x30,0x18,0x0C,0x00},
    {0x30,0x18,0x0C,0x0C,0x0C,0x18,0x30,0x00},
    {0x00,0x66,0x3C,0xFF,0x3C,0x66,0x00,0x00},
    {0x00,0x18,0x18,0x7E,0x18,0x18,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x30},
    {0x00,0x00,0x00,0x7E,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00},
    {0x06,0x0C,0x18,0x30,0x60,0xC0,0x80,0x00},
    {0x3C,0x66,0x6E,0x76,0x66,0x66,0x3C,0x00},
    {0x18,0x38,0x18,0x18,0x18,0x18,0x7E,0x00},
    {0x3C,0x66,0x06,0x0C,0x18,0x30,0x7E,0x00},
    {0x3C,0x66,0x06,0x1C,0x06,0x66,0x3C,0x00},
    {0x0C,0x1C,0x34,0x64,0x7E,0x0C,0x0C,0x00},
    {0x7E,0x60,0x7C,0x06,0x06,0x66,0x3C,0x00},
    {0x1C,0x30,0x60,0x7C,0x66,0x66,0x3C,0x00},
    {0x7E,0x06,0x0C,0x18,0x30,0x30,0x30,0x00},
    {0x3C,0x66,0x66,0x3C,0x66,0x66,0x3C,0x00},
    {0x3C,0x66,0x66,0x3E,0x06,0x0C,0x38,0x00},
    {0x00,0x18,0x18,0x00,0x18,0x18,0x00,0x00},
    {0x00,0x18,0x18,0x00,0x18,0x18,0x30,0x00},
    {0x0C,0x18,0x30,0x60,0x30,0x18,0x0C,0x00},
    {0x00,0x00,0x7E,0x00,0x7E,0x00,0x00,0x00},
    {0x30,0x18,0x0C,0x06,0x0C,0x18,0x30,0x00},
    {0x3C,0x66,0x06,0x0C,0x18,0x00,0x18,0x00},
    {0x3C,0x66,0x6E,0x6E,0x60,0x62,0x3C,0x00},
    {0x18,0x3C,0x66,0x66,0x7E,0x66,0x66,0x00},
    {0x7C,0x66,0x66,0x7C,0x66,0x66,0x7C,0x00},
    {0x3C,0x66,0x60,0x60,0x60,0x66,0x3C,0x00},
    {0x78,0x6C,0x66,0x66,0x66,0x6C,0x78,0x00},
    {0x7E,0x60,0x60,0x7C,0x60,0x60,0x7E,0x00},
    {0x7E,0x60,0x60,0x7C,0x60,0x60,0x60,0x00},
    {0x3C,0x66,0x60,0x6E,0x66,0x66,0x3C,0x00},
    {0x66,0x66,0x66,0x7E,0x66,0x66,0x66,0x00},
    {0x7E,0x18,0x18,0x18,0x18,0x18,0x7E,0x00},
    {0x06,0x06,0x06,0x06,0x06,0x66,0x3C,0x00},
    {0x66,0x6C,0x78,0x70,0x78,0x6C,0x66,0x00},
    {0x60,0x60,0x60,0x60,0x60,0x60,0x7E,0x00},
    {0x63,0x77,0x7F,0x6B,0x63,0x63,0x63,0x00},
    {0x66,0x76,0x7E,0x7E,0x6E,0x66,0x66,0x00},
    {0x3C,0x66,0x66,0x66,0x66,0x66,0x3C,0x00},
    {0x7C,0x66,0x66,0x7C,0x60,0x60,0x60,0x00},
    {0x3C,0x66,0x66,0x66,0x6E,0x3C,0x0E,0x00},
    {0x7C,0x66,0x66,0x7C,0x78,0x6C,0x66,0x00},
    {0x3C,0x66,0x60,0x3C,0x06,0x66,0x3C,0x00},
    {0x7E,0x18,0x18,0x18,0x18,0x18,0x18,0x00},
    {0x66,0x66,0x66,0x66,0x66,0x66,0x3C,0x00},
    {0x66,0x66,0x66,0x66,0x66,0x3C,0x18,0x00},
    {0x63,0x63,0x63,0x6B,0x7F,0x77,0x63,0x00},
    {0x66,0x66,0x3C,0x18,0x3C,0x66,0x66,0x00},
    {0x66,0x66,0x66,0x3C,0x18,0x18,0x18,0x00},
    {0x7E,0x06,0x0C,0x18,0x30,0x60,0x7E,0x00},
    {0x3C,0x30,0x30,0x30,0x30,0x30,0x3C,0x00},
    {0xC0,0x60,0x30,0x18,0x0C,0x06,0x02,0x00},
    {0x3C,0x0C,0x0C,0x0C,0x0C,0x0C,0x3C,0x00},
    {0x18,0x3C,0x66,0x00,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x00,0xFF,0x00},
    {0x30,0x18,0x0C,0x00,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x3C,0x06,0x3E,0x66,0x3E,0x00},
    {0x60,0x60,0x7C,0x66,0x66,0x66,0x7C,0x00},
    {0x00,0x00,0x3C,0x66,0x60,0x66,0x3C,0x00},
    {0x06,0x06,0x3E,0x66,0x66,0x66,0x3E,0x00},
    {0x00,0x00,0x3C,0x66,0x7E,0x60,0x3C,0x00},
    {0x1C,0x30,0x7C,0x30,0x30,0x30,0x30,0x00},
    {0x00,0x00,0x3E,0x66,0x66,0x3E,0x06,0x3C},
    {0x60,0x60,0x7C,0x66,0x66,0x66,0x66,0x00},
    {0x18,0x00,0x38,0x18,0x18,0x18,0x3C,0x00},
    {0x0C,0x00,0x1C,0x0C,0x0C,0x0C,0x6C,0x38},
    {0x60,0x60,0x66,0x6C,0x78,0x6C,0x66,0x00},
    {0x38,0x18,0x18,0x18,0x18,0x18,0x3C,0x00},
    {0x00,0x00,0x66,0x7F,0x7B,0x63,0x63,0x00},
    {0x00,0x00,0x7C,0x66,0x66,0x66,0x66,0x00},
    {0x00,0x00,0x3C,0x66,0x66,0x66,0x3C,0x00},
    {0x00,0x00,0x7C,0x66,0x66,0x7C,0x60,0x60},
    {0x00,0x00,0x3E,0x66,0x66,0x3E,0x06,0x06},
    {0x00,0x00,0x7C,0x66,0x60,0x60,0x60,0x00},
    {0x00,0x00,0x3E,0x60,0x3C,0x06,0x7C,0x00},
    {0x18,0x18,0x7E,0x18,0x18,0x18,0x0C,0x00},
    {0x00,0x00,0x66,0x66,0x66,0x66,0x3E,0x00},
    {0x00,0x00,0x66,0x66,0x66,0x3C,0x18,0x00},
    {0x00,0x00,0x63,0x6B,0x7F,0x77,0x36,0x00},
    {0x00,0x00,0x66,0x3C,0x18,0x3C,0x66,0x00},
    {0x00,0x00,0x66,0x66,0x66,0x3E,0x06,0x3C},
    {0x00,0x00,0x7E,0x0C,0x18,0x30,0x7E,0x00},
    {0x0E,0x18,0x18,0x70,0x18,0x18,0x0E,0x00},
    {0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x00},
    {0x70,0x18,0x18,0x0E,0x18,0x18,0x70,0x00},
    {0x76,0xDC,0x00,0x00,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}
};

static const unsigned char s_char_widths[96] = {
    4, 3, 5, 7, 7, 7, 7, 3, 4, 4, 6, 7, 3, 6, 3, 6,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 3, 3, 5, 7, 5, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 4, 6, 7, 6, 8, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 8, 7, 7, 7, 4, 6, 4, 5, 7,
    3, 6, 6, 6, 6, 6, 5, 6, 3, 4, 6, 3, 8, 6, 6, 6,
    6, 5, 6, 5, 6, 6, 8, 6, 6, 6, 4, 3, 4, 7, 0
};

static const char *s_tab_names[SWITCH_TAB_COUNT] = {
    "Library",
    "Floppy",
    "Hard Disk",
    "WHDLoad",
    "Presets",
    "Hardware",
    "Display",
    "Controls",
    "Savestate",
    "System"
};

int switch_gui_init(void)
{
    write_log("[SWITCH] switch_gui_init: entry\n");
    switch_auto_guard_disarm();
    if (!s_pad_inited) {
        padInitializeAny(&s_switch_pad);
        s_pad_inited = true;
    }
    if (!s_touch_inited) {
        hidInitializeTouchScreen();
        s_touch_inited = true;
    }
    if (s_gui_initialized && prSDLScreen != NULL && prSDLScreen->w == SWITCH_SCREEN_W && prSDLScreen->h == SWITCH_SCREEN_H)
        return 0;

    switch_gui_free_screen();
    write_log("[SWITCH] switch_gui_init: free_screen done\n");

    displaying_menu = 1;

    static bool s_img_inited = false;
    if (!s_img_inited) {
        IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
        s_img_inited = true;
    }

    prSDLScreen = SDL_SetVideoMode(SWITCH_SCREEN_W, SWITCH_SCREEN_H, 16, SDL_HWSURFACE | SDL_DOUBLEBUF);
    if (prSDLScreen == NULL) {
        prSDLScreen = SDL_SetVideoMode(SWITCH_SCREEN_W, SWITCH_SCREEN_H, 16, SDL_SWSURFACE | SDL_DOUBLEBUF);
    }
    if (prSDLScreen == NULL) {
        write_log("[SWITCH] switch_gui_init: SDL_SetVideoMode failed\n");
        return -1;
    }
    SDL_SetVideoModeScaling(0, 0, SWITCH_SCREEN_W, SWITCH_SCREEN_H);
    SDL_SetVideoModeBilinear(1);

    write_log("[SWITCH] switch_gui_init: menu screen ready (%dx%d)\n", prSDLScreen->w, prSDLScreen->h);
    s_gui_initialized = true;
    return 0;
}

void switch_gui_shutdown(void)
{
    switch_gui_stop_ftp();
    if (prSDLScreen) {
        SDL_FillRect(prSDLScreen, NULL, 0);
        SDL_Flip(prSDLScreen);
        SDL_FreeSurface(prSDLScreen);
        prSDLScreen = NULL;
    }
    s_gui_initialized = false;
    displaying_menu = 0;
}

void switch_gui_shutdown_final(void)
{
    switch_gui_stop_ftp();
    cover_mgr_unload();
    meta_db_unload();
    ttf_shutdown_cleanup();
    switch_free_cached_surfaces();
    if (s_psm_inited) {
        psmExit();
        s_psm_inited = false;
    }
    s_gui_initialized = false;
    switch_gui_free_screen();
    displaying_menu = 0;
}

bool switch_gui_scan_skip_requested(void)
{
    if (!s_pad_inited) {
        padInitializeAny(&s_switch_pad);
        s_pad_inited = true;
    }
    padUpdate(&s_switch_pad);
    u64 down = padGetButtons(&s_switch_pad);
    return (down & (HidNpadButton_A | HidNpadButton_B | HidNpadButton_Plus | HidNpadButton_Minus | HidNpadButton_Y)) != 0;
}

void switch_gui_prepare_exit(void)
{
    switch_gui_stop_ftp();
    if (prSDLScreen) {

        SDL_FreeSurface(prSDLScreen);
        prSDLScreen = NULL;
    }
    s_gui_initialized = false;
    displaying_menu = 0;
}

void switch_gui_update_input(SwitchInputState *input)
{
    if (!input) return;
    input->prev_pad = input->pad;
    input->pad.buttons = 0;

    if (!s_pad_inited) {
        padInitializeAny(&s_switch_pad);
        s_pad_inited = true;
    }
    padUpdate(&s_switch_pad);

    u64 kHeld = padGetButtons(&s_switch_pad);

    if (kHeld & HidNpadButton_Up) input->pad.buttons |= SWITCH_BTN_UP;
    if (kHeld & HidNpadButton_Down) input->pad.buttons |= SWITCH_BTN_DOWN;
    if (kHeld & HidNpadButton_Left) input->pad.buttons |= SWITCH_BTN_LEFT;
    if (kHeld & HidNpadButton_Right) input->pad.buttons |= SWITCH_BTN_RIGHT;

    HidAnalogStickState stick = padGetStickPos(&s_switch_pad, 0);
    if (stick.y > 16000) input->pad.buttons |= SWITCH_BTN_UP;
    if (stick.y < -16000) input->pad.buttons |= SWITCH_BTN_DOWN;
    if (stick.x < -16000) input->pad.buttons |= SWITCH_BTN_LEFT;
    if (stick.x > 16000) input->pad.buttons |= SWITCH_BTN_RIGHT;

    if (kHeld & HidNpadButton_A) input->pad.buttons |= SWITCH_BTN_A;
    if (kHeld & HidNpadButton_B) input->pad.buttons |= SWITCH_BTN_B;
    if (kHeld & HidNpadButton_X) input->pad.buttons |= SWITCH_BTN_X;
    if (kHeld & HidNpadButton_Y) input->pad.buttons |= SWITCH_BTN_Y;

    if (kHeld & HidNpadButton_L) input->pad.buttons |= SWITCH_BTN_L;
    if (kHeld & HidNpadButton_R) input->pad.buttons |= SWITCH_BTN_R;
    if (kHeld & HidNpadButton_ZL) input->pad.buttons |= SWITCH_BTN_ZL;
    if (kHeld & HidNpadButton_ZR) input->pad.buttons |= SWITCH_BTN_ZR;
    if (kHeld & HidNpadButton_Plus) input->pad.buttons |= SWITCH_BTN_PLUS;
    if (kHeld & HidNpadButton_Minus) input->pad.buttons |= SWITCH_BTN_MINUS;

    input->pressed  = input->pad.buttons & ~input->prev_pad.buttons;
    input->released = ~input->pad.buttons & input->prev_pad.buttons;
    input->held     = input->pad.buttons;

    if (!s_touch_inited) {
        hidInitializeTouchScreen();
        s_touch_inited = true;
    }
    HidTouchScreenState touchState;
    memset(&touchState, 0, sizeof(touchState));
    if (hidGetTouchScreenStates(&touchState, 1) > 0 && touchState.count > 0) {
        input->touch_x = (touchState.touches[0].x * SWITCH_SCREEN_W) / 1280;
        input->touch_y = (touchState.touches[0].y * SWITCH_SCREEN_H) / 720;
        input->touch_active = 1;
        input->touch_hold_frames++;
        input->touch_tap = (input->touch_hold_frames == 1) ? 1 : 0;
    } else {
        input->touch_active = 0;
        input->touch_hold_frames = 0;
        input->touch_tap = 0;
    }
}

void switch_gui_update_system_info(SwitchSystemInfo *sysinfo)
{
    static int s_sys_throttle = 0;
    static SwitchSystemInfo s_cached_sysinfo;
    static bool s_sysinfo_init = false;

    if (s_sysinfo_init && (++s_sys_throttle % 60) != 0) {
        *sysinfo = s_cached_sysinfo;
        return;
    }

    time_t t = time(NULL);
    struct tm *tm_info = localtime(&t);
    if (tm_info) {
        snprintf(sysinfo->time_str, sizeof(sysinfo->time_str), "%02d:%02d", tm_info->tm_hour, tm_info->tm_min);
        snprintf(sysinfo->date_str, sizeof(sysinfo->date_str), "%02d/%02d/%04d", tm_info->tm_mday, tm_info->tm_mon + 1, tm_info->tm_year + 1900);
    }

    u32 battery_pct = 100;
    bool charging = false;
    if (!s_psm_inited && R_SUCCEEDED(psmInitialize()))
        s_psm_inited = true;
    if (s_psm_inited) {
        psmGetBatteryChargePercentage(&battery_pct);
        PsmChargerType ctype = PsmChargerType_Unconnected;
        psmGetChargerType(&ctype);
        charging = (ctype != PsmChargerType_Unconnected);
    }
    sysinfo->is_charging = charging;
    sysinfo->battery_percent = (int)battery_pct;
    s_cached_sysinfo = *sysinfo;
    s_sysinfo_init = true;
}

static inline Uint32 to_sdl_color(unsigned int col)
{
    if (!prSDLScreen || !prSDLScreen->format)
        return 0;
    Uint8 r = (col >> 0) & 0xFF;
    Uint8 g = (col >> 8) & 0xFF;
    Uint8 b = (col >> 16) & 0xFF;
    return SDL_MapRGB(prSDLScreen->format, r, g, b);
}

#define TTF_PX_MIN 10
#define TTF_PX_MAX 36
#define TTF_FONT_SLOTS 12
#define TTF_CACHE_MAX 640

typedef struct {
    char text[192];
    int px;
    Uint32 col;
    SDL_Surface *surface;
} TtfStringCache;

static char s_ttf_path[256] = "";
static TTF_Font *s_ttf_fonts[TTF_FONT_SLOTS] = {0};
static int s_ttf_font_px[TTF_FONT_SLOTS] = {0};
static TtfStringCache s_ttf_cache[TTF_CACHE_MAX] = {{0}};
static int s_ttf_cache_next = 0;
static int s_ttf_ready = 0;
static int s_ttf_checked = 0;
static unsigned short s_ttf_adv[TTF_PX_MAX - TTF_PX_MIN + 1][128];
static unsigned char s_ttf_adv_valid[TTF_PX_MAX - TTF_PX_MIN + 1][128];

static void ttf_string_cache_clear(void)
{
    for (int i = 0; i < TTF_CACHE_MAX; i++) {
        if (s_ttf_cache[i].surface) {
            SDL_FreeSurface(s_ttf_cache[i].surface);
            s_ttf_cache[i].surface = NULL;
        }
    }
    s_ttf_cache_next = 0;
    memset(s_ttf_adv_valid, 0, sizeof(s_ttf_adv_valid));
}

static void ttf_shutdown_cleanup(void)
{
    for (int i = 0; i < TTF_FONT_SLOTS; i++) {
        if (s_ttf_fonts[i]) {
            TTF_CloseFont(s_ttf_fonts[i]);
            s_ttf_fonts[i] = NULL;
            s_ttf_font_px[i] = 0;
        }
    }
    ttf_string_cache_clear();
    s_ttf_checked = 0;
    s_ttf_ready = 0;
}

static int ttf_ensure_loaded(void)
{
    if (s_ttf_checked)
        return s_ttf_ready;
    s_ttf_checked = 1;

    if (TTF_Init() < 0) {
        write_log("[SWITCH] TTF_Init failed: %s\n", TTF_GetError());
        return 0;
    }

    const char *paths[3];
    paths[0] = "./data/font.ttf";
    paths[1] = "./font.ttf";
    paths[2] = "romfs:/data/font.ttf";
    for (int i = 0; i < 3; i++) {
        TTF_Font *probe = TTF_OpenFont(paths[i], 16);
        if (probe) {
            TTF_CloseFont(probe);
            strncpy(s_ttf_path, paths[i], sizeof(s_ttf_path) - 1);
            s_ttf_path[sizeof(s_ttf_path) - 1] = '\0';
            s_ttf_ready = 1;
            write_log("[SWITCH] TrueType font: %s\n", s_ttf_path);
            return 1;
        }
    }
    write_log("[SWITCH] No TTF font found; using built-in 8x8 font\n");
    return 0;
}

static TTF_Font *ttf_font_for_px(int px)
{
    for (int i = 0; i < TTF_FONT_SLOTS; i++) {
        if (s_ttf_font_px[i] == px && s_ttf_fonts[i])
            return s_ttf_fonts[i];
    }
    int slot = 0;
    for (int i = 0; i < TTF_FONT_SLOTS; i++) {
        if (!s_ttf_fonts[i]) { slot = i; break; }
    }
    if (s_ttf_fonts[slot]) {
        TTF_CloseFont(s_ttf_fonts[slot]);
        s_ttf_fonts[slot] = NULL;
        s_ttf_font_px[slot] = 0;
        ttf_string_cache_clear();
    }
    s_ttf_fonts[slot] = TTF_OpenFont(s_ttf_path, px);
    if (s_ttf_fonts[slot])
        s_ttf_font_px[slot] = px;
    return s_ttf_fonts[slot];
}

static int ttf_advance_char(TTF_Font *font, int px, unsigned char c)
{
    if (c >= 128)
        return (c >= 32 && c <= 126) ? s_char_widths[c - 32] : 6;
    int ri = px - TTF_PX_MIN;
    if (ri < 0 || ri > TTF_PX_MAX - TTF_PX_MIN)
        return 0;
    if (!s_ttf_adv_valid[ri][c]) {
        int minx, maxx, miny, maxy, adv;
        s_ttf_adv_valid[ri][c] = 1;
        if (TTF_GlyphMetrics(font, (Uint16)c, &minx, &maxx, &miny, &maxy, &adv) == 0 && adv > 0)
            s_ttf_adv[ri][c] = (unsigned short)adv;
    }
    return s_ttf_adv[ri][c];
}

static int ttf_px_for_scale(float scale)
{
    int raw = (int)(scale * 18.0f + 0.5f);
    if (raw <= 13) return 13;
    if (raw <= 16) return 16;
    if (raw <= 19) return 19;
    return 21;
}

static SDL_Surface *ttf_render_line(int px, Uint32 col, const char *line, int *out_width)
{
    size_t len = strlen(line);
    if (len == 0 || len >= sizeof(s_ttf_cache[0].text))
        return NULL;

    for (int i = 0; i < TTF_CACHE_MAX; i++) {
        TtfStringCache *e = &s_ttf_cache[i];
        if (e->surface && e->px == px && e->col == col && strcmp(e->text, line) == 0) {
            *out_width = e->surface->w;
            return e->surface;
        }
    }

    if (!TTF_WasInit())
        return NULL;

    TTF_Font *font = ttf_font_for_px(px);
    if (!font)
        return NULL;

    SDL_Color c;
    c.r = (Uint8)((col >> 0) & 0xFF);
    c.g = (Uint8)((col >> 8) & 0xFF);
    c.b = (Uint8)((col >> 16) & 0xFF);
    c.a = 255;
    SDL_Surface *s = TTF_RenderUTF8_Blended(font, (char *)line, c);
    if (!s)
        return NULL;

    TtfStringCache *e = &s_ttf_cache[s_ttf_cache_next];
    s_ttf_cache_next = (s_ttf_cache_next + 1) % TTF_CACHE_MAX;
    if (e->surface)
        SDL_FreeSurface(e->surface);
    e->surface = s;
    e->px = px;
    e->col = col;
    strncpy(e->text, line, sizeof(e->text) - 1);
    e->text[sizeof(e->text) - 1] = '\0';

    *out_width = s->w;
    return s;
}

static bool switch_draw_text_ttf(float x, float y, unsigned int color, float scale, const char *text)
{
    if (!prSDLScreen || !text)
        return text && text[0] == 0;
    if (!ttf_ensure_loaded() || text[0] == '\0')
        return false;

    int px = ttf_px_for_scale(scale);
    TTF_Font *font = ttf_font_for_px(px);
    if (!font)
        return false;

    int cur_x = (int)x;
    int cur_y = (int)y;
    const char *p = text;
    while (*p) {
        const char *nl = strchr(p, '\n');
        char line[192];
        if (nl) {
            size_t n = (size_t)(nl - p);
            if (n >= sizeof(line)) n = sizeof(line) - 1;
            memcpy(line, p, n);
            line[n] = '\0';
        } else {
            if (strlen(p) >= sizeof(line))
                return false;
            strcpy(line, p);
        }
        int w = 0;
        SDL_Surface *s = ttf_render_line(px, color, line, &w);
        if (!s)
            return false;
        SDL_Rect r = { (Sint16)cur_x, (Sint16)cur_y, (Uint16)s->w, (Uint16)s->h };
        SDL_BlitSurface(s, NULL, prSDLScreen, &r);
        if (!nl)
            break;
        cur_y += TTF_FontLineSkip(font);
        p = nl + 1;
    }
    return true;
}


void switch_draw_rounded_rect(float x, float y, float w, float h, float r, unsigned int color)
{
    if (!prSDLScreen || w <= 0 || h <= 0) return;
    Uint32 sdl_col = to_sdl_color(color);

    int xi = (int)x;
    int yi = (int)y;
    int wi = (int)w;
    int hi = (int)h;

    float rad = r;
    float min_half = ((wi < hi) ? (float)wi : (float)hi) * 0.5f;
    if (rad <= 0.0f || rad < 1.0f) {
        SDL_Rect full = { (Sint16)xi, (Sint16)yi, (Uint16)wi, (Uint16)hi };
        SDL_FillRect(prSDLScreen, &full, sdl_col);
        return;
    }
    if (rad > min_half) rad = min_half;
    int ri = (int)rad;
    if (ri < 1) ri = 1;

    int mid_y = yi + ri;
    int mid_h = hi - 2 * ri;
    if (mid_h > 0) {
        SDL_Rect mid = { (Sint16)xi, (Sint16)mid_y, (Uint16)wi, (Uint16)mid_h };
        SDL_FillRect(prSDLScreen, &mid, sdl_col);
    }

    float radius_sq = (float)ri * (float)ri;
    for (int row = 0; row < ri; row++) {
        float dist_y = (float)ri - (float)row - 0.5f;
        float chord = sqrtf(radius_sq - dist_y * dist_y);
        int inset = ri - (int)(chord + 0.5f);
        if (inset < 0) inset = 0;
        int row_w = wi - 2 * inset;
        if (row_w <= 0) continue;

        SDL_Rect top = { (Sint16)(xi + inset), (Sint16)(yi + row), (Uint16)row_w, 1 };
        SDL_FillRect(prSDLScreen, &top, sdl_col);

        int bot_y = yi + hi - 1 - row;
        if (bot_y > yi + row) {
            SDL_Rect bot = { (Sint16)(xi + inset), (Sint16)bot_y, (Uint16)row_w, 1 };
            SDL_FillRect(prSDLScreen, &bot, sdl_col);
        }
    }
}

void switch_draw_rounded_rect_outline(float x, float y, float w, float h, float r, float thickness, unsigned int color)
{
    if (!prSDLScreen || w <= 0 || h <= 0) return;
    Uint32 sdl_col = to_sdl_color(color);
    Uint16 th = (Uint16)(thickness > 1.0f ? thickness : 1.0f);

    SDL_Rect top = { (Sint16)x, (Sint16)y, (Uint16)w, th };
    SDL_Rect bot = { (Sint16)x, (Sint16)(y + h - th), (Uint16)w, th };
    SDL_Rect lft = { (Sint16)x, (Sint16)y, th, (Uint16)h };
    SDL_Rect rgt = { (Sint16)(x + w - th), (Sint16)y, th, (Uint16)h };

    SDL_FillRect(prSDLScreen, &top, sdl_col);
    SDL_FillRect(prSDLScreen, &bot, sdl_col);
    SDL_FillRect(prSDLScreen, &lft, sdl_col);
    SDL_FillRect(prSDLScreen, &rgt, sdl_col);
}

void switch_draw_card(float x, float y, float w, float h, bool focused, bool active)
{
    (void)active;
    unsigned int bg_col = focused ? SWITCH_COLOR_CARD_FOCUSED : SWITCH_COLOR_CARD;
    unsigned int border_col = focused ? SWITCH_COLOR_FOCUS_BORDER : SWITCH_COLOR_CARD_BORDER;

    switch_draw_rounded_rect(x, y, w, h, 4.0f, bg_col);
    if (focused) {
        switch_draw_rounded_rect_outline(x, y, w, h, 4.0f, 2.0f, border_col);
        switch_draw_rounded_rect(x + 2.0f, y + 3.0f, 4.0f, h - 6.0f, 1.0f, SWITCH_COLOR_CYAN_BRIGHT);
    } else {
        switch_draw_rounded_rect_outline(x, y, w, h, 4.0f, 1.0f, border_col);
    }
}

void switch_draw_card_custom(float x, float y, float w, float h, unsigned int bg_col, unsigned int border_col)
{
    switch_draw_rounded_rect(x, y, w, h, 4.0f, bg_col);
    switch_draw_rounded_rect_outline(x, y, w, h, 4.0f, 1.0f, border_col);
}

static void surf_draw_line_thick(SDL_Surface *s, int x0, int y0, int x1, int y1, Uint32 col, int thick)
{
    int dx = abs(x1 - x0);
    int sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0);
    int sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        SDL_Rect r = { (Sint16)x0, (Sint16)y0, (Uint16)thick, (Uint16)thick };
        SDL_FillRect(s, &r, col);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static void build_vision_surfaces(void)
{
    if (!prSDLScreen) return;
    if (!s_vision_bg_surf) {
        s_vision_bg_surf = SDL_CreateRGBSurface(SDL_SWSURFACE, SWITCH_SCREEN_W, SWITCH_SCREEN_H,
            prSDLScreen->format->BitsPerPixel,
            prSDLScreen->format->Rmask, prSDLScreen->format->Gmask,
            prSDLScreen->format->Bmask, prSDLScreen->format->Amask);
        if (s_vision_bg_surf) {
            Uint32 bg = SDL_MapRGB(s_vision_bg_surf->format, 2, 4, 10);
            Uint32 panel = SDL_MapRGB(s_vision_bg_surf->format, 4, 9, 18);
            Uint32 cyan = SDL_MapRGB(s_vision_bg_surf->format, 40, 196, 255);
            Uint32 cyan_glow = SDL_MapRGB(s_vision_bg_surf->format, 14, 72, 110);

            SDL_FillRect(s_vision_bg_surf, NULL, bg);

            SDL_Rect lpanel = { 12, 12, 360, 520 };
            SDL_FillRect(s_vision_bg_surf, &lpanel, panel);
            SDL_Rect ipanel = { 376, 332, 574, 200 };
            SDL_FillRect(s_vision_bg_surf, &ipanel, SDL_MapRGB(s_vision_bg_surf->format, 3, 7, 15));

            surf_draw_line_thick(s_vision_bg_surf, 9, 9, 353, 9, cyan_glow, 2);
            surf_draw_line_thick(s_vision_bg_surf, 353, 9, 375, 31, cyan_glow, 2);
            surf_draw_line_thick(s_vision_bg_surf, 375, 31, 375, 535, cyan_glow, 2);
            surf_draw_line_thick(s_vision_bg_surf, 9, 535, 375, 535, cyan_glow, 2);
            surf_draw_line_thick(s_vision_bg_surf, 9, 9, 9, 535, cyan_glow, 2);

            surf_draw_line_thick(s_vision_bg_surf, 10, 10, 352, 10, cyan, 2);
            surf_draw_line_thick(s_vision_bg_surf, 352, 10, 373, 31, cyan, 2);
            surf_draw_line_thick(s_vision_bg_surf, 373, 31, 373, 533, cyan, 2);
            surf_draw_line_thick(s_vision_bg_surf, 10, 533, 373, 533, cyan, 2);
            surf_draw_line_thick(s_vision_bg_surf, 10, 10, 10, 533, cyan, 2);

            surf_draw_line_thick(s_vision_bg_surf, 374, 330, 804, 330, cyan, 2);
            surf_draw_line_thick(s_vision_bg_surf, 804, 330, 822, 312, cyan, 2);
            surf_draw_line_thick(s_vision_bg_surf, 822, 312, 950, 312, cyan, 2);

            surf_draw_line_thick(s_vision_bg_surf, 374, 329, 804, 329, cyan_glow, 1);
            surf_draw_line_thick(s_vision_bg_surf, 822, 311, 950, 311, cyan_glow, 1);
        }
    }

    if (!s_highlight_bar_surf) {
        int bw = (int)SWITCH_VISION_ITEM_W;
        int bh = (int)SWITCH_VISION_ROW_H;
        s_highlight_bar_surf = SDL_CreateRGBSurface(SDL_SWSURFACE, bw, bh,
            prSDLScreen->format->BitsPerPixel,
            prSDLScreen->format->Rmask, prSDLScreen->format->Gmask,
            prSDLScreen->format->Bmask, prSDLScreen->format->Amask);
        if (s_highlight_bar_surf) {
            for (int y = 0; y < bh; y++) {
                float t = (float)y / (float)(bh - 1);
                Uint8 r, g, b;
                if (y == 0) {
                    r = 250; g = 253; b = 255;
                } else if (y == bh - 1) {
                    r = 35; g = 98; b = 158;
                } else {
                    r = (Uint8)(238.0f - t * 172.0f);
                    g = (Uint8)(248.0f - t * 102.0f);
                    b = (Uint8)(255.0f - t * 40.0f);
                }
                SDL_Rect row = { 0, (Sint16)y, (Uint16)bw, 1 };
                SDL_FillRect(s_highlight_bar_surf, &row, SDL_MapRGB(s_highlight_bar_surf->format, r, g, b));
            }
        }
    }
}

void switch_draw_vision_frame(const char *section_label)
{
    if (!prSDLScreen) return;
    build_vision_surfaces();
    if (s_vision_bg_surf) {
        SDL_BlitSurface(s_vision_bg_surf, NULL, prSDLScreen, NULL);
    } else {
        SDL_FillRect(prSDLScreen, NULL, to_sdl_color(SWITCH_COLOR_BG));
    }
    const char *tag = (section_label && section_label[0]) ? section_label : "INFO";
    switch_draw_text_right(946.0f, 317.0f, SWITCH_COLOR_CYAN_BRIGHT, 0.86f, tag);
}

static void vision_tag_style(const char *tag, bool selected, unsigned int *bg_col, unsigned int *border_col, unsigned int *txt_col)
{
    unsigned int bg = RGBA8(18, 62, 102, 255);
    unsigned int bd = RGBA8(40, 178, 236, 255);
    unsigned int tx = SWITCH_COLOR_TEXT_WHITE;

    if (tag && tag[0]) {
        if (!strcasecmp(tag, "CD32") || !strcasecmp(tag, "ISO") ||
            !strcasecmp(tag, "CUE")  || !strcasecmp(tag, "CHD") || !strcasecmp(tag, "M3U")) {
            bg = RGBA8(182, 24, 92, 255);
            bd = RGBA8(255, 112, 174, 255);
        } else if (!strcasecmp(tag, "ADF") || !strcasecmp(tag, "ADZ") ||
                   !strcasecmp(tag, "DMS") || !strcasecmp(tag, "IPF") || !strcasecmp(tag, "FDI") || !strcasecmp(tag, "DISK")) {
            bg = RGBA8(16, 104, 204, 255);
            bd = RGBA8(94, 202, 255, 255);
        } else if (!strcasecmp(tag, "WHD")) {
            bg = RGBA8(14, 134, 82, 255);
            bd = RGBA8(74, 242, 168, 255);
        } else if (!strcasecmp(tag, "HDF") || !strcasecmp(tag, "HDD") || !strcasecmp(tag, "MGR") || !strcasecmp(tag, "NEW")) {
            bg = RGBA8(194, 92, 12, 255);
            bd = RGBA8(255, 178, 68, 255);
        } else if (!strcasecmp(tag, "LHA") || !strcasecmp(tag, "LZH") || !strcasecmp(tag, "ZIP")) {
            bg = RGBA8(116, 46, 206, 255);
            bd = RGBA8(196, 146, 255, 255);
        } else if (!strcasecmp(tag, "ROM") || !strcasecmp(tag, "KICK") || !strcasecmp(tag, "BIN") || !strcasecmp(tag, "MODEL")) {
            bg = RGBA8(166, 118, 12, 255);
            bd = RGBA8(255, 214, 72, 255);
        } else if (!strcasecmp(tag, "HUB") || !strcasecmp(tag, "CONF") || !strcasecmp(tag, "HW") || !strcasecmp(tag, "VIDEO") || !strcasecmp(tag, "INPUT")) {
            bg = RGBA8(14, 128, 144, 255);
            bd = RGBA8(84, 232, 246, 255);
        } else if (!strcasecmp(tag, "RUN") || !strcasecmp(tag, "SAVE") || !strcasecmp(tag, "PLAY") ||
                   !strcasecmp(tag, "FTP") || !strcasecmp(tag, "ON") || !strcasecmp(tag, "FAV")) {
            bg = RGBA8(16, 138, 88, 255);
            bd = RGBA8(88, 242, 174, 255);
        } else if (!strcasecmp(tag, "EXIT") || !strcasecmp(tag, "OFF") || !strcasecmp(tag, "--") || !strcasecmp(tag, "MISS")) {
            bg = RGBA8(152, 32, 48, 255);
            bd = RGBA8(255, 110, 120, 255);
        }
    }

    if (selected)
        bd = RGBA8(8, 22, 44, 255);
    *bg_col = bg;
    *border_col = bd;
    *txt_col = tx;
}

void switch_draw_vision_row(int row_slot, const char *label, const char *tag, bool selected, bool is_folder, bool is_fav)
{
    if (!prSDLScreen || row_slot < 0 || row_slot >= SWITCH_VISION_ROWS) return;
    float x = SWITCH_VISION_LIST_PAD_X;
    float y = SWITCH_VISION_LIST_PAD_Y + (float)row_slot * (SWITCH_VISION_ROW_H + SWITCH_VISION_ROW_GAP);

    if (selected) {
        if (s_highlight_bar_surf) {
            SDL_Rect dst = { (Sint16)(x - 2.0f), (Sint16)y, (Uint16)s_highlight_bar_surf->w, (Uint16)s_highlight_bar_surf->h };
            SDL_BlitSurface(s_highlight_bar_surf, NULL, prSDLScreen, &dst);
        } else {
            switch_draw_rounded_rect(x - 2.0f, y, SWITCH_VISION_ITEM_W, SWITCH_VISION_ROW_H, 0.0f, SWITCH_COLOR_CYAN);
        }
    }

    unsigned int txt_col = selected ? SWITCH_COLOR_TEXT_DARK : (is_folder ? SWITCH_COLOR_TEXT_FOLDER : SWITCH_COLOR_TEXT_WHITE);
    float pill_w = 0.0f;
    if (tag && tag[0]) {
        int tw = switch_get_text_width(0.64f, tag);
        pill_w = (float)tw + 12.0f;
        if (pill_w < 34.0f) pill_w = 34.0f;
    }
    float right_reserve = (pill_w > 0.0f) ? (pill_w + 10.0f) : 10.0f;
    if (is_fav) right_reserve += 16.0f;

    char buf[128];
    switch_truncate_text(label ? label : "", SWITCH_VISION_ITEM_W - right_reserve - 10.0f, 0.82f, buf, sizeof(buf));
    switch_draw_text(x + 4.0f, y + 3.0f, txt_col, 0.82f, buf);

    if (is_fav) {
        float star_x = x + SWITCH_VISION_ITEM_W - right_reserve + 2.0f;
        switch_draw_text(star_x, y + 3.0f, selected ? RGBA8(180, 70, 0, 255) : SWITCH_COLOR_ACCENT_GOLD, 0.82f, "*");
    }
    if (tag && tag[0]) {
        unsigned int p_bg, p_bd, p_tx;
        vision_tag_style(tag, selected, &p_bg, &p_bd, &p_tx);
        float px = x + SWITCH_VISION_ITEM_W - pill_w - 4.0f;
        float py = y + 3.0f;
        float ph = SWITCH_VISION_ROW_H - 6.0f;
        switch_draw_rounded_rect(px, py, pill_w, ph, 3.0f, p_bg);
        switch_draw_rounded_rect_outline(px, py, pill_w, ph, 3.0f, 1.0f, p_bd);
        switch_draw_text_centered(px + pill_w * 0.5f, py + 2.0f, p_tx, 0.64f, tag);
    }
}

void switch_draw_vision_scrollbar(int selected_item, int total_items, int visible_items)
{
    if (!prSDLScreen || total_items <= visible_items || total_items <= 0) return;
    float track_x = 367.0f;
    float track_y = 36.0f;
    float track_h = 486.0f;
    switch_draw_rounded_rect(track_x, track_y, 3.0f, track_h, 1.0f, RGBA8(10, 32, 52, 255));
    float ratio = (float)visible_items / (float)total_items;
    float thumb_h = track_h * ratio;
    if (thumb_h < 22.0f) thumb_h = 22.0f;
    float max_idx = (float)(total_items - 1);
    float pos = (max_idx > 0.0f) ? ((float)selected_item / max_idx) : 0.0f;
    float thumb_y = track_y + (track_h - thumb_h) * pos;
    switch_draw_rounded_rect(track_x, thumb_y, 3.0f, thumb_h, 1.0f, SWITCH_COLOR_CYAN);
}

void switch_draw_vision_info_line(float y, const char *key, const char *val, unsigned int val_color)
{
    if (!prSDLScreen) return;
    if (key && key[0])
        switch_draw_text(SWITCH_INFO_X + 4.0f, y, SWITCH_COLOR_TEXT_MUTED, 0.84f, key);
    if (val && val[0]) {
        char buf[160];
        switch_truncate_text(val, 420.0f, 0.84f, buf, sizeof(buf));
        switch_draw_text(SWITCH_INFO_X + 124.0f, y, val_color, 0.84f, buf);
    }
}

void switch_draw_vision_side_panel(const SwitchSystemInfo *sysinfo, const char *badge_top, const char *badge_mid, const char *quick_label, const char *seed_str, bool highlight_matrix)
{
    (void)seed_str;
    if (!prSDLScreen) return;
    float sx = SWITCH_SIDE_X;
    float sy = SWITCH_SIDE_Y;
    float sw = SWITCH_SIDE_W;

    if (sysinfo) {
        switch_draw_text_centered(sx + sw * 0.5f, sy + 2.0f, SWITCH_COLOR_TEXT_WHITE, 0.90f, sysinfo->time_str);
        char bat[24];
        snprintf(bat, sizeof(bat), "%d%%%s", sysinfo->battery_percent, sysinfo->is_charging ? "+" : "");
        unsigned int bat_col = sysinfo->battery_percent < 20 ? SWITCH_COLOR_DANGER : (sysinfo->is_charging ? SWITCH_COLOR_SUCCESS : SWITCH_COLOR_CYAN_BRIGHT);
        switch_draw_text_centered(sx + sw * 0.5f, sy + 24.0f, bat_col, 0.78f, bat);
    }

    if (badge_top && badge_top[0]) {
        switch_draw_rounded_rect(sx + 6.0f, sy + 52.0f, sw - 12.0f, 22.0f, 3.0f, RGBA8(10, 32, 54, 255));
        switch_draw_rounded_rect_outline(sx + 6.0f, sy + 52.0f, sw - 12.0f, 22.0f, 3.0f, 1.0f, SWITCH_COLOR_CYAN);
        switch_draw_text_centered(sx + sw * 0.5f, sy + 56.0f, SWITCH_COLOR_CYAN_BRIGHT, 0.74f, badge_top);
    }

    if (badge_mid && badge_mid[0])
        switch_draw_text_centered(sx + sw * 0.5f, sy + 82.0f, SWITCH_COLOR_TEXT_MUTED, 0.74f, badge_mid);

    const char *ql = (quick_label && quick_label[0]) ? quick_label : "ALL";
    switch_draw_rounded_rect(sx + 6.0f, sy + 106.0f, sw - 12.0f, 20.0f, 2.0f, RGBA8(8, 22, 40, 255));
    switch_draw_rounded_rect_outline(sx + 6.0f, sy + 106.0f, sw - 12.0f, 20.0f, 2.0f, 1.0f, SWITCH_COLOR_CYAN_DIM);
    switch_draw_text_centered(sx + sw * 0.5f, sy + 109.0f, SWITCH_COLOR_TEXT_WHITE, 0.72f, ql);

    float bx = sx + 4.0f;
    float by = sy + 134.0f;
    float bw = sw - 8.0f;
    float bh = 152.0f;
    switch_draw_rounded_rect(bx, by, bw, bh, 3.0f, RGBA8(5, 11, 22, 255));
    switch_draw_rounded_rect_outline(bx, by, bw, bh, 3.0f, 1.0f, highlight_matrix ? SWITCH_COLOR_CYAN : SWITCH_COLOR_CYAN_DIM);

    switch_draw_text_centered(bx + bw * 0.5f, by + 5.0f, SWITCH_COLOR_CYAN_BRIGHT, 0.64f, "AMIGA HW");
    SDL_Rect div1 = { (Sint16)(bx + 6.0f), (Sint16)(by + 21.0f), (Uint16)(bw - 12.0f), 1 };
    SDL_FillRect(prSDLScreen, &div1, to_sdl_color(SWITCH_COLOR_CYAN_DIM));

    int cs = mainMenu_chipset & 3;
    const char *cs_str = (cs == 2) ? "AGA" : ((cs == 1) ? "ECS" : "OCS");
    char cpu_str[24];
    snprintf(cpu_str, sizeof(cpu_str), "%s %s", mainMenu_CPU_model ? "020" : "000", cs_str);
    switch_draw_text_centered(bx + bw * 0.5f, by + 26.0f, SWITCH_COLOR_TEXT_WHITE, 0.74f, cpu_str);

    char vid_str[24];
    snprintf(vid_str, sizeof(vid_str), "%s %s", mainMenu_displayAuto ? "AUTO" : "MAN", mainMenu_ntsc ? "60Hz" : "50Hz");
    switch_draw_text_centered(bx + bw * 0.5f, by + 44.0f, SWITCH_COLOR_CYAN, 0.66f, vid_str);

    SDL_Rect div2 = { (Sint16)(bx + 6.0f), (Sint16)(by + 62.0f), (Uint16)(bw - 12.0f), 1 };
    SDL_FillRect(prSDLScreen, &div2, to_sdl_color(SWITCH_COLOR_CYAN_DIM));

    bool has_df0  = (uae4all_image_file0[0] != '\0');
    bool has_hdd  = (uae4all_hard_file0[0] != '\0' || uae4all_hard_dir[0] != '\0' || mainMenu_whdload_game[0] != '\0');
    bool has_cd   = (cdrom_is_inserted != 0);
    bool ftp_on   = (switch_ftp_is_running() != 0);
    bool live_on  = ftp_on || (emulating != 0);

    switch_draw_led(bx + 7.0f, by + 68.0f,  "DF0",  has_df0, SWITCH_COLOR_AMIGA_GREEN);
    switch_draw_text_right(bx + bw - 6.0f, by + 69.0f, has_df0 ? SWITCH_COLOR_SUCCESS : SWITCH_COLOR_TEXT_DIM, 0.60f, has_df0 ? "ON" : "--");

    switch_draw_led(bx + 7.0f, by + 88.0f,  "HDD",  has_hdd, SWITCH_COLOR_AMIGA_ORANGE);
    switch_draw_text_right(bx + bw - 6.0f, by + 89.0f, has_hdd ? SWITCH_COLOR_AMIGA_ORANGE : SWITCH_COLOR_TEXT_DIM, 0.60f, has_hdd ? "ON" : "--");

    switch_draw_led(bx + 7.0f, by + 108.0f, "CD32", has_cd,  SWITCH_COLOR_CYAN_BRIGHT);
    switch_draw_text_right(bx + bw - 6.0f, by + 109.0f, has_cd ? SWITCH_COLOR_CYAN_BRIGHT : SWITCH_COLOR_TEXT_DIM, 0.60f, has_cd ? "ON" : "--");

    switch_draw_led(bx + 7.0f, by + 128.0f, ftp_on ? "FTP" : "LIVE", live_on, ftp_on ? SWITCH_COLOR_SUCCESS : SWITCH_COLOR_AMIGA_RED);
    switch_draw_text_right(bx + bw - 6.0f, by + 129.0f, live_on ? (ftp_on ? SWITCH_COLOR_SUCCESS : SWITCH_COLOR_AMIGA_RED) : SWITCH_COLOR_TEXT_DIM, 0.60f, live_on ? "ON" : "--");
}

void switch_draw_preview_panel_box(const char *header_label)
{
    switch_draw_rounded_rect(SWITCH_PREVIEW_X, SWITCH_PREVIEW_Y, SWITCH_PREVIEW_W, SWITCH_PREVIEW_H, 2.0f, RGBA8(6, 13, 24, 255));
    switch_draw_rounded_rect_outline(SWITCH_PREVIEW_X, SWITCH_PREVIEW_Y, SWITCH_PREVIEW_W, SWITCH_PREVIEW_H, 2.0f, 1.0f, SWITCH_COLOR_CYAN_DIM);
    if (header_label && header_label[0])
        switch_draw_text(SWITCH_PREVIEW_X + 14.0f, SWITCH_PREVIEW_Y + 12.0f, SWITCH_COLOR_CYAN_BRIGHT, 0.88f, header_label);
}

void switch_draw_sub_header(const char *screen_title, const SwitchSystemInfo *sysinfo)
{
    SDL_Rect hdr_r = { 0, 0, SWITCH_SCREEN_W, 48 };
    SDL_FillRect(prSDLScreen, &hdr_r, to_sdl_color(SWITCH_COLOR_HEADER));
    SDL_Rect bar_b = { 0, 46, SWITCH_SCREEN_W, 2 };
    SDL_FillRect(prSDLScreen, &bar_b, to_sdl_color(SWITCH_COLOR_CYAN));

    s_boing_angle += 2.0f;
    if (s_boing_angle >= 360.0f) s_boing_angle -= 360.0f;
    switch_draw_boing_ball_icon(28.0f, 24.0f, 15.0f, s_boing_angle);

    switch_draw_text(52.0f, 14.0f, SWITCH_COLOR_CYAN_BRIGHT, 0.96f, "AMIGANEXUS");
    switch_draw_text(168.0f, 14.0f, SWITCH_COLOR_TEXT_MUTED, 0.88f, "//");
    switch_draw_text(192.0f, 14.0f, SWITCH_COLOR_TEXT_WHITE, 0.96f, screen_title ? screen_title : "SYSTEM");

    if (sysinfo) {
        char bat_str[24];
        snprintf(bat_str, sizeof(bat_str), "%d%%%s", sysinfo->battery_percent, sysinfo->is_charging ? "+" : "");
        unsigned int bat_col = sysinfo->battery_percent < 20 ? SWITCH_COLOR_DANGER : (sysinfo->is_charging ? SWITCH_COLOR_SUCCESS : SWITCH_COLOR_CYAN_BRIGHT);
        switch_draw_text_right(SWITCH_SCREEN_W - 88.0f, 15.0f, bat_col, 0.84f, bat_str);
        switch_draw_text_right(SWITCH_SCREEN_W - 18.0f, 15.0f, SWITCH_COLOR_TEXT_WHITE, 0.88f, sysinfo->time_str);
    }
}

void switch_draw_sub_footer(SwitchMenuScreen scr)
{
    SDL_Rect ftr_r = { 0, SWITCH_SCREEN_H - 42, SWITCH_SCREEN_W, 42 };
    SDL_FillRect(prSDLScreen, &ftr_r, to_sdl_color(SWITCH_COLOR_FOOTER));
    SDL_Rect bar_t = { 0, SWITCH_SCREEN_H - 42, SWITCH_SCREEN_W, 2 };
    SDL_FillRect(prSDLScreen, &bar_t, to_sdl_color(SWITCH_COLOR_CYAN_DIM));

    float btn_y = SWITCH_SCREEN_H - 31.0f;
    float hx = 18.0f;
    switch_draw_hint_item(hx, btn_y, SWITCH_GLYPH_A, "SELECT");
    hx = switch_hint_item_end_x(hx, SWITCH_GLYPH_A, "SELECT") + 14.0f;
    switch_draw_hint_item(hx, btn_y, SWITCH_GLYPH_B, "HUB");
    hx = switch_hint_item_end_x(hx, SWITCH_GLYPH_B, "HUB") + 14.0f;

    if (scr == SWITCH_SCREEN_FLOPPY) {
        switch_draw_hint_item(hx, btn_y, SWITCH_GLYPH_Y, "EJECT");
        hx = switch_hint_item_end_x(hx, SWITCH_GLYPH_Y, "EJECT") + 14.0f;
        switch_draw_hint_item(hx, btn_y, SWITCH_GLYPH_X, "REBOOT");
    } else if (scr == SWITCH_SCREEN_HARD_DISK) {
        switch_draw_hint_item(hx, btn_y, SWITCH_GLYPH_Y, "EJECT");
        hx = switch_hint_item_end_x(hx, SWITCH_GLYPH_Y, "EJECT") + 14.0f;
        switch_draw_hint_item(hx, btn_y, SWITCH_GLYPH_X, "HDF TOOL");
    } else if (scr == SWITCH_SCREEN_WHDLOAD) {
        switch_draw_hint_item(hx, btn_y, SWITCH_GLYPH_X, "INSTALL LHA");
        hx = switch_hint_item_end_x(hx, SWITCH_GLYPH_X, "INSTALL LHA") + 14.0f;
        switch_draw_hint_item(hx, btn_y, SWITCH_GLYPH_Y, "REBOOT");
    } else if (scr == SWITCH_SCREEN_SAVESTATES) {
        switch_draw_hint_item(hx, btn_y, SWITCH_GLYPH_X, "LOAD");
    }

    switch_draw_hint_item(SWITCH_SCREEN_W - 210.0f, btn_y, SWITCH_GLYPH_PLUS, "START / RESUME");
}


int switch_get_text_width(float scale, const char *text)
{
    if (!text || text[0] == '\0') return 0;

    if (ttf_ensure_loaded()) {
        char line[192];
        size_t n = 0;
        while (text[n] && text[n] != '\n' && n + 1 < sizeof(line)) {
            line[n] = text[n];
            n++;
        }
        line[n] = '\0';
        TTF_Font *font = ttf_font_for_px(ttf_px_for_scale(scale));
        if (font) {
            int w = 0, h = 0;
            if (TTF_SizeUTF8(font, line, &w, &h) == 0)
                return w;
        }
    }

    int total_w = 0;
    float factor = scale * 2.0f;
    for (int i = 0; text[i] != '\0'; i++) {
        unsigned char c = (unsigned char)text[i];
        if (c == '\n') break;
        int cw = (c >= 32 && c <= 126) ? s_char_widths[c - 32] : 6;
        total_w += (int)ceilf((float)(cw + 1) * factor);
    }
    return total_w;
}

int switch_get_text_height(float scale)
{
    return (int)ceilf(8.0f * scale * 2.0f);
}

void switch_truncate_text(const char *in_text, float max_w, float scale, char *out_buf, size_t out_size)
{
    if (!in_text || !out_buf || out_size == 0) return;
    int full_w = switch_get_text_width(scale, in_text);
    if (full_w <= (int)max_w) {
        strncpy(out_buf, in_text, out_size - 1);
        out_buf[out_size - 1] = '\0';
        return;
    }

    int dots_w = switch_get_text_width(scale, "...");
    int cur_w = 0;
    size_t out_idx = 0;
    float factor = scale * 2.0f;
    TTF_Font *tfont = NULL;
    int ttf_px = 0;
    if (ttf_ensure_loaded()) {
        ttf_px = ttf_px_for_scale(scale);
        tfont = ttf_font_for_px(ttf_px);
    }

    for (size_t i = 0; in_text[i] != '\0' && out_idx + 4 < out_size; i++) {
        unsigned char c = (unsigned char)in_text[i];
        int next_w;
        if (tfont) {
            next_w = cur_w + ttf_advance_char(tfont, ttf_px, c) + 2;
        } else {
            int cw = (c >= 32 && c <= 126) ? s_char_widths[c - 32] : 6;
            next_w = cur_w + (int)ceilf((float)(cw + 1) * factor);
        }
        if (next_w + dots_w > (int)max_w) {
            break;
        }
        out_buf[out_idx++] = in_text[i];
        cur_w = next_w;
    }

    out_buf[out_idx++] = '.';
    out_buf[out_idx++] = '.';
    out_buf[out_idx++] = '.';
    out_buf[out_idx] = '\0';
}

void switch_draw_text(float x, float y, unsigned int color, float scale, const char *text)
{
    if (!prSDLScreen || !text || text[0] == '\0') return;

    if (switch_draw_text_ttf(x, y, color, scale, text))
        return;

    Uint32 sdl_col = to_sdl_color(color);
    int cur_x = (int)x;
    int cur_y = (int)y;

    float factor = scale * 2.0f;
    int dot_w = (int)ceilf(factor);
    int dot_h = (int)ceilf(factor);
    if (dot_w < 2) dot_w = 2;
    if (dot_h < 2) dot_h = 2;

    for (int idx = 0; text[idx] != '\0'; idx++) {
        unsigned char c = (unsigned char)text[idx];
        if (c == '\n') {
            cur_x = (int)x;
            cur_y += (int)(10.0f * factor) + 4;
            continue;
        }

        if (c >= 32 && c <= 126) {
            const unsigned char *glyph = s_font_8x8[c - 32];
            int char_w = s_char_widths[c - 32];

            for (int r = 0; r < 8; r++) {
                unsigned char row = glyph[r];
                for (int col = 0; col < 8; col++) {
                    if (row & (0x80 >> col)) {
                        SDL_Rect p = {
                            (Sint16)(cur_x + (int)(col * factor)),
                            (Sint16)(cur_y + (int)(r * factor)),
                            (Uint16)dot_w,
                            (Uint16)dot_h
                        };
                        SDL_FillRect(prSDLScreen, &p, sdl_col);
                    }
                }
            }
            cur_x += (int)ceilf((float)(char_w + 1) * factor);
        } else {
            cur_x += (int)ceilf(7.0f * factor);
        }
    }
}

void switch_draw_textf(float x, float y, unsigned int color, float scale, const char *fmt, ...)
{
    char buf[512];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    switch_draw_text(x, y, color, scale, buf);
}

void switch_draw_text_centered(float cx, float y, unsigned int color, float scale, const char *text)
{
    int w = switch_get_text_width(scale, text);
    switch_draw_text(cx - ((float)w * 0.5f), y, color, scale, text);
}

void switch_draw_text_right(float rx, float y, unsigned int color, float scale, const char *text)
{
    int w = switch_get_text_width(scale, text);
    switch_draw_text(rx - (float)w, y, color, scale, text);
}

void switch_draw_text_wrapped(float x, float y, float max_w, unsigned int color, float scale, const char *text)
{
    if (!text || text[0] == '\0') return;

    char line_buf[256];
    line_buf[0] = '\0';
    float cur_y = y;
    float line_h = (8.0f * scale * 2.0f) + 6.0f;

    const char *p = text;
    while (*p != '\0') {
        char word[128];
        int w_idx = 0;
        while (*p == ' ') p++;
        if (*p == '\n') {
            if (line_buf[0] != '\0') {
                switch_draw_text(x, cur_y, color, scale, line_buf);
                cur_y += line_h;
                line_buf[0] = '\0';
            }
            p++;
            continue;
        }

        while (*p != '\0' && *p != ' ' && *p != '\n' && w_idx < 120) {
            word[w_idx++] = *p++;
        }
        word[w_idx] = '\0';

        char test_line[256];
        if (line_buf[0] == '\0') {
            snprintf(test_line, sizeof(test_line), "%s", word);
        } else {
            snprintf(test_line, sizeof(test_line), "%s %s", line_buf, word);
        }

        if (switch_get_text_width(scale, test_line) <= (int)max_w) {
            strncpy(line_buf, test_line, sizeof(line_buf) - 1);
        } else {
            if (line_buf[0] != '\0') {
                switch_draw_text(x, cur_y, color, scale, line_buf);
                cur_y += line_h;
            }
            strncpy(line_buf, word, sizeof(line_buf) - 1);
        }
    }

    if (line_buf[0] != '\0') {
        switch_draw_text(x, cur_y, color, scale, line_buf);
    }
}


void switch_draw_button_glyph(float x, float y, SwitchButtonGlyph glyph)
{
    if (!prSDLScreen) return;

    switch (glyph) {
        case SWITCH_GLYPH_A:
        case SWITCH_GLYPH_B:
        case SWITCH_GLYPH_X:
        case SWITCH_GLYPH_Y: {
            const char *lbl = "A";
            unsigned int cap_col = RGBA8(216, 42, 48, 255);
            unsigned int rim_col = RGBA8(255, 118, 118, 255);
            unsigned int core_col = RGBA8(168, 22, 30, 255);
            if (glyph == SWITCH_GLYPH_B) {
                lbl = "B";
                cap_col = RGBA8(52, 62, 78, 255);
                rim_col = RGBA8(152, 168, 194, 255);
                core_col = RGBA8(32, 40, 54, 255);
            } else if (glyph == SWITCH_GLYPH_X) {
                lbl = "X";
                cap_col = RGBA8(14, 134, 210, 255);
                rim_col = RGBA8(96, 210, 255, 255);
                core_col = RGBA8(8, 90, 154, 255);
            } else if (glyph == SWITCH_GLYPH_Y) {
                lbl = "Y";
                cap_col = RGBA8(224, 146, 16, 255);
                rim_col = RGBA8(255, 216, 98, 255);
                core_col = RGBA8(170, 98, 6, 255);
            }
            switch_draw_rounded_rect(x, y + 1.0f, 24.0f, 23.0f, 11.5f, RGBA8(4, 8, 16, 255));
            switch_draw_rounded_rect(x, y, 24.0f, 23.0f, 11.5f, rim_col);
            switch_draw_rounded_rect(x + 1.0f, y + 1.0f, 22.0f, 21.0f, 10.5f, cap_col);
            switch_draw_rounded_rect(x + 3.0f, y + 2.0f, 18.0f, 8.0f, 4.0f, rim_col);
            switch_draw_rounded_rect(x + 3.0f, y + 5.0f, 18.0f, 15.0f, 7.5f, core_col);
            switch_draw_rounded_rect(x + 2.0f, y + 2.0f, 20.0f, 19.0f, 9.5f, cap_col);
            switch_draw_text_centered(x + 12.5f, y + 3.5f, RGBA8(10, 14, 22, 255), 0.90f, lbl);
            switch_draw_text_centered(x + 12.0f, y + 2.5f, SWITCH_COLOR_TEXT_WHITE, 0.90f, lbl);
            break;
        }
        case SWITCH_GLYPH_L:
        case SWITCH_GLYPH_R: {
            const char *lbl = (glyph == SWITCH_GLYPH_L) ? "L" : "R";
            switch_draw_rounded_rect(x, y + 1.0f, 30.0f, 22.0f, 7.0f, RGBA8(4, 8, 16, 255));
            switch_draw_rounded_rect(x, y, 30.0f, 22.0f, 7.0f, RGBA8(116, 142, 182, 255));
            switch_draw_rounded_rect(x + 1.0f, y + 1.0f, 28.0f, 20.0f, 6.0f, RGBA8(42, 52, 72, 255));
            switch_draw_rounded_rect(x + 3.0f, y + 2.0f, 24.0f, 4.0f, 2.0f, RGBA8(84, 102, 134, 255));
            switch_draw_rounded_rect(x + 3.0f, y + 15.0f, 24.0f, 4.0f, 2.0f, RGBA8(24, 30, 44, 255));
            switch_draw_text_centered(x + 15.5f, y + 3.5f, RGBA8(8, 12, 20, 255), 0.82f, lbl);
            switch_draw_text_centered(x + 15.0f, y + 2.5f, SWITCH_COLOR_CYAN_BRIGHT, 0.82f, lbl);
            break;
        }
        case SWITCH_GLYPH_ZL:
        case SWITCH_GLYPH_ZR: {
            const char *lbl = (glyph == SWITCH_GLYPH_ZL) ? "ZL" : "ZR";
            switch_draw_rounded_rect(x, y + 1.0f, 36.0f, 22.0f, 8.0f, RGBA8(4, 8, 16, 255));
            switch_draw_rounded_rect(x, y, 36.0f, 22.0f, 8.0f, RGBA8(74, 174, 226, 255));
            switch_draw_rounded_rect(x + 1.0f, y + 1.0f, 34.0f, 20.0f, 7.0f, RGBA8(30, 44, 68, 255));
            switch_draw_rounded_rect(x + 3.0f, y + 2.0f, 30.0f, 4.0f, 2.0f, RGBA8(68, 108, 152, 255));
            switch_draw_rounded_rect(x + 3.0f, y + 15.0f, 30.0f, 4.0f, 2.0f, RGBA8(16, 24, 38, 255));
            switch_draw_text_centered(x + 18.5f, y + 4.0f, RGBA8(8, 12, 20, 255), 0.78f, lbl);
            switch_draw_text_centered(x + 18.0f, y + 3.0f, SWITCH_COLOR_TEXT_WHITE, 0.78f, lbl);
            break;
        }
        case SWITCH_GLYPH_PLUS: {
            switch_draw_rounded_rect(x, y + 1.0f, 24.0f, 23.0f, 11.5f, RGBA8(4, 8, 16, 255));
            switch_draw_rounded_rect(x, y, 24.0f, 23.0f, 11.5f, RGBA8(116, 136, 168, 255));
            switch_draw_rounded_rect(x + 1.5f, y + 1.5f, 21.0f, 20.0f, 10.0f, RGBA8(36, 44, 60, 255));
            SDL_Rect h_sh = { (Sint16)(x + 6.0f), (Sint16)(y + 10.5f), 12, 3 };
            SDL_Rect v_sh = { (Sint16)(x + 10.5f), (Sint16)(y + 6.0f), 3, 12 };
            SDL_FillRect(prSDLScreen, &h_sh, to_sdl_color(RGBA8(14, 18, 28, 255)));
            SDL_FillRect(prSDLScreen, &v_sh, to_sdl_color(RGBA8(14, 18, 28, 255)));
            SDL_Rect h_bar = { (Sint16)(x + 6.0f), (Sint16)(y + 10.0f), 12, 3 };
            SDL_Rect v_bar = { (Sint16)(x + 10.5f), (Sint16)(y + 5.5f), 3, 12 };
            SDL_FillRect(prSDLScreen, &h_bar, to_sdl_color(SWITCH_COLOR_TEXT_WHITE));
            SDL_FillRect(prSDLScreen, &v_bar, to_sdl_color(SWITCH_COLOR_TEXT_WHITE));
            break;
        }
        case SWITCH_GLYPH_MINUS: {
            switch_draw_rounded_rect(x, y + 1.0f, 24.0f, 23.0f, 11.5f, RGBA8(4, 8, 16, 255));
            switch_draw_rounded_rect(x, y, 24.0f, 23.0f, 11.5f, RGBA8(116, 136, 168, 255));
            switch_draw_rounded_rect(x + 1.5f, y + 1.5f, 21.0f, 20.0f, 10.0f, RGBA8(36, 44, 60, 255));
            SDL_Rect h_sh = { (Sint16)(x + 6.0f), (Sint16)(y + 11.0f), 12, 3 };
            SDL_FillRect(prSDLScreen, &h_sh, to_sdl_color(RGBA8(14, 18, 28, 255)));
            SDL_Rect h_bar = { (Sint16)(x + 6.0f), (Sint16)(y + 10.0f), 12, 3 };
            SDL_FillRect(prSDLScreen, &h_bar, to_sdl_color(SWITCH_COLOR_TEXT_WHITE));
            break;
        }
        case SWITCH_GLYPH_DPAD: {
            switch_draw_rounded_rect(x, y + 1.0f, 24.0f, 23.0f, 11.5f, RGBA8(4, 8, 16, 255));
            switch_draw_rounded_rect(x, y, 24.0f, 23.0f, 11.5f, RGBA8(44, 140, 192, 255));
            switch_draw_rounded_rect(x + 1.5f, y + 1.5f, 21.0f, 20.0f, 10.0f, RGBA8(20, 32, 52, 255));
            SDL_Rect h_rim = { (Sint16)(x + 4.0f), (Sint16)(y + 8.5f), 16, 6 };
            SDL_Rect v_rim = { (Sint16)(x + 9.0f), (Sint16)(y + 3.5f), 6, 16 };
            SDL_FillRect(prSDLScreen, &h_rim, to_sdl_color(RGBA8(72, 92, 122, 255)));
            SDL_FillRect(prSDLScreen, &v_rim, to_sdl_color(RGBA8(72, 92, 122, 255)));
            SDL_Rect h_bar = { (Sint16)(x + 5.0f), (Sint16)(y + 9.5f), 14, 4 };
            SDL_Rect v_bar = { (Sint16)(x + 10.0f), (Sint16)(y + 4.5f), 4, 14 };
            SDL_FillRect(prSDLScreen, &h_bar, to_sdl_color(SWITCH_COLOR_CYAN_BRIGHT));
            SDL_FillRect(prSDLScreen, &v_bar, to_sdl_color(SWITCH_COLOR_CYAN_BRIGHT));
            SDL_Rect center_d = { (Sint16)(x + 10.0f), (Sint16)(y + 9.5f), 4, 4 };
            SDL_FillRect(prSDLScreen, &center_d, to_sdl_color(RGBA8(24, 90, 140, 255)));
            break;
        }
        case SWITCH_GLYPH_STICK: {
            switch_draw_rounded_rect(x, y + 1.0f, 24.0f, 23.0f, 11.5f, RGBA8(4, 8, 16, 255));
            switch_draw_rounded_rect(x, y, 24.0f, 23.0f, 11.5f, RGBA8(48, 164, 224, 255));
            switch_draw_rounded_rect(x + 1.5f, y + 1.5f, 21.0f, 20.0f, 10.0f, RGBA8(24, 38, 60, 255));
            switch_draw_rounded_rect(x + 4.0f, y + 4.0f, 16.0f, 15.0f, 7.5f, RGBA8(90, 198, 246, 255));
            switch_draw_rounded_rect(x + 5.5f, y + 5.5f, 13.0f, 12.0f, 6.0f, RGBA8(26, 48, 76, 255));
            switch_draw_rounded_rect(x + 8.0f, y + 8.0f, 8.0f, 7.0f, 3.5f, SWITCH_COLOR_CYAN_BRIGHT);
            break;
        }
        default:
            break;
    }
}

void switch_draw_hint_item(float x, float y, SwitchButtonGlyph glyph, const char *label)
{
    switch_draw_button_glyph(x, y, glyph);
    float offset_x = 30.0f;
    if (glyph == SWITCH_GLYPH_L || glyph == SWITCH_GLYPH_R) offset_x = 36.0f;
    else if (glyph == SWITCH_GLYPH_ZL || glyph == SWITCH_GLYPH_ZR) offset_x = 42.0f;
    if (label && label[0] != '\0') {
        switch_draw_text(x + offset_x, y + 3.0f, SWITCH_COLOR_TEXT_WHITE, 0.80f, label);
    }
}

float switch_hint_item_end_x(float x, SwitchButtonGlyph glyph, const char *label)
{
    float offset_x = 30.0f;
    if (glyph == SWITCH_GLYPH_L || glyph == SWITCH_GLYPH_R) offset_x = 36.0f;
    else if (glyph == SWITCH_GLYPH_ZL || glyph == SWITCH_GLYPH_ZR) offset_x = 42.0f;
    if (!label || label[0] == '\0')
        return x + offset_x;
    return x + offset_x + (float)switch_get_text_width(0.80f, label);
}

void switch_draw_info_hints_3(SwitchButtonGlyph b1, const char *l1, SwitchButtonGlyph b2, const char *l2, SwitchButtonGlyph b3, const char *l3)
{
    float hx = SWITCH_INFO_X + 4.0f;
    float hy = SWITCH_INFO_Y + 156.0f;
    switch_draw_hint_item(hx, hy, b1, l1);
    hx = switch_hint_item_end_x(hx, b1, l1) + 14.0f;
    switch_draw_hint_item(hx, hy, b2, l2);
    hx = switch_hint_item_end_x(hx, b2, l2) + 14.0f;
    switch_draw_hint_item(hx, hy, b3, l3);
}

void switch_draw_badge(float x, float y, const char *label, unsigned int bg_col, unsigned int text_col)
{
    if (!label) return;
    int text_w = switch_get_text_width(0.80f, label);
    float badge_w = (float)text_w + 14.0f;
    float badge_h = 22.0f;

    switch_draw_rounded_rect(x, y, badge_w, badge_h, 4.0f, bg_col);
    switch_draw_text_centered(x + (badge_w * 0.5f), y + 4.0f, text_col, 0.80f, label);
}

void switch_draw_led(float x, float y, const char *label, bool state, unsigned int led_col)
{
    unsigned int rim = state ? SWITCH_COLOR_CYAN_BRIGHT : RGBA8(32, 46, 68, 255);
    unsigned int active_col = state ? led_col : RGBA8(16, 26, 42, 255);
    SDL_Rect rim_r = { (Sint16)x, (Sint16)(y + 3.0f), 10, 10 };
    SDL_Rect led_r = { (Sint16)(x + 1.0f), (Sint16)(y + 4.0f), 8, 8 };
    SDL_FillRect(prSDLScreen, &rim_r, to_sdl_color(rim));
    SDL_FillRect(prSDLScreen, &led_r, to_sdl_color(active_col));

    if (label) {
        switch_draw_text(x + 15.0f, y + 1.0f, state ? SWITCH_COLOR_TEXT_WHITE : SWITCH_COLOR_TEXT_DIM, 0.72f, label);
    }
}

void switch_draw_header(const char *title, SwitchGuiTab current_tab, const SwitchSystemInfo *sysinfo)
{
    SDL_Rect hdr_r = { 0, 0, SWITCH_SCREEN_W, 48 };
    SDL_FillRect(prSDLScreen, &hdr_r, to_sdl_color(SWITCH_COLOR_HEADER));
    SDL_Rect bar_b = { 0, 46, SWITCH_SCREEN_W, 2 };
    SDL_FillRect(prSDLScreen, &bar_b, to_sdl_color(SWITCH_COLOR_CYAN));

    float ball_cx = 32.0f;
    float ball_cy = 24.0f;
    s_boing_angle += 2.0f;
    if (s_boing_angle >= 360.0f) s_boing_angle -= 360.0f;
    switch_draw_boing_ball_icon(ball_cx, ball_cy, 15.0f, s_boing_angle);

    float title_scale = 1.0f;
    float title_x = 58.0f;
    switch_draw_text(title_x, 15.0f, SWITCH_COLOR_CYAN_BRIGHT, title_scale, "AMIGANEXUS");
    float hd_x = title_x + (float)switch_get_text_width(title_scale, "AMIGANEXUS") + 10.0f;
    switch_draw_badge(hd_x, 13.0f, (title && title[0]) ? title : "SWITCH", SWITCH_COLOR_AMIGA_BLUE, SWITCH_COLOR_TEXT_WHITE);

    if (sysinfo) {
        char time_buf[16];
        if (sysinfo->time_str[0] != '\0') {
            strncpy(time_buf, sysinfo->time_str, sizeof(time_buf) - 1);
            time_buf[sizeof(time_buf) - 1] = '\0';
        } else {
            time_t rawtime;
            time(&rawtime);
            struct tm *ti = localtime(&rawtime);
            if (ti) {
                strftime(time_buf, sizeof(time_buf), "%H:%M", ti);
            } else {
                strcpy(time_buf, "--:--");
            }
        }
        float time_x = SWITCH_SCREEN_W - 90.0f;
        switch_draw_text(time_x, 15.0f, SWITCH_COLOR_TEXT_MUTED, 0.90f, time_buf);

        if (sysinfo->battery_percent >= 0) {
            float bat_x = time_x - 130.0f;
            char bat_str[32];
            snprintf(bat_str, sizeof(bat_str), "%d%%", sysinfo->battery_percent);

            unsigned int bat_col = sysinfo->is_charging ? SWITCH_COLOR_SUCCESS : (sysinfo->battery_percent < 20 ? SWITCH_COLOR_DANGER : SWITCH_COLOR_TEXT_WHITE);
            switch_draw_rounded_rect_outline(bat_x, 14.0f, 32.0f, 18.0f, 3.0f, 1.5f, SWITCH_COLOR_TEXT_MUTED);
            SDL_Rect tip = { (Sint16)(bat_x + 32.0f), 19, 3, 8 };
            SDL_FillRect(prSDLScreen, &tip, to_sdl_color(SWITCH_COLOR_TEXT_MUTED));

            float fill_w = 26.0f * ((float)sysinfo->battery_percent / 100.0f);
            if (fill_w > 0.0f) {
                switch_draw_rounded_rect(bat_x + 3.0f, 17.0f, fill_w, 12.0f, 2.0f, bat_col);
            }
            switch_draw_text(bat_x + 40.0f, 15.0f, bat_col, 0.85f, bat_str);
        }
    }
}

void switch_draw_tab_bar(SwitchGuiTab current_tab, float y)
{
    float tab_w = (float)SWITCH_SCREEN_W / (float)SWITCH_TAB_COUNT;
    float tab_h = 36.0f;
    float tab_scale = 0.85f;

    for (int i = 0; i < SWITCH_TAB_COUNT; i++) {
        float tx = (float)i * tab_w;
        if (i == (int)current_tab) {
            switch_draw_rounded_rect(tx + 4.0f, y + 2.0f, tab_w - 8.0f, tab_h - 4.0f, 4.0f, SWITCH_COLOR_CARD_FOCUSED);
            switch_draw_rounded_rect(tx + 8.0f, y + tab_h - 4.0f, tab_w - 16.0f, 3.0f, 1.5f, SWITCH_COLOR_AMIGA_RED);
            switch_draw_text_centered(tx + (tab_w * 0.5f), y + 7.0f, SWITCH_COLOR_TEXT_WHITE, tab_scale, s_tab_names[i]);
        } else {
            switch_draw_text_centered(tx + (tab_w * 0.5f), y + 7.0f, SWITCH_COLOR_TEXT_MUTED, tab_scale, s_tab_names[i]);
        }
    }
}

void switch_draw_footer(const char *left_hint, const char *right_hint)
{
    SDL_Rect ftr_r = { 0, SWITCH_SCREEN_H - 42, SWITCH_SCREEN_W, 42 };
    SDL_FillRect(prSDLScreen, &ftr_r, to_sdl_color(SWITCH_COLOR_FOOTER));
    switch_draw_rounded_rect_outline(0, SWITCH_SCREEN_H - 42, SWITCH_SCREEN_W, 42, 0.0f, 1.0f, SWITCH_COLOR_CARD_BORDER);

    float btn_y = SWITCH_SCREEN_H - 32.0f;

    if (left_hint && right_hint) {
        switch_draw_text(20.0f, btn_y + 3.0f, SWITCH_COLOR_TEXT_WHITE, 0.85f, left_hint);
        switch_draw_text_right(SWITCH_SCREEN_W - 20.0f, btn_y + 3.0f, SWITCH_COLOR_TEXT_MUTED, 0.85f, right_hint);
        return;
    }

    if (s_active_tab == SWITCH_TAB_LIBRARY) {
        switch_draw_hint_item(20.0f, btn_y, SWITCH_GLYPH_A, "LAUNCH");
        switch_draw_hint_item(130.0f, btn_y, SWITCH_GLYPH_Y, "OPTIONS");
        switch_draw_hint_item(240.0f, btn_y, SWITCH_GLYPH_X, "FILTER");
        switch_draw_hint_item(340.0f, btn_y, SWITCH_GLYPH_MINUS, "FAV");
    } else if (s_active_tab == SWITCH_TAB_WHDLOAD) {
        switch_draw_hint_item(20.0f, btn_y, SWITCH_GLYPH_A, "LAUNCH");
        switch_draw_hint_item(140.0f, btn_y, SWITCH_GLYPH_X, "INSTALL LHA");
        switch_draw_hint_item(290.0f, btn_y, SWITCH_GLYPH_Y, "REBOOT");
    } else {
        switch_draw_hint_item(20.0f, btn_y, SWITCH_GLYPH_A, "SELECT");

        if (s_active_tab == SWITCH_TAB_FLOPPY) {
            switch_draw_hint_item(130.0f, btn_y, SWITCH_GLYPH_Y, "EJECT");
            switch_draw_hint_item(230.0f, btn_y, SWITCH_GLYPH_X, "REBOOT");
        } else if (s_active_tab == SWITCH_TAB_HARD_DISK) {
            switch_draw_hint_item(130.0f, btn_y, SWITCH_GLYPH_Y, "EJECT");
            switch_draw_hint_item(230.0f, btn_y, SWITCH_GLYPH_X, "HDF TOOL");
        } else if (s_active_tab == SWITCH_TAB_SAVESTATES) {
            switch_draw_hint_item(130.0f, btn_y, SWITCH_GLYPH_X, "LOAD");
        }
    }

    switch_draw_hint_item(420.0f, btn_y, SWITCH_GLYPH_PLUS, "START / RESUME");
    switch_draw_hint_item(790.0f, btn_y, SWITCH_GLYPH_ZL, "");
    switch_draw_hint_item(835.0f, btn_y, SWITCH_GLYPH_ZR, "TAB");
}

void switch_draw_button_item_custom(float x, float y, float w, float h, const char *title, const char *subtitle, const char *badge, unsigned int badge_col, bool focused, bool active)
{
    switch_draw_card(x, y, w, h, focused, active);

    char title_buf[128];
    float max_title_w = badge ? (w - 180.0f) : (w - 40.0f);
    switch_truncate_text(title, max_title_w, 0.95f, title_buf, sizeof(title_buf));

    bool has_sub = (subtitle != NULL && subtitle[0] != '\0');
    float text_y = has_sub ? (y + (h * 0.5f) - 13.0f) : (y + (h - 14.0f) * 0.5f);
    unsigned int title_col = focused ? SWITCH_COLOR_TEXT_WHITE : RGBA8(220, 230, 245, 255);
    switch_draw_text(x + 16.0f, text_y, title_col, 0.95f, title_buf);

    if (has_sub) {
        char sub_buf[256];
        float sub_max_w = badge ? (w - 40.0f - 140.0f) : (w - 40.0f);
        switch_truncate_text(subtitle, sub_max_w, 0.72f, sub_buf, sizeof(sub_buf));
        float sub_y = y + (h * 0.5f) + 5.0f;
        switch_draw_text(x + 16.0f, sub_y, SWITCH_COLOR_TEXT_MUTED, 0.72f, sub_buf);
    }

    if (badge) {
        int bw = switch_get_text_width(0.80f, badge) + 14;
        float badge_y = y + (h - 22.0f) * 0.5f;
        switch_draw_badge(x + w - (float)bw - 16.0f, badge_y, badge, badge_col, SWITCH_COLOR_TEXT_WHITE);
    }
}

void switch_draw_button_item(float x, float y, float w, float h, const char *title, const char *subtitle, const char *badge, bool focused, bool active)
{
    unsigned int badge_col = focused ? SWITCH_COLOR_AMIGA_BLUE : RGBA8(40, 52, 75, 255);
    switch_draw_button_item_custom(x, y, w, h, title, subtitle, badge, badge_col, focused, active);
}

int switch_list_visible_rows(float start_y, float item_h, float gap)
{
    float available = SWITCH_LIST_BOTTOM_Y - start_y;
    if (available < item_h)
        return 1;
    int rows = (int)((available + gap) / (item_h + gap));
    if (rows < 1)
        rows = 1;
    while (rows > 1) {
        float used = (float)rows * item_h + (float)(rows - 1) * gap;
        if (start_y + used <= SWITCH_LIST_BOTTOM_Y)
            break;
        rows--;
    }
    return rows;
}

void switch_draw_list_page_indicator(int selected_item, int total_items, int visible_items)
{
    if (total_items <= visible_items)
        return;
    char page_buf[24];
    snprintf(page_buf, sizeof(page_buf), "%d / %d", selected_item + 1, total_items);
    switch_draw_text_right(SWITCH_SCREEN_W - 20.0f, SWITCH_LIST_BOTTOM_Y - 18.0f, SWITCH_COLOR_TEXT_MUTED, 0.80f, page_buf);
}

void switch_draw_selector_item(float x, float y, float w, float h, const char *title, const char *current_value, bool focused)
{
    switch_draw_card(x, y, w, h, focused, false);
    float text_y = y + (h - 14.0f) * 0.5f;

    char title_buf[128];
    switch_truncate_text(title, w * 0.50f, 0.95f, title_buf, sizeof(title_buf));
    int title_w = switch_get_text_width(0.95f, title_buf);
    switch_draw_text(x + 16.0f, text_y, focused ? SWITCH_COLOR_TEXT_WHITE : RGBA8(220, 230, 245, 255), 0.95f, title_buf);

    char value_buf[128];
    char val_str[128];
    const char *value = current_value ? current_value : "None";
    float max_val_w = w - (float)title_w - (focused ? 80.0f : 50.0f);
    if (max_val_w < 120.0f) max_val_w = 120.0f;
    switch_truncate_text(value, max_val_w, focused ? 0.95f : 0.90f, value_buf, sizeof(value_buf));

    if (focused) {
        snprintf(val_str, sizeof(val_str), "<  %s  >", value_buf);
        switch_draw_text_right(x + w - 16.0f, text_y, SWITCH_COLOR_FOCUS_BORDER, 0.95f, val_str);
    } else {
        snprintf(val_str, sizeof(val_str), "%s", value_buf);
        switch_draw_text_right(x + w - 16.0f, text_y, SWITCH_COLOR_TEXT_MUTED, 0.90f, val_str);
    }
}

void switch_draw_switch_item(float x, float y, float w, float h, const char *title, bool enabled, bool focused)
{
    switch_draw_card(x, y, w, h, focused, false);
    float text_y = y + (h - 14.0f) * 0.5f;
    switch_draw_text(x + 16.0f, text_y, focused ? SWITCH_COLOR_TEXT_WHITE : RGBA8(220, 230, 245, 255), 0.95f, title);

    float sw_w = 48.0f;
    float sw_h = 24.0f;
    float sw_x = x + w - sw_w - 18.0f;
    float sw_y = y + (h - sw_h) * 0.5f;

    unsigned int track_col = enabled ? SWITCH_COLOR_SUCCESS : RGBA8(45, 55, 75, 255);
    switch_draw_rounded_rect(sw_x, sw_y, sw_w, sw_h, 6.0f, track_col);

    float knob_x = enabled ? (sw_x + sw_w - 20.0f) : (sw_x + 4.0f);
    SDL_Rect knob = { (Sint16)knob_x, (Sint16)(sw_y + 4.0f), 16, 16 };
    SDL_FillRect(prSDLScreen, &knob, to_sdl_color(SWITCH_COLOR_TEXT_WHITE));
}

void switch_draw_slider_item(float x, float y, float w, float h, const char *title, int val, int min, int max, const char *suffix, bool focused)
{
    switch_draw_card(x, y, w, h, focused, false);

    char label_buf[128];
    snprintf(label_buf, sizeof(label_buf), "%s: %d%s", title, val, suffix ? suffix : "");
    switch_draw_text(x + 16.0f, y + 8.0f, focused ? SWITCH_COLOR_TEXT_WHITE : RGBA8(220, 230, 245, 255), 0.90f, label_buf);

    float bar_x = x + 16.0f;
    float bar_y = y + 28.0f;
    float bar_w = w - 32.0f;
    float bar_h = 8.0f;

    float progress = (float)(val - min) / (float)(max - min);
    if (progress < 0.0f) progress = 0.0f;
    if (progress > 1.0f) progress = 1.0f;

    switch_draw_rounded_rect(bar_x, bar_y, bar_w, bar_h, 4.0f, RGBA8(40, 50, 70, 255));
    unsigned int fill_col = focused ? SWITCH_COLOR_AMIGA_RED : SWITCH_COLOR_AMIGA_BLUE;
    switch_draw_rounded_rect(bar_x, bar_y, bar_w * progress, bar_h, 4.0f, fill_col);
}

static void switch_draw_text_f(float x, float y, unsigned int color, float scale, const char *text)
{
    if (!prSDLScreen || !text || text[0] == '\0') return;

    if (ttf_ensure_loaded()) {
        switch_draw_text_ttf((float)(int)(x + 0.5f), (float)(int)(y + 0.5f), color, scale, text);
        return;
    }

    Uint32 sdl_col = to_sdl_color(color);
    float factor = scale * 2.0f;
    int dot_w = (int)ceilf(factor);
    int dot_h = dot_w;
    if (dot_w < 2) dot_w = 2;
    if (dot_h < 2) dot_h = 2;

    float cur_x = x;
    for (int idx = 0; text[idx] != '\0'; idx++) {
        unsigned char c = (unsigned char)text[idx];
        if (c == '\n') {
            cur_x = x;
            y += 10.0f * factor + 4.0f;
            continue;
        }
        if (c >= 32 && c <= 126) {
            const unsigned char *glyph = s_font_8x8[c - 32];
            int char_w = s_char_widths[c - 32];
            for (int r = 0; r < 8; r++) {
                unsigned char row = glyph[r];
                if (!row) continue;
                int row_y = (int)(y + (float)r * factor);
                for (int col = 0; col < 8; col++) {
                    if (row & (0x80 >> col)) {
                        SDL_Rect p = {
                            (Sint16)(int)(cur_x + (float)col * factor),
                            (Sint16)row_y,
                            (Uint16)dot_w,
                            (Uint16)dot_h
                        };
                        SDL_FillRect(prSDLScreen, &p, sdl_col);
                    }
                }
            }
            cur_x += ceilf((float)(char_w + 1) * factor);
        } else {
            cur_x += ceilf(7.0f * factor);
        }
    }
}

static void switch_draw_boing_ball_3d(float cx, float cy, float radius, float rot_x, float rot_y)
{
    if (!prSDLScreen || radius < 2.0f) return;

    int size = (int)(radius * 2.0f) + 4;
    if (!s_boing3d_surf || s_boing3d_surf->w != size || s_boing3d_surf->h != size) {
        if (s_boing3d_surf)
            SDL_FreeSurface(s_boing3d_surf);
        s_boing3d_surf = SDL_CreateRGBSurface(SDL_SWSURFACE, size, size, 32,
            0x000000FF, 0x0000FF00, 0x00FF0000, 0xFF000000);
    }
    if (!s_boing3d_surf)
        return;

    SDL_Surface *surf = s_boing3d_surf;
    SDL_LockSurface(surf);
    int pitch = surf->pitch / 4;
    Uint32 *pix = (Uint32 *)surf->pixels;

    float r = radius;
    float center = (float)size * 0.5f;
    float cosx = cosf(rot_x), sinx = sinf(rot_x);
    float cosy = cosf(rot_y), siny = sinf(rot_y);

    for (int row = 0; row < size; row++) {
        for (int col = 0; col < size; col++) {
            float nx = ((float)col - center) / r;
            float ny = ((float)row - center) / r;
            float nz2 = 1.0f - nx * nx - ny * ny;
            if (nz2 < 0.0f) {
                pix[row * pitch + col] = SDL_MapRGBA(surf->format, 0, 0, 0, 0);
                continue;
            }
            float nz = sqrtf(nz2);

            float x1 = nx * cosy + nz * siny;
            float z1 = -nx * siny + nz * cosy;
            float y1 = ny;
            float y2 = y1 * cosx - z1 * sinx;
            float z2 = y1 * sinx + z1 * cosx;
            float x2 = x1;

            float u = (fabsf(x2) < 1e-5f && fabsf(z2) < 1e-5f) ? 0.5f : (atan2f(z2, x2) / 6.2831853f + 0.5f);
            float y2_clamped = y2 < -1.0f ? -1.0f : (y2 > 1.0f ? 1.0f : y2);
            float v = asinf(y2_clamped) / 3.14159265f + 0.5f;
            int cu = (int)(u * 4.0f) & 1;
            int cv = (int)(v * 4.0f) & 1;
            bool is_red = ((cu + cv) & 1) != 0;

            float shade = nx * -0.35f + ny * -0.45f + nz * 0.82f;
            if (shade < 0.15f) shade = 0.15f;
            if (shade > 1.0f) shade = 1.0f;

            if (is_red)
                pix[row * pitch + col] = SDL_MapRGBA(surf->format, (Uint8)(229 * shade), (Uint8)(37 * shade), (Uint8)(33 * shade), 255);
            else
                pix[row * pitch + col] = SDL_MapRGBA(surf->format, (Uint8)(238 * shade), (Uint8)(238 * shade), (Uint8)(240 * shade), 255);
        }
    }

    SDL_UnlockSurface(surf);

    SDL_Rect dst = {
        (Sint16)(int)(cx - center),
        (Sint16)(int)(cy - center),
        (Uint16)size,
        (Uint16)size
    };
    SDL_BlitSurface(surf, NULL, prSDLScreen, &dst);
}

typedef enum {
    CR_EMPTY = 0,
    CR_TITLE,
    CR_SUBTITLE,
    CR_TEXT,
    CR_DIM,
    CR_LINK,
    CR_SECTION,
    CR_RED
} CreditStyle;

typedef struct {
    const char *text;
    CreditStyle style;
} CreditLine;

void switch_show_about_box(void)
{
    static const CreditLine credits[] = {
        { "AmigaNexus Switch", CR_TITLE },
        { "Version 1.0 - Amiga Vision Edition for Nintendo Switch", CR_SUBTITLE },
        { "An exclusive no-tab cyber game launcher powered by", CR_DIM },
        { "the full UAE4ALL2 HD core with WHDLoad, HDF, IPF and CD32.", CR_TEXT },
        { "Includes hardware-accurate Auto Screen & Lottes/Crisis GLSL shaders.", CR_TEXT },
        { "", CR_EMPTY },
        { "=====  WHDLoad & Media Engine  =====", CR_SECTION },
        { "WHDLoad by Bert Jahn (Wepl) - www.whdload.de", CR_LINK },
        { "Game packages & patches: aminet.net", CR_LINK },
        { "", CR_EMPTY },
        { "=====  Hardware Tribute  =====", CR_SECTION },
        { "Jay Miner - father of the Amiga chipset", CR_RED },
        { "Dave Needle - Amiga chipset co-designer", CR_RED },
        { "RJ Mical - system software & creator of the Boing Ball", CR_RED },
        { "", CR_EMPTY },
        { "=====  Core Emulator Authors  =====", CR_SECTION },
        { "Chui, john4p, TomB, notaz, Bernd Schneider, Toni Wilen,", CR_TEXT },
        { "Pickle, smoku, AnotherGuest, finkel, Lubomyr, pelya", CR_TEXT },
        { "theheroGAC - UAE4ALL2 HD architecture & Switch port", CR_TEXT },
        { "Cpasjuste & rsn8887 - SDL port, Switch work & shader support", CR_TEXT },
        { "Timothy Lottes, aliaspider, Andrea Mazzoleni - CRT & Scale2x filters", CR_TEXT },
        { "The devkitPro / libnx Team and all Amiga fans", CR_TEXT },
        { "", CR_EMPTY },
        { "Enjoy AmigaNexus on Nintendo Switch!", CR_RED }
    };
    const int total_lines = (int)(sizeof(credits) / sizeof(credits[0]));
    const float line_h = 27.0f;
    const float content_h = (float)total_lines * line_h;

    float scroll = 0.0f;
    float speed = 1.0f;
    int paused = 0;
    int frame_count = 0;
    int hold_counter = 0;
    float rot_x = 0.0f, rot_y = 0.0f;

    SwitchInputState input;
    memset(&input, 0, sizeof(input));
    switch_gui_init();

    while (1) {
        switch_gui_update_input(&input);
        frame_count++;

        if (frame_count > 6 && (input.pressed & (SWITCH_BTN_B | SWITCH_BTN_A | SWITCH_BTN_PLUS)))
            break;

        if (input.pressed & SWITCH_BTN_X)
            paused = !paused;

        bool up_held = (input.held & SWITCH_BTN_UP) != 0;
        bool down_held = (input.held & SWITCH_BTN_DOWN) != 0;
        if (input.pressed & SWITCH_BTN_UP)
            speed -= 0.5f;
        if (input.pressed & SWITCH_BTN_DOWN)
            speed += 0.5f;
        if (up_held || down_held) {
            hold_counter++;
            if ((hold_counter & 3) == 0) {
                if (up_held) speed -= 0.25f;
                if (down_held) speed += 0.25f;
            }
        } else {
            hold_counter = 0;
            if (speed < 1.0f) speed += 0.25f;
            else if (speed > 1.0f) speed -= 0.25f;
        }
        if (speed < -5.0f) speed = -5.0f;
        if (speed > 8.0f) speed = 8.0f;

        if (!paused && speed != 0.0f) {
            scroll += speed;
            if (scroll >= content_h) scroll -= content_h;
            if (scroll < 0.0f) scroll += content_h;
        }

        SDL_FillRect(prSDLScreen, NULL, to_sdl_color(SWITCH_COLOR_OVERLAY_BG));
        float dx = 24.0f;
        float dy = 14.0f;
        float dw = SWITCH_SCREEN_W - 48.0f;
        float dh = SWITCH_SCREEN_H - 28.0f;
        switch_draw_card_custom(dx, dy, dw, dh, SWITCH_COLOR_HEADER, SWITCH_COLOR_CYAN);

        rot_x += 0.045f;
        rot_y += 0.065f;
        switch_draw_boing_ball_3d(dx + 46.0f, dy + 40.0f, 24.0f, rot_x, rot_y);
        switch_draw_text(dx + 92.0f, dy + 20.0f, SWITCH_COLOR_CYAN_BRIGHT, 1.15f, "AmigaNexus Switch");
        switch_draw_text(dx + 92.0f, dy + 44.0f, SWITCH_COLOR_AMIGA_ORANGE, 0.85f, "Amiga Vision Launcher - Credits");

        switch_draw_rounded_rect_outline(dx + 16.0f, dy + 76.0f, dw - 32.0f, 1.0f, 0.0f, 1.0f, SWITCH_COLOR_CYAN_DIM);

        float area_top = dy + 90.0f;
        float area_bottom = dy + dh - 44.0f;
        for (int i = 0; i < total_lines; i++) {
            float y = area_top + (float)i * line_h - scroll;
            if (y < area_top - line_h || y > area_bottom)
                continue;

            const CreditLine *line = &credits[i];
            if (line->style == CR_EMPTY)
                continue;

            float scale;
            unsigned int color;
            switch (line->style) {
                case CR_TITLE:    scale = 1.00f; color = SWITCH_COLOR_AMIGA_RED; break;
                case CR_SUBTITLE: scale = 0.80f; color = SWITCH_COLOR_AMIGA_ORANGE; break;
                case CR_SECTION:  scale = 0.85f; color = SWITCH_COLOR_AMIGA_ORANGE; break;
                case CR_LINK:     scale = 0.75f; color = SWITCH_COLOR_AMIGA_BLUE; break;
                case CR_DIM:      scale = 0.75f; color = SWITCH_COLOR_TEXT_MUTED; break;
                case CR_RED:      scale = 0.78f; color = SWITCH_COLOR_AMIGA_RED; break;
                default:          scale = 0.78f; color = SWITCH_COLOR_TEXT_WHITE; break;
            }

            float cx = SWITCH_SCREEN_W * 0.5f;
            float x = cx - (float)switch_get_text_width(scale, line->text) * 0.5f;
            switch_draw_text_f(x, y, color, scale, line->text);
        }

        char footer[96];
        if (paused)
            snprintf(footer, sizeof(footer), "X RESUME   %d%%   B / A / + CLOSE", (int)(speed * 100.0f));
        else
            snprintf(footer, sizeof(footer), "UP REWIND  DOWN ACCELERATE  X PAUSE  B / A / + CLOSE");
        switch_draw_text_centered(SWITCH_SCREEN_W * 0.5f, SWITCH_SCREEN_H - 32.0f,
            paused ? SWITCH_COLOR_AMIGA_ORANGE : SWITCH_COLOR_TEXT_MUTED, 0.72f, footer);

        SDL_Flip(prSDLScreen);
        SDL_Delay(16);
    }
}

void switch_show_message_box(const char *title, const char *message, const char *btn_label)
{
    switch_gui_init();
    SwitchInputState input;
    memset(&input, 0, sizeof(input));
    int frame_count = 0;

    while (1) {
        switch_gui_update_input(&input);
        frame_count++;

        if (frame_count > 6 && ((input.pressed & (SWITCH_BTN_A | SWITCH_BTN_B | SWITCH_BTN_PLUS)) || input.touch_tap))
            break;

        SDL_FillRect(prSDLScreen, NULL, to_sdl_color(SWITCH_COLOR_OVERLAY_BG));

        float dw = 640.0f, dh = 270.0f;
        float dx = (SWITCH_SCREEN_W - dw) * 0.5f;
        float dy = (SWITCH_SCREEN_H - dh) * 0.5f;
        switch_draw_card_custom(dx, dy, dw, dh, SWITCH_COLOR_HEADER, SWITCH_COLOR_CYAN);

        switch_draw_text_centered(dx + (dw * 0.5f), dy + 22.0f, SWITCH_COLOR_CYAN_BRIGHT, 1.10f, title ? title : "Message");
        switch_draw_text_wrapped(dx + 30.0f, dy + 70.0f, dw - 60.0f, SWITCH_COLOR_TEXT_WHITE, 0.90f, message ? message : "");

        float bw = 180.0f, bh = 38.0f;
        float bx = dx + (dw - bw) * 0.5f;
        float by = dy + dh - 54.0f;
        switch_draw_rounded_rect(bx, by, bw, bh, 4.0f, RGBA8(14, 58, 96, 255));
        switch_draw_rounded_rect_outline(bx, by, bw, bh, 4.0f, 1.5f, SWITCH_COLOR_CYAN);

        char clean_label[64];
        const char *source_label = btn_label ? btn_label : "OK";
        strncpy(clean_label, source_label, sizeof(clean_label) - 1);
        clean_label[sizeof(clean_label) - 1] = '\0';
        char *paren = strchr(clean_label, '(');
        if (paren) *paren = '\0';
        size_t label_len = strlen(clean_label);
        while (label_len > 0 && clean_label[label_len - 1] == ' ')
            clean_label[--label_len] = '\0';
        switch_draw_button_glyph(bx + 28.0f, by + 8.0f, SWITCH_GLYPH_A);
        switch_draw_text(bx + 62.0f, by + 11.0f, SWITCH_COLOR_TEXT_WHITE, 0.95f, clean_label);

        SDL_Flip(prSDLScreen);
        SDL_Delay(16);
    }
}

static float glyph_clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
static float glyph_smoothstep(float e0, float e1, float x)
{
    float t = glyph_clamp01((x - e0) / (e1 - e0));
    return t * t * (3.0f - 2.0f * t);
}
static float sd_segment(float px, float py, float ax, float ay, float bx, float by)
{
    float pax = px - ax, pay = py - ay;
    float bax = bx - ax, bay = by - ay;
    float denom = bax * bax + bay * bay;
    float h = denom > 0.0001f ? glyph_clamp01((pax * bax + pay * bay) / denom) : 0.0f;
    float dx = pax - bax * h, dy = pay - bay * h;
    return sqrtf(dx * dx + dy * dy);
}
static void mix_rgba(float *r, float *g, float *b, float *a, float nr, float ng, float nb, float na)
{
    float k = glyph_clamp01(na);
    *r = *r * (1.0f - k) + nr * k;
    *g = *g * (1.0f - k) + ng * k;
    *b = *b * (1.0f - k) + nb * k;
    *a = *a * (1.0f - k) + k;
}

static SDL_Surface *build_rom_chip_surface(void)
{
    if (s_rom_chip_surf)
        return s_rom_chip_surf;

    const int w = 68;
    const int h = 68;
    SDL_Surface *surf = SDL_CreateRGBSurface(SDL_SWSURFACE, w, h, 32,
        0x000000FF, 0x0000FF00, 0x00FF0000, 0xFF000000);
    if (!surf)
        return NULL;

    Uint32 *pixels = (Uint32 *)surf->pixels;
    int pitch_px = surf->pitch / 4;

    for (int py = 0; py < h; py++) {
        for (int px = 0; px < w; px++) {
            float x = (float)px + 0.5f;
            float y = (float)py + 0.5f;
            float r = 0.0f, g = 0.0f, b = 0.0f, a = 0.0f;

            for (int p = 0; p < 5; p++) {
                float p_pos = 19.0f + (float)p * 7.5f;

                float dl = sd_segment(x, y, 7.5f, p_pos, 15.0f, p_pos) - 2.0f;
                mix_rgba(&r, &g, &b, &a, 240.0f, 180.0f, 65.0f, 1.0f - glyph_smoothstep(-0.6f, 0.6f, dl));
                float dr = sd_segment(x, y, 53.0f, p_pos, 60.5f, p_pos) - 2.0f;
                mix_rgba(&r, &g, &b, &a, 240.0f, 180.0f, 65.0f, 1.0f - glyph_smoothstep(-0.6f, 0.6f, dr));
                float dt = sd_segment(x, y, p_pos, 7.5f, p_pos, 15.0f) - 2.0f;
                mix_rgba(&r, &g, &b, &a, 240.0f, 180.0f, 65.0f, 1.0f - glyph_smoothstep(-0.6f, 0.6f, dt));
                float db = sd_segment(x, y, p_pos, 53.0f, p_pos, 60.5f) - 2.0f;
                mix_rgba(&r, &g, &b, &a, 240.0f, 180.0f, 65.0f, 1.0f - glyph_smoothstep(-0.6f, 0.6f, db));
            }

            float dx_b = fabsf(x - 34.0f) - 20.5f;
            float dy_b = fabsf(y - 34.0f) - 20.5f;
            float d_body = sqrtf(fmaxf(dx_b, 0.0f) * fmaxf(dx_b, 0.0f) + fmaxf(dy_b, 0.0f) * fmaxf(dy_b, 0.0f))
                         + fminf(fmaxf(dx_b, dy_b), 0.0f) - 4.0f;
            float body_a = 1.0f - glyph_smoothstep(-0.65f, 0.65f, d_body);
            if (body_a > 0.0f) {
                float grad = glyph_clamp01((y - 13.0f) / 42.0f);
                mix_rgba(&r, &g, &b, &a, 34.0f - 14.0f * grad, 48.0f - 18.0f * grad, 78.0f - 24.0f * grad, body_a);

                float dx_i = fabsf(x - 34.0f) - 13.5f;
                float dy_i = fabsf(y - 34.0f) - 13.5f;
                float d_in = fmaxf(dx_i, dy_i);
                float in_a = (1.0f - glyph_smoothstep(-0.6f, 0.6f, d_in)) * body_a;
                mix_rgba(&r, &g, &b, &a, 14.0f, 24.0f, 44.0f, in_a);

                float d_notch = sqrtf((x - 34.0f) * (x - 34.0f) + (y - 15.0f) * (y - 15.0f)) - 4.2f;
                float notch_a = (1.0f - glyph_smoothstep(-0.6f, 0.6f, d_notch)) * body_a;
                mix_rgba(&r, &g, &b, &a, 10.0f, 16.0f, 28.0f, notch_a);

                float d_dot = sqrtf((x - 21.0f) * (x - 21.0f) + (y - 51.0f) * (y - 51.0f)) - 1.8f;
                float dot_a = (1.0f - glyph_smoothstep(-0.5f, 0.5f, d_dot)) * body_a;
                mix_rgba(&r, &g, &b, &a, 245.0f, 178.0f, 52.0f, dot_a);

                float d_rim = fabsf(d_body + 0.6f);
                float rim_a = (1.0f - glyph_smoothstep(0.15f, 0.95f, d_rim)) * body_a * 0.85f;
                mix_rgba(&r, &g, &b, &a, 80.0f, 192.0f, 245.0f, rim_a);
            }

            float bx = 52.5f, by = 52.5f;
            float d_bshad = sqrtf((x - bx) * (x - bx) + (y - by - 1.2f) * (y - by - 1.2f)) - 12.2f;
            mix_rgba(&r, &g, &b, &a, 0.0f, 0.0f, 0.0f, (1.0f - glyph_smoothstep(-1.5f, 2.0f, d_bshad)) * 0.5f);

            float d_badge = sqrtf((x - bx) * (x - bx) + (y - by) * (y - by)) - 11.2f;
            float b_a = 1.0f - glyph_smoothstep(-0.7f, 0.7f, d_badge);
            if (b_a > 0.0f) {
                float bg_grad = glyph_clamp01((y - (by - 11.0f)) / 22.0f);
                mix_rgba(&r, &g, &b, &a, 238.0f - 45.0f * bg_grad, 58.0f - 18.0f * bg_grad, 68.0f - 18.0f * bg_grad, b_a);

                float d_bring = fabsf(d_badge + 0.8f);
                mix_rgba(&r, &g, &b, &a, 255.0f, 210.0f, 214.0f, (1.0f - glyph_smoothstep(0.2f, 0.9f, d_bring)) * b_a * 0.9f);

                float d_excl1 = sd_segment(x, y, bx, by - 5.4f, bx, by + 1.0f) - 1.45f;
                float d_excl2 = sqrtf((x - bx) * (x - bx) + (y - (by + 4.8f)) * (y - (by + 4.8f))) - 1.65f;
                float d_excl = d_excl1 < d_excl2 ? d_excl1 : d_excl2;
                mix_rgba(&r, &g, &b, &a, 255.0f, 255.0f, 255.0f, (1.0f - glyph_smoothstep(-0.55f, 0.55f, d_excl)) * b_a);
            }

            Uint8 ir = (Uint8)(r < 0.0f ? 0 : (r > 255.0f ? 255 : r + 0.5f));
            Uint8 ig = (Uint8)(g < 0.0f ? 0 : (g > 255.0f ? 255 : g + 0.5f));
            Uint8 ib = (Uint8)(b < 0.0f ? 0 : (b > 255.0f ? 255 : b + 0.5f));
            Uint8 ia = (Uint8)(a <= 0.0f ? 0 : (a >= 1.0f ? 255 : a * 255.0f + 0.5f));
            pixels[py * pitch_px + px] = SDL_MapRGBA(surf->format, ir, ig, ib, ia);
        }
    }

    s_rom_chip_surf = surf;
    return s_rom_chip_surf;
}

int switch_show_kickstart_missing_box(const char *subtitle, const char *required_hint, int highlight_model)
{
    switch_gui_init();
    SwitchInputState input;
    memset(&input, 0, sizeof(input));
    switch_gui_update_input(&input);
    input.prev_pad = input.pad;
    input.pressed = 0;

    int choice = 1;
    int frame_count = 0;

    typedef struct {
        const char *tag;
        const char *model;
        const char *roms;
        unsigned int accent;
    } KickstartRef;

    static const KickstartRef refs[6] = {
        { "A500", "Amiga 500 / 2000 (KS 1.3)", "kick13.rom  /  kick34005.A500", (unsigned int)RGBA8(245, 158, 11, 255) },
        { "A500+", "Amiga 500+ (KS 2.04)", "kick20.rom  /  kick37175.A500", (unsigned int)RGBA8(56, 189, 248, 255) },
        { "A600", "Amiga 600 (KS 2.05 / 3.1)", "kick37350.A600  /  kick40063.A600", (unsigned int)RGBA8(168, 85, 247, 255) },
        { "A1200", "Amiga 1200 AGA (KS 3.1)", "kick31.rom  /  kick40068.A1200", (unsigned int)RGBA8(34, 197, 94, 255) },
        { "CD32", "Amiga CD32 (BIOS + Ext)", "kick40060.CD32  +  .ext", (unsigned int)RGBA8(239, 68, 68, 255) },
        { "CUSTOM", "CDTV / Custom Kickstart", "kick34005.CDTV  /  kickcustom.rom", (unsigned int)RGBA8(99, 102, 241, 255) }
    };

    const char *sub_line = (subtitle && subtitle[0]) ? subtitle : "Compatible Amiga Kickstart BIOS file was not found.";
    const char *req_line = (required_hint && required_hint[0]) ? required_hint : "Any supported Kickstart ROM";
    SDL_Surface *chip = build_rom_chip_surface();

    float dw = 840.0f, dh = 468.0f;
    float dx = (SWITCH_SCREEN_W - dw) * 0.5f;
    float dy = (SWITCH_SCREEN_H - dh) * 0.5f;
    float by = dy + dh - 56.0f;
    float bh = 40.0f;
    float close_w = 196.0f;
    float browse_w = 256.0f;
    float gap_b = 24.0f;
    float start_bx = dx + (dw - (close_w + browse_w + gap_b)) * 0.5f;
    float br_x = start_bx + close_w + gap_b;

    while (1) {
        switch_gui_update_input(&input);
        frame_count++;

        if (frame_count > 6) {
            if (input.pressed & (SWITCH_BTN_LEFT | SWITCH_BTN_RIGHT))
                choice = 1 - choice;
            if (input.pressed & SWITCH_BTN_B)
                return 0;

            bool tap_close = input.touch_tap &&
                input.touch_x >= start_bx && input.touch_x <= start_bx + close_w &&
                input.touch_y >= by && input.touch_y <= by + bh;
            bool tap_browse = input.touch_tap &&
                input.touch_x >= br_x && input.touch_x <= br_x + browse_w &&
                input.touch_y >= by && input.touch_y <= by + bh;

            if (tap_close || ((input.pressed & (SWITCH_BTN_A | SWITCH_BTN_PLUS)) && choice == 0))
                return 0;

            bool do_browse = tap_browse ||
                             ((input.pressed & SWITCH_BTN_Y) != 0) ||
                             ((input.pressed & SWITCH_BTN_A) != 0 && choice == 1);
            if (do_browse) {
                char rom_path[512];
                rom_path[0] = '\0';
                if (switch_gui_run_browser(rom_path, "./kickstarts", 13) == 1 && rom_path[0] != '\0') {
                    if (uae4all_init_rom(rom_path) != -1) {
                        strncpy(romfile, rom_path, sizeof(romfile) - 1);
                        romfile[sizeof(romfile) - 1] = '\0';
                        strncpy(custom_kickrom, rom_path, sizeof(custom_kickrom) - 1);
                        custom_kickrom[sizeof(custom_kickrom) - 1] = '\0';
                        if (highlight_model == 4 || kickstart == 6) {
                            kickstart = 6;
                            if (switch_set_kickstart(6, 1))
                                return 1;
                        } else {
                            kickstart = 4;
                            kickstart_warning = 0;
                            return 1;
                        }
                    } else {
                        switch_show_message_box("Invalid Kickstart", "Selected file could not be loaded as an Amiga Kickstart ROM.", "OK (A)");
                    }
                }
                switch_gui_update_input(&input);
                input.prev_pad = input.pad;
                input.pressed = 0;
                continue;
            }
        }

        SDL_FillRect(prSDLScreen, NULL, to_sdl_color(RGBA8(2, 5, 12, 245)));

        switch_draw_rounded_rect(dx - 3.0f, dy - 3.0f, dw + 6.0f, dh + 6.0f, 6.0f, RGBA8(40, 196, 255, 55));
        switch_draw_rounded_rect(dx, dy, dw, dh, 4.0f, RGBA8(6, 12, 24, 255));
        switch_draw_rounded_rect_outline(dx, dy, dw, dh, 4.0f, 1.5f, SWITCH_COLOR_CYAN);

        switch_draw_rounded_rect(dx + 2.0f, dy + 2.0f, dw - 4.0f, 84.0f, 3.0f, RGBA8(10, 20, 40, 255));
        switch_draw_rounded_rect(dx + 2.0f, dy + 2.0f, 6.0f, 84.0f, 2.0f, SWITCH_COLOR_CYAN_BRIGHT);
        SDL_Rect hdr_div = { (Sint16)(dx + 14.0f), (Sint16)(dy + 86.0f), (Uint16)(dw - 28.0f), 1 };
        SDL_FillRect(prSDLScreen, &hdr_div, to_sdl_color(SWITCH_COLOR_CYAN_DIM));

        if (chip) {
            SDL_Rect dst_chip = { (Sint16)(dx + 22.0f), (Sint16)(dy + 10.0f), 0, 0 };
            SDL_BlitSurface(chip, NULL, prSDLScreen, &dst_chip);
        }

        const char *alert_badge = (highlight_model == 4) ? "CD32 BIOS REQUIRED" : "SYSTEM BIOS ALERT";
        switch_draw_badge(dx + 106.0f, dy + 16.0f, alert_badge, SWITCH_COLOR_AMIGA_RED, SWITCH_COLOR_TEXT_WHITE);
        switch_draw_text(dx + 286.0f, dy + 17.0f, SWITCH_COLOR_TEXT_WHITE, 1.18f, "KICKSTART ROM MISSING");
        switch_draw_text_right(dx + dw - 24.0f, dy + 20.0f, SWITCH_COLOR_CYAN, 0.78f, "AMIGA SYSTEM ROM");

        char sub_buf[140];
        switch_truncate_text(sub_line, dw - 134.0f, 0.88f, sub_buf, sizeof(sub_buf));
        switch_draw_text(dx + 106.0f, dy + 50.0f, RGBA8(210, 224, 245, 255), 0.88f, sub_buf);

        float px = dx + 22.0f;
        float py = dy + 98.0f;
        float pw = dw - 44.0f;
        float ph = 46.0f;
        switch_draw_rounded_rect(px, py, pw, ph, 4.0f, RGBA8(10, 20, 38, 255));
        switch_draw_rounded_rect_outline(px, py, pw, ph, 4.0f, 1.0f, SWITCH_COLOR_CYAN_DIM);
        switch_draw_rounded_rect(px, py + 4.0f, 4.0f, ph - 8.0f, 1.0f, SWITCH_COLOR_CYAN);
        switch_draw_badge(px + 14.0f, py + 12.0f, "COPY TO", SWITCH_COLOR_CYAN, SWITCH_COLOR_TEXT_DARK);
        switch_draw_text(px + 94.0f, py + 14.0f, SWITCH_COLOR_AMIGA_ORANGE, 0.84f, "./kickstarts/  or  ./data/kickstarts/");

        char req_buf[64];
        switch_truncate_text(req_line, 240.0f, 0.80f, req_buf, sizeof(req_buf));
        switch_draw_badge(px + pw - (float)switch_get_text_width(0.80f, req_buf) - 28.0f, py + 12.0f,
            req_buf, RGBA8(20, 44, 72, 255), SWITCH_COLOR_TEXT_WHITE);

        switch_draw_text(px + 2.0f, dy + 154.0f, SWITCH_COLOR_TEXT_MUTED, 0.76f, "SUPPORTED KICKSTART ROM IMAGES BY MODEL:");

        float col_w = (pw - 14.0f) * 0.5f;
        float row_h = 64.0f;
        float grid_y = dy + 174.0f;

        for (int m = 0; m < 6; m++) {
            int col = m % 2;
            int row = m / 2;
            float cx = px + (float)col * (col_w + 14.0f);
            float cy = grid_y + (float)row * (row_h + 9.0f);
            bool active = (m == highlight_model);

            unsigned int cbg = active ? RGBA8(14, 34, 62, 255) : RGBA8(9, 17, 32, 255);
            unsigned int cbdr = active ? refs[m].accent : SWITCH_COLOR_CYAN_DIM;
            switch_draw_rounded_rect(cx, cy, col_w, row_h, 4.0f, cbg);
            switch_draw_rounded_rect_outline(cx, cy, col_w, row_h, 4.0f, active ? 1.5f : 1.0f, cbdr);
            switch_draw_rounded_rect(cx, cy + 5.0f, 4.0f, row_h - 10.0f, 1.0f, refs[m].accent);

            switch_draw_badge(cx + 12.0f, cy + 8.0f, refs[m].tag, refs[m].accent, SWITCH_COLOR_TEXT_DARK);
            switch_draw_text(cx + 88.0f, cy + 10.0f, SWITCH_COLOR_TEXT_WHITE, 0.82f, refs[m].model);
            switch_draw_text(cx + 14.0f, cy + 37.0f, active ? SWITCH_COLOR_CYAN_BRIGHT : SWITCH_COLOR_TEXT_MUTED, 0.78f, refs[m].roms);
        }

        switch_draw_rounded_rect(start_bx, by, close_w, bh, 4.0f,
            choice == 0 ? SWITCH_COLOR_AMIGA_RED : RGBA8(16, 28, 48, 255));
        switch_draw_rounded_rect_outline(start_bx, by, close_w, bh, 4.0f, 1.0f,
            choice == 0 ? SWITCH_COLOR_TEXT_WHITE : SWITCH_COLOR_CYAN_DIM);
        switch_draw_button_glyph(start_bx + 18.0f, by + 9.0f, SWITCH_GLYPH_B);
        switch_draw_text(start_bx + 54.0f, by + 11.0f, SWITCH_COLOR_TEXT_WHITE, 0.90f, "Close");

        switch_draw_rounded_rect(br_x, by, browse_w, bh, 4.0f,
            choice == 1 ? SWITCH_COLOR_CYAN : RGBA8(14, 42, 72, 255));
        switch_draw_rounded_rect_outline(br_x, by, browse_w, bh, 4.0f, 1.5f,
            choice == 1 ? SWITCH_COLOR_TEXT_WHITE : SWITCH_COLOR_CYAN);
        switch_draw_button_glyph(br_x + 18.0f, by + 9.0f, SWITCH_GLYPH_Y);
        switch_draw_text(br_x + 54.0f, by + 11.0f,
            choice == 1 ? SWITCH_COLOR_TEXT_DARK : SWITCH_COLOR_TEXT_WHITE, 0.90f, "Browse ROMs...");

        SDL_Flip(prSDLScreen);
        SDL_Delay(16);
    }
    return 0;
}

void switch_gui_draw_progress(const char *title, const char *subtitle, float fraction, const char *item_name)
{
    switch_gui_init();
    if (fraction < 0.0f) fraction = 0.0f;
    if (fraction > 1.0f) fraction = 1.0f;

    SDL_FillRect(prSDLScreen, NULL, to_sdl_color(SWITCH_COLOR_OVERLAY_BG));

    float dw = 640.0f, dh = 240.0f;
    float dx = (SWITCH_SCREEN_W - dw) * 0.5f;
    float dy = (SWITCH_SCREEN_H - dh) * 0.5f;
    switch_draw_card_custom(dx, dy, dw, dh, SWITCH_COLOR_HEADER, SWITCH_COLOR_CYAN);

    switch_draw_text_centered(dx + (dw * 0.5f), dy + 22.0f, SWITCH_COLOR_CYAN_BRIGHT, 1.10f, title ? title : "Processing...");
    switch_draw_text(dx + 30.0f, dy + 66.0f, SWITCH_COLOR_TEXT_WHITE, 0.95f, subtitle ? subtitle : "");

    float bar_x = dx + 30.0f;
    float bar_y = dy + 105.0f;
    float bar_w = dw - 60.0f;
    float bar_h = 24.0f;

    switch_draw_rounded_rect(bar_x, bar_y, bar_w, bar_h, 3.0f, SWITCH_COLOR_CYAN_DIM);
    switch_draw_rounded_rect(bar_x + 1.0f, bar_y + 1.0f, bar_w - 2.0f, bar_h - 2.0f, 2.0f, SWITCH_COLOR_BG);

    float fill_w = (bar_w - 4.0f) * fraction;
    if (fill_w > 0.0f) {
        switch_draw_rounded_rect(bar_x + 2.0f, bar_y + 2.0f, fill_w, bar_h - 4.0f, 2.0f, SWITCH_COLOR_CYAN);
    }

    if (item_name && item_name[0]) {
        char item_buf[80];
        switch_truncate_text(item_name, dw - 60.0f, 0.80f, item_buf, sizeof(item_buf));
        switch_draw_text(dx + 30.0f, dy + 145.0f, SWITCH_COLOR_TEXT_MUTED, 0.80f, item_buf);
    }

    SDL_Flip(prSDLScreen);
}

void switch_gui_show_launch_loading(const char *game_name)
{
    if (!prSDLScreen) return;
    switch_gui_init();
    SDL_SetVideoModeScaling(0, 0, SWITCH_SCREEN_W, SWITCH_SCREEN_H);
    SDL_SetVideoModeBilinear(1);

    const char *title = "AMIGANEXUS LAUNCHING...";
    const char *sub = (game_name && game_name[0]) ? game_name : "Starting Amiga Hardware...";

    float dw = 580.0f, dh = 180.0f;
    float dx = (SWITCH_SCREEN_W - dw) * 0.5f;
    float dy = (SWITCH_SCREEN_H - dh) * 0.5f;
    float bar_x = dx + 36.0f;
    float bar_y = dy + 114.0f;
    float bar_w = dw - 72.0f;
    float bar_h = 18.0f;

    for (int flip = 0; flip < 3; flip++) {
        SDL_FillRect(prSDLScreen, NULL, to_sdl_color(SWITCH_COLOR_BG));
        switch_draw_card_custom(dx, dy, dw, dh, SWITCH_COLOR_HEADER, SWITCH_COLOR_CYAN);
        switch_draw_text_centered(dx + (dw * 0.5f), dy + 24.0f, SWITCH_COLOR_CYAN_BRIGHT, 1.15f, title);
        switch_draw_text_centered(dx + (dw * 0.5f), dy + 68.0f, SWITCH_COLOR_TEXT_WHITE, 1.00f, sub);

        switch_draw_rounded_rect(bar_x, bar_y, bar_w, bar_h, 3.0f, SWITCH_COLOR_CYAN_DIM);
        switch_draw_rounded_rect(bar_x + 1.0f, bar_y + 1.0f, bar_w - 2.0f, bar_h - 2.0f, 2.0f, SWITCH_COLOR_BG);
        switch_draw_rounded_rect(bar_x + 2.0f, bar_y + 2.0f, bar_w - 4.0f, bar_h - 4.0f, 2.0f, SWITCH_COLOR_CYAN);

        SDL_Flip(prSDLScreen);
    }
}

bool switch_show_confirm_box(const char *title, const char *message, const char *yes_label, const char *no_label)
{
    if (title && strcmp(title, "About") == 0) {
        switch_show_about_box();
        return false;
    }
    if (title && strcmp(title, "Exit") == 0)
        return true;

    switch_gui_init();
    SwitchInputState input;
    memset(&input, 0, sizeof(input));
    int choice = 0;
    int frame_count = 0;

    while (1) {
        switch_gui_update_input(&input);
        frame_count++;

        if (frame_count > 6) {
            if (input.pressed & (SWITCH_BTN_LEFT | SWITCH_BTN_RIGHT))
                choice = 1 - choice;
            if (input.pressed & SWITCH_BTN_A)
                return (choice == 0);
            if (input.pressed & SWITCH_BTN_B)
                return false;
        }

        SDL_FillRect(prSDLScreen, NULL, to_sdl_color(SWITCH_COLOR_OVERLAY_BG));

        float dw = 640.0f, dh = 270.0f;
        float dx = (SWITCH_SCREEN_W - dw) * 0.5f;
        float dy = (SWITCH_SCREEN_H - dh) * 0.5f;
        switch_draw_card_custom(dx, dy, dw, dh, SWITCH_COLOR_HEADER, SWITCH_COLOR_CYAN);

        switch_draw_text_centered(dx + (dw * 0.5f), dy + 22.0f, SWITCH_COLOR_CYAN_BRIGHT, 1.10f, title ? title : "Confirm");
        switch_draw_text_wrapped(dx + 30.0f, dy + 70.0f, dw - 60.0f, SWITCH_COLOR_TEXT_WHITE, 0.90f, message ? message : "");

        float bh = 38.0f;
        float by = dy + dh - 54.0f;

        char yes_text[64], no_text[64];
        const char *src_yes = yes_label ? yes_label : "Yes";
        const char *src_no = no_label ? no_label : "No";
        strncpy(yes_text, src_yes, sizeof(yes_text) - 1);
        yes_text[sizeof(yes_text) - 1] = '\0';
        strncpy(no_text, src_no, sizeof(no_text) - 1);
        no_text[sizeof(no_text) - 1] = '\0';
        char *paren = strchr(yes_text, '(');
        if (paren) *paren = '\0';
        paren = strchr(no_text, '(');
        if (paren) *paren = '\0';
        size_t label_len = strlen(yes_text);
        while (label_len > 0 && yes_text[label_len - 1] == ' ')
            yes_text[--label_len] = '\0';
        label_len = strlen(no_text);
        while (label_len > 0 && no_text[label_len - 1] == ' ')
            no_text[--label_len] = '\0';

        float yes_w = 62.0f + (float)switch_get_text_width(0.95f, yes_text) + 18.0f;
        float no_w = 62.0f + (float)switch_get_text_width(0.95f, no_text) + 18.0f;
        if (yes_w < 140.0f) yes_w = 140.0f;
        if (no_w < 140.0f) no_w = 140.0f;
        float btn_gap = 24.0f;
        float b1_x = dx + ((dw - (yes_w + btn_gap + no_w)) * 0.5f);
        float b2_x = b1_x + yes_w + btn_gap;

        switch_draw_rounded_rect(b1_x, by, yes_w, bh, 4.0f, choice == 0 ? SWITCH_COLOR_CYAN : SWITCH_COLOR_CARD);
        switch_draw_rounded_rect_outline(b1_x, by, yes_w, bh, 4.0f, 1.0f, choice == 0 ? SWITCH_COLOR_TEXT_WHITE : SWITCH_COLOR_CYAN_DIM);
        switch_draw_button_glyph(b1_x + 24.0f, by + 8.0f, SWITCH_GLYPH_A);
        switch_draw_text(b1_x + 62.0f, by + 11.0f, choice == 0 ? SWITCH_COLOR_TEXT_DARK : SWITCH_COLOR_TEXT_WHITE, 0.95f, yes_text);

        switch_draw_rounded_rect(b2_x, by, no_w, bh, 4.0f, choice == 1 ? SWITCH_COLOR_AMIGA_RED : SWITCH_COLOR_CARD);
        switch_draw_rounded_rect_outline(b2_x, by, no_w, bh, 4.0f, 1.0f, choice == 1 ? SWITCH_COLOR_TEXT_WHITE : SWITCH_COLOR_CYAN_DIM);
        switch_draw_button_glyph(b2_x + 24.0f, by + 8.0f, SWITCH_GLYPH_B);
        switch_draw_text(b2_x + 62.0f, by + 11.0f, SWITCH_COLOR_TEXT_WHITE, 0.95f, no_text);

        SDL_Flip(prSDLScreen);
        SDL_Delay(16);
    }
    return false;
}

int switch_show_choice4_box(const char *title, const char *message, const char *b1_label, const char *b2_label, const char *b3_label, const char *b4_label)
{
    switch_gui_init();
    SwitchInputState input;
    memset(&input, 0, sizeof(input));
    int choice = 0;
    int frame_count = 0;
    int count = b4_label ? 4 : 3;

    char t1[64], t2[64], t3[64], t4[64];
    strncpy(t1, b1_label ? b1_label : "Option 1", sizeof(t1) - 1);
    t1[sizeof(t1) - 1] = '\0';
    strncpy(t2, b2_label ? b2_label : "Option 2", sizeof(t2) - 1);
    t2[sizeof(t2) - 1] = '\0';
    if (count == 4) {
        strncpy(t3, b3_label ? b3_label : "Option 3", sizeof(t3) - 1);
        t3[sizeof(t3) - 1] = '\0';
        strncpy(t4, b4_label ? b4_label : "Cancel", sizeof(t4) - 1);
        t4[sizeof(t4) - 1] = '\0';
    } else {
        strncpy(t3, b3_label ? b3_label : "Cancel", sizeof(t3) - 1);
        t3[sizeof(t3) - 1] = '\0';
        t4[0] = '\0';
    }

    char *p = strchr(t1, '(');
    if (p) *p = '\0';
    p = strchr(t2, '(');
    if (p) *p = '\0';
    p = strchr(t3, '(');
    if (p) *p = '\0';
    p = strchr(t4, '(');
    if (p) *p = '\0';

    size_t l = strlen(t1);
    while (l > 0 && t1[l - 1] == ' ') t1[--l] = '\0';
    l = strlen(t2);
    while (l > 0 && t2[l - 1] == ' ') t2[--l] = '\0';
    l = strlen(t3);
    while (l > 0 && t3[l - 1] == ' ') t3[--l] = '\0';
    l = strlen(t4);
    while (l > 0 && t4[l - 1] == ' ') t4[--l] = '\0';

    while (1) {
        switch_gui_update_input(&input);
        frame_count++;

        if (frame_count > 6) {
            if (input.pressed & SWITCH_BTN_LEFT)
                choice = (choice + count - 1) % count;
            if (input.pressed & SWITCH_BTN_RIGHT)
                choice = (choice + 1) % count;
            if (input.pressed & SWITCH_BTN_A) {
                if (count == 4) {
                    if (choice == 0) return 1;
                    if (choice == 1) return 2;
                    if (choice == 2) return 3;
                    return 0;
                } else {
                    if (choice == 0) return 1;
                    if (choice == 1) return 2;
                    return 0;
                }
            }
            if (input.pressed & SWITCH_BTN_Y)
                return 2;
            if (count == 4 && (input.pressed & SWITCH_BTN_X))
                return 3;
            if (input.pressed & SWITCH_BTN_B)
                return 0;
        }

        SDL_FillRect(prSDLScreen, NULL, to_sdl_color(SWITCH_COLOR_OVERLAY_BG));

        float dw = 780.0f, dh = 270.0f;
        float dx = (SWITCH_SCREEN_W - dw) * 0.5f;
        float dy = (SWITCH_SCREEN_H - dh) * 0.5f;
        switch_draw_card_custom(dx, dy, dw, dh, SWITCH_COLOR_HEADER, SWITCH_COLOR_CYAN);

        switch_draw_text_centered(dx + (dw * 0.5f), dy + 22.0f, SWITCH_COLOR_CYAN_BRIGHT, 1.10f, title ? title : "Choice");
        switch_draw_text_wrapped(dx + 30.0f, dy + 70.0f, dw - 60.0f, SWITCH_COLOR_TEXT_WHITE, 0.90f, message ? message : "");

        float bh = 38.0f;
        float by = dy + dh - 54.0f;
        float gap = count == 4 ? 12.0f : 16.0f;
        float scale = count == 4 ? 0.78f : 0.85f;

        float w1 = 50.0f + (float)switch_get_text_width(scale, t1) + 16.0f;
        float w2 = 50.0f + (float)switch_get_text_width(scale, t2) + 16.0f;
        float w3 = 50.0f + (float)switch_get_text_width(scale, t3) + 16.0f;
        float w4 = count == 4 ? (50.0f + (float)switch_get_text_width(scale, t4) + 16.0f) : 0.0f;

        if (count == 4) {
            if (w1 < 140.0f) w1 = 140.0f;
            if (w2 < 140.0f) w2 = 140.0f;
            if (w3 < 95.0f) w3 = 95.0f;
            if (w4 < 120.0f) w4 = 120.0f;
        } else {
            if (w1 < 160.0f) w1 = 160.0f;
            if (w2 < 160.0f) w2 = 160.0f;
            if (w3 < 120.0f) w3 = 120.0f;
        }

        float total_w = w1 + w2 + w3 + (count == 4 ? (w4 + gap * 3.0f) : (gap * 2.0f));
        float b1_x = dx + ((dw - total_w) * 0.5f);
        float b2_x = b1_x + w1 + gap;
        float b3_x = b2_x + w2 + gap;
        float b4_x = count == 4 ? (b3_x + w3 + gap) : 0.0f;

        switch_draw_rounded_rect(b1_x, by, w1, bh, 4.0f, choice == 0 ? SWITCH_COLOR_CYAN : SWITCH_COLOR_CARD);
        switch_draw_rounded_rect_outline(b1_x, by, w1, bh, 4.0f, 1.0f, choice == 0 ? SWITCH_COLOR_TEXT_WHITE : SWITCH_COLOR_CYAN_DIM);
        switch_draw_button_glyph(b1_x + 14.0f, by + 8.0f, SWITCH_GLYPH_A);
        switch_draw_text(b1_x + 44.0f, by + 11.0f, choice == 0 ? SWITCH_COLOR_TEXT_DARK : SWITCH_COLOR_TEXT_WHITE, scale, t1);

        switch_draw_rounded_rect(b2_x, by, w2, bh, 4.0f, choice == 1 ? SWITCH_COLOR_CYAN : SWITCH_COLOR_CARD);
        switch_draw_rounded_rect_outline(b2_x, by, w2, bh, 4.0f, 1.0f, choice == 1 ? SWITCH_COLOR_TEXT_WHITE : SWITCH_COLOR_CYAN_DIM);
        switch_draw_button_glyph(b2_x + 14.0f, by + 8.0f, SWITCH_GLYPH_Y);
        switch_draw_text(b2_x + 44.0f, by + 11.0f, choice == 1 ? SWITCH_COLOR_TEXT_DARK : SWITCH_COLOR_TEXT_WHITE, scale, t2);

        if (count == 4) {
            switch_draw_rounded_rect(b3_x, by, w3, bh, 4.0f, choice == 2 ? SWITCH_COLOR_CYAN : SWITCH_COLOR_CARD);
            switch_draw_rounded_rect_outline(b3_x, by, w3, bh, 4.0f, 1.0f, choice == 2 ? SWITCH_COLOR_TEXT_WHITE : SWITCH_COLOR_CYAN_DIM);
            switch_draw_button_glyph(b3_x + 14.0f, by + 8.0f, SWITCH_GLYPH_X);
            switch_draw_text(b3_x + 44.0f, by + 11.0f, choice == 2 ? SWITCH_COLOR_TEXT_DARK : SWITCH_COLOR_TEXT_WHITE, scale, t3);

            switch_draw_rounded_rect(b4_x, by, w4, bh, 4.0f, choice == 3 ? SWITCH_COLOR_AMIGA_RED : SWITCH_COLOR_CARD);
            switch_draw_rounded_rect_outline(b4_x, by, w4, bh, 4.0f, 1.0f, choice == 3 ? SWITCH_COLOR_TEXT_WHITE : SWITCH_COLOR_CYAN_DIM);
            switch_draw_button_glyph(b4_x + 14.0f, by + 8.0f, SWITCH_GLYPH_B);
            switch_draw_text(b4_x + 44.0f, by + 11.0f, SWITCH_COLOR_TEXT_WHITE, scale, t4);
        } else {
            switch_draw_rounded_rect(b3_x, by, w3, bh, 4.0f, choice == 2 ? SWITCH_COLOR_AMIGA_RED : SWITCH_COLOR_CARD);
            switch_draw_rounded_rect_outline(b3_x, by, w3, bh, 4.0f, 1.0f, choice == 2 ? SWITCH_COLOR_TEXT_WHITE : SWITCH_COLOR_CYAN_DIM);
            switch_draw_button_glyph(b3_x + 14.0f, by + 8.0f, SWITCH_GLYPH_B);
            switch_draw_text(b3_x + 44.0f, by + 11.0f, SWITCH_COLOR_TEXT_WHITE, scale, t3);
        }

        SDL_Flip(prSDLScreen);
        SDL_Delay(16);
    }
    return 0;
}

int switch_show_choice3_box(const char *title, const char *message, const char *b1_label, const char *b2_label, const char *b3_label)
{
    return switch_show_choice4_box(title, message, b1_label, b2_label, b3_label, NULL);
}

int switch_show_disk_swap_dialog(const char *disk_title, int current_model)
{
    switch_gui_init();
    SwitchInputState input;
    memset(&input, 0, sizeof(input));
    int choice = 0;
    int model = (current_model >= 0 && current_model <= 2) ? current_model : 0;
    int frame_count = 0;

    while (1) {
        switch_gui_update_input(&input);
        frame_count++;

        if (frame_count > 6) {
            if (input.pressed & (SWITCH_BTN_LEFT | SWITCH_BTN_UP)) {
                choice = (choice + 2) % 3;
            }
            if (input.pressed & (SWITCH_BTN_RIGHT | SWITCH_BTN_DOWN)) {
                choice = (choice + 1) % 3;
            }
            if (input.pressed & (SWITCH_BTN_X | SWITCH_BTN_ZL | SWITCH_BTN_ZR)) {
                model = (model + 1) % 3;
            }
            if (input.pressed & SWITCH_BTN_A) {
                int res = 0;
                if (choice == 0) res = 2 + model;
                else if (choice == 1) res = 1;
                else res = 0;
                while (1) {
                    switch_gui_update_input(&input);
                    if (!(input.pad.buttons & (SWITCH_BTN_A | SWITCH_BTN_B | SWITCH_BTN_X | SWITCH_BTN_Y)))
                        break;
                    SDL_Delay(10);
                }
                return res;
            }
            if (input.pressed & SWITCH_BTN_B) {
                while (1) {
                    switch_gui_update_input(&input);
                    if (!(input.pad.buttons & (SWITCH_BTN_A | SWITCH_BTN_B | SWITCH_BTN_X | SWITCH_BTN_Y)))
                        break;
                    SDL_Delay(10);
                }
                return 0;
            }
        }

        SDL_FillRect(prSDLScreen, NULL, to_sdl_color(SWITCH_COLOR_OVERLAY_BG));

        float dw = 660.0f, dh = 270.0f;
        float dx = (SWITCH_SCREEN_W - dw) * 0.5f;
        float dy = (SWITCH_SCREEN_H - dh) * 0.5f;
        switch_draw_card_custom(dx, dy, dw, dh, SWITCH_COLOR_HEADER, SWITCH_COLOR_CYAN);

        switch_draw_text_centered(dx + (dw * 0.5f), dy + 22.0f, SWITCH_COLOR_CYAN_BRIGHT, 1.12f, "Floppy Disk Selection");
        char msg[256];
        snprintf(msg, sizeof(msg), "\"%s\"\n\nEmulation is currently running. Select an action for DF0:", disk_title ? disk_title : "Disk");
        switch_draw_text_wrapped(dx + 30.0f, dy + 62.0f, dw - 60.0f, SWITCH_COLOR_TEXT_WHITE, 0.86f, msg);

        switch_draw_button_glyph(dx + 36.0f, dy + 138.0f, SWITCH_GLYPH_X);
        switch_draw_text(dx + 66.0f, dy + 141.0f, SWITCH_COLOR_TEXT_DIM, 0.82f, "Amiga Model:");
        const char *mname = (model == 2) ? "A1200 (AGA 3.1)" : ((model == 1) ? "A600 (ECS 2.05)" : "A500 (OCS 1.3)");
        switch_draw_badge(dx + 180.0f, dy + 137.0f, mname, SWITCH_COLOR_AMIGA_ORANGE, RGBA8(20, 24, 34, 255));

        float bw = 186.0f, bh = 38.0f;
        float gap = 16.0f;
        float total_bw = 3.0f * bw + 2.0f * gap;
        float start_bx = dx + (dw - total_bw) * 0.5f;
        float by = dy + dh - 56.0f;

        float b0_x = start_bx;
        switch_draw_rounded_rect(b0_x, by, bw, bh, 4.0f, choice == 0 ? SWITCH_COLOR_CYAN : SWITCH_COLOR_CARD);
        switch_draw_rounded_rect_outline(b0_x, by, bw, bh, 4.0f, 1.0f, choice == 0 ? SWITCH_COLOR_TEXT_WHITE : SWITCH_COLOR_CYAN_DIM);
        float b0_w = 28.0f + (float)switch_get_text_width(0.84f, "Insert & Restart");
        float b0_gx = b0_x + (bw - b0_w) * 0.5f;
        switch_draw_button_glyph(b0_gx, by + 8.0f, SWITCH_GLYPH_A);
        switch_draw_text(b0_gx + 28.0f, by + 11.0f, choice == 0 ? SWITCH_COLOR_TEXT_DARK : SWITCH_COLOR_TEXT_WHITE, 0.84f, "Insert & Restart");

        float b1_x = start_bx + bw + gap;
        switch_draw_rounded_rect(b1_x, by, bw, bh, 4.0f, choice == 1 ? SWITCH_COLOR_CYAN : SWITCH_COLOR_CARD);
        switch_draw_rounded_rect_outline(b1_x, by, bw, bh, 4.0f, 1.0f, choice == 1 ? SWITCH_COLOR_TEXT_WHITE : SWITCH_COLOR_CYAN_DIM);
        float b1_w = 28.0f + (float)switch_get_text_width(0.84f, "Hot-Swap Disk");
        float b1_gx = b1_x + (bw - b1_w) * 0.5f;
        switch_draw_button_glyph(b1_gx, by + 8.0f, SWITCH_GLYPH_A);
        switch_draw_text(b1_gx + 28.0f, by + 11.0f, choice == 1 ? SWITCH_COLOR_TEXT_DARK : SWITCH_COLOR_TEXT_WHITE, 0.84f, "Hot-Swap Disk");

        float b2_x = start_bx + 2.0f * (bw + gap);
        switch_draw_rounded_rect(b2_x, by, bw, bh, 4.0f, choice == 2 ? SWITCH_COLOR_AMIGA_RED : SWITCH_COLOR_CARD);
        switch_draw_rounded_rect_outline(b2_x, by, bw, bh, 4.0f, 1.0f, choice == 2 ? SWITCH_COLOR_TEXT_WHITE : SWITCH_COLOR_CYAN_DIM);
        float b2_w = 28.0f + (float)switch_get_text_width(0.84f, "Cancel");
        float b2_gx = b2_x + (bw - b2_w) * 0.5f;
        switch_draw_button_glyph(b2_gx, by + 8.0f, SWITCH_GLYPH_B);
        switch_draw_text(b2_gx + 28.0f, by + 11.0f, SWITCH_COLOR_TEXT_WHITE, 0.84f, "Cancel");

        SDL_Flip(prSDLScreen);
        SDL_Delay(20);
    }
    return 0;
}

int switch_show_library_options_dialog(const char *current_folder)
{
    switch_gui_init();
    SwitchInputState input;
    memset(&input, 0, sizeof(input));
    int choice = 0;
    int frame_count = 0;

    while (1) {
        switch_gui_update_input(&input);
        frame_count++;

        if (frame_count > 6) {
            if (input.pressed & (SWITCH_BTN_LEFT | SWITCH_BTN_UP)) {
                choice = (choice + 4) % 5;
            }
            if (input.pressed & (SWITCH_BTN_RIGHT | SWITCH_BTN_DOWN)) {
                choice = (choice + 1) % 5;
            }
            if (input.pressed & SWITCH_BTN_A) {
                int res = (choice == 4) ? 0 : (choice + 1);
                while (1) {
                    switch_gui_update_input(&input);
                    if (!(input.pad.buttons & (SWITCH_BTN_A | SWITCH_BTN_B | SWITCH_BTN_X | SWITCH_BTN_Y)))
                        break;
                    SDL_Delay(10);
                }
                return res;
            }
            if (input.pressed & (SWITCH_BTN_B | SWITCH_BTN_Y | SWITCH_BTN_PLUS)) {
                while (1) {
                    switch_gui_update_input(&input);
                    if (!(input.pad.buttons & (SWITCH_BTN_A | SWITCH_BTN_B | SWITCH_BTN_X | SWITCH_BTN_Y | SWITCH_BTN_PLUS)))
                        break;
                    SDL_Delay(10);
                }
                return 0;
            }
        }

        SDL_FillRect(prSDLScreen, NULL, to_sdl_color(SWITCH_COLOR_OVERLAY_BG));

        float dw = 880.0f, dh = 270.0f;
        float dx = (SWITCH_SCREEN_W - dw) * 0.5f;
        float dy = (SWITCH_SCREEN_H - dh) * 0.5f;
        switch_draw_card_custom(dx, dy, dw, dh, SWITCH_COLOR_HEADER, SWITCH_COLOR_CYAN);

        switch_draw_text_centered(dx + (dw * 0.5f), dy + 20.0f, SWITCH_COLOR_CYAN_BRIGHT, 1.10f, "AmigaNexus Library Options");

        switch_draw_text(dx + 24.0f, dy + 56.0f, SWITCH_COLOR_TEXT_DIM, 0.74f, "CURRENT ROM DIRECTORY");
        switch_draw_rounded_rect(dx + 24.0f, dy + 76.0f, dw - 48.0f, 32.0f, 4.0f, RGBA8(6, 14, 28, 255));
        switch_draw_rounded_rect_outline(dx + 24.0f, dy + 76.0f, dw - 48.0f, 32.0f, 4.0f, 1.0f, SWITCH_COLOR_CARD_BORDER);
        char folder_buf[256];
        switch_truncate_text((current_folder && current_folder[0]) ? current_folder : "./roms", dw - 72.0f, 0.84f, folder_buf, sizeof(folder_buf));
        switch_draw_text(dx + 36.0f, dy + 83.0f, SWITCH_COLOR_TEXT_WHITE, 0.84f, folder_buf);

        switch_draw_text(dx + 24.0f, dy + 124.0f, SWITCH_COLOR_TEXT_MUTED, 0.82f, "Configure folders, rescan, download boxart, or set a gameplay screenshot as cover:");

        static const char *labels[5] = { "ROM Folder", "Rescan", "DL Cover", "Use Shot", "Cancel" };
        static const unsigned int bcols[5] = {
            (unsigned int)SWITCH_COLOR_AMIGA_BLUE,
            (unsigned int)SWITCH_COLOR_SUCCESS,
            (unsigned int)SWITCH_COLOR_AMIGA_ORANGE,
            (unsigned int)RGBA8(116, 46, 206, 255),
            (unsigned int)SWITCH_COLOR_AMIGA_RED
        };
        float bw = 158.0f, bh = 42.0f, gap = 10.0f;
        float start_bx = dx + (dw - (5.0f * bw + 4.0f * gap)) * 0.5f;
        float by = dy + dh - 64.0f;

        for (int b = 0; b < 5; b++) {
            float bx = start_bx + (float)b * (bw + gap);
            unsigned int bg = (choice == b) ? bcols[b] : SWITCH_COLOR_CARD;
            switch_draw_rounded_rect(bx, by, bw, bh, 5.0f, bg);
            if (choice == b) switch_draw_rounded_rect_outline(bx, by, bw, bh, 5.0f, 2.0f, SWITCH_COLOR_CYAN_BRIGHT);
            else switch_draw_rounded_rect_outline(bx, by, bw, bh, 5.0f, 1.0f, SWITCH_COLOR_CARD_BORDER);
            float lw = 28.0f + (float)switch_get_text_width(0.80f, labels[b]);
            float gx = bx + (bw - lw) * 0.5f;
            switch_draw_button_glyph(gx, by + 10.0f, (b == 4) ? SWITCH_GLYPH_B : SWITCH_GLYPH_A);
            switch_draw_text(gx + 28.0f, by + 12.0f, SWITCH_COLOR_TEXT_WHITE, 0.80f, labels[b]);
        }

        SDL_Flip(prSDLScreen);
        SDL_Delay(20);
    }
    return 0;
}

void switch_draw_boing_ball_icon(float cx, float cy, float radius, float rot_angle)
{
    if (!prSDLScreen || radius < 2.0f) return;

    Uint32 white_col  = to_sdl_color(RGBA8(240, 240, 240, 255));
    Uint32 red_col    = to_sdl_color(SWITCH_COLOR_AMIGA_RED);
    Uint32 border_col = to_sdl_color(RGBA8(16, 20, 30, 255));

    int ri = (int)radius;
    float r2 = (float)ri * (float)ri;

    float r_out = (float)ri + 1.0f;
    float r_out2 = r_out * r_out;
    for (int row = -ri - 1; row <= ri + 1; row++) {
        float chord = sqrtf(r_out2 - (float)(row * row));
        int half = (int)(chord + 0.5f);
        if (half < 0) half = 0;
        SDL_Rect seg = { (Sint16)(cx - half), (Sint16)(cy + row), (Uint16)(half * 2), 1 };
        SDL_FillRect(prSDLScreen, &seg, border_col);
    }

    int grid = (radius > 50.0f) ? 6 : 4;
    float cell = (radius * 2.0f) / (float)grid;
    float rot_offset = fmodf(rot_angle * cell * 2.0f, cell * 2.0f);
    if (rot_offset < 0.0f) rot_offset += cell * 2.0f;

    for (int row = -ri; row <= ri; row++) {
        float chord = sqrtf(r2 - (float)(row * row));
        int half = (int)(chord + 0.5f);
        if (half < 0) half = 0;

        int gy = (int)(((float)row + radius) / cell);
        if (gy < 0) gy = 0;
        if (gy >= grid) gy = grid - 1;

        int col = -half;
        while (col < half) {
            float shift_x = (float)col + radius + rot_offset;
            int gx = (int)(shift_x / cell);

            bool is_red = ((gx + gy) & 1) != 0;

            float next_cell_x = ((float)(gx + 1) * cell) - radius - rot_offset;
            int next_x = (int)(next_cell_x + 0.5f);
            if (next_x > half) next_x = half;
            if (next_x <= col) next_x = col + 1;

            SDL_Rect seg = { (Sint16)(cx + col), (Sint16)(cy + row), (Uint16)(next_x - col), 1 };
            SDL_FillRect(prSDLScreen, &seg, is_red ? red_col : white_col);
            col = next_x;
        }
    }
}


static int s_boot_splash_state = 0;
static int s_boot_splash_frame = 0;
static float s_boot_splash_progress = 0.0f;

void switch_gui_show_boot_splash(const char *stage, float progress)
{
    if (!prSDLScreen || s_boot_splash_state == 2)
        return;

    if (progress > 1.0f) progress = 1.0f;
    if (progress < 0.0f) progress = 0.0f;

    int frames = (s_boot_splash_state == 0 || progress >= 1.0f) ? 8 : 1;
    const float floor_y = 248.0f;
    const float radius = 64.0f;

    for (int f = 0; f < frames; f++) {
        switch_scan_poll_skip();
        if (switch_gui_scan_skip_requested() && progress < 1.0f && s_boot_splash_state != 0)
            break;
        s_boot_splash_frame++;
        s_boot_splash_progress += (progress - s_boot_splash_progress) * ((frames > 1) ? 0.34f : 0.65f);

        const float t = (float)s_boot_splash_frame;
        float phase = fmodf(t * 0.019f, 1.0f);
        float sweep = (phase < 0.5f) ? phase * 2.0f : (1.0f - phase) * 2.0f;
        float cx = 110.0f + sweep * ((float)SWITCH_SCREEN_W - 220.0f);
        float arc = fabsf(sinf(t * 0.085f));
        float cy = floor_y - radius - 104.0f * arc;
        float shadow_w = 132.0f - 48.0f * arc;

        SDL_FillRect(prSDLScreen, NULL, to_sdl_color(SWITCH_COLOR_BG));

        Uint32 grid_col = to_sdl_color(RGBA8(14, 62, 96, 255));
        for (int gx = 0; gx <= SWITCH_SCREEN_W; gx += 64) {
            SDL_Rect vl = { (Sint16)gx, 468, 1, 76 };
            SDL_FillRect(prSDLScreen, &vl, grid_col);
        }
        for (int gy = 468; gy < SWITCH_SCREEN_H; gy += 19) {
            SDL_Rect hl = { 0, (Sint16)gy, SWITCH_SCREEN_W, 1 };
            SDL_FillRect(prSDLScreen, &hl, grid_col);
        }

        switch_draw_rounded_rect_outline(12.0f, 12.0f, SWITCH_SCREEN_W - 24.0f, SWITCH_SCREEN_H - 24.0f, 0.0f, 2.0f, SWITCH_COLOR_CYAN_DIM);

        switch_draw_rounded_rect(cx - (shadow_w * 0.5f), floor_y - 3.0f, shadow_w, 12.0f, 6.0f, RGBA8(6, 18, 32, 255));
        switch_draw_boing_ball_3d(cx, cy, radius, t * 0.045f, t * 0.031f);

        {
            const float logo_scale = 2.00f;
            const float logo_y = 272.0f;
            int logo_w = switch_get_text_width(logo_scale, "AMIGANEXUS");
            int badge_w = switch_get_text_width(0.76f, "VISION HD") + 14;
            float group_x = ((float)SWITCH_SCREEN_W - (float)(logo_w + 12 + badge_w)) * 0.5f;

            switch_draw_text(group_x, logo_y, SWITCH_COLOR_TEXT_WHITE, logo_scale, "AMIGANEXUS");
            switch_draw_badge(group_x + (float)logo_w + 12.0f, logo_y + 6.0f, "VISION HD",
                SWITCH_COLOR_CYAN, SWITCH_COLOR_TEXT_DARK);
        }
        switch_draw_text_centered((float)SWITCH_SCREEN_W * 0.5f, 320.0f, SWITCH_COLOR_CYAN_BRIGHT, 1.00f,
            "Amiga Vision Game Launcher for Nintendo Switch");

        switch_draw_text(180.0f, 366.0f, SWITCH_COLOR_TEXT_FOLDER, 0.85f, stage ? stage : "Starting up");
        char pct_buf[16];
        snprintf(pct_buf, sizeof(pct_buf), "%d%%", (int)(s_boot_splash_progress * 100.0f + 0.5f));
        switch_draw_text_right(780.0f, 366.0f, SWITCH_COLOR_CYAN_BRIGHT, 0.85f, pct_buf);

        switch_draw_rounded_rect(180.0f, 392.0f, 600.0f, 20.0f, 3.0f, SWITCH_COLOR_CYAN);
        switch_draw_rounded_rect(182.0f, 394.0f, 596.0f, 16.0f, 2.0f, SWITCH_COLOR_BG);

        {
            float fill_w = 596.0f * s_boot_splash_progress;
            if (fill_w > 4.0f)
                switch_draw_rounded_rect(182.0f, 394.0f, fill_w, 16.0f, 2.0f, SWITCH_COLOR_CYAN_BRIGHT);
        }

        switch_draw_text_centered((float)SWITCH_SCREEN_W * 0.5f, 430.0f, SWITCH_COLOR_TEXT_DIM, 0.82f,
            "WHDLoad  -  HDF  -  CD32  -  ADF");
        float skip_x = 310.0f;
        switch_draw_hint_item(skip_x, 456.0f, SWITCH_GLYPH_A, "Skip Scan");
        skip_x = switch_hint_item_end_x(skip_x, SWITCH_GLYPH_A, "Skip Scan") + 16.0f;
        switch_draw_hint_item(skip_x, 456.0f, SWITCH_GLYPH_B, "Fast Boot");
        skip_x = switch_hint_item_end_x(skip_x, SWITCH_GLYPH_B, "Fast Boot") + 16.0f;
        switch_draw_hint_item(skip_x, 456.0f, SWITCH_GLYPH_PLUS, "Skip");

        SDL_Flip(prSDLScreen);
        if (frames > 1)
            SDL_Delay(16);
    }

    s_boot_splash_progress = progress;
    s_boot_splash_state = (progress >= 1.0f) ? 2 : 1;
}

void switch_gui_draw_splash_progress(float progress, const char *status_text, float ball_angle, float bounce)
{
    (void)ball_angle;
    (void)bounce;
    switch_gui_show_boot_splash(status_text, progress);
}

void switch_gui_show_splash(void)
{
    switch_gui_show_boot_splash("Checking Kickstart ROMs...", 0.28f);
    switch_library_initial_load();
    if (!switch_gui_scan_skip_requested()) {
        switch_gui_show_boot_splash("Loading game metadata & cache...", 0.72f);
        switch_gui_show_boot_splash("Ready", 1.0f);
    } else {
        s_boot_splash_progress = 1.0f;
        s_boot_splash_state = 2;
        while (switch_gui_scan_skip_requested()) {
            SDL_Delay(10);
        }
    }
}

static bool quick_menu_state_exists(int slot)
{
    extern char *savestate_filename;
    extern char *screenshot_filename;
    int saved = saveMenu_n_savestate;
    saveMenu_n_savestate = slot;
    make_savestate_filenames(savestate_filename, screenshot_filename);
    saveMenu_n_savestate = saved;
    FILE *f = fopen(savestate_filename, "rb");
    if (f) {
        fclose(f);
        return true;
    }
    return false;
}

int run_overlay_switch(void)
{
    if (switch_gui_init() != 0)
        return 1;

    SwitchInputState input;
    SwitchSystemInfo sysinfo;
    static const char *q_titles[14] = {
        "Resume Game",
        "Quick Save",
        "Quick Load",
        "Save Slot (1-5)",
        "Change / Swap Disk",
        "Show Amiga Keyboard",
        "Auto Fit Screen",
        "Picture Style",
        "Fast-Forward Speed",
        "2P Single Joy-Con",
        "Take Screenshot",
        "Save Screen as Boxart",
        "Restart Current Game",
        "Full Menu (Change Game)..."
    };

    const int total_items = 14;
    int selected = 0;
    int prev_auto = mainMenu_displayAuto;
    static int s_quick_slot = 1;
    if (saveMenu_n_savestate >= 1 && saveMenu_n_savestate <= 5)
        s_quick_slot = saveMenu_n_savestate;

    mainMenu_case = MAIN_MENU_CASE_RUN;
    memset(&input, 0, sizeof(input));
    switch_gui_update_input(&input);
    input.prev_pad = input.pad;
    input.pressed = 0;
    memset(&sysinfo, 0, sizeof(sysinfo));
    buttonSelect[0] = 0;
    inside_menu = 1;

    while (1) {
        switch_gui_update_input(&input);
        switch_gui_update_system_info(&sysinfo);

        if (input.pressed & (SWITCH_BTN_B | SWITCH_BTN_PLUS)) {
            mainMenu_case = MAIN_MENU_CASE_RUN;
            break;
        }
        if (input.pressed & SWITCH_BTN_UP) {
            selected--;
            if (selected < 0) selected = total_items - 1;
        }
        if (input.pressed & SWITCH_BTN_DOWN) {
            selected++;
            if (selected >= total_items) selected = 0;
        }

        int dir = 0;
        if (input.pressed & SWITCH_BTN_RIGHT) dir = 1;
        if (input.pressed & SWITCH_BTN_LEFT) dir = -1;

        if (dir != 0) {
            if (selected == 1 || selected == 2 || selected == 3) {
                s_quick_slot += dir;
                if (s_quick_slot < 1) s_quick_slot = 5;
                if (s_quick_slot > 5) s_quick_slot = 1;
                saveMenu_n_savestate = s_quick_slot;
            } else if (selected == 4 && g_m3u.is_active) {
                if (dir < 0) m3u_prev_disk();
                else m3u_next_disk();
            } else if (selected == 6) {
                mainMenu_displayAuto = 1 - mainMenu_displayAuto;
                switch_auto_unblock();
            } else if (selected == 7) {
                mainMenu_shader = switch_shader_cycle(mainMenu_shader, dir);
            } else if (selected == 8) {
                switch_turbo_toggle = !switch_turbo_toggle;
                switch_fast_forward = switch_turbo_toggle;
            } else if (selected == 9) {
                mainMenu_singleJoycons = 1 - mainMenu_singleJoycons;
                update_joycon_mode();
                switch_osd_show(mainMenu_singleJoycons ? "SINGLE JOY-CON (2P) ON" : "SINGLE JOY-CON (2P) OFF", 2000);
            }
        }

        if ((input.pressed & SWITCH_BTN_Y) && selected == 4 && !cdrom_is_cd32_mode()) {
            char tmp_df[256];
            strcpy(tmp_df, uae4all_image_file0);
            strcpy(uae4all_image_file0, uae4all_image_file1);
            strcpy(uae4all_image_file1, tmp_df);
            gui_update();
            switch_osd_show("SWAPPED DF0 <-> DF1", 1800);
            mainMenu_case = MAIN_MENU_CASE_RUN;
            break;
        }

        if (input.pressed & SWITCH_BTN_A) {
            extern char *savestate_filename;
            extern char *screenshot_filename;
            if (selected == 0) {
                mainMenu_case = MAIN_MENU_CASE_RUN;
                break;
            } else if (selected == 1) {
                saveMenu_n_savestate = s_quick_slot;
                make_savestate_filenames(savestate_filename, screenshot_filename);
                savestate_state = STATE_DOSAVE;
                char msg[64];
                snprintf(msg, sizeof(msg), "QUICK SAVE -> SLOT %d", s_quick_slot);
                switch_osd_show(msg, 2000);
                mainMenu_case = MAIN_MENU_CASE_RUN;
                break;
            } else if (selected == 2) {
                saveMenu_n_savestate = s_quick_slot;
                make_savestate_filenames(savestate_filename, screenshot_filename);
                FILE *state_file = fopen(savestate_filename, "rb");
                if (state_file) {
                    fclose(state_file);
                    savestate_state = STATE_DORESTORE;
                    char msg[64];
                    snprintf(msg, sizeof(msg), "QUICK LOAD <- SLOT %d", s_quick_slot);
                    switch_osd_show(msg, 2000);
                    mainMenu_case = MAIN_MENU_CASE_RUN;
                    break;
                } else {
                    switch_show_message_box("Quick Load", "No save state found in this slot yet.", "OK (A)");
                }
            } else if (selected == 3) {
                s_quick_slot = (s_quick_slot % 5) + 1;
                saveMenu_n_savestate = s_quick_slot;
            } else if (selected == 4) {
                if (g_m3u.is_active) {
                    m3u_next_disk();
                    mainMenu_case = MAIN_MENU_CASE_RUN;
                    break;
                } else if (cdrom_is_cd32_mode()) {
                    char new_file[512];
                    new_file[0] = '\0';
                    int res = switch_gui_run_browser(new_file, currentDir[0] ? currentDir : "./roms", 8);
                    input.pressed = 0;
                    if (res == 1 && new_file[0] != '\0' && cdrom_open_image(new_file)) {
                        switch_osd_show("CD32: DISC CHANGED", 1800);
                        mainMenu_case = MAIN_MENU_CASE_RUN;
                        break;
                    }
                } else {
                    char start_dir[300];
                    if (uae4all_image_file0[0] != '\0') {
                        strncpy(start_dir, uae4all_image_file0, sizeof(start_dir) - 1);
                        start_dir[sizeof(start_dir) - 1] = '\0';
                        char *slash = strrchr(start_dir, '/');
                        if (slash && slash > start_dir) *slash = '\0';
                    } else {
                        strncpy(start_dir, currentDir[0] ? currentDir : "./roms", sizeof(start_dir) - 1);
                        start_dir[sizeof(start_dir) - 1] = '\0';
                    }
                    char new_file[512];
                    new_file[0] = '\0';
                    int res = switch_gui_run_browser(new_file, start_dir, 0);
                    input.pressed = 0;
                    if (res == 1 && new_file[0] != '\0') {
                        const char *dot = strrchr(new_file, '.');
                        if (dot && strcasecmp(dot, ".m3u") == 0) {
                            m3u_load(new_file);
                        } else {
                            m3u_clear();
                            strncpy(uae4all_image_file0, new_file, 255);
                            uae4all_image_file0[255] = '\0';
                        }
                        gui_update();
                        switch_osd_show("DF0: DISK INSERTED", 1800);
                        mainMenu_case = MAIN_MENU_CASE_RUN;
                        break;
                    } else if (res == 2) {
                        m3u_clear();
                        uae4all_image_file0[0] = '\0';
                        gui_update();
                    }
                }
            } else if (selected == 5) {
                vkbd_mode = 1;
                mainMenu_case = MAIN_MENU_CASE_RUN;
                break;
            } else if (selected == 6) {
                mainMenu_displayAuto = 1 - mainMenu_displayAuto;
                switch_auto_unblock();
            } else if (selected == 7) {
                mainMenu_shader = switch_shader_cycle(mainMenu_shader, 1);
            } else if (selected == 8) {
                switch_turbo_toggle = !switch_turbo_toggle;
                switch_fast_forward = switch_turbo_toggle;
            } else if (selected == 9) {
                mainMenu_singleJoycons = 1 - mainMenu_singleJoycons;
                update_joycon_mode();
                switch_osd_show(mainMenu_singleJoycons ? "SINGLE JOY-CON (2P) ON" : "SINGLE JOY-CON (2P) OFF", 2000);
            } else if (selected == 10) {
                vita_screenshot_request = 1;
                mainMenu_case = MAIN_MENU_CASE_RUN;
                break;
            } else if (selected == 11) {
                vita_cover_shot_request = 1;
                mainMenu_case = MAIN_MENU_CASE_RUN;
                break;
            } else if (selected == 12) {
                mainMenu_case = MAIN_MENU_CASE_RESET;
                break;
            } else {
                inside_menu = 0;
                switch_gui_shutdown();
                if (mainMenu_displayAuto != prev_auto)
                    update_display();
                switch_gui_set_screen(SWITCH_SCREEN_LIBRARY);
                return run_mainMenu_switch();
            }
        }

        bool slot_has_state = quick_menu_state_exists(s_quick_slot);
        char slot_val[48];
        snprintf(slot_val, sizeof(slot_val), "Slot %d (%s)", s_quick_slot, slot_has_state ? "SAVED" : "EMPTY");
        const char *df0_name = uae4all_image_file0[0] ? (strrchr(uae4all_image_file0, '/') ? strrchr(uae4all_image_file0, '/') + 1 : uae4all_image_file0) : "Empty";
        const char *df1_name = uae4all_image_file1[0] ? (strrchr(uae4all_image_file1, '/') ? strrchr(uae4all_image_file1, '/') + 1 : uae4all_image_file1) : "Empty";

        switch_draw_vision_frame("QUICK");

        for (int i = 0; i < total_items && i < SWITCH_VISION_ROWS; i++) {
            const char *tag = NULL;
            if (i == 0) tag = "RUN";
            else if (i == 1) tag = "SAVE";
            else if (i == 2) tag = "LOAD";
            else if (i == 3) tag = slot_has_state ? "SAVED" : "--";
            else if (i == 4) tag = g_m3u.is_active ? "M3U" : (cdrom_is_cd32_mode() ? "CD32" : "DISK");
            else if (i == 5) tag = "KBD";
            else if (i == 6) tag = mainMenu_displayAuto ? "ON" : "OFF";
            else if (i == 7) tag = "GLSL";
            else if (i == 8) tag = (switch_fast_forward || switch_turbo_toggle) ? "ON" : "OFF";
            else if (i == 9) tag = mainMenu_singleJoycons ? "ON" : "OFF";
            else if (i == 10 || i == 11) tag = "SHOT";
            else if (i == 12) tag = "RST";
            else tag = "MENU";
            switch_draw_vision_row(i, q_titles[i], tag, selected == i, i == 0 || i == 13, false);
        }
        switch_draw_vision_scrollbar(selected, total_items, SWITCH_VISION_ROWS);

        switch_draw_preview_panel_box(NULL);
        switch_draw_boing_ball_icon(SWITCH_PREVIEW_X + SWITCH_PREVIEW_W * 0.5f, SWITCH_PREVIEW_Y + 92.0f, 38.0f, 0.0f);
        switch_draw_text_centered(SWITCH_PREVIEW_X + SWITCH_PREVIEW_W * 0.5f, SWITCH_PREVIEW_Y + 150.0f, SWITCH_COLOR_CYAN_BRIGHT, 1.05f, "QUICK GAME MENU");
        switch_draw_text_centered(SWITCH_PREVIEW_X + SWITCH_PREVIEW_W * 0.5f, SWITCH_PREVIEW_Y + 182.0f, SWITCH_COLOR_TEXT_WHITE, 0.88f, q_titles[selected]);

        switch_draw_vision_side_panel(&sysinfo, "ACTIVE", "QUICK", "Status:", q_titles[selected], true);

        const char *cur_val = "";
        char info_buf[160];
        if (selected == 0) cur_val = "Return to your game";
        else if (selected == 1) { snprintf(info_buf, sizeof(info_buf), "Save progress into Slot %d", s_quick_slot); cur_val = info_buf; }
        else if (selected == 2) { snprintf(info_buf, sizeof(info_buf), "Restore saved game from Slot %d", s_quick_slot); cur_val = info_buf; }
        else if (selected == 3) cur_val = slot_val;
        else if (selected == 4) {
            if (g_m3u.is_active)
                snprintf(info_buf, sizeof(info_buf), "M3U %d/%d (%s) - A: Next, Y: Swap", g_m3u.current_disk + 1, g_m3u.disk_count, g_m3u.disk_names[g_m3u.current_disk]);
            else if (cdrom_is_cd32_mode())
                snprintf(info_buf, sizeof(info_buf), "CD32: %s", current_cd_image[0] ? current_cd_image : "No disc");
            else
                snprintf(info_buf, sizeof(info_buf), "DF0: %s | DF1: %s (Y: Swap)", df0_name, df1_name);
            cur_val = info_buf;
        }
        else if (selected == 5) cur_val = "Open on-screen Amiga keyboard";
        else if (selected == 6) cur_val = mainMenu_displayAuto ? "ON (Automatic Fit)" : "Manual";
        else if (selected == 7) cur_val = switch_shader_label(mainMenu_shader);
        else if (selected == 8) cur_val = (switch_fast_forward || switch_turbo_toggle) ? "Fast-Forward ON" : "Normal Speed";
        else if (selected == 9) cur_val = mainMenu_singleJoycons ? "Enabled (2P Split)" : "Disabled";
        else if (selected == 10) cur_val = "Save PNG image in ./screenshots/";
        else if (selected == 11) cur_val = "Use current screen as Library cover";
        else if (selected == 12) cur_val = "Reboot the current game from start";
        else cur_val = "Open Game Library, Media, Model & Settings";

        switch_draw_vision_info_line(SWITCH_INFO_Y + 8.0f,  "Action:", q_titles[selected], SWITCH_COLOR_TEXT_WHITE);
        switch_draw_vision_info_line(SWITCH_INFO_Y + 32.0f, "Detail:", cur_val, SWITCH_COLOR_CYAN_BRIGHT);
        switch_draw_vision_info_line(SWITCH_INFO_Y + 56.0f, "DF0:", df0_name, SWITCH_COLOR_TEXT_MUTED);
        switch_draw_vision_info_line(SWITCH_INFO_Y + 80.0f, "DF1:", df1_name, SWITCH_COLOR_TEXT_MUTED);
        switch_draw_vision_info_line(SWITCH_INFO_Y + 104.0f, "Style:", switch_shader_label(mainMenu_shader), SWITCH_COLOR_AMIGA_ORANGE);

        switch_draw_info_hints_3(SWITCH_GLYPH_A, "SELECT", SWITCH_GLYPH_B, "RESUME", SWITCH_GLYPH_DPAD, "CHANGE");

        SDL_Flip(prSDLScreen);
        SDL_Delay(16);
    }

    inside_menu = 0;
    switch_gui_shutdown();
    if (mainMenu_displayAuto != prev_auto)
        update_display();
    return (mainMenu_case == MAIN_MENU_CASE_RESET) ? 2 : 1;
}

static int s_config_preserved = 0;

void switch_mark_config_preserved(void)
{
    s_config_preserved = 1;
}

void switch_reset_config_preserved(void)
{
    s_config_preserved = 0;
}

int switch_is_config_preserved(void)
{
    return s_config_preserved;
}

int switch_kickstart_ready(void)
{
    if (romfile[0] == '\0')
        return 0;
    FILE *f = fopen(romfile, "rb");
    if (!f)
        return 0;
    long rom_size = 0;
    if (fseek(f, 0, SEEK_END) == 0)
        rom_size = ftell(f);
    fclose(f);
    if (!switch_kickstart_compatible(romfile, kickstart))
        return 0;
    if (extended_rom_names[kickstart][0] != '\0') {
        if (rom_size > 700000)
            return 1;
        if (extfile[0] == '\0')
            return 0;
        FILE *ef = fopen(extfile, "rb");
        if (!ef)
            return 0;
        fclose(ef);
    }
    return 1;
}

int switch_start_action(void)
{
    if (emulating && !bReloadKickstart) {
        mainMenu_case = MAIN_MENU_CASE_RUN;
        return 1;
    }

    int automatic_media = -1;
    if (mainMenu_whdload_game[0] != '\0')
        automatic_media = 2;
    else if (current_cd_image[0] != '\0' || cdrom_is_inserted)
        automatic_media = 3;
    else if (uae4all_image_file0[0] != '\0' && mainMenu_bootHD == 0)
        automatic_media = 0;
    else if (mainMenu_bootHD == 2 && (uae4all_hard_file0[0] != '\0' || uae4all_hard_file1[0] != '\0' ||
             uae4all_hard_file2[0] != '\0' || uae4all_hard_file3[0] != '\0'))
        automatic_media = 1;
    else if (mainMenu_bootHD == 1 && uae4all_hard_dir[0] != '\0')
        automatic_media = 2;
    else if (uae4all_image_file0[0] != '\0' || uae4all_image_file1[0] != '\0' ||
             uae4all_image_file2[0] != '\0' || uae4all_image_file3[0] != '\0')
        automatic_media = 0;
    else if (uae4all_hard_file0[0] != '\0' || uae4all_hard_file1[0] != '\0' ||
             uae4all_hard_file2[0] != '\0' || uae4all_hard_file3[0] != '\0')
        automatic_media = 1;
    else if (uae4all_hard_dir[0] != '\0')
        automatic_media = 2;

    if ((automatic_media == 1 || automatic_media == 2) && !switch_confirm_eject_for_hard_disk_launch())
        return 0;

    if (automatic_media >= 0 && (!emulating || bReloadKickstart) && !s_config_preserved) {
        ApplyAutomaticGamePreset(automatic_media);
        if (!switch_select_kickstart_with_fallback(kickstart))
            switch_set_kickstart(kickstart, 0);
    }

    if (!switch_kickstart_ready()) {
        if (!switch_set_kickstart(kickstart, 0)) {
            if (!s_config_preserved) {
                static const int fallback_ks[] = { 1, 3, 14, 12, 16, 13, 15, 2, 11, 0, 9, 10, 6, 17, 4, 5, 7, 8 };
                for (int k = 0; k < KICKSTART_ROM_COUNT; k++) {
                    if (switch_kickstart_available(fallback_ks[k])) {
                        kickstart = fallback_ks[k];
                        switch_set_kickstart(kickstart, 1);
                        kickstart_warning = 0;
                        break;
                    }
                }
            }
        }
    }

    if (automatic_media < 0 && !emulating && !s_config_preserved && switch_kickstart_ready()) {
        switch_sync_hardware_for_kickstart(kickstart);
    }

    if (kickstart_warning || !switch_kickstart_ready()) {
        int hl = 0;
        if (kickstart == 1 || kickstart == 14) hl = 0;
        else if (kickstart == 2) hl = 1;
        else if (kickstart == 3 || kickstart == 12 || kickstart == 13 || kickstart == 15) hl = 2;
        else if (kickstart == 4 || kickstart == 5 || kickstart == 16) hl = 3;
        else if (kickstart == 6) hl = 4;
        else hl = 5;
        if (!switch_show_kickstart_missing_box("A required Amiga Kickstart ROM was not found.", NULL, hl)) {
            return 0;
        }
    }

    {
        extern void switch_trace(const char *fmt, ...);
        switch_trace("start_action ks=%d rom='%s' ext='%s' cpu=%d chip=0x%x fastmem=%d bootHD=%d cd=%d cd32=%d auto=%d",
            kickstart, romfile, extfile, mainMenu_CPU_model, mainMenu_chipset,
            mainMenu_fastMemory, mainMenu_bootHD, cdrom_is_inserted, cdrom_is_cd32_mode(), mainMenu_displayAuto);
    }
    mainMenu_case = (emulating && bReloadKickstart) ? MAIN_MENU_CASE_RESET : MAIN_MENU_CASE_RUN;
    return 1;
}

int run_mainMenu_switch(void)
{
    if (switch_gui_init() != 0)
        return 1;

    inside_menu = 1;
    switch_invalidate_kickstart_cache();

    static bool s_splash_shown = false;
    if (!s_splash_shown && !resetOnStartingApp) {
        s_splash_shown = true;
        switch_gui_show_splash();
    }

    SwitchInputState input;
    memset(&input, 0, sizeof(input));
    switch_gui_update_input(&input);
    input.prev_pad = input.pad;
    SwitchSystemInfo sysinfo;
    memset(&sysinfo, 0, sizeof(sysinfo));
    buttonSelect[0] = 0;

    mainMenu_case = -1;

    if (resetOnStartingApp) {
        resetOnStartingApp = false;
        mainMenu_case = MAIN_MENU_CASE_RESET;
    }

    while (1) {
        switch_gui_update_input(&input);
        if (!(input.pad.buttons & (SWITCH_BTN_MINUS | SWITCH_BTN_PLUS)))
            break;
        SDL_Delay(10);
    }
    input.pressed = 0;
    input.held = 0;

    while (mainMenu_case < 0) {
        switch_gui_update_input(&input);
        if (s_save_as_ime_active) {
            char ime_name[100] = "";
            kbdswitch_get((char*)"Save Config As", config_save_as_name ? config_save_as_name : "", sizeof(ime_name) - 1, 0, ime_name);
            if (ime_name[0]) {
                strncpy(s_save_as_ime_name, ime_name, sizeof(s_save_as_ime_name) - 1);
                s_save_as_ime_name[sizeof(s_save_as_ime_name) - 1] = '\0';
                config_save_as_name = s_save_as_ime_name;
                saveconfig(4);
                config_save_as_name = NULL;
            }
            s_save_as_ime_active = 0;
            input.pressed = 0;
            continue;
        }
        switch_gui_update_system_info(&sysinfo);

        if (!switch_gui_is_ftp_active() && (input.pressed & SWITCH_BTN_PLUS)) {
            if (switch_start_action())
                break;
        }

        SwitchMenuScreen prev_scr = s_active_screen;
        switch_render_active_screen(&input, &sysinfo, &s_screen_selected[s_active_screen]);

        if (mainMenu_case >= 0)
            break;

        if (s_active_screen != prev_scr) {
            SwitchInputState zero_in;
            memset(&zero_in, 0, sizeof(zero_in));
            switch_render_active_screen(&zero_in, &sysinfo, &s_screen_selected[s_active_screen]);
        }

        SDL_Flip(prSDLScreen);
        SDL_Delay(16);
    }

    inside_menu = 0;
    setCpuSpeed();

    if (mainMenu_case == MAIN_MENU_CASE_RUN) {
        const char *game_name = NULL;
        if (mainMenu_whdload_game[0])
            game_name = mainMenu_whdload_game;
        else if (uae4all_image_file0[0]) {
            const char *slash = strrchr(uae4all_image_file0, '/');
            game_name = slash ? slash + 1 : uae4all_image_file0;
        }
        switch_gui_show_launch_loading(game_name);
    }

    switch_gui_shutdown();

    return (mainMenu_case == MAIN_MENU_CASE_RESET) ? 2 : (mainMenu_case == MAIN_MENU_CASE_QUIT ? 0 : 1);
}

#endif
