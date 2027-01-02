#include "nexus_vkbd.h"
#include "nexus_lang.h"
#include "nexus_ui.h"
#include "nexus_ui.h"

#include <vita2d.h>
#include <psp2/ctrl.h>
#include <string.h>
#include <stdio.h>

#include "sysconfig.h"
#include "sysdeps.h"
#include "options.h"
#include "inputdevice.h"
#include "keyboard.h"

extern "C" volatile int nexus_input_ready;

struct VKeyDef {
    const char *label;
    const char *shift_label;
    int ak;
    float x;
    float y;
    float w;
    float h;
    int is_mod;
};

static const VKeyDef g_keys[] = {
    { "ESC", "ESC", AK_ESC, 8, 4, 46, 30, 0 },
    { "F1", "F1", AK_F1, 57, 4, 40, 30, 0 },
    { "F2", "F2", AK_F2, 100, 4, 40, 30, 0 },
    { "F3", "F3", AK_F3, 143, 4, 40, 30, 0 },
    { "F4", "F4", AK_F4, 186, 4, 40, 30, 0 },
    { "F5", "F5", AK_F5, 229, 4, 40, 30, 0 },
    { "F6", "F6", AK_F6, 272, 4, 40, 30, 0 },
    { "F7", "F7", AK_F7, 315, 4, 40, 30, 0 },
    { "F8", "F8", AK_F8, 358, 4, 40, 30, 0 },
    { "F9", "F9", AK_F9, 401, 4, 40, 30, 0 },
    { "F10", "F10", AK_F10, 444, 4, 44, 30, 0 },
    { "DEL", "DEL", AK_DEL, 495, 4, 62, 30, 0 },
    { "HELP", "HELP", AK_HELP, 560, 4, 72, 30, 0 },
    { "(", "(", AK_NPLPAREN, 784, 4, 40, 30, 0 },
    { ")", ")", AK_NPRPAREN, 827, 4, 40, 30, 0 },
    { "/", "/", AK_NPDIV, 870, 4, 40, 30, 0 },
    { "*", "*", AK_NPMUL, 913, 4, 38, 30, 0 },

    { "`", "~", AK_BACKQUOTE, 8, 38, 42, 30, 0 },
    { "1", "!", AK_1, 53, 38, 42, 30, 0 },
    { "2", "@", AK_2, 98, 38, 42, 30, 0 },
    { "3", "#", AK_3, 143, 38, 42, 30, 0 },
    { "4", "$", AK_4, 188, 38, 42, 30, 0 },
    { "5", "%", AK_5, 233, 38, 42, 30, 0 },
    { "6", "^", AK_6, 278, 38, 42, 30, 0 },
    { "7", "&", AK_7, 323, 38, 42, 30, 0 },
    { "8", "*", AK_8, 368, 38, 42, 30, 0 },
    { "9", "(", AK_9, 413, 38, 42, 30, 0 },
    { "0", ")", AK_0, 458, 38, 42, 30, 0 },
    { "-", "_", AK_MINUS, 503, 38, 42, 30, 0 },
    { "=", "+", AK_EQUAL, 548, 38, 42, 30, 0 },
    { "\\", "|", AK_BACKSLASH, 593, 38, 42, 30, 0 },
    { "BSP", "BSP", AK_BS, 638, 38, 136, 30, 0 },
    { "7", "7", AK_NP7, 784, 38, 40, 30, 0 },
    { "8", "8", AK_NP8, 827, 38, 40, 30, 0 },
    { "9", "9", AK_NP9, 870, 38, 40, 30, 0 },
    { "-", "-", AK_NPSUB, 913, 38, 38, 30, 0 },

    { "TAB", "TAB", AK_TAB, 8, 72, 62, 30, 0 },
    { "Q", "Q", AK_Q, 73, 72, 44, 30, 0 },
    { "W", "W", AK_W, 120, 72, 44, 30, 0 },
    { "E", "E", AK_E, 167, 72, 44, 30, 0 },
    { "R", "R", AK_R, 214, 72, 44, 30, 0 },
    { "T", "T", AK_T, 261, 72, 44, 30, 0 },
    { "Y", "Y", AK_Y, 308, 72, 44, 30, 0 },
    { "U", "U", AK_U, 355, 72, 44, 30, 0 },
    { "I", "I", AK_I, 402, 72, 44, 30, 0 },
    { "O", "O", AK_O, 449, 72, 44, 30, 0 },
    { "P", "P", AK_P, 496, 72, 44, 30, 0 },
    { "[", "{", AK_LBRACKET, 543, 72, 44, 30, 0 },
    { "]", "}", AK_RBRACKET, 590, 72, 44, 30, 0 },
    { "RET", "RET", AK_RET, 637, 72, 137, 30, 0 },
    { "4", "4", AK_NP4, 784, 72, 40, 30, 0 },
    { "5", "5", AK_NP5, 827, 72, 40, 30, 0 },
    { "6", "6", AK_NP6, 870, 72, 40, 30, 0 },
    { "+", "+", AK_NPADD, 913, 72, 38, 30, 0 },

    { "CTRL", "CTRL", AK_CTRL, 8, 106, 64, 30, 1 },
    { "A", "A", AK_A, 75, 106, 43, 30, 0 },
    { "S", "S", AK_S, 121, 106, 43, 30, 0 },
    { "D", "D", AK_D, 167, 106, 43, 30, 0 },
    { "F", "F", AK_F, 213, 106, 43, 30, 0 },
    { "G", "G", AK_G, 259, 106, 43, 30, 0 },
    { "H", "H", AK_H, 305, 106, 43, 30, 0 },
    { "J", "J", AK_J, 351, 106, 43, 30, 0 },
    { "K", "K", AK_K, 397, 106, 43, 30, 0 },
    { "L", "L", AK_L, 443, 106, 43, 30, 0 },
    { ";", ":", AK_SEMICOLON, 489, 106, 43, 30, 0 },
    { "'", "\"", AK_QUOTE, 535, 106, 43, 30, 0 },
    { "#", "~", AK_NUMBERSIGN, 581, 106, 43, 30, 0 },
    { "CAPS", "CAPS", AK_CAPSLOCK, 627, 106, 56, 30, 1 },
    { "UP", "UP", AK_UP, 687, 106, 42, 30, 0 },
    { "1", "1", AK_NP1, 784, 106, 40, 30, 0 },
    { "2", "2", AK_NP2, 827, 106, 40, 30, 0 },
    { "3", "3", AK_NP3, 870, 106, 40, 30, 0 },
    { "ENT", "ENT", AK_ENT, 913, 106, 38, 64, 0 },

    { "LSH", "LSH", AK_LSH, 8, 140, 58, 30, 1 },
    { "<", ">", AK_LTGT, 69, 140, 40, 30, 0 },
    { "Z", "Z", AK_Z, 112, 140, 39, 30, 0 },
    { "X", "X", AK_X, 154, 140, 39, 30, 0 },
    { "C", "C", AK_C, 196, 140, 39, 30, 0 },
    { "V", "V", AK_V, 238, 140, 39, 30, 0 },
    { "B", "B", AK_B, 280, 140, 39, 30, 0 },
    { "N", "N", AK_N, 322, 140, 39, 30, 0 },
    { "M", "M", AK_M, 364, 140, 39, 30, 0 },
    { ",", "<", AK_COMMA, 406, 140, 40, 30, 0 },
    { ".", ">", AK_PERIOD, 449, 140, 40, 30, 0 },
    { "/", "?", AK_SLASH, 492, 140, 40, 30, 0 },
    { "RSH", "RSH", AK_RSH, 535, 140, 98, 30, 1 },
    { "LT", "LT", AK_LF, 642, 140, 42, 30, 0 },
    { "DN", "DN", AK_DN, 687, 140, 42, 30, 0 },
    { "RT", "RT", AK_RT, 732, 140, 42, 30, 0 },
    { "0", "0", AK_NP0, 784, 140, 83, 30, 0 },
    { ".", ".", AK_NPDEL, 870, 140, 40, 30, 0 },

    { "LALT", "LALT", AK_LALT, 8, 174, 68, 30, 1 },
    { "LAMI", "LAMI", AK_LAMI, 79, 174, 82, 30, 1 },
    { "SPACE", "SPACE", AK_SPC, 164, 174, 388, 30, 0 },
    { "RAMI", "RAMI", AK_RAMI, 555, 174, 82, 30, 1 },
    { "RALT", "RALT", AK_RALT, 640, 174, 68, 30, 1 }
};

static const int g_key_count = (int)(sizeof(g_keys) / sizeof(g_keys[0]));

static int g_visible = 0;
static int g_pos_top = 0;
static int g_alpha_idx = 0;
static int g_theme = NEXUS_VKBD_A1200;
static int g_lang = 0;
static int g_cursor = 56;
static int g_shift_on = 0;
static int g_rshift_on = 0;
static int g_ctrl_on = 0;
static int g_alt_on = 0;
static int g_ralt_on = 0;
static int g_ami_on = 0;
static int g_rami_on = 0;
static int g_caps_on = 0;
static int g_mod_hold = 0;
static int g_prev_t_count = 0;
static int g_touch_idx[4] = { -1, -1, -1, -1 };
static int g_touch_ak[4] = { -1, -1, -1, -1 };
static int g_active_key = -1;
static uint32_t g_active_until = 0;
static uint32_t g_repeat_timer = 0;
static int g_held_ak = -1;
static float g_pill_x1 = 0.0f;
static float g_pill_x2 = 0.0f;
static float g_pill_y1 = 0.0f;
static float g_pill_y2 = 0.0f;

struct VkbdPalette {
    uint32_t bg;
    uint32_t frame;
    uint32_t key_bg;
    uint32_t key_mod;
    uint32_t key_hi;
    uint32_t key_border;
    uint32_t text;
    uint32_t text_hi;
    uint32_t hint;
};

static VkbdPalette get_palette(int t)
{
    VkbdPalette p;
    switch (t) {
    case NEXUS_VKBD_A500:
        p.bg = 0xFF39434Cu;
        p.frame = 0xFF1F252Bu;
        p.key_bg = 0xFFD4E6EFu;
        p.key_mod = 0xFF97B3C4u;
        p.key_hi = 0xFF1E68D8u;
        p.key_border = 0xFF596B78u;
        p.text = 0xFF12171Cu;
        p.text_hi = 0xFFFFFFFFu;
        p.hint = 0xFFD4E6EFu;
        break;
    case NEXUS_VKBD_WB13:
        p.bg = 0xFFAA5500u;
        p.frame = 0xFFFFFFFFu;
        p.key_bg = 0xFFFFFFFFu;
        p.key_mod = 0xFF2288FFu;
        p.key_hi = 0xFF000000u;
        p.key_border = 0xFF000000u;
        p.text = 0xFF000000u;
        p.text_hi = 0xFFFFFFFFu;
        p.hint = 0xFFFFFFFFu;
        break;
    case NEXUS_VKBD_CDTV:
        p.bg = 0xFF181818u;
        p.frame = 0xFF404040u;
        p.key_bg = 0xFF2B2B2Bu;
        p.key_mod = 0xFF3A3A3Au;
        p.key_hi = 0xFFE91E63u;
        p.key_border = 0xFF606060u;
        p.text = 0xFFF0F0F0u;
        p.text_hi = 0xFFFFFFFFu;
        p.hint = 0xFFCCCCCCu;
        break;
    default:
        p.bg = 0xFF242B35u;
        p.frame = 0xFF4A586Au;
        p.key_bg = 0xFF354050u;
        p.key_mod = 0xFF26303Du;
        p.key_hi = 0xFF22BBFFu;
        p.key_border = 0xFF5E7188u;
        p.text = 0xFFF2F6FAu;
        p.text_hi = 0xFF0E141Bu;
        p.hint = 0xFFCAD6E2u;
        break;
    }
    return p;
}

static void toggle_mod_ak(int ak)
{
    if (ak == AK_LSH) {
        g_shift_on = !g_shift_on;
        inputdevice_do_keyboard(AK_LSH, g_shift_on);
    } else if (ak == AK_RSH) {
        g_rshift_on = !g_rshift_on;
        inputdevice_do_keyboard(AK_RSH, g_rshift_on);
    } else if (ak == AK_CTRL) {
        g_ctrl_on = !g_ctrl_on;
        inputdevice_do_keyboard(AK_CTRL, g_ctrl_on);
    } else if (ak == AK_LALT) {
        g_alt_on = !g_alt_on;
        inputdevice_do_keyboard(AK_LALT, g_alt_on);
    } else if (ak == AK_RALT) {
        g_ralt_on = !g_ralt_on;
        inputdevice_do_keyboard(AK_RALT, g_ralt_on);
    } else if (ak == AK_LAMI) {
        g_ami_on = !g_ami_on;
        inputdevice_do_keyboard(AK_LAMI, g_ami_on);
    } else if (ak == AK_RAMI) {
        g_rami_on = !g_rami_on;
        inputdevice_do_keyboard(AK_RAMI, g_rami_on);
    } else if (ak == AK_CAPSLOCK) {
        g_caps_on = !g_caps_on;
        inputdevice_do_keyboard(AK_CAPSLOCK, 1);
        inputdevice_do_keyboard(AK_CAPSLOCK, 0);
    }
}

static void press_key_idx(int idx, uint32_t now_ms)
{
    if (idx < 0 || idx >= g_key_count)
        return;
    const VKeyDef *k = &g_keys[idx];
    if (k->is_mod && (k->ak == AK_CAPSLOCK || !g_mod_hold)) {
        toggle_mod_ak(k->ak);
        return;
    }
    if (g_held_ak >= 0) {
        inputdevice_do_keyboard(g_held_ak, 0);
        g_held_ak = -1;
    }
    inputdevice_do_keyboard(k->ak, 1);
    g_held_ak = k->ak;
    g_active_key = idx;
    g_active_until = now_ms + 90;
}

static void release_held_key(void)
{
    if (g_held_ak >= 0) {
        inputdevice_do_keyboard(g_held_ak, 0);
        g_held_ak = -1;
    }
}

static int ak_still_held_elsewhere(int ak, int skip_slot)
{
    if (ak < 0)
        return 0;
    if (g_held_ak == ak)
        return 1;
    for (int f = 0; f < 4; f++) {
        if (f != skip_slot && g_touch_ak[f] == ak)
            return 1;
    }
    return 0;
}

void nexus_vkbd_init(void)
{
    g_visible = 0;
    g_cursor = 33;
    nexus_vkbd_release_all();
}

void nexus_vkbd_set_theme(int theme)
{
    if (theme >= 0 && theme < NEXUS_VKBD_THEME_COUNT)
        g_theme = theme;
}

void nexus_vkbd_set_lang(int lang)
{
    g_lang = lang;
}

void nexus_vkbd_set_mod_hold(int hold)
{
    int nh = hold ? 1 : 0;
    if (nh != g_mod_hold) {
        g_mod_hold = nh;
        nexus_vkbd_release_all();
    }
}

int nexus_vkbd_get_mod_hold(void)
{
    return g_mod_hold;
}

void nexus_vkbd_toggle(void)
{
    g_visible = !g_visible;
    if (!g_visible)
        nexus_vkbd_release_all();
}

void nexus_vkbd_set_visible(int vis)
{
    g_visible = vis ? 1 : 0;
    if (!g_visible)
        nexus_vkbd_release_all();
}

int nexus_vkbd_is_visible(void)
{
    return g_visible;
}

int nexus_vkbd_is_top(void)
{
    return g_visible && g_pos_top;
}

void nexus_vkbd_release_all(void)
{
    g_prev_t_count = 0;
    if (!nexus_input_ready) {
        g_held_ak = -1;
        g_shift_on = g_rshift_on = g_ctrl_on = g_alt_on = g_ralt_on = g_ami_on = g_rami_on = 0;
        for (int f = 0; f < 4; f++) {
            g_touch_idx[f] = -1;
            g_touch_ak[f] = -1;
        }
        return;
    }
    release_held_key();
    for (int f = 0; f < 4; f++) {
        if (g_touch_ak[f] >= 0) {
            inputdevice_do_keyboard(g_touch_ak[f], 0);
            g_touch_ak[f] = -1;
        }
        g_touch_idx[f] = -1;
    }
    if (g_shift_on) inputdevice_do_keyboard(AK_LSH, 0);
    if (g_rshift_on) inputdevice_do_keyboard(AK_RSH, 0);
    if (g_ctrl_on) inputdevice_do_keyboard(AK_CTRL, 0);
    if (g_alt_on) inputdevice_do_keyboard(AK_LALT, 0);
    if (g_ralt_on) inputdevice_do_keyboard(AK_RALT, 0);
    if (g_ami_on) inputdevice_do_keyboard(AK_LAMI, 0);
    if (g_rami_on) inputdevice_do_keyboard(AK_RAMI, 0);
    g_shift_on = g_rshift_on = g_ctrl_on = g_alt_on = g_ralt_on = g_ami_on = g_rami_on = 0;
}

static int find_nearest_key(int cur, int dx, int dy)
{
    float cx = g_keys[cur].x + g_keys[cur].w * 0.5f;
    float cy = g_keys[cur].y + g_keys[cur].h * 0.5f;
    int best = cur;
    float best_score = 1e9f;
    for (int i = 0; i < g_key_count; i++) {
        if (i == cur)
            continue;
        float tx = g_keys[i].x + g_keys[i].w * 0.5f;
        float ty = g_keys[i].y + g_keys[i].h * 0.5f;
        float vx = tx - cx;
        float vy = ty - cy;
        if (dx > 0 && (vx <= 8.0f || vy < -20.0f || vy > 20.0f)) continue;
        if (dx < 0 && (vx >= -8.0f || vy < -20.0f || vy > 20.0f)) continue;
        if (dy > 0 && vy <= 18.0f) continue;
        if (dy < 0 && vy >= -18.0f) continue;
        float dist = (dx != 0) ? (vx * vx + vy * vy * 8.0f) : (vy * vy * 4.0f + vx * vx);
        if (dist < best_score) {
            best_score = dist;
            best = i;
        }
    }
    return best;
}

static int hit_test_key(int tx, int ty)
{
    int base_y = g_pos_top ? 0 : 304;
    int ly = ty - base_y;
    if (ly < 0 || ly > 210)
        return -1;
    for (int i = 0; i < g_key_count; i++) {
        const VKeyDef *k = &g_keys[i];
        if (tx >= (int)k->x && tx <= (int)(k->x + k->w) &&
            ly >= (int)k->y && ly <= (int)(k->y + k->h)) {
            return i;
        }
    }
    return -1;
}

void nexus_vkbd_update_multi(uint32_t newly_pressed, uint32_t held, int touch_count, const int *tx, const int *ty, uint32_t now_ms)
{
    if (!g_visible || !nexus_input_ready)
        return;

    int has_touch_held = 0;
    for (int f = 0; f < 4; f++) {
        if (g_touch_ak[f] >= 0) {
            has_touch_held = 1;
            break;
        }
    }
    if (g_held_ak >= 0 && now_ms >= g_active_until && !(held & SCE_CTRL_CROSS) && !has_touch_held) {
        release_held_key();
    }

    int move_dx = 0;
    int move_dy = 0;
    if (newly_pressed & SCE_CTRL_LEFT) move_dx = -1;
    else if (newly_pressed & SCE_CTRL_RIGHT) move_dx = 1;
    else if (newly_pressed & SCE_CTRL_UP) move_dy = -1;
    else if (newly_pressed & SCE_CTRL_DOWN) move_dy = 1;
    else if (now_ms >= g_repeat_timer) {
        if (held & SCE_CTRL_LEFT) move_dx = -1;
        else if (held & SCE_CTRL_RIGHT) move_dx = 1;
        else if (held & SCE_CTRL_UP) move_dy = -1;
        else if (held & SCE_CTRL_DOWN) move_dy = 1;
    }

    if (move_dx != 0 || move_dy != 0) {
        g_cursor = find_nearest_key(g_cursor, move_dx, move_dy);
        g_repeat_timer = now_ms + ((newly_pressed & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT | SCE_CTRL_UP | SCE_CTRL_DOWN)) ? 240 : 100);
    }

    if ((held & SCE_CTRL_LTRIGGER) && (held & SCE_CTRL_RTRIGGER) && (newly_pressed & (SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER))) {
        nexus_vkbd_release_all();
    } else if (newly_pressed & SCE_CTRL_LTRIGGER) {
        g_pos_top = !g_pos_top;
    } else if (newly_pressed & SCE_CTRL_RTRIGGER) {
        g_alpha_idx = (g_alpha_idx + 1) % 4;
    }
    if (newly_pressed & SCE_CTRL_CROSS) {
        press_key_idx(g_cursor, now_ms);
    }
    if (newly_pressed & SCE_CTRL_SQUARE) {
        g_shift_on = !g_shift_on;
        inputdevice_do_keyboard(AK_LSH, g_shift_on);
    }
    if (newly_pressed & SCE_CTRL_TRIANGLE) {
        inputdevice_do_keyboard(AK_BS, 1);
        g_held_ak = AK_BS;
        g_active_until = now_ms + 110;
    }
    if (newly_pressed & SCE_CTRL_CIRCLE) {
        nexus_vkbd_set_visible(0);
        return;
    }

    int tc = touch_count;
    if (tc < 0) tc = 0;
    if (tc > 4) tc = 4;

    if (g_prev_t_count == 0 && tc == 1 && tx && ty &&
        g_pill_x2 > g_pill_x1 &&
        (float)tx[0] >= g_pill_x1 && (float)tx[0] <= g_pill_x2 &&
        (float)ty[0] >= g_pill_y1 && (float)ty[0] <= g_pill_y2) {
        nexus_vkbd_set_mod_hold(!g_mod_hold);
        g_prev_t_count = tc;
        return;
    }
    g_prev_t_count = tc;

    for (int f = 0; f < 4; f++) {
        int hit = (f < tc && tx && ty) ? hit_test_key(tx[f], ty[f]) : -1;
        if (hit != g_touch_idx[f]) {
            int old_ak = g_touch_ak[f];
            g_touch_ak[f] = -1;
            g_touch_idx[f] = hit;
            if (old_ak >= 0 && !ak_still_held_elsewhere(old_ak, f))
                inputdevice_do_keyboard(old_ak, 0);
            if (hit >= 0) {
                g_cursor = hit;
                const VKeyDef *k = &g_keys[hit];
                if (k->is_mod && (k->ak == AK_CAPSLOCK || !g_mod_hold)) {
                    toggle_mod_ak(k->ak);
                } else {
                    inputdevice_do_keyboard(k->ak, 1);
                    g_touch_ak[f] = k->ak;
                    g_active_key = hit;
                    g_active_until = now_ms + 90;
                }
            }
        }
    }
}

void nexus_vkbd_update(uint32_t newly_pressed, uint32_t held, int touch_down, int tx, int ty, uint32_t now_ms)
{
    int xarr[1] = { tx };
    int yarr[1] = { ty };
    nexus_vkbd_update_multi(newly_pressed, held, touch_down ? 1 : 0, xarr, yarr, now_ms);
}

static const char *vkbd_label_for(const VKeyDef *k, int shifted)
{
    if (g_lang == NEXUS_LANG_DE) {
        if (k->ak == AK_Y) return "Z";
        if (k->ak == AK_Z) return "Y";
    } else if (g_lang == NEXUS_LANG_FR) {
        if (k->ak == AK_Q) return "A";
        if (k->ak == AK_A) return "Q";
        if (k->ak == AK_W) return "Z";
        if (k->ak == AK_Z) return "W";
    }
    return shifted ? k->shift_label : k->label;
}

static uint32_t apply_alpha(uint32_t col, uint32_t a)
{
    return (col & 0x00FFFFFFu) | (a << 24);
}

static int is_dark_keycap(const VKeyDef *k)
{
    if (k->is_mod)
        return 1;
    switch (k->ak) {
    case AK_ESC:
    case AK_F1:
    case AK_F2:
    case AK_F3:
    case AK_F4:
    case AK_F5:
    case AK_F6:
    case AK_F7:
    case AK_F8:
    case AK_F9:
    case AK_F10:
    case AK_DEL:
    case AK_HELP:
    case AK_TAB:
    case AK_BS:
    case AK_RET:
    case AK_UP:
    case AK_DN:
    case AK_LF:
    case AK_RT:
    case AK_NPLPAREN:
    case AK_NPRPAREN:
    case AK_NPDIV:
    case AK_NPMUL:
    case AK_NPSUB:
    case AK_NPADD:
    case AK_ENT:
        return 1;
    default:
        return 0;
    }
}

void nexus_vkbd_draw(void *pgf_font, uint32_t now_ms)
{
    if (!g_visible)
        return;
    vita2d_pgf *pgf = (vita2d_pgf *)pgf_font;
    VkbdPalette p = get_palette(g_theme);
    const float base_y = g_pos_top ? 0.0f : 304.0f;
    static const uint32_t alpha_levels[4] = { 248u, 200u, 150u, 96u };
    uint32_t alpha = alpha_levels[g_alpha_idx & 3];

    vita2d_draw_rectangle(0, base_y, 960, 240, apply_alpha(p.bg, alpha));
    vita2d_draw_rectangle(0, g_pos_top ? 238.0f : base_y, 960, 2, p.frame);

    int pulse = (int)((now_ms / 250) & 1);
    int shifted = g_shift_on || g_rshift_on || g_caps_on;
    for (int i = 0; i < g_key_count; i++) {
        const VKeyDef *k = &g_keys[i];
        int mod_active = (k->ak == AK_LSH && g_shift_on) ||
                         (k->ak == AK_RSH && g_rshift_on) ||
                         (k->ak == AK_CTRL && g_ctrl_on) ||
                         (k->ak == AK_LALT && g_alt_on) ||
                         (k->ak == AK_RALT && g_ralt_on) ||
                         (k->ak == AK_LAMI && g_ami_on) ||
                         (k->ak == AK_RAMI && g_rami_on) ||
                         (k->ak == AK_CAPSLOCK && g_caps_on);
        int touch_held = 0;
        for (int f = 0; f < 4; f++) {
            if (g_touch_idx[f] == i && g_touch_ak[f] >= 0) {
                touch_held = 1;
                break;
            }
        }
        int is_cur = (i == g_cursor);
        int is_hit = (i == g_active_key && now_ms < g_active_until) || touch_held;

        uint32_t fill = is_dark_keycap(k) ? p.key_mod : p.key_bg;
        uint32_t tcol = p.text;
        if (mod_active || is_hit || is_cur) {
            fill = p.key_hi;
            tcol = p.text_hi;
        }

        float x = k->x;
        float y = base_y + k->y;
        vita2d_draw_rectangle(x, y, k->w, k->h, apply_alpha(fill, alpha));
        if (!mod_active && !is_hit && !is_cur && k->h >= 6.0f) {
            vita2d_draw_rectangle(x + 1, y + 1, k->w - 2, 1, apply_alpha(0x00FFFFFFu, alpha > 90u ? 90u : alpha));
            vita2d_draw_rectangle(x + 1, y + k->h - 2, k->w - 2, 1, apply_alpha(0x00000000u, alpha > 50u ? 50u : alpha));
        }
        vita2d_draw_rectangle(x, y, k->w, 1, p.key_border);
        vita2d_draw_rectangle(x, y + k->h - 1, k->w, 1, p.key_border);
        vita2d_draw_rectangle(x, y, 1, k->h, p.key_border);
        vita2d_draw_rectangle(x + k->w - 1, y, 1, k->h, p.key_border);

        if (mod_active)
            vita2d_draw_rectangle(x + 3, y + 3, 5, 5, 0xFF33EE55u);

        if (is_cur && pulse) {
            vita2d_draw_rectangle(x - 1, y - 1, k->w + 2, 2, 0xFFFFFFFFu);
            vita2d_draw_rectangle(x - 1, y + k->h - 1, k->w + 2, 2, 0xFFFFFFFFu);
        }

        if (pgf) {
            const char *lbl = vkbd_label_for(k, shifted);
            float scale = (strlen(lbl) >= 4) ? 0.58f : 0.74f;
            float max_kw = k->w - 6.0f;
            int tw = nexus_font_width(pgf, scale, lbl);
            for (int try_i = 0; try_i < 4 && tw > (int)max_kw && max_kw > 4.0f && tw > 0; try_i++) {
                scale *= (max_kw / (float)tw) * 0.96f;
                tw = nexus_font_width(pgf, scale, lbl);
            }
            nexus_font_draw(pgf, (int)(x + (k->w - tw) * 0.5f), (int)(y + 21), tcol, scale, lbl);
        }
    }

    if (pgf) {
        char ltag[48];
        snprintf(ltag, sizeof(ltag), "[%s]", nexus_lang_name(g_lang == 0 ? nexus_lang_effective() : g_lang));
        float lsc = 0.64f;
        int lw = nexus_font_width(pgf, lsc, ltag);
        if (lw > 96 && lw > 0) {
            lsc = lsc * 96.0f / (float)lw;
            lw = nexus_font_width(pgf, lsc, ltag);
        }
        nexus_font_draw(pgf, 948 - lw, (int)(base_y + 226), p.hint, lsc, ltag);

        const char *mlbl = g_mod_hold ? "MOD:Click" : "MOD:Lock";
        float pill_w = 88.0f;
        float pill_x = (float)(948 - lw - 8) - pill_w;
        float pill_y = base_y + 211.0f;
        g_pill_x1 = pill_x - 4.0f;
        g_pill_x2 = pill_x + pill_w + 4.0f;
        g_pill_y1 = base_y + 206.0f;
        g_pill_y2 = base_y + 240.0f;
        vita2d_draw_rectangle(pill_x, pill_y, pill_w, 20.0f, g_mod_hold ? p.key_hi : apply_alpha(p.key_mod, 220u));
        vita2d_draw_rectangle(pill_x, pill_y, pill_w, 1.0f, p.key_border);
        vita2d_draw_rectangle(pill_x, pill_y + 19.0f, pill_w, 1.0f, p.key_border);
        float msc = 0.60f;
        int mw = nexus_font_width(pgf, msc, mlbl);
        if (mw > (int)(pill_w - 8.0f) && mw > 0) {
            msc *= (pill_w - 8.0f) / (float)mw;
            mw = nexus_font_width(pgf, msc, mlbl);
        }
        nexus_font_draw(pgf, (int)(pill_x + (pill_w - (float)mw) * 0.5f), (int)(pill_y + 15.0f),
                        g_mod_hold ? p.text_hi : p.text, msc, mlbl);

        const NexusPsHintItem hints[7] = {
            { NEXUS_PS_DPAD, "Nav", 0.0f },
            { NEXUS_PS_CROSS, "Key", 0.0f },
            { NEXUS_PS_SQUARE, "Shift", 0.0f },
            { NEXUS_PS_TRIANGLE, "BSP", 0.0f },
            { NEXUS_PS_L, "Pos", 0.0f },
            { NEXUS_PS_R, "Alpha", 0.0f },
            { NEXUS_PS_START, "Close", 0.0f }
        };
        nexus_draw_ps_hint_row(pgf, 10.0f, pill_x - 8.0f, base_y + 221.0f, p.hint, 0.66f, hints, 7);
    }
}
