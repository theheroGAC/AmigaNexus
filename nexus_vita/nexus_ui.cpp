#include "nexus_ui.h"
#include "nexus_lang.h"
#include "nexus_whdload.h"
#include "nexus_ftp.h"
#include "nexus_bubble.h"
#include "nexus_vkbd.h"
#include "nexus_compat.h"

#include <vita2d.h>
#include <psp2/ctrl.h>
#include <psp2/rtc.h>
#include <psp2/power.h>
#include <psp2/io/dirent.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/common_dialog.h>
#include <psp2/ime_dialog.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#include <time.h>
#include <sys/stat.h>

struct UiPalette {
    uint32_t bg;
    uint32_t panel;
    uint32_t panel_alt;
    uint32_t toolbar;
    uint32_t toolbar_btn;
    uint32_t toolbar_hi;
    uint32_t header;
    uint32_t border;
    uint32_t border_light;
    uint32_t row_a;
    uint32_t row_b;
    uint32_t sel_bg;
    uint32_t sel_txt;
    uint32_t accent;
    uint32_t text;
    uint32_t text_dim;
    uint32_t ok;
    uint32_t bad;
    uint32_t modal_bg;
    uint32_t modal_hdr;
};

static UiPalette get_ui_palette(int theme)
{
    UiPalette p;
    if (theme == NEXUS_THEME_LIGHT) {
        p.bg = 0xFFD4D0C8u;
        p.panel = 0xFFFFFFFFu;
        p.panel_alt = 0xFFECE9D8u;
        p.toolbar = 0xFFD4D0C8u;
        p.toolbar_btn = 0xFFE4E1D9u;
        p.toolbar_hi = 0xFF316AC5u;
        p.header = 0xFFD4D0C8u;
        p.border = 0xFF808080u;
        p.border_light = 0xFFFFFFFFu;
        p.row_a = 0xFFFFFFFFu;
        p.row_b = 0xFFF2F4F8u;
        p.sel_bg = 0xFFC56A31u;
        p.sel_txt = 0xFFFFFFFFu;
        p.accent = 0xFFC56A31u;
        p.text = 0xFF101010u;
        p.text_dim = 0xFF555555u;
        p.ok = 0xFF1B7E2Cu;
        p.bad = 0xFF2020CCu;
        p.modal_bg = 0xFFD4D0C8u;
        p.modal_hdr = 0xFFC56A31u;
        return p;
    }
    if (theme == NEXUS_THEME_WB) {
        p.bg = 0xFFAA5500u;
        p.panel = 0xFF994400u;
        p.panel_alt = 0xFF883C00u;
        p.toolbar = 0xFFFFFFFFu;
        p.toolbar_btn = 0xFFDDDDDDu;
        p.toolbar_hi = 0xFF2288FFu;
        p.header = 0xFFFFFFFFu;
        p.border = 0xFFFFFFFFu;
        p.border_light = 0xFFFFFFFFu;
        p.row_a = 0xFFAA5500u;
        p.row_b = 0xFF994A00u;
        p.sel_bg = 0xFF2288FFu;
        p.sel_txt = 0xFFFFFFFFu;
        p.accent = 0xFF2288FFu;
        p.text = 0xFFFFFFFFu;
        p.text_dim = 0xFFE8D0B8u;
        p.ok = 0xFF55FF55u;
        p.bad = 0xFF4444FFu;
        p.modal_bg = 0xFFAA5500u;
        p.modal_hdr = 0xFFFFFFFFu;
        return p;
    }
    if (theme == NEXUS_THEME_OLED) {
        p.bg = 0xFF000000u;
        p.panel = 0xFF080A0Du;
        p.panel_alt = 0xFF12161Du;
        p.toolbar = 0xFF000000u;
        p.toolbar_btn = 0xFF10151Du;
        p.toolbar_hi = 0xFF96A800u;
        p.header = 0xFF0D1117u;
        p.border = 0xFF222A35u;
        p.border_light = 0xFF334050u;
        p.row_a = 0xFF000000u;
        p.row_b = 0xFF05070Au;
        p.sel_bg = 0xFF96A800u;
        p.sel_txt = 0xFFFFFFFFu;
        p.accent = 0xFFFFB800u;
        p.text = 0xFFF2F6FAu;
        p.text_dim = 0xFF8C97A8u;
        p.ok = 0xFF7CE84Au;
        p.bad = 0xFF5C66FFu;
        p.modal_bg = 0xFF0D1117u;
        p.modal_hdr = 0xFF141C26u;
        return p;
    }
    p.bg = 0xFF171310u;
    p.panel = 0xFF221C17u;
    p.panel_alt = 0xFF2B241Eu;
    p.toolbar = 0xFF1C1712u;
    p.toolbar_btn = 0xFF2E261Fu;
    p.toolbar_hi = 0xFFE09A20u;
    p.header = 0xFF312820u;
    p.border = 0xFF463A2Fu;
    p.border_light = 0xFF5A4B3Eu;
    p.row_a = 0xFF221C17u;
    p.row_b = 0xFF27211Cu;
    p.sel_bg = 0xFFE09A20u;
    p.sel_txt = 0xFF12100Eu;
    p.accent = 0xFFE09A20u;
    p.text = 0xFFF2EDE8u;
    p.text_dim = 0xFFB5A89Au;
    p.ok = 0xFF66E055u;
    p.bad = 0xFF5566FFu;
    p.modal_bg = 0xFF241E19u;
    p.modal_hdr = 0xFF342B23u;
    return p;
}

static void draw_thick_line(float x1, float y1, float x2, float y2, float thickness, uint32_t col)
{
    vita2d_draw_line(x1, y1, x2, y2, col);
    if (thickness >= 1.5f) {
        vita2d_draw_line(x1 + 0.6f, y1, x2 + 0.6f, y2, col);
        vita2d_draw_line(x1 - 0.6f, y1, x2 - 0.6f, y2, col);
        vita2d_draw_line(x1, y1 + 0.6f, x2, y2 + 0.6f, col);
        vita2d_draw_line(x1, y1 - 0.6f, x2, y2 - 0.6f, col);
    }
}

static void draw_ring(float cx, float cy, float r, float thickness, uint32_t col)
{
    const int segs = 24;
    for (int i = 0; i < segs; i++) {
        float a0 = (float)i * 6.2831853f / (float)segs;
        float a1 = (float)(i + 1) * 6.2831853f / (float)segs;
        draw_thick_line(cx + cosf(a0) * r, cy + sinf(a0) * r, cx + cosf(a1) * r, cy + sinf(a1) * r, thickness, col);
    }
}

static vita2d_pgf *g_pgf = NULL;
static vita2d_font *g_ttf = NULL;
static int g_loaded_font_id = -1;
static char g_loaded_font_path[NEXUS_MAX_PATH] = {0};

static unsigned int font_px_for_scale(float scale)
{
    int px = (int)(scale * 22.0f + 0.5f);
    if (px < 10) px = 10;
    if (px > 48) px = 48;
    return (unsigned int)px;
}

static const char *builtin_font_path(int font_id)
{
    switch (font_id) {
    case NEXUS_FONT_FREESANS: return "app0:data/FreeSans.ttf";
    case NEXUS_FONT_NIMBUS_BOLD: return "app0:data/fonts/NimbusSans-Bold.otf";
    case NEXUS_FONT_DEJAVU_SANS: return "app0:data/fonts/DejaVuSans.ttf";
    case NEXUS_FONT_DEJAVU_MONO: return "app0:data/fonts/DejaVuSansMono.ttf";
    case NEXUS_FONT_DEJAVU_SERIF: return "app0:data/fonts/DejaVuSerif.ttf";
    case NEXUS_FONT_CUSTOM: return g_nexus_settings.custom_font_path[0] ? g_nexus_settings.custom_font_path : NULL;
    default: return NULL;
    }
}

void nexus_ui_apply_font_settings(void)
{
    int want_id = g_nexus_settings.font_id;
    if (want_id < 0 || want_id >= NEXUS_FONT_COUNT)
        want_id = NEXUS_FONT_PGF;
    const char *want_path = builtin_font_path(want_id);
    if (want_id == g_loaded_font_id &&
        ((!want_path && !g_loaded_font_path[0]) ||
         (want_path && !strcmp(want_path, g_loaded_font_path)))) {
        return;
    }
    vita2d_wait_rendering_done();
    if (g_ttf) {
        vita2d_free_font(g_ttf);
        g_ttf = NULL;
    }
    g_loaded_font_id = want_id;
    snprintf(g_loaded_font_path, sizeof(g_loaded_font_path), "%s", want_path ? want_path : "");
    if (want_path && want_path[0]) {
        const char *open_path = want_path;
        char alt_path[NEXUS_MAX_PATH];
        if (!nexus_file_exists(open_path) && !strncmp(open_path, "app0:", 5)) {
            snprintf(alt_path, sizeof(alt_path), "ux0:app/AMGNXS001/%s", open_path + 5);
            if (nexus_file_exists(alt_path))
                open_path = alt_path;
        }
        g_ttf = vita2d_load_font_file(open_path);
        if (g_ttf) {
            static const char *const warm =
                " !\"#$%&'()*+,-./0123456789:;<=>?@"
                "ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`"
                "abcdefghijklmnopqrstuvwxyz{|}~"
                "\xC3\xA0\xC3\xA8\xC3\xA9\xC3\xAC\xC3\xB2\xC3\xB9"
                "\xC3\x80\xC3\x88\xC3\x89\xC3\x8C\xC3\x92\xC3\x99"
                "\xC3\xA4\xC3\xB6\xC3\xBC\xC3\x9F\xC3\xB1\xC3\xA7";
            vita2d_font_text_width(g_ttf, 24, warm);
        }
    }
}

int nexus_font_width(void *pgf_font, float scale, const char *text)
{
    if (!text || !text[0])
        return 0;
    if (g_ttf)
        return vita2d_font_text_width(g_ttf, font_px_for_scale(scale), text);
    vita2d_pgf *pgf = pgf_font ? (vita2d_pgf *)pgf_font : g_pgf;
    return pgf ? vita2d_pgf_text_width(pgf, scale, text) : 0;
}

void nexus_font_draw(void *pgf_font, int x, int y, uint32_t color, float scale, const char *text)
{
    if (!text || !text[0])
        return;
    if (g_ttf) {
        vita2d_font_draw_text(g_ttf, x, y, color, font_px_for_scale(scale), text);
        return;
    }
    vita2d_pgf *pgf = pgf_font ? (vita2d_pgf *)pgf_font : g_pgf;
    if (pgf)
        vita2d_pgf_draw_text(pgf, x, y, color, scale, text);
}

static float fit_scale_for_width(void *pgf_font, float base_scale, float max_w, const char *txt)
{
    if ((!pgf_font && !g_pgf && !g_ttf) || !txt || !txt[0] || max_w <= 4.0f)
        return base_scale;
    float s = base_scale;
    int tw = nexus_font_width(pgf_font, s, txt);
    for (int i = 0; i < 4 && tw > 0 && (float)tw > max_w; i++) {
        float next_s = s * (max_w / (float)tw);
        if (g_ttf)
            next_s *= 0.96f;
        if (next_s >= s)
            next_s = s - 0.03f;
        if (next_s < 0.25f) {
            s = 0.25f;
            break;
        }
        s = next_s;
        tw = nexus_font_width(pgf_font, s, txt);
    }
    return s;
}

void nexus_font_draw_fitted(void *pgf_font, int x, int y, float max_w, int align, uint32_t color, float scale, const char *text)
{
    if ((!pgf_font && !g_pgf && !g_ttf) || !text || !text[0])
        return;
    float s = fit_scale_for_width(pgf_font, scale, max_w, text);
    int tw = nexus_font_width(pgf_font, s, text);
    int dx = x;
    if (align == 1)
        dx = x + (int)((max_w - (float)tw) * 0.5f);
    else if (align == 2)
        dx = x + (int)(max_w - (float)tw);
    nexus_font_draw(pgf_font, dx, y, color, s, text);
}

static float ps_btn_width(int btn_type, float scale)
{
    if (btn_type == NEXUS_PS_L || btn_type == NEXUS_PS_R)
        return 24.0f * scale;
    if (btn_type == NEXUS_PS_SELECT || btn_type == NEXUS_PS_START)
        return (btn_type == NEXUS_PS_START ? 42.0f : 32.0f) * scale;
    if (btn_type == NEXUS_PS_DPAD)
        return 20.0f * scale;
    return 18.0f * scale;
}

float nexus_draw_ps_btn(void *pgf_font, float x, float y, int btn_type, float scale)
{
    float h = 18.0f * scale;
    float cy = y + h * 0.5f;

    if (btn_type == NEXUS_PS_L || btn_type == NEXUS_PS_R) {
        float w = 24.0f * scale;
        vita2d_draw_rectangle(x, y + 1.0f, w, h - 2.0f, 0xFF3A414Cu);
        vita2d_draw_rectangle(x + 1.0f, y + 1.0f, w - 2.0f, 2.0f, 0xFF7B8798u);
        vita2d_draw_rectangle(x, y + h - 2.0f, w, 1.0f, 0xFF1A1E24u);
        vita2d_draw_rectangle(x, y + 1.0f, 1.0f, h - 2.0f, 0xFF606B7Au);
        vita2d_draw_rectangle(x + w - 1.0f, y + 1.0f, 1.0f, h - 2.0f, 0xFF606B7Au);
        if (pgf_font || g_ttf || g_pgf) {
            const char *lbl = (btn_type == NEXUS_PS_L) ? "L" : "R";
            float ts = fit_scale_for_width(pgf_font, 0.65f * scale, w - 4.0f, lbl);
            int tw = nexus_font_width(pgf_font, ts, lbl);
            nexus_font_draw(pgf_font, (int)(x + (w - tw) * 0.5f), (int)(cy + 5.0f * scale), 0xFFF4F8FFu, ts, lbl);
        }
        return w;
    }

    if (btn_type == NEXUS_PS_SELECT || btn_type == NEXUS_PS_START) {
        float w = (btn_type == NEXUS_PS_START ? 42.0f : 32.0f) * scale;
        float r = (h - 2.0f) * 0.5f;
        vita2d_draw_fill_circle(x + r, cy, r, 0xFF2E3540u);
        vita2d_draw_fill_circle(x + w - r, cy, r, 0xFF2E3540u);
        vita2d_draw_rectangle(x + r, cy - r, w - 2.0f * r, 2.0f * r, 0xFF2E3540u);
        vita2d_draw_rectangle(x + r, cy - r, w - 2.0f * r, 1.5f, 0xFF6E7C90u);
        vita2d_draw_rectangle(x + r, cy + r - 1.2f, w - 2.0f * r, 1.2f, 0xFF15191Eu);
        if (pgf_font || g_ttf || g_pgf) {
            const char *lbl = (btn_type == NEXUS_PS_START) ? "START" : "SEL";
            float ts = fit_scale_for_width(pgf_font, 0.56f * scale, w - 6.0f, lbl);
            int tw = nexus_font_width(pgf_font, ts, lbl);
            nexus_font_draw(pgf_font, (int)(x + (w - tw) * 0.5f), (int)(cy + 4.5f * scale), 0xFFE8EEF5u, ts, lbl);
        }
        return w;
    }

    if (btn_type == NEXUS_PS_DPAD) {
        float w = 20.0f * scale;
        float cx = x + w * 0.5f;
        vita2d_draw_fill_circle(cx, cy, 9.5f * scale, 0xFF1E2228u);
        float a = 2.6f * scale;
        float b = 6.5f * scale;
        vita2d_draw_rectangle(cx - a, cy - b, a * 2.0f, b * 2.0f, 0xFFD0D8E2u);
        vita2d_draw_rectangle(cx - b, cy - a, b * 2.0f, a * 2.0f, 0xFFD0D8E2u);
        vita2d_draw_fill_circle(cx, cy, 1.8f * scale, 0xFF5A6574u);
        return w;
    }

    float r = 9.0f * scale;
    float cx = x + r;
    vita2d_draw_fill_circle(cx, cy, r + 0.5f, 0xFF101317u);
    vita2d_draw_fill_circle(cx, cy, r - 0.5f, 0xFF232830u);
    vita2d_draw_fill_circle(cx - 1.5f * scale, cy - 2.0f * scale, r * 0.55f, 0x22FFFFFFu);

    float s = 4.6f * scale;
    if (btn_type == NEXUS_PS_CROSS) {
        uint32_t c = 0xFFFFB840u;
        draw_thick_line(cx - s, cy - s, cx + s, cy + s, 2.0f, c);
        draw_thick_line(cx + s, cy - s, cx - s, cy + s, 2.0f, c);
    } else if (btn_type == NEXUS_PS_CIRCLE) {
        uint32_t c = 0xFF7A5CFFu;
        draw_ring(cx, cy, s + 0.2f, 2.0f, c);
    } else if (btn_type == NEXUS_PS_SQUARE) {
        uint32_t c = 0xFFFF6BE4u;
        float q = s * 0.92f;
        draw_thick_line(cx - q, cy - q, cx + q, cy - q, 1.8f, c);
        draw_thick_line(cx + q, cy - q, cx + q, cy + q, 1.8f, c);
        draw_thick_line(cx + q, cy + q, cx - q, cy + q, 1.8f, c);
        draw_thick_line(cx - q, cy + q, cx - q, cy - q, 1.8f, c);
    } else if (btn_type == NEXUS_PS_TRIANGLE) {
        uint32_t c = 0xFF98E83Bu;
        float tx1 = cx, ty1 = cy - s - 0.5f;
        float tx2 = cx - s - 0.4f, ty2 = cy + s * 0.85f;
        float tx3 = cx + s + 0.4f, ty3 = cy + s * 0.85f;
        draw_thick_line(tx1, ty1, tx2, ty2, 1.8f, c);
        draw_thick_line(tx2, ty2, tx3, ty3, 1.8f, c);
        draw_thick_line(tx3, ty3, tx1, ty1, 1.8f, c);
    }
    return r * 2.0f;
}

float nexus_draw_ps_hint(void *pgf_font, float x, float y, int btn_type, const char *label, uint32_t text_col, float text_scale)
{
    float bw = nexus_draw_ps_btn(pgf_font, x, y, btn_type, 0.95f);
    float nx = x + bw + 5.0f;
    if ((pgf_font || g_ttf || g_pgf) && label && label[0]) {
        nexus_font_draw(pgf_font, (int)nx, (int)(y + 13.5f), text_col, text_scale, label);
        nx += nexus_font_width(pgf_font, text_scale, label) + 14.0f;
    }
    return nx;
}

static float measure_ps_hint_row(void *pgf_font, float ratio, float text_scale, const NexusPsHintItem *items, int count)
{
    float w = 0.0f;
    float bsc = 0.95f * ratio;
    float tsc = text_scale * ratio;
    for (int i = 0; i < count; i++) {
        w += ps_btn_width(items[i].btn_type, bsc);
        if (items[i].label && items[i].label[0]) {
            w += 5.0f * ratio + (float)nexus_font_width(pgf_font, tsc, items[i].label);
        }
        if (i + 1 < count) {
            float gap = (items[i].gap_after > 0.0f) ? items[i].gap_after : 14.0f;
            w += gap * ratio;
        }
    }
    return w;
}

float nexus_draw_ps_hint_row(void *pgf_font, float x, float max_x, float y, uint32_t text_col, float text_scale, const NexusPsHintItem *items, int count)
{
    if (!items || count <= 0)
        return x;
    float avail = max_x - x;
    float ratio = 1.0f;
    if (avail > 20.0f) {
        float w = measure_ps_hint_row(pgf_font, ratio, text_scale, items, count);
        for (int step = 0; step < 4 && w > avail; step++) {
            float next = ratio * (avail / w);
            if (g_ttf)
                next *= 0.96f;
            if (next >= ratio)
                next = ratio - 0.05f;
            if (next < 0.45f) {
                ratio = 0.45f;
                break;
            }
            ratio = next;
            w = measure_ps_hint_row(pgf_font, ratio, text_scale, items, count);
        }
    }
    float bsc = 0.95f * ratio;
    float tsc = text_scale * ratio;
    float cy = y + 9.0f * 0.95f;
    float h = 18.0f * bsc;
    float by = cy - h * 0.5f;
    float ty = cy + 5.0f * ratio;
    float cx = x;
    for (int i = 0; i < count; i++) {
        float bw = nexus_draw_ps_btn(pgf_font, cx, by, items[i].btn_type, bsc);
        cx += bw;
        if ((pgf_font || g_ttf || g_pgf) && items[i].label && items[i].label[0]) {
            cx += 5.0f * ratio;
            nexus_font_draw(pgf_font, (int)cx, (int)ty, text_col, tsc, items[i].label);
            cx += (float)nexus_font_width(pgf_font, tsc, items[i].label);
        }
        if (i + 1 < count) {
            float gap = (items[i].gap_after > 0.0f) ? items[i].gap_after : 14.0f;
            cx += gap * ratio;
        }
    }
    return cx;
}

void nexus_draw_boing_ball_3d(void *tex_ptr, float cx, float cy, float radius, float rot_x, float rot_y)
{
    vita2d_texture *tex = (vita2d_texture *)tex_ptr;
    if (!tex || radius <= 2.0f)
        return;
    int tw = (int)vita2d_texture_get_width(tex);
    int th = (int)vita2d_texture_get_height(tex);
    int dim = tw < th ? tw : th;
    if (dim < 16)
        return;
    uint32_t *datap = (uint32_t *)vita2d_texture_get_datap(tex);
    unsigned int stride = vita2d_texture_get_stride(tex) / 4;
    if (!datap || stride == 0)
        return;

    float r = (float)dim * 0.46f;
    float half = (float)dim * 0.5f;
    float cxr = cosf(rot_x), sxr = sinf(rot_x);
    float cyr = cosf(rot_y), syr = sinf(rot_y);
    const float inv_pi = 0.318309886f;

    for (int py = 0; py < dim; py++) {
        float ny = ((float)py + 0.5f - half) / r;
        float ny2 = ny * ny;
        uint32_t *row = datap + py * stride;
        for (int px = 0; px < dim; px++) {
            float nx = ((float)px + 0.5f - half) / r;
            float d2 = nx * nx + ny2;
            if (d2 > 1.0f) {
                row[px] = 0x00000000u;
                continue;
            }
            float nz = sqrtf(1.0f - d2);
            float y1 = ny * cxr - nz * sxr;
            float z1 = ny * sxr + nz * cxr;
            float x2 = nx * cyr + z1 * syr;
            float z2 = -nx * syr + z1 * cyr;
            float lon = atan2f(x2, z2);
            float lat = asinf(y1 < -1.0f ? -1.0f : (y1 > 1.0f ? 1.0f : y1));
            int tx_idx = (int)floorf((lon + 3.14159265f) * 8.0f * inv_pi);
            int ty_idx = (int)floorf((lat + 1.57079633f) * 8.0f * inv_pi);
            int is_red = ((tx_idx + ty_idx) & 1);
            float light = -0.35f * nx - 0.35f * ny + 0.87f * nz;
            if (light < 0.0f) light = 0.0f;
            float shade = 0.34f + 0.66f * light;
            uint8_t cr = (uint8_t)((is_red ? 232.0f : 246.0f) * shade);
            uint8_t cg = (uint8_t)((is_red ? 32.0f : 246.0f) * shade);
            uint8_t cb = (uint8_t)((is_red ? 32.0f : 250.0f) * shade);
            float alpha = 1.0f;
            if (d2 > 0.92f) {
                alpha = (1.0f - d2) / 0.08f;
                if (alpha < 0.0f) alpha = 0.0f;
            }
            uint8_t ca = (uint8_t)(255.0f * alpha);
            row[px] = ((uint32_t)ca << 24) | ((uint32_t)cb << 16) | ((uint32_t)cg << 8) | (uint32_t)cr;
        }
    }
    float sc = (radius * 2.0f) / (float)dim;
    vita2d_draw_texture_part_scale(tex, cx - radius * (half / r), cy - radius * (half / r), 0, 0, (float)dim, (float)dim, sc, sc);
}

enum UiModal {
    MODAL_NONE = 0,
    MODAL_HARDWARE,
    MODAL_WHDLOAD,
    MODAL_OPTIONS,
    MODAL_FTP,
    MODAL_ABOUT,
    MODAL_BROWSER,
    MODAL_BUBBLE,
    MODAL_DISK_CREATE,
    MODAL_CUSTOM_CATS,
    MODAL_KICKS
};

static int g_category = NEXUS_CAT_ALL;
static int g_filtered[NEXUS_MAX_GAMES];
static int g_filtered_count = 0;
static int g_sel = 0;
static int g_scroll = 0;
static char g_search[64] = {0};
static int g_az_filter = 0;
static int g_az_cursor = 0;
static int g_focus_zone = 0;
static int g_tab_cursor = 0;

static int g_modal = MODAL_NONE;
static int g_modal_sel = 0;
static int g_modal_scroll = 0;
static float g_about_scroll_px = 0.0f;
static int g_about_paused = 0;
static NexusHardwareCfg g_edit_hw;
static int g_edit_game_idx = -1;

static uint32_t g_repeat_at = 0;
static char g_toast[160] = {0};
static uint32_t g_toast_until = 0;

static vita2d_texture *g_cover_tex = NULL;
static vita2d_texture *g_about_boing_tex[2] = { NULL, NULL };
static int g_about_boing_idx = 0;
static char g_cover_loaded_path[NEXUS_MAX_PATH] = {0};

static SceUID g_dl_thr = -1;
static volatile int g_dl_running = 0;
static volatile int g_dl_cancel = 0;
static volatile int g_dl_mode = 0;
static volatile int g_dl_pct = 0;
static volatile int g_dl_done_kb = 0;
static volatile int g_dl_tot_kb = 0;
static char g_dl_stage[128] = {0};
static volatile int g_dl_result = -1;

static int g_ime_active = 0;
static int g_ime_target = 0;
static uint16_t g_ime_init[64];
static uint16_t g_ime_buf[64];

static int g_bubble_game_idx = -1;
static NexusBubbleStyle g_bubble_cfg;
static char g_bubble_tid[16] = {0};
static int g_bubble_installed = 0;
static int g_bubble_from_cover = 0;
static char g_bubble_status[128] = {0};
static int g_bubble_scroll = 0;
static vita2d_texture *g_bubble_prev_tex = NULL;
static vita2d_texture *g_bubble_sheet_tex = NULL;

static SceUID g_bbl_thr = -1;
static volatile int g_bbl_running = 0;
static volatile int g_bbl_pct = 0;
static char g_bbl_stage[128] = {0};
static volatile int g_bbl_result = -1;
static char g_bbl_err[128] = {0};

static char g_br_dir[NEXUS_MAX_PATH] = "ux0:data";
static char g_br_items[256][128];
static int g_br_is_dir[256];
static int g_br_count = 0;
static int g_br_target = 0;

static int g_pause_sel = 0;
static int g_pause_scroll = 0;
static int g_pause_slot = 0;
static int g_pause_d_idx[4] = { 0, 1, 2, 3 };
static int g_pause_slot_ok[5] = {0};
static char g_pause_slot_date[5][24] = { {0}, {0}, {0}, {0}, {0} };
static vita2d_texture *g_pause_slot_tex[5] = { NULL, NULL, NULL, NULL, NULL };
static int g_pause_slot_mode = 0;
static int g_pause_slot_sel = 0;
static void pause_free_slot_tex(void);
static char g_pause_status[128] = {0};
static char g_pause_df_path[4][NEXUS_MAX_PATH] = { {0}, {0}, {0}, {0} };
static char g_pause_pick_path[NEXUS_MAX_PATH] = {0};
static int g_pause_disk_mode = 0;
static int g_pause_disk_drv = 0;
static int g_pause_disk_sel = 0;
static int g_pause_disk_scroll = 0;

static int g_kp_active = 0;
static int g_kp_mode = 0;
static int g_kp_btn = 0;
static int g_kp_row = 0;
static int g_kp_col = 0;

static int g_dc_type = 0;
static int g_dc_size_idx = 1;
static char g_dc_name[40] = "SaveDisk";
static int g_dc_custom_name = 0;
static const int g_dc_sizes_mb[4] = { 10, 20, 32, 40 };

static int g_cc_game_idx = -1;
static int g_cc_rename_idx = -1;
static int g_cat_scroll = 0;

static const int PAUSE_TOTAL_ROWS = 39;
static const float g_tb_x[7] = { 164.0f, 248.0f, 344.0f, 434.0f, 518.0f, 574.0f, 638.0f };
static const float g_tb_w[7] = {  80.0f,  92.0f,  86.0f,  80.0f,  52.0f,  60.0f, 122.0f };

static int is_oled_theme(void)
{
    return g_nexus_settings.theme == NEXUS_THEME_OLED;
}

static int ui_fsize_idx(void)
{
    int s = g_nexus_settings.font_size;
    if (s < 0) return 0;
    if (s >= NEXUS_FSIZE_COUNT) return NEXUS_FSIZE_COUNT - 1;
    return s;
}

static int ui_list_vis_rows(void)
{
    static const int rows[NEXUS_FSIZE_COUNT] = { 16, 15, 12, 10 };
    return rows[ui_fsize_idx()];
}

static float ui_list_top_y(void)
{
    return is_oled_theme() ? 120.0f : 90.0f;
}

static float ui_list_area_h(void)
{
    return is_oled_theme() ? 378.0f : 396.0f;
}

static float ui_list_row_h(void)
{
    return ui_list_area_h() / (float)ui_list_vis_rows();
}

static float ui_list_scale(void)
{
    static const float sc[NEXUS_FSIZE_COUNT] = { 0.72f, 0.80f, 0.98f, 1.16f };
    return sc[ui_fsize_idx()];
}

static int ui_modal_vis_rows(void)
{
    static const int rows[NEXUS_FSIZE_COUNT] = { 12, 11, 9, 8 };
    return rows[ui_fsize_idx()];
}

static float ui_modal_row_h(void)
{
    return 363.0f / (float)ui_modal_vis_rows();
}

static float ui_modal_lbl_scale(void)
{
    static const float sc[NEXUS_FSIZE_COUNT] = { 0.74f, 0.82f, 0.96f, 1.10f };
    return sc[ui_fsize_idx()];
}

static float ui_modal_val_scale(void)
{
    static const float sc[NEXUS_FSIZE_COUNT] = { 0.72f, 0.78f, 0.92f, 1.06f };
    return sc[ui_fsize_idx()];
}

static int ui_pause_vis_rows(void)
{
    static const int rows[NEXUS_FSIZE_COUNT] = { 16, 15, 12, 10 };
    return rows[ui_fsize_idx()];
}

static float ui_pause_row_h(void)
{
    return 394.0f / (float)ui_pause_vis_rows();
}

static float ui_pause_scale(void)
{
    static const float sc[NEXUS_FSIZE_COUNT] = { 0.72f, 0.80f, 0.96f, 1.10f };
    return sc[ui_fsize_idx()];
}

static float ui_cat_scale(void)
{
    static const float sc[NEXUS_FSIZE_COUNT] = { 0.70f, 0.76f, 0.82f, 0.86f };
    return sc[ui_fsize_idx()];
}

static float ui_audit_scale(void)
{
    static const float sc[NEXUS_FSIZE_COUNT] = { 0.66f, 0.72f, 0.78f, 0.82f };
    return sc[ui_fsize_idx()];
}

static float ui_insp_scale(void)
{
    static const float sc[NEXUS_FSIZE_COUNT] = { 0.70f, 0.74f, 0.82f, 0.88f };
    return sc[ui_fsize_idx()];
}

static const char *font_type_label(int id)
{
    switch (id) {
    case NEXUS_FONT_PGF: return "Vita System (PGF)";
    case NEXUS_FONT_FREESANS: return "FreeSans (Arial)";
    case NEXUS_FONT_NIMBUS_BOLD: return "Nimbus Bold";
    case NEXUS_FONT_DEJAVU_SANS: return "DejaVu Sans";
    case NEXUS_FONT_DEJAVU_MONO: return "DejaVu Mono";
    case NEXUS_FONT_DEJAVU_SERIF: return "DejaVu Serif";
    case NEXUS_FONT_CUSTOM: return "Custom (.ttf/.otf)";
    default: return "Vita System (PGF)";
    }
}

static const char *font_size_label(int sz)
{
    switch (sz) {
    case NEXUS_FSIZE_8: return "8 pt (Compact)";
    case NEXUS_FSIZE_10: return "10 pt (Standard)";
    case NEXUS_FSIZE_12: return "12 pt (Large)";
    case NEXUS_FSIZE_14: return "14 pt (Extra Large)";
    default: return "10 pt (Standard)";
    }
}

static int is_font_file_name(const char *name)
{
    if (!name || !name[0])
        return 0;
    size_t l = strlen(name);
    return (l > 4 && (!strcasecmp(name + l - 4, ".ttf") || !strcasecmp(name + l - 4, ".otf")));
}

void nexus_ui_toast(const char *msg, uint32_t duration_ms)
{
    if (!msg)
        return;
    snprintf(g_toast, sizeof(g_toast), "%s", msg);
    g_toast_until = nexus_get_ticks_ms() + duration_ms;
}

static void free_cover(void)
{
    if (g_cover_tex) {
        vita2d_wait_rendering_done();
        vita2d_free_texture(g_cover_tex);
        g_cover_tex = NULL;
    }
    g_cover_loaded_path[0] = '\0';
}

static void ensure_cover_loaded(NexusGameEntry *g)
{
    if (!g) {
        free_cover();
        return;
    }
    nexus_find_cover(g);
    if (!g->cover_path[0]) {
        free_cover();
        return;
    }
    if (!strcmp(g->cover_path, g_cover_loaded_path) && g_cover_tex)
        return;
    free_cover();
    size_t l = strlen(g->cover_path);
    if (l > 4 && !strcasecmp(g->cover_path + l - 4, ".png")) {
        g_cover_tex = vita2d_load_PNG_file(g->cover_path);
    } else {
        g_cover_tex = vita2d_load_JPEG_file(g->cover_path);
    }
    if (g_cover_tex) {
        snprintf(g_cover_loaded_path, sizeof(g_cover_loaded_path), "%s", g->cover_path);
    }
}

static void sync_selected_cover(void)
{
    if (g_filtered_count > 0 && g_sel >= 0 && g_sel < g_filtered_count) {
        ensure_cover_loaded(&g_nexus_games[g_filtered[g_sel]]);
    } else {
        free_cover();
    }
}

static int total_cat_count(void)
{
    return NEXUS_CAT_COUNT + nexus_custom_cat_count();
}

static const char *category_label(int cat)
{
    static const int cat_ids[NEXUS_CAT_COUNT] = {
        STR_CAT_ALL, STR_CAT_FAVORITES, STR_CAT_RECENT, STR_CAT_WHDLOAD, STR_CAT_LHA,
        STR_CAT_FLOPPY, STR_CAT_HDF, STR_CAT_CD, STR_CAT_UAE, STR_CAT_SYSTEMS,
        STR_CAT_MOST_PLAYED
    };
    if (cat >= 0 && cat < NEXUS_CAT_COUNT)
        return nexus_tr(cat_ids[cat]);
    int ci = cat - NEXUS_CAT_COUNT;
    if (ci >= 0 && ci < nexus_custom_cat_count())
        return nexus_custom_cat_name(ci);
    return nexus_tr(STR_CAT_ALL);
}

static void sync_cat_scroll(void)
{
    int tot = total_cat_count();
    if (g_category >= tot)
        g_category = 0;
    if (tot <= 11) {
        g_cat_scroll = 0;
        return;
    }
    if (g_category < g_cat_scroll)
        g_cat_scroll = g_category;
    if (g_category >= g_cat_scroll + 11)
        g_cat_scroll = g_category - 10;
    if (g_cat_scroll > tot - 11)
        g_cat_scroll = tot - 11;
    if (g_cat_scroll < 0)
        g_cat_scroll = 0;
}

static int matches_category(const NexusGameEntry *g, int cat)
{
    if (cat >= NEXUS_CAT_COUNT)
        return nexus_custom_cat_has_game(cat - NEXUS_CAT_COUNT, g);
    switch (cat) {
    case NEXUS_CAT_ALL: return 1;
    case NEXUS_CAT_FAVORITES: return g->is_favorite;
    case NEXUS_CAT_RECENT: return g->recent_order > 0;
    case NEXUS_CAT_WHDLOAD: return g->format == NEXUS_FMT_WHDLOAD;
    case NEXUS_CAT_LHA: return g->format == NEXUS_FMT_LHA;
    case NEXUS_CAT_FLOPPY: return g->format == NEXUS_FMT_ADF || g->format == NEXUS_FMT_IPF || g->format == NEXUS_FMT_DMS;
    case NEXUS_CAT_HDF: return g->format == NEXUS_FMT_HDF;
    case NEXUS_CAT_CD: return g->format == NEXUS_FMT_CD32 || g->format == NEXUS_FMT_CDTV;
    case NEXUS_CAT_UAE: return g->format == NEXUS_FMT_UAE;
    case NEXUS_CAT_SYSTEMS: return g->format == NEXUS_FMT_SYSTEM;
    case NEXUS_CAT_MOST_PLAYED: return (g->play_seconds > 0 || g->launch_count > 0);
    default: return 1;
    }
}

static int count_category(int cat)
{
    int c = 0;
    for (int i = 0; i < g_nexus_game_count; i++) {
        if (matches_category(&g_nexus_games[i], cat))
            c++;
    }
    return c;
}

static int str_contains_ci(const char *hay, const char *needle)
{
    if (!needle || !needle[0])
        return 1;
    if (!hay)
        return 0;
    char h[256], n[64];
    size_t i;
    for (i = 0; hay[i] && i < 255; i++) h[i] = (char)tolower((unsigned char)hay[i]);
    h[i] = '\0';
    for (i = 0; needle[i] && i < 63; i++) n[i] = (char)tolower((unsigned char)needle[i]);
    n[i] = '\0';
    return strstr(h, n) != NULL;
}

static int cmp_recent_idx(const void *a, const void *b)
{
    int ia = *(const int *)a;
    int ib = *(const int *)b;
    return g_nexus_games[ia].recent_order - g_nexus_games[ib].recent_order;
}

static int cmp_most_played_idx(const void *a, const void *b)
{
    int ia = *(const int *)a;
    int ib = *(const int *)b;
    const NexusGameEntry *ga = &g_nexus_games[ia];
    const NexusGameEntry *gb = &g_nexus_games[ib];
    if (gb->play_seconds != ga->play_seconds)
        return (gb->play_seconds > ga->play_seconds) ? 1 : -1;
    if (gb->launch_count != ga->launch_count)
        return (gb->launch_count > ga->launch_count) ? 1 : -1;
    return ia - ib;
}

static int cmp_fmt_idx(const void *a, const void *b)
{
    int ia = *(const int *)a;
    int ib = *(const int *)b;
    const NexusGameEntry *ga = &g_nexus_games[ia];
    const NexusGameEntry *gb = &g_nexus_games[ib];
    if (ga->format != gb->format)
        return ga->format - gb->format;
    return strcasecmp(ga->title, gb->title);
}

static int matches_az(const char *title, int az_idx)
{
    if (az_idx <= 0 || !title || !title[0])
        return 1;
    unsigned char ch = (unsigned char)toupper((unsigned char)title[0]);
    if (az_idx == 1)
        return !(ch >= 'A' && ch <= 'Z');
    return ch == (unsigned char)('A' + az_idx - 2);
}

static void rebuild_filter(void)
{
    g_filtered_count = 0;
    for (int i = 0; i < g_nexus_game_count; i++) {
        if (matches_category(&g_nexus_games[i], g_category) &&
            matches_az(g_nexus_games[i].title, g_az_filter) &&
            str_contains_ci(g_nexus_games[i].title, g_search)) {
            g_filtered[g_filtered_count++] = i;
        }
    }
    if (g_category == NEXUS_CAT_RECENT && g_filtered_count > 1) {
        qsort(g_filtered, (size_t)g_filtered_count, sizeof(int), cmp_recent_idx);
    } else if (g_category == NEXUS_CAT_MOST_PLAYED && g_filtered_count > 1) {
        qsort(g_filtered, (size_t)g_filtered_count, sizeof(int), cmp_most_played_idx);
    } else if (g_filtered_count > 1) {
        if (g_nexus_settings.lib_sort == 1)
            qsort(g_filtered, (size_t)g_filtered_count, sizeof(int), cmp_fmt_idx);
        else if (g_nexus_settings.lib_sort == 2)
            qsort(g_filtered, (size_t)g_filtered_count, sizeof(int), cmp_most_played_idx);
        else if (g_nexus_settings.lib_sort == 3)
            qsort(g_filtered, (size_t)g_filtered_count, sizeof(int), cmp_recent_idx);
    }
    if (g_sel >= g_filtered_count)
        g_sel = g_filtered_count > 0 ? g_filtered_count - 1 : 0;
    if (g_sel < 0)
        g_sel = 0;
    if (g_sel < g_scroll)
        g_scroll = g_sel;
    if (g_sel >= g_scroll + ui_list_vis_rows())
        g_scroll = g_sel - ui_list_vis_rows() + 1;
    if (g_scroll < 0)
        g_scroll = 0;
}

static void utf8_to_u16(const char *src, uint16_t *dst, size_t max_chars)
{
    size_t n = 0;
    if (!src || !dst || max_chars == 0)
        return;
    for (size_t i = 0; src[i] && n + 1 < max_chars; i++) {
        uint8_t c = (uint8_t)src[i];
        if (c < 0x80) {
            dst[n++] = c;
        } else if ((c & 0xE0) == 0xC0 && src[i + 1]) {
            dst[n++] = (uint16_t)(((c & 0x1F) << 6) | ((uint8_t)src[++i] & 0x3F));
        } else if ((c & 0xF0) == 0xE0 && src[i + 1] && src[i + 2]) {
            uint16_t ch = (uint16_t)(((c & 0x0F) << 12) | (((uint8_t)src[i + 1] & 0x3F) << 6) | ((uint8_t)src[i + 2] & 0x3F));
            i += 2;
            dst[n++] = ch;
        }
    }
    dst[n] = 0;
}

static void u16_to_utf8(const uint16_t *src, char *dst, size_t dst_sz)
{
    size_t j = 0;
    if (!src || !dst || dst_sz == 0)
        return;
    for (size_t i = 0; src[i] && j + 4 < dst_sz; i++) {
        uint16_t ch = src[i];
        if (ch < 0x80) {
            dst[j++] = (char)ch;
        } else if (ch < 0x800) {
            dst[j++] = (char)(0xC0 | (ch >> 6));
            dst[j++] = (char)(0x80 | (ch & 0x3F));
        } else {
            dst[j++] = (char)(0xE0 | (ch >> 12));
            dst[j++] = (char)(0x80 | ((ch >> 6) & 0x3F));
            dst[j++] = (char)(0x80 | (ch & 0x3F));
        }
    }
    dst[j] = '\0';
}

static void free_bubble_preview(void)
{
    if (g_bubble_prev_tex) {
        vita2d_wait_rendering_done();
        vita2d_free_texture(g_bubble_prev_tex);
        g_bubble_prev_tex = NULL;
    }
    if (g_bubble_sheet_tex) {
        vita2d_wait_rendering_done();
        vita2d_free_texture(g_bubble_sheet_tex);
        g_bubble_sheet_tex = NULL;
    }
}

static void upload_rgba_tex(vita2d_texture **tex, const uint8_t *rgba, int w, int h)
{
    if (!tex || !rgba)
        return;
    if (!*tex) {
        *tex = vita2d_create_empty_texture_format((unsigned int)w, (unsigned int)h, SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ABGR);
        if (*tex)
            vita2d_texture_set_filters(*tex, SCE_GXM_TEXTURE_FILTER_LINEAR, SCE_GXM_TEXTURE_FILTER_LINEAR);
    }
    if (*tex) {
        uint32_t *datap = (uint32_t *)vita2d_texture_get_datap(*tex);
        unsigned int stride = vita2d_texture_get_stride(*tex) / 4;
        if (datap && stride >= (unsigned int)w) {
            for (int y = 0; y < h; y++) {
                const uint8_t *src = rgba + (size_t)y * (size_t)w * 4u;
                uint32_t *dst = datap + (size_t)y * stride;
                for (int x = 0; x < w; x++) {
                    dst[x] = ((uint32_t)src[x * 4 + 3] << 24) |
                             ((uint32_t)src[x * 4 + 2] << 16) |
                             ((uint32_t)src[x * 4 + 1] << 8) |
                             (uint32_t)src[x * 4 + 0];
                }
            }
        }
    }
}

static int is_image_file_name(const char *name)
{
    if (!name || !name[0])
        return 0;
    size_t l = strlen(name);
    return (l > 4 && (!strcasecmp(name + l - 4, ".png") || !strcasecmp(name + l - 4, ".jpg"))) ||
           (l > 5 && !strcasecmp(name + l - 5, ".jpeg"));
}

static void refresh_bubble_preview(void)
{
    if (g_bubble_game_idx < 0 || g_bubble_game_idx >= g_nexus_game_count)
        return;
    NexusGameEntry *g = &g_nexus_games[g_bubble_game_idx];
    g_bubble_installed = nexus_bubble_is_installed(g, g_bubble_tid, sizeof(g_bubble_tid));
    uint8_t *rgba = (uint8_t *)malloc(128u * 128u * 4u);
    if (rgba) {
        if (nexus_bubble_render_preview_rgba(g, &g_bubble_cfg, rgba, &g_bubble_from_cover))
            upload_rgba_tex(&g_bubble_prev_tex, rgba, 128, 128);
        free(rgba);
    }
    uint8_t *sheet = (uint8_t *)malloc(268u * 160u * 4u);
    if (sheet) {
        if (nexus_bubble_render_sheet_rgba(g, &g_bubble_cfg, sheet, 268, 160))
            upload_rgba_tex(&g_bubble_sheet_tex, sheet, 268, 160);
        free(sheet);
    }
}

static void bbl_progress_cb(const char *stage, int pct, void *user)
{
    (void)user;
    if (stage)
        snprintf(g_bbl_stage, sizeof(g_bbl_stage), "%s", stage);
    __atomic_store_n(&g_bbl_pct, pct, __ATOMIC_RELEASE);
}

static int bbl_thread_entry(SceSize args, void *argp)
{
    (void)args;
    (void)argp;
    if (g_bubble_game_idx < 0 || g_bubble_game_idx >= g_nexus_game_count) {
        g_bbl_result = 0;
        __atomic_store_n(&g_bbl_running, 0, __ATOMIC_RELEASE);
        return sceKernelExitDeleteThread(0);
    }
    NexusGameEntry g = g_nexus_games[g_bubble_game_idx];
    NexusBubbleStyle st = g_bubble_cfg;
    char tid[16] = {0};
    char err[128] = {0};
    int ok = nexus_bubble_create(&g, &st, bbl_progress_cb, NULL, tid, sizeof(tid), err, sizeof(err));
    if (tid[0])
        snprintf(g_bubble_tid, sizeof(g_bubble_tid), "%s", tid);
    if (err[0])
        snprintf(g_bbl_err, sizeof(g_bbl_err), "%s", err);
    g_bbl_result = ok ? 1 : 0;
    __atomic_store_n(&g_bbl_running, 0, __ATOMIC_RELEASE);
    return sceKernelExitDeleteThread(0);
}

static void start_bubble_worker(void)
{
    if (__atomic_load_n(&g_bbl_running, __ATOMIC_ACQUIRE))
        return;
    if (g_bbl_thr >= 0) {
        sceKernelWaitThreadEnd(g_bbl_thr, NULL, NULL);
        sceKernelDeleteThread(g_bbl_thr);
        g_bbl_thr = -1;
    }
    __atomic_store_n(&g_bbl_pct, 2, __ATOMIC_RELEASE);
    g_bbl_result = -1;
    g_bbl_err[0] = '\0';
    snprintf(g_bbl_stage, sizeof(g_bbl_stage), "Preparazione pacchetto...");
    __atomic_store_n(&g_bbl_running, 1, __ATOMIC_RELEASE);
    g_bbl_thr = sceKernelCreateThread("nexus_bbl", bbl_thread_entry, 0x10000100, 256 * 1024, 0, 0, NULL);
    if (g_bbl_thr >= 0) {
        sceKernelStartThread(g_bbl_thr, 0, NULL);
    } else {
        __atomic_store_n(&g_bbl_running, 0, __ATOMIC_RELEASE);
        g_bbl_result = 0;
    }
}

static void open_bubble_modal(int game_idx)
{
    if (game_idx < 0 || game_idx >= g_nexus_game_count)
        return;
    NexusGameEntry *g = &g_nexus_games[game_idx];
    if (!nexus_bubble_supported(g)) {
        nexus_ui_toast("WHDLoad / LHA / HDF / ADF / CD32 only", 2000);
        return;
    }
    nexus_ensure_dirs();
    g_bubble_game_idx = game_idx;
    nexus_bubble_style_load(g, &g_bubble_cfg);
    g_bubble_status[0] = '\0';
    g_bubble_scroll = 0;
    __atomic_store_n(&g_bbl_pct, 0, __ATOMIC_RELEASE);
    g_bbl_stage[0] = '\0';
    refresh_bubble_preview();
    g_modal = MODAL_BUBBLE;
    g_modal_sel = 0;
    g_modal_scroll = 0;
}

static void start_ime_input(int target, const char *prompt, const char *init_text)
{
    if (g_ime_active)
        return;
    g_ime_target = target;
    memset(g_ime_init, 0, sizeof(g_ime_init));
    memset(g_ime_buf, 0, sizeof(g_ime_buf));
    static uint16_t title_u16[64];
    memset(title_u16, 0, sizeof(title_u16));
    utf8_to_u16(prompt ? prompt : "", title_u16, 63);
    utf8_to_u16(init_text ? init_text : "", g_ime_init, 63);

    SceImeDialogParam param;
    sceImeDialogParamInit(&param);
    param.supportedLanguages = 0x0001FFFF;
    param.languagesForced = SCE_TRUE;
    param.type = SCE_IME_TYPE_BASIC_LATIN;
    param.option = 0;
    param.dialogMode = SCE_IME_DIALOG_DIALOG_MODE_WITH_CANCEL;
    param.textBoxMode = SCE_IME_DIALOG_TEXTBOX_MODE_WITH_CLEAR;
    param.title = title_u16;
    param.maxTextLength = (target == 1) ? 48 : 40;
    param.initialText = g_ime_init;
    param.inputTextBuffer = g_ime_buf;
    if (sceImeDialogInit(&param) >= 0) {
        g_ime_active = 1;
    } else {
        nexus_ui_toast("IME error", 1600);
    }
}

static void update_ime_search(void)
{
    if (!g_ime_active)
        return;
    SceCommonDialogStatus st = sceImeDialogGetStatus();
    if (st == SCE_COMMON_DIALOG_STATUS_FINISHED) {
        SceImeDialogResult res;
        memset(&res, 0, sizeof(res));
        sceImeDialogGetResult(&res);
        if (res.button == SCE_IME_DIALOG_BUTTON_ENTER) {
            if (g_ime_target == 1) {
                char tmp[128];
                u16_to_utf8(g_ime_buf, tmp, sizeof(tmp));
                if (tmp[0]) {
                    snprintf(g_bubble_cfg.title, sizeof(g_bubble_cfg.title), "%s", tmp);
                    refresh_bubble_preview();
                }
            } else if (g_ime_target == 2) {
                char tmp[64];
                u16_to_utf8(g_ime_buf, tmp, sizeof(tmp));
                if (tmp[0]) {
                    snprintf(g_dc_name, sizeof(g_dc_name), "%s", tmp);
                    g_dc_custom_name = 1;
                }
            } else if (g_ime_target == 3) {
                char tmp[64];
                u16_to_utf8(g_ime_buf, tmp, sizeof(tmp));
                if (tmp[0]) {
                    int ci = nexus_custom_cat_create(tmp);
                    if (ci >= 0) {
                        if (g_cc_game_idx >= 0 && g_cc_game_idx < g_nexus_game_count && !nexus_custom_cat_has_game(ci, &g_nexus_games[g_cc_game_idx]))
                            nexus_custom_cat_toggle_game(ci, g_cc_game_idx);
                        g_modal_sel = ci;
                        nexus_ui_toast(nexus_tr(STR_CAT_CREATED), 1800);
                    }
                }
            } else if (g_ime_target == 4) {
                char tmp[64];
                u16_to_utf8(g_ime_buf, tmp, sizeof(tmp));
                if (tmp[0] && g_cc_rename_idx >= 0)
                    nexus_custom_cat_rename(g_cc_rename_idx, tmp);
            } else {
                u16_to_utf8(g_ime_buf, g_search, sizeof(g_search));
                g_sel = 0;
                g_scroll = 0;
                rebuild_filter();
            }
        }
        sceImeDialogTerm();
        g_ime_active = 0;
    } else if (st == SCE_COMMON_DIALOG_STATUS_NONE) {
        g_ime_active = 0;
    }
}

static void dl_progress_cb(const char *stage, int done_kb, int total_kb, int pct, void *user)
{
    (void)user;
    if (stage)
        snprintf(g_dl_stage, sizeof(g_dl_stage), "%s", stage);
    g_dl_done_kb = done_kb;
    g_dl_tot_kb = total_kb;
    g_dl_pct = pct;
}

static int dl_thread_entry(SceSize args, void *argp)
{
    (void)args;
    (void)argp;
    int ok = 0;
    if (g_dl_mode == 0)
        ok = nexus_whdload_download_all(dl_progress_cb, &g_dl_cancel, NULL);
    else if (g_dl_mode == 1)
        ok = nexus_whdload_download_sys(dl_progress_cb, &g_dl_cancel, NULL);
    else if (g_dl_mode == 2)
        ok = nexus_whdload_download_skick(dl_progress_cb, &g_dl_cancel, NULL);
    else
        ok = nexus_whdload_download_openkick(dl_progress_cb, &g_dl_cancel, NULL);
    g_dl_result = ok ? 1 : 0;
    g_dl_running = 0;
    return sceKernelExitDeleteThread(0);
}

static void start_whd_download(int mode)
{
    if (g_dl_running)
        return;
    g_dl_mode = mode;
    g_dl_cancel = 0;
    g_dl_pct = 0;
    g_dl_done_kb = 0;
    g_dl_tot_kb = 0;
    g_dl_result = -1;
    snprintf(g_dl_stage, sizeof(g_dl_stage), "%s", nexus_tr(STR_WHD_DOWNLOADING));
    g_dl_running = 1;
    g_dl_thr = sceKernelCreateThread("nexus_dl", dl_thread_entry, 0x10000100, 256 * 1024, 0, 0, NULL);
    if (g_dl_thr >= 0)
        sceKernelStartThread(g_dl_thr, 0, NULL);
    else
        g_dl_running = 0;
}

static int is_hdf_file_name(const char *name)
{
    if (!name || !name[0])
        return 0;
    size_t l = strlen(name);
    return l > 4 && (!strcasecmp(name + l - 4, ".hdf") || !strcasecmp(name + l - 4, ".vhd"));
}

static int is_manual_pack_file(const char *name)
{
    if (!name || !name[0])
        return 0;
    if (is_image_file_name(name))
        return 1;
    size_t l = strlen(name);
    return l > 4 && !strcasecmp(name + l - 4, ".zip");
}

static void load_browser_dir(const char *dir)
{
    snprintf(g_br_dir, sizeof(g_br_dir), "%s", dir);
    g_br_count = 0;
    g_modal_sel = 0;
    g_modal_scroll = 0;
    int start_sort = 0;
    if (strcmp(dir, "ux0:") != 0 && strcmp(dir, "ux0:/") != 0) {
        snprintf(g_br_items[g_br_count], 128, "..");
        g_br_is_dir[g_br_count] = 1;
        g_br_count++;
        start_sort = 1;
    }
    SceUID dfd = sceIoDopen(dir);
    if (dfd < 0)
        return;
    SceIoDirent ent;
    while (sceIoDread(dfd, &ent) > 0 && g_br_count < 256) {
        if (ent.d_name[0] == '.')
            continue;
        int is_dir = SCE_S_ISDIR(ent.d_stat.st_mode) ? 1 : 0;
        if (g_br_target == 3 && !is_dir && !is_font_file_name(ent.d_name))
            continue;
        if ((g_br_target == 4 || g_br_target == 5 || g_br_target == 6) && !is_dir && !is_image_file_name(ent.d_name))
            continue;
        if (g_br_target == 7 && !is_dir && !is_manual_pack_file(ent.d_name))
            continue;
        if (g_br_target >= 8 && g_br_target <= 11 && !is_dir && !is_hdf_file_name(ent.d_name))
            continue;
        snprintf(g_br_items[g_br_count], 128, "%s", ent.d_name);
        g_br_is_dir[g_br_count] = is_dir;
        g_br_count++;
    }
    sceIoDclose(dfd);
    for (int i = start_sort; i < g_br_count; i++) {
        for (int j = i + 1; j < g_br_count; j++) {
            int swap = 0;
            if (g_br_is_dir[i] != g_br_is_dir[j])
                swap = g_br_is_dir[j] > g_br_is_dir[i];
            else if (strcasecmp(g_br_items[i], g_br_items[j]) > 0)
                swap = 1;
            if (swap) {
                char tmp[128];
                memcpy(tmp, g_br_items[i], 128);
                memcpy(g_br_items[i], g_br_items[j], 128);
                memcpy(g_br_items[j], tmp, 128);
                int td = g_br_is_dir[i];
                g_br_is_dir[i] = g_br_is_dir[j];
                g_br_is_dir[j] = td;
            }
        }
    }
}

static void open_custom_cats_modal(int game_idx)
{
    g_cc_game_idx = game_idx;
    nexus_custom_cats_load();
    g_modal = MODAL_CUSTOM_CATS;
    g_modal_sel = 0;
    g_modal_scroll = 0;
}

static void open_hw_modal(int game_idx)
{
    g_edit_game_idx = game_idx;
    if (game_idx >= 0 && game_idx < g_nexus_game_count) {
        NexusGameEntry *g = &g_nexus_games[game_idx];
        if (!nexus_load_game_profile(g->clean_key, &g_edit_hw)) {
            nexus_hw_apply_preset(&g_edit_hw, g->preset_hint);
            g_edit_hw.sound_stereo = g_nexus_settings.global_hw.sound_stereo;
            g_edit_hw.sound_filter = g_nexus_settings.global_hw.sound_filter;
            g_edit_hw.sound_interp = g_nexus_settings.global_hw.sound_interp;
            g_edit_hw.floppy_speed = g_nexus_settings.global_hw.floppy_speed;
            g_edit_hw.df1_enable = g_nexus_settings.global_hw.df1_enable;
            g_edit_hw.floppy_drives = g_nexus_settings.global_hw.floppy_drives >= 1 ? g_nexus_settings.global_hw.floppy_drives : (g_edit_hw.df1_enable ? 2 : 1);
            if ((g->format == NEXUS_FMT_ADF || g->format == NEXUS_FMT_IPF || g->format == NEXUS_FMT_DMS) && g->disk_count > g_edit_hw.floppy_drives) {
                int ad = g->disk_count > 4 ? 4 : g->disk_count;
                if (ad > g_edit_hw.floppy_drives)
                    g_edit_hw.floppy_drives = ad;
                g_edit_hw.df1_enable = (g_edit_hw.floppy_drives >= 2) ? 1 : 0;
            }
            g_edit_hw.line_doubling = g_nexus_settings.global_hw.line_doubling;
            g_edit_hw.fast_copper = g_nexus_settings.global_hw.fast_copper;
            for (int i = 0; i < 4; i++)
                snprintf(g_edit_hw.hdf_slots[i], sizeof(g_edit_hw.hdf_slots[i]), "%s", g_nexus_settings.global_hw.hdf_slots[i]);
            if ((g->format == NEXUS_FMT_WHDLOAD || g->format == NEXUS_FMT_LHA || g->format == NEXUS_FMT_HDF) && g_nexus_settings.global_hw.jit_enable) {
                g_edit_hw.jit_enable = g_nexus_settings.global_hw.jit_enable;
                g_edit_hw.cpu_model = g_nexus_settings.global_hw.cpu_model >= 68020 ? g_nexus_settings.global_hw.cpu_model : 68030;
                g_edit_hw.fpu_model = g_nexus_settings.global_hw.fpu_model;
                g_edit_hw.jit_cache_kb = g_nexus_settings.global_hw.jit_cache_kb > 0 ? g_nexus_settings.global_hw.jit_cache_kb : 8192;
                g_edit_hw.z3_mb = g_nexus_settings.global_hw.z3_mb;
                g_edit_hw.rtg_mb = g_nexus_settings.global_hw.rtg_mb;
                g_edit_hw.bsdsocket = g_nexus_settings.global_hw.bsdsocket;
            }
        }
        if (g_edit_hw.z3_mb == 8)
            g_edit_hw.z3_mb = 16;
        if (g_edit_hw.jit_cache_kb <= 0)
            g_edit_hw.jit_cache_kb = 8192;
        if (g_edit_hw.floppy_drives < 1 || g_edit_hw.floppy_drives > 4)
            g_edit_hw.floppy_drives = g_edit_hw.df1_enable ? 2 : 1;
        g_edit_hw.df1_enable = (g_edit_hw.floppy_drives >= 2) ? 1 : 0;
        if (g_edit_hw.jit_enable && g_edit_hw.cpu_model < 68020)
            g_edit_hw.cpu_model = 68020;
    } else {
        g_edit_hw = g_nexus_settings.global_hw;
        if (g_edit_hw.z3_mb == 8)
            g_edit_hw.z3_mb = 16;
        if (g_edit_hw.jit_cache_kb <= 0)
            g_edit_hw.jit_cache_kb = 8192;
        if (g_edit_hw.floppy_drives < 1 || g_edit_hw.floppy_drives > 4)
            g_edit_hw.floppy_drives = g_edit_hw.df1_enable ? 2 : 1;
    }
    g_modal = MODAL_HARDWARE;
    g_modal_sel = 0;
    g_modal_scroll = 0;
}

static int cycle_int(int cur, const int *vals, int count, int dir)
{
    int idx = 0;
    for (int i = 0; i < count; i++) {
        if (vals[i] == cur) {
            idx = i;
            break;
        }
    }
    idx = (idx + dir + count) % count;
    return vals[idx];
}

static void adjust_hw_row(int row, int dir)
{
    static const int cpus[] = { 68000, 68010, 68020, 68030, 68040 };
    static const int fpus[] = { 0, 68881, 68882, 68040 };
    static const int jcaches[] = { 1024, 2048, 4096, 8192, 16384 };
    static const int chips[] = { 512, 1024, 2048, 4096, 8192 };
    static const int bogos[] = { 0, 512, 1024, 1536 };
    static const int fasts[] = { 0, 1, 2, 4, 8 };
    static const int z3s[] = { 0, 16, 32, 64 };
    static const int rtgs[] = { 0, 4, 8, 16 };
    static const int fspds[] = { 100, 200, 400, 800 };

    switch (row) {
    case 0:
        g_edit_hw.preset = (g_edit_hw.preset + dir + NEXUS_PRESET_COUNT) % NEXUS_PRESET_COUNT;
        nexus_hw_apply_preset(&g_edit_hw, g_edit_hw.preset);
        break;
    case 1:
        g_edit_hw.cpu_model = cycle_int(g_edit_hw.cpu_model, cpus, 5, dir);
        if (g_edit_hw.cpu_model < 68020)
            g_edit_hw.jit_enable = 0;
        break;
    case 2: g_edit_hw.fpu_model = cycle_int(g_edit_hw.fpu_model, fpus, 4, dir); break;
    case 3:
        g_edit_hw.jit_enable = !g_edit_hw.jit_enable;
        if (g_edit_hw.jit_enable && g_edit_hw.cpu_model < 68020)
            g_edit_hw.cpu_model = 68020;
        break;
    case 4: g_edit_hw.jit_cache_kb = cycle_int(g_edit_hw.jit_cache_kb, jcaches, 5, dir); break;
    case 5: g_edit_hw.chipset = (g_edit_hw.chipset + dir + 3) % 3; break;
    case 6: g_edit_hw.ntsc = !g_edit_hw.ntsc; break;
    case 7: g_edit_hw.chip_kb = cycle_int(g_edit_hw.chip_kb, chips, 5, dir); break;
    case 8: g_edit_hw.bogo_kb = cycle_int(g_edit_hw.bogo_kb, bogos, 4, dir); break;
    case 9: g_edit_hw.fast_mb = cycle_int(g_edit_hw.fast_mb, fasts, 5, dir); break;
    case 10: g_edit_hw.z3_mb = cycle_int(g_edit_hw.z3_mb, z3s, 4, dir); break;
    case 11: g_edit_hw.rtg_mb = cycle_int(g_edit_hw.rtg_mb, rtgs, 4, dir); break;
    case 12: g_edit_hw.fast_copper = !g_edit_hw.fast_copper; break;
    case 13: g_edit_hw.immediate_blits = !g_edit_hw.immediate_blits; break;
    case 14: g_edit_hw.line_doubling = !g_edit_hw.line_doubling; break;
    case 15: g_edit_hw.bsdsocket = !g_edit_hw.bsdsocket; break;
    case 16: g_edit_hw.sound_stereo = !g_edit_hw.sound_stereo; break;
    case 17: g_edit_hw.sound_filter = (g_edit_hw.sound_filter + dir + 3) % 3; break;
    case 18: g_edit_hw.sound_interp = (g_edit_hw.sound_interp + dir + 4) % 4; break;
    case 19: g_edit_hw.floppy_speed = cycle_int(g_edit_hw.floppy_speed, fspds, 4, dir); break;
    case 20:
        g_edit_hw.floppy_drives = ((g_edit_hw.floppy_drives - 1 + (dir == 0 ? 1 : dir) + 4) % 4) + 1;
        g_edit_hw.df1_enable = (g_edit_hw.floppy_drives >= 2) ? 1 : 0;
        break;
    case 21: {
        int f1 = g_edit_hw.map_fire1 >= 0 ? g_edit_hw.map_fire1 : g_nexus_settings.map_fire1;
        int f2 = g_edit_hw.map_fire2 >= 0 ? g_edit_hw.map_fire2 : g_nexus_settings.map_fire2;
        int uj = g_edit_hw.map_up_jump >= 0 ? g_edit_hw.map_up_jump : g_nexus_settings.map_up_jump;
        int sp = g_edit_hw.map_space >= 0 ? g_edit_hw.map_space : g_nexus_settings.map_space;
        if (g_edit_hw.map_fire1 < 0 && g_edit_hw.map_up_jump < 0 && g_edit_hw.map_fire2 < 0) {
            nexus_apply_ctrl_preset_keys(&g_edit_hw.map_fire1, &g_edit_hw.map_fire2, &g_edit_hw.map_up_jump, &g_edit_hw.map_space, g_edit_hw.map_keys, 0);
        } else {
            int cur = nexus_detect_ctrl_preset(f1, f2, uj, sp);
            int nxt = (cur + (dir == 0 ? 1 : dir) + 5) % 5;
            if (nxt == 4) {
                g_edit_hw.map_fire1 = NEXUS_BTN_INHERIT;
                g_edit_hw.map_fire2 = NEXUS_BTN_INHERIT;
                g_edit_hw.map_up_jump = NEXUS_BTN_INHERIT;
                g_edit_hw.map_space = NEXUS_BTN_INHERIT;
                for (int i = 0; i < NEXUS_KEYMAP_BUTTONS; i++)
                    g_edit_hw.map_keys[i] = NEXUS_BTN_INHERIT;
            } else {
                nexus_apply_ctrl_preset_keys(&g_edit_hw.map_fire1, &g_edit_hw.map_fire2, &g_edit_hw.map_up_jump, &g_edit_hw.map_space, g_edit_hw.map_keys, nxt);
            }
        }
        break;
    }
    case 22: {
        int v = g_edit_hw.map_up_jump + 1;
        v = (v + dir + NEXUS_BTN_COUNT + 1) % (NEXUS_BTN_COUNT + 1);
        g_edit_hw.map_up_jump = v - 1;
        break;
    }
    case 23: {
        int v = g_edit_hw.map_fire1 + 1;
        v = (v + dir + NEXUS_BTN_COUNT + 1) % (NEXUS_BTN_COUNT + 1);
        g_edit_hw.map_fire1 = v - 1;
        break;
    }
    case 24: {
        int v = g_edit_hw.map_fire2 + 1;
        v = (v + dir + NEXUS_BTN_COUNT + 1) % (NEXUS_BTN_COUNT + 1);
        g_edit_hw.map_fire2 = v - 1;
        break;
    }
    case 25: {
        int v = g_edit_hw.map_space + 1;
        v = (v + dir + NEXUS_BTN_COUNT + 1) % (NEXUS_BTN_COUNT + 1);
        g_edit_hw.map_space = v - 1;
        break;
    }
    case 26:
    case 27:
    case 28:
    case 29:
    case 30:
    case 31: {
        int b = row - 26;
        int v = g_edit_hw.map_keys[b] + 1;
        v = (v + (dir == 0 ? 1 : dir) + NEXUS_KEY_COUNT + 1) % (NEXUS_KEY_COUNT + 1);
        g_edit_hw.map_keys[b] = v - 1;
        break;
    }
    case 32:
    case 33:
    case 34:
    case 35: {
        int hs = row - 32;
        int is_primary_hdf = (hs == 0 && g_edit_game_idx >= 0 && g_edit_game_idx < g_nexus_game_count && g_nexus_games[g_edit_game_idx].format == NEXUS_FMT_HDF);
        if (is_primary_hdf)
            break;
        if (dir == 0) {
            g_br_target = 8 + hs;
            load_browser_dir(nexus_dir_exists(NEXUS_GAMES_DIR "/hdf") ? NEXUS_GAMES_DIR "/hdf" : "ux0:data");
            g_modal = MODAL_BROWSER;
        } else {
            g_edit_hw.hdf_slots[hs][0] = '\0';
        }
        break;
    }
    case 36:
        if (dir == 0) {
            g_br_target = 0;
            load_browser_dir(NEXUS_KICK_DIR);
            g_modal = MODAL_BROWSER;
        } else {
            g_edit_hw.kick_override[0] = '\0';
        }
        break;
    case 37:
        if (g_edit_game_idx >= 0) {
            nexus_save_game_profile(g_nexus_games[g_edit_game_idx].clean_key, &g_edit_hw);
            nexus_ui_toast(nexus_tr(STR_SAVE), 1800);
        }
        g_modal = MODAL_NONE;
        break;
    case 38:
        g_nexus_settings.global_hw = g_edit_hw;
        nexus_settings_save();
        nexus_ui_toast(nexus_tr(STR_SAVE), 1800);
        g_modal = MODAL_NONE;
        break;
    case 39:
        if (g_edit_game_idx >= 0) {
            nexus_delete_game_profile(g_nexus_games[g_edit_game_idx].clean_key);
            nexus_ui_toast(nexus_tr(STR_RESET), 1800);
        }
        g_modal = MODAL_NONE;
        break;
    case 40:
        open_custom_cats_modal(g_edit_game_idx);
        break;
    case 41:
        if (g_edit_game_idx >= 0 && nexus_bubble_supported(&g_nexus_games[g_edit_game_idx])) {
            open_bubble_modal(g_edit_game_idx);
        }
        break;
    default: break;
    }
}

static const char *ctrl_preset_label(int preset_id)
{
    switch (preset_id) {
    case 0: return "Standard (X=Fire []=Up)";
    case 1: return "Platformer (X=Up []=Fire)";
    case 2: return "Alt (X=Fire Tr=Up)";
    case 3: return "Pinball (L/R Alt+Tilt)";
    default: return "Custom";
    }
}

static const char *btn_name(int b)
{
    switch (b) {
    case NEXUS_BTN_INHERIT: return "Global";
    case NEXUS_BTN_CROSS: return "Cross (X)";
    case NEXUS_BTN_CIRCLE: return "Circle (O)";
    case NEXUS_BTN_SQUARE: return "Square";
    case NEXUS_BTN_TRIANGLE: return "Triangle";
    case NEXUS_BTN_L: return "Trigger L";
    case NEXUS_BTN_R: return "Trigger R";
    default: return "OFF";
    }
}

static const char *key_name(int k)
{
    static const char *const names[NEXUS_KEY_COUNT] = {
        "OFF", "Space", "Return", "Esc", "Tab", "Backspace", "Delete",
        "Up", "Down", "Left", "Right",
        "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10",
        "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M",
        "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z",
        "L Alt", "R Alt", "L Shift", "R Shift", "Ctrl", "L Amiga", "R Amiga", "Help",
        "0", "1", "2", "3", "4", "5", "6", "7", "8", "9"
    };
    if (k < 0)
        return "Global";
    if (k >= NEXUS_KEY_COUNT)
        return "OFF";
    return names[k];
}

static const char *autofire_mode_label(int mode)
{
    switch (mode) {
    case 1: return "Fire 1";
    case 2: return "Fire 2";
    case 3: return "Fire 1 + Fire 2";
    default: return nexus_tr(STR_OFF);
    }
}

static const char *autofire_spd_label(int spd)
{
    switch (spd) {
    case 0: return "6 Hz (Slow)";
    case 2: return "20 Hz (Fast)";
    default: return "12 Hz (Normal)";
    }
}

static const char *mouse_sens_label(int sens)
{
    switch (sens) {
    case 0: return "0.5x";
    case 2: return "1.5x";
    case 3: return "2.2x";
    default: return "1.0x";
    }
}

static const char *p2_mode_label(int mode)
{
    switch (mode) {
    case 1: return nexus_tr(STR_P2_RSTICK);
    case 2: return nexus_tr(STR_P2_PSTV);
    default: return nexus_tr(STR_P2_OFF);
    }
}

static void disk_create_exec(void)
{
    char outp[NEXUS_MAX_PATH];
    int ok = 0;
    if (g_dc_type == 0)
        ok = nexus_create_blank_adf(g_dc_name, outp, sizeof(outp));
    else
        ok = nexus_create_blank_hdf(g_dc_name, g_dc_sizes_mb[g_dc_size_idx % 4], outp, sizeof(outp));
    if (ok) {
        nexus_scan_library();
        g_category = NEXUS_CAT_ALL;
        g_az_filter = 0;
        g_az_cursor = 0;
        g_search[0] = '\0';
        rebuild_filter();
        for (int i = 0; i < g_filtered_count; i++) {
            if (!strcasecmp(g_nexus_games[g_filtered[i]].primary_path, outp)) {
                g_sel = i;
                int lvis = ui_list_vis_rows();
                g_scroll = (g_sel >= lvis) ? (g_sel - lvis + 1) : 0;
                break;
            }
        }
        const char *sl = strrchr(outp, '/');
        char msg[160];
        snprintf(msg, sizeof(msg), "%s (%s)", nexus_tr(STR_DISK_CREATED), sl ? sl + 1 : outp);
        nexus_ui_toast(msg, 2400);
        g_modal = MODAL_NONE;
    } else {
        nexus_ui_toast(nexus_tr(STR_DISK_FAIL), 2200);
    }
}

static int try_launch_selected(int *out_game_idx)
{
    if (g_filtered_count <= 0)
        return NEXUS_ACT_NONE;
    int gi = g_filtered[g_sel];
    if ((g_nexus_games[gi].format == NEXUS_FMT_WHDLOAD || g_nexus_games[gi].format == NEXUS_FMT_LHA) && !nexus_whdload_has_sys()) {
        g_modal = MODAL_WHDLOAD;
        g_modal_sel = 0;
        nexus_ui_toast(nexus_tr(STR_WHDLOAD_MISSING), 2600);
        return NEXUS_ACT_NONE;
    }
    if (out_game_idx)
        *out_game_idx = gi;
    return NEXUS_ACT_LAUNCH_GAME;
}

static const char *sort_mode_label(int s)
{
    switch (s) {
    case 1: return nexus_tr(STR_SORT_FMT);
    case 2: return nexus_tr(STR_SORT_PLAYED);
    case 3: return nexus_tr(STR_SORT_RECENT);
    default: return nexus_tr(STR_SORT_AZ);
    }
}

static int adjust_opt_row(int row, int dir)
{
    switch (row) {
    case 0:
        g_nexus_settings.language = (g_nexus_settings.language + dir + NEXUS_LANG_COUNT) % NEXUS_LANG_COUNT;
        nexus_lang_set(g_nexus_settings.language);
        break;
    case 1:
        g_nexus_settings.theme = (g_nexus_settings.theme + dir + NEXUS_THEME_COUNT) % NEXUS_THEME_COUNT;
        break;
    case 2:
        g_nexus_settings.font_id = (g_nexus_settings.font_id + dir + NEXUS_FONT_COUNT) % NEXUS_FONT_COUNT;
        nexus_ui_apply_font_settings();
        if (g_nexus_settings.font_id == NEXUS_FONT_CUSTOM && !g_ttf)
            nexus_ui_toast(nexus_tr(STR_OPT_CUSTOM_FONT), 1800);
        break;
    case 3:
        g_nexus_settings.font_size = (g_nexus_settings.font_size + dir + NEXUS_FSIZE_COUNT) % NEXUS_FSIZE_COUNT;
        if (g_sel < g_scroll) g_scroll = g_sel;
        if (g_sel >= g_scroll + ui_list_vis_rows()) g_scroll = g_sel - ui_list_vis_rows() + 1;
        if (g_scroll < 0) g_scroll = 0;
        if (g_modal_sel < g_modal_scroll) g_modal_scroll = g_modal_sel;
        if (g_modal_sel >= g_modal_scroll + ui_modal_vis_rows()) g_modal_scroll = g_modal_sel - (ui_modal_vis_rows() - 1);
        if (g_modal_scroll < 0) g_modal_scroll = 0;
        break;
    case 4:
        if (dir == 0) {
            g_br_target = 3;
            load_browser_dir(nexus_dir_exists(NEXUS_FONTS_DIR) ? NEXUS_FONTS_DIR : "ux0:data");
            g_modal = MODAL_BROWSER;
        }
        break;
    case 5:
        g_nexus_settings.lib_sort = (g_nexus_settings.lib_sort + (dir == 0 ? 1 : dir) + 4) % 4;
        g_sel = 0;
        g_scroll = 0;
        rebuild_filter();
        break;
    case 6:
        g_nexus_settings.picture_mode = (g_nexus_settings.picture_mode + dir + NEXUS_PIC_COUNT) % NEXUS_PIC_COUNT;
        break;
    case 7:
        g_nexus_settings.filter_mode = (g_nexus_settings.filter_mode + dir + NEXUS_FILTER_COUNT) % NEXUS_FILTER_COUNT;
        break;
    case 8:
        g_nexus_settings.scanlines = (g_nexus_settings.scanlines + dir + NEXUS_SCAN_COUNT) % NEXUS_SCAN_COUNT;
        break;
    case 9: g_nexus_settings.show_leds = !g_nexus_settings.show_leds; break;
    case 10: g_nexus_settings.show_fps = !g_nexus_settings.show_fps; break;
    case 11: g_nexus_settings.floppy_sound = !g_nexus_settings.floppy_sound; break;
    case 12:
        g_nexus_settings.master_vol = (g_nexus_settings.master_vol + (dir < 0 ? -10 : 10) + 110) % 110;
        break;
    case 13:
        g_nexus_settings.floppy_vol = (g_nexus_settings.floppy_vol + (dir < 0 ? -10 : 10) + 110) % 110;
        break;
    case 14: g_nexus_settings.turbo_default = !g_nexus_settings.turbo_default; break;
    case 15: g_nexus_settings.touch_mouse = !g_nexus_settings.touch_mouse; break;
    case 16: g_nexus_settings.rear_touch = !g_nexus_settings.rear_touch; break;
    case 17:
        g_nexus_settings.mouse_sens = (g_nexus_settings.mouse_sens + dir + 4) % 4;
        break;
    case 18: g_nexus_settings.joy_swap = !g_nexus_settings.joy_swap; break;
    case 19:
        g_nexus_settings.p2_mode = (g_nexus_settings.p2_mode + dir + 3) % 3;
        break;
    case 20:
        g_nexus_settings.autofire_mode = (g_nexus_settings.autofire_mode + dir + 4) % 4;
        break;
    case 21:
        g_nexus_settings.autofire_speed = (g_nexus_settings.autofire_speed + dir + 3) % 3;
        break;
    case 22: g_nexus_settings.vkbd_theme = (g_nexus_settings.vkbd_theme + dir + NEXUS_VKBD_THEME_COUNT) % NEXUS_VKBD_THEME_COUNT; break;
    case 23: g_nexus_settings.vkbd_lang = (g_nexus_settings.vkbd_lang + dir + NEXUS_LANG_COUNT) % NEXUS_LANG_COUNT; break;
    case 24:
        g_nexus_settings.vkbd_mod_hold = !g_nexus_settings.vkbd_mod_hold;
        nexus_vkbd_set_mod_hold(g_nexus_settings.vkbd_mod_hold);
        break;
    case 25: {
        int cur = nexus_detect_ctrl_preset(g_nexus_settings.map_fire1, g_nexus_settings.map_fire2, g_nexus_settings.map_up_jump, g_nexus_settings.map_space);
        int nxt = (cur + (dir == 0 ? 1 : dir) + 4) % 4;
        nexus_apply_ctrl_preset_keys(&g_nexus_settings.map_fire1, &g_nexus_settings.map_fire2, &g_nexus_settings.map_up_jump, &g_nexus_settings.map_space, g_nexus_settings.map_keys, nxt);
        break;
    }
    case 26: g_nexus_settings.map_fire1 = (g_nexus_settings.map_fire1 + dir + NEXUS_BTN_COUNT) % NEXUS_BTN_COUNT; break;
    case 27: g_nexus_settings.map_fire2 = (g_nexus_settings.map_fire2 + dir + NEXUS_BTN_COUNT) % NEXUS_BTN_COUNT; break;
    case 28: g_nexus_settings.map_up_jump = (g_nexus_settings.map_up_jump + dir + NEXUS_BTN_COUNT) % NEXUS_BTN_COUNT; break;
    case 29: g_nexus_settings.map_space = (g_nexus_settings.map_space + dir + NEXUS_BTN_COUNT) % NEXUS_BTN_COUNT; break;
    case 30: g_nexus_settings.map_mouse_l = (g_nexus_settings.map_mouse_l + dir + NEXUS_BTN_COUNT) % NEXUS_BTN_COUNT; break;
    case 31: g_nexus_settings.map_mouse_r = (g_nexus_settings.map_mouse_r + dir + NEXUS_BTN_COUNT) % NEXUS_BTN_COUNT; break;
    case 32:
    case 33:
    case 34:
    case 35:
    case 36:
    case 37: {
        int b = row - 32;
        g_nexus_settings.map_keys[b] = (g_nexus_settings.map_keys[b] + (dir == 0 ? 1 : dir) + NEXUS_KEY_COUNT) % NEXUS_KEY_COUNT;
        break;
    }
    case 38:
        if (dir == 0) {
            g_dc_type = 0;
            g_dc_size_idx = 1;
            g_dc_custom_name = 0;
            snprintf(g_dc_name, sizeof(g_dc_name), "SaveDisk");
            g_modal = MODAL_DISK_CREATE;
            g_modal_sel = 0;
            g_modal_scroll = 0;
        }
        break;
    case 39:
        if (dir == 0)
            open_custom_cats_modal(g_filtered_count > 0 ? g_filtered[g_sel] : -1);
        break;
    case 40:
        if (dir == 0) {
            if (g_nexus_kick_count == 0)
                nexus_scan_kickstarts();
            g_modal = MODAL_KICKS;
            g_modal_sel = 0;
            g_modal_scroll = 0;
        }
        break;
    case 41:
        if (dir == 0) {
            g_br_target = 1;
            load_browser_dir("ux0:data");
            g_modal = MODAL_BROWSER;
        }
        break;
    case 42:
        if (dir == 0) {
            g_br_target = 2;
            load_browser_dir("ux0:data");
            g_modal = MODAL_BROWSER;
        }
        break;
    case 43:
        nexus_scan_library();
        rebuild_filter();
        nexus_ui_toast(nexus_tr(STR_READY), 1500);
        g_modal = MODAL_NONE;
        break;
    case 44:
        g_nexus_settings.autosave_exit = !g_nexus_settings.autosave_exit;
        break;
    case 45:
        nexus_settings_save();
        return NEXUS_ACT_QUIT_LIVEAREA;
    default: break;
    }
    nexus_settings_save();
    return NEXUS_ACT_NONE;
}

void nexus_ui_set_font(void *pgf_font)
{
    g_pgf = (vita2d_pgf *)pgf_font;
    nexus_ui_apply_font_settings();
}

void nexus_ui_init(void *pgf_font)
{
    g_pgf = (vita2d_pgf *)pgf_font;
    nexus_ui_apply_font_settings();
    g_category = NEXUS_CAT_ALL;
    g_modal = MODAL_NONE;
    g_sel = 0;
    g_scroll = 0;
    g_az_filter = 0;
    g_az_cursor = 0;
    g_focus_zone = 0;
    g_tab_cursor = 0;
    g_search[0] = '\0';
    for (int i = 0; i < 2; i++) {
        if (!g_about_boing_tex[i]) {
            g_about_boing_tex[i] = vita2d_create_empty_texture_format(140, 140, SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ABGR);
        }
    }
    rebuild_filter();
    sync_selected_cover();
}

void nexus_ui_shutdown(void)
{
    if (g_dl_running) {
        g_dl_cancel = 1;
        if (g_dl_thr >= 0) {
            sceKernelWaitThreadEnd(g_dl_thr, NULL, NULL);
            sceKernelDeleteThread(g_dl_thr);
            g_dl_thr = -1;
        }
        g_dl_running = 0;
    }
    if (g_bbl_thr >= 0) {
        sceKernelWaitThreadEnd(g_bbl_thr, NULL, NULL);
        sceKernelDeleteThread(g_bbl_thr);
        g_bbl_thr = -1;
    }
    __atomic_store_n(&g_bbl_running, 0, __ATOMIC_RELEASE);
    free_cover();
    free_bubble_preview();
    pause_free_slot_tex();
    vita2d_wait_rendering_done();
    if (g_ttf) {
        vita2d_free_font(g_ttf);
        g_ttf = NULL;
    }
    g_loaded_font_id = -1;
    g_loaded_font_path[0] = '\0';
    for (int i = 0; i < 2; i++) {
        if (g_about_boing_tex[i]) {
            vita2d_free_texture(g_about_boing_tex[i]);
            g_about_boing_tex[i] = NULL;
        }
    }
}

void nexus_ui_reset_state(void)
{
    g_kp_active = 0;
    g_modal = MODAL_NONE;
    rebuild_filter();
    sync_selected_cover();
}

typedef struct {
    int key_id;
    uint8_t weight;
    const char *lbl;
} NexusKpCell;

static const NexusKpCell g_kp_r0[13] = {
    { NEXUS_KEY_ESCAPE, 10, "ESC" }, { NEXUS_KEY_F1, 10, "F1" }, { NEXUS_KEY_F2, 10, "F2" },
    { NEXUS_KEY_F3, 10, "F3" }, { NEXUS_KEY_F4, 10, "F4" }, { NEXUS_KEY_F5, 10, "F5" },
    { NEXUS_KEY_F6, 10, "F6" }, { NEXUS_KEY_F7, 10, "F7" }, { NEXUS_KEY_F8, 10, "F8" },
    { NEXUS_KEY_F9, 10, "F9" }, { NEXUS_KEY_F10, 10, "F10" }, { NEXUS_KEY_HELP, 12, "HELP" },
    { NEXUS_KEY_DELETE, 12, "DEL" }
};
static const NexusKpCell g_kp_r1[12] = {
    { NEXUS_KEY_1, 10, "1" }, { NEXUS_KEY_2, 10, "2" }, { NEXUS_KEY_3, 10, "3" },
    { NEXUS_KEY_4, 10, "4" }, { NEXUS_KEY_5, 10, "5" }, { NEXUS_KEY_6, 10, "6" },
    { NEXUS_KEY_7, 10, "7" }, { NEXUS_KEY_8, 10, "8" }, { NEXUS_KEY_9, 10, "9" },
    { NEXUS_KEY_0, 10, "0" }, { NEXUS_KEY_BACKSPACE, 18, "BACK" }, { NEXUS_KEY_UP, 14, "UP" }
};
static const NexusKpCell g_kp_r2[12] = {
    { NEXUS_KEY_TAB, 14, "TAB" }, { NEXUS_KEY_Q, 10, "Q" }, { NEXUS_KEY_W, 10, "W" },
    { NEXUS_KEY_E, 10, "E" }, { NEXUS_KEY_R, 10, "R" }, { NEXUS_KEY_T, 10, "T" },
    { NEXUS_KEY_Y, 10, "Y" }, { NEXUS_KEY_U, 10, "U" }, { NEXUS_KEY_I, 10, "I" },
    { NEXUS_KEY_O, 10, "O" }, { NEXUS_KEY_P, 10, "P" }, { NEXUS_KEY_LEFT, 14, "LEFT" }
};
static const NexusKpCell g_kp_r3[12] = {
    { NEXUS_KEY_CTRL, 16, "CTRL" }, { NEXUS_KEY_A, 10, "A" }, { NEXUS_KEY_S, 10, "S" },
    { NEXUS_KEY_D, 10, "D" }, { NEXUS_KEY_F, 10, "F" }, { NEXUS_KEY_G, 10, "G" },
    { NEXUS_KEY_H, 10, "H" }, { NEXUS_KEY_J, 10, "J" }, { NEXUS_KEY_K, 10, "K" },
    { NEXUS_KEY_L, 10, "L" }, { NEXUS_KEY_RETURN, 18, "RET" }, { NEXUS_KEY_DOWN, 14, "DOWN" }
};
static const NexusKpCell g_kp_r4[11] = {
    { NEXUS_KEY_LSH, 18, "L SHF" }, { NEXUS_KEY_Z, 10, "Z" }, { NEXUS_KEY_X, 10, "X" },
    { NEXUS_KEY_C, 10, "C" }, { NEXUS_KEY_V, 10, "V" }, { NEXUS_KEY_B, 10, "B" },
    { NEXUS_KEY_N, 10, "N" }, { NEXUS_KEY_M, 10, "M" }, { NEXUS_KEY_RSH, 16, "R SHF" },
    { NEXUS_KEY_RIGHT, 14, "RIGHT" }, { NEXUS_KEY_NONE, 14, "OFF" }
};
static const NexusKpCell g_kp_r5[6] = {
    { NEXUS_KEY_LAMI, 16, "L AMI" }, { NEXUS_KEY_LALT, 16, "L ALT" },
    { NEXUS_KEY_SPACE, 44, "SPACE" }, { NEXUS_KEY_RALT, 16, "R ALT" },
    { NEXUS_KEY_RAMI, 16, "R AMI" }, { NEXUS_BTN_INHERIT, 20, "GLOBAL" }
};

static const NexusKpCell *kp_row_cells(int r, int mode, int *out_cnt)
{
    static const NexusKpCell *const rows[6] = { g_kp_r0, g_kp_r1, g_kp_r2, g_kp_r3, g_kp_r4, g_kp_r5 };
    static const int cnts[6] = { 13, 12, 12, 12, 11, 6 };
    if (r < 0) r = 0;
    if (r > 5) r = 5;
    int c = cnts[r];
    if (r == 5 && mode == 0)
        c = 5;
    if (out_cnt)
        *out_cnt = c;
    return rows[r];
}

static void kp_cell_rect(int r, int c, int mode, float *ox, float *oy, float *ow, float *oh)
{
    int cnt = 0;
    const NexusKpCell *cells = kp_row_cells(r, mode, &cnt);
    if (c < 0) c = 0;
    if (c >= cnt) c = cnt - 1;
    int tw = 0;
    for (int i = 0; i < cnt; i++)
        tw += (int)cells[i].weight;
    const float x0 = 50.0f;
    const float avail_w = 860.0f;
    const float gap = 5.0f;
    float usable_w = avail_w - (float)(cnt - 1) * gap;
    float cur_x = x0;
    for (int i = 0; i < c; i++) {
        float w = usable_w * (float)cells[i].weight / (float)tw;
        cur_x += w + gap;
    }
    float cw = usable_w * (float)cells[c].weight / (float)tw;
    if (c == cnt - 1)
        cw = (x0 + avail_w) - cur_x;
    *ox = cur_x;
    *oy = 122.0f + (float)r * 56.0f;
    *ow = cw;
    *oh = 50.0f;
}

static int kp_ps_btn_for_map(int b)
{
    switch (b) {
    case NEXUS_BTN_CROSS: return NEXUS_PS_CROSS;
    case NEXUS_BTN_CIRCLE: return NEXUS_PS_CIRCLE;
    case NEXUS_BTN_SQUARE: return NEXUS_PS_SQUARE;
    case NEXUS_BTN_TRIANGLE: return NEXUS_PS_TRIANGLE;
    case NEXUS_BTN_L: return NEXUS_PS_L;
    case NEXUS_BTN_R: return NEXUS_PS_R;
    default: return NEXUS_PS_CROSS;
    }
}

static int kp_get_val(int mode, int btn_idx)
{
    if (btn_idx < 0 || btn_idx >= NEXUS_KEYMAP_BUTTONS)
        return NEXUS_KEY_NONE;
    if (mode == 1)
        return g_edit_hw.map_keys[btn_idx];
    if (mode == 2)
        return g_nexus_launch.hw.map_keys[btn_idx];
    return g_nexus_settings.map_keys[btn_idx];
}

static void kp_apply_val(int key_val)
{
    if (g_kp_btn < 0 || g_kp_btn >= NEXUS_KEYMAP_BUTTONS)
        return;
    char msg[96];
    snprintf(msg, sizeof(msg), "%s: %s", btn_name(g_kp_btn), key_name(key_val));
    if (g_kp_mode == 1) {
        g_edit_hw.map_keys[g_kp_btn] = key_val;
        nexus_ui_toast(msg, 1500);
    } else if (g_kp_mode == 2) {
        g_nexus_launch.hw.map_keys[g_kp_btn] = key_val;
        if (g_nexus_launch.game.clean_key[0])
            nexus_save_game_profile(g_nexus_launch.game.clean_key, &g_nexus_launch.hw);
        snprintf(g_pause_status, sizeof(g_pause_status), "%s", msg);
    } else {
        g_nexus_settings.map_keys[g_kp_btn] = key_val;
        nexus_settings_save();
        nexus_ui_toast(msg, 1500);
    }
}

static void open_key_picker(int mode, int btn_idx)
{
    g_kp_mode = mode;
    g_kp_btn = (btn_idx >= 0 && btn_idx < NEXUS_KEYMAP_BUTTONS) ? btn_idx : 0;
    g_kp_row = 5;
    g_kp_col = 1;
    int cur = kp_get_val(g_kp_mode, g_kp_btn);
    for (int r = 0; r < 6; r++) {
        int cnt = 0;
        const NexusKpCell *cells = kp_row_cells(r, g_kp_mode, &cnt);
        for (int c = 0; c < cnt; c++) {
            if (cells[c].key_id == cur) {
                g_kp_row = r;
                g_kp_col = c;
                g_kp_active = 1;
                return;
            }
        }
    }
    g_kp_active = 1;
}

static void update_key_picker(uint32_t newly_pressed, int touch_click, int tx, int ty)
{
    int cur_cnt = 0;
    kp_row_cells(g_kp_row, g_kp_mode, &cur_cnt);
    if (g_kp_col >= cur_cnt)
        g_kp_col = cur_cnt - 1;

    if (newly_pressed & (SCE_CTRL_UP | SCE_CTRL_DOWN)) {
        float ox, oy, ow, oh;
        kp_cell_rect(g_kp_row, g_kp_col, g_kp_mode, &ox, &oy, &ow, &oh);
        float target_cx = ox + ow * 0.5f;
        int nr = (newly_pressed & SCE_CTRL_UP) ? ((g_kp_row + 5) % 6) : ((g_kp_row + 1) % 6);
        int ncnt = 0;
        kp_row_cells(nr, g_kp_mode, &ncnt);
        int best_c = 0;
        float best_d = 9999.0f;
        for (int c = 0; c < ncnt; c++) {
            float nx, ny, nw, nh;
            kp_cell_rect(nr, c, g_kp_mode, &nx, &ny, &nw, &nh);
            float d = fabsf((nx + nw * 0.5f) - target_cx);
            if (d < best_d) {
                best_d = d;
                best_c = c;
            }
        }
        g_kp_row = nr;
        g_kp_col = best_c;
    }

    if (newly_pressed & SCE_CTRL_LEFT)
        g_kp_col = (g_kp_col + cur_cnt - 1) % cur_cnt;
    if (newly_pressed & SCE_CTRL_RIGHT)
        g_kp_col = (g_kp_col + 1) % cur_cnt;

    if (touch_click) {
        for (int r = 0; r < 6; r++) {
            int cnt = 0;
            const NexusKpCell *cells = kp_row_cells(r, g_kp_mode, &cnt);
            for (int c = 0; c < cnt; c++) {
                float kx, ky, kw, kh;
                kp_cell_rect(r, c, g_kp_mode, &kx, &ky, &kw, &kh);
                if ((float)tx >= kx && (float)tx <= kx + kw && (float)ty >= ky && (float)ty <= ky + kh) {
                    kp_apply_val(cells[c].key_id);
                    g_kp_active = 0;
                    return;
                }
            }
        }
    }

    if (newly_pressed & SCE_CTRL_CROSS) {
        int cnt = 0;
        const NexusKpCell *cells = kp_row_cells(g_kp_row, g_kp_mode, &cnt);
        if (g_kp_col >= 0 && g_kp_col < cnt)
            kp_apply_val(cells[g_kp_col].key_id);
        g_kp_active = 0;
        return;
    }
    if (newly_pressed & SCE_CTRL_SQUARE) {
        kp_apply_val(NEXUS_KEY_NONE);
        g_kp_active = 0;
        return;
    }
    if ((newly_pressed & SCE_CTRL_TRIANGLE) && g_kp_mode != 0) {
        kp_apply_val(NEXUS_BTN_INHERIT);
        g_kp_active = 0;
        return;
    }
    if (newly_pressed & (SCE_CTRL_CIRCLE | SCE_CTRL_SELECT))
        g_kp_active = 0;
}

static int nexus_ui_run_frame_inner(uint32_t newly_pressed, uint32_t held, int lx, int ly, int touch_down, int touch_click, int tx, int ty, uint32_t now_ms, int *out_game_idx)
{
    (void)lx;
    (void)touch_down;
    if (out_game_idx)
        *out_game_idx = -1;

    if (g_ime_active) {
        update_ime_search();
        return NEXUS_ACT_NONE;
    }

    if (g_kp_active) {
        update_key_picker(newly_pressed, touch_click, tx, ty);
        return NEXUS_ACT_NONE;
    }

    if (g_dl_result >= 0 && !g_dl_running) {
        if (g_dl_result == 1 && g_dl_mode == 3)
            nexus_scan_kickstarts();
        nexus_ui_toast(g_dl_result == 1 ? nexus_tr(STR_WHD_DONE) : nexus_tr(STR_WHD_ERROR), 2600);
        g_dl_result = -1;
    }
    if (g_bbl_result >= 0 && !__atomic_load_n(&g_bbl_running, __ATOMIC_ACQUIRE)) {
        if (g_bbl_thr >= 0) {
            sceKernelWaitThreadEnd(g_bbl_thr, NULL, NULL);
            sceKernelDeleteThread(g_bbl_thr);
            g_bbl_thr = -1;
        }
        if (g_bbl_result == 1) {
            g_bubble_installed = 1;
            snprintf(g_bubble_status, sizeof(g_bubble_status), "%s (%s)", nexus_tr(STR_BUBBLE_CREATED), g_bubble_tid);
            nexus_ui_toast(g_bubble_status, 2400);
        } else {
            snprintf(g_bubble_status, sizeof(g_bubble_status), "%s: %s", nexus_tr(STR_BUBBLE_FAILED), g_bbl_err[0] ? g_bbl_err : "ERR");
            nexus_ui_toast(g_bubble_status, 2800);
        }
        g_bbl_result = -1;
    }

    int nav_dy = 0;
    int nav_dx = 0;
    if (newly_pressed & SCE_CTRL_UP) nav_dy = -1;
    else if (newly_pressed & SCE_CTRL_DOWN) nav_dy = 1;
    else if (newly_pressed & SCE_CTRL_LEFT) nav_dx = -1;
    else if (newly_pressed & SCE_CTRL_RIGHT) nav_dx = 1;
    else if (now_ms >= g_repeat_at) {
        if ((held & SCE_CTRL_UP) || ly < -65) nav_dy = -1;
        else if ((held & SCE_CTRL_DOWN) || ly > 65) nav_dy = 1;
        else if (held & SCE_CTRL_LEFT) nav_dx = -1;
        else if (held & SCE_CTRL_RIGHT) nav_dx = 1;
    }
    if (nav_dy != 0 || nav_dx != 0) {
        g_repeat_at = now_ms + ((newly_pressed & (SCE_CTRL_UP | SCE_CTRL_DOWN | SCE_CTRL_LEFT | SCE_CTRL_RIGHT)) ? 240 : 75);
    }

    if (g_modal == MODAL_HARDWARE) {
        int can_bbl = (g_edit_game_idx >= 0 && g_edit_game_idx < g_nexus_game_count && nexus_bubble_supported(&g_nexus_games[g_edit_game_idx])) ? 1 : 0;
        const int max_rows = can_bbl ? 42 : 41;
        int mvis = ui_modal_vis_rows();
        float mrh = 342.0f / (float)mvis;
        if (nav_dy != 0) {
            g_modal_sel = (g_modal_sel + nav_dy + max_rows) % max_rows;
            if (g_modal_sel < g_modal_scroll) g_modal_scroll = g_modal_sel;
            if (g_modal_sel >= g_modal_scroll + mvis) g_modal_scroll = g_modal_sel - (mvis - 1);
        }
        if (nav_dx != 0) adjust_hw_row(g_modal_sel, nav_dx);
        if (touch_click && tx >= 124 && tx <= 830 && ty >= 108 && ty < 450) {
            int r = (int)(((float)ty - 108.0f) / mrh);
            int row = g_modal_scroll + r;
            if (r >= 0 && r < mvis && row < max_rows) {
                if (g_modal_sel == row) {
                    if (row >= 26 && row <= 31)
                        open_key_picker(1, row - 26);
                    else
                        adjust_hw_row(g_modal_sel, g_modal_sel >= 32 ? 0 : 1);
                } else {
                    g_modal_sel = row;
                }
            }
        }
        if (newly_pressed & SCE_CTRL_CROSS) {
            if (g_modal_sel >= 26 && g_modal_sel <= 31)
                open_key_picker(1, g_modal_sel - 26);
            else
                adjust_hw_row(g_modal_sel, g_modal_sel >= 32 ? 0 : 1);
        }
        if (newly_pressed & SCE_CTRL_CIRCLE) g_modal = MODAL_NONE;
        return NEXUS_ACT_NONE;
    }

    if (g_modal == MODAL_CUSTOM_CATS) {
        int ncat = nexus_custom_cat_count();
        int total_rows = ncat + 1;
        int mvis = ui_modal_vis_rows();
        float mrh = 342.0f / (float)mvis;
        if (nav_dy != 0) {
            g_modal_sel = (g_modal_sel + nav_dy + total_rows) % total_rows;
            if (g_modal_sel < g_modal_scroll) g_modal_scroll = g_modal_sel;
            if (g_modal_sel >= g_modal_scroll + mvis) g_modal_scroll = g_modal_sel - (mvis - 1);
        }
        int act = (newly_pressed & SCE_CTRL_CROSS) ? 1 : 0;
        if (touch_click && tx >= 156 && tx <= 794 && ty >= 108 && ty < 450) {
            int r = (int)(((float)ty - 108.0f) / mrh);
            int row = g_modal_scroll + r;
            if (r >= 0 && r < mvis && row < total_rows) {
                if (g_modal_sel == row)
                    act = 1;
                else
                    g_modal_sel = row;
            }
        }
        if (act) {
            if (g_modal_sel < ncat) {
                if (g_cc_game_idx >= 0 && g_cc_game_idx < g_nexus_game_count) {
                    nexus_custom_cat_toggle_game(g_modal_sel, g_cc_game_idx);
                    rebuild_filter();
                } else {
                    g_category = NEXUS_CAT_COUNT + g_modal_sel;
                    sync_cat_scroll();
                    g_sel = 0;
                    g_scroll = 0;
                    rebuild_filter();
                    g_modal = MODAL_NONE;
                }
            } else {
                start_ime_input(3, nexus_tr(STR_CAT_NEW), "");
            }
        }
        if ((newly_pressed & SCE_CTRL_SQUARE) && g_modal_sel < ncat) {
            g_cc_rename_idx = g_modal_sel;
            start_ime_input(4, nexus_tr(STR_CAT_RENAME), nexus_custom_cat_name(g_modal_sel));
        }
        if ((newly_pressed & SCE_CTRL_TRIANGLE) && g_modal_sel < ncat) {
            nexus_custom_cat_delete(g_modal_sel);
            int tot = total_cat_count();
            if (g_category >= tot) {
                g_category = NEXUS_CAT_ALL;
                g_sel = 0;
                g_scroll = 0;
            }
            sync_cat_scroll();
            rebuild_filter();
            ncat = nexus_custom_cat_count();
            if (g_modal_sel > ncat)
                g_modal_sel = ncat;
            int max_scr = (ncat + 1 > mvis) ? (ncat + 1 - mvis) : 0;
            if (g_modal_scroll > max_scr)
                g_modal_scroll = max_scr;
        }
        if (newly_pressed & SCE_CTRL_CIRCLE)
            g_modal = MODAL_NONE;
        return NEXUS_ACT_NONE;
    }

    if (g_modal == MODAL_BUBBLE) {
        if (__atomic_load_n(&g_bbl_running, __ATOMIC_ACQUIRE))
            return NEXUS_ACT_NONE;

        const int bvis = (ui_fsize_idx() >= 2) ? 4 : 5;
        const int bmax = 13;
        auto run_bubble_row = [&](int row, int dir) {
            if (g_bubble_game_idx < 0 || g_bubble_game_idx >= g_nexus_game_count)
                return;
            NexusGameEntry *bg = &g_nexus_games[g_bubble_game_idx];
            switch (row) {
            case 0:
                if (dir == 0)
                    start_bubble_worker();
                break;
            case 1:
                if (dir == 0)
                    start_ime_input(1, nexus_tr(STR_BUBBLE_RENAME), g_bubble_cfg.title);
                break;
            case 2:
                g_bubble_cfg.icon_mode = (g_bubble_cfg.icon_mode + (dir == 0 ? 1 : dir) + NEXUS_BICON_COUNT) % NEXUS_BICON_COUNT;
                refresh_bubble_preview();
                break;
            case 3:
                if (dir == 0) {
                    g_br_target = 4;
                    load_browser_dir("ux0:data");
                    g_modal = MODAL_BROWSER;
                } else {
                    g_bubble_cfg.custom_icon[0] = '\0';
                    if (g_bubble_cfg.icon_mode == NEXUS_BICON_CUSTOM)
                        g_bubble_cfg.icon_mode = NEXUS_BICON_AUTO;
                    refresh_bubble_preview();
                }
                break;
            case 4:
                g_bubble_cfg.show_badge = !g_bubble_cfg.show_badge;
                refresh_bubble_preview();
                break;
            case 5:
                g_bubble_cfg.bg_mode = (g_bubble_cfg.bg_mode + (dir == 0 ? 1 : dir) + NEXUS_BBG_COUNT) % NEXUS_BBG_COUNT;
                refresh_bubble_preview();
                break;
            case 6:
                if (dir == 0) {
                    g_br_target = 5;
                    load_browser_dir("ux0:data");
                    g_modal = MODAL_BROWSER;
                } else {
                    g_bubble_cfg.custom_bg[0] = '\0';
                    if (g_bubble_cfg.bg_mode == NEXUS_BBG_CUSTOM)
                        g_bubble_cfg.bg_mode = NEXUS_BBG_COVER_DARK;
                    refresh_bubble_preview();
                }
                break;
            case 7:
                g_bubble_cfg.startup_mode = (g_bubble_cfg.startup_mode + (dir == 0 ? 1 : dir) + NEXUS_BSTART_COUNT) % NEXUS_BSTART_COUNT;
                refresh_bubble_preview();
                break;
            case 8:
                if (dir == 0) {
                    g_br_target = 6;
                    load_browser_dir("ux0:data");
                    g_modal = MODAL_BROWSER;
                } else {
                    g_bubble_cfg.custom_startup[0] = '\0';
                    if (g_bubble_cfg.startup_mode == NEXUS_BSTART_CUSTOM)
                        g_bubble_cfg.startup_mode = NEXUS_BSTART_AUTO;
                    refresh_bubble_preview();
                }
                break;
            case 9:
                g_bubble_cfg.startup_placement = (g_bubble_cfg.startup_placement + (dir == 0 ? 1 : dir) + NEXUS_BPLACE_COUNT) % NEXUS_BPLACE_COUNT;
                refresh_bubble_preview();
                break;
            case 10:
                if (dir == 0) {
                    g_br_target = 7;
                    load_browser_dir(nexus_dir_exists(NEXUS_MANUALS_DIR) ? NEXUS_MANUALS_DIR : "ux0:data");
                    g_modal = MODAL_BROWSER;
                } else {
                    g_bubble_cfg.manual_dir[0] = '\0';
                    refresh_bubble_preview();
                }
                break;
            case 11:
                if (dir == 0) {
                    char msg[128];
                    nexus_cover_download(bg, msg, sizeof(msg));
                    ensure_cover_loaded(bg);
                    refresh_bubble_preview();
                    snprintf(g_bubble_status, sizeof(g_bubble_status), "%s", msg);
                    nexus_ui_toast(msg, 2000);
                }
                break;
            case 12:
                if (dir == 0) {
                    if (g_bubble_installed) {
                        char err[128] = {0};
                        if (nexus_bubble_delete(bg, err, sizeof(err))) {
                            g_bubble_installed = 0;
                            snprintf(g_bubble_status, sizeof(g_bubble_status), "%s", nexus_tr(STR_BUBBLE_REMOVED));
                            nexus_ui_toast(g_bubble_status, 2200);
                        } else {
                            snprintf(g_bubble_status, sizeof(g_bubble_status), "%s", err[0] ? err : nexus_tr(STR_BUBBLE_FAILED));
                            nexus_ui_toast(g_bubble_status, 2400);
                        }
                    } else {
                        free_bubble_preview();
                        g_modal = MODAL_NONE;
                    }
                }
                break;
            default: break;
            }
        };

        if (nav_dy != 0) {
            g_modal_sel = (g_modal_sel + nav_dy + bmax) % bmax;
            if (g_modal_sel < g_bubble_scroll) g_bubble_scroll = g_modal_sel;
            if (g_modal_sel >= g_bubble_scroll + bvis) g_bubble_scroll = g_modal_sel - (bvis - 1);
        }
        if (nav_dx != 0)
            run_bubble_row(g_modal_sel, nav_dx);
        if (touch_click) {
            float brh = 160.0f / (float)bvis;
            if (tx >= 118 && tx <= 832 && ty >= 252 && ty < 412) {
                int r_idx = (int)((float)(ty - 252) / brh);
                int row = g_bubble_scroll + r_idx;
                if (r_idx >= 0 && r_idx < bvis && row < bmax) {
                    if (g_modal_sel == row)
                        run_bubble_row(row, 0);
                    else
                        g_modal_sel = row;
                }
            } else if (tx < 100 || tx > 860 || ty < 32 || ty > 512) {
                free_bubble_preview();
                g_modal = MODAL_NONE;
            }
        }
        if (newly_pressed & SCE_CTRL_CROSS)
            run_bubble_row(g_modal_sel, 0);
        if (newly_pressed & SCE_CTRL_CIRCLE) {
            free_bubble_preview();
            g_modal = MODAL_NONE;
        }
        return NEXUS_ACT_NONE;
    }

    if (g_modal == MODAL_OPTIONS) {
        const int max_rows = 46;
        int mvis = ui_modal_vis_rows();
        float mrh = ui_modal_row_h();
        if (nav_dy != 0) {
            g_modal_sel = (g_modal_sel + nav_dy + max_rows) % max_rows;
            if (g_modal_sel < g_modal_scroll) g_modal_scroll = g_modal_sel;
            if (g_modal_sel >= g_modal_scroll + mvis) g_modal_scroll = g_modal_sel - (mvis - 1);
        }
        if (nav_dx != 0) return adjust_opt_row(g_modal_sel, nav_dx);
        if (touch_click && tx >= 124 && tx <= 836 && ty >= 88 && ty < 451) {
            int r = (int)(((float)ty - 88.0f) / mrh);
            int row = g_modal_scroll + r;
            if (r >= 0 && r < mvis && row < max_rows) {
                if (g_modal_sel == row) {
                    if (row >= 32 && row <= 37) {
                        open_key_picker(0, row - 32);
                        return NEXUS_ACT_NONE;
                    }
                    return adjust_opt_row(g_modal_sel, (g_modal_sel == 4 || (g_modal_sel >= 38 && g_modal_sel <= 43) || g_modal_sel == 45) ? 0 : 1);
                }
                g_modal_sel = row;
            }
        }
        if (newly_pressed & SCE_CTRL_CROSS) {
            if (g_modal_sel >= 32 && g_modal_sel <= 37) {
                open_key_picker(0, g_modal_sel - 32);
                return NEXUS_ACT_NONE;
            }
            return adjust_opt_row(g_modal_sel, (g_modal_sel == 4 || (g_modal_sel >= 38 && g_modal_sel <= 43) || g_modal_sel == 45) ? 0 : 1);
        }
        if (newly_pressed & SCE_CTRL_CIRCLE) g_modal = MODAL_NONE;
        return NEXUS_ACT_NONE;
    }

    if (g_modal == MODAL_DISK_CREATE) {
        if (nav_dy != 0) g_modal_sel = (g_modal_sel + nav_dy + 4) % 4;
        if (nav_dx != 0) {
            if (g_modal_sel == 0) {
                g_dc_type = (g_dc_type + 1) % 2;
                if (!g_dc_custom_name)
                    snprintf(g_dc_name, sizeof(g_dc_name), "%s", g_dc_type == 0 ? "SaveDisk" : "WorkHD");
            } else if (g_modal_sel == 1 && g_dc_type == 1) {
                g_dc_size_idx = (g_dc_size_idx + nav_dx + 4) % 4;
            }
        }
        if (touch_click && tx >= 196 && tx <= 764 && ty >= 166 && ty < 370) {
            int row = (ty - 166) / 50;
            if (row >= 0 && row < 4) {
                if (g_modal_sel == row) {
                    if (row == 0) {
                        g_dc_type = (g_dc_type + 1) % 2;
                        if (!g_dc_custom_name)
                            snprintf(g_dc_name, sizeof(g_dc_name), "%s", g_dc_type == 0 ? "SaveDisk" : "WorkHD");
                    } else if (row == 1 && g_dc_type == 1) {
                        g_dc_size_idx = (g_dc_size_idx + 1) % 4;
                    } else if (row == 2) {
                        start_ime_input(2, nexus_tr(STR_DISK_NAME), g_dc_name);
                    } else if (row == 3) {
                        disk_create_exec();
                    }
                } else {
                    g_modal_sel = row;
                }
            }
        }
        if (newly_pressed & SCE_CTRL_CROSS) {
            if (g_modal_sel == 0) {
                g_dc_type = (g_dc_type + 1) % 2;
                if (!g_dc_custom_name)
                    snprintf(g_dc_name, sizeof(g_dc_name), "%s", g_dc_type == 0 ? "SaveDisk" : "WorkHD");
            } else if (g_modal_sel == 1 && g_dc_type == 1) {
                g_dc_size_idx = (g_dc_size_idx + 1) % 4;
            } else if (g_modal_sel == 2) {
                start_ime_input(2, nexus_tr(STR_DISK_NAME), g_dc_name);
            } else if (g_modal_sel == 3) {
                disk_create_exec();
            }
        }
        if (newly_pressed & SCE_CTRL_CIRCLE) {
            g_modal = MODAL_OPTIONS;
            g_modal_sel = 38;
        }
        return NEXUS_ACT_NONE;
    }

    if (g_modal == MODAL_WHDLOAD) {
        if (nav_dy != 0) g_modal_sel = (g_modal_sel + nav_dy + 5) % 5;
        int act_btn = (newly_pressed & SCE_CTRL_CROSS) ? g_modal_sel : -1;
        if (touch_click && tx >= 174 && tx <= 786 && ty >= 212 && ty < 382) {
            int r = (ty - 212) / 34;
            if (r >= 0 && r < 5 && (ty - 212) % 34 < 30) {
                if (g_modal_sel == r)
                    act_btn = r;
                else
                    g_modal_sel = r;
            }
        }
        if (act_btn >= 0) {
            if (act_btn >= 0 && act_btn <= 3)
                start_whd_download(act_btn);
            else {
                if (g_dl_running) g_dl_cancel = 1;
                else g_modal = MODAL_NONE;
            }
        }
        if (newly_pressed & SCE_CTRL_CIRCLE) {
            if (g_dl_running) g_dl_cancel = 1;
            else g_modal = MODAL_NONE;
        }
        return NEXUS_ACT_NONE;
    }

    if (g_modal == MODAL_KICKS) {
        int total = g_nexus_kick_count;
        int mvis = ui_modal_vis_rows();
        if (total > 0) {
            if (nav_dy != 0) {
                g_modal_sel = (g_modal_sel + nav_dy + total) % total;
                if (g_modal_sel < g_modal_scroll) g_modal_scroll = g_modal_sel;
                if (g_modal_sel >= g_modal_scroll + mvis) g_modal_scroll = g_modal_sel - (mvis - 1);
            }
            if (newly_pressed & SCE_CTRL_LTRIGGER) {
                g_modal_sel = (g_modal_sel >= mvis) ? (g_modal_sel - mvis) : 0;
                if (g_modal_sel < g_modal_scroll) g_modal_scroll = g_modal_sel;
            }
            if (newly_pressed & SCE_CTRL_RTRIGGER) {
                g_modal_sel = (g_modal_sel + mvis < total) ? (g_modal_sel + mvis) : (total - 1);
                if (g_modal_sel >= g_modal_scroll + mvis) g_modal_scroll = g_modal_sel - (mvis - 1);
            }
        }
        if (newly_pressed & SCE_CTRL_TRIANGLE) {
            nexus_scan_kickstarts();
            g_modal_sel = 0;
            g_modal_scroll = 0;
            nexus_ui_toast(nexus_tr(STR_READY), 1400);
        }
        if (newly_pressed & SCE_CTRL_SQUARE) {
            g_modal = MODAL_WHDLOAD;
            g_modal_sel = 3;
        }
        if (newly_pressed & (SCE_CTRL_CIRCLE | SCE_CTRL_CROSS))
            g_modal = MODAL_NONE;
        return NEXUS_ACT_NONE;
    }

    if (g_modal == MODAL_FTP) {
        if (newly_pressed & SCE_CTRL_CROSS) {
            if (nexus_ftp_is_running()) nexus_ftp_stop();
            else nexus_ftp_start();
        }
        if (newly_pressed & SCE_CTRL_CIRCLE) g_modal = MODAL_NONE;
        return NEXUS_ACT_NONE;
    }

    if (g_modal == MODAL_ABOUT) {
        float line_h = 26.0f + (float)ui_fsize_idx() * 4.0f;
        const float max_px = 22.0f * line_h - 240.0f;
        if (!g_about_paused) {
            g_about_scroll_px += 0.65f;
            if (g_about_scroll_px > max_px)
                g_about_scroll_px = -140.0f;
        }
        if ((held & SCE_CTRL_UP) || ly < -65) {
            g_about_scroll_px -= 4.5f;
            if (g_about_scroll_px < 0.0f) g_about_scroll_px = 0.0f;
        } else if ((held & SCE_CTRL_DOWN) || ly > 65) {
            g_about_scroll_px += 4.5f;
            if (g_about_scroll_px > max_px) g_about_scroll_px = max_px;
        }
        if (newly_pressed & SCE_CTRL_LTRIGGER) {
            g_about_scroll_px -= 90.0f;
            if (g_about_scroll_px < 0.0f) g_about_scroll_px = 0.0f;
        }
        if (newly_pressed & SCE_CTRL_RTRIGGER) {
            g_about_scroll_px += 90.0f;
            if (g_about_scroll_px > max_px) g_about_scroll_px = max_px;
        }
        if (newly_pressed & SCE_CTRL_SQUARE)
            g_about_paused = !g_about_paused;
        if (newly_pressed & (SCE_CTRL_CROSS | SCE_CTRL_CIRCLE | SCE_CTRL_START))
            g_modal = MODAL_NONE;
        return NEXUS_ACT_NONE;
    }

    if (g_modal == MODAL_BROWSER) {
        int mvis = ui_modal_vis_rows();
        if (nav_dy != 0 && g_br_count > 0) {
            g_modal_sel = (g_modal_sel + nav_dy + g_br_count) % g_br_count;
            if (g_modal_sel < g_modal_scroll) g_modal_scroll = g_modal_sel;
            if (g_modal_sel >= g_modal_scroll + mvis) g_modal_scroll = g_modal_sel - (mvis - 1);
        }
        if (newly_pressed & SCE_CTRL_SQUARE && (g_br_target == 1 || g_br_target == 2 || g_br_target == 7)) {
            if (g_br_target == 1) {
                snprintf(g_nexus_settings.custom_games_dir, NEXUS_MAX_PATH, "%s", g_br_dir);
                nexus_settings_save();
                nexus_scan_library();
                rebuild_filter();
                g_modal = MODAL_OPTIONS;
            } else if (g_br_target == 2) {
                snprintf(g_nexus_settings.custom_kick_dir, NEXUS_MAX_PATH, "%s", g_br_dir);
                nexus_settings_save();
                nexus_scan_library();
                rebuild_filter();
                g_modal = MODAL_OPTIONS;
            } else {
                snprintf(g_bubble_cfg.manual_dir, NEXUS_MAX_PATH, "%s", g_br_dir);
                refresh_bubble_preview();
                g_modal = MODAL_BUBBLE;
                g_modal_sel = 10;
            }
            return NEXUS_ACT_NONE;
        }
        if (newly_pressed & SCE_CTRL_CROSS && g_br_count > 0) {
            if (!strcmp(g_br_items[g_modal_sel], "..")) {
                char up[NEXUS_MAX_PATH];
                snprintf(up, sizeof(up), "%s", g_br_dir);
                char *sl = strrchr(up, '/');
                if (sl) *sl = '\0';
                else snprintf(up, sizeof(up), "ux0:");
                load_browser_dir(up);
            } else {
                char next[NEXUS_MAX_PATH];
                if (g_br_dir[strlen(g_br_dir) - 1] == ':' || g_br_dir[strlen(g_br_dir) - 1] == '/')
                    snprintf(next, sizeof(next), "%s%s", g_br_dir, g_br_items[g_modal_sel]);
                else
                    snprintf(next, sizeof(next), "%s/%s", g_br_dir, g_br_items[g_modal_sel]);
                if (g_br_is_dir[g_modal_sel]) {
                    load_browser_dir(next);
                } else if (g_br_target == 0) {
                    snprintf(g_edit_hw.kick_override, NEXUS_MAX_PATH, "%s", next);
                    g_modal = MODAL_HARDWARE;
                    g_modal_sel = 36;
                } else if (g_br_target == 3) {
                    snprintf(g_nexus_settings.custom_font_path, NEXUS_MAX_PATH, "%s", next);
                    g_nexus_settings.font_id = NEXUS_FONT_CUSTOM;
                    nexus_ui_apply_font_settings();
                    if (!g_ttf) {
                        g_nexus_settings.font_id = NEXUS_FONT_PGF;
                        nexus_ui_apply_font_settings();
                        nexus_ui_toast("Font non valido (.ttf/.otf)", 2000);
                    } else {
                        nexus_ui_toast(nexus_tr(STR_READY), 1500);
                    }
                    nexus_settings_save();
                    g_modal = MODAL_OPTIONS;
                } else if (g_br_target == 4) {
                    snprintf(g_bubble_cfg.custom_icon, NEXUS_MAX_PATH, "%s", next);
                    g_bubble_cfg.icon_mode = NEXUS_BICON_CUSTOM;
                    refresh_bubble_preview();
                    g_modal = MODAL_BUBBLE;
                    g_modal_sel = 3;
                } else if (g_br_target == 5) {
                    snprintf(g_bubble_cfg.custom_bg, NEXUS_MAX_PATH, "%s", next);
                    g_bubble_cfg.bg_mode = NEXUS_BBG_CUSTOM;
                    refresh_bubble_preview();
                    g_modal = MODAL_BUBBLE;
                    g_modal_sel = 6;
                } else if (g_br_target == 6) {
                    snprintf(g_bubble_cfg.custom_startup, NEXUS_MAX_PATH, "%s", next);
                    g_bubble_cfg.startup_mode = NEXUS_BSTART_CUSTOM;
                    refresh_bubble_preview();
                    g_modal = MODAL_BUBBLE;
                    g_modal_sel = 8;
                } else if (g_br_target == 7) {
                    snprintf(g_bubble_cfg.manual_dir, NEXUS_MAX_PATH, "%s", next);
                    refresh_bubble_preview();
                    g_modal = MODAL_BUBBLE;
                    g_modal_sel = 10;
                } else if (g_br_target >= 8 && g_br_target <= 11) {
                    int hs = g_br_target - 8;
                    snprintf(g_edit_hw.hdf_slots[hs], NEXUS_MAX_PATH, "%s", next);
                    g_modal = MODAL_HARDWARE;
                    g_modal_sel = 32 + hs;
                }
            }
        }
        if (newly_pressed & SCE_CTRL_CIRCLE) {
            if (g_br_target == 0 || (g_br_target >= 8 && g_br_target <= 11)) g_modal = MODAL_HARDWARE;
            else if (g_br_target >= 4 && g_br_target <= 7) g_modal = MODAL_BUBBLE;
            else g_modal = MODAL_OPTIONS;
        }
        return NEXUS_ACT_NONE;
    }

    if ((held & SCE_CTRL_LTRIGGER) && (held & SCE_CTRL_RTRIGGER) &&
        (newly_pressed & (SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER))) {
        if (g_filtered_count > 1) {
            int nxt = (int)(((uint32_t)rand() ^ now_ms ^ (uint32_t)(g_sel * 2654435761u)) % (uint32_t)g_filtered_count);
            if (nxt == g_sel)
                nxt = (g_sel + 1) % g_filtered_count;
            g_sel = nxt;
            int lvis = ui_list_vis_rows();
            if (g_sel < g_scroll) g_scroll = g_sel;
            if (g_sel >= g_scroll + lvis) g_scroll = g_sel - lvis + 1;
            char msg[160];
            snprintf(msg, sizeof(msg), "%s: %s", nexus_tr(STR_RANDOM_GAME), g_nexus_games[g_filtered[g_sel]].title);
            nexus_ui_toast(msg, 1800);
        }
        return NEXUS_ACT_NONE;
    }

    if (newly_pressed & SCE_CTRL_LTRIGGER) {
        int tot = total_cat_count();
        g_category = (g_category + tot - 1) % tot;
        sync_cat_scroll();
        g_sel = 0;
        g_scroll = 0;
        rebuild_filter();
    }
    if (newly_pressed & SCE_CTRL_RTRIGGER) {
        int tot = total_cat_count();
        g_category = (g_category + 1) % tot;
        sync_cat_scroll();
        g_sel = 0;
        g_scroll = 0;
        rebuild_filter();
    }
    if (g_focus_zone == 2) {
        if (nav_dx != 0)
            g_tab_cursor = (g_tab_cursor + nav_dx + 7) % 7;
        if (newly_pressed & SCE_CTRL_DOWN)
            g_focus_zone = 0;
        if (newly_pressed & SCE_CTRL_CROSS) {
            g_focus_zone = 0;
            if (g_tab_cursor == 0) {
                g_modal = MODAL_NONE;
            } else if (g_tab_cursor == 1) {
                open_hw_modal(g_filtered_count > 0 ? g_filtered[g_sel] : -1);
            } else if (g_tab_cursor == 2) {
                g_modal = MODAL_WHDLOAD;
                g_modal_sel = 0;
            } else if (g_tab_cursor == 3) {
                g_modal = MODAL_OPTIONS;
                g_modal_sel = 0;
                g_modal_scroll = 0;
            } else if (g_tab_cursor == 4) {
                g_modal = MODAL_FTP;
            } else if (g_tab_cursor == 5) {
                g_nexus_settings.theme = (g_nexus_settings.theme + 1) % NEXUS_THEME_COUNT;
                nexus_settings_save();
            } else if (g_tab_cursor == 6) {
                g_modal = MODAL_ABOUT;
                g_about_scroll_px = 0.0f;
                g_about_paused = 0;
            }
            return NEXUS_ACT_NONE;
        }
    } else {
        if ((g_sel == 0 || g_filtered_count == 0) && (newly_pressed & SCE_CTRL_UP)) {
            g_focus_zone = 2;
        } else if (nav_dy != 0 && g_filtered_count > 0) {
            int lvis = ui_list_vis_rows();
            g_sel = (g_sel + nav_dy + g_filtered_count) % g_filtered_count;
            if (g_sel < g_scroll) g_scroll = g_sel;
            if (g_sel >= g_scroll + lvis) g_scroll = g_sel - lvis + 1;
        }
        if (nav_dx != 0) {
            g_az_filter = (g_az_filter + nav_dx + 28) % 28;
            g_az_cursor = g_az_filter;
            g_sel = 0;
            g_scroll = 0;
            rebuild_filter();
        }
        if ((newly_pressed & SCE_CTRL_SQUARE) && g_filtered_count > 0) {
            nexus_toggle_favorite(g_filtered[g_sel]);
            rebuild_filter();
        }
        if ((newly_pressed & SCE_CTRL_TRIANGLE) && g_filtered_count > 0) {
            char msg[128];
            nexus_cover_download(&g_nexus_games[g_filtered[g_sel]], msg, sizeof(msg));
            nexus_ui_toast(msg, 2200);
            ensure_cover_loaded(&g_nexus_games[g_filtered[g_sel]]);
        }
        if ((newly_pressed & SCE_CTRL_CROSS) && g_filtered_count > 0) {
            return try_launch_selected(out_game_idx);
        }
    }
    if (newly_pressed & SCE_CTRL_SELECT) {
        start_ime_input(0, nexus_tr(STR_SEARCH_PLACEHOLDER), g_search);
    }
    if (newly_pressed & SCE_CTRL_START) {
        g_modal = MODAL_ABOUT;
        g_about_scroll_px = 0.0f;
        g_about_paused = 0;
    }
    if (newly_pressed & SCE_CTRL_CIRCLE) {
        if (g_focus_zone != 0) {
            g_focus_zone = 0;
        } else {
            g_modal = MODAL_OPTIONS;
            g_modal_sel = 0;
            g_modal_scroll = 0;
        }
    }

    if (touch_click) {
        if (is_oled_theme()) {
            if (g_focus_zone == 2 && ty < 38) {
                g_focus_zone = 0;
                for (int tb = 0; tb < 7; tb++) {
                    if (tx >= (int)g_tb_x[tb] && tx < (int)(g_tb_x[tb] + g_tb_w[tb])) {
                        if (tb == 0) { g_modal = MODAL_NONE; }
                        else if (tb == 1) { open_hw_modal(g_filtered_count > 0 ? g_filtered[g_sel] : -1); }
                        else if (tb == 2) { g_modal = MODAL_WHDLOAD; g_modal_sel = 0; }
                        else if (tb == 3) { g_modal = MODAL_OPTIONS; g_modal_sel = 0; g_modal_scroll = 0; }
                        else if (tb == 4) { g_modal = MODAL_FTP; }
                        else if (tb == 5) {
                            g_nexus_settings.theme = (g_nexus_settings.theme + 1) % NEXUS_THEME_COUNT;
                            nexus_settings_save();
                        } else if (tb == 6) {
                            g_modal = MODAL_ABOUT;
                            g_about_scroll_px = 0.0f;
                            g_about_paused = 0;
                        }
                        break;
                    }
                }
            } else if (tx >= 14 && tx < 214 && ty >= 91 && ty < 115) {
                g_focus_zone = 0;
                g_category = (g_category + 1) % total_cat_count();
                sync_cat_scroll();
                g_sel = 0;
                g_scroll = 0;
                rebuild_filter();
            } else if (tx >= 220 && tx < 372 && ty >= 91 && ty < 115) {
                g_focus_zone = 0;
                g_az_filter = (g_az_filter + 1) % 28;
                g_az_cursor = g_az_filter;
                g_sel = 0;
                g_scroll = 0;
                rebuild_filter();
            } else if (tx >= 378 && tx < 460 && ty >= 91 && ty < 115) {
                g_focus_zone = 0;
                g_modal = MODAL_OPTIONS;
                g_modal_sel = 0;
                g_modal_scroll = 0;
            } else if (tx >= 14 && tx < 460 && ty >= 120 && ty < 498) {
                g_focus_zone = 0;
                int lvis = ui_list_vis_rows();
                float rh = ui_list_row_h();
                int r_idx = (int)(((float)ty - ui_list_top_y()) / rh);
                int row = g_scroll + r_idx;
                if (r_idx >= 0 && r_idx < lvis && row < g_filtered_count) {
                    if (row == g_sel)
                        return try_launch_selected(out_game_idx);
                    g_sel = row;
                }
            } else if (tx >= 754 && tx < 842 && ty >= 462 && ty < 498 && g_filtered_count > 0 && nexus_bubble_supported(&g_nexus_games[g_filtered[g_sel]])) {
                open_bubble_modal(g_filtered[g_sel]);
            } else if (tx >= 848 && tx < 948 && ty >= 462 && ty < 498 && g_filtered_count > 0) {
                return try_launch_selected(out_game_idx);
            } else if (tx >= 478 && tx < 946 && ty >= 12 && ty < 454 && g_filtered_count > 0) {
                if (!g_cover_tex) {
                    char msg[128];
                    nexus_cover_download(&g_nexus_games[g_filtered[g_sel]], msg, sizeof(msg));
                    nexus_ui_toast(msg, 2200);
                    ensure_cover_loaded(&g_nexus_games[g_filtered[g_sel]]);
                } else {
                    return try_launch_selected(out_game_idx);
                }
            } else if (ty >= 510) {
                g_focus_zone = 0;
                if (tx >= 14 && tx < 64) open_hw_modal(g_filtered_count > 0 ? g_filtered[g_sel] : -1);
                else if (tx >= 68 && tx < 126) { g_modal = MODAL_WHDLOAD; g_modal_sel = 0; }
                else if (tx >= 130 && tx < 182) { g_modal = MODAL_OPTIONS; g_modal_sel = 0; g_modal_scroll = 0; }
                else if (tx >= 186 && tx < 244) {
                    g_nexus_settings.theme = (g_nexus_settings.theme + 1) % NEXUS_THEME_COUNT;
                    nexus_settings_save();
                } else if (tx >= 248 && tx < 300) {
                    open_custom_cats_modal(g_filtered_count > 0 ? g_filtered[g_sel] : -1);
                } else if (tx >= 304 && tx < 352) {
                    g_modal = MODAL_ABOUT;
                    g_about_scroll_px = 0.0f;
                    g_about_paused = 0;
                }
            }
        } else {
            if (ty < 36) {
                g_focus_zone = 0;
                for (int tb = 0; tb < 7; tb++) {
                    if (tx >= (int)g_tb_x[tb] && tx < (int)(g_tb_x[tb] + g_tb_w[tb])) {
                        if (tb == 0) { g_modal = MODAL_NONE; }
                        else if (tb == 1) { open_hw_modal(g_filtered_count > 0 ? g_filtered[g_sel] : -1); }
                        else if (tb == 2) { g_modal = MODAL_WHDLOAD; g_modal_sel = 0; }
                        else if (tb == 3) { g_modal = MODAL_OPTIONS; g_modal_sel = 0; g_modal_scroll = 0; }
                        else if (tb == 4) { g_modal = MODAL_FTP; }
                        else if (tb == 5) {
                            g_nexus_settings.theme = (g_nexus_settings.theme + 1) % NEXUS_THEME_COUNT;
                            nexus_settings_save();
                        } else if (tb == 6) {
                            g_modal = MODAL_ABOUT;
                            g_about_scroll_px = 0.0f;
                            g_about_paused = 0;
                        }
                        break;
                    }
                }
            } else if (tx >= 120 && tx < 164 && ty >= 41 && ty < 63) {
                g_focus_zone = 0;
                open_custom_cats_modal(g_filtered_count > 0 ? g_filtered[g_sel] : -1);
            } else if (tx < 168 && ty >= 66 && ty < 66 + 11 * 23) {
                int hit = g_cat_scroll + (ty - 66) / 23;
                if (hit >= 0 && hit < total_cat_count()) {
                    g_focus_zone = 0;
                    g_category = hit;
                    sync_cat_scroll();
                    g_sel = 0;
                    g_scroll = 0;
                    rebuild_filter();
                }
            } else if (tx >= 10 && tx < 160 && ty >= 326 && ty < 500) {
                g_focus_zone = 0;
                if (g_nexus_kick_count == 0)
                    nexus_scan_kickstarts();
                g_modal = MODAL_KICKS;
                g_modal_sel = 0;
                g_modal_scroll = 0;
            } else if (tx >= 172 && tx < 560 && ty >= 64 && ty < 88) {
                int az = -1;
                if (tx < 203) az = 0;
                else if (tx < 219) az = 1;
                else {
                    int idx = 2 + (tx - 219) / 13;
                    if (idx >= 2 && idx < 28) az = idx;
                }
                if (az >= 0) {
                    g_az_filter = az;
                    g_az_cursor = az;
                    g_focus_zone = 0;
                    g_sel = 0;
                    g_scroll = 0;
                    rebuild_filter();
                }
            } else if (tx >= 172 && tx < 560 && ty >= 90 && ty < 486) {
                g_focus_zone = 0;
                int lvis = ui_list_vis_rows();
                float rh = ui_list_row_h();
                int r_idx = (int)((float)(ty - 90) / rh);
                int row = g_scroll + r_idx;
                if (r_idx >= 0 && r_idx < lvis && row < g_filtered_count) {
                    if (row == g_sel)
                        return try_launch_selected(out_game_idx);
                    g_sel = row;
                }
            } else if (tx >= 596 && tx < 768 && g_filtered_count > 0 && nexus_bubble_supported(&g_nexus_games[g_filtered[g_sel]]) && ty >= 308 && ty < 332) {
                char msg[128];
                nexus_cover_download(&g_nexus_games[g_filtered[g_sel]], msg, sizeof(msg));
                nexus_ui_toast(msg, 2200);
                ensure_cover_loaded(&g_nexus_games[g_filtered[g_sel]]);
            } else if (tx >= 772 && tx < 944 && g_filtered_count > 0 && nexus_bubble_supported(&g_nexus_games[g_filtered[g_sel]]) && ty >= 308 && ty < 332) {
                open_bubble_modal(g_filtered[g_sel]);
            } else if (tx >= 596 && tx < 944 && ty >= 308 && ty < 332 && g_filtered_count > 0 && !nexus_bubble_supported(&g_nexus_games[g_filtered[g_sel]])) {
                char msg[128];
                nexus_cover_download(&g_nexus_games[g_filtered[g_sel]], msg, sizeof(msg));
                nexus_ui_toast(msg, 2200);
                ensure_cover_loaded(&g_nexus_games[g_filtered[g_sel]]);
            } else if (tx >= 596 && tx < 944 && ty >= 460 && ty < 500 && g_filtered_count > 0) {
                return try_launch_selected(out_game_idx);
            }
        }
    }

    return NEXUS_ACT_NONE;
}

int nexus_ui_run_frame(uint32_t newly_pressed, uint32_t held, int lx, int ly, int touch_down, int touch_click, int tx, int ty, uint32_t now_ms, int *out_game_idx)
{
    int act = nexus_ui_run_frame_inner(newly_pressed, held, lx, ly, touch_down, touch_click, tx, ty, now_ms, out_game_idx);
    sync_selected_cover();
    return act;
}

static void fit_truncate_text(const char *src, char *out, size_t out_sz, float scale, float max_w)
{
    if (!out || out_sz == 0)
        return;
    if (!src) {
        out[0] = '\0';
        return;
    }
    snprintf(out, out_sz, "%s", src);
    if ((!g_pgf && !g_ttf) || max_w <= 12.0f)
        return;
    if ((float)nexus_font_width(g_pgf, scale, out) <= max_w)
        return;
    size_t len = strlen(out);
    while (len > 0) {
        len--;
        while (len > 0 && (((unsigned char)out[len] & 0xC0u) == 0x80u))
            len--;
        if (len + 4 >= out_sz)
            continue;
        out[len] = '\0';
        char cand[256];
        snprintf(cand, sizeof(cand), "%s...", out);
        if ((float)nexus_font_width(g_pgf, scale, cand) <= max_w || len == 0) {
            snprintf(out, out_sz, "%s", cand);
            return;
        }
    }
}

static void draw_fitted_left(float x, float y_base, float max_w, uint32_t col, float scale, const char *txt)
{
    if ((!g_pgf && !g_ttf) || !txt || !txt[0])
        return;
    float s = fit_scale_for_width(g_pgf, scale, max_w, txt);
    nexus_font_draw(g_pgf, (int)x, (int)y_base, col, s, txt);
}

static void draw_fitted_centered(float x, float y_base, float w, uint32_t col, float scale, const char *txt)
{
    if ((!g_pgf && !g_ttf) || !txt || !txt[0])
        return;
    float avail = w - 6.0f;
    float s = fit_scale_for_width(g_pgf, scale, avail, txt);
    int tw = nexus_font_width(g_pgf, s, txt);
    nexus_font_draw(g_pgf, (int)(x + (w - (float)tw) * 0.5f), (int)y_base, col, s, txt);
}

static float draw_fitted_right(float right_x, float y_base, float max_w, uint32_t col, float scale, const char *txt)
{
    if ((!g_pgf && !g_ttf) || !txt || !txt[0])
        return 0.0f;
    float s = fit_scale_for_width(g_pgf, scale, max_w, txt);
    int tw = nexus_font_width(g_pgf, s, txt);
    nexus_font_draw(g_pgf, (int)(right_x - (float)tw), (int)y_base, col, s, txt);
    return (float)tw;
}

static void draw_box(float x, float y, float w, float h, uint32_t bg, uint32_t border, uint32_t top_light)
{
    vita2d_draw_rectangle(x, y, w, h, bg);
    vita2d_draw_rectangle(x, y, w, 1, top_light);
    vita2d_draw_rectangle(x, y, 1, h, top_light);
    vita2d_draw_rectangle(x, y + h - 1, w, 1, border);
    vita2d_draw_rectangle(x + w - 1, y, 1, h, border);
}

static void draw_toolbar(const UiPalette *p)
{
    draw_box(0, 0, 960, 36, p->toolbar, p->border, p->border_light);
    uint32_t title_col = (g_nexus_settings.theme == NEXUS_THEME_WB) ? 0xFF000000u : p->accent;
    draw_fitted_left(8.0f, 25.0f, 152.0f, title_col, 0.90f, "AMIGANEXUS 1.07");

    const char *btns[7] = {
        nexus_tr(STR_TB_LIBRARY),
        nexus_tr(STR_TB_HARDWARE),
        nexus_tr(STR_TB_WHDLOAD),
        nexus_tr(STR_TB_OPTIONS),
        nexus_tr(STR_TB_FTP),
        nexus_tr(STR_TB_THEME),
        nexus_tr(STR_TB_ABOUT)
    };
    for (int i = 0; i < 7; i++) {
        int active = (i == 0 && g_modal == MODAL_NONE) ||
                     (i == 1 && g_modal == MODAL_HARDWARE) ||
                     (i == 2 && g_modal == MODAL_WHDLOAD) ||
                     (i == 3 && g_modal == MODAL_OPTIONS) ||
                     (i == 4 && g_modal == MODAL_FTP) ||
                     (i == 6 && g_modal == MODAL_ABOUT);
        int focused = (g_focus_zone == 2 && g_tab_cursor == i);
        uint32_t bg = focused ? p->sel_bg : (active ? p->toolbar_hi : p->toolbar_btn);
        uint32_t tc = (focused || active) ? 0xFFFFFFFFu : ((g_nexus_settings.theme == NEXUS_THEME_WB) ? 0xFF000000u : p->text);
        draw_box(g_tb_x[i], 5, g_tb_w[i], 26, bg, focused ? p->accent : p->border, focused ? p->accent : p->border_light);
        draw_fitted_centered(g_tb_x[i], 23.0f, g_tb_w[i], tc, 0.74f, btns[i]);
    }

    int jit_on = g_nexus_settings.global_hw.jit_enable;
    vita2d_draw_rectangle(766, 7, 40, 22, jit_on ? 0xFF1F9E45u : 0xFF454B54u);
    draw_fitted_centered(766.0f, 24.0f, 40.0f, 0xFFFFFFFFu, 0.72f, "JIT");

    SceDateTime dt;
    sceRtcGetCurrentClockLocalTime(&dt);
    int bat = scePowerGetBatteryLifePercent();
    if (bat < 0) bat = 100;
    char sys_info[48];
    snprintf(sys_info, sizeof(sys_info), "%02d:%02d  %d%%", dt.hour, dt.minute, bat);
    uint32_t sc = (g_nexus_settings.theme == NEXUS_THEME_WB) ? 0xFF000000u : p->text_dim;
    draw_fitted_right(952.0f, 24.0f, 138.0f, sc, 0.76f, sys_info);
}

static void draw_categories(const UiPalette *p)
{
    draw_box(4, 40, 162, 466, p->panel, p->border, p->border_light);
    uint32_t htc = (g_nexus_settings.theme == NEXUS_THEME_WB) ? 0xFF000000u : p->text;
    vita2d_draw_rectangle(5, 41, 160, 22, p->header);
    draw_fitted_left(10.0f, 58.0f, 108.0f, htc, 0.76f, nexus_tr(STR_TB_LIBRARY));
    draw_box(120, 42, 44, 20, p->toolbar_btn, p->accent, p->border_light);
    draw_fitted_centered(120.0f, 57.0f, 44.0f, p->accent, 0.64f, "+Tab");

    int tot = total_cat_count();
    float csc = ui_cat_scale();
    if (csc > 0.78f) csc = 0.78f;
    float asc = ui_audit_scale();
    float row_w = tot > 11 ? 150.0f : 158.0f;
    for (int r = 0; r < 11; r++) {
        int i = g_cat_scroll + r;
        if (i >= tot)
            break;
        float y = 66.0f + r * 23.0f;
        int sel = (i == g_category);
        if (sel)
            vita2d_draw_rectangle(6, y, row_w, 21, p->sel_bg);
        uint32_t tc = sel ? p->sel_txt : (i >= NEXUS_CAT_COUNT ? p->accent : p->text);
        char cnt[16];
        snprintf(cnt, sizeof(cnt), "%d", count_category(i));
        float right_x = tot > 11 ? 152.0f : 158.0f;
        float cw = draw_fitted_right(right_x, y + 16.0f, 36.0f, sel ? p->sel_txt : p->text_dim, csc - 0.06f, cnt);
        draw_fitted_left(10.0f, y + 16.0f, (right_x - 18.0f) - cw, tc, csc, category_label(i));
    }
    if (tot > 11) {
        float bar_h = 250.0f;
        float th = bar_h * 11.0f / (float)tot;
        if (th < 20.0f) th = 20.0f;
        float ty = 66.0f + (bar_h - th) * ((float)g_cat_scroll / (float)(tot - 11));
        vita2d_draw_rectangle(160, 66, 4, bar_h, p->panel_alt);
        vita2d_draw_rectangle(160, ty, 4, th, p->accent);
    }

    draw_box(10, 326, 150, 174, p->panel_alt, p->border, p->border_light);
    draw_fitted_left(16.0f, 346.0f, 138.0f, p->accent, asc, "SYSTEM AUDIT");
    char buf[48];
    snprintf(buf, sizeof(buf), "ROMs: %d", g_nexus_kick_count);
    draw_fitted_left(16.0f, 370.0f, 138.0f, g_nexus_kick_count > 0 ? p->ok : p->bad, asc, buf);
    int has_okick = nexus_whdload_has_openkick();
    snprintf(buf, sizeof(buf), "OpenKick: %s", has_okick ? nexus_tr(STR_READY) : nexus_tr(STR_MISSING));
    draw_fitted_left(16.0f, 392.0f, 138.0f, has_okick ? p->ok : p->text_dim, asc, buf);
    snprintf(buf, sizeof(buf), "WHD: %s", nexus_whdload_has_sys() ? nexus_tr(STR_READY) : nexus_tr(STR_MISSING));
    draw_fitted_left(16.0f, 414.0f, 138.0f, nexus_whdload_has_sys() ? p->ok : p->bad, asc, buf);
    snprintf(buf, sizeof(buf), "RTB: %s", nexus_whdload_has_skick() ? nexus_tr(STR_READY) : nexus_tr(STR_MISSING));
    draw_fitted_left(16.0f, 436.0f, 138.0f, nexus_whdload_has_skick() ? p->ok : p->bad, asc, buf);
    snprintf(buf, sizeof(buf), "JIT: %s", g_nexus_settings.global_hw.jit_enable ? "ARM 8MB" : "OFF");
    draw_fitted_left(16.0f, 458.0f, 138.0f, p->text, asc, buf);
    snprintf(buf, sizeof(buf), "IPF: SPS Static");
    draw_fitted_left(16.0f, 480.0f, 138.0f, p->ok, asc, buf);
}

static void draw_game_list(const UiPalette *p)
{
    draw_box(170, 40, 408, 466, p->panel, p->border, p->border_light);
    vita2d_draw_rectangle(171, 41, 406, 22, p->header);
    uint32_t htc = (g_nexus_settings.theme == NEXUS_THEME_WB) ? 0xFF000000u : p->text;
    draw_fitted_left(176.0f, 58.0f, 250.0f, htc, 0.76f, nexus_tr(STR_COL_TITLE));
    draw_fitted_centered(438.0f, 58.0f, 46.0f, htc, 0.66f, nexus_tr(STR_COL_FMT));
    draw_fitted_centered(494.0f, 58.0f, 40.0f, htc, 0.66f, nexus_tr(STR_COL_DISKS));
    draw_fitted_centered(540.0f, 58.0f, 30.0f, htc, 0.66f, nexus_tr(STR_COL_FAV));

    if (g_search[0]) {
        char st[96];
        snprintf(st, sizeof(st), "[%s]", g_search);
        float ts = fit_scale_for_width(g_pgf, 0.76f, 150.0f, nexus_tr(STR_COL_TITLE));
        int title_w = (g_pgf || g_ttf) ? nexus_font_width(g_pgf, ts, nexus_tr(STR_COL_TITLE)) : 60;
        float avail = 402.0f - (184.0f + (float)title_w);
        if (avail > 40.0f)
            draw_fitted_right(402.0f, 58.0f, avail, p->accent, 0.64f, st);
    }

    vita2d_draw_rectangle(172, 64, 384, 22, p->panel_alt);
    for (int a = 0; a < 28; a++) {
        float ax = (a == 0) ? 172.0f : (a == 1 ? 203.0f : 219.0f + (a - 2) * 13.0f);
        float aw = (a == 0) ? 30.0f : (a == 1 ? 15.0f : 12.0f);
        int is_filt = (a == g_az_filter);
        int is_foc = (g_focus_zone == 1 && a == g_az_cursor);
        if (is_filt || is_foc) {
            vita2d_draw_rectangle(ax, 65, aw, 20, is_foc ? p->accent : p->sel_bg);
        }
        char lbl[8];
        if (a == 0) snprintf(lbl, sizeof(lbl), "ALL");
        else if (a == 1) snprintf(lbl, sizeof(lbl), "#");
        else snprintf(lbl, sizeof(lbl), "%c", 'A' + a - 2);
        uint32_t lc = (is_filt || is_foc) ? 0xFFFFFFFFu : p->text_dim;
        draw_fitted_centered(ax, 80.0f, aw, lc, 0.58f, lbl);
    }

    if (g_filtered_count == 0) {
        draw_fitted_left(194.0f, 136.0f, 360.0f, p->text_dim, ui_list_scale(), nexus_tr(STR_NO_GAMES));
        return;
    }

    int lvis = ui_list_vis_rows();
    float rh = ui_list_row_h();
    float lsc = ui_list_scale();
    float bsc = lsc > 0.88f ? 0.80f : (lsc * 0.80f);
    float base_off = rh * 0.68f;

    for (int r = 0; r < lvis; r++) {
        int idx = g_scroll + r;
        if (idx >= g_filtered_count)
            break;
        NexusGameEntry *g = &g_nexus_games[g_filtered[idx]];
        float y = 90.0f + (float)r * rh;
        float row_box_h = rh - 1.5f;
        int is_sel = (g_focus_zone == 0 && idx == g_sel);
        uint32_t bg = is_sel ? p->sel_bg : ((r & 1) ? p->row_b : p->row_a);
        vita2d_draw_rectangle(172, y, 386, row_box_h, bg);

        char tbuf[128];
        fit_truncate_text(g->title, tbuf, sizeof(tbuf), lsc, 240.0f);
        uint32_t tc = is_sel ? p->sel_txt : p->text;
        nexus_font_draw(g_pgf, 178, (int)(y + base_off), tc, lsc, tbuf);

        uint32_t fcol = nexus_format_color(g->format);
        float bh = row_box_h - 6.0f;
        if (bh < 18.0f) bh = 18.0f;
        if (bh > 26.0f) bh = 26.0f;
        float by = y + (row_box_h - bh) * 0.5f;
        vita2d_draw_rectangle(436, by, 48, bh, fcol);
        const char *tag = nexus_format_tag(g->format);
        draw_fitted_centered(436.0f, by + bh * 0.72f, 48.0f, 0xFFFFFFFFu, bsc, tag);

        if (g->disk_count > 1) {
            char dtxt[12];
            snprintf(dtxt, sizeof(dtxt), "%dD", g->disk_count);
            draw_fitted_centered(494.0f, y + base_off, 40.0f, tc, bsc + 0.06f, dtxt);
        }
        if (g->is_favorite) {
            draw_fitted_centered(540.0f, y + base_off + 1.0f, 30.0f, is_sel ? p->sel_txt : 0xFF33D7FFu, lsc + 0.08f, "*");
        }
    }

    if (g_filtered_count > lvis) {
        float bar_h = 396.0f;
        float thumb_h = bar_h * (float)lvis / (float)g_filtered_count;
        if (thumb_h < 22.0f) thumb_h = 22.0f;
        float max_scr = (float)(g_filtered_count - lvis);
        float thumb_y = 90.0f + (bar_h - thumb_h) * ((float)g_scroll / max_scr);
        vita2d_draw_rectangle(562, 90, 8, bar_h, p->panel_alt);
        vita2d_draw_rectangle(562, thumb_y, 8, thumb_h, p->accent);
    }
}

static void draw_inspector(const UiPalette *p)
{
    draw_box(584, 40, 372, 466, p->panel, p->border, p->border_light);
    vita2d_draw_rectangle(585, 41, 370, 22, p->header);
    uint32_t htc = (g_nexus_settings.theme == NEXUS_THEME_WB) ? 0xFF000000u : p->text;
    draw_fitted_left(592.0f, 58.0f, 356.0f, htc, 0.74f, "PREVIEW & AUDIT");

    if (g_filtered_count == 0) {
        return;
    }

    NexusGameEntry *g = &g_nexus_games[g_filtered[g_sel]];
    int has_bbl = nexus_bubble_supported(g);
    float cov_y = 66.0f;
    float cov_h = 236.0f;
    float bw = 344.0f;
    float bh = cov_h - 4.0f;

    draw_box(596, (int)cov_y, 348, (int)cov_h, 0xFF0D0E12u, p->border, p->border_light);
    if (g_cover_tex) {
        float tw = (float)vita2d_texture_get_width(g_cover_tex);
        float th = (float)vita2d_texture_get_height(g_cover_tex);
        float sx = bw / tw;
        float sy = bh / th;
        float sc = sx < sy ? sx : sy;
        float dw = tw * sc;
        float dh = th * sc;
        vita2d_draw_texture_scale(g_cover_tex, 598.0f + (bw - dw) * 0.5f, cov_y + 2.0f + (bh - dh) * 0.5f, sc, sc);
    } else {
        draw_fitted_centered(596.0f, cov_y + cov_h * 0.53f, 348.0f, 0xFF7D8590u, ui_insp_scale() + 0.1f, nexus_tr(STR_COVER_NONE));
    }

    float y = 350.0f;
    if (has_bbl) {
        draw_box(596, 308, 172, 24, 0xFFE0E0E0u, p->border, p->border_light);
        draw_fitted_centered(596.0f, 325.0f, 172.0f, 0xFF000000u, ui_insp_scale(), nexus_tr(STR_DOWNLOAD_COVER));

        char btid[16] = {0};
        int inst = nexus_bubble_is_installed(g, btid, sizeof(btid));
        draw_box(772, 308, 172, 24, 0xFFE0E0E0u, inst ? p->ok : p->accent, inst ? p->ok : p->border_light);
        char blbl[64];
        snprintf(blbl, sizeof(blbl), "%s", nexus_tr(STR_BUBBLE_BTN));
        if (inst) {
            char withid[64];
            snprintf(withid, sizeof(withid), "%s [%s]", nexus_tr(STR_BUBBLE_BTN), btid);
            if (g_pgf && (float)nexus_font_width(g_pgf, ui_insp_scale(), withid) <= 166.0f)
                snprintf(blbl, sizeof(blbl), "%s", withid);
        }
        draw_fitted_centered(772.0f, 325.0f, 172.0f, 0xFF000000u, ui_insp_scale(), blbl);
    } else {
        draw_box(596, 308, 348, 24, 0xFFE0E0E0u, p->border, p->border_light);
        draw_fitted_centered(596.0f, 325.0f, 348.0f, 0xFF000000u, ui_insp_scale(), nexus_tr(STR_DOWNLOAD_COVER));
    }

    NexusHardwareCfg hw;
    if (!nexus_load_game_profile(g->clean_key, &hw)) {
        nexus_hw_apply_preset(&hw, g->preset_hint);
        if (g->format == NEXUS_FMT_WHDLOAD || g->format == NEXUS_FMT_LHA || g->format == NEXUS_FMT_HDF) {
            hw.jit_enable = g_nexus_settings.global_hw.jit_enable;
            hw.z3_mb = g_nexus_settings.global_hw.z3_mb;
            hw.rtg_mb = g_nexus_settings.global_hw.rtg_mb;
        }
    }

    float isc = ui_insp_scale();
    float lstep = 16.5f + (float)ui_fsize_idx() * 1.2f;
    char line[128];
    fit_truncate_text(g->title, line, sizeof(line), isc + 0.06f, 340.0f);
    nexus_font_draw(g_pgf, 600, (int)y, p->accent, isc + 0.06f, line); y += lstep + 3.0f;

    if (y <= 448.0f) {
        snprintf(line, sizeof(line), "%s: %s", nexus_tr(STR_AUDIT_PROFILE), nexus_format_tag(g->format));
        draw_fitted_left(600.0f, y, 344.0f, p->text, isc, line); y += lstep;
    }
    if (y <= 448.0f) {
        snprintf(line, sizeof(line), "%s: %d %s", nexus_tr(STR_AUDIT_CPU), hw.cpu_model, hw.jit_enable ? "JIT" : "");
        draw_fitted_left(600.0f, y, 344.0f, p->text, isc, line); y += lstep;
    }
    if (y <= 448.0f) {
        snprintf(line, sizeof(line), "%s: %dK C / %dM Z3 / %dM RTG", nexus_tr(STR_AUDIT_RAM), hw.chip_kb, hw.z3_mb, hw.rtg_mb);
        draw_fitted_left(600.0f, y, 344.0f, p->text_dim, isc - 0.04f, line); y += lstep;
    }
    int kick_ok = nexus_kick_ok_for_game(g, &hw);
    if (y <= 448.0f) {
        snprintf(line, sizeof(line), "%s: %s", nexus_tr(STR_AUDIT_KICK), kick_ok ? nexus_tr(STR_READY) : nexus_tr(STR_MISSING));
        draw_fitted_left(600.0f, y, 344.0f, kick_ok ? p->ok : p->bad, isc, line); y += lstep;
    }
    if (y <= 448.0f && (g->format == NEXUS_FMT_WHDLOAD || g->format == NEXUS_FMT_LHA)) {
        int whd_ok = nexus_whdload_has_sys() && nexus_whdload_has_skick();
        snprintf(line, sizeof(line), "%s: %s", nexus_tr(STR_AUDIT_WHD), whd_ok ? nexus_tr(STR_READY) : nexus_tr(STR_MISSING));
        draw_fitted_left(600.0f, y, 344.0f, whd_ok ? p->ok : p->bad, isc, line); y += lstep;
    } else if (y <= 448.0f && g->format == NEXUS_FMT_HDF) {
        snprintf(line, sizeof(line), "HDF: %s", g->is_rdb_hdf ? "RDB Auto" : "Single-Part");
        draw_fitted_left(600.0f, y, 344.0f, p->ok, isc, line); y += lstep;
    } else if (y <= 448.0f && g->format == NEXUS_FMT_IPF) {
        draw_fitted_left(600.0f, y, 344.0f, p->ok, isc, "IPF: SPS CAPSImg Ready");
        y += lstep;
    }

    if (y <= 448.0f) {
        char pt[32];
        nexus_format_playtime(g->play_seconds, pt, sizeof(pt));
        snprintf(line, sizeof(line), "%s: %s (%u)", nexus_tr(STR_AUDIT_PLAYTIME), pt, (unsigned)g->launch_count);
        draw_fitted_left(600.0f, y, 344.0f, (g->play_seconds > 0 || g->launch_count > 0) ? p->accent : p->text_dim, isc - 0.02f, line);
        y += lstep;
    }

    if (g->has_profile && y <= 448.0f) {
        draw_fitted_left(600.0f, y, 344.0f, p->accent, isc - 0.04f, "Profilo personalizzato attivo");
    }

    draw_box(596, 460, 348, 38, p->sel_bg, p->border, p->border_light);
    draw_fitted_centered(596.0f, 486.0f, 348.0f, p->sel_txt, 0.94f, nexus_tr(STR_PLAY));
}

static void draw_bottom_bar(const UiPalette *p)
{
    draw_box(0, 510, 960, 34, p->toolbar, p->border, p->border_light);
    uint32_t tc = (g_nexus_settings.theme == NEXUS_THEME_WB) ? 0xFF000000u : p->text;
    const NexusPsHintItem hints[9] = {
        { NEXUS_PS_CROSS, nexus_tr(STR_PLAY), 9.0f },
        { NEXUS_PS_SQUARE, nexus_tr(STR_FAVORITE), 9.0f },
        { NEXUS_PS_TRIANGLE, "Cover", 9.0f },
        { NEXUS_PS_CIRCLE, nexus_tr(STR_TB_OPTIONS), 9.0f },
        { NEXUS_PS_DPAD, "A-Z", 9.0f },
        { NEXUS_PS_L, "", 2.0f },
        { NEXUS_PS_R, "Cat", 9.0f },
        { NEXUS_PS_SELECT, "Cerca", 9.0f },
        { NEXUS_PS_START, nexus_tr(STR_TB_ABOUT), 0.0f }
    };
    nexus_draw_ps_hint_row(g_pgf, 8.0f, 952.0f, 518.0f, tc, 0.70f, hints, 9);
}

static void draw_oled_theme(const UiPalette *p, uint32_t now_ms)
{
    (void)now_ms;
    for (int r = 0; r < 18; r++) {
        float y = 22.0f + (float)r * 2.0f;
        float slant = -(float)r * 0.65f;
        uint32_t c1 = (r < 6) ? 0xFFEFE090u : ((r < 12) ? 0xFFFFB800u : 0xFFB67700u);
        uint32_t c2 = (r < 9) ? 0xFF96A800u : 0xFF6B7800u;
        vita2d_draw_rectangle(24.0f + slant, y, 22.0f, 2.0f, c1);
        vita2d_draw_rectangle(49.0f + slant, y, 10.0f, 2.0f, c2);
    }

    nexus_font_draw_fitted(g_pgf, 68, 49, 310.0f, 0, 0xFF4A3400u, 1.24f, "AMIGANEXUS");
    nexus_font_draw_fitted(g_pgf, 66, 47, 310.0f, 0, 0xFFE8F8FFu, 1.24f, "AMIGANEXUS");
    vita2d_draw_rectangle(388, 25, 68, 24, p->sel_bg);
    draw_fitted_centered(388.0f, 43.0f, 68.0f, 0xFFFFFFFFu, 0.76f, "v1.07");
    draw_fitted_left(66.0f, 70.0f, 390.0f, 0xFFA2B6CAu, 0.68f, "COMMODORE AMIGA EMULATOR  -  68K JIT");
    vita2d_draw_rectangle(14, 84, 446, 1, 0xFF223648u);

    int cat_ids[NEXUS_CAT_COUNT] = {
        STR_CAT_ALL, STR_CAT_FAVORITES, STR_CAT_RECENT, STR_CAT_WHDLOAD, STR_CAT_LHA,
        STR_CAT_FLOPPY, STR_CAT_HDF, STR_CAT_CD, STR_CAT_UAE, STR_CAT_SYSTEMS,
        STR_CAT_MOST_PLAYED
    };
    (void)cat_ids;
    char cat_lbl[64];
    snprintf(cat_lbl, sizeof(cat_lbl), "%s (%d)", category_label(g_category), g_filtered_count);
    vita2d_draw_rectangle(14, 90, 200, 24, 0xFF0C1219u);
    vita2d_draw_rectangle(14, 90, 4, 24, p->sel_bg);
    draw_fitted_left(24.0f, 108.0f, 184.0f, p->text, 0.68f, cat_lbl);

    char az_lbl[48];
    if (g_search[0])
        snprintf(az_lbl, sizeof(az_lbl), "[%s]", g_search);
    else if (g_az_filter == 0)
        snprintf(az_lbl, sizeof(az_lbl), "A-Z: ALL");
    else if (g_az_filter == 1)
        snprintf(az_lbl, sizeof(az_lbl), "A-Z: #");
    else
        snprintf(az_lbl, sizeof(az_lbl), "A-Z: %c", 'A' + g_az_filter - 2);
    vita2d_draw_rectangle(220, 90, 152, 24, 0xFF0C1219u);
    draw_fitted_centered(220.0f, 108.0f, 152.0f, p->accent, 0.68f, az_lbl);

    vita2d_draw_rectangle(378, 90, 82, 24, 0xFF101924u);
    draw_fitted_centered(378.0f, 108.0f, 82.0f, 0xFFFFFFFFu, 0.68f, "MENU");

    int lvis = ui_list_vis_rows();
    float rh = ui_list_row_h();
    float y0 = ui_list_top_y();
    float lsc = ui_list_scale();
    float base_off = rh * 0.68f;

    if (g_filtered_count == 0) {
        draw_fitted_left(24.0f, y0 + 40.0f, 420.0f, p->text_dim, lsc, nexus_tr(STR_NO_GAMES));
    } else {
        for (int r = 0; r < lvis; r++) {
            int idx = g_scroll + r;
            if (idx >= g_filtered_count)
                break;
            NexusGameEntry *g = &g_nexus_games[g_filtered[idx]];
            float y = y0 + (float)r * rh;
            float row_box_h = rh - 2.0f;
            int is_sel = (g_focus_zone == 0 && idx == g_sel);
            if (is_sel) {
                vita2d_draw_rectangle(14, y, 440, row_box_h, p->sel_bg);
                vita2d_draw_rectangle(14, y, 4, row_box_h, 0xFFC8E438u);
            }
            char tbuf[128];
            fit_truncate_text(g->title, tbuf, sizeof(tbuf), lsc, 358.0f);
            uint32_t tc = is_sel ? 0xFFFFFFFFu : 0xFFEAF0F6u;
            nexus_font_draw(g_pgf, 24, (int)(y + base_off), tc, lsc, tbuf);

            if (g->is_favorite)
                draw_fitted_centered(388.0f, y + base_off + 1.0f, 18.0f, is_sel ? 0xFFFFFFFFu : 0xFFFFE500u, lsc, "*");

            const char *tag = nexus_format_tag(g->format);
            float tscale = lsc > 0.84f ? 0.72f : (lsc * 0.82f);
            uint32_t tag_bg = is_sel ? 0xFF6B7800u : 0xFF131922u;
            float bh = row_box_h - 6.0f;
            if (bh < 16.0f) bh = 16.0f;
            if (bh > 24.0f) bh = 24.0f;
            float by = y + (row_box_h - bh) * 0.5f;
            vita2d_draw_rectangle(408, by, 42, bh, tag_bg);
            draw_fitted_centered(408.0f, by + bh * 0.73f, 42.0f, is_sel ? 0xFFFFFFFFu : p->text_dim, tscale, tag);
        }

        if (g_filtered_count > lvis) {
            float bar_h = ui_list_area_h();
            float thumb_h = bar_h * (float)lvis / (float)g_filtered_count;
            if (thumb_h < 22.0f) thumb_h = 22.0f;
            float max_scr = (float)(g_filtered_count - lvis);
            float thumb_y = y0 + (bar_h - thumb_h) * ((float)g_scroll / max_scr);
            vita2d_draw_rectangle(460, y0, 4, bar_h, 0xFF121820u);
            vita2d_draw_rectangle(460, thumb_y, 4, thumb_h, p->sel_bg);
        }
    }

    if (g_filtered_count > 0) {
        NexusGameEntry *g = &g_nexus_games[g_filtered[g_sel]];
        int has_bbl = nexus_bubble_supported(g);
        if (g_cover_tex) {
            float bw = 464.0f;
            float bh = 434.0f;
            float tw = (float)vita2d_texture_get_width(g_cover_tex);
            float th = (float)vita2d_texture_get_height(g_cover_tex);
            float sx = bw / tw;
            float sy = bh / th;
            float sc = sx < sy ? sx : sy;
            float dw = tw * sc;
            float dh = th * sc;
            vita2d_draw_texture_scale(g_cover_tex, 480.0f + (bw - dw) * 0.5f, 14.0f + (bh - dh) * 0.5f, sc, sc);
        } else {
            draw_box(478, 12, 468, 438, 0xFF06080Cu, 0xFF1B2430u, 0xFF253244u);
            draw_ring(712.0f, 180.0f, 44.0f, 2.0f, p->accent);
            draw_ring(712.0f, 180.0f, 28.0f, 1.5f, p->sel_bg);
            draw_fitted_centered(492.0f, 258.0f, 440.0f, p->text, 0.90f, g->title);
            draw_fitted_centered(492.0f, 288.0f, 440.0f, p->text_dim, 0.78f, nexus_tr(STR_COVER_NONE));
            draw_box(612, 310, 200, 30, 0xFF0E1620u, p->accent, p->accent);
            draw_fitted_centered(612.0f, 331.0f, 200.0f, 0xFFFFFFFFu, 0.74f, nexus_tr(STR_DOWNLOAD_COVER));
        }

        vita2d_draw_rectangle(478, 454, 468, 1, 0xFF1B2430u);

        NexusHardwareCfg hw;
        if (!nexus_load_game_profile(g->clean_key, &hw)) {
            nexus_hw_apply_preset(&hw, g->preset_hint);
            if (g->format == NEXUS_FMT_WHDLOAD || g->format == NEXUS_FMT_LHA || g->format == NEXUS_FMT_HDF) {
                hw.jit_enable = g_nexus_settings.global_hw.jit_enable;
                hw.z3_mb = g_nexus_settings.global_hw.z3_mb;
                hw.rtg_mb = g_nexus_settings.global_hw.rtg_mb;
            }
        }

        float info_w = has_bbl ? 264.0f : 358.0f;
        float isc = ui_insp_scale();
        char line1[128], line2[128], pt[32];
        fit_truncate_text(g->title, line1, sizeof(line1), isc + 0.04f, info_w);
        nexus_font_draw(g_pgf, 480, 472, 0xFFFFFFFFu, isc + 0.04f, line1);

        int kick_ok = nexus_kick_ok_for_game(g, &hw);
        nexus_format_playtime(g->play_seconds, pt, sizeof(pt));
        snprintf(line2, sizeof(line2), "%d%s | K:%s | %s (%u)", hw.cpu_model, hw.jit_enable ? " JIT" : "",
                 kick_ok ? "OK" : "--", pt, (unsigned)g->launch_count);
        fit_truncate_text(line2, line1, sizeof(line1), isc - 0.04f, info_w);
        nexus_font_draw(g_pgf, 480, 496, kick_ok ? 0xFFA2B6CAu : p->bad, isc - 0.04f, line1);

        if (has_bbl) {
            char btid[16] = {0};
            int inst = nexus_bubble_is_installed(g, btid, sizeof(btid));
            draw_box(754, 462, 88, 34, 0xFF0E141Cu, inst ? p->ok : p->accent, inst ? p->ok : p->accent);
            draw_fitted_centered(754.0f, 484.0f, 88.0f, inst ? p->ok : 0xFFFFFFFFu, 0.72f, inst ? btid : nexus_tr(STR_BUBBLE_BTN));
        }
        draw_box(848, 462, 98, 34, p->sel_bg, 0xFFC8E438u, 0xFFC8E438u);
        draw_fitted_centered(848.0f, 485.0f, 98.0f, 0xFFFFFFFFu, 0.86f, nexus_tr(STR_PLAY));
    }

    draw_box(14, 513, 50, 24, 0xFF0E131Au, 0xFF223040u, 0xFF223040u);
    draw_fitted_centered(14.0f, 530.0f, 50.0f, p->text, 0.64f, "HW");
    draw_box(68, 513, 58, 24, 0xFF0E131Au, 0xFF223040u, 0xFF223040u);
    draw_fitted_centered(68.0f, 530.0f, 58.0f, p->text, 0.64f, "WHD");
    draw_box(130, 513, 52, 24, 0xFF0E131Au, 0xFF223040u, 0xFF223040u);
    draw_fitted_centered(130.0f, 530.0f, 52.0f, p->text, 0.64f, "OPT");
    draw_box(186, 513, 58, 24, 0xFF0E131Au, p->sel_bg, p->sel_bg);
    draw_fitted_centered(186.0f, 530.0f, 58.0f, 0xFFFFFFFFu, 0.64f, "THEME");
    draw_box(248, 513, 52, 24, 0xFF0E131Au, p->accent, p->accent);
    draw_fitted_centered(248.0f, 530.0f, 52.0f, p->accent, 0.64f, "TAB+");
    draw_box(304, 513, 48, 24, 0xFF0E131Au, 0xFF223040u, 0xFF223040u);
    draw_fitted_centered(304.0f, 530.0f, 48.0f, p->text, 0.64f, "INFO");

    const NexusPsHintItem ohints[5] = {
        { NEXUS_PS_CROSS, nexus_tr(STR_PLAY), 8.0f },
        { NEXUS_PS_SQUARE, nexus_tr(STR_FAVORITE), 8.0f },
        { NEXUS_PS_TRIANGLE, "Cover", 8.0f },
        { NEXUS_PS_R, "Cat", 8.0f },
        { NEXUS_PS_SELECT, "Cerca", 0.0f }
    };
    nexus_draw_ps_hint_row(g_pgf, 358.0f, 946.0f, 518.0f, p->text_dim, 0.66f, ohints, 5);

    if (g_focus_zone == 2)
        draw_toolbar(p);
}

static const char *short_fname(const char *path, const char *fallback)
{
    if (!path || !path[0])
        return fallback;
    const char *sl = strrchr(path, '/');
    return sl ? (sl + 1) : path;
}

static void draw_modal_shell(const UiPalette *p, const char *title, float x, float y, float w, float h)
{
    vita2d_draw_rectangle(0, 0, 960, 544, 0x99000000u);
    draw_box(x, y, w, h, p->modal_bg, p->border, p->border_light);
    vita2d_draw_rectangle(x + 1, y + 1, w - 2, 34, p->modal_hdr);
    uint32_t tc = (g_nexus_settings.theme == NEXUS_THEME_WB) ? 0xFF000000u : 0xFFFFFFFFu;
    draw_fitted_left(x + 14.0f, y + 25.0f, w - 28.0f, tc, 0.90f, title);
}

static void draw_hw_modal(const UiPalette *p)
{
    draw_modal_shell(p, nexus_tr(STR_HW_TITLE), 110, 46, 740, 452);

    int has_game = (g_edit_game_idx >= 0 && g_edit_game_idx < g_nexus_game_count) ? 1 : 0;
    int has_prof = has_game ? nexus_has_game_profile(g_nexus_games[g_edit_game_idx].clean_key) : 0;
    char pbanner[192];
    if (has_game)
        snprintf(pbanner, sizeof(pbanner), "%s  -  %s", nexus_tr(has_prof ? STR_HW_PROF_ACTIVE : STR_HW_PROF_DEFAULT), g_nexus_games[g_edit_game_idx].title);
    else
        snprintf(pbanner, sizeof(pbanner), "%s", nexus_tr(STR_HW_PROF_DEFAULT));
    draw_fitted_left(130.0f, 96.0f, 700.0f, has_prof ? p->ok : p->accent, 0.72f, pbanner);

    const char *labels[42] = {
        nexus_tr(STR_HW_PRESET), nexus_tr(STR_HW_CPU), nexus_tr(STR_HW_FPU),
        nexus_tr(STR_HW_JIT), nexus_tr(STR_HW_JIT_CACHE), nexus_tr(STR_HW_CHIPSET),
        nexus_tr(STR_HW_VIDEO), nexus_tr(STR_HW_CHIP_RAM), nexus_tr(STR_HW_SLOW_RAM),
        nexus_tr(STR_HW_FAST_RAM), nexus_tr(STR_HW_Z3_RAM), nexus_tr(STR_HW_RTG_RAM),
        nexus_tr(STR_HW_FAST_COPPER), nexus_tr(STR_HW_IMMEDIATE_BLIT), nexus_tr(STR_HW_LINEDOUBLE),
        nexus_tr(STR_HW_BSDSOCKET), nexus_tr(STR_HW_SOUND_STEREO), nexus_tr(STR_HW_SOUND_FILTER),
        nexus_tr(STR_HW_SOUND_INTERP), nexus_tr(STR_HW_FLOPPY_SPEED), nexus_tr(STR_HW_FLOPPY_DRIVES),
        "Control Preset", nexus_tr(STR_OPT_UP_JUMP), nexus_tr(STR_OPT_FIRE1), nexus_tr(STR_OPT_FIRE2),
        nexus_tr(STR_OPT_SPACE_BTN),
        nexus_tr(STR_OPT_KEY_CROSS), nexus_tr(STR_OPT_KEY_CIRCLE), nexus_tr(STR_OPT_KEY_SQUARE),
        nexus_tr(STR_OPT_KEY_TRIANGLE), nexus_tr(STR_OPT_KEY_L), nexus_tr(STR_OPT_KEY_R),
        nexus_tr(STR_HW_HDF1), nexus_tr(STR_HW_HDF2), nexus_tr(STR_HW_HDF3), nexus_tr(STR_HW_HDF4),
        nexus_tr(STR_HW_KICK_OVERRIDE),
        nexus_tr(STR_HW_SAVE_GAME), nexus_tr(STR_HW_SAVE_GLOBAL), nexus_tr(STR_HW_CLEAR_GAME),
        nexus_tr(STR_CAT_MANAGE), nexus_tr(STR_BUBBLE_BTN)
    };
    static const char *const cs_names[] = { "OCS", "ECS", "AGA" };
    static const char *const sf_names[] = { "OFF", "A500", "A1200" };
    static const char *const si_names[] = { "None", "Anti", "Sinc", "RH" };

    int can_bbl = (has_game && nexus_bubble_supported(&g_nexus_games[g_edit_game_idx])) ? 1 : 0;
    int max_hw_rows = can_bbl ? 42 : 41;
    int mvis = ui_modal_vis_rows();
    float mrh = 342.0f / (float)mvis;
    float mlsc = ui_modal_lbl_scale();
    float mvsc = ui_modal_val_scale();
    float mbo = mrh * 0.66f;

    for (int r = 0; r < mvis; r++) {
        int idx = g_modal_scroll + r;
        if (idx >= max_hw_rows) break;
        float y = 108.0f + (float)r * mrh;
        int sel = (idx == g_modal_sel);
        if (sel) vita2d_draw_rectangle(124, y, 704, mrh - 3.0f, p->sel_bg);
        uint32_t tc = sel ? p->sel_txt : p->text;

        char val[128] = "";
        switch (idx) {
        case 0: snprintf(val, sizeof(val), "%s", nexus_preset_name(g_edit_hw.preset)); break;
        case 1: snprintf(val, sizeof(val), "%d", g_edit_hw.cpu_model); break;
        case 2: snprintf(val, sizeof(val), "%d", g_edit_hw.fpu_model); break;
        case 3: snprintf(val, sizeof(val), "%s", g_edit_hw.jit_enable ? nexus_tr(STR_ON) : nexus_tr(STR_OFF)); break;
        case 4: snprintf(val, sizeof(val), "%d KB", g_edit_hw.jit_cache_kb); break;
        case 5: snprintf(val, sizeof(val), "%s", cs_names[g_edit_hw.chipset % 3]); break;
        case 6: snprintf(val, sizeof(val), "%s", g_edit_hw.ntsc ? "NTSC 60Hz" : "PAL 50Hz"); break;
        case 7: snprintf(val, sizeof(val), "%d KB", g_edit_hw.chip_kb); break;
        case 8: snprintf(val, sizeof(val), "%d KB", g_edit_hw.bogo_kb); break;
        case 9: snprintf(val, sizeof(val), "%d MB", g_edit_hw.fast_mb); break;
        case 10: snprintf(val, sizeof(val), "%d MB", g_edit_hw.z3_mb); break;
        case 11: snprintf(val, sizeof(val), "%d MB", g_edit_hw.rtg_mb); break;
        case 12: snprintf(val, sizeof(val), "%s", g_edit_hw.fast_copper ? nexus_tr(STR_ON) : nexus_tr(STR_OFF)); break;
        case 13: snprintf(val, sizeof(val), "%s", g_edit_hw.immediate_blits ? nexus_tr(STR_ON) : nexus_tr(STR_OFF)); break;
        case 14: snprintf(val, sizeof(val), "%s", g_edit_hw.line_doubling ? nexus_tr(STR_ON) : nexus_tr(STR_OFF)); break;
        case 15: snprintf(val, sizeof(val), "%s", g_edit_hw.bsdsocket ? nexus_tr(STR_ON) : nexus_tr(STR_OFF)); break;
        case 16: snprintf(val, sizeof(val), "%s", g_edit_hw.sound_stereo ? "Stereo" : "Mono"); break;
        case 17: snprintf(val, sizeof(val), "%s", sf_names[g_edit_hw.sound_filter % 3]); break;
        case 18: snprintf(val, sizeof(val), "%s", si_names[g_edit_hw.sound_interp % 4]); break;
        case 19: snprintf(val, sizeof(val), "%d%%", g_edit_hw.floppy_speed); break;
        case 20: snprintf(val, sizeof(val), "%d (DF0%s)", g_edit_hw.floppy_drives, g_edit_hw.floppy_drives > 1 ? (g_edit_hw.floppy_drives == 2 ? "-DF1" : (g_edit_hw.floppy_drives == 3 ? "-DF2" : "-DF3")) : ""); break;
        case 21: {
            int all_inh = (g_edit_hw.map_fire1 < 0 && g_edit_hw.map_up_jump < 0 && g_edit_hw.map_fire2 < 0 && g_edit_hw.map_space < 0);
            for (int k = 0; k < NEXUS_KEYMAP_BUTTONS && all_inh; k++) {
                if (g_edit_hw.map_keys[k] >= 0)
                    all_inh = 0;
            }
            if (all_inh)
                snprintf(val, sizeof(val), "Global");
            else {
                int pr = nexus_detect_ctrl_preset(
                    g_edit_hw.map_fire1 >= 0 ? g_edit_hw.map_fire1 : g_nexus_settings.map_fire1,
                    g_edit_hw.map_fire2 >= 0 ? g_edit_hw.map_fire2 : g_nexus_settings.map_fire2,
                    g_edit_hw.map_up_jump >= 0 ? g_edit_hw.map_up_jump : g_nexus_settings.map_up_jump,
                    g_edit_hw.map_space >= 0 ? g_edit_hw.map_space : g_nexus_settings.map_space);
                snprintf(val, sizeof(val), "%s", ctrl_preset_label(pr));
            }
            break;
        }
        case 22: snprintf(val, sizeof(val), "%s", btn_name(g_edit_hw.map_up_jump)); break;
        case 23: snprintf(val, sizeof(val), "%s", btn_name(g_edit_hw.map_fire1)); break;
        case 24: snprintf(val, sizeof(val), "%s", btn_name(g_edit_hw.map_fire2)); break;
        case 25: snprintf(val, sizeof(val), "%s", btn_name(g_edit_hw.map_space)); break;
        case 26:
        case 27:
        case 28:
        case 29:
        case 30:
        case 31:
            snprintf(val, sizeof(val), "%s", key_name(g_edit_hw.map_keys[idx - 26]));
            break;
        case 32:
        case 33:
        case 34:
        case 35: {
            int hs = idx - 32;
            if (hs == 0 && has_game && g_nexus_games[g_edit_game_idx].format == NEXUS_FMT_HDF)
                snprintf(val, sizeof(val), "[Game] %s", short_fname(g_nexus_games[g_edit_game_idx].primary_path, "HDF"));
            else
                snprintf(val, sizeof(val), "%s", short_fname(g_edit_hw.hdf_slots[hs], nexus_tr(STR_SLOT_EMPTY)));
            break;
        }
        case 36: snprintf(val, sizeof(val), "%s", g_edit_hw.kick_override[0] ? short_fname(g_edit_hw.kick_override, nexus_tr(STR_AUTO)) : nexus_tr(STR_AUTO)); break;
        case 41: {
            char btid[16] = {0};
            if (has_game && nexus_bubble_is_installed(&g_nexus_games[g_edit_game_idx], btid, sizeof(btid)))
                snprintf(val, sizeof(val), "%s", btid);
            else
                snprintf(val, sizeof(val), ">>>");
            break;
        }
        default: snprintf(val, sizeof(val), ">>>"); break;
        }
        float vw = draw_fitted_right(818.0f, y + mbo, 300.0f, tc, mvsc, val);
        char lbuf[128];
        fit_truncate_text(labels[idx], lbuf, sizeof(lbuf), mlsc, 818.0f - vw - 20.0f - 134.0f);
        nexus_font_draw(g_pgf, 134, (int)(y + mbo), tc, mlsc, lbuf);
    }

    if (max_hw_rows > mvis) {
        float bar_h = 342.0f;
        float thumb_h = bar_h * (float)mvis / (float)max_hw_rows;
        float max_scr = (float)(max_hw_rows - mvis);
        float thumb_y = 108.0f + (bar_h - thumb_h) * ((float)g_modal_scroll / max_scr);
        vita2d_draw_rectangle(834, 108, 6, bar_h, p->panel);
        vita2d_draw_rectangle(834, thumb_y, 6, thumb_h, p->accent);
    }

    const NexusPsHintItem hints[3] = {
        { NEXUS_PS_DPAD, "Nav", 0.0f },
        { NEXUS_PS_CROSS, nexus_tr(STR_APPLY), 0.0f },
        { NEXUS_PS_CIRCLE, nexus_tr(STR_CLOSE), 0.0f }
    };
    nexus_draw_ps_hint_row(g_pgf, 130.0f, 834.0f, 464.0f, p->text, 0.74f, hints, 3);
}

static void draw_opt_modal(const UiPalette *p)
{
    draw_modal_shell(p, nexus_tr(STR_OPT_TITLE), 110, 46, 740, 452);

    const char *labels[46] = {
        nexus_tr(STR_OPT_LANGUAGE), nexus_tr(STR_OPT_THEME), nexus_tr(STR_OPT_FONT_TYPE),
        nexus_tr(STR_OPT_FONT_SIZE), nexus_tr(STR_OPT_CUSTOM_FONT), nexus_tr(STR_OPT_SORT),
        nexus_tr(STR_OPT_PICTURE),
        nexus_tr(STR_OPT_FILTER), nexus_tr(STR_OPT_SCANLINES), nexus_tr(STR_OPT_LEDS),
        nexus_tr(STR_OPT_FPS), nexus_tr(STR_OPT_FLOPPY_SOUND), nexus_tr(STR_OPT_MASTER_VOL),
        nexus_tr(STR_OPT_FLOPPY_VOL), nexus_tr(STR_OPT_TURBO_MODE), nexus_tr(STR_OPT_TOUCH_MOUSE),
        nexus_tr(STR_OPT_REAR_TOUCH), nexus_tr(STR_OPT_MOUSE_SENS), nexus_tr(STR_OPT_JOY_SWAP),
        nexus_tr(STR_OPT_P2_MODE), nexus_tr(STR_OPT_AUTOFIRE), nexus_tr(STR_OPT_AUTOFIRE_SPD),
        nexus_tr(STR_OPT_VKBD_THEME), nexus_tr(STR_OPT_VKBD_LANG), nexus_tr(STR_OPT_VKBD_MOD),
        "Control Preset",
        nexus_tr(STR_OPT_FIRE1), nexus_tr(STR_OPT_FIRE2), nexus_tr(STR_OPT_UP_JUMP),
        nexus_tr(STR_OPT_SPACE_BTN), nexus_tr(STR_OPT_MOUSE_L), nexus_tr(STR_OPT_MOUSE_R),
        nexus_tr(STR_OPT_KEY_CROSS), nexus_tr(STR_OPT_KEY_CIRCLE), nexus_tr(STR_OPT_KEY_SQUARE),
        nexus_tr(STR_OPT_KEY_TRIANGLE), nexus_tr(STR_OPT_KEY_L), nexus_tr(STR_OPT_KEY_R),
        nexus_tr(STR_OPT_DISK_CREATOR), nexus_tr(STR_CAT_MANAGE), nexus_tr(STR_OPT_KICKS_AUDIT),
        nexus_tr(STR_OPT_CUSTOM_DIR), nexus_tr(STR_OPT_KICK_DIR), nexus_tr(STR_OPT_RESCAN),
        nexus_tr(STR_OPT_AUTOSAVE_EXIT), nexus_tr(STR_OPT_QUIT_LIVEAREA)
    };
    int mvis = ui_modal_vis_rows();
    float mrh = ui_modal_row_h();
    float mlsc = ui_modal_lbl_scale();
    float mvsc = ui_modal_val_scale();
    float mbo = mrh * 0.66f;

    for (int r = 0; r < mvis; r++) {
        int idx = g_modal_scroll + r;
        if (idx >= 46) break;
        float y = 88.0f + (float)r * mrh;
        int sel = (idx == g_modal_sel);
        if (sel) vita2d_draw_rectangle(124, y, 704, mrh - 3.0f, p->sel_bg);
        uint32_t tc = sel ? p->sel_txt : p->text;

        char val[128] = "";
        switch (idx) {
        case 0: snprintf(val, sizeof(val), "%s", nexus_lang_name(g_nexus_settings.language)); break;
        case 1: snprintf(val, sizeof(val), "%s", nexus_tr(g_nexus_settings.theme == NEXUS_THEME_OLED ? STR_THEME_OLED : (STR_THEME_DARK + g_nexus_settings.theme))); break;
        case 2: snprintf(val, sizeof(val), "%s", font_type_label(g_nexus_settings.font_id)); break;
        case 3: snprintf(val, sizeof(val), "%s", font_size_label(g_nexus_settings.font_size)); break;
        case 4: {
            const char *cf = g_nexus_settings.custom_font_path;
            if (cf[0]) {
                const char *sl = strrchr(cf, '/');
                snprintf(val, sizeof(val), "%s", sl ? sl + 1 : cf);
            } else {
                snprintf(val, sizeof(val), "%s", NEXUS_FONTS_DIR);
            }
            break;
        }
        case 5: snprintf(val, sizeof(val), "%s", sort_mode_label(g_nexus_settings.lib_sort)); break;
        case 6: snprintf(val, sizeof(val), "%s", nexus_tr(STR_PIC_AUTO43 + g_nexus_settings.picture_mode)); break;
        case 7: snprintf(val, sizeof(val), "%s", nexus_tr(STR_FILT_SHARP + g_nexus_settings.filter_mode)); break;
        case 8: snprintf(val, sizeof(val), "%s", nexus_tr(STR_SCAN_OFF + g_nexus_settings.scanlines)); break;
        case 9: snprintf(val, sizeof(val), "%s", g_nexus_settings.show_leds ? nexus_tr(STR_ON) : nexus_tr(STR_OFF)); break;
        case 10: snprintf(val, sizeof(val), "%s", g_nexus_settings.show_fps ? nexus_tr(STR_ON) : nexus_tr(STR_OFF)); break;
        case 11: snprintf(val, sizeof(val), "%s", g_nexus_settings.floppy_sound ? nexus_tr(STR_ON) : nexus_tr(STR_OFF)); break;
        case 12: snprintf(val, sizeof(val), "%d%%", g_nexus_settings.master_vol); break;
        case 13: snprintf(val, sizeof(val), "%d%%", g_nexus_settings.floppy_vol); break;
        case 14: snprintf(val, sizeof(val), "%s", g_nexus_settings.turbo_default ? nexus_tr(STR_ON) : nexus_tr(STR_OFF)); break;
        case 15: snprintf(val, sizeof(val), "%s", g_nexus_settings.touch_mouse ? nexus_tr(STR_ON) : nexus_tr(STR_OFF)); break;
        case 16: snprintf(val, sizeof(val), "%s", g_nexus_settings.rear_touch ? nexus_tr(STR_ON) : nexus_tr(STR_OFF)); break;
        case 17: snprintf(val, sizeof(val), "%s", mouse_sens_label(g_nexus_settings.mouse_sens)); break;
        case 18: snprintf(val, sizeof(val), "%s", g_nexus_settings.joy_swap ? nexus_tr(STR_ON) : nexus_tr(STR_OFF)); break;
        case 19: snprintf(val, sizeof(val), "%s", p2_mode_label(g_nexus_settings.p2_mode)); break;
        case 20: snprintf(val, sizeof(val), "%s", autofire_mode_label(g_nexus_settings.autofire_mode)); break;
        case 21: snprintf(val, sizeof(val), "%s", autofire_spd_label(g_nexus_settings.autofire_speed)); break;
        case 22: snprintf(val, sizeof(val), "%s", nexus_tr(STR_VKBD_THEME_A500 + g_nexus_settings.vkbd_theme)); break;
        case 23: snprintf(val, sizeof(val), "%s", nexus_lang_name(g_nexus_settings.vkbd_lang)); break;
        case 24: snprintf(val, sizeof(val), "%s", nexus_tr(g_nexus_settings.vkbd_mod_hold ? STR_VKBD_MOD_HOLD : STR_VKBD_MOD_LOCK)); break;
        case 25: {
            int pr = nexus_detect_ctrl_preset(g_nexus_settings.map_fire1, g_nexus_settings.map_fire2, g_nexus_settings.map_up_jump, g_nexus_settings.map_space);
            snprintf(val, sizeof(val), "%s", ctrl_preset_label(pr));
            break;
        }
        case 26: snprintf(val, sizeof(val), "%s", btn_name(g_nexus_settings.map_fire1)); break;
        case 27: snprintf(val, sizeof(val), "%s", btn_name(g_nexus_settings.map_fire2)); break;
        case 28: snprintf(val, sizeof(val), "%s", btn_name(g_nexus_settings.map_up_jump)); break;
        case 29: snprintf(val, sizeof(val), "%s", btn_name(g_nexus_settings.map_space)); break;
        case 30: snprintf(val, sizeof(val), "%s", btn_name(g_nexus_settings.map_mouse_l)); break;
        case 31: snprintf(val, sizeof(val), "%s", btn_name(g_nexus_settings.map_mouse_r)); break;
        case 32: snprintf(val, sizeof(val), "%s", key_name(g_nexus_settings.map_keys[0])); break;
        case 33: snprintf(val, sizeof(val), "%s", key_name(g_nexus_settings.map_keys[1])); break;
        case 34: snprintf(val, sizeof(val), "%s", key_name(g_nexus_settings.map_keys[2])); break;
        case 35: snprintf(val, sizeof(val), "%s", key_name(g_nexus_settings.map_keys[3])); break;
        case 36: snprintf(val, sizeof(val), "%s", key_name(g_nexus_settings.map_keys[4])); break;
        case 37: snprintf(val, sizeof(val), "%s", key_name(g_nexus_settings.map_keys[5])); break;
        case 41: snprintf(val, sizeof(val), "%s", g_nexus_settings.custom_games_dir); break;
        case 42: snprintf(val, sizeof(val), "%s", g_nexus_settings.custom_kick_dir); break;
        case 44: snprintf(val, sizeof(val), "%s", g_nexus_settings.autosave_exit ? nexus_tr(STR_ON) : nexus_tr(STR_OFF)); break;
        default: snprintf(val, sizeof(val), ">>>"); break;
        }
        float vw = draw_fitted_right(818.0f, y + mbo, 310.0f, tc, mvsc, val);
        char lbuf[128];
        fit_truncate_text(labels[idx], lbuf, sizeof(lbuf), mlsc, 818.0f - vw - 20.0f - 134.0f);
        nexus_font_draw(g_pgf, 134, (int)(y + mbo), tc, mlsc, lbuf);
    }

    if (46 > mvis) {
        float bar_h = 363.0f;
        float thumb_h = bar_h * (float)mvis / 46.0f;
        float max_scr = (float)(46 - mvis);
        float thumb_y = 88.0f + (bar_h - thumb_h) * ((float)g_modal_scroll / max_scr);
        vita2d_draw_rectangle(834, 88, 6, bar_h, p->panel);
        vita2d_draw_rectangle(834, thumb_y, 6, thumb_h, p->accent);
    }

    const NexusPsHintItem hints[3] = {
        { NEXUS_PS_DPAD, "Nav", 0.0f },
        { NEXUS_PS_CROSS, nexus_tr(STR_APPLY), 0.0f },
        { NEXUS_PS_CIRCLE, nexus_tr(STR_CLOSE), 0.0f }
    };
    nexus_draw_ps_hint_row(g_pgf, 130.0f, 834.0f, 464.0f, p->text, 0.74f, hints, 3);
}

static void draw_disk_create_modal(const UiPalette *p)
{
    draw_modal_shell(p, nexus_tr(STR_DISK_TITLE), 180, 108, 600, 328);

    const char *labels[4] = {
        nexus_tr(STR_DISK_TYPE),
        nexus_tr(STR_DISK_SIZE),
        nexus_tr(STR_DISK_NAME),
        nexus_tr(STR_DISK_CREATE_BTN)
    };
    char dest_hint[160];
    snprintf(dest_hint, sizeof(dest_hint), "Dest: %s/%s/", NEXUS_GAMES_DIR, g_dc_type == 0 ? "floppy" : "hdf");
    draw_fitted_left(204.0f, 404.0f, 552.0f, p->text_dim, 0.70f, dest_hint);

    for (int i = 0; i < 4; i++) {
        float y = 166.0f + (float)i * 50.0f;
        int sel = (i == g_modal_sel);
        uint32_t bg = sel ? p->sel_bg : (i == 3 ? p->panel_alt : p->panel);
        draw_box(196, (int)y, 568, 42, bg, sel ? p->accent : p->border, p->border_light);
        uint32_t tc = sel ? p->sel_txt : (i == 3 ? p->accent : p->text);

        char val[96] = "";
        if (i == 0)
            snprintf(val, sizeof(val), "%s", g_dc_type == 0 ? ".ADF Floppy (AmigaDOS)" : ".HDF Hard Disk");
        else if (i == 1)
            snprintf(val, sizeof(val), "%s", g_dc_type == 0 ? "880 KB (OFS Boot)" : (g_dc_size_idx == 0 ? "10 MB" : (g_dc_size_idx == 1 ? "20 MB" : (g_dc_size_idx == 2 ? "32 MB" : "40 MB"))));
        else if (i == 2)
            snprintf(val, sizeof(val), "%s.%s", g_dc_name, g_dc_type == 0 ? "adf" : "hdf");
        else
            snprintf(val, sizeof(val), ">>>");

        float vw = draw_fitted_right(748.0f, y + 27.0f, 260.0f, tc, 0.80f, val);
        draw_fitted_left(212.0f, y + 27.0f, 748.0f - vw - 16.0f - 212.0f, tc, 0.82f, labels[i]);
    }

    const NexusPsHintItem hints[3] = {
        { NEXUS_PS_DPAD, "Nav / +/-", 0.0f },
        { NEXUS_PS_CROSS, nexus_tr(STR_APPLY), 0.0f },
        { NEXUS_PS_CIRCLE, nexus_tr(STR_CLOSE), 0.0f }
    };
    nexus_draw_ps_hint_row(g_pgf, 200.0f, 760.0f, 418.0f, p->text, 0.72f, hints, 3);
}

static const char *kick_kind_label(int kind)
{
    switch (kind) {
    case NEXUS_KICK_A500_12: return "KS 1.2 A500";
    case NEXUS_KICK_A500_13: return "KS 1.3 A500";
    case NEXUS_KICK_A600_205: return "KS 2.0/3.1 ECS";
    case NEXUS_KICK_A1200_30: return "KS 3.0 A1200";
    case NEXUS_KICK_A1200_31: return "KS 3.1 A1200";
    case NEXUS_KICK_A4000_31: return "KS 3.1 A4000";
    case NEXUS_KICK_CD32: return "CD32 ROM";
    case NEXUS_KICK_CD32_EXT: return "CD32 EXT";
    case NEXUS_KICK_CDTV_EXT: return "CDTV EXT";
    default: return "Custom ROM";
    }
}

static int kick_is_openkick_name(const char *s)
{
    if (!s)
        return 0;
    char lo[128];
    size_t i = 0;
    while (s[i] && i + 1 < sizeof(lo)) {
        char c = s[i];
        lo[i] = (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
        i++;
    }
    lo[i] = '\0';
    return strstr(lo, "openkick") != NULL;
}

static int is_openkick_md5(const char *md5_hex)
{
    if (!md5_hex || !md5_hex[0])
        return 0;
    return !strcasecmp(md5_hex, "14eee27eb9137e03ba9b654570c662ee") ||
           !strcasecmp(md5_hex, "ea2b8e4de1594f8ae5d67922d4009e96") ||
           !strcasecmp(md5_hex, "10629857491190d484e33520d32ff377") ||
           !strcasecmp(md5_hex, "24e656d00aaad5ce4e79b6cbd5a036de") ||
           !strcasecmp(md5_hex, "4cbfda4ebe4218d9a660bbfc8cdbf2a7");
}

static void draw_kicks_modal(const UiPalette *p)
{
    draw_modal_shell(p, nexus_tr(STR_KICKS_TITLE), 90, 44, 780, 456);
    char hdr[192];
    snprintf(hdr, sizeof(hdr), "ROMs: %d  |  OpenKick: %s  |  %s",
             g_nexus_kick_count,
             nexus_whdload_has_openkick() ? nexus_tr(STR_READY) : nexus_tr(STR_MISSING),
             g_nexus_settings.custom_kick_dir[0] ? g_nexus_settings.custom_kick_dir : NEXUS_KICK_DIR);
    draw_fitted_left(110.0f, 95.0f, 740.0f, g_nexus_kick_count > 0 ? p->ok : p->bad, 0.72f, hdr);

    int total = g_nexus_kick_count;
    int mvis = ui_modal_vis_rows();
    float mrh = 340.0f / (float)mvis;
    float mlsc = ui_modal_lbl_scale();
    float mvsc = ui_modal_val_scale() - 0.04f;
    float mbo = mrh * 0.66f;

    if (total <= 0) {
        draw_fitted_centered(110.0f, 260.0f, 740.0f, p->text_dim, 0.84f, nexus_tr(STR_KICKS_NONE));
    } else {
        for (int r = 0; r < mvis; r++) {
            int idx = g_modal_scroll + r;
            if (idx >= total)
                break;
            float y = 108.0f + (float)r * mrh;
            int sel = (idx == g_modal_sel);
            if (sel)
                vita2d_draw_rectangle(106, y, 732, mrh - 3.0f, p->sel_bg);
            const NexusKickEntry *k = &g_nexus_kicks[idx];
            int ok_tag = is_openkick_md5(k->md5) || kick_is_openkick_name(k->filename);
            uint32_t tc = sel ? p->sel_txt : (ok_tag ? p->ok : p->text);
            char md8[10];
            snprintf(md8, sizeof(md8), "%.8s", k->md5[0] ? k->md5 : "--------");
            char right[96];
            snprintf(right, sizeof(right), "%s%s | %uKB | %s",
                     ok_tag ? "[OpenKick] " : "",
                     kick_kind_label(k->kind),
                     (unsigned)(k->size / 1024u),
                     md8);
            float vw = draw_fitted_right(832.0f, y + mbo, 380.0f, sel ? p->sel_txt : p->text_dim, mvsc, right);
            char lbuf[160];
            fit_truncate_text(k->filename, lbuf, sizeof(lbuf), mlsc, 832.0f - vw - 20.0f - 114.0f);
            nexus_font_draw(g_pgf, 114, (int)(y + mbo), tc, mlsc, lbuf);
        }
        if (total > mvis) {
            float bar_h = 340.0f;
            float thumb_h = bar_h * (float)mvis / (float)total;
            if (thumb_h < 18.0f) thumb_h = 18.0f;
            float max_scr = (float)(total - mvis);
            float thumb_y = 108.0f + (bar_h - thumb_h) * ((float)g_modal_scroll / max_scr);
            vita2d_draw_rectangle(846, 108, 6, bar_h, p->panel);
            vita2d_draw_rectangle(846, thumb_y, 6, thumb_h, p->accent);
        }
    }

    const NexusPsHintItem khints[3] = {
        { NEXUS_PS_TRIANGLE, nexus_tr(STR_OPT_RESCAN), 0.0f },
        { NEXUS_PS_SQUARE, nexus_tr(STR_WHD_DL_OKICK), 0.0f },
        { NEXUS_PS_CIRCLE, nexus_tr(STR_CLOSE), 0.0f }
    };
    nexus_draw_ps_hint_row(g_pgf, 110.0f, 846.0f, 466.0f, p->text, 0.72f, khints, 3);
}

static void draw_whd_modal(const UiPalette *p)
{
    draw_modal_shell(p, nexus_tr(STR_WHD_TITLE), 150, 70, 660, 404);
    draw_fitted_left(174.0f, 124.0f, 612.0f, p->text_dim, 0.76f, nexus_tr(STR_WHD_DESC));

    char s1[96], s2[96], s3[96];
    snprintf(s1, sizeof(s1), "%s: %s", nexus_tr(STR_WHD_STATUS_SYS), nexus_whdload_has_sys() ? nexus_tr(STR_READY) : nexus_tr(STR_MISSING));
    snprintf(s2, sizeof(s2), "%s: %s", nexus_tr(STR_WHD_STATUS_SKICK), nexus_whdload_has_skick() ? nexus_tr(STR_READY) : nexus_tr(STR_MISSING));
    snprintf(s3, sizeof(s3), "%s: %s", nexus_tr(STR_WHD_STATUS_OKICK), nexus_whdload_has_openkick() ? nexus_tr(STR_READY) : nexus_tr(STR_MISSING));
    draw_fitted_left(174.0f, 150.0f, 612.0f, nexus_whdload_has_sys() ? p->ok : p->bad, 0.78f, s1);
    draw_fitted_left(174.0f, 174.0f, 612.0f, nexus_whdload_has_skick() ? p->ok : p->bad, 0.78f, s2);
    draw_fitted_left(174.0f, 198.0f, 612.0f, nexus_whdload_has_openkick() ? p->ok : p->text_dim, 0.78f, s3);

    const char *btns[5] = {
        nexus_tr(STR_WHD_DL_ALL),
        nexus_tr(STR_WHD_DL_WHD),
        nexus_tr(STR_WHD_DL_SKICK),
        nexus_tr(STR_WHD_DL_OKICK),
        g_dl_running ? nexus_tr(STR_CANCEL) : nexus_tr(STR_CLOSE)
    };
    for (int i = 0; i < 5; i++) {
        float y = 212.0f + (float)i * 34.0f;
        int sel = (i == g_modal_sel);
        draw_box(174, y, 612, 30, sel ? p->sel_bg : p->toolbar_btn, p->border, p->border_light);
        draw_fitted_left(192.0f, y + 21.0f, 578.0f, sel ? p->sel_txt : p->text, 0.78f, btns[i]);
    }

    if (g_dl_running) {
        vita2d_draw_rectangle(174, 394, 612, 18, 0xFF101318u);
        int bw = (g_dl_pct > 0 && g_dl_pct <= 100) ? (612 * g_dl_pct / 100) : 96;
        vita2d_draw_rectangle(174, 394, (float)bw, 18, 0xFF22BBFFu);
        char prog[128];
        snprintf(prog, sizeof(prog), "%s  %d/%d KB (%d%%)", g_dl_stage, (int)g_dl_done_kb, (int)g_dl_tot_kb, (int)g_dl_pct);
        draw_fitted_left(174.0f, 432.0f, 612.0f, p->text, 0.74f, prog);
    }

    const NexusPsHintItem whints[2] = {
        { NEXUS_PS_CROSS, nexus_tr(STR_APPLY), 0.0f },
        { NEXUS_PS_CIRCLE, nexus_tr(STR_CLOSE), 0.0f }
    };
    nexus_draw_ps_hint_row(g_pgf, 174.0f, 786.0f, 456.0f, p->text, 0.72f, whints, 2);
}

static void draw_ftp_modal(const UiPalette *p)
{
    draw_modal_shell(p, nexus_tr(STR_FTP_TITLE), 190, 126, 580, 290);
    draw_fitted_left(214.0f, 186.0f, 532.0f, p->text_dim, 0.80f, nexus_tr(STR_FTP_DESC));
    int run = nexus_ftp_is_running();
    draw_fitted_left(214.0f, 224.0f, 532.0f, run ? p->ok : p->text, 0.92f, run ? nexus_tr(STR_FTP_RUNNING) : nexus_tr(STR_FTP_STOPPED));
    if (nexus_ftp_status()[0]) {
        draw_fitted_left(214.0f, 258.0f, 532.0f, p->accent, 0.88f, nexus_ftp_status());
    }
    draw_box(214, 292, 532, 42, p->sel_bg, p->border, p->border_light);
    const char *bl = run ? nexus_tr(STR_FTP_STOP) : nexus_tr(STR_FTP_START);
    draw_fitted_centered(214.0f, 320.0f, 532.0f, p->sel_txt, 0.92f, bl);

    const NexusPsHintItem hints[2] = {
        { NEXUS_PS_CROSS, bl, 0.0f },
        { NEXUS_PS_CIRCLE, nexus_tr(STR_CLOSE), 0.0f }
    };
    nexus_draw_ps_hint_row(g_pgf, 214.0f, 754.0f, 366.0f, p->text, 0.74f, hints, 2);
}

static void draw_about_modal(const UiPalette *p, uint32_t now_ms)
{
    draw_modal_shell(p, nexus_tr(STR_ABOUT_TITLE), 70, 36, 820, 472);

    g_about_boing_idx ^= 1;
    if (g_about_boing_tex[g_about_boing_idx]) {
        float ang = (float)(now_ms % 3600u) * 0.001745f;
        nexus_draw_boing_ball_3d(g_about_boing_tex[g_about_boing_idx], 128.0f, 98.0f, 24.0f, 0.36f, ang);
    }
    draw_fitted_left(166.0f, 95.0f, 700.0f, p->accent, 1.02f, "AMIGANEXUS 1.07");
    draw_fitted_left(166.0f, 117.0f, 700.0f, p->text_dim, 0.76f, "COMMODORE AMIGA LAUNCHER FOR PLAYSTATION VITA");
    vita2d_draw_rectangle(90, 132, 780, 1, p->border_light);

    const char *rows[23] = {
        nexus_tr(STR_ABOUT_LINE1),
        nexus_tr(STR_ABOUT_LINE2),
        nexus_tr(STR_ABOUT_LINE3),
        "Amiga Vision Inspiration & AmigaNexus UI Concept: theheroGAC",
        "Auto-Screen Crop & ARM JIT Reference: radi7777 (VitaUAE-HD)",
        "Emulator Core: uae4arm / uae4arm-rpi (TomB, Chips-fr, r-type)",
        "Original UAE4ALL / UAE4ALL2: Chui, john4p, TomB, notaz",
        "UAE & WinUAE Core Authors: Bernd Schmidt, Toni Wilen",
        "UAE4ALL Contributors: Pickle, smoku, AnotherGuest, Anonymous engineer",
        "UAE4ALL Contributors: finkel, Lubomyr, pelya",
        "Original Vita Port & SDL-Vita: Cpasjuste",
        "UAE4ALL2 Vita / Switch Improvements: rsn8887 (github.com/rsn8887/uae4all2)",
        "UAE4ALL2-HD Vita Menu, WHDLoad, CD32 & HDF: theheroGAC",
        "Virtual Keyboard, Themes & Fonts: ScHlAuChi, wronghands, CrashMidnick",
        "Vita2D, FTP & Shaders: Xerpi, frangarCJ",
        "Shaders & Filters: Timothy Lottes, Hyllian, Andrea Mazzoleni, Gigaherz",
        "Toolchain & Core: The VitaSDK Team, libretro",
        "WHDLoad System & Kickstart Tables: Bert Jahn (Wepl), Aminet",
        "OpenKick Clean-Room Kickstart Replacement: lainejones (MPL-2.0 / GPL-3.0)",
        "IPF, Archives & Open Fonts: SPS (CAPSImg), libcurl, FreeSans, DejaVu, URW",
        "In Tribute to Amiga Hardware Creators: Jay Miner, Dave Needle, RJ Mical",
        nexus_tr(STR_ABOUT_LINE9),
        nexus_tr(STR_ABOUT_LINE11)
    };
    const int total = 23;
    const float line_h = 26.0f + (float)ui_fsize_idx() * 4.0f;
    float max_px = (float)total * line_h - 240.0f;
    float base_y = 164.0f - g_about_scroll_px;
    float asc = ui_insp_scale() + 0.04f;

    for (int i = 0; i < total; i++) {
        float ly = base_y + (float)i * line_h;
        if (ly < 152.0f || ly > 442.0f)
            continue;
        uint32_t col = p->text;
        if (i == 0 || i == 3) col = p->accent;
        else if (i == 1 || i == 4 || i == 12 || i == 18 || i == 20 || i == 22) col = p->ok;
        else if (i >= 5 && i <= 19) col = 0xFFE6EDF3u;
        draw_fitted_left(102.0f, ly, 750.0f, col, (i == 0) ? asc + 0.06f : asc, rows[i]);
    }

    vita2d_draw_rectangle(866, 144, 6, 304, p->panel);
    float thumb_h = 48.0f;
    float frac = max_px > 0.0f ? (g_about_scroll_px / max_px) : 0.0f;
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;
    vita2d_draw_rectangle(866, 144.0f + (304.0f - thumb_h) * frac, 6, thumb_h, p->accent);

    const NexusPsHintItem hints[5] = {
        { NEXUS_PS_CROSS, nexus_tr(STR_CLOSE), 0.0f },
        { NEXUS_PS_DPAD, "Scroll", 0.0f },
        { NEXUS_PS_SQUARE, g_about_paused ? "Resume" : "Pause", 0.0f },
        { NEXUS_PS_L, "-Page", 0.0f },
        { NEXUS_PS_R, "+Page", 0.0f }
    };
    nexus_draw_ps_hint_row(g_pgf, 96.0f, 874.0f, 464.0f, p->text, 0.74f, hints, 5);
}

static void draw_browser_modal(const UiPalette *p)
{
    draw_modal_shell(p, g_br_dir, 110, 46, 740, 452);
    int mvis = ui_modal_vis_rows();
    float mrh = ui_modal_row_h();
    float mlsc = ui_modal_lbl_scale();
    float mbo = mrh * 0.66f;

    for (int r = 0; r < mvis; r++) {
        int idx = g_modal_scroll + r;
        if (idx >= g_br_count) break;
        float y = 88.0f + (float)r * mrh;
        int sel = (idx == g_modal_sel);
        if (sel) vita2d_draw_rectangle(124, y, 712, mrh - 3.0f, p->sel_bg);
        char raw[256];
        snprintf(raw, sizeof(raw), g_br_is_dir[idx] ? "[DIR] %s" : "      %s", g_br_items[idx]);
        char line[256];
        fit_truncate_text(raw, line, sizeof(line), mlsc, 690.0f);
        nexus_font_draw(g_pgf, 134, (int)(y + mbo), sel ? p->sel_txt : p->text, mlsc, line);
    }
    const NexusPsHintItem hints[3] = {
        { NEXUS_PS_CROSS, "OK", 0.0f },
        { NEXUS_PS_SQUARE, nexus_tr(STR_APPLY), 0.0f },
        { NEXUS_PS_CIRCLE, nexus_tr(STR_BACK), 0.0f }
    };
    if (g_br_target == 1 || g_br_target == 2 || g_br_target == 7) {
        nexus_draw_ps_hint_row(g_pgf, 130.0f, 834.0f, 464.0f, p->text, 0.74f, hints, 3);
    } else {
        const NexusPsHintItem hints2[2] = { hints[0], hints[2] };
        nexus_draw_ps_hint_row(g_pgf, 130.0f, 834.0f, 464.0f, p->text, 0.74f, hints2, 2);
    }
}

static const char *bubble_startup_mode_str(int m)
{
    switch (m) {
    case NEXUS_BSTART_COVER_ONLY: return nexus_tr(STR_BUBBLE_SMODE_COVER);
    case NEXUS_BSTART_BOING: return nexus_tr(STR_BUBBLE_SMODE_BOING);
    case NEXUS_BSTART_CUSTOM: return nexus_tr(STR_BUBBLE_SMODE_CUSTOM);
    case NEXUS_BSTART_BLUE_BALL: return nexus_tr(STR_BUBBLE_SMODE_BLUE_BALL);
    default: return nexus_tr(STR_BUBBLE_SMODE_AUTO);
    }
}

static const char *bubble_placement_str(int p)
{
    switch (p) {
    case NEXUS_BPLACE_A2: return nexus_tr(STR_BUBBLE_PLACE_A2);
    case NEXUS_BPLACE_A3: return nexus_tr(STR_BUBBLE_PLACE_A3);
    case NEXUS_BPLACE_A4: return nexus_tr(STR_BUBBLE_PLACE_A4);
    case NEXUS_BPLACE_A5: return nexus_tr(STR_BUBBLE_PLACE_A5);
    case NEXUS_BPLACE_PSM: return nexus_tr(STR_BUBBLE_PLACE_PSM);
    default: return nexus_tr(STR_BUBBLE_PLACE_A1);
    }
}

static const char *bubble_icon_mode_str(int m)
{
    switch (m) {
    case NEXUS_BICON_COVER_FILL: return nexus_tr(STR_BUBBLE_IMODE_FILL);
    case NEXUS_BICON_BOING: return nexus_tr(STR_BUBBLE_IMODE_BOING);
    case NEXUS_BICON_CUSTOM: return nexus_tr(STR_BUBBLE_IMODE_CUSTOM);
    case NEXUS_BICON_BLUE_BALL: return nexus_tr(STR_BUBBLE_IMODE_BLUE);
    default: return nexus_tr(STR_BUBBLE_IMODE_AUTO);
    }
}

static const char *bubble_bg_mode_str(int m)
{
    switch (m) {
    case NEXUS_BBG_COVER_DARK: return nexus_tr(STR_BUBBLE_BG_COVER);
    case NEXUS_BBG_BOING_BLUE: return nexus_tr(STR_BUBBLE_BG_BOING);
    case NEXUS_BBG_CUSTOM: return nexus_tr(STR_BUBBLE_BG_CUSTOM);
    case NEXUS_BBG_BLUE_BALL: return nexus_tr(STR_BUBBLE_BG_BLUE_BALL);
    default: return nexus_tr(STR_BUBBLE_BG_NEXUS);
    }
}

static void draw_bubble_modal(const UiPalette *p)
{
    draw_modal_shell(p, nexus_tr(STR_BUBBLE_TITLE), 100, 32, 760, 480);

    draw_box(118, 76, 128, 128, 0xFF0A1628u, p->accent, p->border_light);
    if (g_bubble_prev_tex)
        vita2d_draw_texture(g_bubble_prev_tex, 118, 76);
    draw_fitted_centered(118.0f, 222.0f, 128.0f, p->text_dim, 0.62f, nexus_tr(STR_BUBBLE_ICON_LBL));

    draw_box(258, 76, 272, 164, 0xFF050A12u, p->accent, p->border_light);
    if (g_bubble_sheet_tex)
        vita2d_draw_texture(g_bubble_sheet_tex, 260, 78);

    float rsc = ui_modal_val_scale();
    if (rsc > 0.80f) rsc = 0.80f;
    char info[192];
    snprintf(info, sizeof(info), "%s", g_bubble_cfg.title);
    draw_fitted_left(544.0f, 94.0f, 298.0f, p->accent, rsc + 0.06f, info);

    const char *fmt_s = (g_bubble_game_idx >= 0 && g_bubble_game_idx < g_nexus_game_count) ?
        nexus_format_tag(g_nexus_games[g_bubble_game_idx].format) : "WHD";
    snprintf(info, sizeof(info), "%s: %s (%s)", nexus_tr(STR_BUBBLE_ID_LBL), g_bubble_tid, fmt_s);
    draw_fitted_left(544.0f, 120.0f, 298.0f, p->text, rsc - 0.02f, info);

    snprintf(info, sizeof(info), "%s", bubble_placement_str(g_bubble_cfg.startup_placement));
    draw_fitted_left(544.0f, 146.0f, 298.0f, p->text_dim, rsc - 0.04f, info);

    snprintf(info, sizeof(info), "%s: %s", nexus_tr(STR_BUBBLE_MANUAL_LBL),
             g_bubble_cfg.manual_dir[0] ? short_fname(g_bubble_cfg.manual_dir, nexus_tr(STR_BUBBLE_MANUAL_SET)) : nexus_tr(STR_BUBBLE_MANUAL_NONE));
    draw_fitted_left(544.0f, 172.0f, 298.0f, g_bubble_cfg.manual_dir[0] ? p->ok : p->text_dim, rsc - 0.04f, info);

    snprintf(info, sizeof(info), "%s: %s", nexus_tr(STR_BUBBLE_STAT_LBL),
             nexus_tr(g_bubble_installed ? STR_BUBBLE_INSTALLED : STR_BUBBLE_NOT_INST));
    draw_fitted_left(544.0f, 198.0f, 298.0f, g_bubble_installed ? p->ok : p->text_dim, rsc - 0.02f, info);

    vita2d_draw_rectangle(118, 246, 724, 1, p->border_light);

    const int bvis = (ui_fsize_idx() >= 2) ? 4 : 5;
    const int bmax = 13;
    float brh = 160.0f / (float)bvis;
    float bbo = brh * 0.67f;
    float blsc = ui_modal_lbl_scale();
    if (blsc > 0.94f) blsc = 0.94f;
    float bvsc = ui_modal_val_scale();
    if (bvsc > 0.90f) bvsc = 0.90f;

    const char *labels[13] = {
        nexus_tr(g_bubble_installed ? STR_BUBBLE_UPDATE : STR_BUBBLE_CREATE),
        nexus_tr(STR_BUBBLE_RENAME),
        nexus_tr(STR_BUBBLE_ICON_MODE),
        nexus_tr(STR_BUBBLE_ICON_PICK),
        nexus_tr(STR_BUBBLE_BADGE),
        nexus_tr(STR_BUBBLE_BG_MODE),
        nexus_tr(STR_BUBBLE_BG_PICK),
        nexus_tr(STR_BUBBLE_START_MODE),
        nexus_tr(STR_BUBBLE_START_PICK),
        nexus_tr(STR_BUBBLE_START_PLACE),
        nexus_tr(STR_BUBBLE_MANUAL),
        nexus_tr(STR_BUBBLE_COVER),
        nexus_tr(g_bubble_installed ? STR_BUBBLE_DELETE : STR_CLOSE)
    };

    for (int r = 0; r < bvis; r++) {
        int idx = g_bubble_scroll + r;
        if (idx >= bmax)
            break;
        float y = 252.0f + (float)r * brh;
        int sel = (idx == g_modal_sel);
        uint32_t bg = sel ? p->sel_bg : p->toolbar_btn;
        uint32_t tc = sel ? p->sel_txt : ((idx == 12 && g_bubble_installed) ? p->bad : (idx == 0 ? p->accent : p->text));
        draw_box(118, y, 712, brh - 3.0f, bg, p->border, p->border_light);

        char val[128] = "";
        switch (idx) {
        case 0: snprintf(val, sizeof(val), ">>>"); break;
        case 1: snprintf(val, sizeof(val), "%s", g_bubble_cfg.title); break;
        case 2: snprintf(val, sizeof(val), "%s", bubble_icon_mode_str(g_bubble_cfg.icon_mode)); break;
        case 3: snprintf(val, sizeof(val), "%s", short_fname(g_bubble_cfg.custom_icon, nexus_tr(STR_AUTO))); break;
        case 4: snprintf(val, sizeof(val), "%s", g_bubble_cfg.show_badge ? nexus_tr(STR_ON) : nexus_tr(STR_OFF)); break;
        case 5: snprintf(val, sizeof(val), "%s", bubble_bg_mode_str(g_bubble_cfg.bg_mode)); break;
        case 6: snprintf(val, sizeof(val), "%s", short_fname(g_bubble_cfg.custom_bg, nexus_tr(STR_AUTO))); break;
        case 7: snprintf(val, sizeof(val), "%s", bubble_startup_mode_str(g_bubble_cfg.startup_mode)); break;
        case 8: snprintf(val, sizeof(val), "%s", short_fname(g_bubble_cfg.custom_startup, nexus_tr(STR_AUTO))); break;
        case 9: snprintf(val, sizeof(val), "%s", bubble_placement_str(g_bubble_cfg.startup_placement)); break;
        case 10: snprintf(val, sizeof(val), "%s", short_fname(g_bubble_cfg.manual_dir, nexus_tr(STR_BUBBLE_MANUAL_NONE))); break;
        case 11: snprintf(val, sizeof(val), ">>>"); break;
        default: snprintf(val, sizeof(val), ">>>"); break;
        }
        float vw = draw_fitted_right(818.0f, y + bbo, 280.0f, tc, bvsc, val);
        char lbuf[128];
        fit_truncate_text(labels[idx], lbuf, sizeof(lbuf), blsc, 818.0f - vw - 20.0f - 130.0f);
        nexus_font_draw(g_pgf, 130, (int)(y + bbo), tc, blsc, lbuf);
    }

    if (bmax > bvis) {
        float sb_h = 157.0f;
        float th = sb_h * (float)bvis / (float)bmax;
        if (th < 18.0f) th = 18.0f;
        float ty = 252.0f + (sb_h - th) * ((float)g_bubble_scroll / (float)(bmax - bvis));
        vita2d_draw_rectangle(836, 252, 5, sb_h, p->panel_alt);
        vita2d_draw_rectangle(836, ty, 5, th, p->accent);
    }

    int running = __atomic_load_n(&g_bbl_running, __ATOMIC_ACQUIRE);
    int pct = __atomic_load_n(&g_bbl_pct, __ATOMIC_ACQUIRE);
    if (running || pct > 0) {
        int cp = pct < 0 ? 0 : (pct > 100 ? 100 : pct);
        char ptxt[16];
        snprintf(ptxt, sizeof(ptxt), "%d%%", cp);
        float pw = draw_fitted_right(842.0f, 432.0f, 70.0f, p->accent, 0.72f, ptxt);
        const char *stxt = g_bbl_stage[0] ? g_bbl_stage : (g_bubble_status[0] ? g_bubble_status : "");
        if (stxt[0])
            draw_fitted_left(118.0f, 432.0f, 842.0f - pw - 16.0f - 118.0f, p->text, 0.70f, stxt);
        vita2d_draw_rectangle(118, 438, 724, 14, 0xFF101318u);
        float bw = 724.0f * (float)cp / 100.0f;
        if (bw > 2.0f) {
            vita2d_draw_rectangle(118, 438, bw, 14, p->accent);
            vita2d_draw_rectangle(118, 438, bw, 3, 0xFFFFFFFFu);
        }
    } else if (g_bubble_status[0]) {
        draw_fitted_left(118.0f, 444.0f, 724.0f, p->ok, 0.76f, g_bubble_status);
    }

    const NexusPsHintItem hints[3] = {
        { NEXUS_PS_DPAD, "Nav / +/-", 0.0f },
        { NEXUS_PS_CROSS, nexus_tr(STR_APPLY), 0.0f },
        { NEXUS_PS_CIRCLE, nexus_tr(STR_CLOSE), 0.0f }
    };
    nexus_draw_ps_hint_row(g_pgf, 118.0f, 842.0f, 472.0f, p->text, 0.72f, hints, 3);
}

static void draw_key_picker(const UiPalette *p)
{
    draw_modal_shell(p, nexus_tr(STR_PAUSE_VKBD), 30, 30, 900, 484);

    nexus_draw_ps_btn(g_pgf, 50.0f, 76.0f, kp_ps_btn_for_map(g_kp_btn), 1.35f);
    int cur_val = kp_get_val(g_kp_mode, g_kp_btn);
    char hdr[160];
    snprintf(hdr, sizeof(hdr), "%s  ->  %s", btn_name(g_kp_btn), key_name(cur_val));
    draw_fitted_left(92.0f, 97.0f, 600.0f, p->accent, 0.90f, hdr);
    draw_fitted_right(910.0f, 96.0f, 200.0f, p->text_dim, 0.78f,
                      g_kp_mode == 0 ? "Global" : "Per-Game");

    draw_box(42, 114, 876, 352, p->bg, p->border, p->border_light);

    for (int r = 0; r < 6; r++) {
        int cnt = 0;
        const NexusKpCell *cells = kp_row_cells(r, g_kp_mode, &cnt);
        for (int c = 0; c < cnt; c++) {
            float kx, ky, kw, kh;
            kp_cell_rect(r, c, g_kp_mode, &kx, &ky, &kw, &kh);
            int sel = (r == g_kp_row && c == g_kp_col);
            int active_key = (cells[c].key_id == cur_val);
            int is_spec = (cells[c].key_id < 0 || cells[c].key_id == NEXUS_KEY_NONE ||
                           (cells[c].key_id >= NEXUS_KEY_RETURN && cells[c].key_id <= NEXUS_KEY_F10) ||
                           cells[c].key_id >= NEXUS_KEY_LALT);
            uint32_t bg = sel ? p->sel_bg : (is_spec ? p->panel_alt : p->panel);
            uint32_t bd = sel ? p->accent : (active_key ? p->ok : p->border);
            uint32_t tc = sel ? p->sel_txt : (active_key ? p->ok : (cells[c].key_id == NEXUS_KEY_NONE ? p->bad : p->text));
            draw_box(kx, ky, kw, kh, bg, bd, sel ? 0xFFFFFFFFu : p->border_light);
            if (active_key && !sel)
                vita2d_draw_rectangle(kx + 2.0f, ky + kh - 4.0f, kw - 4.0f, 3.0f, p->ok);
            draw_fitted_centered(kx + 3.0f, ky + 32.0f, kw - 6.0f, tc, 0.78f, cells[c].lbl);
        }
    }

    if (g_kp_mode != 0) {
        const NexusPsHintItem khints[4] = {
            { NEXUS_PS_CROSS, nexus_tr(STR_APPLY), 0.0f },
            { NEXUS_PS_SQUARE, "OFF", 0.0f },
            { NEXUS_PS_TRIANGLE, "Global", 0.0f },
            { NEXUS_PS_CIRCLE, nexus_tr(STR_BACK), 0.0f }
        };
        nexus_draw_ps_hint_row(g_pgf, 50.0f, 910.0f, 482.0f, p->text, 0.72f, khints, 4);
    } else {
        const NexusPsHintItem khints[3] = {
            { NEXUS_PS_CROSS, nexus_tr(STR_APPLY), 0.0f },
            { NEXUS_PS_SQUARE, "OFF", 0.0f },
            { NEXUS_PS_CIRCLE, nexus_tr(STR_BACK), 0.0f }
        };
        nexus_draw_ps_hint_row(g_pgf, 50.0f, 910.0f, 482.0f, p->text, 0.72f, khints, 3);
    }
}

void nexus_ui_draw(uint32_t now_ms)
{
    if (!g_pgf && !g_ttf)
        return;
    UiPalette p = get_ui_palette(g_nexus_settings.theme);
    vita2d_draw_rectangle(0, 0, 960, 544, p.bg);
    if (is_oled_theme()) {
        draw_oled_theme(&p, now_ms);
    } else {
        draw_toolbar(&p);
        draw_categories(&p);
        draw_game_list(&p);
        draw_inspector(&p);
        draw_bottom_bar(&p);
    }

    if (g_modal == MODAL_HARDWARE) draw_hw_modal(&p);
    else if (g_modal == MODAL_OPTIONS) draw_opt_modal(&p);
    else if (g_modal == MODAL_DISK_CREATE) draw_disk_create_modal(&p);
    else if (g_modal == MODAL_CUSTOM_CATS) {
        draw_modal_shell(&p, nexus_tr(STR_CAT_MODAL_TITLE), 140, 48, 680, 450);
        int has_game = (g_cc_game_idx >= 0 && g_cc_game_idx < g_nexus_game_count) ? 1 : 0;
        draw_fitted_left(160.0f, 96.0f, 640.0f, p.accent, 0.78f, has_game ? g_nexus_games[g_cc_game_idx].title : nexus_tr(STR_CAT_MANAGE));
        int ncat = nexus_custom_cat_count();
        int total_rows = ncat + 1;
        int mvis = ui_modal_vis_rows();
        float mrh = 342.0f / (float)mvis;
        float mlsc = ui_modal_lbl_scale();
        float mbo = mrh * 0.66f;
        for (int r = 0; r < mvis; r++) {
            int idx = g_modal_scroll + r;
            if (idx >= total_rows)
                break;
            float y = 108.0f + (float)r * mrh;
            int sel = (idx == g_modal_sel);
            if (sel)
                vita2d_draw_rectangle(156, y, 638, mrh - 3.0f, p.sel_bg);
            uint32_t tc = sel ? p.sel_txt : (idx == ncat ? p.accent : p.text);
            char row[160];
            if (idx < ncat) {
                int assigned = has_game ? nexus_custom_cat_has_game(idx, &g_nexus_games[g_cc_game_idx]) : 0;
                snprintf(row, sizeof(row), "%s %s (%d)", has_game ? (assigned ? "[X]" : "[ ]") : "*",
                         nexus_custom_cat_name(idx), count_category(NEXUS_CAT_COUNT + idx));
            } else {
                snprintf(row, sizeof(row), "%s", nexus_tr(STR_CAT_NEW));
            }
            char line[160];
            fit_truncate_text(row, line, sizeof(line), mlsc, 616.0f);
            nexus_font_draw(g_pgf, 166, (int)(y + mbo), tc, mlsc, line);
        }
        if (total_rows > mvis) {
            float bar_h = 340.0f;
            float th = bar_h * (float)mvis / (float)total_rows;
            if (th < 18.0f) th = 18.0f;
            float max_scr = (float)(total_rows - mvis);
            float ty = 108.0f + (bar_h - th) * ((float)g_modal_scroll / max_scr);
            vita2d_draw_rectangle(800, 108, 5, bar_h, p.panel_alt);
            vita2d_draw_rectangle(800, ty, 5, th, p.accent);
        }
        const NexusPsHintItem chints[2] = {
            { NEXUS_PS_CROSS, nexus_tr(STR_CAT_ASSIGN_HINT), 0.0f },
            { NEXUS_PS_CIRCLE, nexus_tr(STR_CLOSE), 0.0f }
        };
        nexus_draw_ps_hint_row(g_pgf, 160.0f, 800.0f, 464.0f, p.text, 0.72f, chints, 2);
    }
    else if (g_modal == MODAL_WHDLOAD) draw_whd_modal(&p);
    else if (g_modal == MODAL_KICKS) draw_kicks_modal(&p);
    else if (g_modal == MODAL_FTP) draw_ftp_modal(&p);
    else if (g_modal == MODAL_ABOUT) draw_about_modal(&p, now_ms);
    else if (g_modal == MODAL_BROWSER) draw_browser_modal(&p);
    else if (g_modal == MODAL_BUBBLE) draw_bubble_modal(&p);

    if (g_kp_active)
        draw_key_picker(&p);

    if (g_toast[0] && now_ms < g_toast_until) {
        float tsc = fit_scale_for_width(g_pgf, ui_modal_val_scale(), 880.0f, g_toast);
        int tw = nexus_font_width(g_pgf, tsc, g_toast);
        float bw = (float)tw + 32.0f;
        float bx = (960.0f - bw) * 0.5f;
        vita2d_draw_rectangle(bx, 462, bw, 32, 0xE614181Fu);
        vita2d_draw_rectangle(bx, 462, bw, 2, p.accent);
        nexus_font_draw(g_pgf, (int)(bx + 16), 483, 0xFFFFFFFFu, tsc, g_toast);
    }
}

static void slot_file_path(const NexusLaunchContext *ctx, int slot, const char *ext, char *out, size_t out_sz)
{
    char safe[128];
    size_t j = 0;
    if (ctx) {
        for (size_t i = 0; ctx->game.clean_key[i] && j + 1 < sizeof(safe); i++) {
            char c = ctx->game.clean_key[i];
            safe[j++] = ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_') ? c : '_';
        }
    }
    safe[j] = '\0';
    snprintf(out, out_sz, "%s/%s_slot%d%s", NEXUS_SAVES_DIR, safe, slot, ext);
}

int nexus_ui_slot_exists(const NexusLaunchContext *ctx, int slot)
{
    if (!ctx) return 0;
    char path[NEXUS_MAX_PATH];
    slot_file_path(ctx, slot, ".uss", path, sizeof(path));
    return nexus_file_exists(path);
}

static const NexusLaunchContext *g_pause_ctx = NULL;

static void pause_free_slot_tex(void)
{
    for (int s = 0; s < 5; s++) {
        if (g_pause_slot_tex[s]) {
            vita2d_free_texture(g_pause_slot_tex[s]);
            g_pause_slot_tex[s] = NULL;
        }
    }
}

static void pause_refresh_slots(const NexusLaunchContext *ctx)
{
    pause_free_slot_tex();
    for (int s = 0; s < 5; s++) {
        char uss_path[NEXUS_MAX_PATH];
        char path[NEXUS_MAX_PATH];
        g_pause_slot_ok[s] = 0;
        g_pause_slot_date[s][0] = '\0';
        if (!ctx)
            continue;
        slot_file_path(ctx, s, ".uss", uss_path, sizeof(uss_path));
        if (!nexus_file_exists(uss_path))
            continue;
        g_pause_slot_ok[s] = 1;
        slot_file_path(ctx, s, ".txt", path, sizeof(path));
        FILE *f = fopen(path, "rb");
        if (f) {
            if (fgets(g_pause_slot_date[s], sizeof(g_pause_slot_date[s]), f)) {
                size_t l = strlen(g_pause_slot_date[s]);
                while (l > 0 && (g_pause_slot_date[s][l - 1] == '\n' || g_pause_slot_date[s][l - 1] == '\r'))
                    g_pause_slot_date[s][--l] = '\0';
            }
            fclose(f);
        }
        if (!g_pause_slot_date[s][0]) {
            struct stat st;
            if (stat(uss_path, &st) == 0 && st.st_mtime > 0) {
                SceDateTime dt;
                memset(&dt, 0, sizeof(dt));
                if (sceRtcSetTime_t(&dt, st.st_mtime) == 0) {
                    SceRtcTick utc, loc;
                    if (sceRtcGetTick(&dt, &utc) == 0 && sceRtcConvertUtcToLocalTime(&utc, &loc) == 0)
                        sceRtcSetTick(&dt, &loc);
                    snprintf(g_pause_slot_date[s], sizeof(g_pause_slot_date[s]), "%02d/%02d %02d:%02d", (int)dt.day, (int)dt.month, (int)dt.hour, (int)dt.minute);
                }
            }
        }
        slot_file_path(ctx, s, ".png", path, sizeof(path));
        if (nexus_file_exists(path))
            g_pause_slot_tex[s] = vita2d_load_PNG_file(path);
    }
}

static const char *pause_basename(const char *path)
{
    if (!path || !path[0])
        return "";
    const char *s1 = strrchr(path, '/');
    const char *s2 = strrchr(path, ':');
    const char *p = (s1 && s2) ? (s1 > s2 ? s1 : s2) : (s1 ? s1 : s2);
    return p ? p + 1 : path;
}

static int is_floppy_image_name(const char *name)
{
    static const char *const exts[] = { ".adf", ".adz", ".ipf", ".dms", ".fdi", ".wrp", ".zip" };
    if (!name || !name[0])
        return 0;
    size_t l = strlen(name);
    for (int i = 0; i < 7; i++) {
        size_t el = strlen(exts[i]);
        if (l > el && !strcasecmp(name + l - el, exts[i]))
            return 1;
    }
    return 0;
}

static void load_floppy_browser_dir(const char *dir)
{
    snprintf(g_br_dir, sizeof(g_br_dir), "%s", dir);
    g_br_count = 0;
    g_pause_disk_sel = 0;
    g_pause_disk_scroll = 0;
    int start_sort = 0;
    if (strcmp(dir, "ux0:") != 0 && strcmp(dir, "ux0:/") != 0) {
        snprintf(g_br_items[g_br_count], 128, "..");
        g_br_is_dir[g_br_count] = 1;
        g_br_count++;
        start_sort = 1;
    }
    SceUID dfd = sceIoDopen(dir);
    if (dfd < 0)
        return;
    SceIoDirent ent;
    while (sceIoDread(dfd, &ent) > 0 && g_br_count < 256) {
        if (ent.d_name[0] == '.')
            continue;
        int is_dir = SCE_S_ISDIR(ent.d_stat.st_mode) ? 1 : 0;
        if (!is_dir && !is_floppy_image_name(ent.d_name))
            continue;
        snprintf(g_br_items[g_br_count], 128, "%s", ent.d_name);
        g_br_is_dir[g_br_count] = is_dir;
        g_br_count++;
    }
    sceIoDclose(dfd);
    for (int i = start_sort; i < g_br_count; i++) {
        for (int j = i + 1; j < g_br_count; j++) {
            int swap = 0;
            if (g_br_is_dir[i] != g_br_is_dir[j])
                swap = g_br_is_dir[j] > g_br_is_dir[i];
            else if (strcasecmp(g_br_items[i], g_br_items[j]) > 0)
                swap = 1;
            if (swap) {
                char tmp[128];
                memcpy(tmp, g_br_items[i], 128);
                memcpy(g_br_items[i], g_br_items[j], 128);
                memcpy(g_br_items[j], tmp, 128);
                int td = g_br_is_dir[i];
                g_br_is_dir[i] = g_br_is_dir[j];
                g_br_is_dir[j] = td;
            }
        }
    }
}

static void open_pause_floppy_browser(void)
{
    char start_dir[NEXUS_MAX_PATH] = "";
    const char *cand = g_pause_df_path[g_pause_disk_drv][0]
        ? g_pause_df_path[g_pause_disk_drv]
        : (g_pause_ctx ? g_pause_ctx->game.primary_path : "");
    if (cand && cand[0]) {
        snprintf(start_dir, sizeof(start_dir), "%s", cand);
        char *sl = strrchr(start_dir, '/');
        if (sl)
            *sl = '\0';
        else
            start_dir[0] = '\0';
    }
    if (!start_dir[0] || !nexus_dir_exists(start_dir)) {
        if (nexus_dir_exists(NEXUS_GAMES_DIR "/floppy"))
            snprintf(start_dir, sizeof(start_dir), "%s", NEXUS_GAMES_DIR "/floppy");
        else if (nexus_dir_exists(NEXUS_GAMES_DIR))
            snprintf(start_dir, sizeof(start_dir), "%s", NEXUS_GAMES_DIR);
        else
            snprintf(start_dir, sizeof(start_dir), "ux0:data");
    }
    load_floppy_browser_dir(start_dir);
    g_pause_disk_mode = 2;
}

static void open_pause_disk_chooser(int drv)
{
    g_pause_disk_drv = (drv >= 0 && drv < 4) ? drv : 0;
    g_pause_disk_mode = 1;
    g_pause_disk_scroll = 0;
    int dc = g_pause_ctx ? g_pause_ctx->game.disk_count : 0;
    if (dc > 1) {
        int cur = g_pause_d_idx[g_pause_disk_drv];
        if (cur < 0 || cur >= dc)
            cur = 0;
        g_pause_disk_sel = (cur + 1) % dc;
        if (g_pause_disk_sel >= 11)
            g_pause_disk_scroll = g_pause_disk_sel - 10;
    } else if (dc == 1) {
        g_pause_disk_sel = 1;
    } else {
        g_pause_disk_sel = 0;
    }
}

static void pause_clamp_scroll(int sel, int total, int vis, int *scroll)
{
    if (total <= vis || sel < 0) {
        *scroll = 0;
        return;
    }
    if (sel < *scroll)
        *scroll = sel;
    if (sel >= *scroll + vis)
        *scroll = sel - vis + 1;
    if (*scroll > total - vis)
        *scroll = total - vis;
    if (*scroll < 0)
        *scroll = 0;
}

void nexus_ui_pause_open(const NexusLaunchContext *ctx)
{
    g_kp_active = 0;
    g_pause_ctx = ctx;
    g_pause_sel = 0;
    g_pause_scroll = 0;
    g_pause_status[0] = '\0';
    g_pause_disk_mode = 0;
    g_pause_slot_mode = 0;
    g_pause_slot_sel = g_pause_slot % 5;
    pause_refresh_slots(ctx);
    nexus_ui_pause_set_drives4(g_pause_df_path[0], g_pause_df_path[1], g_pause_df_path[2], g_pause_df_path[3]);
}

void nexus_ui_pause_set_drives4(const char *df0_path, const char *df1_path, const char *df2_path, const char *df3_path)
{
    const char *paths[4] = { df0_path, df1_path, df2_path, df3_path };
    int dc = g_pause_ctx ? g_pause_ctx->game.disk_count : 0;
    for (int d = 0; d < 4; d++) {
        snprintf(g_pause_df_path[d], NEXUS_MAX_PATH, "%s", paths[d] ? paths[d] : "");
        if (dc > 0) {
            if (g_pause_d_idx[d] < 0 || g_pause_d_idx[d] >= dc)
                g_pause_d_idx[d] = d < dc ? d : 0;
            for (int i = 0; i < dc; i++) {
                if (g_pause_df_path[d][0] && !strcasecmp(g_pause_df_path[d], g_pause_ctx->game.disks[i]))
                    g_pause_d_idx[d] = i;
            }
        } else {
            g_pause_d_idx[d] = 0;
        }
    }
}

void nexus_ui_pause_set_drives(const char *df0_path, const char *df1_path)
{
    nexus_ui_pause_set_drives4(df0_path, df1_path, NULL, NULL);
}

void nexus_ui_pause_set_status(const char *msg)
{
    if (msg)
        snprintf(g_pause_status, sizeof(g_pause_status), "%s", msg);
    if (g_pause_ctx)
        pause_refresh_slots(g_pause_ctx);
}

static int pause_swap_action(int drv)
{
    if (drv == 3) return NEXUS_PAUSE_SWAP_DF3;
    if (drv == 2) return NEXUS_PAUSE_SWAP_DF2;
    if (drv == 1) return NEXUS_PAUSE_SWAP_DF1;
    return NEXUS_PAUSE_SWAP_DF0;
}

static void pause_adjust_ctrl_row(int row, int dir)
{
    if (row == 14) {
        g_nexus_settings.master_vol = (g_nexus_settings.master_vol + (dir < 0 ? -10 : 10) + 110) % 110;
        nexus_settings_save();
        return;
    } else if (row == 15) {
        g_nexus_settings.floppy_vol = (g_nexus_settings.floppy_vol + (dir < 0 ? -10 : 10) + 110) % 110;
        nexus_settings_save();
        return;
    } else if (row == 16) {
        g_nexus_settings.autofire_mode = (g_nexus_settings.autofire_mode + (dir == 0 ? 1 : dir) + 4) % 4;
        nexus_settings_save();
        return;
    } else if (row == 17) {
        g_nexus_settings.autofire_speed = (g_nexus_settings.autofire_speed + (dir == 0 ? 1 : dir) + 3) % 3;
        nexus_settings_save();
        return;
    } else if (row == 18) {
        g_nexus_settings.mouse_sens = (g_nexus_settings.mouse_sens + (dir == 0 ? 1 : dir) + 4) % 4;
        nexus_settings_save();
        return;
    } else if (row == 19) {
        g_nexus_settings.p2_mode = (g_nexus_settings.p2_mode + (dir == 0 ? 1 : dir) + 3) % 3;
        nexus_settings_save();
        return;
    } else if (row == 20) {
        int cur_f1 = g_nexus_launch.hw.map_fire1 >= 0 ? g_nexus_launch.hw.map_fire1 : g_nexus_settings.map_fire1;
        int cur_f2 = g_nexus_launch.hw.map_fire2 >= 0 ? g_nexus_launch.hw.map_fire2 : g_nexus_settings.map_fire2;
        int cur_uj = g_nexus_launch.hw.map_up_jump >= 0 ? g_nexus_launch.hw.map_up_jump : g_nexus_settings.map_up_jump;
        int cur_sp = g_nexus_launch.hw.map_space >= 0 ? g_nexus_launch.hw.map_space : g_nexus_settings.map_space;
        if (g_nexus_launch.hw.map_fire1 < 0 && g_nexus_launch.hw.map_up_jump < 0 && g_nexus_launch.hw.map_fire2 < 0) {
            nexus_apply_ctrl_preset_keys(&g_nexus_launch.hw.map_fire1, &g_nexus_launch.hw.map_fire2, &g_nexus_launch.hw.map_up_jump, &g_nexus_launch.hw.map_space, g_nexus_launch.hw.map_keys, 0);
        } else {
            int cur = nexus_detect_ctrl_preset(cur_f1, cur_f2, cur_uj, cur_sp);
            int nxt = (cur + (dir == 0 ? 1 : dir) + 5) % 5;
            if (nxt == 4) {
                g_nexus_launch.hw.map_fire1 = NEXUS_BTN_INHERIT;
                g_nexus_launch.hw.map_fire2 = NEXUS_BTN_INHERIT;
                g_nexus_launch.hw.map_up_jump = NEXUS_BTN_INHERIT;
                g_nexus_launch.hw.map_space = NEXUS_BTN_INHERIT;
                for (int i = 0; i < NEXUS_KEYMAP_BUTTONS; i++)
                    g_nexus_launch.hw.map_keys[i] = NEXUS_BTN_INHERIT;
            } else {
                nexus_apply_ctrl_preset_keys(&g_nexus_launch.hw.map_fire1, &g_nexus_launch.hw.map_fire2, &g_nexus_launch.hw.map_up_jump, &g_nexus_launch.hw.map_space, g_nexus_launch.hw.map_keys, nxt);
            }
        }
    } else if (row == 21) {
        int cur = g_nexus_launch.hw.map_up_jump >= 0 ? g_nexus_launch.hw.map_up_jump : g_nexus_settings.map_up_jump;
        g_nexus_launch.hw.map_up_jump = (cur + (dir == 0 ? 1 : dir) + NEXUS_BTN_COUNT) % NEXUS_BTN_COUNT;
    } else if (row == 22) {
        int cur = g_nexus_launch.hw.map_fire1 >= 0 ? g_nexus_launch.hw.map_fire1 : g_nexus_settings.map_fire1;
        g_nexus_launch.hw.map_fire1 = (cur + (dir == 0 ? 1 : dir) + NEXUS_BTN_COUNT) % NEXUS_BTN_COUNT;
    } else if (row == 23) {
        int cur = g_nexus_launch.hw.map_fire2 >= 0 ? g_nexus_launch.hw.map_fire2 : g_nexus_settings.map_fire2;
        g_nexus_launch.hw.map_fire2 = (cur + (dir == 0 ? 1 : dir) + NEXUS_BTN_COUNT) % NEXUS_BTN_COUNT;
    } else if (row == 24) {
        int cur = g_nexus_launch.hw.map_space >= 0 ? g_nexus_launch.hw.map_space : g_nexus_settings.map_space;
        g_nexus_launch.hw.map_space = (cur + (dir == 0 ? 1 : dir) + NEXUS_BTN_COUNT) % NEXUS_BTN_COUNT;
    } else if (row == 25) {
        g_nexus_settings.map_mouse_l = (g_nexus_settings.map_mouse_l + (dir == 0 ? 1 : dir) + NEXUS_BTN_COUNT) % NEXUS_BTN_COUNT;
    } else if (row == 26) {
        g_nexus_settings.map_mouse_r = (g_nexus_settings.map_mouse_r + (dir == 0 ? 1 : dir) + NEXUS_BTN_COUNT) % NEXUS_BTN_COUNT;
    } else if (row >= 27 && row <= 32) {
        int b = row - 27;
        int v = g_nexus_launch.hw.map_keys[b] + 1;
        v = (v + (dir == 0 ? 1 : dir) + NEXUS_KEY_COUNT + 1) % (NEXUS_KEY_COUNT + 1);
        g_nexus_launch.hw.map_keys[b] = v - 1;
    }
    if (row == 25 || row == 26)
        nexus_settings_save();
    if (g_nexus_launch.game.clean_key[0])
        nexus_save_game_profile(g_nexus_launch.game.clean_key, &g_nexus_launch.hw);
}

int nexus_ui_pause_update(uint32_t newly_pressed, uint32_t held, int touch_click, int tx, int ty, int *out_slot, const char **out_disk_path, int *out_turbo)
{
    (void)held;
    int dc = g_pause_ctx ? g_pause_ctx->game.disk_count : 0;

    if (g_kp_active) {
        update_key_picker(newly_pressed, touch_click, tx, ty);
        return NEXUS_PAUSE_NONE;
    }

    if (g_pause_disk_mode != 0) {
        int total = (g_pause_disk_mode == 1) ? (dc + 2) : g_br_count;
        int vis = ui_modal_vis_rows();
        float d_rh = 330.0f / (float)vis;
        if (total > 0) {
            if (newly_pressed & SCE_CTRL_UP)
                g_pause_disk_sel = (g_pause_disk_sel + total - 1) % total;
            if (newly_pressed & SCE_CTRL_DOWN)
                g_pause_disk_sel = (g_pause_disk_sel + 1) % total;
            if (newly_pressed & SCE_CTRL_LTRIGGER)
                g_pause_disk_sel = (g_pause_disk_sel >= vis) ? (g_pause_disk_sel - vis) : 0;
            if (newly_pressed & SCE_CTRL_RTRIGGER)
                g_pause_disk_sel = (g_pause_disk_sel + vis < total) ? (g_pause_disk_sel + vis) : (total - 1);
            pause_clamp_scroll(g_pause_disk_sel, total, vis, &g_pause_disk_scroll);
        }

        int activate = (newly_pressed & SCE_CTRL_CROSS) ? 1 : 0;
        if (touch_click && tx >= 196 && tx <= 764 && ty >= 112 && ty < 442) {
            int r = (int)(((float)ty - 112.0f) / d_rh);
            int hit = g_pause_disk_scroll + r;
            if (r >= 0 && r < vis && hit >= 0 && hit < total) {
                if (g_pause_disk_sel == hit)
                    activate = 1;
                else
                    g_pause_disk_sel = hit;
            }
        }

        if (newly_pressed & (SCE_CTRL_CIRCLE | SCE_CTRL_SELECT)) {
            if (g_pause_disk_mode == 2)
                g_pause_disk_mode = 1;
            else
                g_pause_disk_mode = 0;
            return NEXUS_PAUSE_NONE;
        }

        if (activate && total > 0) {
            if (g_pause_disk_mode == 1) {
                if (g_pause_disk_sel < dc) {
                    snprintf(g_pause_pick_path, sizeof(g_pause_pick_path), "%s", g_pause_ctx->game.disks[g_pause_disk_sel]);
                    g_pause_d_idx[g_pause_disk_drv] = g_pause_disk_sel;
                    if (out_disk_path)
                        *out_disk_path = g_pause_pick_path;
                    g_pause_disk_mode = 0;
                    return pause_swap_action(g_pause_disk_drv);
                } else if (g_pause_disk_sel == dc) {
                    open_pause_floppy_browser();
                } else {
                    g_pause_pick_path[0] = '\0';
                    if (out_disk_path)
                        *out_disk_path = g_pause_pick_path;
                    g_pause_disk_mode = 0;
                    return pause_swap_action(g_pause_disk_drv);
                }
            } else {
                if (!strcmp(g_br_items[g_pause_disk_sel], "..")) {
                    char up[NEXUS_MAX_PATH];
                    snprintf(up, sizeof(up), "%s", g_br_dir);
                    char *sl = strrchr(up, '/');
                    if (sl)
                        *sl = '\0';
                    else
                        snprintf(up, sizeof(up), "ux0:");
                    load_floppy_browser_dir(up);
                } else {
                    char next[NEXUS_MAX_PATH];
                    if (g_br_dir[strlen(g_br_dir) - 1] == ':' || g_br_dir[strlen(g_br_dir) - 1] == '/')
                        snprintf(next, sizeof(next), "%s%s", g_br_dir, g_br_items[g_pause_disk_sel]);
                    else
                        snprintf(next, sizeof(next), "%s/%s", g_br_dir, g_br_items[g_pause_disk_sel]);
                    if (g_br_is_dir[g_pause_disk_sel]) {
                        load_floppy_browser_dir(next);
                    } else {
                        snprintf(g_pause_pick_path, sizeof(g_pause_pick_path), "%s", next);
                        if (out_disk_path)
                            *out_disk_path = g_pause_pick_path;
                        g_pause_disk_mode = 0;
                        return pause_swap_action(g_pause_disk_drv);
                    }
                }
            }
        }
        return NEXUS_PAUSE_NONE;
    }

    if (g_pause_slot_mode != 0) {
        if (newly_pressed & (SCE_CTRL_UP | SCE_CTRL_LEFT))
            g_pause_slot_sel = (g_pause_slot_sel + 4) % 5;
        if (newly_pressed & (SCE_CTRL_DOWN | SCE_CTRL_RIGHT))
            g_pause_slot_sel = (g_pause_slot_sel + 1) % 5;
        int sact = (newly_pressed & SCE_CTRL_CROSS) ? 1 : 0;
        if (touch_click) {
            if (tx >= 96 && tx <= 388 && ty >= 100 && ty < 430) {
                int r = (int)(((float)ty - 100.0f) / 66.0f);
                if (r >= 0 && r < 5) {
                    if (g_pause_slot_sel == r)
                        sact = 1;
                    else
                        g_pause_slot_sel = r;
                }
            } else if (tx >= 402 && tx <= 864 && ty >= 100 && ty < 430) {
                sact = 1;
            }
        }
        if ((newly_pressed & SCE_CTRL_TRIANGLE) && g_pause_slot_ok[g_pause_slot_sel] && g_pause_ctx) {
            char spath[NEXUS_MAX_PATH];
            slot_file_path(g_pause_ctx, g_pause_slot_sel, ".uss", spath, sizeof(spath));
            sceIoRemove(spath);
            slot_file_path(g_pause_ctx, g_pause_slot_sel, ".png", spath, sizeof(spath));
            sceIoRemove(spath);
            slot_file_path(g_pause_ctx, g_pause_slot_sel, ".txt", spath, sizeof(spath));
            sceIoRemove(spath);
            pause_refresh_slots(g_pause_ctx);
            snprintf(g_pause_status, sizeof(g_pause_status), "Slot %d: %s", g_pause_slot_sel + 1, nexus_tr(STR_SLOT_DELETE));
            return NEXUS_PAUSE_NONE;
        }
        if (newly_pressed & (SCE_CTRL_CIRCLE | SCE_CTRL_SELECT)) {
            g_pause_slot = g_pause_slot_sel;
            g_pause_slot_mode = 0;
            return NEXUS_PAUSE_NONE;
        }
        if (sact) {
            g_pause_slot = g_pause_slot_sel;
            if (g_pause_slot_mode == 1) {
                if (out_slot) *out_slot = g_pause_slot_sel;
                return NEXUS_PAUSE_SAVE_SLOT;
            }
            if (!g_pause_slot_ok[g_pause_slot_sel]) {
                snprintf(g_pause_status, sizeof(g_pause_status), "%s", nexus_tr(STR_SLOT_EMPTY));
                return NEXUS_PAUSE_NONE;
            }
            if (out_slot) *out_slot = g_pause_slot_sel;
            return NEXUS_PAUSE_LOAD_SLOT;
        }
        return NEXUS_PAUSE_NONE;
    }

    int pvis = ui_pause_vis_rows();
    float prh = ui_pause_row_h();
    if (newly_pressed & SCE_CTRL_UP) {
        g_pause_sel = (g_pause_sel + PAUSE_TOTAL_ROWS - 1) % PAUSE_TOTAL_ROWS;
        pause_clamp_scroll(g_pause_sel, PAUSE_TOTAL_ROWS, pvis, &g_pause_scroll);
    }
    if (newly_pressed & SCE_CTRL_DOWN) {
        g_pause_sel = (g_pause_sel + 1) % PAUSE_TOTAL_ROWS;
        pause_clamp_scroll(g_pause_sel, PAUSE_TOTAL_ROWS, pvis, &g_pause_scroll);
    }

    int confirm = (newly_pressed & SCE_CTRL_CROSS) ? 1 : 0;
    if (touch_click && tx >= 174 && tx <= 782 && ty >= 58 && ty < 452) {
        int r = (int)(((float)ty - 58.0f) / prh);
        if (r >= 0 && r < pvis) {
            int hit = g_pause_scroll + r;
            if (hit < PAUSE_TOTAL_ROWS) {
                if (g_pause_sel == hit)
                    confirm = 1;
                else
                    g_pause_sel = hit;
            }
        }
    }

    int dir = 0;
    if (newly_pressed & SCE_CTRL_LEFT) dir = -1;
    if (newly_pressed & SCE_CTRL_RIGHT) dir = 1;

    if (dir != 0) {
        if (g_pause_sel == 1 || g_pause_sel == 2) g_pause_slot = (g_pause_slot + dir + 5) % 5;
        else if (g_pause_sel >= 3 && g_pause_sel <= 6) {
            int drv = g_pause_sel - 3;
            if (dc > 1 && out_disk_path) {
                g_pause_d_idx[drv] = (g_pause_d_idx[drv] + dir + dc) % dc;
                snprintf(g_pause_pick_path, sizeof(g_pause_pick_path), "%s", g_pause_ctx->game.disks[g_pause_d_idx[drv]]);
                *out_disk_path = g_pause_pick_path;
                return pause_swap_action(drv);
            }
            open_pause_disk_chooser(drv);
            return NEXUS_PAUSE_NONE;
        } else if (g_pause_sel == 7) g_nexus_settings.picture_mode = (g_nexus_settings.picture_mode + dir + NEXUS_PIC_COUNT) % NEXUS_PIC_COUNT;
        else if (g_pause_sel == 8) g_nexus_settings.filter_mode = (g_nexus_settings.filter_mode + dir + NEXUS_FILTER_COUNT) % NEXUS_FILTER_COUNT;
        else if (g_pause_sel == 9) g_nexus_settings.scanlines = (g_nexus_settings.scanlines + dir + NEXUS_SCAN_COUNT) % NEXUS_SCAN_COUNT;
        else if (g_pause_sel == 10 && out_turbo) *out_turbo = !(*out_turbo);
        else if (g_pause_sel == 11) g_nexus_settings.show_leds = !g_nexus_settings.show_leds;
        else if (g_pause_sel == 12) g_nexus_settings.show_fps = !g_nexus_settings.show_fps;
        else if (g_pause_sel == 13) g_nexus_settings.floppy_sound = !g_nexus_settings.floppy_sound;
        else if (g_pause_sel >= 14 && g_pause_sel <= 32) pause_adjust_ctrl_row(g_pause_sel, dir);
        else if (g_pause_sel == 34) {
            g_nexus_settings.vkbd_mod_hold = !g_nexus_settings.vkbd_mod_hold;
            nexus_vkbd_set_mod_hold(g_nexus_settings.vkbd_mod_hold);
            nexus_settings_save();
        } else if (g_pause_sel == 37) {
            g_nexus_settings.autosave_exit = !g_nexus_settings.autosave_exit;
            nexus_settings_save();
        }
    }

    if (newly_pressed & (SCE_CTRL_CIRCLE | SCE_CTRL_SELECT)) return NEXUS_PAUSE_RESUME;

    if (confirm) {
        switch (g_pause_sel) {
        case 0: return NEXUS_PAUSE_RESUME;
        case 1:
            g_pause_slot_sel = g_pause_slot % 5;
            g_pause_slot_mode = 1;
            return NEXUS_PAUSE_NONE;
        case 2:
            g_pause_slot_sel = g_pause_slot % 5;
            g_pause_slot_mode = 2;
            return NEXUS_PAUSE_NONE;
        case 3:
        case 4:
        case 5:
        case 6:
            open_pause_disk_chooser(g_pause_sel - 3);
            return NEXUS_PAUSE_NONE;
        case 7: g_nexus_settings.picture_mode = (g_nexus_settings.picture_mode + 1) % NEXUS_PIC_COUNT; break;
        case 8: g_nexus_settings.filter_mode = (g_nexus_settings.filter_mode + 1) % NEXUS_FILTER_COUNT; break;
        case 9: g_nexus_settings.scanlines = (g_nexus_settings.scanlines + 1) % NEXUS_SCAN_COUNT; break;
        case 10: if (out_turbo) *out_turbo = !(*out_turbo); break;
        case 11: g_nexus_settings.show_leds = !g_nexus_settings.show_leds; break;
        case 12: g_nexus_settings.show_fps = !g_nexus_settings.show_fps; break;
        case 13: g_nexus_settings.floppy_sound = !g_nexus_settings.floppy_sound; break;
        case 14:
        case 15:
        case 16:
        case 17:
        case 18:
        case 19:
        case 20:
        case 21:
        case 22:
        case 23:
        case 24:
        case 25:
        case 26: pause_adjust_ctrl_row(g_pause_sel, 1); break;
        case 27:
        case 28:
        case 29:
        case 30:
        case 31:
        case 32: open_key_picker(2, g_pause_sel - 27); break;
        case 33: return NEXUS_PAUSE_CAPTURE_COVER;
        case 34:
            g_nexus_settings.vkbd_mod_hold = !g_nexus_settings.vkbd_mod_hold;
            nexus_vkbd_set_mod_hold(g_nexus_settings.vkbd_mod_hold);
            nexus_settings_save();
            break;
        case 35: return NEXUS_PAUSE_VKBD;
        case 36: return NEXUS_PAUSE_RESET;
        case 37: g_nexus_settings.autosave_exit = !g_nexus_settings.autosave_exit; nexus_settings_save(); break;
        case 38: return NEXUS_PAUSE_EXIT_MENU;
        default: break;
        }
    }
    if (newly_pressed & SCE_CTRL_START) return NEXUS_PAUSE_QUIT_VITA;
    return NEXUS_PAUSE_NONE;
}

void nexus_ui_pause_draw(const NexusLaunchContext *ctx, int turbo_on, uint32_t now_ms)
{
    (void)now_ms;
    if (!g_pgf && !g_ttf)
        return;
    UiPalette p = get_ui_palette(g_nexus_settings.theme);
    draw_modal_shell(&p, nexus_tr(STR_PAUSE_TITLE), 160, 16, 640, 512);

    const char *labels[39] = {
        nexus_tr(STR_PAUSE_RESUME),
        nexus_tr(STR_PAUSE_SAVE_SLOT),
        nexus_tr(STR_PAUSE_LOAD_SLOT),
        nexus_tr(STR_PAUSE_SWAP_DF0),
        nexus_tr(STR_PAUSE_SWAP_DF1),
        nexus_tr(STR_PAUSE_SWAP_DF2),
        nexus_tr(STR_PAUSE_SWAP_DF3),
        nexus_tr(STR_PAUSE_SCREEN),
        nexus_tr(STR_PAUSE_FILTER),
        nexus_tr(STR_PAUSE_SCANLINES),
        nexus_tr(STR_PAUSE_TURBO),
        nexus_tr(STR_PAUSE_LEDS),
        nexus_tr(STR_PAUSE_FPS),
        nexus_tr(STR_OPT_FLOPPY_SOUND),
        nexus_tr(STR_OPT_MASTER_VOL),
        nexus_tr(STR_OPT_FLOPPY_VOL),
        nexus_tr(STR_OPT_AUTOFIRE),
        nexus_tr(STR_OPT_AUTOFIRE_SPD),
        nexus_tr(STR_OPT_MOUSE_SENS),
        nexus_tr(STR_OPT_P2_MODE),
        "Control Preset",
        nexus_tr(STR_OPT_UP_JUMP),
        nexus_tr(STR_OPT_FIRE1),
        nexus_tr(STR_OPT_FIRE2),
        nexus_tr(STR_OPT_SPACE_BTN),
        nexus_tr(STR_OPT_MOUSE_L),
        nexus_tr(STR_OPT_MOUSE_R),
        nexus_tr(STR_OPT_KEY_CROSS),
        nexus_tr(STR_OPT_KEY_CIRCLE),
        nexus_tr(STR_OPT_KEY_SQUARE),
        nexus_tr(STR_OPT_KEY_TRIANGLE),
        nexus_tr(STR_OPT_KEY_L),
        nexus_tr(STR_OPT_KEY_R),
        nexus_tr(STR_PAUSE_CAPTURE_COVER),
        nexus_tr(STR_OPT_VKBD_MOD),
        nexus_tr(STR_PAUSE_VKBD),
        nexus_tr(STR_PAUSE_RESET),
        nexus_tr(STR_OPT_AUTOSAVE_EXIT),
        nexus_tr(STR_PAUSE_EXIT_MENU)
    };
    int cur_f1 = (ctx && ctx->hw.map_fire1 >= 0) ? ctx->hw.map_fire1 : g_nexus_settings.map_fire1;
    int cur_f2 = (ctx && ctx->hw.map_fire2 >= 0) ? ctx->hw.map_fire2 : g_nexus_settings.map_fire2;
    int cur_uj = (ctx && ctx->hw.map_up_jump >= 0) ? ctx->hw.map_up_jump : g_nexus_settings.map_up_jump;
    int cur_sp = (ctx && ctx->hw.map_space >= 0) ? ctx->hw.map_space : g_nexus_settings.map_space;

    int pvis = ui_pause_vis_rows();
    float prh = ui_pause_row_h();
    float psc = ui_pause_scale();
    float pbo = prh * 0.67f;

    for (int r = 0; r < pvis; r++) {
        int i = g_pause_scroll + r;
        if (i >= PAUSE_TOTAL_ROWS) break;
        float y = 58.0f + (float)r * prh;
        int sel = (i == g_pause_sel);
        if (sel) vita2d_draw_rectangle(174, y, 608, prh - 2.0f, p.sel_bg);
        uint32_t tc = sel ? p.sel_txt : (i == 38 ? p.accent : p.text);

        char val[160] = "";
        int dc = ctx ? ctx->game.disk_count : 0;
        switch (i) {
        case 1:
        case 2: {
            int sl = g_pause_slot % 5;
            if (g_pause_slot_ok[sl] && g_pause_slot_date[sl][0])
                snprintf(val, sizeof(val), "Slot %d  %s", sl + 1, g_pause_slot_date[sl]);
            else
                snprintf(val, sizeof(val), "Slot %d (%s)", sl + 1, g_pause_slot_ok[sl] ? "OK" : nexus_tr(STR_SLOT_EMPTY));
            break;
        }
        case 3:
        case 4:
        case 5:
        case 6: {
            int d = i - 3;
            const char *curp = g_pause_df_path[d];
            if (curp[0]) {
                int matched = -1;
                for (int k = 0; k < dc; k++) {
                    if (!strcasecmp(curp, ctx->game.disks[k])) {
                        matched = k;
                        break;
                    }
                }
                const char *bn = pause_basename(curp);
                if (dc > 1 && matched >= 0)
                    snprintf(val, sizeof(val), "< %d/%d: %s >", matched + 1, dc, bn);
                else if (dc > 1)
                    snprintf(val, sizeof(val), "< %s >", bn);
                else
                    snprintf(val, sizeof(val), "%s", bn);
            } else if (dc > 1) {
                int idx = g_pause_d_idx[d];
                if (idx < 0 || idx >= dc) idx = 0;
                snprintf(val, sizeof(val), "< %d/%d (%s) >", idx + 1, dc, nexus_tr(STR_SLOT_EMPTY));
            } else {
                snprintf(val, sizeof(val), "%s", nexus_tr(STR_SLOT_EMPTY));
            }
            break;
        }
        case 7: snprintf(val, sizeof(val), "%s", nexus_tr(STR_PIC_AUTO43 + g_nexus_settings.picture_mode)); break;
        case 8: snprintf(val, sizeof(val), "%s", nexus_tr(STR_FILT_SHARP + g_nexus_settings.filter_mode)); break;
        case 9: snprintf(val, sizeof(val), "%s", nexus_tr(STR_SCAN_OFF + g_nexus_settings.scanlines)); break;
        case 10: snprintf(val, sizeof(val), "%s", turbo_on ? nexus_tr(STR_ON) : nexus_tr(STR_OFF)); break;
        case 11: snprintf(val, sizeof(val), "%s", g_nexus_settings.show_leds ? nexus_tr(STR_ON) : nexus_tr(STR_OFF)); break;
        case 12: snprintf(val, sizeof(val), "%s", g_nexus_settings.show_fps ? nexus_tr(STR_ON) : nexus_tr(STR_OFF)); break;
        case 13: snprintf(val, sizeof(val), "%s", g_nexus_settings.floppy_sound ? nexus_tr(STR_ON) : nexus_tr(STR_OFF)); break;
        case 14: snprintf(val, sizeof(val), "%d%%", g_nexus_settings.master_vol); break;
        case 15: snprintf(val, sizeof(val), "%d%%", g_nexus_settings.floppy_vol); break;
        case 16: snprintf(val, sizeof(val), "%s", autofire_mode_label(g_nexus_settings.autofire_mode)); break;
        case 17: snprintf(val, sizeof(val), "%s", autofire_spd_label(g_nexus_settings.autofire_speed)); break;
        case 18: snprintf(val, sizeof(val), "%s", mouse_sens_label(g_nexus_settings.mouse_sens)); break;
        case 19: snprintf(val, sizeof(val), "%s", p2_mode_label(g_nexus_settings.p2_mode)); break;
        case 20: {
            int all_inh = (!ctx || (ctx->hw.map_fire1 < 0 && ctx->hw.map_up_jump < 0 && ctx->hw.map_fire2 < 0 && ctx->hw.map_space < 0));
            if (ctx) {
                for (int k = 0; k < NEXUS_KEYMAP_BUTTONS && all_inh; k++) {
                    if (ctx->hw.map_keys[k] >= 0)
                        all_inh = 0;
                }
            }
            if (ctx && all_inh)
                snprintf(val, sizeof(val), "Global");
            else
                snprintf(val, sizeof(val), "%s", ctrl_preset_label(nexus_detect_ctrl_preset(cur_f1, cur_f2, cur_uj, cur_sp)));
            break;
        }
        case 21: snprintf(val, sizeof(val), "%s", btn_name(cur_uj)); break;
        case 22: snprintf(val, sizeof(val), "%s", btn_name(cur_f1)); break;
        case 23: snprintf(val, sizeof(val), "%s", btn_name(cur_f2)); break;
        case 24: snprintf(val, sizeof(val), "%s", btn_name(cur_sp)); break;
        case 25: snprintf(val, sizeof(val), "%s", btn_name(g_nexus_settings.map_mouse_l)); break;
        case 26: snprintf(val, sizeof(val), "%s", btn_name(g_nexus_settings.map_mouse_r)); break;
        case 27: snprintf(val, sizeof(val), "%s", key_name(ctx ? ctx->hw.map_keys[0] : -1)); break;
        case 28: snprintf(val, sizeof(val), "%s", key_name(ctx ? ctx->hw.map_keys[1] : -1)); break;
        case 29: snprintf(val, sizeof(val), "%s", key_name(ctx ? ctx->hw.map_keys[2] : -1)); break;
        case 30: snprintf(val, sizeof(val), "%s", key_name(ctx ? ctx->hw.map_keys[3] : -1)); break;
        case 31: snprintf(val, sizeof(val), "%s", key_name(ctx ? ctx->hw.map_keys[4] : -1)); break;
        case 32: snprintf(val, sizeof(val), "%s", key_name(ctx ? ctx->hw.map_keys[5] : -1)); break;
        case 34: snprintf(val, sizeof(val), "%s", nexus_tr(g_nexus_settings.vkbd_mod_hold ? STR_VKBD_MOD_HOLD : STR_VKBD_MOD_LOCK)); break;
        case 37: snprintf(val, sizeof(val), "%s", g_nexus_settings.autosave_exit ? nexus_tr(STR_ON) : nexus_tr(STR_OFF)); break;
        default: break;
        }
        float vw = 0.0f;
        if (val[0])
            vw = draw_fitted_right(774.0f, y + pbo, 300.0f, tc, psc - 0.04f, val);
        char lbuf[96];
        fit_truncate_text(labels[i], lbuf, sizeof(lbuf), psc, 774.0f - vw - (val[0] ? 16.0f : 0.0f) - 186.0f);
        nexus_font_draw(g_pgf, 186, (int)(y + pbo), tc, psc, lbuf);
    }

    if (PAUSE_TOTAL_ROWS > pvis) {
        float bar_h = 394.0f;
        float thumb_h = bar_h * (float)pvis / (float)PAUSE_TOTAL_ROWS;
        float max_scr = (float)(PAUSE_TOTAL_ROWS - pvis);
        float thumb_y = 58.0f + (bar_h - thumb_h) * ((float)g_pause_scroll / max_scr);
        vita2d_draw_rectangle(786, 58, 5, bar_h, p.panel_alt);
        vita2d_draw_rectangle(786, thumb_y, 5, thumb_h, p.accent);
    }

    if (g_pause_status[0]) {
        draw_fitted_left(186.0f, 478.0f, 590.0f, p.ok, 0.76f, g_pause_status);
    }

    const NexusPsHintItem phints[4] = {
        { NEXUS_PS_CROSS, nexus_tr(STR_APPLY), 0.0f },
        { NEXUS_PS_SELECT, nexus_tr(STR_PAUSE_RESUME), 0.0f },
        { NEXUS_PS_CIRCLE, nexus_tr(STR_PAUSE_RESUME), 0.0f },
        { NEXUS_PS_START, nexus_tr(STR_PAUSE_QUIT_VITA), 0.0f }
    };
    nexus_draw_ps_hint_row(g_pgf, 180.0f, 786.0f, 495.0f, p.text, 0.70f, phints, 4);

    if (g_pause_disk_mode != 0) {
        char mtitle[256];
        static const int sw_ids[4] = { STR_PAUSE_SWAP_DF0, STR_PAUSE_SWAP_DF1, STR_PAUSE_SWAP_DF2, STR_PAUSE_SWAP_DF3 };
        const char *drv_hdr = nexus_tr(sw_ids[g_pause_disk_drv]);
        if (g_pause_disk_mode == 1)
            snprintf(mtitle, sizeof(mtitle), "%s (DF%d:)", drv_hdr, g_pause_disk_drv);
        else
            snprintf(mtitle, sizeof(mtitle), "DF%d: %s", g_pause_disk_drv, g_br_dir);
        draw_modal_shell(&p, mtitle, 184, 52, 592, 438);

        const char *curp = g_pause_df_path[g_pause_disk_drv];
        char sub[192];
        snprintf(sub, sizeof(sub), "DF%d: %s", g_pause_disk_drv, curp[0] ? pause_basename(curp) : nexus_tr(STR_SLOT_EMPTY));
        draw_fitted_left(204.0f, 102.0f, 552.0f, p.text_dim, 0.72f, sub);

        int dc = ctx ? ctx->game.disk_count : 0;
        int total = (g_pause_disk_mode == 1) ? (dc + 2) : g_br_count;
        int vis = ui_modal_vis_rows();
        float drh = 330.0f / (float)vis;
        float dsc = ui_modal_val_scale();
        float dbo = drh * 0.65f;
        for (int r = 0; r < vis; r++) {
            int idx = g_pause_disk_scroll + r;
            if (idx >= total)
                break;
            float y = 112.0f + (float)r * drh;
            int sel = (idx == g_pause_disk_sel);
            if (sel)
                vita2d_draw_rectangle(196, y, 560, drh - 3.0f, p.sel_bg);
            char row_txt[256] = "";
            uint32_t rc = sel ? p.sel_txt : p.text;
            if (g_pause_disk_mode == 1) {
                if (idx < dc) {
                    const char *dp = ctx->game.disks[idx];
                    char tag[16] = "";
                    for (int k = 0; k < 4; k++) {
                        if (g_pause_df_path[k][0] && !strcasecmp(g_pause_df_path[k], dp)) {
                            snprintf(tag, sizeof(tag), " [DF%d]", k);
                            break;
                        }
                    }
                    snprintf(row_txt, sizeof(row_txt), "Disk %d: %s%s", idx + 1, pause_basename(dp), tag);
                    if (!sel && tag[0])
                        rc = p.ok;
                } else if (idx == dc) {
                    snprintf(row_txt, sizeof(row_txt), "[DIR] Sfoglia Floppy (ux0:)...");
                    if (!sel) rc = p.accent;
                } else {
                    snprintf(row_txt, sizeof(row_txt), "[Eject] %s (DF%d:)", nexus_tr(STR_SLOT_EMPTY), g_pause_disk_drv);
                    if (!sel) rc = p.text_dim;
                }
            } else {
                snprintf(row_txt, sizeof(row_txt), g_br_is_dir[idx] ? "[DIR] %s" : "      %s", g_br_items[idx]);
                if (!sel && g_br_is_dir[idx]) rc = p.accent;
            }
            char line[256];
            fit_truncate_text(row_txt, line, sizeof(line), dsc, 540.0f);
            nexus_font_draw(g_pgf, 206, (int)(y + dbo), rc, dsc, line);
        }

        if (total > vis) {
            float bh = 326.0f;
            float th = bh * (float)vis / (float)total;
            if (th < 18.0f) th = 18.0f;
            float ms = (float)(total - vis);
            float ty = 112.0f + (bh - th) * ((float)g_pause_disk_scroll / ms);
            vita2d_draw_rectangle(762, 112, 5, bh, p.panel_alt);
            vita2d_draw_rectangle(762, ty, 5, th, p.accent);
        }

        const NexusPsHintItem dhints[2] = {
            { NEXUS_PS_CROSS, "OK", 0.0f },
            { NEXUS_PS_CIRCLE, nexus_tr(STR_BACK), 0.0f }
        };
        nexus_draw_ps_hint_row(g_pgf, 204.0f, 760.0f, 456.0f, p.text, 0.72f, dhints, 2);
    }

    if (g_pause_slot_mode != 0) {
        draw_modal_shell(&p, nexus_tr(g_pause_slot_mode == 1 ? STR_PAUSE_SAVE_SLOT : STR_PAUSE_LOAD_SLOT), 80, 48, 800, 448);
        float srh = 66.0f;
        for (int s = 0; s < 5; s++) {
            float y = 100.0f + (float)s * srh;
            int sel = (s == g_pause_slot_sel);
            uint32_t bg = sel ? p.sel_bg : p.toolbar_btn;
            uint32_t tc = sel ? p.sel_txt : p.text;
            draw_box(96, y, 292, srh - 4.0f, bg, p.border, p.border_light);
            if (g_pause_slot_ok[s] && g_pause_slot_tex[s]) {
                float tw = (float)vita2d_texture_get_width(g_pause_slot_tex[s]);
                float th = (float)vita2d_texture_get_height(g_pause_slot_tex[s]);
                if (tw > 0.0f && th > 0.0f) {
                    float dh = srh - 10.0f;
                    float dw = dh * 4.0f / 3.0f;
                    vita2d_draw_texture_scale(g_pause_slot_tex[s], 102.0f, y + 3.0f, dw / tw, dh / th);
                }
            } else {
                draw_box(102, y + 3, 74, srh - 10.0f, p.panel, p.border, p.border_light);
                draw_fitted_centered(102.0f, y + 36.0f, 74.0f, sel ? p.sel_txt : p.text_dim, 0.56f, g_pause_slot_ok[s] ? "--" : nexus_tr(STR_SLOT_EMPTY));
            }
            char slbl[32];
            snprintf(slbl, sizeof(slbl), "Slot %d", s + 1);
            draw_fitted_left(186.0f, y + 25.0f, 194.0f, tc, 0.78f, slbl);
            draw_fitted_left(186.0f, y + 49.0f, 194.0f, sel ? p.sel_txt : p.text_dim, 0.72f, g_pause_slot_ok[s] ? (g_pause_slot_date[s][0] ? g_pause_slot_date[s] : "OK") : nexus_tr(STR_SLOT_EMPTY));
        }

        draw_box(402, 100, 462, 330, p.panel, p.accent, p.border_light);
        int hs = g_pause_slot_sel;
        if (g_pause_slot_ok[hs] && g_pause_slot_tex[hs]) {
            float tw = (float)vita2d_texture_get_width(g_pause_slot_tex[hs]);
            float th = (float)vita2d_texture_get_height(g_pause_slot_tex[hs]);
            if (tw > 0.0f && th > 0.0f) {
                float pw = 368.0f;
                float ph = 276.0f;
                vita2d_draw_texture_scale(g_pause_slot_tex[hs], 449.0f, 108.0f, pw / tw, ph / th);
            }
        } else {
            draw_box(449, 108, 368, 276, 0xFF0A0E16u, p.border, p.border_light);
            draw_fitted_centered(449.0f, 252.0f, 368.0f, p.text_dim, 0.90f, nexus_tr(g_pause_slot_ok[hs] ? STR_NO_PREVIEW : STR_SLOT_EMPTY));
        }
        char cap[64];
        snprintf(cap, sizeof(cap), "Slot %d  -  %s", hs + 1,
                 g_pause_slot_ok[hs] ? (g_pause_slot_date[hs][0] ? g_pause_slot_date[hs] : "OK") : nexus_tr(STR_SLOT_EMPTY));
        draw_fitted_centered(410.0f, 414.0f, 446.0f, p.accent, 0.78f, cap);

        const NexusPsHintItem shints[4] = {
            { NEXUS_PS_CROSS, "OK", 0.0f },
            { NEXUS_PS_TRIANGLE, nexus_tr(STR_SLOT_DELETE), 0.0f },
            { NEXUS_PS_CIRCLE, nexus_tr(STR_BACK), 0.0f },
            { NEXUS_PS_DPAD, "Slot 1-5", 0.0f }
        };
        nexus_draw_ps_hint_row(g_pgf, 96.0f, 864.0f, 460.0f, p.text, 0.72f, shints, 4);
    }

    if (g_kp_active)
        draw_key_picker(&p);
}

void nexus_ui_draw_exit_overlay(const char *msg)
{
    if (!g_pgf && !g_ttf)
        return;
    UiPalette p = get_ui_palette(g_nexus_settings.theme);
    vita2d_draw_rectangle(0, 0, 960, 544, 0xE6000000u);
    draw_modal_shell(&p, nexus_tr(STR_APP_TITLE), 240, 204, 480, 124);
    if (msg)
        draw_fitted_centered(252.0f, 298.0f, 456.0f, p.text, 1.0f, msg);
}
