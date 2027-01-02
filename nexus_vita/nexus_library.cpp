#include "nexus_library.h"
#include "nexus_lang.h"
#include "nexus_whdload.h"

#include <psp2/io/fcntl.h>
#include <psp2/io/dirent.h>
#include <psp2/io/stat.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include <zlib.h>
#include <openssl/md5.h>
#include <archive.h>
#include <archive_entry.h>

#include "machine.h"
#include "library.h"
#include "whdload.h"
#include "vita/blockfile.h"
#include <vector>
#include <string>

#define NEXUS_PENDING_PATH "ux0:data/amiganexus/pending_launch.bin"
#define NEXUS_SKIP_SCAN_PATH "ux0:data/amiganexus/skip_scan.flag"
#define NEXUS_LIB_CACHE_PATH "ux0:data/amiganexus/library.cache"
#define NEXUS_LIB_CACHE_MAGIC 0x4E584C36u

NexusSettings g_nexus_settings;
NexusGameEntry *g_nexus_games = NULL;
int g_nexus_game_count = 0;
NexusKickEntry g_nexus_kicks[NEXUS_MAX_KICKS];
int g_nexus_kick_count = 0;
NexusLaunchContext g_nexus_launch;

int nexus_ensure_games_buf(void)
{
    if (!g_nexus_games)
        g_nexus_games = (NexusGameEntry *)calloc(NEXUS_MAX_GAMES, sizeof(NexusGameEntry));
    return g_nexus_games != NULL;
}

static char g_fav_keys[512][128];
static int g_fav_count = 0;
static char g_recent_keys[128][128];
static int g_recent_count = 0;

struct NexusStatEntry {
    char key[128];
    uint32_t play_seconds;
    uint32_t launch_count;
};

static struct NexusStatEntry g_stats[1024];
static int g_stat_count = 0;
static int g_stats_loaded = 0;

struct NexusCustomCatMap {
    char key[128];
    uint8_t mask;
};

static char g_custom_cat_names[NEXUS_MAX_CUSTOM_CATS][32];
static int g_custom_cat_count = 0;
static struct NexusCustomCatMap g_custom_cat_map[1024];
static int g_custom_cat_map_count = 0;
static int g_custom_cats_loaded = 0;

static void lower_str(const char *src, char *dst, size_t dst_sz)
{
    size_t i = 0;
    if (!dst || dst_sz == 0)
        return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    while (src[i] && i + 1 < dst_sz) {
        dst[i] = (char)tolower((unsigned char)src[i]);
        i++;
    }
    dst[i] = '\0';
}

static int ends_with_ci(const char *str, const char *suffix)
{
    if (!str || !suffix)
        return 0;
    size_t sl = strlen(str);
    size_t xl = strlen(suffix);
    if (xl > sl)
        return 0;
    return strcasecmp(str + sl - xl, suffix) == 0;
}

static void trim_crlf(char *s)
{
    size_t l = strlen(s);
    while (l > 0 && (s[l - 1] == '\r' || s[l - 1] == '\n' || s[l - 1] == ' ' || s[l - 1] == '\t')) {
        s[--l] = '\0';
    }
}

void nexus_mkdir_p(const char *path)
{
    char tmp[NEXUS_MAX_PATH];
    if (!path || !path[0])
        return;
    snprintf(tmp, sizeof(tmp), "%s", path);
    size_t len = strlen(tmp);
    if (len > 1 && tmp[len - 1] == '/')
        tmp[len - 1] = '\0';
    char *start = strchr(tmp, ':');
    char *p = start ? start + 1 : tmp;
    if (*p == '/')
        p++;
    for (; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            sceIoMkdir(tmp, 0777);
            *p = '/';
        }
    }
    sceIoMkdir(tmp, 0777);
}

void nexus_ensure_dirs(void)
{
    nexus_mkdir_p(NEXUS_ROOT_DIR);
    nexus_mkdir_p(NEXUS_KICK_DIR);
    nexus_mkdir_p(NEXUS_COVERS_DIR);
    nexus_mkdir_p(NEXUS_SAVES_DIR);
    nexus_mkdir_p(NEXUS_SHOTS_DIR);
    nexus_mkdir_p(NEXUS_WHD_SYS_DIR);
    nexus_mkdir_p(NEXUS_WHD_SAVES_DIR);
    nexus_mkdir_p(NEXUS_WHD_CACHE_DIR);
    nexus_mkdir_p(NEXUS_PROFILES_DIR);
    nexus_mkdir_p(NEXUS_GAMES_DIR);
    nexus_mkdir_p(NEXUS_GAMES_DIR "/whdload");
    nexus_mkdir_p(NEXUS_GAMES_DIR "/floppy");
    nexus_mkdir_p(NEXUS_GAMES_DIR "/hdf");
    nexus_mkdir_p(NEXUS_GAMES_DIR "/cd32");
    nexus_mkdir_p(NEXUS_GAMES_DIR "/configs");
    nexus_mkdir_p(NEXUS_FONTS_DIR);
    nexus_mkdir_p(NEXUS_MANUALS_DIR);
}

int nexus_file_exists(const char *path)
{
    if (!path || !path[0])
        return 0;
    SceIoStat st;
    if (sceIoGetstat(path, &st) < 0)
        return 0;
    return !SCE_S_ISDIR(st.st_mode);
}

int nexus_dir_exists(const char *path)
{
    if (!path || !path[0])
        return 0;
    SceIoStat st;
    if (sceIoGetstat(path, &st) < 0)
        return 0;
    return SCE_S_ISDIR(st.st_mode);
}

uint32_t nexus_crc32_file(const char *path, uint32_t *out_size)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        if (out_size)
            *out_size = 0;
        return 0;
    }
    uLong crc = crc32(0L, Z_NULL, 0);
    unsigned char buf[16384];
    uint32_t total = 0;
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
        crc = crc32(crc, buf, (uInt)n);
        total += (uint32_t)n;
    }
    fclose(f);
    if (out_size)
        *out_size = total;
    return (uint32_t)crc;
}

int nexus_md5_file(const char *path, char out_hex[33])
{
    static const char hex[] = "0123456789abcdef";
    if (!out_hex)
        return 0;
    out_hex[0] = '\0';
    FILE *f = fopen(path, "rb");
    if (!f)
        return 0;
    MD5_CTX ctx;
    if (MD5_Init(&ctx) != 1) {
        fclose(f);
        return 0;
    }
    unsigned char buf[16384];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
        MD5_Update(&ctx, buf, n);
    }
    fclose(f);
    unsigned char digest[16];
    if (MD5_Final(digest, &ctx) != 1)
        return 0;
    for (int i = 0; i < 16; i++) {
        out_hex[i * 2] = hex[(digest[i] >> 4) & 0xF];
        out_hex[i * 2 + 1] = hex[digest[i] & 0xF];
    }
    out_hex[32] = '\0';
    return 1;
}

void nexus_clean_title(const char *src, char *out, size_t out_sz)
{
    if (!out || out_sz == 0)
        return;
    if (!src) {
        out[0] = '\0';
        return;
    }
    const char *base = strrchr(src, '/');
    if (base)
        base++;
    else
        base = src;
    char tmp[256];
    snprintf(tmp, sizeof(tmp), "%s", base);
    char *dot = strrchr(tmp, '.');
    if (dot && dot != tmp) {
        const char *ext = dot;
        if (ends_with_ci(ext, ".adf") || ends_with_ci(ext, ".adz") ||
            ends_with_ci(ext, ".ipf") || ends_with_ci(ext, ".dms") ||
            ends_with_ci(ext, ".fdi") || ends_with_ci(ext, ".wrp") ||
            ends_with_ci(ext, ".lha") || ends_with_ci(ext, ".zip") ||
            ends_with_ci(ext, ".hdf") || ends_with_ci(ext, ".vhd") ||
            ends_with_ci(ext, ".iso") || ends_with_ci(ext, ".cue") ||
            ends_with_ci(ext, ".ccd") || ends_with_ci(ext, ".nrg") ||
            ends_with_ci(ext, ".mds") || ends_with_ci(ext, ".uae")) {
            *dot = '\0';
        }
    }
    size_t j = 0;
    for (size_t i = 0; tmp[i] && j + 1 < out_sz; i++) {
        char c = tmp[i];
        if (c == '_')
            c = ' ';
        out[j++] = c;
    }
    out[j] = '\0';
    trim_crlf(out);
}

static void erase_title_span(char *buf, size_t start, size_t end)
{
    size_t len = strlen(buf);
    while (start > 0 && (buf[start - 1] == ' ' || buf[start - 1] == '-'))
        start--;
    if (end > len)
        end = len;
    memmove(buf + start, buf + end, len - end + 1);
    size_t r = 0, w = 0;
    while (buf[r]) {
        if (buf[r] == ' ' && (w == 0 || buf[w - 1] == ' ')) {
            r++;
            continue;
        }
        buf[w++] = buf[r++];
    }
    while (w > 0 && (buf[w - 1] == ' ' || buf[w - 1] == '-'))
        w--;
    buf[w] = '\0';
}

void nexus_strip_disk_suffix(const char *src, char *out, size_t out_sz)
{
    char tmp[256];
    nexus_clean_title(src, tmp, sizeof(tmp));
    for (int pass = 0; pass < 3; pass++) {
        size_t len = strlen(tmp);
        int matched = 0;
        for (size_t i = 0; i < len && !matched; i++) {
            int at_bound = (i == 0 || tmp[i - 1] == ' ' || tmp[i - 1] == '-' || tmp[i - 1] == '(' || tmp[i - 1] == '[');
            if (!at_bound)
                continue;
            static const char *const kws[] = { "floppy", "disk", "disc", "dsk", "side", "part" };
            for (int k = 0; k < 6 && !matched; k++) {
                size_t kl = strlen(kws[k]);
                if (strncasecmp(tmp + i, kws[k], kl) != 0)
                    continue;
                size_t j = i + kl;
                int had_sep = 0;
                while (tmp[j] == ' ' || tmp[j] == '-') {
                    had_sep = 1;
                    j++;
                }
                int ok_num = 0;
                if (isdigit((unsigned char)tmp[j])) {
                    while (isdigit((unsigned char)tmp[j])) j++;
                    if (!isalpha((unsigned char)tmp[j]))
                        ok_num = 1;
                } else if (had_sep && ((tmp[j] >= 'a' && tmp[j] <= 'f') || (tmp[j] >= 'A' && tmp[j] <= 'F'))) {
                    if (!isalnum((unsigned char)tmp[j + 1])) {
                        j++;
                        ok_num = 1;
                    }
                }
                if (!ok_num)
                    continue;
                size_t jsave = j;
                while (tmp[j] == ' ') j++;
                if (strncasecmp(tmp + j, "of", 2) == 0 && tmp[j + 2] == ' ') {
                    size_t j2 = j + 3;
                    while (tmp[j2] == ' ') j2++;
                    if (isdigit((unsigned char)tmp[j2])) {
                        while (isdigit((unsigned char)tmp[j2])) j2++;
                        if (!isalnum((unsigned char)tmp[j2]))
                            jsave = j2;
                    }
                }
                size_t sp_s = i;
                size_t sp_e = jsave;
                if (sp_s > 0 && (tmp[sp_s - 1] == '(' || tmp[sp_s - 1] == '[')) {
                    char close_ch = (tmp[sp_s - 1] == '(') ? ')' : ']';
                    size_t k2 = sp_e;
                    while (tmp[k2] == ' ') k2++;
                    if (tmp[k2] == close_ch) {
                        sp_s--;
                        sp_e = k2 + 1;
                    }
                }
                erase_title_span(tmp, sp_s, sp_e);
                matched = 1;
            }
            if (!matched && isdigit((unsigned char)tmp[i])) {
                size_t j = i;
                while (isdigit((unsigned char)tmp[j])) j++;
                if (tmp[j] == ' ' && strncasecmp(tmp + j + 1, "of ", 3) == 0) {
                    size_t j2 = j + 4;
                    while (tmp[j2] == ' ') j2++;
                    if (isdigit((unsigned char)tmp[j2])) {
                        while (isdigit((unsigned char)tmp[j2])) j2++;
                        if (!isalnum((unsigned char)tmp[j2])) {
                            size_t sp_s = i;
                            size_t sp_e = j2;
                            if (sp_s > 0 && (tmp[sp_s - 1] == '(' || tmp[sp_s - 1] == '[')) {
                                char close_ch = (tmp[sp_s - 1] == '(') ? ')' : ']';
                                size_t k2 = sp_e;
                                while (tmp[k2] == ' ') k2++;
                                if (tmp[k2] == close_ch) {
                                    sp_s--;
                                    sp_e = k2 + 1;
                                }
                            }
                            erase_title_span(tmp, sp_s, sp_e);
                            matched = 1;
                        }
                    }
                }
            }
            if (!matched && i > 0 && (tmp[i - 1] == ' ' || tmp[i - 1] == '-') &&
                (tmp[i] == 'd' || tmp[i] == 'D') && isdigit((unsigned char)tmp[i + 1])) {
                size_t j = i + 1;
                while (isdigit((unsigned char)tmp[j])) j++;
                if (j - (i + 1) <= 2 && (tmp[j] == '\0' || tmp[j] == ' ' || tmp[j] == '(' || tmp[j] == '[' || tmp[j] == '-')) {
                    erase_title_span(tmp, i, j);
                    matched = 1;
                }
            }
        }
        if (!matched)
            break;
    }
    trim_crlf(tmp);
    snprintf(out, out_sz, "%s", tmp);
}

void nexus_hw_apply_preset(NexusHardwareCfg *hw, int preset)
{
    if (!hw)
        return;
    memset(hw, 0, sizeof(*hw));
    hw->preset = preset;
    hw->sound_stereo = 1;
    hw->sound_filter = 0;
    hw->sound_interp = 0;
    hw->floppy_speed = 200;
    hw->df1_enable = 1;
    hw->floppy_drives = 2;
    hw->jit_cache_kb = 8192;
    hw->fast_copper = 1;
    hw->immediate_blits = 0;
    hw->line_doubling = 0;
    hw->bsdsocket = 0;
    hw->map_fire1 = NEXUS_BTN_INHERIT;
    hw->map_fire2 = NEXUS_BTN_INHERIT;
    hw->map_up_jump = NEXUS_BTN_INHERIT;
    hw->map_space = NEXUS_BTN_INHERIT;
    for (int i = 0; i < NEXUS_KEYMAP_BUTTONS; i++)
        hw->map_keys[i] = NEXUS_BTN_INHERIT;
    for (int i = 0; i < 4; i++)
        hw->hdf_slots[i][0] = '\0';

    switch (preset) {
    case NEXUS_PRESET_A500:
        hw->cpu_model = 68000;
        hw->fpu_model = 0;
        hw->jit_enable = 0;
        hw->chipset = 0;
        hw->chip_kb = 512;
        hw->bogo_kb = 512;
        hw->fast_mb = 0;
        hw->z3_mb = 0;
        hw->rtg_mb = 0;
        break;
    case NEXUS_PRESET_A500P:
        hw->cpu_model = 68000;
        hw->fpu_model = 0;
        hw->jit_enable = 0;
        hw->chipset = 1;
        hw->chip_kb = 1024;
        hw->bogo_kb = 0;
        hw->fast_mb = 4;
        hw->z3_mb = 0;
        hw->rtg_mb = 0;
        break;
    case NEXUS_PRESET_A1200:
        hw->cpu_model = 68020;
        hw->fpu_model = 0;
        hw->jit_enable = 0;
        hw->chipset = 2;
        hw->chip_kb = 2048;
        hw->bogo_kb = 0;
        hw->fast_mb = 8;
        hw->z3_mb = 0;
        hw->rtg_mb = 0;
        break;
    case NEXUS_PRESET_A1200_JIT:
        hw->cpu_model = 68030;
        hw->fpu_model = 68882;
        hw->jit_enable = 1;
        hw->jit_cache_kb = 8192;
        hw->chipset = 2;
        hw->chip_kb = 2048;
        hw->bogo_kb = 0;
        hw->fast_mb = 8;
        hw->z3_mb = 16;
        hw->rtg_mb = 0;
        hw->immediate_blits = 1;
        hw->bsdsocket = 0;
        hw->floppy_speed = 400;
        break;
    case NEXUS_PRESET_A4000_RTG:
        hw->cpu_model = 68040;
        hw->fpu_model = 68040;
        hw->jit_enable = 1;
        hw->jit_cache_kb = 8192;
        hw->chipset = 2;
        hw->chip_kb = 2048;
        hw->bogo_kb = 0;
        hw->fast_mb = 0;
        hw->z3_mb = 64;
        hw->rtg_mb = 16;
        hw->immediate_blits = 1;
        hw->bsdsocket = 1;
        hw->floppy_speed = 800;
        break;
    case NEXUS_PRESET_CD32:
        hw->cpu_model = 68020;
        hw->fpu_model = 0;
        hw->jit_enable = 0;
        hw->chipset = 2;
        hw->chip_kb = 2048;
        hw->bogo_kb = 0;
        hw->fast_mb = 0;
        hw->z3_mb = 0;
        hw->rtg_mb = 0;
        hw->df1_enable = 0;
        hw->floppy_drives = 1;
        break;
    case NEXUS_PRESET_CDTV:
        hw->cpu_model = 68000;
        hw->fpu_model = 0;
        hw->jit_enable = 0;
        hw->chipset = 1;
        hw->chip_kb = 1024;
        hw->bogo_kb = 0;
        hw->fast_mb = 0;
        hw->z3_mb = 0;
        hw->rtg_mb = 0;
        hw->df1_enable = 0;
        hw->floppy_drives = 1;
        break;
    default:
        nexus_hw_apply_preset(hw, NEXUS_PRESET_A1200_JIT);
        break;
    }
}

void nexus_settings_defaults(NexusSettings *s)
{
    if (!s)
        return;
    memset(s, 0, sizeof(*s));
    s->language = NEXUS_LANG_IT;
    s->theme = NEXUS_THEME_DARK;
    s->font_id = NEXUS_FONT_PGF;
    s->font_size = NEXUS_FSIZE_10;
    s->lib_sort = 0;
    s->picture_mode = NEXUS_PIC_AUTO43;
    s->filter_mode = NEXUS_FILTER_SHARP;
    s->scanlines = NEXUS_SCAN_OFF;
    s->show_leds = 1;
    s->show_fps = 0;
    s->floppy_sound = 1;
    s->autosave_exit = 1;
    s->turbo_default = 0;
    s->touch_mouse = 1;
    s->joy_swap = 0;
    s->vkbd_theme = 1;
    s->vkbd_lang = 0;
    s->vkbd_mod_hold = 0;
    s->map_fire1 = NEXUS_BTN_CROSS;
    s->map_fire2 = NEXUS_BTN_CIRCLE;
    s->map_up_jump = NEXUS_BTN_SQUARE;
    s->map_space = NEXUS_BTN_TRIANGLE;
    s->rear_touch = 1;
    s->map_mouse_l = NEXUS_BTN_L;
    s->map_mouse_r = NEXUS_BTN_R;
    for (int i = 0; i < NEXUS_KEYMAP_BUTTONS; i++)
        s->map_keys[i] = NEXUS_KEY_NONE;
    s->autofire_mode = 0;
    s->autofire_speed = 1;
    s->mouse_sens = 1;
    s->p2_mode = 0;
    s->master_vol = 100;
    s->floppy_vol = 100;
    snprintf(s->custom_games_dir, sizeof(s->custom_games_dir), "%s", NEXUS_GAMES_DIR);
    snprintf(s->custom_kick_dir, sizeof(s->custom_kick_dir), "%s", NEXUS_KICK_DIR);
    s->custom_font_path[0] = '\0';
    nexus_hw_apply_preset(&s->global_hw, NEXUS_PRESET_A1200);
}

const char *nexus_preset_name(int preset)
{
    switch (preset) {
    case NEXUS_PRESET_A500: return "Amiga 500 (OCS)";
    case NEXUS_PRESET_A500P: return "Amiga 500+ (ECS 4MB)";
    case NEXUS_PRESET_A1200: return "Amiga 1200 (AGA 8MB)";
    case NEXUS_PRESET_A1200_JIT: return "A1200 Turbo JIT (68030+FPU 64MB)";
    case NEXUS_PRESET_A4000_RTG: return "A4000 JIT+RTG (68040+FPU 16MB)";
    case NEXUS_PRESET_CD32: return "Amiga CD32 (AGA)";
    case NEXUS_PRESET_CDTV: return "Amiga CDTV (ECS)";
    default: return "Custom";
    }
}

void nexus_apply_ctrl_preset_keys(int *fire1, int *fire2, int *up_jump, int *space, int *map_keys, int preset_id)
{
    if (!fire1 || !fire2 || !up_jump || !space)
        return;
    if (preset_id == 3) {
        *fire1 = NEXUS_BTN_NONE;
        *fire2 = NEXUS_BTN_NONE;
        *up_jump = NEXUS_BTN_NONE;
        *space = NEXUS_BTN_NONE;
        if (map_keys) {
            map_keys[NEXUS_BTN_CROSS] = NEXUS_KEY_DOWN;
            map_keys[NEXUS_BTN_CIRCLE] = NEXUS_KEY_RETURN;
            map_keys[NEXUS_BTN_SQUARE] = NEXUS_KEY_SPACE;
            map_keys[NEXUS_BTN_TRIANGLE] = NEXUS_KEY_LSH;
            map_keys[NEXUS_BTN_L] = NEXUS_KEY_LALT;
            map_keys[NEXUS_BTN_R] = NEXUS_KEY_RALT;
        }
        return;
    }
    if (map_keys) {
        for (int i = 0; i < NEXUS_KEYMAP_BUTTONS; i++)
            map_keys[i] = NEXUS_KEY_NONE;
    }
    if (preset_id == 1) {
        *up_jump = NEXUS_BTN_CROSS;
        *fire1 = NEXUS_BTN_SQUARE;
        *fire2 = NEXUS_BTN_CIRCLE;
        *space = NEXUS_BTN_TRIANGLE;
    } else if (preset_id == 2) {
        *fire1 = NEXUS_BTN_CROSS;
        *fire2 = NEXUS_BTN_CIRCLE;
        *up_jump = NEXUS_BTN_TRIANGLE;
        *space = NEXUS_BTN_SQUARE;
    } else {
        *fire1 = NEXUS_BTN_CROSS;
        *fire2 = NEXUS_BTN_CIRCLE;
        *up_jump = NEXUS_BTN_SQUARE;
        *space = NEXUS_BTN_TRIANGLE;
    }
}

void nexus_apply_ctrl_preset(int *fire1, int *fire2, int *up_jump, int *space, int preset_id)
{
    nexus_apply_ctrl_preset_keys(fire1, fire2, up_jump, space, NULL, preset_id);
}

int nexus_detect_ctrl_preset(int fire1, int fire2, int up_jump, int space)
{
    if (fire1 == NEXUS_BTN_CROSS && fire2 == NEXUS_BTN_CIRCLE && up_jump == NEXUS_BTN_SQUARE && space == NEXUS_BTN_TRIANGLE)
        return 0;
    if (up_jump == NEXUS_BTN_CROSS && fire1 == NEXUS_BTN_SQUARE && fire2 == NEXUS_BTN_CIRCLE && space == NEXUS_BTN_TRIANGLE)
        return 1;
    if (fire1 == NEXUS_BTN_CROSS && fire2 == NEXUS_BTN_CIRCLE && up_jump == NEXUS_BTN_TRIANGLE && space == NEXUS_BTN_SQUARE)
        return 2;
    if (fire1 == NEXUS_BTN_NONE && fire2 == NEXUS_BTN_NONE && up_jump == NEXUS_BTN_NONE && space == NEXUS_BTN_NONE)
        return 3;
    return 4;
}

const char *nexus_format_tag(int fmt)
{
    switch (fmt) {
    case NEXUS_FMT_WHDLOAD: return "WHD";
    case NEXUS_FMT_LHA: return "LHA";
    case NEXUS_FMT_ADF: return "ADF";
    case NEXUS_FMT_IPF: return "IPF";
    case NEXUS_FMT_DMS: return "DMS";
    case NEXUS_FMT_HDF: return "HDF";
    case NEXUS_FMT_CD32: return "CD32";
    case NEXUS_FMT_CDTV: return "CDTV";
    case NEXUS_FMT_UAE: return "UAE";
    case NEXUS_FMT_SYSTEM: return "SYS";
    default: return "ROM";
    }
}

uint32_t nexus_format_color(int fmt)
{
    switch (fmt) {
    case NEXUS_FMT_WHDLOAD: return 0xFF33B5E5u;
    case NEXUS_FMT_LHA: return 0xFF2A5EE8u;
    case NEXUS_FMT_ADF: return 0xFF4CAF50u;
    case NEXUS_FMT_IPF: return 0xFF00BCD4u;
    case NEXUS_FMT_DMS: return 0xFF8BC34Au;
    case NEXUS_FMT_HDF: return 0xFFFF9800u;
    case NEXUS_FMT_CD32: return 0xFFE91E63u;
    case NEXUS_FMT_CDTV: return 0xFF9C27B0u;
    case NEXUS_FMT_UAE: return 0xFFFFC107u;
    case NEXUS_FMT_SYSTEM: return 0xFF607D8Bu;
    default: return 0xFF90A4AEu;
    }
}

static void save_hw_kv(FILE *f, const NexusHardwareCfg *hw)
{
    fprintf(f, "hw_preset=%d\n", hw->preset);
    fprintf(f, "hw_cpu=%d\n", hw->cpu_model);
    fprintf(f, "hw_fpu=%d\n", hw->fpu_model);
    fprintf(f, "hw_jit=%d\n", hw->jit_enable);
    fprintf(f, "hw_jit_cache=%d\n", hw->jit_cache_kb);
    fprintf(f, "hw_chipset=%d\n", hw->chipset);
    fprintf(f, "hw_ntsc=%d\n", hw->ntsc);
    fprintf(f, "hw_chip_kb=%d\n", hw->chip_kb);
    fprintf(f, "hw_bogo_kb=%d\n", hw->bogo_kb);
    fprintf(f, "hw_fast_mb=%d\n", hw->fast_mb);
    fprintf(f, "hw_z3_mb=%d\n", hw->z3_mb);
    fprintf(f, "hw_rtg_mb=%d\n", hw->rtg_mb);
    fprintf(f, "hw_fast_copper=%d\n", hw->fast_copper);
    fprintf(f, "hw_imm_blits=%d\n", hw->immediate_blits);
    fprintf(f, "hw_linedbl=%d\n", hw->line_doubling);
    fprintf(f, "hw_bsdsocket=%d\n", hw->bsdsocket);
    fprintf(f, "hw_stereo=%d\n", hw->sound_stereo);
    fprintf(f, "hw_snd_filter=%d\n", hw->sound_filter);
    fprintf(f, "hw_snd_interp=%d\n", hw->sound_interp);
    fprintf(f, "hw_floppy_speed=%d\n", hw->floppy_speed);
    fprintf(f, "hw_df1=%d\n", hw->floppy_drives >= 2 ? 1 : 0);
    fprintf(f, "hw_floppy_drives=%d\n", hw->floppy_drives);
    fprintf(f, "hw_map_fire1=%d\n", hw->map_fire1);
    fprintf(f, "hw_map_fire2=%d\n", hw->map_fire2);
    fprintf(f, "hw_map_up_jump=%d\n", hw->map_up_jump);
    fprintf(f, "hw_map_space=%d\n", hw->map_space);
    fprintf(f, "hw_key_cross=%d\n", hw->map_keys[NEXUS_BTN_CROSS]);
    fprintf(f, "hw_key_circle=%d\n", hw->map_keys[NEXUS_BTN_CIRCLE]);
    fprintf(f, "hw_key_square=%d\n", hw->map_keys[NEXUS_BTN_SQUARE]);
    fprintf(f, "hw_key_triangle=%d\n", hw->map_keys[NEXUS_BTN_TRIANGLE]);
    fprintf(f, "hw_key_l=%d\n", hw->map_keys[NEXUS_BTN_L]);
    fprintf(f, "hw_key_r=%d\n", hw->map_keys[NEXUS_BTN_R]);
    fprintf(f, "hw_kick=%s\n", hw->kick_override);
    fprintf(f, "hw_hdf0=%s\n", hw->hdf_slots[0]);
    fprintf(f, "hw_hdf1=%s\n", hw->hdf_slots[1]);
    fprintf(f, "hw_hdf2=%s\n", hw->hdf_slots[2]);
    fprintf(f, "hw_hdf3=%s\n", hw->hdf_slots[3]);
}

static void load_hw_kv(const char *k, const char *v, NexusHardwareCfg *hw)
{
    if (!strcmp(k, "hw_preset")) hw->preset = atoi(v);
    else if (!strcmp(k, "hw_cpu")) hw->cpu_model = atoi(v);
    else if (!strcmp(k, "hw_fpu")) hw->fpu_model = atoi(v);
    else if (!strcmp(k, "hw_jit")) hw->jit_enable = atoi(v);
    else if (!strcmp(k, "hw_jit_cache")) hw->jit_cache_kb = atoi(v);
    else if (!strcmp(k, "hw_chipset")) hw->chipset = atoi(v);
    else if (!strcmp(k, "hw_ntsc")) hw->ntsc = atoi(v);
    else if (!strcmp(k, "hw_chip_kb")) hw->chip_kb = atoi(v);
    else if (!strcmp(k, "hw_bogo_kb")) hw->bogo_kb = atoi(v);
    else if (!strcmp(k, "hw_fast_mb")) hw->fast_mb = atoi(v);
    else if (!strcmp(k, "hw_z3_mb")) {
        hw->z3_mb = atoi(v);
        if (hw->z3_mb == 8) hw->z3_mb = 16;
    }
    else if (!strcmp(k, "hw_rtg_mb")) hw->rtg_mb = atoi(v);
    else if (!strcmp(k, "hw_fast_copper")) hw->fast_copper = atoi(v);
    else if (!strcmp(k, "hw_imm_blits")) hw->immediate_blits = atoi(v);
    else if (!strcmp(k, "hw_linedbl")) hw->line_doubling = atoi(v);
    else if (!strcmp(k, "hw_bsdsocket")) hw->bsdsocket = atoi(v);
    else if (!strcmp(k, "hw_stereo")) hw->sound_stereo = atoi(v);
    else if (!strcmp(k, "hw_snd_filter")) hw->sound_filter = atoi(v);
    else if (!strcmp(k, "hw_snd_interp")) hw->sound_interp = atoi(v);
    else if (!strcmp(k, "hw_floppy_speed")) hw->floppy_speed = atoi(v);
    else if (!strcmp(k, "hw_df1")) {
        hw->df1_enable = atoi(v);
        hw->floppy_drives = hw->df1_enable ? 2 : 1;
    }
    else if (!strcmp(k, "hw_floppy_drives")) {
        hw->floppy_drives = atoi(v);
        if (hw->floppy_drives < 1) hw->floppy_drives = 1;
        if (hw->floppy_drives > 4) hw->floppy_drives = 4;
        hw->df1_enable = (hw->floppy_drives >= 2) ? 1 : 0;
    }
    else if (!strcmp(k, "hw_map_fire1")) hw->map_fire1 = atoi(v);
    else if (!strcmp(k, "hw_map_fire2")) hw->map_fire2 = atoi(v);
    else if (!strcmp(k, "hw_map_up_jump")) hw->map_up_jump = atoi(v);
    else if (!strcmp(k, "hw_map_space")) hw->map_space = atoi(v);
    else if (!strcmp(k, "hw_key_cross")) hw->map_keys[NEXUS_BTN_CROSS] = atoi(v);
    else if (!strcmp(k, "hw_key_circle")) hw->map_keys[NEXUS_BTN_CIRCLE] = atoi(v);
    else if (!strcmp(k, "hw_key_square")) hw->map_keys[NEXUS_BTN_SQUARE] = atoi(v);
    else if (!strcmp(k, "hw_key_triangle")) hw->map_keys[NEXUS_BTN_TRIANGLE] = atoi(v);
    else if (!strcmp(k, "hw_key_l")) hw->map_keys[NEXUS_BTN_L] = atoi(v);
    else if (!strcmp(k, "hw_key_r")) hw->map_keys[NEXUS_BTN_R] = atoi(v);
    else if (!strcmp(k, "hw_kick")) snprintf(hw->kick_override, sizeof(hw->kick_override), "%s", v);
    else if (!strcmp(k, "hw_hdf0")) snprintf(hw->hdf_slots[0], sizeof(hw->hdf_slots[0]), "%s", v);
    else if (!strcmp(k, "hw_hdf1")) snprintf(hw->hdf_slots[1], sizeof(hw->hdf_slots[1]), "%s", v);
    else if (!strcmp(k, "hw_hdf2")) snprintf(hw->hdf_slots[2], sizeof(hw->hdf_slots[2]), "%s", v);
    else if (!strcmp(k, "hw_hdf3")) snprintf(hw->hdf_slots[3], sizeof(hw->hdf_slots[3]), "%s", v);
}

void nexus_settings_load(void)
{
    nexus_settings_defaults(&g_nexus_settings);
    FILE *f = fopen(NEXUS_SETTINGS_PATH, "r");
    if (!f) {
        nexus_lang_set(g_nexus_settings.language);
        return;
    }
    char line[768];
    while (fgets(line, sizeof(line), f)) {
        trim_crlf(line);
        char *eq = strchr(line, '=');
        if (!eq)
            continue;
        *eq = '\0';
        const char *k = line;
        const char *v = eq + 1;
        if (!strcmp(k, "language")) g_nexus_settings.language = atoi(v);
        else if (!strcmp(k, "theme")) g_nexus_settings.theme = atoi(v);
        else if (!strcmp(k, "font_id")) g_nexus_settings.font_id = atoi(v);
        else if (!strcmp(k, "font_size")) g_nexus_settings.font_size = atoi(v);
        else if (!strcmp(k, "lib_sort")) g_nexus_settings.lib_sort = atoi(v);
        else if (!strcmp(k, "picture_mode")) g_nexus_settings.picture_mode = atoi(v);
        else if (!strcmp(k, "filter_mode")) g_nexus_settings.filter_mode = atoi(v);
        else if (!strcmp(k, "scanlines")) g_nexus_settings.scanlines = atoi(v);
        else if (!strcmp(k, "show_leds")) g_nexus_settings.show_leds = atoi(v);
        else if (!strcmp(k, "show_fps")) g_nexus_settings.show_fps = atoi(v);
        else if (!strcmp(k, "floppy_sound")) g_nexus_settings.floppy_sound = atoi(v);
        else if (!strcmp(k, "autosave_exit")) g_nexus_settings.autosave_exit = atoi(v);
        else if (!strcmp(k, "turbo_default")) g_nexus_settings.turbo_default = atoi(v);
        else if (!strcmp(k, "touch_mouse")) g_nexus_settings.touch_mouse = atoi(v);
        else if (!strcmp(k, "joy_swap")) g_nexus_settings.joy_swap = atoi(v);
        else if (!strcmp(k, "vkbd_theme")) g_nexus_settings.vkbd_theme = atoi(v);
        else if (!strcmp(k, "vkbd_lang")) g_nexus_settings.vkbd_lang = atoi(v);
        else if (!strcmp(k, "vkbd_mod_hold")) g_nexus_settings.vkbd_mod_hold = atoi(v) ? 1 : 0;
        else if (!strcmp(k, "map_fire1")) g_nexus_settings.map_fire1 = atoi(v);
        else if (!strcmp(k, "map_fire2")) g_nexus_settings.map_fire2 = atoi(v);
        else if (!strcmp(k, "map_up_jump")) g_nexus_settings.map_up_jump = atoi(v);
        else if (!strcmp(k, "map_space")) g_nexus_settings.map_space = atoi(v);
        else if (!strcmp(k, "rear_touch")) g_nexus_settings.rear_touch = atoi(v);
        else if (!strcmp(k, "map_mouse_l")) g_nexus_settings.map_mouse_l = atoi(v);
        else if (!strcmp(k, "map_mouse_r")) g_nexus_settings.map_mouse_r = atoi(v);
        else if (!strcmp(k, "map_key_cross")) g_nexus_settings.map_keys[NEXUS_BTN_CROSS] = atoi(v);
        else if (!strcmp(k, "map_key_circle")) g_nexus_settings.map_keys[NEXUS_BTN_CIRCLE] = atoi(v);
        else if (!strcmp(k, "map_key_square")) g_nexus_settings.map_keys[NEXUS_BTN_SQUARE] = atoi(v);
        else if (!strcmp(k, "map_key_triangle")) g_nexus_settings.map_keys[NEXUS_BTN_TRIANGLE] = atoi(v);
        else if (!strcmp(k, "map_key_l")) g_nexus_settings.map_keys[NEXUS_BTN_L] = atoi(v);
        else if (!strcmp(k, "map_key_r")) g_nexus_settings.map_keys[NEXUS_BTN_R] = atoi(v);
        else if (!strcmp(k, "autofire_mode")) g_nexus_settings.autofire_mode = atoi(v);
        else if (!strcmp(k, "autofire_speed")) g_nexus_settings.autofire_speed = atoi(v);
        else if (!strcmp(k, "mouse_sens")) g_nexus_settings.mouse_sens = atoi(v);
        else if (!strcmp(k, "p2_mode")) g_nexus_settings.p2_mode = atoi(v);
        else if (!strcmp(k, "master_vol")) g_nexus_settings.master_vol = atoi(v);
        else if (!strcmp(k, "floppy_vol")) g_nexus_settings.floppy_vol = atoi(v);
        else if (!strcmp(k, "custom_games_dir")) snprintf(g_nexus_settings.custom_games_dir, sizeof(g_nexus_settings.custom_games_dir), "%s", v);
        else if (!strcmp(k, "custom_kick_dir")) snprintf(g_nexus_settings.custom_kick_dir, sizeof(g_nexus_settings.custom_kick_dir), "%s", v);
        else if (!strcmp(k, "custom_font_path")) snprintf(g_nexus_settings.custom_font_path, sizeof(g_nexus_settings.custom_font_path), "%s", v);
        else load_hw_kv(k, v, &g_nexus_settings.global_hw);
    }
    fclose(f);
    if (g_nexus_settings.theme < 0 || g_nexus_settings.theme >= NEXUS_THEME_COUNT)
        g_nexus_settings.theme = NEXUS_THEME_DARK;
    if (g_nexus_settings.font_id < 0 || g_nexus_settings.font_id >= NEXUS_FONT_COUNT)
        g_nexus_settings.font_id = NEXUS_FONT_PGF;
    if (g_nexus_settings.font_size < 0 || g_nexus_settings.font_size >= NEXUS_FSIZE_COUNT)
        g_nexus_settings.font_size = NEXUS_FSIZE_10;
    if (g_nexus_settings.lib_sort < 0 || g_nexus_settings.lib_sort > 3)
        g_nexus_settings.lib_sort = 0;
    if (g_nexus_settings.picture_mode < 0 || g_nexus_settings.picture_mode >= NEXUS_PIC_COUNT)
        g_nexus_settings.picture_mode = NEXUS_PIC_AUTO43;
    if (g_nexus_settings.filter_mode < 0 || g_nexus_settings.filter_mode >= NEXUS_FILTER_COUNT)
        g_nexus_settings.filter_mode = NEXUS_FILTER_SHARP;
    if (g_nexus_settings.scanlines < 0 || g_nexus_settings.scanlines >= NEXUS_SCAN_COUNT)
        g_nexus_settings.scanlines = NEXUS_SCAN_OFF;
    if (g_nexus_settings.map_mouse_l < 0 || g_nexus_settings.map_mouse_l >= NEXUS_BTN_COUNT)
        g_nexus_settings.map_mouse_l = NEXUS_BTN_L;
    if (g_nexus_settings.map_mouse_r < 0 || g_nexus_settings.map_mouse_r >= NEXUS_BTN_COUNT)
        g_nexus_settings.map_mouse_r = NEXUS_BTN_R;
    g_nexus_settings.rear_touch = g_nexus_settings.rear_touch ? 1 : 0;
    g_nexus_settings.autosave_exit = g_nexus_settings.autosave_exit ? 1 : 0;
    if (g_nexus_settings.autofire_mode < 0 || g_nexus_settings.autofire_mode > 3)
        g_nexus_settings.autofire_mode = 0;
    if (g_nexus_settings.autofire_speed < 0 || g_nexus_settings.autofire_speed > 2)
        g_nexus_settings.autofire_speed = 1;
    if (g_nexus_settings.mouse_sens < 0 || g_nexus_settings.mouse_sens > 3)
        g_nexus_settings.mouse_sens = 1;
    if (g_nexus_settings.p2_mode < 0 || g_nexus_settings.p2_mode > 2)
        g_nexus_settings.p2_mode = 0;
    if (g_nexus_settings.master_vol < 0 || g_nexus_settings.master_vol > 100)
        g_nexus_settings.master_vol = 100;
    if (g_nexus_settings.floppy_vol < 0 || g_nexus_settings.floppy_vol > 100)
        g_nexus_settings.floppy_vol = 100;
    for (int i = 0; i < NEXUS_KEYMAP_BUTTONS; i++) {
        if (g_nexus_settings.map_keys[i] < 0 || g_nexus_settings.map_keys[i] >= NEXUS_KEY_COUNT)
            g_nexus_settings.map_keys[i] = NEXUS_KEY_NONE;
    }
    nexus_lang_set(g_nexus_settings.language);
}

void nexus_settings_save(void)
{
    nexus_ensure_dirs();
    FILE *f = fopen(NEXUS_SETTINGS_PATH, "w");
    if (!f)
        return;
    fprintf(f, "language=%d\n", g_nexus_settings.language);
    fprintf(f, "theme=%d\n", g_nexus_settings.theme);
    fprintf(f, "font_id=%d\n", g_nexus_settings.font_id);
    fprintf(f, "font_size=%d\n", g_nexus_settings.font_size);
    fprintf(f, "lib_sort=%d\n", g_nexus_settings.lib_sort);
    fprintf(f, "picture_mode=%d\n", g_nexus_settings.picture_mode);
    fprintf(f, "filter_mode=%d\n", g_nexus_settings.filter_mode);
    fprintf(f, "scanlines=%d\n", g_nexus_settings.scanlines);
    fprintf(f, "show_leds=%d\n", g_nexus_settings.show_leds);
    fprintf(f, "show_fps=%d\n", g_nexus_settings.show_fps);
    fprintf(f, "floppy_sound=%d\n", g_nexus_settings.floppy_sound);
    fprintf(f, "autosave_exit=%d\n", g_nexus_settings.autosave_exit);
    fprintf(f, "turbo_default=%d\n", g_nexus_settings.turbo_default);
    fprintf(f, "touch_mouse=%d\n", g_nexus_settings.touch_mouse);
    fprintf(f, "joy_swap=%d\n", g_nexus_settings.joy_swap);
    fprintf(f, "vkbd_theme=%d\n", g_nexus_settings.vkbd_theme);
    fprintf(f, "vkbd_lang=%d\n", g_nexus_settings.vkbd_lang);
    fprintf(f, "vkbd_mod_hold=%d\n", g_nexus_settings.vkbd_mod_hold);
    fprintf(f, "map_fire1=%d\n", g_nexus_settings.map_fire1);
    fprintf(f, "map_fire2=%d\n", g_nexus_settings.map_fire2);
    fprintf(f, "map_up_jump=%d\n", g_nexus_settings.map_up_jump);
    fprintf(f, "map_space=%d\n", g_nexus_settings.map_space);
    fprintf(f, "rear_touch=%d\n", g_nexus_settings.rear_touch);
    fprintf(f, "map_mouse_l=%d\n", g_nexus_settings.map_mouse_l);
    fprintf(f, "map_mouse_r=%d\n", g_nexus_settings.map_mouse_r);
    fprintf(f, "map_key_cross=%d\n", g_nexus_settings.map_keys[NEXUS_BTN_CROSS]);
    fprintf(f, "map_key_circle=%d\n", g_nexus_settings.map_keys[NEXUS_BTN_CIRCLE]);
    fprintf(f, "map_key_square=%d\n", g_nexus_settings.map_keys[NEXUS_BTN_SQUARE]);
    fprintf(f, "map_key_triangle=%d\n", g_nexus_settings.map_keys[NEXUS_BTN_TRIANGLE]);
    fprintf(f, "map_key_l=%d\n", g_nexus_settings.map_keys[NEXUS_BTN_L]);
    fprintf(f, "map_key_r=%d\n", g_nexus_settings.map_keys[NEXUS_BTN_R]);
    fprintf(f, "autofire_mode=%d\n", g_nexus_settings.autofire_mode);
    fprintf(f, "autofire_speed=%d\n", g_nexus_settings.autofire_speed);
    fprintf(f, "mouse_sens=%d\n", g_nexus_settings.mouse_sens);
    fprintf(f, "p2_mode=%d\n", g_nexus_settings.p2_mode);
    fprintf(f, "master_vol=%d\n", g_nexus_settings.master_vol);
    fprintf(f, "floppy_vol=%d\n", g_nexus_settings.floppy_vol);
    fprintf(f, "custom_games_dir=%s\n", g_nexus_settings.custom_games_dir);
    fprintf(f, "custom_kick_dir=%s\n", g_nexus_settings.custom_kick_dir);
    fprintf(f, "custom_font_path=%s\n", g_nexus_settings.custom_font_path);
    save_hw_kv(f, &g_nexus_settings.global_hw);
    fclose(f);
}

static void profile_path(const char *clean_key, char *out, size_t out_sz)
{
    char safe[128];
    size_t j = 0;
    for (size_t i = 0; clean_key && clean_key[i] && j + 1 < sizeof(safe); i++) {
        unsigned char c = (unsigned char)clean_key[i];
        if (isalnum(c) || c == '-' || c == '_')
            safe[j++] = (char)c;
        else
            safe[j++] = '_';
    }
    safe[j] = '\0';
    snprintf(out, out_sz, "%s/%s.cfg", NEXUS_PROFILES_DIR, safe);
}

int nexus_has_game_profile(const char *clean_key)
{
    char path[NEXUS_MAX_PATH];
    profile_path(clean_key, path, sizeof(path));
    return nexus_file_exists(path);
}

int nexus_load_game_profile(const char *clean_key, NexusHardwareCfg *out)
{
    if (!clean_key || !out)
        return 0;
    char path[NEXUS_MAX_PATH];
    profile_path(clean_key, path, sizeof(path));
    FILE *f = fopen(path, "r");
    if (!f)
        return 0;
    *out = g_nexus_settings.global_hw;
    char line[768];
    while (fgets(line, sizeof(line), f)) {
        trim_crlf(line);
        char *eq = strchr(line, '=');
        if (!eq)
            continue;
        *eq = '\0';
        load_hw_kv(line, eq + 1, out);
    }
    fclose(f);
    return 1;
}

int nexus_save_game_profile(const char *clean_key, const NexusHardwareCfg *hw)
{
    if (!clean_key || !hw)
        return 0;
    nexus_ensure_dirs();
    char path[NEXUS_MAX_PATH];
    profile_path(clean_key, path, sizeof(path));
    FILE *f = fopen(path, "w");
    if (!f)
        return 0;
    save_hw_kv(f, hw);
    fclose(f);
    for (int i = 0; i < g_nexus_game_count; i++) {
        if (!strcasecmp(g_nexus_games[i].clean_key, clean_key))
            g_nexus_games[i].has_profile = 1;
    }
    return 1;
}

void nexus_delete_game_profile(const char *clean_key)
{
    if (!clean_key)
        return;
    char path[NEXUS_MAX_PATH];
    profile_path(clean_key, path, sizeof(path));
    sceIoRemove(path);
    for (int i = 0; i < g_nexus_game_count; i++) {
        if (!strcasecmp(g_nexus_games[i].clean_key, clean_key))
            g_nexus_games[i].has_profile = 0;
    }
}

void nexus_favorites_load(void)
{
    g_fav_count = 0;
    g_recent_count = 0;
    FILE *f = fopen(NEXUS_FAVORITES_PATH, "r");
    if (f) {
        char line[256];
        while (fgets(line, sizeof(line), f) && g_fav_count < 512) {
            trim_crlf(line);
            if (line[0])
                snprintf(g_fav_keys[g_fav_count++], 128, "%s", line);
        }
        fclose(f);
    }
    f = fopen(NEXUS_RECENT_PATH, "r");
    if (f) {
        char line[256];
        while (fgets(line, sizeof(line), f) && g_recent_count < 128) {
            trim_crlf(line);
            if (line[0])
                snprintf(g_recent_keys[g_recent_count++], 128, "%s", line);
        }
        fclose(f);
    }
}

void nexus_favorites_save(void)
{
    nexus_ensure_dirs();
    FILE *f = fopen(NEXUS_FAVORITES_PATH, "w");
    if (f) {
        for (int i = 0; i < g_fav_count; i++)
            fprintf(f, "%s\n", g_fav_keys[i]);
        fclose(f);
    }
    f = fopen(NEXUS_RECENT_PATH, "w");
    if (f) {
        for (int i = 0; i < g_recent_count; i++)
            fprintf(f, "%s\n", g_recent_keys[i]);
        fclose(f);
    }
}

static int is_fav_key(const char *key)
{
    for (int i = 0; i < g_fav_count; i++) {
        if (!strcasecmp(g_fav_keys[i], key))
            return 1;
    }
    return 0;
}

static int recent_rank(const char *key)
{
    for (int i = 0; i < g_recent_count; i++) {
        if (!strcasecmp(g_recent_keys[i], key))
            return i + 1;
    }
    return 0;
}

void nexus_toggle_favorite(int game_index)
{
    if (game_index < 0 || game_index >= g_nexus_game_count)
        return;
    NexusGameEntry *g = &g_nexus_games[game_index];
    if (g->is_favorite) {
        g->is_favorite = 0;
        for (int i = 0; i < g_fav_count; i++) {
            if (!strcasecmp(g_fav_keys[i], g->clean_key)) {
                for (int j = i; j + 1 < g_fav_count; j++)
                    snprintf(g_fav_keys[j], 128, "%s", g_fav_keys[j + 1]);
                g_fav_count--;
                break;
            }
        }
    } else {
        g->is_favorite = 1;
        if (g_fav_count < 512)
            snprintf(g_fav_keys[g_fav_count++], 128, "%s", g->clean_key);
    }
    nexus_favorites_save();
}

void nexus_mark_recent(int game_index)
{
    if (game_index < 0 || game_index >= g_nexus_game_count)
        return;
    const char *key = g_nexus_games[game_index].clean_key;
    int pos = -1;
    for (int i = 0; i < g_recent_count; i++) {
        if (!strcasecmp(g_recent_keys[i], key)) {
            pos = i;
            break;
        }
    }
    if (pos == 0)
        return;
    if (pos > 0) {
        for (int i = pos; i > 0; i--)
            snprintf(g_recent_keys[i], 128, "%s", g_recent_keys[i - 1]);
    } else {
        if (g_recent_count < 128)
            g_recent_count++;
        for (int i = g_recent_count - 1; i > 0; i--)
            snprintf(g_recent_keys[i], 128, "%s", g_recent_keys[i - 1]);
    }
    snprintf(g_recent_keys[0], 128, "%s", key);
    for (int i = 0; i < g_nexus_game_count; i++)
        g_nexus_games[i].recent_order = recent_rank(g_nexus_games[i].clean_key);
    nexus_favorites_save();
}

static int find_stat_idx(const char *key)
{
    if (!key || !key[0])
        return -1;
    for (int i = 0; i < g_stat_count; i++) {
        if (!strcasecmp(g_stats[i].key, key))
            return i;
    }
    return -1;
}

static void stats_save(void)
{
    nexus_ensure_dirs();
    FILE *f = fopen(NEXUS_STATS_PATH, "w");
    if (!f)
        return;
    for (int i = 0; i < g_stat_count; i++)
        fprintf(f, "%s|%u|%u\n", g_stats[i].key, g_stats[i].play_seconds, g_stats[i].launch_count);
    fclose(f);
}

static void apply_stats_to_game(NexusGameEntry *g)
{
    if (!g)
        return;
    int idx = find_stat_idx(g->clean_key);
    if (idx >= 0) {
        g->play_seconds = g_stats[idx].play_seconds;
        g->launch_count = g_stats[idx].launch_count;
    } else {
        g->play_seconds = 0;
        g->launch_count = 0;
    }
}

void nexus_stats_load(void)
{
    g_stat_count = 0;
    g_stats_loaded = 1;
    FILE *f = fopen(NEXUS_STATS_PATH, "r");
    if (!f)
        return;
    char line[256];
    while (fgets(line, sizeof(line), f) && g_stat_count < 1024) {
        trim_crlf(line);
        char *p2 = strrchr(line, '|');
        if (!p2)
            continue;
        *p2 = '\0';
        char *p1 = strrchr(line, '|');
        if (!p1)
            continue;
        *p1 = '\0';
        if (!line[0])
            continue;
        struct NexusStatEntry *st = &g_stats[g_stat_count++];
        snprintf(st->key, sizeof(st->key), "%s", line);
        st->play_seconds = (uint32_t)strtoul(p1 + 1, NULL, 10);
        st->launch_count = (uint32_t)strtoul(p2 + 1, NULL, 10);
    }
    fclose(f);
}

void nexus_stats_record_launch(const char *clean_key)
{
    if (!clean_key || !clean_key[0])
        return;
    if (!g_stats_loaded)
        nexus_stats_load();
    int idx = find_stat_idx(clean_key);
    if (idx < 0) {
        if (g_stat_count >= 1024)
            return;
        idx = g_stat_count++;
        memset(&g_stats[idx], 0, sizeof(g_stats[idx]));
        snprintf(g_stats[idx].key, sizeof(g_stats[idx].key), "%s", clean_key);
    }
    g_stats[idx].launch_count++;
    for (int i = 0; i < g_nexus_game_count; i++) {
        if (!strcasecmp(g_nexus_games[i].clean_key, clean_key)) {
            g_nexus_games[i].launch_count = g_stats[idx].launch_count;
            g_nexus_games[i].play_seconds = g_stats[idx].play_seconds;
        }
    }
    stats_save();
}

void nexus_stats_add_playtime(const char *clean_key, uint32_t add_seconds)
{
    if (!clean_key || !clean_key[0] || add_seconds == 0)
        return;
    if (!g_stats_loaded)
        nexus_stats_load();
    int idx = find_stat_idx(clean_key);
    if (idx < 0) {
        if (g_stat_count >= 1024)
            return;
        idx = g_stat_count++;
        memset(&g_stats[idx], 0, sizeof(g_stats[idx]));
        snprintf(g_stats[idx].key, sizeof(g_stats[idx].key), "%s", clean_key);
    }
    g_stats[idx].play_seconds += add_seconds;
    for (int i = 0; i < g_nexus_game_count; i++) {
        if (!strcasecmp(g_nexus_games[i].clean_key, clean_key)) {
            g_nexus_games[i].launch_count = g_stats[idx].launch_count;
            g_nexus_games[i].play_seconds = g_stats[idx].play_seconds;
        }
    }
    stats_save();
}

void nexus_format_playtime(uint32_t seconds, char *out, size_t out_sz)
{
    if (!out || out_sz == 0)
        return;
    if (seconds == 0) {
        snprintf(out, out_sz, "0m");
    } else if (seconds < 60u) {
        snprintf(out, out_sz, "%us", (unsigned)seconds);
    } else if (seconds < 3600u) {
        snprintf(out, out_sz, "%um", (unsigned)(seconds / 60u));
    } else {
        uint32_t hrs = seconds / 3600u;
        uint32_t mins = (seconds % 3600u) / 60u;
        snprintf(out, out_sz, "%uh %02um", (unsigned)hrs, (unsigned)mins);
    }
}

static void be32_write(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

static uint32_t be32_read(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static uint32_t dos_block_checksum(const uint8_t blk[512])
{
    uint32_t sum = 0;
    for (int i = 0; i < 128; i++)
        sum += be32_read(blk + i * 4);
    return (uint32_t)(0u - sum);
}

static void sanitize_disk_name(const char *src, const char *fallback, char *out_file, size_t file_sz, char *out_vol, size_t vol_sz)
{
    const char *s = (src && src[0]) ? src : fallback;
    size_t j = 0;
    for (size_t i = 0; s[i] && j + 1 < file_sz; i++) {
        unsigned char c = (unsigned char)s[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == ' ')
            out_file[j++] = (char)c;
    }
    while (j > 0 && out_file[j - 1] == ' ')
        j--;
    out_file[j] = '\0';
    if (!out_file[0])
        snprintf(out_file, file_sz, "%s", fallback);
    snprintf(out_vol, vol_sz, "%.30s", out_file);
}

static void pick_unique_disk_path(const char *dir, const char *base, const char *ext, char *out, size_t out_sz)
{
    snprintf(out, out_sz, "%s/%s.%s", dir, base, ext);
    if (!nexus_file_exists(out))
        return;
    for (int n = 2; n < 100; n++) {
        snprintf(out, out_sz, "%s/%s_%d.%s", dir, base, n, ext);
        if (!nexus_file_exists(out))
            return;
    }
}

static int write_zero_bytes(FILE *f, uint8_t *zbuf, size_t zsz, uint64_t bytes)
{
    while (bytes > 0) {
        size_t chunk = bytes > (uint64_t)zsz ? zsz : (size_t)bytes;
        if (fwrite(zbuf, 1, chunk, f) != chunk)
            return 0;
        bytes -= chunk;
    }
    return 1;
}

static int write_amigados_image(const char *path, const char *vol_name, uint32_t total_blocks, int write_boot_stub)
{
    if (!path || total_blocks < 16u)
        return 0;
    uint32_t root_blk = (2u + (total_blocks - 1u)) / 2u;
    uint32_t data_blocks = total_blocks - 2u;
    uint32_t nbm = (data_blocks + 4063u) / 4064u;
    if (nbm == 0u || nbm > 25u || root_blk + nbm >= total_blocks)
        return 0;

    uint8_t *zbuf = (uint8_t *)calloc(1, 65536);
    if (!zbuf)
        return 0;

    uint8_t boot[1024];
    memset(boot, 0, sizeof(boot));
    boot[0] = 'D';
    boot[1] = 'O';
    boot[2] = 'S';
    boot[3] = 0;
    if (write_boot_stub) {
        static const uint8_t stub[38] = {
            0x43, 0xFA, 0x00, 0x18, 0x4E, 0xAE, 0xFF, 0xA0,
            0x4A, 0x80, 0x67, 0x0A, 0x20, 0x40, 0x20, 0x68,
            0x00, 0x16, 0x70, 0x00, 0x4E, 0x75, 0x70, 0xFF,
            0x4E, 0x75, 'd', 'o', 's', '.', 'l', 'i',
            'b', 'r', 'a', 'r', 'y', '\0'
        };
        be32_write(boot + 8, root_blk);
        memcpy(boot + 12, stub, sizeof(stub));
        uint32_t sum = 0;
        for (int i = 0; i < 256; i++) {
            uint32_t w = be32_read(boot + i * 4);
            uint32_t prev = sum;
            sum += w;
            if (sum < prev)
                sum++;
        }
        be32_write(boot + 4, ~sum);
    }

    uint8_t root[512];
    memset(root, 0, sizeof(root));
    be32_write(root + 0, 2u);
    be32_write(root + 12, 72u);
    be32_write(root + 312, 0xFFFFFFFFu);
    for (uint32_t b = 0; b < nbm; b++)
        be32_write(root + 316 + b * 4u, root_blk + 1u + b);

    time_t now = time(NULL);
    long sec78 = (now > 252460800L) ? ((long)now - 252460800L) : 0L;
    uint32_t days = (uint32_t)(sec78 / 86400L);
    uint32_t mins = (uint32_t)((sec78 % 86400L) / 60L);
    be32_write(root + 420, days);
    be32_write(root + 424, mins);
    be32_write(root + 472, days);
    be32_write(root + 476, mins);
    be32_write(root + 484, days);
    be32_write(root + 488, mins);

    size_t vlen = strlen(vol_name);
    if (vlen > 30)
        vlen = 30;
    root[432] = (uint8_t)vlen;
    if (vlen > 0)
        memcpy(root + 433, vol_name, vlen);
    be32_write(root + 508, 1u);
    be32_write(root + 20, dos_block_checksum(root));

    FILE *f = fopen(path, "wb");
    if (!f) {
        free(zbuf);
        return 0;
    }

    int ok = 1;
    if (fwrite(boot, 1, sizeof(boot), f) != sizeof(boot))
        ok = 0;
    if (ok && !write_zero_bytes(f, zbuf, 65536, (uint64_t)(root_blk - 2u) * 512ull))
        ok = 0;
    if (ok && fwrite(root, 1, sizeof(root), f) != sizeof(root))
        ok = 0;

    for (uint32_t b = 0; b < nbm && ok; b++) {
        uint8_t bm[512];
        memset(bm, 0, sizeof(bm));
        for (uint32_t bit = 0; bit < 4064u; bit++) {
            uint32_t blk_no = 2u + b * 4064u + bit;
            if (blk_no < total_blocks && !(blk_no >= root_blk && blk_no <= root_blk + nbm)) {
                size_t off = (size_t)(1u + (bit >> 5)) * 4u;
                uint32_t w = be32_read(bm + off);
                w |= (1u << (bit & 31u));
                be32_write(bm + off, w);
            }
        }
        be32_write(bm + 0, dos_block_checksum(bm));
        if (fwrite(bm, 1, sizeof(bm), f) != sizeof(bm))
            ok = 0;
    }

    uint32_t after_blk = root_blk + 1u + nbm;
    if (ok && after_blk < total_blocks) {
        if (!write_zero_bytes(f, zbuf, 65536, (uint64_t)(total_blocks - after_blk) * 512ull))
            ok = 0;
    }

    fflush(f);
    fclose(f);
    free(zbuf);
    if (!ok)
        remove(path);
    return ok;
}

int nexus_create_blank_adf(const char *vol_name, char *out_path, size_t out_sz)
{
    nexus_ensure_dirs();
    char fbase[64], vname[32], path[NEXUS_MAX_PATH];
    sanitize_disk_name(vol_name, "SaveDisk", fbase, sizeof(fbase), vname, sizeof(vname));
    pick_unique_disk_path(NEXUS_GAMES_DIR "/floppy", fbase, "adf", path, sizeof(path));
    if (!write_amigados_image(path, vname, 1760u, 1))
        return 0;
    if (out_path && out_sz > 0)
        snprintf(out_path, out_sz, "%s", path);
    return 1;
}

int nexus_create_blank_hdf(const char *vol_name, int size_mb, char *out_path, size_t out_sz)
{
    nexus_ensure_dirs();
    if (size_mb < 2 || size_mb > 48)
        size_mb = 20;
    char fbase[64], vname[32], path[NEXUS_MAX_PATH];
    sanitize_disk_name(vol_name, "WorkHD", fbase, sizeof(fbase), vname, sizeof(vname));
    pick_unique_disk_path(NEXUS_GAMES_DIR "/hdf", fbase, "hdf", path, sizeof(path));
    if (!write_amigados_image(path, vname, (uint32_t)size_mb * 2048u, 0))
        return 0;
    if (out_path && out_sz > 0)
        snprintf(out_path, out_sz, "%s", path);
    return 1;
}

static int find_custom_cat_map_idx(const char *key)
{
    if (!key || !key[0])
        return -1;
    for (int i = 0; i < g_custom_cat_map_count; i++) {
        if (!strcasecmp(g_custom_cat_map[i].key, key))
            return i;
    }
    return -1;
}

static void apply_custom_cats_to_game(NexusGameEntry *g)
{
    if (!g)
        return;
    int idx = find_custom_cat_map_idx(g->clean_key);
    g->custom_cat_mask = (idx >= 0) ? g_custom_cat_map[idx].mask : 0u;
}

void nexus_custom_cats_load(void)
{
    g_custom_cat_count = 0;
    g_custom_cat_map_count = 0;
    g_custom_cats_loaded = 1;
    FILE *f = fopen(NEXUS_CUSTOM_CATS_PATH, "r");
    if (!f)
        return;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        trim_crlf(line);
        if (!strncmp(line, "tab=", 4)) {
            if (g_custom_cat_count < NEXUS_MAX_CUSTOM_CATS && line[4]) {
                snprintf(g_custom_cat_names[g_custom_cat_count++], 32, "%s", line + 4);
            }
        } else if (!strncmp(line, "game=", 5) && g_custom_cat_map_count < 1024) {
            char *sep = strrchr(line + 5, '|');
            if (!sep)
                continue;
            *sep = '\0';
            if (!line[5])
                continue;
            uint8_t m = (uint8_t)(strtoul(sep + 1, NULL, 10) & 0xFFu);
            if (m) {
                snprintf(g_custom_cat_map[g_custom_cat_map_count].key, 128, "%s", line + 5);
                g_custom_cat_map[g_custom_cat_map_count].mask = m;
                g_custom_cat_map_count++;
            }
        }
    }
    fclose(f);
}

void nexus_custom_cats_save(void)
{
    nexus_ensure_dirs();
    FILE *f = fopen(NEXUS_CUSTOM_CATS_PATH, "w");
    if (!f)
        return;
    for (int i = 0; i < g_custom_cat_count; i++)
        fprintf(f, "tab=%s\n", g_custom_cat_names[i]);
    uint8_t valid_mask = (g_custom_cat_count >= 8) ? 0xFFu : (uint8_t)((1u << g_custom_cat_count) - 1u);
    for (int i = 0; i < g_custom_cat_map_count; i++) {
        uint8_t m = (uint8_t)(g_custom_cat_map[i].mask & valid_mask);
        if (m)
            fprintf(f, "game=%s|%u\n", g_custom_cat_map[i].key, (unsigned)m);
    }
    fclose(f);
}

int nexus_custom_cat_count(void)
{
    if (!g_custom_cats_loaded)
        nexus_custom_cats_load();
    return g_custom_cat_count;
}

const char *nexus_custom_cat_name(int cat_idx)
{
    if (!g_custom_cats_loaded)
        nexus_custom_cats_load();
    if (cat_idx < 0 || cat_idx >= g_custom_cat_count)
        return "";
    return g_custom_cat_names[cat_idx];
}

int nexus_custom_cat_create(const char *name)
{
    if (!g_custom_cats_loaded)
        nexus_custom_cats_load();
    if (!name || !name[0] || g_custom_cat_count >= NEXUS_MAX_CUSTOM_CATS)
        return -1;
    char clean[32];
    size_t j = 0;
    for (size_t i = 0; name[i] && j + 1 < sizeof(clean); i++) {
        char c = name[i];
        if (c == '\n' || c == '\r' || c == '|')
            c = ' ';
        clean[j++] = c;
    }
    clean[j] = '\0';
    trim_crlf(clean);
    if (!clean[0])
        return -1;
    for (int i = 0; i < g_custom_cat_count; i++) {
        if (!strcasecmp(g_custom_cat_names[i], clean))
            return i;
    }
    int idx = g_custom_cat_count++;
    snprintf(g_custom_cat_names[idx], 32, "%s", clean);
    nexus_custom_cats_save();
    return idx;
}

int nexus_custom_cat_rename(int cat_idx, const char *name)
{
    if (!g_custom_cats_loaded)
        nexus_custom_cats_load();
    if (cat_idx < 0 || cat_idx >= g_custom_cat_count || !name || !name[0])
        return 0;
    char clean[32];
    snprintf(clean, sizeof(clean), "%s", name);
    trim_crlf(clean);
    for (int i = 0; clean[i]; i++) {
        if (clean[i] == '|') clean[i] = ' ';
    }
    if (!clean[0])
        return 0;
    snprintf(g_custom_cat_names[cat_idx], 32, "%s", clean);
    nexus_custom_cats_save();
    return 1;
}

void nexus_custom_cat_delete(int cat_idx)
{
    if (!g_custom_cats_loaded)
        nexus_custom_cats_load();
    if (cat_idx < 0 || cat_idx >= g_custom_cat_count)
        return;
    for (int i = cat_idx; i + 1 < g_custom_cat_count; i++)
        snprintf(g_custom_cat_names[i], 32, "%s", g_custom_cat_names[i + 1]);
    g_custom_cat_count--;

    uint8_t low_mask = (cat_idx == 0) ? 0u : (uint8_t)((1u << cat_idx) - 1u);
    for (int i = 0; i < g_custom_cat_map_count; i++) {
        uint8_t m = g_custom_cat_map[i].mask;
        g_custom_cat_map[i].mask = (uint8_t)((m & low_mask) | ((m >> (cat_idx + 1)) << cat_idx));
    }
    for (int i = 0; i < g_nexus_game_count; i++) {
        uint8_t m = g_nexus_games[i].custom_cat_mask;
        g_nexus_games[i].custom_cat_mask = (uint8_t)((m & low_mask) | ((m >> (cat_idx + 1)) << cat_idx));
    }
    nexus_custom_cats_save();
}

void nexus_custom_cat_toggle_game(int cat_idx, int game_index)
{
    if (!g_custom_cats_loaded)
        nexus_custom_cats_load();
    if (cat_idx < 0 || cat_idx >= g_custom_cat_count || game_index < 0 || game_index >= g_nexus_game_count)
        return;
    NexusGameEntry *g = &g_nexus_games[game_index];
    uint8_t bit = (uint8_t)(1u << cat_idx);
    int idx = find_custom_cat_map_idx(g->clean_key);
    if (idx < 0) {
        if (g_custom_cat_map_count >= 1024)
            return;
        idx = g_custom_cat_map_count++;
        snprintf(g_custom_cat_map[idx].key, 128, "%s", g->clean_key);
        g_custom_cat_map[idx].mask = bit;
    } else {
        g_custom_cat_map[idx].mask ^= bit;
    }
    g->custom_cat_mask = g_custom_cat_map[idx].mask;
    nexus_custom_cats_save();
}

int nexus_custom_cat_has_game(int cat_idx, const NexusGameEntry *g)
{
    if (!g || cat_idx < 0 || cat_idx >= g_custom_cat_count)
        return 0;
    return (g->custom_cat_mask & (uint8_t)(1u << cat_idx)) != 0;
}

static int classify_kickstart(const char *name, uint32_t crc, const char *md5_hex, uint32_t sz)
{
    if (md5_hex && md5_hex[0]) {
        if (!strcasecmp(md5_hex, "0b8442c311caa54fb12ec88eaaa9facf")) return NEXUS_KICK_A500_12;
        if (!strcasecmp(md5_hex, "1fa1f93d3d7b51271dd1356b8b2b45a9")) return NEXUS_KICK_A500_12;
        if (!strcasecmp(md5_hex, "85ad74194e87c08904327de1a9443b7a")) return NEXUS_KICK_A500_12;
        if (!strcasecmp(md5_hex, "82a21c1890cae844b3df741f2762d48d")) return NEXUS_KICK_A500_13;
        if (!strcasecmp(md5_hex, "dc10d7bdd1b6f450773dfb558477c230")) return NEXUS_KICK_A600_205;
        if (!strcasecmp(md5_hex, "465646c9b6729f77eea5314d1f057951")) return NEXUS_KICK_A600_205;
        if (!strcasecmp(md5_hex, "dc36460b1b6d3c74a2232c191b141a46")) return NEXUS_KICK_A600_205;
        if (!strcasecmp(md5_hex, "e40a5dfb3d017ba8779faba30cbd1c8e")) return NEXUS_KICK_A600_205;
        if (!strcasecmp(md5_hex, "e1b93187c806955b331d5aa7e67b87a0")) return NEXUS_KICK_A1200_30;
        if (!strcasecmp(md5_hex, "b7cc148386aa631136f510cd29e42fc3")) return NEXUS_KICK_A1200_30;
        if (!strcasecmp(md5_hex, "646773759326fbac3b2311fd8c8793ee")) return NEXUS_KICK_A1200_31;
        if (!strcasecmp(md5_hex, "9b8bdd5a3fd32c2a5a6f5b1aefc799a5")) return NEXUS_KICK_A4000_31;
        if (!strcasecmp(md5_hex, "9bdedde6a4f33555b4a270c8ca53297d")) return NEXUS_KICK_A4000_31;
        if (!strcasecmp(md5_hex, "43b6dd2202308d78e59d295241439432")) return NEXUS_KICK_A4000_31;
        if (!strcasecmp(md5_hex, "f2f241bf094168cfb9e7805dc2856433")) return NEXUS_KICK_CD32;
        if (!strcasecmp(md5_hex, "5f8924d013dd57a89cf349f4cdedc6b1")) return NEXUS_KICK_CD32;
        if (!strcasecmp(md5_hex, "bb72565701b1b6faece07d68ea5da639")) return NEXUS_KICK_CD32_EXT;
        if (!strcasecmp(md5_hex, "89da1838a24460e4b93f4f0c5d92d48d")) return NEXUS_KICK_CDTV_EXT;
        if (!strcasecmp(md5_hex, "14eee27eb9137e03ba9b654570c662ee")) return NEXUS_KICK_A600_205;
        if (!strcasecmp(md5_hex, "ea2b8e4de1594f8ae5d67922d4009e96")) return NEXUS_KICK_A600_205;
        if (!strcasecmp(md5_hex, "10629857491190d484e33520d32ff377")) return NEXUS_KICK_A1200_31;
        if (!strcasecmp(md5_hex, "24e656d00aaad5ce4e79b6cbd5a036de")) return NEXUS_KICK_A4000_31;
        if (!strcasecmp(md5_hex, "4cbfda4ebe4218d9a660bbfc8cdbf2a7")) return NEXUS_KICK_CD32;
    }
    if (crc == 0xA6CE1636u || crc == 0x11F9E62Cu) return NEXUS_KICK_A500_12;
    if (crc == 0xC4F0F55Fu || crc == 0xC3BDB240u || crc == 0x3525BE88u) return NEXUS_KICK_A500_13;
    if (crc == 0xD6AE3D6Fu || crc == 0x43B0DF7Bu || crc == 0x83028FB5u || crc == 0x64466C2Au || crc == 0xFC24AE0Du) return NEXUS_KICK_A600_205;
    if (crc == 0x6C9B07D2u || crc == 0x6719002Du) return NEXUS_KICK_A1200_30;
    if (crc == 0x1483A091u || crc == 0xBD1FF75Eu) return NEXUS_KICK_A1200_31;
    if (crc == 0x9B2B0AFEu || crc == 0xD6AE3D60u || crc == 0xD55F4000u || crc == 0x9E6AC152u || crc == 0xD6BAE334u) return NEXUS_KICK_A4000_31;
    if (crc == 0x1E62D4A5u) return NEXUS_KICK_CD32;
    if (crc == 0x87746BE2u) return NEXUS_KICK_CD32_EXT;
    if (crc == 0x42BAA124u || crc == 0xC3C4811Fu) return NEXUS_KICK_CDTV_EXT;

    char lo[128];
    lower_str(name, lo, sizeof(lo));
    if (strstr(lo, "cd32") && strstr(lo, "ext")) return NEXUS_KICK_CD32_EXT;
    if (strstr(lo, "cd32") || strstr(lo, "40060")) return NEXUS_KICK_CD32;
    if (strstr(lo, "cdtv")) return NEXUS_KICK_CDTV_EXT;
    if (strstr(lo, "a4000") || strstr(lo, "40068.a4")) return NEXUS_KICK_A4000_31;
    if (strstr(lo, "openkick")) {
        if (strstr(lo, "a1200")) return NEXUS_KICK_A1200_31;
        return NEXUS_KICK_A600_205;
    }
    if (strstr(lo, "a600") || strstr(lo, "37175") || strstr(lo, "37300") || strstr(lo, "37350") || strstr(lo, "2.05") || strstr(lo, "2.04") || strstr(lo, "40063")) return NEXUS_KICK_A600_205;
    if ((strstr(lo, "a500") || strstr(lo, "a2000")) && (strstr(lo, "3.1") || strstr(lo, "kick31"))) return NEXUS_KICK_A600_205;
    if (strstr(lo, "a1200") || strstr(lo, "kick31") || strstr(lo, "3.1") || strstr(lo, "3.2") || strstr(lo, "40068") || strstr(lo, "46143") || strstr(lo, "47096") || strstr(lo, "47102") || strstr(lo, "47111")) return NEXUS_KICK_A1200_31;
    if (strstr(lo, "39106") || strstr(lo, "3.0")) return NEXUS_KICK_A1200_30;
    if (strstr(lo, "34005") || strstr(lo, "kick13") || strstr(lo, "1.3")) return NEXUS_KICK_A500_13;
    if (strstr(lo, "33180") || strstr(lo, "1.2")) return NEXUS_KICK_A500_12;
    if (sz == 262144) return NEXUS_KICK_A500_13;
    return NEXUS_KICK_OTHER;
}

static int file_has_openkick_sig(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return 0;
    uint8_t hdr[32];
    size_t n = fread(hdr, 1, sizeof(hdr), f);
    fclose(f);
    return n >= 32 && hdr[0] == 0x11 && hdr[2] == 0x4e && hdr[3] == 0xf9 && !memcmp(hdr + 24, "OpenKick", 8);
}

static void add_kick_if_valid(const char *full_path, const char *fname)
{
    if (g_nexus_kick_count >= NEXUS_MAX_KICKS)
        return;
    for (int i = 0; i < g_nexus_kick_count; i++) {
        if (!strcasecmp(g_nexus_kicks[i].path, full_path))
            return;
    }
    char lo[128];
    lower_str(fname, lo, sizeof(lo));
    if (!ends_with_ci(lo, ".rom") && !ends_with_ci(lo, ".bin") && !ends_with_ci(lo, ".a500") &&
        !ends_with_ci(lo, ".a600") && !ends_with_ci(lo, ".a1200") &&
        !ends_with_ci(lo, ".a4000") && !ends_with_ci(lo, ".cd32") &&
        !ends_with_ci(lo, ".ext") && !ends_with_ci(lo, ".cdtv") &&
        !strstr(lo, "kick")) {
        return;
    }
    uint32_t sz = 0;
    uint32_t crc = nexus_crc32_file(full_path, &sz);
    if (sz != 262144 && sz != 524288 && sz != 1048576)
        return;
    NexusKickEntry *k = &g_nexus_kicks[g_nexus_kick_count++];
    snprintf(k->path, sizeof(k->path), "%s", full_path);
    snprintf(k->filename, sizeof(k->filename), "%s", fname);
    k->crc32 = crc;
    nexus_md5_file(full_path, k->md5);
    k->size = sz;
    k->kind = classify_kickstart(fname, crc, k->md5, sz);
    if (k->kind == NEXUS_KICK_OTHER && file_has_openkick_sig(full_path))
        k->kind = strstr(lo, "a1200") ? NEXUS_KICK_A1200_31 : (strstr(lo, "a4000") ? NEXUS_KICK_A4000_31 : (strstr(lo, "cd32") ? NEXUS_KICK_CD32 : NEXUS_KICK_A600_205));
}

static int scan_kick_dir_cb(const char *dir, NexusScanProgressCb cb, void *user, int base_pct, int *abort_flag)
{
    if (!dir || !dir[0] || (abort_flag && *abort_flag))
        return 0;
    SceUID dfd = sceIoDopen(dir);
    if (dfd < 0)
        return 0;
    if (cb && cb(nexus_tr(STR_SPLASH_LOADING), dir, g_nexus_game_count, g_nexus_kick_count, base_pct, user)) {
        if (abort_flag) *abort_flag = 1;
        sceIoDclose(dfd);
        return 1;
    }
    SceIoDirent ent;
    while (sceIoDread(dfd, &ent) > 0) {
        if (ent.d_name[0] == '.')
            continue;
        char full[NEXUS_MAX_PATH];
        snprintf(full, sizeof(full), "%s/%s", dir, ent.d_name);
        if (!SCE_S_ISDIR(ent.d_stat.st_mode)) {
            add_kick_if_valid(full, ent.d_name);
            if (cb && cb(nexus_tr(STR_SPLASH_LOADING), full, g_nexus_game_count, g_nexus_kick_count, base_pct, user)) {
                if (abort_flag) *abort_flag = 1;
                sceIoDclose(dfd);
                return 1;
            }
        }
    }
    sceIoDclose(dfd);
    return 0;
}

static void scan_kickstarts_internal(NexusScanProgressCb cb, void *user, int *abort_flag)
{
    g_nexus_kick_count = 0;
    const char *dirs[] = {
        g_nexus_settings.custom_kick_dir,
        NEXUS_KICK_DIR,
        NEXUS_ROOT_DIR,
        "ux0:data/uae4all/kickstarts",
        "ux0:data/uae4all",
        "ux0:data/uae4arm/kickstarts",
        "ux0:data/uae4arm",
        NULL
    };
    int total = 7;
    for (int i = 0; dirs[i]; i++) {
        int pct = 2 + (i * 18) / total;
        if (scan_kick_dir_cb(dirs[i], cb, user, pct, abort_flag))
            break;
    }
}

void nexus_scan_kickstarts(void)
{
    int dummy = 0;
    scan_kickstarts_internal(NULL, NULL, &dummy);
}

const char *nexus_find_kickstart(int kind)
{
    for (int i = 0; i < g_nexus_kick_count; i++) {
        if (g_nexus_kicks[i].kind == kind)
            return g_nexus_kicks[i].path;
    }
    if (kind == NEXUS_KICK_A4000_31) {
        for (int i = 0; i < g_nexus_kick_count; i++) {
            if (g_nexus_kicks[i].kind == NEXUS_KICK_A1200_31)
                return g_nexus_kicks[i].path;
        }
    }
    if (kind == NEXUS_KICK_A1200_31) {
        for (int i = 0; i < g_nexus_kick_count; i++) {
            if (g_nexus_kicks[i].kind == NEXUS_KICK_A1200_30 ||
                g_nexus_kicks[i].kind == NEXUS_KICK_A4000_31)
                return g_nexus_kicks[i].path;
        }
    }
    if (kind == NEXUS_KICK_A600_205) {
        for (int i = 0; i < g_nexus_kick_count; i++) {
            if (g_nexus_kicks[i].kind == NEXUS_KICK_A1200_31 ||
                g_nexus_kicks[i].kind == NEXUS_KICK_A500_13)
                return g_nexus_kicks[i].path;
        }
    }
    if (kind == NEXUS_KICK_A500_13) {
        for (int i = 0; i < g_nexus_kick_count; i++) {
            if (g_nexus_kicks[i].kind == NEXUS_KICK_A500_12 ||
                g_nexus_kicks[i].kind == NEXUS_KICK_A600_205 ||
                g_nexus_kicks[i].kind == NEXUS_KICK_A1200_31)
                return g_nexus_kicks[i].path;
        }
    }
    if (kind != NEXUS_KICK_CD32_EXT && kind != NEXUS_KICK_CDTV_EXT && g_nexus_kick_count > 0) {
        for (int i = 0; i < g_nexus_kick_count; i++) {
            if (g_nexus_kicks[i].kind != NEXUS_KICK_CD32_EXT &&
                g_nexus_kicks[i].kind != NEXUS_KICK_CDTV_EXT)
                return g_nexus_kicks[i].path;
        }
    }
    return NULL;
}

const char *nexus_find_kickstart_by_crc(uint32_t crc)
{
    for (int i = 0; i < g_nexus_kick_count; i++) {
        if (g_nexus_kicks[i].crc32 == crc)
            return g_nexus_kicks[i].path;
    }
    return NULL;
}

const char *nexus_find_kickstart_by_md5(const char *md5_hex)
{
    if (!md5_hex || !md5_hex[0])
        return NULL;
    for (int i = 0; i < g_nexus_kick_count; i++) {
        if (g_nexus_kicks[i].md5[0] && !strcasecmp(g_nexus_kicks[i].md5, md5_hex))
            return g_nexus_kicks[i].path;
    }
    return NULL;
}

int nexus_kick_ok_for_preset(int preset)
{
    switch (preset) {
    case NEXUS_PRESET_A500: return nexus_find_kickstart(NEXUS_KICK_A500_13) != NULL;
    case NEXUS_PRESET_A500P: return nexus_find_kickstart(NEXUS_KICK_A600_205) != NULL;
    case NEXUS_PRESET_A1200:
    case NEXUS_PRESET_A1200_JIT: return nexus_find_kickstart(NEXUS_KICK_A1200_31) != NULL;
    case NEXUS_PRESET_A4000_RTG: return nexus_find_kickstart(NEXUS_KICK_A4000_31) != NULL;
    case NEXUS_PRESET_CD32: {
        if (nexus_find_kickstart(NEXUS_KICK_CD32_EXT) != NULL && nexus_find_kickstart(NEXUS_KICK_CD32) != NULL)
            return 1;
        for (int i = 0; i < g_nexus_kick_count; i++) {
            if (g_nexus_kicks[i].kind == NEXUS_KICK_CD32 && g_nexus_kicks[i].size >= 1048576u)
                return 1;
        }
        return 0;
    }
    case NEXUS_PRESET_CDTV: return nexus_find_kickstart(NEXUS_KICK_A500_13) != NULL && nexus_find_kickstart(NEXUS_KICK_CDTV_EXT) != NULL;
    default: return g_nexus_kick_count > 0;
    }
}

int nexus_kick_ok_for_game(const NexusGameEntry *g, const NexusHardwareCfg *hw)
{
    if (hw && hw->kick_override[0] && nexus_file_exists(hw->kick_override))
        return 1;
    if (!g)
        return g_nexus_kick_count > 0;
    if (g->format == NEXUS_FMT_CD32)
        return nexus_kick_ok_for_preset(NEXUS_PRESET_CD32);
    if (g->format == NEXUS_FMT_CDTV)
        return nexus_kick_ok_for_preset(NEXUS_PRESET_CDTV);
    return nexus_kick_ok_for_preset(hw ? hw->preset : g->preset_hint);
}

int nexus_is_rdb_hdf(const char *path)
{
    BlockFile *bf = bf_open(path, "rb");
    if (!bf)
        return 0;
    unsigned char buf[512];
    int found = 0;
    for (int sec = 0; sec < 16; sec++) {
        if (bf_read(buf, 1, 512, bf) != 512)
            break;
        if (memcmp(buf, "RDSK", 4) == 0) {
            found = 1;
            break;
        }
    }
    bf_close(bf);
    return found;
}

static int dir_has_slave(const char *dir)
{
    SceUID dfd = sceIoDopen(dir);
    if (dfd < 0)
        return 0;
    SceIoDirent ent;
    int found = 0;
    while (sceIoDread(dfd, &ent) > 0) {
        if (ent.d_name[0] == '.')
            continue;
        if (!SCE_S_ISDIR(ent.d_stat.st_mode) && ends_with_ci(ent.d_name, ".slave")) {
            found = 1;
            break;
        }
    }
    sceIoDclose(dfd);
    return found;
}

static int find_game_by_group(const char *group_key, int fmt)
{
    for (int i = 0; i < g_nexus_game_count; i++) {
        if (g_nexus_games[i].format == fmt && !strcasecmp(g_nexus_games[i].clean_key, group_key))
            return i;
    }
    return -1;
}

static int cmp_str_ci(const void *a, const void *b)
{
    const char *sa = (const char *)a;
    const char *sb = (const char *)b;
    while (*sa && *sb) {
        if (isdigit((unsigned char)*sa) && isdigit((unsigned char)*sb)) {
            char *ea = NULL;
            char *eb = NULL;
            unsigned long na = strtoul(sa, &ea, 10);
            unsigned long nb = strtoul(sb, &eb, 10);
            if (na != nb)
                return (na < nb) ? -1 : 1;
            sa = ea;
            sb = eb;
        } else {
            int ca = tolower((unsigned char)*sa);
            int cb = tolower((unsigned char)*sb);
            if (ca != cb)
                return ca - cb;
            sa++;
            sb++;
        }
    }
    return (*sa ? 1 : (*sb ? -1 : 0));
}

static int cmp_games(const void *a, const void *b)
{
    const NexusGameEntry *ga = (const NexusGameEntry *)a;
    const NexusGameEntry *gb = (const NexusGameEntry *)b;
    if (ga->format == NEXUS_FMT_SYSTEM && gb->format != NEXUS_FMT_SYSTEM)
        return 1;
    if (gb->format == NEXUS_FMT_SYSTEM && ga->format != NEXUS_FMT_SYSTEM)
        return -1;
    return strcasecmp(ga->title, gb->title);
}

static int zip_contains_slave(const char *path)
{
    struct archive *a = archive_read_new();
    if (!a)
        return 0;
    archive_read_support_format_zip(a);
    if (archive_read_open_filename(a, path, 16384) != ARCHIVE_OK) {
        archive_read_free(a);
        return 0;
    }
    struct archive_entry *ent;
    int found = 0;
    int count = 0;
    while (count < 256 && archive_read_next_header(a, &ent) == ARCHIVE_OK) {
        const char *name = archive_entry_pathname(ent);
        if (name && ends_with_ci(name, ".slave")) {
            found = 1;
            break;
        }
        archive_read_data_skip(a);
        count++;
    }
    archive_read_close(a);
    archive_read_free(a);
    return found;
}

static int cd_format_priority(const char *path)
{
    if (ends_with_ci(path, ".cue")) return 4;
    if (ends_with_ci(path, ".ccd")) return 3;
    if (ends_with_ci(path, ".mds")) return 2;
    if (ends_with_ci(path, ".nrg")) return 1;
    return 0;
}

static void add_game_file(const char *full_path, const char *fname, const char *dir_hint)
{
    if (!nexus_ensure_games_buf() || g_nexus_game_count >= NEXUS_MAX_GAMES)
        return;

    char lo_dir[256];
    char lo_name[256];
    lower_str(dir_hint, lo_dir, sizeof(lo_dir));
    lower_str(fname, lo_name, sizeof(lo_name));

    int fmt = -1;
    int is_archive_whd = 0;
    int preset_hint = g_nexus_settings.global_hw.preset;

    if (ends_with_ci(lo_name, ".adf") || ends_with_ci(lo_name, ".adz")) {
        fmt = NEXUS_FMT_ADF;
        preset_hint = strstr(lo_name, "aga") ? NEXUS_PRESET_A1200 : NEXUS_PRESET_A500;
    } else if (ends_with_ci(lo_name, ".ipf")) {
        fmt = NEXUS_FMT_IPF;
        preset_hint = strstr(lo_name, "aga") ? NEXUS_PRESET_A1200 : NEXUS_PRESET_A500;
    } else if (ends_with_ci(lo_name, ".dms") || ends_with_ci(lo_name, ".fdi") || ends_with_ci(lo_name, ".wrp")) {
        fmt = NEXUS_FMT_DMS;
        preset_hint = strstr(lo_name, "aga") ? NEXUS_PRESET_A1200 : NEXUS_PRESET_A500;
    } else if (ends_with_ci(lo_name, ".lha")) {
        fmt = NEXUS_FMT_LHA;
        is_archive_whd = 1;
        preset_hint = NEXUS_PRESET_A1200;
    } else if (ends_with_ci(lo_name, ".zip")) {
        if (strstr(lo_dir, "whd") || strstr(lo_name, "whd") || zip_contains_slave(full_path)) {
            fmt = NEXUS_FMT_WHDLOAD;
            is_archive_whd = 1;
            preset_hint = NEXUS_PRESET_A1200;
        } else {
            fmt = NEXUS_FMT_ADF;
            preset_hint = NEXUS_PRESET_A500;
        }
    } else if (ends_with_ci(lo_name, ".hdf") || ends_with_ci(lo_name, ".vhd")) {
        fmt = NEXUS_FMT_HDF;
        preset_hint = NEXUS_PRESET_A1200;
    } else if (ends_with_ci(lo_name, ".iso") || ends_with_ci(lo_name, ".cue") ||
               ends_with_ci(lo_name, ".ccd") || ends_with_ci(lo_name, ".nrg") ||
               ends_with_ci(lo_name, ".mds")) {
        if (strstr(lo_dir, "cdtv") || strstr(lo_name, "cdtv")) {
            fmt = NEXUS_FMT_CDTV;
            preset_hint = NEXUS_PRESET_CDTV;
        } else {
            fmt = NEXUS_FMT_CD32;
            preset_hint = NEXUS_PRESET_CD32;
        }
    } else if (ends_with_ci(lo_name, ".uae")) {
        fmt = NEXUS_FMT_UAE;
    } else {
        return;
    }

    char clean[128];
    char group[128];
    nexus_clean_title(fname, clean, sizeof(clean));
    if (fmt == NEXUS_FMT_ADF || fmt == NEXUS_FMT_IPF || fmt == NEXUS_FMT_DMS) {
        nexus_strip_disk_suffix(fname, group, sizeof(group));
        if (!group[0])
            snprintf(group, sizeof(group), "%s", clean);
        int existing = find_game_by_group(group, fmt);
        if (existing >= 0) {
            NexusGameEntry *eg = &g_nexus_games[existing];
            for (int i = 0; i < eg->disk_count; i++) {
                if (!strcasecmp(eg->disks[i], full_path))
                    return;
            }
            if (eg->disk_count < NEXUS_MAX_DISKS) {
                snprintf(eg->disks[eg->disk_count++], NEXUS_MAX_PATH, "%s", full_path);
                qsort(eg->disks, (size_t)eg->disk_count, sizeof(eg->disks[0]), cmp_str_ci);
                snprintf(eg->primary_path, sizeof(eg->primary_path), "%s", eg->disks[0]);
            }
            return;
        }
    } else {
        snprintf(group, sizeof(group), "%s", clean);
        int existing = find_game_by_group(group, fmt);
        if (existing >= 0) {
            if ((fmt == NEXUS_FMT_CD32 || fmt == NEXUS_FMT_CDTV) &&
                cd_format_priority(full_path) > cd_format_priority(g_nexus_games[existing].primary_path)) {
                snprintf(g_nexus_games[existing].primary_path, NEXUS_MAX_PATH, "%s", full_path);
                snprintf(g_nexus_games[existing].disks[0], NEXUS_MAX_PATH, "%s", full_path);
            }
            return;
        }
    }

    NexusGameEntry *g = &g_nexus_games[g_nexus_game_count++];
    memset(g, 0, sizeof(*g));
    snprintf(g->title, sizeof(g->title), "%s", group);
    snprintf(g->clean_key, sizeof(g->clean_key), "%s", group);
    snprintf(g->primary_path, sizeof(g->primary_path), "%s", full_path);
    snprintf(g->disks[0], sizeof(g->disks[0]), "%s", full_path);
    g->disk_count = 1;
    g->format = fmt;
    g->is_archive_whd = is_archive_whd;
    g->is_rdb_hdf = (fmt == NEXUS_FMT_HDF) ? nexus_is_rdb_hdf(full_path) : 0;
    g->preset_hint = preset_hint;
    g->is_favorite = is_fav_key(g->clean_key);
    g->recent_order = recent_rank(g->clean_key);
    g->has_profile = nexus_has_game_profile(g->clean_key);
    apply_stats_to_game(g);
    apply_custom_cats_to_game(g);
}

static void add_whd_folder(const char *full_path, const char *dname)
{
    if (g_nexus_game_count >= NEXUS_MAX_GAMES)
        return;
    char clean[128];
    nexus_clean_title(dname, clean, sizeof(clean));
    if (find_game_by_group(clean, NEXUS_FMT_WHDLOAD) >= 0)
        return;
    NexusGameEntry *g = &g_nexus_games[g_nexus_game_count++];
    memset(g, 0, sizeof(*g));
    snprintf(g->title, sizeof(g->title), "%s", clean);
    snprintf(g->clean_key, sizeof(g->clean_key), "%s", clean);
    snprintf(g->primary_path, sizeof(g->primary_path), "%s", full_path);
    snprintf(g->disks[0], sizeof(g->disks[0]), "%s", full_path);
    g->disk_count = 1;
    g->format = NEXUS_FMT_WHDLOAD;
    g->is_archive_whd = 0;
    g->preset_hint = NEXUS_PRESET_A1200;
    g->is_favorite = is_fav_key(g->clean_key);
    g->recent_order = recent_rank(g->clean_key);
    g->has_profile = nexus_has_game_profile(g->clean_key);
    apply_stats_to_game(g);
    apply_custom_cats_to_game(g);
}

struct ScanCbCtx {
    NexusScanProgressCb cb;
    void *user;
    int pct;
    int step;
    int abort_flag;
};

static void scan_dir_recursive_cb(const char *dir, int depth, ScanCbCtx *sc)
{
    if (!dir || !dir[0] || depth > 2 || g_nexus_game_count >= NEXUS_MAX_GAMES)
        return;
    if (sc && sc->abort_flag)
        return;
    char lo[256];
    lower_str(dir, lo, sizeof(lo));
    if (strstr(lo, "kickstarts") || strstr(lo, "whdload_sys") ||
        strstr(lo, "whdload-system") || strstr(lo, "whdsaves") ||
        strstr(lo, "whdload_cache") || strstr(lo, "whdload_saves") ||
        strstr(lo, "savestates") || strstr(lo, "covers") || strstr(lo, "profiles")) {
        return;
    }
    SceUID dfd = sceIoDopen(dir);
    if (dfd < 0)
        return;
    if (sc && sc->cb) {
        if (sc->cb(nexus_tr(STR_SCANNING), dir, g_nexus_game_count, g_nexus_kick_count, sc->pct, sc->user)) {
            sc->abort_flag = 1;
            sceIoDclose(dfd);
            return;
        }
    }
    SceIoDirent ent;
    while (sceIoDread(dfd, &ent) > 0 && g_nexus_game_count < NEXUS_MAX_GAMES) {
        if (sc && sc->abort_flag)
            break;
        if (ent.d_name[0] == '.')
            continue;
        char full[NEXUS_MAX_PATH];
        snprintf(full, sizeof(full), "%s/%s", dir, ent.d_name);
        if (SCE_S_ISDIR(ent.d_stat.st_mode)) {
            if (dir_has_slave(full)) {
                add_whd_folder(full, ent.d_name);
            } else {
                scan_dir_recursive_cb(full, depth + 1, sc);
            }
        } else {
            add_game_file(full, ent.d_name, dir);
        }
        if (sc && sc->cb && ((++sc->step % 12) == 0)) {
            if (sc->cb(nexus_tr(STR_SCANNING), full, g_nexus_game_count, g_nexus_kick_count, sc->pct, sc->user)) {
                sc->abort_flag = 1;
                break;
            }
        }
    }
    sceIoDclose(dfd);
}

static void add_system_entries(void)
{
    int presets[5] = {
        NEXUS_PRESET_A500,
        NEXUS_PRESET_A500P,
        NEXUS_PRESET_A1200,
        NEXUS_PRESET_A1200_JIT,
        NEXUS_PRESET_A4000_RTG
    };
    for (int i = 0; i < 5 && g_nexus_game_count < NEXUS_MAX_GAMES; i++) {
        char key[16];
        snprintf(key, sizeof(key), "SYS_%d", presets[i]);
        if (find_game_by_group(key, NEXUS_FMT_SYSTEM) >= 0)
            continue;
        NexusGameEntry *g = &g_nexus_games[g_nexus_game_count++];
        memset(g, 0, sizeof(*g));
        snprintf(g->title, sizeof(g->title), "%s", nexus_preset_name(presets[i]));
        snprintf(g->clean_key, sizeof(g->clean_key), "%s", key);
        snprintf(g->primary_path, sizeof(g->primary_path), "sys://%d", presets[i]);
        g->disk_count = 0;
        g->format = NEXUS_FMT_SYSTEM;
        g->preset_hint = presets[i];
        g->is_favorite = is_fav_key(g->clean_key);
        g->recent_order = recent_rank(g->clean_key);
        g->has_profile = nexus_has_game_profile(g->clean_key);
        apply_stats_to_game(g);
        apply_custom_cats_to_game(g);
    }
}

struct NexusLibCacheHdr {
    uint32_t magic;
    int32_t kick_count;
    int32_t game_count;
};

int nexus_load_library_cache(void)
{
    if (!nexus_ensure_games_buf())
        return 0;
    FILE *f = fopen(NEXUS_LIB_CACHE_PATH, "rb");
    if (!f)
        return 0;
    struct NexusLibCacheHdr hdr;
    if (fread(&hdr, 1, sizeof(hdr), f) != sizeof(hdr) || hdr.magic != NEXUS_LIB_CACHE_MAGIC) {
        fclose(f);
        return 0;
    }
    if (hdr.kick_count < 0 || hdr.kick_count > NEXUS_MAX_KICKS ||
        hdr.game_count < 0 || hdr.game_count > NEXUS_MAX_GAMES) {
        fclose(f);
        return 0;
    }
    if (hdr.kick_count > 0) {
        if ((int32_t)fread(g_nexus_kicks, sizeof(NexusKickEntry), (size_t)hdr.kick_count, f) != hdr.kick_count) {
            fclose(f);
            return 0;
        }
    }
    if (hdr.game_count > 0) {
        if ((int32_t)fread(g_nexus_games, sizeof(NexusGameEntry), (size_t)hdr.game_count, f) != hdr.game_count) {
            fclose(f);
            return 0;
        }
    }
    fclose(f);
    g_nexus_kick_count = hdr.kick_count;
    g_nexus_game_count = hdr.game_count;
    nexus_favorites_load();
    nexus_stats_load();
    nexus_custom_cats_load();
    for (int i = 0; i < g_nexus_game_count; i++) {
        g_nexus_games[i].is_favorite = is_fav_key(g_nexus_games[i].clean_key);
        g_nexus_games[i].recent_order = recent_rank(g_nexus_games[i].clean_key);
        g_nexus_games[i].has_profile = nexus_has_game_profile(g_nexus_games[i].clean_key);
        apply_stats_to_game(&g_nexus_games[i]);
        apply_custom_cats_to_game(&g_nexus_games[i]);
    }
    return 1;
}

void nexus_save_library_cache(void)
{
    FILE *f = fopen(NEXUS_LIB_CACHE_PATH, "wb");
    if (!f)
        return;
    struct NexusLibCacheHdr hdr;
    hdr.magic = NEXUS_LIB_CACHE_MAGIC;
    hdr.kick_count = g_nexus_kick_count;
    hdr.game_count = g_nexus_game_count;
    fwrite(&hdr, 1, sizeof(hdr), f);
    if (g_nexus_kick_count > 0)
        fwrite(g_nexus_kicks, sizeof(NexusKickEntry), (size_t)g_nexus_kick_count, f);
    if (g_nexus_game_count > 0)
        fwrite(g_nexus_games, sizeof(NexusGameEntry), (size_t)g_nexus_game_count, f);
    fclose(f);
}

void nexus_scan_library_cb(NexusScanProgressCb cb, void *user)
{
    if (!nexus_ensure_games_buf())
        return;
    g_nexus_game_count = 0;
    nexus_favorites_load();
    nexus_stats_load();
    nexus_custom_cats_load();

    struct ScanCbCtx sc;
    sc.cb = cb;
    sc.user = user;
    sc.pct = 0;
    sc.step = 0;
    sc.abort_flag = 0;

    scan_kickstarts_internal(cb, user, &sc.abort_flag);

    const char *dirs[] = {
        g_nexus_settings.custom_games_dir,
        NEXUS_GAMES_DIR,
        "ux0:data/uae4all/roms",
        "ux0:data/uae4all/games",
        "ux0:data/uae4all/whdload",
        "ux0:data/uae4all/hdf",
        "ux0:data/uae4all/cd32",
        "ux0:data/uae4all/adf",
        "ux0:data/uae4all/configs",
        "ux0:data/uae4arm/roms",
        "ux0:data/uae4arm/games",
        "ux0:data/uae4arm/whdload",
        "ux0:data/uae4arm/hdf",
        "ux0:data/uae4arm/cd32",
        NULL
    };
    int total_dirs = 14;
    for (int i = 0; dirs[i] && !sc.abort_flag; i++) {
        sc.pct = 20 + (i * 78) / total_dirs;
        scan_dir_recursive_cb(dirs[i], 0, &sc);
    }

    if (sc.abort_flag) {
        int saved_kicks = g_nexus_kick_count;
        NexusKickEntry tmp_kicks[NEXUS_MAX_KICKS];
        if (saved_kicks > 0)
            memcpy(tmp_kicks, g_nexus_kicks, (size_t)saved_kicks * sizeof(NexusKickEntry));
        int scanned_games = g_nexus_game_count;
        if (nexus_load_library_cache()) {
            if (saved_kicks > 0 && g_nexus_kick_count == 0) {
                memcpy(g_nexus_kicks, tmp_kicks, (size_t)saved_kicks * sizeof(NexusKickEntry));
                g_nexus_kick_count = saved_kicks;
            }
            if (cb)
                cb(nexus_tr(STR_SPLASH_CACHED), "", g_nexus_game_count, g_nexus_kick_count, 100, user);
        } else {
            g_nexus_game_count = scanned_games;
        }
    }

    add_system_entries();
    qsort(g_nexus_games, (size_t)g_nexus_game_count, sizeof(g_nexus_games[0]), cmp_games);

    if (!sc.abort_flag) {
        nexus_save_library_cache();
        if (cb)
            cb(nexus_tr(STR_SCANNING), "", g_nexus_game_count, g_nexus_kick_count, 100, user);
    }
}

void nexus_scan_library(void)
{
    nexus_scan_library_cb(NULL, NULL);
}

int nexus_find_cover(NexusGameEntry *g)
{
    if (!g)
        return 0;
    if (g->cover_checked)
        return g->cover_path[0] != '\0';
    g->cover_checked = 1;
    g->cover_path[0] = '\0';

    const char *dirs[] = {
        NEXUS_COVERS_DIR,
        "ux0:data/uae4all/covers",
        "ux0:data/uae4all/thumbs",
        "ux0:data/uae4arm/covers",
        NULL
    };
    const char *exts[] = { ".png", ".jpg", ".jpeg", NULL };
    char try_path[NEXUS_MAX_PATH];
    for (int d = 0; dirs[d]; d++) {
        for (int e = 0; exts[e]; e++) {
            snprintf(try_path, sizeof(try_path), "%s/%s%s", dirs[d], g->clean_key, exts[e]);
            if (nexus_file_exists(try_path)) {
                snprintf(g->cover_path, sizeof(g->cover_path), "%s", try_path);
                return 1;
            }
            snprintf(try_path, sizeof(try_path), "%s/%s%s", dirs[d], g->title, exts[e]);
            if (nexus_file_exists(try_path)) {
                snprintf(g->cover_path, sizeof(g->cover_path), "%s", try_path);
                return 1;
            }
        }
    }
    return 0;
}

int nexus_build_launch_context(const NexusGameEntry *g, NexusLaunchContext *out)
{
    if (!g || !out)
        return 0;
    memset(out, 0, sizeof(*out));
    out->game = *g;

    if (!nexus_load_game_profile(g->clean_key, &out->hw)) {
        nexus_hw_apply_preset(&out->hw, g->preset_hint);
        out->hw.sound_stereo = g_nexus_settings.global_hw.sound_stereo;
        out->hw.sound_filter = g_nexus_settings.global_hw.sound_filter;
        out->hw.sound_interp = g_nexus_settings.global_hw.sound_interp;
        out->hw.floppy_speed = g_nexus_settings.global_hw.floppy_speed;
        out->hw.df1_enable = g_nexus_settings.global_hw.df1_enable;
        out->hw.floppy_drives = g_nexus_settings.global_hw.floppy_drives >= 1 ? g_nexus_settings.global_hw.floppy_drives : (out->hw.df1_enable ? 2 : 1);
        if ((g->format == NEXUS_FMT_ADF || g->format == NEXUS_FMT_IPF || g->format == NEXUS_FMT_DMS) && g->disk_count > out->hw.floppy_drives) {
            int auto_drv = g->disk_count > 4 ? 4 : g->disk_count;
            if (auto_drv > out->hw.floppy_drives)
                out->hw.floppy_drives = auto_drv;
            out->hw.df1_enable = (out->hw.floppy_drives >= 2) ? 1 : 0;
        }
        out->hw.line_doubling = g_nexus_settings.global_hw.line_doubling;
        out->hw.fast_copper = g_nexus_settings.global_hw.fast_copper;
        for (int i = 0; i < 4; i++)
            snprintf(out->hw.hdf_slots[i], sizeof(out->hw.hdf_slots[i]), "%s", g_nexus_settings.global_hw.hdf_slots[i]);
        if ((g->format == NEXUS_FMT_WHDLOAD || g->format == NEXUS_FMT_LHA || g->format == NEXUS_FMT_HDF) && g_nexus_settings.global_hw.jit_enable) {
            out->hw.jit_enable = g_nexus_settings.global_hw.jit_enable;
            out->hw.cpu_model = g_nexus_settings.global_hw.cpu_model >= 68020 ? g_nexus_settings.global_hw.cpu_model : 68030;
            out->hw.fpu_model = g_nexus_settings.global_hw.fpu_model;
            out->hw.jit_cache_kb = g_nexus_settings.global_hw.jit_cache_kb > 0 ? g_nexus_settings.global_hw.jit_cache_kb : 8192;
            out->hw.z3_mb = g_nexus_settings.global_hw.z3_mb;
            out->hw.rtg_mb = g_nexus_settings.global_hw.rtg_mb;
            out->hw.bsdsocket = g_nexus_settings.global_hw.bsdsocket;
        }
    } else {
        if (out->hw.floppy_drives < 1 || out->hw.floppy_drives > 4)
            out->hw.floppy_drives = out->hw.df1_enable ? 2 : 1;
        out->hw.df1_enable = (out->hw.floppy_drives >= 2) ? 1 : 0;
        if (out->hw.jit_enable && out->hw.cpu_model < 68020)
            out->hw.cpu_model = 68020;
    }

    out->is_whdload = (g->format == NEXUS_FMT_WHDLOAD || g->format == NEXUS_FMT_LHA);
    out->is_hdf = (g->format == NEXUS_FMT_HDF);
    out->is_cd32 = (g->format == NEXUS_FMT_CD32);
    out->is_cdtv = (g->format == NEXUS_FMT_CDTV);
    out->is_cd = out->is_cd32 || out->is_cdtv;
    if (out->is_cd && ends_with_ci(out->game.primary_path, ".iso")) {
        char alt[NEXUS_MAX_PATH];
        snprintf(alt, sizeof(alt), "%s", out->game.primary_path);
        size_t al = strlen(alt);
        if (al > 4) {
            snprintf(alt + al - 4, 5, ".cue");
            if (nexus_file_exists(alt)) {
                snprintf(out->game.primary_path, sizeof(out->game.primary_path), "%s", alt);
            } else {
                snprintf(alt + al - 4, 5, ".ccd");
                if (nexus_file_exists(alt))
                    snprintf(out->game.primary_path, sizeof(out->game.primary_path), "%s", alt);
            }
        }
    }
    out->is_uae = (g->format == NEXUS_FMT_UAE);
    out->is_system = (g->format == NEXUS_FMT_SYSTEM);
    out->is_rdb = g->is_rdb_hdf;

    const char *kick = NULL;
    if (out->hw.kick_override[0] && nexus_file_exists(out->hw.kick_override)) {
        kick = out->hw.kick_override;
    } else if (out->is_cd32) {
        kick = nexus_find_kickstart(NEXUS_KICK_CD32);
        const char *ext = nexus_find_kickstart(NEXUS_KICK_CD32_EXT);
        if (ext)
            snprintf(out->kick_ext_path, sizeof(out->kick_ext_path), "%s", ext);
    } else if (out->is_cdtv) {
        kick = nexus_find_kickstart(NEXUS_KICK_A500_13);
        const char *ext = nexus_find_kickstart(NEXUS_KICK_CDTV_EXT);
        if (ext)
            snprintf(out->kick_ext_path, sizeof(out->kick_ext_path), "%s", ext);
    } else if (out->hw.cpu_model >= 68040) {
        kick = nexus_find_kickstart(NEXUS_KICK_A4000_31);
    } else if (out->hw.chipset == 2 || out->hw.cpu_model >= 68020 || out->is_whdload) {
        kick = nexus_find_kickstart(NEXUS_KICK_A1200_31);
    } else if (out->hw.chipset == 1) {
        kick = nexus_find_kickstart(NEXUS_KICK_A600_205);
    } else {
        kick = nexus_find_kickstart(NEXUS_KICK_A500_13);
    }
    if (kick)
        snprintf(out->kick_path, sizeof(out->kick_path), "%s", kick);

    return 1;
}

void nexus_save_pending_launch(const NexusLaunchContext *ctx)
{
    if (!ctx)
        return;
    nexus_ensure_dirs();
    FILE *f = fopen(NEXUS_PENDING_PATH, "wb");
    if (!f)
        return;
    fwrite(ctx, 1, sizeof(*ctx), f);
    fclose(f);
}

int nexus_load_pending_launch(NexusLaunchContext *ctx)
{
    if (!ctx)
        return 0;
    FILE *f = fopen(NEXUS_PENDING_PATH, "rb");
    if (!f)
        return 0;
    size_t n = fread(ctx, 1, sizeof(*ctx), f);
    fclose(f);
    sceIoRemove(NEXUS_PENDING_PATH);
    return n == sizeof(*ctx);
}

void nexus_clear_pending_launch(void)
{
    sceIoRemove(NEXUS_PENDING_PATH);
}

void nexus_set_skip_scan(void)
{
    nexus_ensure_dirs();
    FILE *f = fopen(NEXUS_SKIP_SCAN_PATH, "wb");
    if (f)
        fclose(f);
}

int nexus_take_skip_scan(void)
{
    int had = nexus_file_exists(NEXUS_SKIP_SCAN_PATH) ? 1 : 0;
    if (had)
        sceIoRemove(NEXUS_SKIP_SCAN_PATH);
    return had;
}

extern std::vector<std::string> vita_core_options;
extern bool vita_core_drives;

static bool nexus_rdb_cb(const std::string &path)
{
    return nexus_is_rdb_hdf(path.c_str()) != 0;
}

static int nearest_idx(int val, const int *table, int count)
{
    int best = 0;
    int best_d = abs(val - table[0]);
    for (int i = 1; i < count; i++) {
        int d = abs(val - table[i]);
        if (d < best_d) {
            best_d = d;
            best = i;
        }
    }
    return best;
}

static void append_kick_dir(std::vector<std::string> &dirs, const char *dir)
{
    if (!dir || !dir[0])
        return;
    std::string s(dir);
    if (s.back() != '/' && s.back() != ':')
        s.push_back('/');
    for (const std::string &e : dirs) {
        if (e == s)
            return;
    }
    dirs.push_back(s);
}

static std::string parent_dir_str(const char *path)
{
    std::string s(path ? path : "");
    size_t pos = s.find_last_of("/:");
    if (pos == std::string::npos)
        return "";
    return s.substr(0, pos + 1);
}

static int copy_rom_if_missing(const char *src, const char *dst)
{
    if (!src || !src[0] || !dst || !dst[0])
        return 0;
    if (nexus_file_exists(dst))
        return 1;
    FILE *in = fopen(src, "rb");
    if (!in)
        return 0;
    FILE *out = fopen(dst, "wb");
    if (!out) {
        fclose(in);
        return 0;
    }
    unsigned char buf[16384];
    size_t n;
    int ok = 1;
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) {
            ok = 0;
            break;
        }
    }
    fclose(in);
    if (fclose(out) != 0)
        ok = 0;
    return ok;
}

static void resolve_system_kick_dir(const NexusLaunchContext *ctx, char *out_dir, size_t out_sz)
{
    const char *candidates[] = {
        NEXUS_KICK_DIR,
        g_nexus_settings.custom_kick_dir,
        "ux0:data/uae4all/kickstarts",
        "ux0:data/uae4arm/kickstarts",
        NULL
    };
    if (ctx->is_cd32) {
        for (int i = 0; candidates[i]; i++) {
            if (!candidates[i][0])
                continue;
            char p1[NEXUS_MAX_PATH], p2[NEXUS_MAX_PATH];
            snprintf(p1, sizeof(p1), "%s/kick40060.CD32", candidates[i]);
            snprintf(p2, sizeof(p2), "%s/kick40060.CD32.ext", candidates[i]);
            if (nexus_file_exists(p1) && nexus_file_exists(p2)) {
                snprintf(out_dir, out_sz, "%s", candidates[i]);
                return;
            }
        }
        nexus_mkdir_p(NEXUS_KICK_DIR);
        const char *r1 = nexus_find_kickstart(NEXUS_KICK_CD32);
        const char *r2 = nexus_find_kickstart(NEXUS_KICK_CD32_EXT);
        if (r1)
            copy_rom_if_missing(r1, NEXUS_KICK_DIR "/kick40060.CD32");
        if (r2)
            copy_rom_if_missing(r2, NEXUS_KICK_DIR "/kick40060.CD32.ext");
        snprintf(out_dir, out_sz, "%s", NEXUS_KICK_DIR);
        return;
    }
    if (ctx->is_cdtv) {
        for (int i = 0; candidates[i]; i++) {
            if (!candidates[i][0])
                continue;
            char p1[NEXUS_MAX_PATH], p2[NEXUS_MAX_PATH];
            snprintf(p1, sizeof(p1), "%s/kick13.rom", candidates[i]);
            snprintf(p2, sizeof(p2), "%s/kick34005.CDTV", candidates[i]);
            if (nexus_file_exists(p1) && nexus_file_exists(p2)) {
                snprintf(out_dir, out_sz, "%s", candidates[i]);
                return;
            }
        }
        nexus_mkdir_p(NEXUS_KICK_DIR);
        const char *r1 = nexus_find_kickstart(NEXUS_KICK_A500_13);
        const char *r2 = nexus_find_kickstart(NEXUS_KICK_CDTV_EXT);
        if (r1)
            copy_rom_if_missing(r1, NEXUS_KICK_DIR "/kick13.rom");
        if (r2)
            copy_rom_if_missing(r2, NEXUS_KICK_DIR "/kick34005.CDTV");
        snprintf(out_dir, out_sz, "%s", NEXUS_KICK_DIR);
        return;
    }
    for (int i = 0; candidates[i]; i++) {
        if (candidates[i][0] && nexus_dir_exists(candidates[i])) {
            snprintf(out_dir, out_sz, "%s", candidates[i]);
            return;
        }
    }
    snprintf(out_dir, out_sz, "%s", NEXUS_KICK_DIR);
}

static const char *base_name_ptr(const char *path)
{
    const char *s1 = strrchr(path, '/');
    const char *s2 = strrchr(path, ':');
    const char *p = (s1 && s2) ? (s1 > s2 ? s1 : s2) : (s1 ? s1 : s2);
    return p ? p + 1 : path;
}

static int quick_read_kickstart(const char *path, Kickstart &out)
{
    if (!path || !path[0])
        return 0;
    FILE *f = fopen(path, "rb");
    if (!f)
        return 0;
    std::vector<uint8_t> b(1024 * 1024 + 1);
    const size_t n = fread(b.data(), 1, b.size(), f);
    fclose(f);
    if ((n != 262144u && n != 524288u && n != 1048576u) || b[0] != 0x11 || b[2] != 0x4e || b[3] != 0xf9)
        return 0;
    out.path = path;
    out.file = base_name_ptr(path);
    out.major = (int)((b[12] << 8) | b[13]);
    out.minor = (int)((b[14] << 8) | b[15]);
    out.model.clear();
    static const struct { uint32_t crc; const char *model; } known[] = {
        { 0xc3bdb240u, "A500" }, { 0xfc24ae0du, "A500" },
        { 0x6c9b07d2u, "A1200" }, { 0x1483a091u, "A1200" }, { 0xbd1ff75eu, "A1200" },
        { 0x9e6ac152u, "A4000" }, { 0xd6bae334u, "A4000" }
    };
    const uint32_t crc = (uint32_t)crc32(0, b.data(), (uInt)n);
    for (const auto &r : known) {
        if (r.crc == crc) {
            out.model = r.model;
            break;
        }
    }
    int is_ok = !memcmp(b.data() + 24, "OpenKick", 8);
    if (out.model.empty()) {
        char lo[128];
        lower_str(out.file.c_str(), lo, sizeof(lo));
        static const char *const models[] = { "a4000", "a1200", "a500", "a600", "a2000" };
        for (const char *m : models) {
            if (strstr(lo, m)) {
                out.model = (!strcmp(m, "a600") || !strcmp(m, "a2000")) ? "A500" : (!strcmp(m, "a4000") ? "A4000" : (!strcmp(m, "a1200") ? "A1200" : "A500"));
                break;
            }
        }
        if (out.model.empty() && is_ok)
            out.model = strstr(lo, "cd32") ? "A1200" : "A500";
    }
    if (out.model.empty() && out.major < 37)
        out.model = "A500";
    return 1;
}

static int quick_kick_rank(const Machine &m, const Kickstart &k)
{
    const bool aga = m.value[M_CHIPSET] == CHIPSET_AGA;
    static const int old_order[] = { 34, 33, 37, 40, 39, 47, 46, 45 };
    static const int new_order[] = { 40, 47, 46, 45, 39 };
    const int *order = aga ? new_order : old_order;
    const int n = aga ? 5 : 8;
    int at = n;
    for (int i = 0; i < n; i++) {
        if (order[i] == k.major) {
            at = i;
            break;
        }
    }
    if (at == n)
        return -1;
    if (!aga && k.major >= 39 && k.model != "A500")
        return -1;
    if (aga && k.model == "A500")
        return -1;
    const char *want = !aga ? "A500" : (m.value[M_CPU] == CPU_68040 ? "A4000" : "A1200");
    return 100 - at * 2 - (k.model == want ? 0 : (k.model.empty() ? 20 : 40));
}

int nexus_prepare_vita_launch(const NexusLaunchContext *ctx, char *out_file, size_t out_file_sz, char *out_sys_dir, size_t out_sys_dir_sz, char *out_err, size_t out_err_sz)
{
    if (!ctx || !out_file || out_file_sz == 0 || !out_sys_dir || out_sys_dir_sz == 0)
        return 0;
    if (out_err && out_err_sz > 0)
        out_err[0] = '\0';

    vita_core_options.clear();
    vita_core_drives = false;
    snprintf(out_file, out_file_sz, "%s", ctx->game.primary_path);
    if (ctx->is_cd32 && ctx->hw.kick_override[0] && nexus_file_exists(ctx->hw.kick_override)) {
        uint32_t osz = 0;
        nexus_crc32_file(ctx->hw.kick_override, &osz);
        if (osz >= 524288u) {
            nexus_mkdir_p(NEXUS_KICK_DIR);
            copy_rom_if_missing(ctx->hw.kick_override, NEXUS_KICK_DIR "/kick40060.CD32");
        }
    }
    resolve_system_kick_dir(ctx, out_sys_dir, out_sys_dir_sz);

    if (ctx->is_uae) {
        return 1;
    }
    if (ctx->is_cd) {
        if (ctx->is_cd32) {
            char p1[NEXUS_MAX_PATH], p2[NEXUS_MAX_PATH];
            snprintf(p1, sizeof(p1), "%s/kick40060.CD32", out_sys_dir);
            snprintf(p2, sizeof(p2), "%s/kick40060.CD32.ext", out_sys_dir);
            uint32_t cd_sz = 0;
            if (nexus_file_exists(p1))
                nexus_crc32_file(p1, &cd_sz);
            if (!nexus_file_exists(p1) || (!nexus_file_exists(p2) && cd_sz < 1048576u)) {
                if (out_err && out_err_sz > 0)
                    snprintf(out_err, out_err_sz, "%s", nexus_tr(STR_KICKSTART_MISSING));
                return 0;
            }
        } else if (ctx->is_cdtv) {
            char p1[NEXUS_MAX_PATH], p2[NEXUS_MAX_PATH];
            snprintf(p1, sizeof(p1), "%s/kick13.rom", out_sys_dir);
            snprintf(p2, sizeof(p2), "%s/kick34005.CDTV", out_sys_dir);
            if (!nexus_file_exists(p1) || !nexus_file_exists(p2)) {
                if (out_err && out_err_sz > 0)
                    snprintf(out_err, out_err_sz, "%s", nexus_tr(STR_KICKSTART_MISSING));
                return 0;
            }
        }
        vita_core_options.push_back(std::string("ntsc=") + (ctx->hw.ntsc ? "true" : "false"));
        vita_core_options.push_back(std::string("immediate_blits=") + (ctx->hw.immediate_blits ? "true" : "false"));
        vita_core_options.push_back(std::string("waiting_blits=") + (ctx->hw.immediate_blits ? "0" : "1"));
        vita_core_options.push_back(std::string("sound_channels=") + (ctx->hw.sound_stereo ? "stereo" : "mono"));
        static const char *const cflt_tbl[] = { "off", "emulated", "on" };
        static const char *const cint_tbl[] = { "none", "anti", "sinc", "rh", "crux" };
        if (ctx->hw.sound_filter >= 0 && ctx->hw.sound_filter < 3)
            vita_core_options.push_back(std::string("sound_filter=") + cflt_tbl[ctx->hw.sound_filter]);
        if (ctx->hw.sound_interp >= 0 && ctx->hw.sound_interp < 5)
            vita_core_options.push_back(std::string("sound_interpol=") + cint_tbl[ctx->hw.sound_interp]);
        return 1;
    }

    Machine m;
    m.name = nexus_preset_name(ctx->hw.preset);
    int eff_cpu = (ctx->hw.jit_enable && ctx->hw.cpu_model < 68020) ? 68020 : ctx->hw.cpu_model;
    if (eff_cpu >= 68040) m.value[M_CPU] = CPU_68040;
    else if (eff_cpu >= 68030) m.value[M_CPU] = CPU_68030;
    else if (eff_cpu >= 68020) m.value[M_CPU] = CPU_68020;
    else if (eff_cpu >= 68010) m.value[M_CPU] = CPU_68010;
    else m.value[M_CPU] = CPU_68000;

    m.value[M_FPU] = (ctx->hw.fpu_model > 0 && eff_cpu >= 68020) ? 1 : 0;
    m.value[M_SPEED] = (ctx->hw.jit_enable && eff_cpu >= 68020) ? SPEED_JIT : SPEED_ORIGINAL;
    m.value[M_CHIPSET] = (ctx->hw.chipset == 2) ? CHIPSET_AGA : (ctx->hw.chipset == 1 ? CHIPSET_ECS : CHIPSET_OCS);

    static const int chip_tbl[] = { 512, 1024, 2048, 4096, 8192 };
    static const int slow_tbl[] = { 0, 512, 1024, 1536 };
    static const int fast_tbl[] = { 0, 1, 2, 4, 8 };
    static const int z3_tbl[] = { 0, 16, 32, 64 };
    static const int rtg_tbl[] = { 0, 4, 8, 16 };
    m.value[M_CHIP] = nearest_idx(ctx->hw.chip_kb, chip_tbl, 5);
    m.value[M_SLOW] = nearest_idx(ctx->hw.bogo_kb, slow_tbl, 4);
    m.value[M_FAST] = nearest_idx(ctx->hw.fast_mb, fast_tbl, 5);
    m.value[M_Z3] = nearest_idx(ctx->hw.z3_mb == 8 ? 16 : ctx->hw.z3_mb, z3_tbl, 4);
    m.value[M_RTG] = nearest_idx(ctx->hw.rtg_mb, rtg_tbl, 4);
    m.value[M_NET] = ctx->hw.bsdsocket ? 1 : 0;
    m.value[M_TV] = ctx->hw.ntsc ? 1 : 0;

    std::vector<std::string> kdirs;
    if (ctx->hw.kick_override[0])
        append_kick_dir(kdirs, parent_dir_str(ctx->hw.kick_override).c_str());
    append_kick_dir(kdirs, NEXUS_KICK_DIR);
    append_kick_dir(kdirs, g_nexus_settings.custom_kick_dir);
    append_kick_dir(kdirs, "ux0:data/uae4all/kickstarts");
    append_kick_dir(kdirs, "ux0:data/uae4arm/kickstarts");
    append_kick_dir(kdirs, NEXUS_ROOT_DIR);
    append_kick_dir(kdirs, NEXUS_ROOT_DIR "/hd");

    int at_least = ctx->is_whdload ? 37 : (ctx->is_hdf ? needed_kickstart(ctx->game.primary_path) : 0);
    std::vector<Kickstart> kicks;
    Kickstart fast_k;
    const Kickstart *kp = NULL;
    if (ctx->hw.kick_override[0] && nexus_file_exists(ctx->hw.kick_override)) {
        if (quick_read_kickstart(ctx->hw.kick_override, fast_k)) {
            kp = &fast_k;
        } else {
            fast_k.path = ctx->hw.kick_override;
            fast_k.file = base_name_ptr(ctx->hw.kick_override);
            fast_k.major = (ctx->is_whdload || eff_cpu >= 68020) ? 40 : 34;
            fast_k.minor = 0;
            fast_k.model = (m.value[M_CHIPSET] == CHIPSET_AGA) ? "A1200" : "A500";
            kp = &fast_k;
        }
    } else if (ctx->kick_path[0] && quick_read_kickstart(ctx->kick_path, fast_k) &&
               fast_k.major >= at_least && quick_kick_rank(m, fast_k) == 100) {
        kp = &fast_k;
    }
    if (!kp) {
        kicks = scan_kickstarts(kdirs);
        if (ctx->hw.kick_override[0]) {
            for (const Kickstart &kc : kicks) {
                if (!strcasecmp(kc.path.c_str(), ctx->hw.kick_override)) {
                    kp = &kc;
                    break;
                }
            }
        }
        if (!kp)
            kp = choose_kickstart(m, kicks, at_least);
        if (!kp && ctx->kick_path[0]) {
            for (const Kickstart &kc : kicks) {
                if (!strcasecmp(kc.path.c_str(), ctx->kick_path)) {
                    kp = &kc;
                    break;
                }
            }
        }
        if (!kp && !kicks.empty())
            kp = &kicks[0];
        if (!kp) {
            if (out_err && out_err_sz > 0)
                snprintf(out_err, out_err_sz, "%s", nexus_tr(STR_KICKSTART_MISSING));
            return 0;
        }
        if (ctx->is_whdload && kp->major < 37) {
            const Kickstart *whdk = choose_kickstart(m, kicks, 37);
            if (whdk) {
                kp = whdk;
            } else {
                if (out_err && out_err_sz > 0)
                    snprintf(out_err, out_err_sz, "%s", nexus_tr(STR_KICKSTART_MISSING));
                return 0;
            }
        }
    }

    Game vgame;
    vgame.title = ctx->game.title;
    if (ctx->is_whdload) {
        if (!whd_installed(NEXUS_ROOT_DIR)) {
            if (out_err && out_err_sz > 0)
                snprintf(out_err, out_err_sz, "%s", nexus_tr(STR_WHDLOAD_MISSING));
            return 0;
        }
        std::string wpath = ctx->whd_game_dir[0] ? ctx->whd_game_dir : ctx->game.primary_path;
        vgame.kind = KIND_WHDLOAD;
        vgame.files.push_back(wpath);
        snprintf(out_file, out_file_sz, "%s", wpath.c_str());
    } else if (ctx->is_hdf) {
        vgame.kind = KIND_HARD_DISK;
        vgame.files.push_back(ctx->game.primary_path);
    } else if (ctx->is_system) {
        vgame = machine_game(m.name);
        snprintf(out_file, out_file_sz, "%s", vgame.id().c_str());
    } else {
        vgame.kind = KIND_FLOPPY;
        for (int i = 0; i < ctx->game.disk_count && i < 4; i++) {
            if (ctx->game.disks[i][0])
                vgame.files.push_back(ctx->game.disks[i]);
        }
        if (vgame.files.empty())
            vgame.files.push_back(ctx->game.primary_path);
    }

    int ndrv = ctx->hw.floppy_drives;
    if (ndrv < 1 || ndrv > 4)
        ndrv = ctx->hw.df1_enable ? 2 : 1;

    int vsettings[SETTINGS] = {};
    vsettings[SET_DF1] = (ndrv >= 2) ? 0 : 1;

    vita_core_drives = true;
    vita_core_options = core_options(vgame, &m, kp, vsettings, "", NEXUS_ROOT_DIR, nexus_rdb_cb);

    if (uses_jit(m, kp) && ctx->hw.jit_cache_kb > 0) {
        for (std::string &opt : vita_core_options) {
            if (!strncmp(opt.c_str(), "cachesize=", 10)) {
                opt = std::string("cachesize=") + std::to_string(ctx->hw.jit_cache_kb);
                break;
            }
        }
    }

    if (!ctx->is_whdload && !ctx->is_cd) {
        for (int d = 2; d < ndrv && d < (int)vgame.files.size() && d < 4; d++) {
            vita_core_options.push_back(std::string("floppy") + std::to_string(d) + "=" + vgame.files[d]);
        }
        char nbuf[32];
        snprintf(nbuf, sizeof(nbuf), "nr_floppies=%d", ndrv);
        vita_core_options.push_back(nbuf);
        for (int d = 0; d < 4; d++) {
            snprintf(nbuf, sizeof(nbuf), "floppy%dtype=%d", d, (d < ndrv) ? 0 : -1);
            vita_core_options.push_back(nbuf);
        }
    }

    int hd_unit = ctx->is_hdf ? 1 : (ctx->is_whdload ? 1 : 0);
    int hd_start = (ctx->is_hdf || ctx->is_whdload) ? 1 : 0;
    for (int s = hd_start; s < 4 && hd_unit < 4; s++) {
        const char *hp = ctx->hw.hdf_slots[s];
        if (!hp[0] || !nexus_file_exists(hp))
            continue;
        if (ctx->is_hdf && !strcasecmp(hp, ctx->game.primary_path))
            continue;
        vita_core_options.push_back(hardfile_option(hp, hd_unit++, nexus_is_rdb_hdf(hp) != 0));
    }

    int fspd = ctx->hw.floppy_speed > 0 ? ctx->hw.floppy_speed : 200;
    vita_core_options.push_back(std::string("floppy_speed=") + std::to_string(fspd));
    vita_core_options.push_back(std::string("fast_copper=") + (ctx->hw.fast_copper ? "true" : "false"));
    vita_core_options.push_back(std::string("immediate_blits=") + (ctx->hw.immediate_blits ? "true" : "false"));
    vita_core_options.push_back(std::string("waiting_blits=") + (ctx->hw.immediate_blits ? "0" : "1"));
    vita_core_options.push_back(std::string("sound_channels=") + (ctx->hw.sound_stereo ? "stereo" : "mono"));
    static const char *const flt_tbl[] = { "off", "emulated", "on" };
    static const char *const int_tbl[] = { "none", "anti", "sinc", "rh", "crux" };
    if (ctx->hw.sound_filter >= 0 && ctx->hw.sound_filter < 3)
        vita_core_options.push_back(std::string("sound_filter=") + flt_tbl[ctx->hw.sound_filter]);
    if (ctx->hw.sound_interp >= 0 && ctx->hw.sound_interp < 5)
        vita_core_options.push_back(std::string("sound_interpol=") + int_tbl[ctx->hw.sound_interp]);

    return 1;
}
