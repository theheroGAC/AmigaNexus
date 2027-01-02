#ifndef NEXUS_LIBRARY_H
#define NEXUS_LIBRARY_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NEXUS_ROOT_DIR "ux0:data/amiganexus"
#define NEXUS_KICK_DIR "ux0:data/amiganexus/kickstarts"
#define NEXUS_COVERS_DIR "ux0:data/amiganexus/covers"
#define NEXUS_SAVES_DIR "ux0:data/amiganexus/savestates"
#define NEXUS_SHOTS_DIR "ux0:data/amiganexus/screenshots"
#define NEXUS_WHD_SYS_DIR "ux0:data/amiganexus/whdload-system"
#define NEXUS_WHD_SAVES_DIR "ux0:data/amiganexus/WHDSaves"
#define NEXUS_WHD_CACHE_DIR "ux0:data/amiganexus/whdload_cache"
#define NEXUS_PROFILES_DIR "ux0:data/amiganexus/profiles"
#define NEXUS_GAMES_DIR "ux0:data/amiganexus/games"
#define NEXUS_FONTS_DIR "ux0:data/amiganexus/fonts"
#define NEXUS_MANUALS_DIR "ux0:data/amiganexus/manuals"
#define NEXUS_SETTINGS_PATH "ux0:data/amiganexus/nexus_settings.cfg"
#define NEXUS_FAVORITES_PATH "ux0:data/amiganexus/favorites.txt"
#define NEXUS_RECENT_PATH "ux0:data/amiganexus/recent.txt"
#define NEXUS_STATS_PATH "ux0:data/amiganexus/stats.txt"
#define NEXUS_CUSTOM_CATS_PATH "ux0:data/amiganexus/custom_cats.cfg"

#define NEXUS_MAX_GAMES 2048
#define NEXUS_MAX_DISKS 16
#define NEXUS_MAX_KICKS 64
#define NEXUS_MAX_CUSTOM_CATS 8
#define NEXUS_MAX_PATH 512

enum NexusThemeId {
    NEXUS_THEME_DARK = 0,
    NEXUS_THEME_LIGHT = 1,
    NEXUS_THEME_WB = 2,
    NEXUS_THEME_OLED = 3,
    NEXUS_THEME_COUNT = 4
};

enum NexusPictureMode {
    NEXUS_PIC_AUTO43 = 0,
    NEXUS_PIC_AUTO169 = 1,
    NEXUS_PIC_FULL43 = 2,
    NEXUS_PIC_PIXEL11 = 3,
    NEXUS_PIC_COUNT = 4
};

enum NexusFilterMode {
    NEXUS_FILTER_SHARP = 0,
    NEXUS_FILTER_LINEAR = 1,
    NEXUS_FILTER_COUNT = 2
};

enum NexusScanlineMode {
    NEXUS_SCAN_OFF = 0,
    NEXUS_SCAN_LIGHT = 1,
    NEXUS_SCAN_CRT = 2,
    NEXUS_SCAN_COUNT = 3
};

enum NexusFontId {
    NEXUS_FONT_PGF = 0,
    NEXUS_FONT_FREESANS = 1,
    NEXUS_FONT_NIMBUS_BOLD = 2,
    NEXUS_FONT_DEJAVU_SANS = 3,
    NEXUS_FONT_DEJAVU_MONO = 4,
    NEXUS_FONT_DEJAVU_SERIF = 5,
    NEXUS_FONT_CUSTOM = 6,
    NEXUS_FONT_COUNT = 7
};

enum NexusFontSizeId {
    NEXUS_FSIZE_8 = 0,
    NEXUS_FSIZE_10 = 1,
    NEXUS_FSIZE_12 = 2,
    NEXUS_FSIZE_14 = 3,
    NEXUS_FSIZE_COUNT = 4
};

enum NexusGameFormat {
    NEXUS_FMT_WHDLOAD = 0,
    NEXUS_FMT_ADF = 1,
    NEXUS_FMT_IPF = 2,
    NEXUS_FMT_DMS = 3,
    NEXUS_FMT_HDF = 4,
    NEXUS_FMT_CD32 = 5,
    NEXUS_FMT_CDTV = 6,
    NEXUS_FMT_UAE = 7,
    NEXUS_FMT_SYSTEM = 8,
    NEXUS_FMT_LHA = 9
};

enum NexusCategoryId {
    NEXUS_CAT_ALL = 0,
    NEXUS_CAT_FAVORITES = 1,
    NEXUS_CAT_RECENT = 2,
    NEXUS_CAT_WHDLOAD = 3,
    NEXUS_CAT_LHA = 4,
    NEXUS_CAT_FLOPPY = 5,
    NEXUS_CAT_HDF = 6,
    NEXUS_CAT_CD = 7,
    NEXUS_CAT_UAE = 8,
    NEXUS_CAT_SYSTEMS = 9,
    NEXUS_CAT_MOST_PLAYED = 10,
    NEXUS_CAT_COUNT = 11
};

enum NexusPresetId {
    NEXUS_PRESET_A500 = 0,
    NEXUS_PRESET_A500P = 1,
    NEXUS_PRESET_A1200 = 2,
    NEXUS_PRESET_A1200_JIT = 3,
    NEXUS_PRESET_A4000_RTG = 4,
    NEXUS_PRESET_CD32 = 5,
    NEXUS_PRESET_CDTV = 6,
    NEXUS_PRESET_COUNT = 7
};

enum NexusKickKind {
    NEXUS_KICK_A500_12 = 0,
    NEXUS_KICK_A500_13 = 1,
    NEXUS_KICK_A600_205 = 2,
    NEXUS_KICK_A1200_30 = 3,
    NEXUS_KICK_A1200_31 = 4,
    NEXUS_KICK_A4000_31 = 5,
    NEXUS_KICK_CD32 = 6,
    NEXUS_KICK_CD32_EXT = 7,
    NEXUS_KICK_CDTV_EXT = 8,
    NEXUS_KICK_OTHER = 9
};

#define NEXUS_BTN_INHERIT -1

enum NexusButtonMap {
    NEXUS_BTN_CROSS = 0,
    NEXUS_BTN_CIRCLE = 1,
    NEXUS_BTN_SQUARE = 2,
    NEXUS_BTN_TRIANGLE = 3,
    NEXUS_BTN_L = 4,
    NEXUS_BTN_R = 5,
    NEXUS_BTN_NONE = 6,
    NEXUS_BTN_COUNT = 7
};

#define NEXUS_KEYMAP_BUTTONS 6

enum NexusKeyId {
    NEXUS_KEY_NONE = 0,
    NEXUS_KEY_SPACE,
    NEXUS_KEY_RETURN,
    NEXUS_KEY_ESCAPE,
    NEXUS_KEY_TAB,
    NEXUS_KEY_BACKSPACE,
    NEXUS_KEY_DELETE,
    NEXUS_KEY_UP,
    NEXUS_KEY_DOWN,
    NEXUS_KEY_LEFT,
    NEXUS_KEY_RIGHT,
    NEXUS_KEY_F1,
    NEXUS_KEY_F2,
    NEXUS_KEY_F3,
    NEXUS_KEY_F4,
    NEXUS_KEY_F5,
    NEXUS_KEY_F6,
    NEXUS_KEY_F7,
    NEXUS_KEY_F8,
    NEXUS_KEY_F9,
    NEXUS_KEY_F10,
    NEXUS_KEY_A,
    NEXUS_KEY_B,
    NEXUS_KEY_C,
    NEXUS_KEY_D,
    NEXUS_KEY_E,
    NEXUS_KEY_F,
    NEXUS_KEY_G,
    NEXUS_KEY_H,
    NEXUS_KEY_I,
    NEXUS_KEY_J,
    NEXUS_KEY_K,
    NEXUS_KEY_L,
    NEXUS_KEY_M,
    NEXUS_KEY_N,
    NEXUS_KEY_O,
    NEXUS_KEY_P,
    NEXUS_KEY_Q,
    NEXUS_KEY_R,
    NEXUS_KEY_S,
    NEXUS_KEY_T,
    NEXUS_KEY_U,
    NEXUS_KEY_V,
    NEXUS_KEY_W,
    NEXUS_KEY_X,
    NEXUS_KEY_Y,
    NEXUS_KEY_Z,
    NEXUS_KEY_LALT,
    NEXUS_KEY_RALT,
    NEXUS_KEY_LSH,
    NEXUS_KEY_RSH,
    NEXUS_KEY_CTRL,
    NEXUS_KEY_LAMI,
    NEXUS_KEY_RAMI,
    NEXUS_KEY_HELP,
    NEXUS_KEY_0,
    NEXUS_KEY_1,
    NEXUS_KEY_2,
    NEXUS_KEY_3,
    NEXUS_KEY_4,
    NEXUS_KEY_5,
    NEXUS_KEY_6,
    NEXUS_KEY_7,
    NEXUS_KEY_8,
    NEXUS_KEY_9,
    NEXUS_KEY_COUNT
};

typedef struct NexusHardwareCfg {
    int preset;
    int cpu_model;
    int fpu_model;
    int jit_enable;
    int jit_cache_kb;
    int chipset;
    int ntsc;
    int chip_kb;
    int bogo_kb;
    int fast_mb;
    int z3_mb;
    int rtg_mb;
    int fast_copper;
    int immediate_blits;
    int line_doubling;
    int bsdsocket;
    int sound_stereo;
    int sound_filter;
    int sound_interp;
    int floppy_speed;
    int df1_enable;
    int floppy_drives;
    int map_fire1;
    int map_fire2;
    int map_up_jump;
    int map_space;
    int map_keys[NEXUS_KEYMAP_BUTTONS];
    char kick_override[NEXUS_MAX_PATH];
    char hdf_slots[4][NEXUS_MAX_PATH];
} NexusHardwareCfg;

typedef struct NexusSettings {
    int language;
    int theme;
    int font_id;
    int font_size;
    int lib_sort;
    int picture_mode;
    int filter_mode;
    int scanlines;
    int show_leds;
    int show_fps;
    int floppy_sound;
    int autosave_exit;
    int turbo_default;
    int touch_mouse;
    int joy_swap;
    int vkbd_theme;
    int vkbd_lang;
    int vkbd_mod_hold;
    int map_fire1;
    int map_fire2;
    int map_up_jump;
    int map_space;
    int rear_touch;
    int map_mouse_l;
    int map_mouse_r;
    int map_keys[NEXUS_KEYMAP_BUTTONS];
    int autofire_mode;
    int autofire_speed;
    int mouse_sens;
    int p2_mode;
    int master_vol;
    int floppy_vol;
    char custom_games_dir[NEXUS_MAX_PATH];
    char custom_kick_dir[NEXUS_MAX_PATH];
    char custom_font_path[NEXUS_MAX_PATH];
    NexusHardwareCfg global_hw;
} NexusSettings;

typedef struct NexusKickEntry {
    char path[NEXUS_MAX_PATH];
    char filename[128];
    uint32_t crc32;
    char md5[33];
    uint32_t size;
    int kind;
} NexusKickEntry;

typedef struct NexusGameEntry {
    char title[128];
    char clean_key[128];
    char primary_path[NEXUS_MAX_PATH];
    char disks[NEXUS_MAX_DISKS][NEXUS_MAX_PATH];
    int disk_count;
    int format;
    int is_rdb_hdf;
    int is_archive_whd;
    int is_favorite;
    int recent_order;
    uint32_t play_seconds;
    uint32_t launch_count;
    uint8_t custom_cat_mask;
    int has_profile;
    int preset_hint;
    char cover_path[NEXUS_MAX_PATH];
    int cover_checked;
} NexusGameEntry;

typedef struct NexusLaunchContext {
    NexusGameEntry game;
    NexusHardwareCfg hw;
    char kick_path[NEXUS_MAX_PATH];
    char kick_ext_path[NEXUS_MAX_PATH];
    char whd_game_dir[NEXUS_MAX_PATH];
    char whd_slave[128];
    int is_whdload;
    int is_hdf;
    int is_cd;
    int is_cd32;
    int is_cdtv;
    int is_uae;
    int is_system;
    int is_rdb;
} NexusLaunchContext;

extern NexusSettings g_nexus_settings;
extern NexusGameEntry *g_nexus_games;
extern int g_nexus_game_count;
extern NexusKickEntry g_nexus_kicks[NEXUS_MAX_KICKS];
extern int g_nexus_kick_count;
extern NexusLaunchContext g_nexus_launch;

int nexus_ensure_games_buf(void);
void nexus_ensure_dirs(void);
void nexus_mkdir_p(const char *path);
int nexus_file_exists(const char *path);
int nexus_dir_exists(const char *path);
uint32_t nexus_crc32_file(const char *path, uint32_t *out_size);
int nexus_md5_file(const char *path, char out_hex[33]);
void nexus_clean_title(const char *src, char *out, size_t out_sz);
void nexus_strip_disk_suffix(const char *src, char *out, size_t out_sz);

void nexus_settings_defaults(NexusSettings *s);
void nexus_hw_apply_preset(NexusHardwareCfg *hw, int preset);
const char *nexus_preset_name(int preset);
void nexus_apply_ctrl_preset(int *fire1, int *fire2, int *up_jump, int *space, int preset_id);
void nexus_apply_ctrl_preset_keys(int *fire1, int *fire2, int *up_jump, int *space, int *map_keys, int preset_id);
int nexus_detect_ctrl_preset(int fire1, int fire2, int up_jump, int space);
const char *nexus_format_tag(int fmt);
uint32_t nexus_format_color(int fmt);

void nexus_settings_load(void);
void nexus_settings_save(void);
void nexus_favorites_load(void);
void nexus_favorites_save(void);
void nexus_toggle_favorite(int game_index);
void nexus_mark_recent(int game_index);
void nexus_stats_load(void);
void nexus_stats_record_launch(const char *clean_key);
void nexus_stats_add_playtime(const char *clean_key, uint32_t add_seconds);
void nexus_format_playtime(uint32_t seconds, char *out, size_t out_sz);
int nexus_create_blank_adf(const char *vol_name, char *out_path, size_t out_sz);
int nexus_create_blank_hdf(const char *vol_name, int size_mb, char *out_path, size_t out_sz);
void nexus_custom_cats_load(void);
void nexus_custom_cats_save(void);
int nexus_custom_cat_count(void);
const char *nexus_custom_cat_name(int cat_idx);
int nexus_custom_cat_create(const char *name);
int nexus_custom_cat_rename(int cat_idx, const char *name);
void nexus_custom_cat_delete(int cat_idx);
void nexus_custom_cat_toggle_game(int cat_idx, int game_index);
int nexus_custom_cat_has_game(int cat_idx, const NexusGameEntry *g);

int nexus_load_game_profile(const char *clean_key, NexusHardwareCfg *out);
int nexus_save_game_profile(const char *clean_key, const NexusHardwareCfg *hw);
void nexus_delete_game_profile(const char *clean_key);
int nexus_has_game_profile(const char *clean_key);

void nexus_scan_kickstarts(void);
const char *nexus_find_kickstart(int kind);
const char *nexus_find_kickstart_by_crc(uint32_t crc);
const char *nexus_find_kickstart_by_md5(const char *md5_hex);
int nexus_kick_ok_for_preset(int preset);
int nexus_kick_ok_for_game(const NexusGameEntry *g, const NexusHardwareCfg *hw);

typedef int (*NexusScanProgressCb)(const char *stage, const char *curr_path, int games_found, int kicks_found, int pct, void *user);

void nexus_scan_library(void);
void nexus_scan_library_cb(NexusScanProgressCb cb, void *user);
int nexus_load_library_cache(void);
void nexus_save_library_cache(void);
int nexus_find_cover(NexusGameEntry *g);
int nexus_is_rdb_hdf(const char *path);
int nexus_build_launch_context(const NexusGameEntry *g, NexusLaunchContext *out);

void nexus_save_pending_launch(const NexusLaunchContext *ctx);
int nexus_load_pending_launch(NexusLaunchContext *ctx);
void nexus_clear_pending_launch(void);
void nexus_set_skip_scan(void);
int nexus_take_skip_scan(void);

int nexus_prepare_vita_launch(const NexusLaunchContext *ctx, char *out_file, size_t out_file_sz, char *out_sys_dir, size_t out_sys_dir_sz, char *out_err, size_t out_err_sz);

#ifdef __cplusplus
}
#endif

#endif
