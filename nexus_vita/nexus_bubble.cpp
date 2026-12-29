#include "nexus_bubble.h"
#include "nexus_lang.h"
#include <psp2/appmgr.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/dirent.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/promoterutil.h>
#include <psp2/sysmodule.h>
#include <openssl/sha.h>
#include <archive.h>
#include <archive_entry.h>
#include <png.h>
#include <jpeglib.h>
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NEXUS_SKIP_BUBBLE_PATH "ux0:data/amiganexus/skip_bubble.flag"

static uint32_t read_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void write_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static uint16_t read_le16(const uint8_t *p)
{
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static void write_be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)((v >> 24) & 0xFFu);
    p[1] = (uint8_t)((v >> 16) & 0xFFu);
    p[2] = (uint8_t)((v >> 8) & 0xFFu);
    p[3] = (uint8_t)(v & 0xFFu);
}

static void write_be64(uint8_t *p, uint64_t v)
{
    write_be32(p, (uint32_t)(v >> 32));
    write_be32(p + 4, (uint32_t)(v & 0xFFFFFFFFu));
}

static uint32_t read_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static uint32_t fnv1a_hash(const char *s)
{
    uint32_t h = 2166136261u;
    if (!s)
        return h;
    for (size_t i = 0; s[i]; i++) {
        h ^= (unsigned char)s[i];
        h *= 16777619u;
    }
    return h;
}

static void utf8_trunc(const char *src, char *out, size_t max_bytes)
{
    if (!out || max_bytes == 0)
        return;
    if (!src || !src[0]) {
        out[0] = '\0';
        return;
    }
    size_t n = strlen(src);
    if (n < max_bytes) {
        memcpy(out, src, n + 1);
        return;
    }
    size_t keep = max_bytes - 1;
    while (keep > 0 && ((unsigned char)src[keep] & 0xC0u) == 0x80u)
        keep--;
    memcpy(out, src, keep);
    out[keep] = '\0';
}

static void rm_tree_recursive(const char *path)
{
    if (!path || !path[0])
        return;
    SceUID dfd = sceIoDopen(path);
    if (dfd >= 0) {
        SceIoDirent ent;
        while (sceIoDread(dfd, &ent) > 0) {
            if (!strcmp(ent.d_name, ".") || !strcmp(ent.d_name, ".."))
                continue;
            char sub[NEXUS_MAX_PATH];
            snprintf(sub, sizeof(sub), "%s/%s", path, ent.d_name);
            if (SCE_S_ISDIR(ent.d_stat.st_mode))
                rm_tree_recursive(sub);
            else
                sceIoRemove(sub);
        }
        sceIoDclose(dfd);
        sceIoRmdir(path);
    } else {
        sceIoRemove(path);
    }
}

static int resolve_app_asset(const char *rel_path, char *out_path, size_t out_sz)
{
    snprintf(out_path, out_sz, "app0:%s", rel_path);
    if (nexus_file_exists(out_path))
        return 1;
    snprintf(out_path, out_sz, "ux0:app/AMGNXS001/%s", rel_path);
    if (nexus_file_exists(out_path))
        return 1;
    snprintf(out_path, out_sz, "app0:%s", rel_path);
    return 0;
}

static int copy_binary_file_cb(const char *src, const char *dst, const char *stage, NexusBubbleProgressCb cb, void *user, int pct_from, int pct_to)
{
    FILE *in = fopen(src, "rb");
    if (!in)
        return 0;
    fseek(in, 0, SEEK_END);
    long total = ftell(in);
    fseek(in, 0, SEEK_SET);
    FILE *out = fopen(dst, "wb");
    if (!out) {
        fclose(in);
        return 0;
    }
    const size_t chunk_sz = 131072u;
    uint8_t *buf = (uint8_t *)malloc(chunk_sz);
    if (!buf) {
        fclose(in);
        fclose(out);
        return 0;
    }
    size_t n;
    long done = 0;
    int ok = 1;
    int last_pct = -1;
    while ((n = fread(buf, 1, chunk_sz, in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) {
            ok = 0;
            break;
        }
        done += (long)n;
        if (cb && total > 0 && pct_to > pct_from) {
            int p = pct_from + (int)((long long)(pct_to - pct_from) * done / total);
            if (p != last_pct) {
                last_pct = p;
                cb(stage, p, user);
            }
        }
    }
    free(buf);
    fclose(in);
    if (fclose(out) != 0)
        ok = 0;
    return ok;
}

static int copy_binary_file(const char *src, const char *dst)
{
    return copy_binary_file_cb(src, dst, NULL, NULL, NULL, 0, 0);
}

static void safe_clean_key_file(const char *clean_key, char *out, size_t out_sz)
{
    size_t j = 0;
    for (size_t i = 0; clean_key && clean_key[i] && j + 1 < out_sz; i++) {
        char c = clean_key[i];
        out[j++] = (isalnum((unsigned char)c) || c == '-' || c == '_') ? c : '_';
    }
    if (j == 0 && out_sz > 1)
        out[j++] = 'g';
    out[j] = '\0';
}

static int read_bubble_cfg_path(const char *cfg_path, NexusGameEntry *out_g, char *out_tid, size_t tid_sz)
{
    FILE *f = fopen(cfg_path, "rb");
    if (!f)
        return 0;
    memset(out_g, 0, sizeof(*out_g));
    out_g->preset_hint = NEXUS_PRESET_A1200_JIT;
    if (out_tid && tid_sz > 0)
        out_tid[0] = '\0';
    char line[NEXUS_MAX_PATH + 64];
    while (fgets(line, sizeof(line), f)) {
        size_t l = strlen(line);
        while (l > 0 && (line[l - 1] == '\n' || line[l - 1] == '\r'))
            line[--l] = '\0';
        char *eq = strchr(line, '=');
        if (!eq)
            continue;
        *eq = '\0';
        const char *k = line;
        const char *v = eq + 1;
        if (!strcmp(k, "tid") && out_tid && tid_sz > 0)
            snprintf(out_tid, tid_sz, "%s", v);
        else if (!strcmp(k, "title"))
            snprintf(out_g->title, sizeof(out_g->title), "%s", v);
        else if (!strcmp(k, "clean_key"))
            snprintf(out_g->clean_key, sizeof(out_g->clean_key), "%s", v);
        else if (!strcmp(k, "path")) {
            snprintf(out_g->primary_path, sizeof(out_g->primary_path), "%s", v);
            snprintf(out_g->disks[0], sizeof(out_g->disks[0]), "%s", v);
            out_g->disk_count = 1;
        }
        else if (!strcmp(k, "format"))
            out_g->format = atoi(v);
        else if (!strcmp(k, "is_rdb_hdf"))
            out_g->is_rdb_hdf = atoi(v);
        else if (!strcmp(k, "is_archive_whd"))
            out_g->is_archive_whd = atoi(v);
        else if (!strcmp(k, "preset_hint"))
            out_g->preset_hint = atoi(v);
        else if (!strcmp(k, "disk_count"))
            out_g->disk_count = atoi(v);
        else if (!strncmp(k, "disk", 4) && k[4] >= '0' && k[4] <= '9') {
            int di = atoi(k + 4);
            if (di >= 0 && di < NEXUS_MAX_DISKS) {
                snprintf(out_g->disks[di], sizeof(out_g->disks[di]), "%s", v);
                if (out_g->disk_count <= di)
                    out_g->disk_count = di + 1;
            }
        }
    }
    fclose(f);
    if (out_g->disk_count < 1)
        out_g->disk_count = 1;
    if (out_g->disk_count > NEXUS_MAX_DISKS)
        out_g->disk_count = NEXUS_MAX_DISKS;
    return out_g->primary_path[0] != '\0' && out_g->title[0] != '\0';
}

static int write_bubble_cfg_file(const char *cfg_path, const char *tid, const NexusGameEntry *g, const char *title)
{
    FILE *f = fopen(cfg_path, "wb");
    if (!f)
        return 0;
    fprintf(f, "tid=%s\n", tid);
    fprintf(f, "title=%s\n", (title && title[0]) ? title : g->title);
    fprintf(f, "clean_key=%s\n", g->clean_key);
    fprintf(f, "path=%s\n", g->primary_path);
    fprintf(f, "disk_count=%d\n", g->disk_count);
    for (int i = 0; i < g->disk_count && i < NEXUS_MAX_DISKS; i++)
        fprintf(f, "disk%d=%s\n", i, g->disks[i]);
    fprintf(f, "format=%d\n", g->format);
    fprintf(f, "is_rdb_hdf=%d\n", g->is_rdb_hdf);
    fprintf(f, "is_archive_whd=%d\n", g->is_archive_whd);
    fprintf(f, "preset_hint=%d\n", g->preset_hint);
    fclose(f);
    return 1;
}

static void save_bubble_style(const NexusGameEntry *g, const NexusBubbleStyle *st)
{
    if (!g || !st)
        return;
    nexus_mkdir_p(NEXUS_BUBBLES_DIR);
    char sk[128];
    safe_clean_key_file(g->clean_key, sk, sizeof(sk));
    char path[NEXUS_MAX_PATH];
    snprintf(path, sizeof(path), "%s/%s.style", NEXUS_BUBBLES_DIR, sk);
    FILE *f = fopen(path, "wb");
    if (!f)
        return;
    fprintf(f, "title=%s\n", st->title);
    fprintf(f, "icon_mode=%d\n", st->icon_mode);
    fprintf(f, "bg_mode=%d\n", st->bg_mode);
    fprintf(f, "show_badge=%d\n", st->show_badge);
    fprintf(f, "custom_icon=%s\n", st->custom_icon);
    fprintf(f, "custom_bg=%s\n", st->custom_bg);
    fprintf(f, "startup_mode=%d\n", st->startup_mode);
    fprintf(f, "startup_placement=%d\n", st->startup_placement);
    fprintf(f, "custom_startup=%s\n", st->custom_startup);
    fprintf(f, "manual_dir=%s\n", st->manual_dir);
    fclose(f);
}

void nexus_bubble_style_load(const NexusGameEntry *g, NexusBubbleStyle *out_style)
{
    if (!out_style)
        return;
    memset(out_style, 0, sizeof(*out_style));
    out_style->icon_mode = NEXUS_BICON_AUTO;
    out_style->bg_mode = NEXUS_BBG_COVER_DARK;
    out_style->show_badge = 1;
    out_style->startup_mode = NEXUS_BSTART_AUTO;
    out_style->startup_placement = NEXUS_BPLACE_A1;
    if (!g)
        return;
    snprintf(out_style->title, sizeof(out_style->title), "%s", g->title);

    char sk[128];
    safe_clean_key_file(g->clean_key, sk, sizeof(sk));
    char path[NEXUS_MAX_PATH];
    snprintf(path, sizeof(path), "%s/%s.style", NEXUS_BUBBLES_DIR, sk);
    FILE *f = fopen(path, "rb");
    if (!f)
        return;
    char line[NEXUS_MAX_PATH + 64];
    while (fgets(line, sizeof(line), f)) {
        size_t l = strlen(line);
        while (l > 0 && (line[l - 1] == '\n' || line[l - 1] == '\r'))
            line[--l] = '\0';
        char *eq = strchr(line, '=');
        if (!eq)
            continue;
        *eq = '\0';
        const char *k = line;
        const char *v = eq + 1;
        if (!strcmp(k, "title") && v[0])
            snprintf(out_style->title, sizeof(out_style->title), "%s", v);
        else if (!strcmp(k, "icon_mode"))
            out_style->icon_mode = atoi(v);
        else if (!strcmp(k, "bg_mode"))
            out_style->bg_mode = atoi(v);
        else if (!strcmp(k, "show_badge"))
            out_style->show_badge = atoi(v) ? 1 : 0;
        else if (!strcmp(k, "custom_icon"))
            snprintf(out_style->custom_icon, sizeof(out_style->custom_icon), "%s", v);
        else if (!strcmp(k, "custom_bg"))
            snprintf(out_style->custom_bg, sizeof(out_style->custom_bg), "%s", v);
        else if (!strcmp(k, "startup_mode"))
            out_style->startup_mode = atoi(v);
        else if (!strcmp(k, "startup_placement"))
            out_style->startup_placement = atoi(v);
        else if (!strcmp(k, "custom_startup"))
            snprintf(out_style->custom_startup, sizeof(out_style->custom_startup), "%s", v);
        else if (!strcmp(k, "manual_dir"))
            snprintf(out_style->manual_dir, sizeof(out_style->manual_dir), "%s", v);
    }
    fclose(f);
    if (out_style->icon_mode < 0 || out_style->icon_mode >= NEXUS_BICON_COUNT)
        out_style->icon_mode = NEXUS_BICON_AUTO;
    if (out_style->bg_mode < 0 || out_style->bg_mode >= NEXUS_BBG_COUNT)
        out_style->bg_mode = NEXUS_BBG_COVER_DARK;
    if (out_style->startup_mode < 0 || out_style->startup_mode >= NEXUS_BSTART_COUNT)
        out_style->startup_mode = NEXUS_BSTART_AUTO;
    if (out_style->startup_placement < 0 || out_style->startup_placement >= NEXUS_BPLACE_COUNT)
        out_style->startup_placement = NEXUS_BPLACE_A1;
    if (!out_style->manual_dir[0]) {
        auto norm_tok = [](const char *src, char *out, size_t out_sz) {
            if (!out || out_sz == 0)
                return;
            out[0] = '\0';
            if (!src || !src[0])
                return;
            const char *base = strrchr(src, '/');
            base = base ? (base + 1) : src;
            char tmp[256];
            snprintf(tmp, sizeof(tmp), "%s", base);
            char *dot = strrchr(tmp, '.');
            if (dot && dot != tmp)
                *dot = '\0';
            size_t j = 0;
            int in_par = 0;
            int in_brk = 0;
            for (size_t i = 0; tmp[i] && j + 1 < out_sz; i++) {
                char c = tmp[i];
                if (c == '(') { in_par++; continue; }
                if (c == ')' && in_par > 0) { in_par--; continue; }
                if (c == '[') { in_brk++; continue; }
                if (c == ']' && in_brk > 0) { in_brk--; continue; }
                if (in_par || in_brk)
                    continue;
                if (isalnum((unsigned char)c))
                    out[j++] = (char)tolower((unsigned char)c);
            }
            out[j] = '\0';
        };

        char stem[256] = {0};
        const char *pb = strrchr(g->primary_path, '/');
        pb = pb ? (pb + 1) : g->primary_path;
        snprintf(stem, sizeof(stem), "%s", pb);
        char *sdot = strrchr(stem, '.');
        if (sdot && sdot != stem)
            *sdot = '\0';

        const char *cands[4] = { sk, g->clean_key, g->title, stem };
        static const char *const mexts[4] = { ".zip", ".png", ".jpg", ".jpeg" };
        for (int ci = 0; ci < 4 && !out_style->manual_dir[0]; ci++) {
            if (!cands[ci][0])
                continue;
            char mp[NEXUS_MAX_PATH];
            snprintf(mp, sizeof(mp), "%s/%s", NEXUS_MANUALS_DIR, cands[ci]);
            if (nexus_dir_exists(mp)) {
                snprintf(out_style->manual_dir, sizeof(out_style->manual_dir), "%s", mp);
                break;
            }
            for (int ei = 0; ei < 4; ei++) {
                snprintf(mp, sizeof(mp), "%s/%s%s", NEXUS_MANUALS_DIR, cands[ci], mexts[ei]);
                if (nexus_file_exists(mp)) {
                    snprintf(out_style->manual_dir, sizeof(out_style->manual_dir), "%s", mp);
                    break;
                }
            }
        }

        if (!out_style->manual_dir[0]) {
            char nk[128], nt[128], ns[128];
            norm_tok(g->clean_key, nk, sizeof(nk));
            norm_tok(g->title, nt, sizeof(nt));
            norm_tok(stem, ns, sizeof(ns));
            SceUID dfd = sceIoDopen(NEXUS_MANUALS_DIR);
            if (dfd >= 0) {
                SceIoDirent ent;
                while (sceIoDread(dfd, &ent) > 0 && !out_style->manual_dir[0]) {
                    if (ent.d_name[0] == '.')
                        continue;
                    int is_dir = SCE_S_ISDIR(ent.d_stat.st_mode);
                    size_t nl = strlen(ent.d_name);
                    int is_ok = is_dir ||
                                (nl > 4 && (!strcasecmp(ent.d_name + nl - 4, ".zip") || !strcasecmp(ent.d_name + nl - 4, ".png") || !strcasecmp(ent.d_name + nl - 4, ".jpg"))) ||
                                (nl > 5 && !strcasecmp(ent.d_name + nl - 5, ".jpeg"));
                    if (!is_ok)
                        continue;
                    char ne[128];
                    norm_tok(ent.d_name, ne, sizeof(ne));
                    if (!ne[0])
                        continue;
                    if ((nk[0] && !strcmp(ne, nk)) || (nt[0] && !strcmp(ne, nt)) || (ns[0] && !strcmp(ne, ns))) {
                        snprintf(out_style->manual_dir, sizeof(out_style->manual_dir), "%s/%s", NEXUS_MANUALS_DIR, ent.d_name);
                    }
                }
                sceIoDclose(dfd);
            }
        }

        if (!out_style->manual_dir[0] && !g->is_archive_whd && nexus_dir_exists(g->primary_path)) {
            static const char *const sub[4] = { "manual", "Manual", "manuals", "Manuals" };
            for (int si = 0; si < 4; si++) {
                char mp[NEXUS_MAX_PATH];
                snprintf(mp, sizeof(mp), "%s/%s", g->primary_path, sub[si]);
                if (nexus_dir_exists(mp)) {
                    snprintf(out_style->manual_dir, sizeof(out_style->manual_dir), "%s", mp);
                    break;
                }
            }
        }
    }
}

int nexus_bubble_supported(const NexusGameEntry *g)
{
    if (!g)
        return 0;
    return g->format == NEXUS_FMT_WHDLOAD ||
           g->format == NEXUS_FMT_LHA ||
           g->format == NEXUS_FMT_HDF ||
           g->format == NEXUS_FMT_ADF ||
           g->format == NEXUS_FMT_IPF ||
           g->format == NEXUS_FMT_DMS ||
           g->format == NEXUS_FMT_CD32;
}

void nexus_bubble_get_titleid(const NexusGameEntry *g, char *out_tid, size_t out_sz)
{
    if (!out_tid || out_sz < 10)
        return;
    out_tid[0] = '\0';
    if (!g)
        return;

    char sk[128];
    safe_clean_key_file(g->clean_key, sk, sizeof(sk));
    char id_file[NEXUS_MAX_PATH];
    snprintf(id_file, sizeof(id_file), "%s/%s.id", NEXUS_BUBBLES_DIR, sk);
    FILE *f = fopen(id_file, "rb");
    if (f) {
        char buf[32] = {0};
        if (fgets(buf, sizeof(buf), f)) {
            size_t l = strlen(buf);
            while (l > 0 && (buf[l - 1] == '\n' || buf[l - 1] == '\r' || buf[l - 1] == ' '))
                buf[--l] = '\0';
            if (l == 9 && !strncmp(buf, "ANXB", 4)) {
                snprintf(out_tid, out_sz, "%s", buf);
                fclose(f);
                return;
            }
        }
        fclose(f);
    }

    char seed[NEXUS_MAX_PATH + 140];
    snprintf(seed, sizeof(seed), "%s|%s", g->clean_key, g->primary_path);
    uint32_t h = fnv1a_hash(seed);
    uint32_t base = 10000u + (h % 90000u);

    for (uint32_t off = 0; off < 1000u; off++) {
        uint32_t num = 10000u + (((base - 10000u) + off) % 90000u);
        char cand[16];
        snprintf(cand, sizeof(cand), "ANXB%05u", (unsigned int)num);

        char app_dir[NEXUS_MAX_PATH];
        snprintf(app_dir, sizeof(app_dir), "ux0:app/%s", cand);
        if (!nexus_dir_exists(app_dir)) {
            snprintf(out_tid, out_sz, "%s", cand);
            return;
        }
        char cfg_p[NEXUS_MAX_PATH];
        snprintf(cfg_p, sizeof(cfg_p), "%s/%s.cfg", NEXUS_BUBBLES_DIR, cand);
        NexusGameEntry ex;
        if (read_bubble_cfg_path(cfg_p, &ex, NULL, 0) &&
            !strcasecmp(ex.primary_path, g->primary_path)) {
            snprintf(out_tid, out_sz, "%s", cand);
            return;
        }
    }
    snprintf(out_tid, out_sz, "ANXB%05u", (unsigned int)base);
}

int nexus_bubble_is_installed(const NexusGameEntry *g, char *out_tid, size_t out_sz)
{
    if (!nexus_bubble_supported(g))
        return 0;
    char tid[16];
    nexus_bubble_get_titleid(g, tid, sizeof(tid));
    if (out_tid && out_sz > 0)
        snprintf(out_tid, out_sz, "%s", tid);
    char eb[NEXUS_MAX_PATH];
    char bt[NEXUS_MAX_PATH];
    snprintf(eb, sizeof(eb), "ux0:app/%s/eboot.bin", tid);
    snprintf(bt, sizeof(bt), "ux0:app/%s/bubble.cfg", tid);
    return nexus_file_exists(eb) && nexus_file_exists(bt);
}

static int decode_png_rgba(const char *path, uint8_t **out_buf, int *out_w, int *out_h)
{
    FILE *fp = fopen(path, "rb");
    if (!fp)
        return 0;
    uint8_t sig[8];
    if (fread(sig, 1, 8, fp) != 8 || png_sig_cmp(sig, 0, 8) != 0) {
        fclose(fp);
        return 0;
    }
    png_structp png_ptr = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    if (!png_ptr) {
        fclose(fp);
        return 0;
    }
    png_infop info_ptr = png_create_info_struct(png_ptr);
    if (!info_ptr) {
        png_destroy_read_struct(&png_ptr, NULL, NULL);
        fclose(fp);
        return 0;
    }
    png_bytep *rows = NULL;
    uint8_t *buf = NULL;
    if (setjmp(png_jmpbuf(png_ptr))) {
        free(rows);
        free(buf);
        png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
        fclose(fp);
        return 0;
    }
    png_init_io(png_ptr, fp);
    png_set_sig_bytes(png_ptr, 8);
    png_read_info(png_ptr, info_ptr);

    int w = (int)png_get_image_width(png_ptr, info_ptr);
    int h = (int)png_get_image_height(png_ptr, info_ptr);
    png_byte ct = png_get_color_type(png_ptr, info_ptr);
    png_byte bd = png_get_bit_depth(png_ptr, info_ptr);
    if (w <= 0 || h <= 0 || w > 2048 || h > 2048) {
        png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
        fclose(fp);
        return 0;
    }
    if (bd == 16) png_set_strip_16(png_ptr);
    if (ct == PNG_COLOR_TYPE_PALETTE) png_set_palette_to_rgb(png_ptr);
    if (ct == PNG_COLOR_TYPE_GRAY && bd < 8) png_set_expand_gray_1_2_4_to_8(png_ptr);
    if (png_get_valid(png_ptr, info_ptr, PNG_INFO_tRNS)) png_set_tRNS_to_alpha(png_ptr);
    if (ct == PNG_COLOR_TYPE_RGB || ct == PNG_COLOR_TYPE_GRAY || ct == PNG_COLOR_TYPE_PALETTE)
        png_set_filler(png_ptr, 0xFF, PNG_FILLER_AFTER);
    if (ct == PNG_COLOR_TYPE_GRAY || ct == PNG_COLOR_TYPE_GRAY_ALPHA)
        png_set_gray_to_rgb(png_ptr);
    png_read_update_info(png_ptr, info_ptr);

    buf = (uint8_t *)malloc((size_t)w * (size_t)h * 4u);
    rows = (png_bytep *)malloc((size_t)h * sizeof(png_bytep));
    if (!buf || !rows) {
        free(rows);
        free(buf);
        png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
        fclose(fp);
        return 0;
    }
    for (int y = 0; y < h; y++)
        rows[y] = buf + (size_t)y * (size_t)w * 4u;
    png_read_image(png_ptr, rows);
    png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
    free(rows);
    fclose(fp);

    *out_buf = buf;
    *out_w = w;
    *out_h = h;
    return 1;
}

typedef struct {
    struct jpeg_error_mgr pub;
    jmp_buf env;
} JpgErr;

static void jpg_err_exit(j_common_ptr cinfo)
{
    JpgErr *e = (JpgErr *)cinfo->err;
    longjmp(e->env, 1);
}

static int decode_jpeg_rgba(const char *path, uint8_t **out_buf, int *out_w, int *out_h)
{
    FILE *fp = fopen(path, "rb");
    if (!fp)
        return 0;
    struct jpeg_decompress_struct cinfo;
    JpgErr jerr;
    memset(&cinfo, 0, sizeof(cinfo));
    cinfo.err = jpeg_std_error(&jerr.pub);
    jerr.pub.error_exit = jpg_err_exit;

    uint8_t *buf = NULL;
    uint8_t *row = NULL;
    if (setjmp(jerr.env)) {
        free(row);
        free(buf);
        jpeg_destroy_decompress(&cinfo);
        fclose(fp);
        return 0;
    }
    jpeg_create_decompress(&cinfo);
    jpeg_stdio_src(&cinfo, fp);
    jpeg_read_header(&cinfo, TRUE);
    cinfo.out_color_space = JCS_RGB;
    jpeg_start_decompress(&cinfo);

    int w = (int)cinfo.output_width;
    int h = (int)cinfo.output_height;
    int ch = (int)cinfo.output_components;
    if (w <= 0 || h <= 0 || w > 2048 || h > 2048 || ch < 3) {
        jpeg_destroy_decompress(&cinfo);
        fclose(fp);
        return 0;
    }
    buf = (uint8_t *)malloc((size_t)w * (size_t)h * 4u);
    row = (uint8_t *)malloc((size_t)w * (size_t)ch);
    if (!buf || !row) {
        free(row);
        free(buf);
        jpeg_destroy_decompress(&cinfo);
        fclose(fp);
        return 0;
    }
    int y = 0;
    while ((int)cinfo.output_scanline < h) {
        JSAMPROW ptrs[1] = { row };
        jpeg_read_scanlines(&cinfo, ptrs, 1);
        uint8_t *dst = buf + (size_t)y * (size_t)w * 4u;
        for (int x = 0; x < w; x++) {
            dst[x * 4 + 0] = row[x * ch + 0];
            dst[x * 4 + 1] = row[x * ch + 1];
            dst[x * 4 + 2] = row[x * ch + 2];
            dst[x * 4 + 3] = 255;
        }
        y++;
    }
    jpeg_finish_decompress(&cinfo);
    jpeg_destroy_decompress(&cinfo);
    free(row);
    fclose(fp);

    *out_buf = buf;
    *out_w = w;
    *out_h = h;
    return 1;
}

static int decode_image_file(const char *path, uint8_t **out_buf, int *out_w, int *out_h)
{
    if (!path || !path[0])
        return 0;
    if (decode_png_rgba(path, out_buf, out_w, out_h))
        return 1;
    return decode_jpeg_rgba(path, out_buf, out_w, out_h);
}

static int decode_cover_rgba(const NexusGameEntry *g, uint8_t **out_buf, int *out_w, int *out_h)
{
    if (!g)
        return 0;
    NexusGameEntry tmp = *g;
    if (!tmp.cover_path[0])
        nexus_find_cover(&tmp);
    return decode_image_file(tmp.cover_path, out_buf, out_w, out_h);
}

static void put_px(uint8_t *img, int iw, int ih, int x, int y, uint8_t r, uint8_t g, uint8_t b)
{
    if (x < 0 || y < 0 || x >= iw || y >= ih)
        return;
    uint8_t *p = img + ((size_t)y * (size_t)iw + (size_t)x) * 4u;
    p[0] = r;
    p[1] = g;
    p[2] = b;
    p[3] = 255;
}

static void fill_rect(uint8_t *img, int iw, int ih, int rx, int ry, int rw, int rh, uint8_t r, uint8_t g, uint8_t b)
{
    for (int y = ry; y < ry + rh; y++) {
        for (int x = rx; x < rx + rw; x++) {
            put_px(img, iw, ih, x, y, r, g, b);
        }
    }
}

static void draw_mini_glyph(uint8_t *img, int iw, int ih, int gx, int gy, char ch, uint8_t r, uint8_t g, uint8_t b)
{
    static const struct { char c; uint16_t bits; } map[] = {
        { 'W', 0x47FE }, { 'H', 0x5BEA }, { 'D', 0x76D6 }, { 'L', 0x4927 },
        { 'A', 0x2BEA }, { 'F', 0x79C4 }, { '0', 0x7B6F }, { '1', 0x2C97 },
        { '2', 0x73E7 }, { '3', 0x739F }, { '4', 0x5BE9 }, { '5', 0x79CF },
        { '6', 0x79EF }, { '7', 0x7249 }, { '8', 0x7BEF }, { '9', 0x7BCF },
        { 'B', 0x76EE }, { 'C', 0x7927 }, { 'E', 0x79E7 }, { 'G', 0x796F },
        { 'I', 0x7497 }, { 'J', 0x726E }, { 'K', 0x5AE5 }, { 'M', 0x5FFE },
        { 'N', 0x7B6D }, { 'O', 0x7B6F }, { 'P', 0x7BC4 }, { 'Q', 0x7B5B },
        { 'R', 0x76EA }, { 'S', 0x799F }, { 'T', 0x7492 }, { 'U', 0x5B6F },
        { 'V', 0x5B6A }, { 'X', 0x5AAA }, { 'Y', 0x5AA2 }, { 'Z', 0x72A7 },
        { '-', 0x00E0 }, { '+', 0x04E4 }, { '.', 0x0002 }, { ' ', 0x0000 }
    };
    char uc = (char)toupper((unsigned char)ch);
    uint16_t bits = 0;
    for (size_t i = 0; i < sizeof(map) / sizeof(map[0]); i++) {
        if (map[i].c == uc) {
            bits = map[i].bits;
            break;
        }
    }
    for (int py = 0; py < 5; py++) {
        for (int px = 0; px < 3; px++) {
            int bit = 14 - (py * 3 + px);
            if ((bits >> bit) & 1u)
                put_px(img, iw, ih, gx + px, gy + py, r, g, b);
        }
    }
}

static void draw_mini_text(uint8_t *img, int iw, int ih, int x, int y, const char *txt, uint8_t r, uint8_t g, uint8_t b)
{
    for (int i = 0; txt && txt[i]; i++)
        draw_mini_glyph(img, iw, ih, x + i * 4, y, txt[i], r, g, b);
}

static void blit_bilinear_mode(uint8_t *dst, int dw, int dh, const uint8_t *src, int sw, int sh, int bx, int by, int bw, int bh, int cover_fill, float dim_factor)
{
    float sx = (float)bw / (float)sw;
    float sy = (float)bh / (float)sh;
    float sc = cover_fill ? (sx > sy ? sx : sy) : (sx < sy ? sx : sy);
    int tw = (int)((float)sw * sc + 0.5f);
    int th = (int)((float)sh * sc + 0.5f);
    if (tw < 1) tw = 1;
    if (th < 1) th = 1;
    int ox = bx + (bw - tw) / 2;
    int oy = by + (bh - th) / 2;

    for (int y = 0; y < th; y++) {
        int dy = oy + y;
        if (dy < by || dy >= by + bh || dy < 0 || dy >= dh)
            continue;
        float fy = ((float)y + 0.5f) * (float)sh / (float)th - 0.5f;
        if (fy < 0.0f) fy = 0.0f;
        int y0 = (int)fy;
        int y1 = (y0 + 1 < sh) ? (y0 + 1) : (sh - 1);
        float wy = fy - (float)y0;
        for (int x = 0; x < tw; x++) {
            int dx = ox + x;
            if (dx < bx || dx >= bx + bw || dx < 0 || dx >= dw)
                continue;
            float fx = ((float)x + 0.5f) * (float)sw / (float)tw - 0.5f;
            if (fx < 0.0f) fx = 0.0f;
            int x0 = (int)fx;
            int x1 = (x0 + 1 < sw) ? (x0 + 1) : (sw - 1);
            float wx = fx - (float)x0;
            const uint8_t *p00 = src + ((size_t)y0 * (size_t)sw + (size_t)x0) * 4u;
            const uint8_t *p10 = src + ((size_t)y0 * (size_t)sw + (size_t)x1) * 4u;
            const uint8_t *p01 = src + ((size_t)y1 * (size_t)sw + (size_t)x0) * 4u;
            const uint8_t *p11 = src + ((size_t)y1 * (size_t)sw + (size_t)x1) * 4u;
            uint8_t *dp = dst + ((size_t)dy * (size_t)dw + (size_t)dx) * 4u;
            for (int c = 0; c < 3; c++) {
                float top = p00[c] * (1.0f - wx) + p10[c] * wx;
                float bot = p01[c] * (1.0f - wx) + p11[c] * wx;
                float val = (top * (1.0f - wy) + bot * wy) * dim_factor;
                int iv = (int)(val + 0.5f);
                dp[c] = (uint8_t)(iv < 0 ? 0 : (iv > 255 ? 255 : iv));
            }
            dp[3] = 255;
        }
    }
}

static void draw_boing_ball_rgba(uint8_t *img, int iw, int ih, float cx, float cy, float radius, int blue_ball)
{
    for (int y = (int)(cy - radius - 2); y <= (int)(cy + radius + 2); y++) {
        if (y < 0 || y >= ih) continue;
        float ny = ((float)y + 0.5f - cy) / radius;
        if (ny < -1.0f || ny > 1.0f) continue;
        for (int x = (int)(cx - radius - 2); x <= (int)(cx + radius + 2); x++) {
            if (x < 0 || x >= iw) continue;
            float nx = ((float)x + 0.5f - cx) / radius;
            float d2 = nx * nx + ny * ny;
            if (d2 > 1.0f) continue;
            float nz = sqrtf(1.0f - d2);
            float xr = nx * 0.92f + nz * 0.39f;
            float zr = -nx * 0.39f + nz * 0.92f;
            float lat = asinf(ny < -1.0f ? -1.0f : (ny > 1.0f ? 1.0f : ny));
            float lon = atan2f(xr, zr);
            int rband = (int)floorf((lat / 3.14159265f + 0.5f) * 8.0f);
            int cband = (int)floorf((lon / 3.14159265f + 1.0f) * 8.0f);
            int is_col = ((rband + cband) & 1) == 0;
            float ndotl = nx * (-0.42f) + ny * (-0.45f) + nz * 0.78f;
            if (ndotl < 0.0f) ndotl = 0.0f;
            float shade = 0.42f + 0.58f * ndotl;
            float rim = 1.0f - nz;
            float spec = powf(ndotl, 14.0f) * 0.38f;
            float cr = blue_ball ? 24.0f : 235.0f;
            float cg = blue_ball ? 118.0f : 32.0f;
            float cb = blue_ball ? 242.0f : 36.0f;
            float wr = blue_ball ? 236.0f : 244.0f;
            float wg = blue_ball ? 245.0f : 244.0f;
            float wb = blue_ball ? 255.0f : 248.0f;
            float fr = (is_col ? cr : wr) * shade + spec * 255.0f - rim * 20.0f;
            float fg = (is_col ? cg : wg) * shade + spec * 255.0f - rim * 20.0f;
            float fb = (is_col ? cb : wb) * shade + spec * 255.0f - rim * 20.0f;
            put_px(img, iw, ih, x, y,
                (uint8_t)(fr < 0 ? 0 : (fr > 255 ? 255 : fr)),
                (uint8_t)(fg < 0 ? 0 : (fg > 255 ? 255 : fg)),
                (uint8_t)(fb < 0 ? 0 : (fb > 255 ? 255 : fb)));
        }
    }
}

static void stamp_format_badge(uint8_t *img, int w, int h, const NexusGameEntry *g)
{
    const char *tag = "WHD";
    uint8_t br = 0, bg = 172, bb = 245;
    if (g->format == NEXUS_FMT_LHA) {
        tag = "LHA";
        br = 235; bg = 160; bb = 30;
    } else if (g->format == NEXUS_FMT_HDF) {
        tag = "HDF";
        br = 46; bg = 195; bb = 105;
    } else if (g->format == NEXUS_FMT_ADF) {
        tag = "ADF";
        br = 76; bg = 175; bb = 80;
    } else if (g->format == NEXUS_FMT_IPF) {
        tag = "IPF";
        br = 0; bg = 188; bb = 212;
    } else if (g->format == NEXUS_FMT_DMS) {
        tag = "DMS";
        br = 139; bg = 195; bb = 74;
    } else if (g->format == NEXUS_FMT_CD32) {
        tag = "CD32";
        br = 233; bg = 30; bb = 99;
    }
    int bx = w - 26;
    int by = h - 13;
    fill_rect(img, w, h, bx - 1, by - 1, 24, 11, 8, 16, 28);
    fill_rect(img, w, h, bx, by, 22, 9, br, bg, bb);
    draw_mini_text(img, w, h, bx + 5, by + 2, tag, 255, 255, 255);
}

int nexus_bubble_render_preview_rgba(const NexusGameEntry *g, const NexusBubbleStyle *style, uint8_t *out_rgba, int *out_from_cover)
{
    if (!g || !out_rgba)
        return 0;
    if (out_from_cover)
        *out_from_cover = 0;

    int icon_mode = style ? style->icon_mode : NEXUS_BICON_AUTO;
    int show_badge = style ? style->show_badge : 1;
    const char *btitle = (style && style->title[0]) ? style->title : g->title;

    for (int y = 0; y < 128; y++) {
        uint8_t r = (uint8_t)(8 + (y * 10) / 128);
        uint8_t gr = (uint8_t)(18 + (y * 18) / 128);
        uint8_t b = (uint8_t)(34 + (y * 34) / 128);
        for (int x = 0; x < 128; x++)
            put_px(out_rgba, 128, 128, x, y, r, gr, b);
    }

    uint8_t *cov = NULL;
    int cw = 0, ch = 0;
    int loaded = 0;
    if (icon_mode == NEXUS_BICON_CUSTOM && style && style->custom_icon[0]) {
        loaded = decode_image_file(style->custom_icon, &cov, &cw, &ch);
    }
    if (!loaded && icon_mode != NEXUS_BICON_BOING && icon_mode != NEXUS_BICON_BLUE_BALL) {
        loaded = decode_cover_rgba(g, &cov, &cw, &ch);
    }

    if (loaded && cov) {
        if (out_from_cover)
            *out_from_cover = 1;
        int fill = (icon_mode == NEXUS_BICON_COVER_FILL || icon_mode == NEXUS_BICON_CUSTOM) ? 1 : 0;
        if (fill)
            blit_bilinear_mode(out_rgba, 128, 128, cov, cw, ch, 0, 0, 128, 128, 1, 1.0f);
        else
            blit_bilinear_mode(out_rgba, 128, 128, cov, cw, ch, 4, 4, 120, 120, 0, 1.0f);
        free(cov);
    } else {
        for (int gx = 0; gx < 128; gx += 16)
            fill_rect(out_rgba, 128, 128, gx, 94, 1, 34, 24, 78, 120);
        for (int gy = 94; gy < 128; gy += 11)
            fill_rect(out_rgba, 128, 128, 0, gy, 128, 1, 24, 78, 120);
        fill_rect(out_rgba, 128, 128, 36, 86, 56, 7, 4, 10, 20);
        draw_boing_ball_rgba(out_rgba, 128, 128, 64.0f, 52.0f, 34.0f, icon_mode == NEXUS_BICON_BLUE_BALL ? 1 : 0);
        fill_rect(out_rgba, 128, 128, 6, 98, 116, 18, 10, 22, 42);
        char lbl[18];
        int n = 0;
        for (int i = 0; btitle[i] && n < 14; i++)
            lbl[n++] = btitle[i];
        lbl[n] = '\0';
        int tw = n * 4 - 1;
        int lx = 64 - (tw / 2);
        if (lx < 9) lx = 9;
        draw_mini_text(out_rgba, 128, 128, lx, 105, lbl, 235, 245, 255);
    }

    if (icon_mode != NEXUS_BICON_COVER_FILL) {
        for (int x = 0; x < 128; x++) {
            put_px(out_rgba, 128, 128, x, 0, 0, 190, 240);
            put_px(out_rgba, 128, 128, x, 1, 0, 140, 200);
            put_px(out_rgba, 128, 128, x, 126, 0, 140, 200);
            put_px(out_rgba, 128, 128, x, 127, 0, 190, 240);
        }
        for (int y = 0; y < 128; y++) {
            put_px(out_rgba, 128, 128, 0, y, 0, 190, 240);
            put_px(out_rgba, 128, 128, 1, y, 0, 140, 200);
            put_px(out_rgba, 128, 128, 126, y, 0, 140, 200);
            put_px(out_rgba, 128, 128, 127, y, 0, 190, 240);
        }
    }
    if (show_badge)
        stamp_format_badge(out_rgba, 128, 128, g);
    return 1;
}

typedef struct {
    int count;
    int rsum;
    int gsum;
    int bsum;
} ColorBin;

typedef struct {
    int start;
    int end;
    int total;
    int rmin, rmax;
    int gmin, gmax;
    int bmin, bmax;
} ColorBox;

static void shrink_box(const ColorBin *bins, const uint16_t *order, ColorBox *bx)
{
    bx->rmin = bx->gmin = bx->bmin = 31;
    bx->rmax = bx->gmax = bx->bmax = 0;
    bx->total = 0;
    for (int i = bx->start; i < bx->end; i++) {
        uint16_t idx = order[i];
        int r = (idx >> 10) & 31;
        int g = (idx >> 5) & 31;
        int b = idx & 31;
        bx->total += bins[idx].count;
        if (r < bx->rmin) bx->rmin = r;
        if (r > bx->rmax) bx->rmax = r;
        if (g < bx->gmin) bx->gmin = g;
        if (g > bx->gmax) bx->gmax = g;
        if (b < bx->bmin) bx->bmin = b;
        if (b > bx->bmax) bx->bmax = b;
    }
}

static int g_sort_axis = 0;

static int cmp_bin_axis(const void *a, const void *b)
{
    uint16_t ia = *(const uint16_t *)a;
    uint16_t ib = *(const uint16_t *)b;
    int va = (g_sort_axis == 0) ? ((ia >> 10) & 31) : ((g_sort_axis == 1) ? ((ia >> 5) & 31) : (ia & 31));
    int vb = (g_sort_axis == 0) ? ((ib >> 10) & 31) : ((g_sort_axis == 1) ? ((ib >> 5) & 31) : (ib & 31));
    return va - vb;
}

static int write_indexed_png_8bit(const char *path, const uint8_t *rgba, int w, int h)
{
    ColorBin *bins = (ColorBin *)calloc(32768, sizeof(ColorBin));
    uint16_t *order = (uint16_t *)malloc(32768 * sizeof(uint16_t));
    uint8_t *lut = (uint8_t *)malloc(32768);
    uint8_t *idx_buf = (uint8_t *)malloc((size_t)w * (size_t)h);
    if (!bins || !order || !lut || !idx_buf) {
        free(bins);
        free(order);
        free(lut);
        free(idx_buf);
        return 0;
    }
    memset(lut, 0xFF, 32768);

    int npix = w * h;
    for (int i = 0; i < npix; i++) {
        uint8_t r = rgba[i * 4 + 0];
        uint8_t g = rgba[i * 4 + 1];
        uint8_t b = rgba[i * 4 + 2];
        int key = ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3);
        bins[key].count++;
        bins[key].rsum += r;
        bins[key].gsum += g;
        bins[key].bsum += b;
    }

    int used = 0;
    for (int k = 0; k < 32768; k++) {
        if (bins[k].count > 0)
            order[used++] = (uint16_t)k;
    }

    ColorBox boxes[256];
    int nb = 1;
    boxes[0].start = 0;
    boxes[0].end = used;
    shrink_box(bins, order, &boxes[0]);

    while (nb < 256) {
        int pick = -1;
        int best_span = 0;
        for (int i = 0; i < nb; i++) {
            if (boxes[i].end - boxes[i].start < 2)
                continue;
            int dr = boxes[i].rmax - boxes[i].rmin;
            int dg = boxes[i].gmax - boxes[i].gmin;
            int db = boxes[i].bmax - boxes[i].bmin;
            int span = dr > dg ? (dr > db ? dr : db) : (dg > db ? dg : db);
            if (span > best_span) {
                best_span = span;
                pick = i;
            }
        }
        if (pick < 0 || best_span <= 0)
            break;

        ColorBox cur = boxes[pick];
        int dr = cur.rmax - cur.rmin;
        int dg = cur.gmax - cur.gmin;
        int db = cur.bmax - cur.bmin;
        g_sort_axis = (dr >= dg && dr >= db) ? 0 : ((dg >= dr && dg >= db) ? 1 : 2);
        qsort(order + cur.start, (size_t)(cur.end - cur.start), sizeof(uint16_t), cmp_bin_axis);

        int half = cur.total / 2;
        int acc = 0;
        int mid = cur.start + 1;
        for (int i = cur.start; i < cur.end - 1; i++) {
            acc += bins[order[i]].count;
            mid = i + 1;
            if (acc >= half)
                break;
        }
        boxes[pick].start = cur.start;
        boxes[pick].end = mid;
        shrink_box(bins, order, &boxes[pick]);
        boxes[nb].start = mid;
        boxes[nb].end = cur.end;
        shrink_box(bins, order, &boxes[nb]);
        nb++;
    }

    png_color pal[256];
    memset(pal, 0, sizeof(pal));
    for (int i = 0; i < nb; i++) {
        int rs = 0, gs = 0, bs = 0, tc = 0;
        for (int j = boxes[i].start; j < boxes[i].end; j++) {
            uint16_t k = order[j];
            rs += bins[k].rsum;
            gs += bins[k].gsum;
            bs += bins[k].bsum;
            tc += bins[k].count;
        }
        if (tc > 0) {
            pal[i].red = (png_byte)(rs / tc);
            pal[i].green = (png_byte)(gs / tc);
            pal[i].blue = (png_byte)(bs / tc);
        }
    }

    for (int i = 0; i < npix; i++) {
        uint8_t r = rgba[i * 4 + 0];
        uint8_t g = rgba[i * 4 + 1];
        uint8_t b = rgba[i * 4 + 2];
        int key = ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3);
        uint8_t ci = lut[key];
        if (ci == 0xFF) {
            int best_d = 0x7FFFFFFF;
            int best_i = 0;
            for (int p = 0; p < nb; p++) {
                int dr = (int)r - (int)pal[p].red;
                int dg = (int)g - (int)pal[p].green;
                int db = (int)b - (int)pal[p].blue;
                int d = dr * dr + dg * dg + db * db;
                if (d < best_d) {
                    best_d = d;
                    best_i = p;
                }
            }
            ci = (uint8_t)best_i;
            lut[key] = ci;
        }
        idx_buf[i] = ci;
    }

    free(bins);
    free(order);
    free(lut);

    FILE *fp = fopen(path, "wb");
    if (!fp) {
        free(idx_buf);
        return 0;
    }
    png_structp png_ptr = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    png_infop info_ptr = png_ptr ? png_create_info_struct(png_ptr) : NULL;
    png_bytep *rows = (png_bytep *)malloc((size_t)h * sizeof(png_bytep));
    if (!png_ptr || !info_ptr || !rows || setjmp(png_jmpbuf(png_ptr))) {
        free(rows);
        free(idx_buf);
        if (png_ptr)
            png_destroy_write_struct(&png_ptr, info_ptr ? &info_ptr : NULL);
        fclose(fp);
        return 0;
    }
    for (int y = 0; y < h; y++)
        rows[y] = idx_buf + (size_t)y * (size_t)w;

    png_init_io(png_ptr, fp);
    png_set_compression_level(png_ptr, 9);
    png_set_IHDR(png_ptr, info_ptr, (png_uint_32)w, (png_uint_32)h, 8, PNG_COLOR_TYPE_PALETTE,
                 PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_BASE, PNG_FILTER_TYPE_BASE);
    png_set_PLTE(png_ptr, info_ptr, pal, nb > 0 ? nb : 1);
    png_write_info(png_ptr, info_ptr);
    png_write_image(png_ptr, rows);
    png_write_end(png_ptr, info_ptr);

    png_destroy_write_struct(&png_ptr, &info_ptr);
    free(rows);
    free(idx_buf);
    fclose(fp);
    return 1;
}

static uint8_t *g_cached_def_start = NULL;
static int g_cached_def_start_tried = 0;

static int render_startup_280x158_rgba(const NexusGameEntry *g, const NexusBubbleStyle *style, uint8_t *img, int allow_fallback)
{
    int smode = style ? style->startup_mode : NEXUS_BSTART_AUTO;
    int is_blue = (smode == NEXUS_BSTART_BLUE_BALL) ? 1 : 0;
    uint8_t *cov = NULL;
    int cw = 0, ch = 0;
    int loaded = 0;

    if (smode == NEXUS_BSTART_CUSTOM && style && style->custom_startup[0])
        loaded = decode_image_file(style->custom_startup, &cov, &cw, &ch);
    if (!loaded && smode != NEXUS_BSTART_BOING && smode != NEXUS_BSTART_BLUE_BALL) {
        if (style && style->icon_mode == NEXUS_BICON_CUSTOM && style->custom_icon[0])
            loaded = decode_image_file(style->custom_icon, &cov, &cw, &ch);
        if (!loaded)
            loaded = decode_cover_rgba(g, &cov, &cw, &ch);
    }

    if ((smode == NEXUS_BSTART_AUTO || smode == NEXUS_BSTART_COVER_ONLY) && (!loaded || !cov)) {
        free(cov);
        if (!allow_fallback)
            return 0;
        if (!g_cached_def_start_tried) {
            g_cached_def_start_tried = 1;
            char ap[NEXUS_MAX_PATH];
            if (resolve_app_asset("sce_sys/livearea/contents/startup.png", ap, sizeof(ap))) {
                uint8_t *tmp = NULL;
                int dw = 0, dh = 0;
                if (decode_image_file(ap, &tmp, &dw, &dh) && tmp) {
                    g_cached_def_start = (uint8_t *)malloc(280u * 158u * 4u);
                    if (g_cached_def_start)
                        blit_bilinear_mode(g_cached_def_start, 280, 158, tmp, dw, dh, 0, 0, 280, 158, 1, 1.0f);
                    free(tmp);
                }
            }
        }
        if (g_cached_def_start) {
            memcpy(img, g_cached_def_start, 280u * 158u * 4u);
            return 1;
        }
        smode = NEXUS_BSTART_BOING;
    }

    if (smode == NEXUS_BSTART_CUSTOM && loaded && cov) {
        fill_rect(img, 280, 158, 0, 0, 280, 158, 8, 12, 20);
        blit_bilinear_mode(img, 280, 158, cov, cw, ch, 0, 0, 280, 158, 1, 1.0f);
        free(cov);
    } else if (smode == NEXUS_BSTART_COVER_ONLY && loaded && cov) {
        fill_rect(img, 280, 158, 0, 0, 280, 158, 8, 12, 20);
        blit_bilinear_mode(img, 280, 158, cov, cw, ch, 2, 2, 276, 154, 1, 1.0f);
        free(cov);
        fill_rect(img, 280, 158, 0, 0, 280, 2, 0, 185, 240);
        fill_rect(img, 280, 158, 0, 156, 280, 2, 0, 185, 240);
        fill_rect(img, 280, 158, 0, 0, 2, 158, 0, 185, 240);
        fill_rect(img, 280, 158, 278, 0, 2, 158, 0, 185, 240);
    } else {
        for (int y = 0; y < 158; y++) {
            uint8_t r = (uint8_t)((is_blue ? 6 : 8) + (y * 12) / 158);
            uint8_t gr = (uint8_t)((is_blue ? 22 : 20) + (y * 24) / 158);
            uint8_t b = (uint8_t)((is_blue ? 48 : 38) + (y * 44) / 158);
            for (int x = 0; x < 280; x++)
                put_px(img, 280, 158, x, y, r, gr, b);
        }
        if (smode != NEXUS_BSTART_BOING && !is_blue && loaded && cov) {
            fill_rect(img, 280, 158, 10, 10, 102, 138, 16, 40, 72);
            blit_bilinear_mode(img, 280, 158, cov, cw, ch, 12, 12, 98, 134, 0, 1.0f);
            free(cov);
        } else {
            free(cov);
            for (int gx = 0; gx < 118; gx += 20)
                fill_rect(img, 280, 158, gx, 118, 1, 40, 18, 72, 114);
            for (int gy = 118; gy < 158; gy += 12)
                fill_rect(img, 280, 158, 0, gy, 118, 1, 18, 72, 114);
            draw_boing_ball_rgba(img, 280, 158, 58.0f, 74.0f, 40.0f, is_blue);
        }

        const char *btitle = (style && style->title[0]) ? style->title : g->title;
        fill_rect(img, 280, 158, 124, 34, 144, 2, 0, 185, 240);
        draw_mini_text(img, 280, 158, 126, 22, "AMIGA LAUNCHER", 180, 235, 255);
        char t1[24], t2[24];
        int p = 0;
        for (int i = 0; btitle[i] && p < 20; i++)
            t1[p++] = btitle[i];
        t1[p] = '\0';
        draw_mini_text(img, 280, 158, 126, 52, t1, 255, 255, 255);
        if ((int)strlen(btitle) > 20) {
            int q = 0;
            for (int i = 20; btitle[i] && q < 20; i++)
                t2[q++] = btitle[i];
            t2[q] = '\0';
            draw_mini_text(img, 280, 158, 126, 62, t2, 220, 235, 248);
        }
        const char *ftag = "WHDLOAD DIRECT";
        if (g->format == NEXUS_FMT_HDF)
            ftag = "HARD DISK HDF";
        else if (g->format == NEXUS_FMT_ADF)
            ftag = "FLOPPY ADF DIRECT";
        else if (g->format == NEXUS_FMT_IPF)
            ftag = "FLOPPY IPF DIRECT";
        else if (g->format == NEXUS_FMT_DMS)
            ftag = "FLOPPY DMS DIRECT";
        else if (g->format == NEXUS_FMT_CD32)
            ftag = "CD32 CD-ROM";
        fill_rect(img, 280, 158, 126, 86, 128, 16, 14, 52, 88);
        draw_mini_text(img, 280, 158, 134, 92, ftag, 75, 240, 255);
    }
    return 1;
}

static int generate_startup_png(const NexusGameEntry *g, const NexusBubbleStyle *style, const char *dst_path)
{
    uint8_t *img = (uint8_t *)malloc(280u * 158u * 4u);
    if (!img)
        return 0;
    if (!render_startup_280x158_rgba(g, style, img, 0)) {
        free(img);
        return 0;
    }
    int ok = write_indexed_png_8bit(dst_path, img, 280, 158);
    free(img);
    return ok;
}

static int write_bubble_template_xml(int placement, const char *dst_path)
{
    static const char *const styles[NEXUS_BPLACE_COUNT] = {
        "a1", "a2", "a3", "a4", "a5", "psmobile"
    };
    int idx = (placement >= 0 && placement < NEXUS_BPLACE_COUNT) ? placement : 0;
    FILE *f = fopen(dst_path, "wb");
    if (!f)
        return 0;
    fprintf(f,
            "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n\n"
            "<livearea style=\"%s\" format-ver=\"01.00\" content-rev=\"1\">\n"
            "\t<livearea-background>\n"
            "\t\t<image>bg.png</image>\n"
            "\t</livearea-background>\n"
            "\t\n"
            "\t<gate>\n"
            "\t\t<startup-image>startup.png</startup-image>\n"
            "\t</gate>\n"
            "</livearea>\n",
            styles[idx]);
    fclose(f);
    return 1;
}

static int is_manual_img_name(const char *s)
{
    if (!s || !s[0])
        return 0;
    size_t l = strlen(s);
    if (l <= 4)
        return 0;
    if (!strcasecmp(s + l - 4, ".png") || !strcasecmp(s + l - 4, ".jpg"))
        return 1;
    if (l > 5 && !strcasecmp(s + l - 5, ".jpeg"))
        return 1;
    return 0;
}

static int is_manual_zip_name(const char *s)
{
    if (!s || !s[0])
        return 0;
    size_t l = strlen(s);
    return l > 4 && !strcasecmp(s + l - 4, ".zip");
}

static int natcmp_ci(const char *a, const char *b)
{
    while (*a && *b) {
        if (isdigit((unsigned char)*a) && isdigit((unsigned char)*b)) {
            while (*a == '0') a++;
            while (*b == '0') b++;
            const char *da = a, *db = b;
            while (isdigit((unsigned char)*da)) da++;
            while (isdigit((unsigned char)*db)) db++;
            size_t la = (size_t)(da - a);
            size_t lb = (size_t)(db - b);
            if (la != lb)
                return (la < lb) ? -1 : 1;
            int dc = strncmp(a, b, la);
            if (dc != 0)
                return dc;
            a = da;
            b = db;
        } else {
            int ca = tolower((unsigned char)*a);
            int cb = tolower((unsigned char)*b);
            if (ca != cb)
                return ca - cb;
            a++;
            b++;
        }
    }
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

static int convert_manual_image_to_vita_png(const char *src_img, const char *dst_png)
{
    uint8_t *src = NULL;
    int sw = 0, sh = 0;
    if (!decode_image_file(src_img, &src, &sw, &sh) || !src)
        return 0;
    uint8_t *page = (uint8_t *)malloc(960u * 544u * 4u);
    if (!page) {
        free(src);
        return 0;
    }
    fill_rect(page, 960, 544, 0, 0, 960, 544, 8, 11, 16);
    blit_bilinear_mode(page, 960, 544, src, sw, sh, 0, 0, 960, 544, 0, 1.0f);
    free(src);
    int ok = write_indexed_png_8bit(dst_png, page, 960, 544);
    free(page);
    return ok;
}

static int build_manual_pages(const NexusBubbleStyle *st, NexusBubbleProgressCb cb, void *user)
{
    if (!st || !st->manual_dir[0])
        return 0;

    const char *src = st->manual_dir;
    char names[99][256];
    int count = 0;
    int mode = 0;

    if (nexus_dir_exists(src)) {
        mode = 1;
        SceUID dfd = sceIoDopen(src);
        if (dfd < 0)
            return 0;
        SceIoDirent ent;
        while (sceIoDread(dfd, &ent) > 0 && count < 99) {
            if (ent.d_name[0] == '.' || SCE_S_ISDIR(ent.d_stat.st_mode))
                continue;
            if (!is_manual_img_name(ent.d_name))
                continue;
            snprintf(names[count++], 256, "%s", ent.d_name);
        }
        sceIoDclose(dfd);
    } else if (nexus_file_exists(src) && is_manual_img_name(src)) {
        mode = 2;
        snprintf(names[count++], 256, "%s", src);
    } else if (nexus_file_exists(src) && is_manual_zip_name(src)) {
        mode = 3;
        struct archive *ar = archive_read_new();
        archive_read_support_format_all(ar);
        archive_read_support_filter_all(ar);
        if (archive_read_open_filename(ar, src, 16384) == ARCHIVE_OK) {
            struct archive_entry *ae = NULL;
            while (archive_read_next_header(ar, &ae) == ARCHIVE_OK && count < 99) {
                const char *en = archive_entry_pathname(ae);
                if (!en || (archive_entry_filetype(ae) & AE_IFMT) == AE_IFDIR)
                    continue;
                if (en[0] == '.' || strstr(en, "__MACOSX"))
                    continue;
                if (!is_manual_img_name(en))
                    continue;
                snprintf(names[count++], 256, "%s", en);
            }
        }
        archive_read_free(ar);
    } else {
        return 0;
    }

    if (count == 0)
        return 0;

    for (int i = 0; i < count; i++) {
        for (int j = i + 1; j < count; j++) {
            if (natcmp_ci(names[i], names[j]) > 0) {
                char tmp[256];
                memcpy(tmp, names[i], 256);
                memcpy(names[i], names[j], 256);
                memcpy(names[j], tmp, 256);
            }
        }
    }

    nexus_mkdir_p(NEXUS_BUBBLE_PKG_TMP "/sce_sys/manual");
    int page_idx = 0;

    if (mode == 1 || mode == 2) {
        for (int i = 0; i < count; i++) {
            char in_p[NEXUS_MAX_PATH], out_p[NEXUS_MAX_PATH], stage[96];
            if (mode == 1)
                snprintf(in_p, sizeof(in_p), "%s/%s", src, names[i]);
            else
                snprintf(in_p, sizeof(in_p), "%s", names[i]);
            snprintf(out_p, sizeof(out_p), "%s/sce_sys/manual/%03d.png", NEXUS_BUBBLE_PKG_TMP, page_idx + 1);
            if (cb) {
                snprintf(stage, sizeof(stage), "Manuale pagina %d/%d...", i + 1, count);
                cb(stage, 62 + ((i + 1) * 11) / count, user);
            }
            if (convert_manual_image_to_vita_png(in_p, out_p))
                page_idx++;
        }
    } else if (mode == 3) {
        struct archive *ar = archive_read_new();
        archive_read_support_format_all(ar);
        archive_read_support_filter_all(ar);
        if (archive_read_open_filename(ar, src, 16384) == ARCHIVE_OK) {
            struct archive_entry *ae = NULL;
            char extracted[99][NEXUS_MAX_PATH];
            for (int k = 0; k < 99; k++)
                extracted[k][0] = '\0';
            while (archive_read_next_header(ar, &ae) == ARCHIVE_OK) {
                const char *en = archive_entry_pathname(ae);
                if (!en)
                    continue;
                int match = -1;
                for (int k = 0; k < count; k++) {
                    if (!strcmp(names[k], en)) {
                        match = k;
                        break;
                    }
                }
                if (match < 0)
                    continue;
                char tmp_p[NEXUS_MAX_PATH];
                snprintf(tmp_p, sizeof(tmp_p), "%s/_man_%03d%s", NEXUS_BUBBLE_PKG_TMP, match,
                         (strlen(en) > 4 && !strcasecmp(en + strlen(en) - 4, ".png")) ? ".png" : ".jpg");
                FILE *tf = fopen(tmp_p, "wb");
                if (tf) {
                    const void *blk = NULL;
                    size_t bsz = 0;
                    la_int64_t boff = 0;
                    while (archive_read_data_block(ar, &blk, &bsz, &boff) == ARCHIVE_OK) {
                        if (bsz > 0)
                            fwrite(blk, 1, bsz, tf);
                    }
                    fclose(tf);
                    snprintf(extracted[match], sizeof(extracted[match]), "%s", tmp_p);
                }
            }
            for (int i = 0; i < count; i++) {
                if (!extracted[i][0])
                    continue;
                char out_p[NEXUS_MAX_PATH], stage[96];
                snprintf(out_p, sizeof(out_p), "%s/sce_sys/manual/%03d.png", NEXUS_BUBBLE_PKG_TMP, page_idx + 1);
                if (cb) {
                    snprintf(stage, sizeof(stage), "Manuale pagina %d/%d...", i + 1, count);
                    cb(stage, 62 + ((i + 1) * 11) / count, user);
                }
                if (convert_manual_image_to_vita_png(extracted[i], out_p))
                    page_idx++;
                sceIoRemove(extracted[i]);
            }
        }
        archive_read_free(ar);
    }

    return page_idx;
}

static uint8_t *g_cached_def_bg = NULL;
static int g_cached_def_bg_tried = 0;

static int render_bg_rgba(const NexusGameEntry *g, const NexusBubbleStyle *style, uint8_t *img, int w, int h, int allow_fallback)
{
    int bg_mode = style ? style->bg_mode : NEXUS_BBG_COVER_DARK;
    if (bg_mode == NEXUS_BBG_NEXUS) {
        if (!allow_fallback)
            return 0;
        if (!g_cached_def_bg_tried) {
            g_cached_def_bg_tried = 1;
            char ap[NEXUS_MAX_PATH];
            if (resolve_app_asset("sce_sys/livearea/contents/bg.png", ap, sizeof(ap))) {
                uint8_t *tmp = NULL;
                int dw = 0, dh = 0;
                if (decode_image_file(ap, &tmp, &dw, &dh) && tmp) {
                    g_cached_def_bg = (uint8_t *)malloc(268u * 160u * 4u);
                    if (g_cached_def_bg)
                        blit_bilinear_mode(g_cached_def_bg, 268, 160, tmp, dw, dh, 0, 0, 268, 160, 1, 1.0f);
                    free(tmp);
                }
            }
        }
        if (g_cached_def_bg) {
            blit_bilinear_mode(img, w, h, g_cached_def_bg, 268, 160, 0, 0, w, h, 1, 1.0f);
            return 1;
        }
    }

    uint8_t *cov = NULL;
    int cw = 0, ch = 0;
    int loaded = 0;
    if (bg_mode == NEXUS_BBG_CUSTOM && style && style->custom_bg[0])
        loaded = decode_image_file(style->custom_bg, &cov, &cw, &ch);
    else if (bg_mode == NEXUS_BBG_COVER_DARK)
        loaded = decode_cover_rgba(g, &cov, &cw, &ch);

    if (loaded && cov) {
        float dim = (bg_mode == NEXUS_BBG_CUSTOM) ? 0.85f : 0.48f;
        blit_bilinear_mode(img, w, h, cov, cw, ch, 0, 0, w, h, 1, dim);
        free(cov);
        int bw = (h * 8) / 500;
        if (bw < 2) bw = 2;
        fill_rect(img, w, h, 0, 0, w, bw, 0, 120, 180);
        fill_rect(img, w, h, 0, h - bw, w, bw, 0, 120, 180);
    } else {
        int is_blue = (bg_mode == NEXUS_BBG_BLUE_BALL) ? 1 : 0;
        for (int y = 0; y < h; y++) {
            uint8_t r = (uint8_t)((is_blue ? 4 : 6) + (y * 10) / h);
            uint8_t gr = (uint8_t)((is_blue ? 18 : 16) + (y * 30) / h);
            uint8_t b = (uint8_t)((is_blue ? 46 : 32) + (y * 58) / h);
            for (int x = 0; x < w; x++)
                put_px(img, w, h, x, y, r, gr, b);
        }
        int gy0 = (h * 370) / 500;
        int gx_step = (w * 42) / 840;
        int gy_step = (h * 22) / 500;
        if (gx_step < 6) gx_step = 6;
        if (gy_step < 4) gy_step = 4;
        for (int gx = 0; gx < w; gx += gx_step)
            fill_rect(img, w, h, gx, gy0, 1, h - gy0, 18, 72, 114);
        for (int gy = gy0; gy < h; gy += gy_step)
            fill_rect(img, w, h, 0, gy, w, 1, 18, 72, 114);
        int shw = (w * 130) / 840;
        int shh = (h * 12) / 500;
        if (shh < 3) shh = 3;
        fill_rect(img, w, h, (w * 80) / 840, (h * 355) / 500, shw, shh, 4, 10, 20);
        draw_boing_ball_rgba(img, w, h, (float)w * (145.0f / 840.0f), (float)h * (255.0f / 500.0f), (float)w * (84.0f / 840.0f), is_blue);
    }
    return 1;
}

static int generate_bg_png(const NexusGameEntry *g, const NexusBubbleStyle *style, const char *dst_path)
{
    int bg_mode = style ? style->bg_mode : NEXUS_BBG_COVER_DARK;
    if (bg_mode == NEXUS_BBG_NEXUS)
        return 0;

    uint8_t *img = (uint8_t *)malloc(840u * 500u * 4u);
    if (!img)
        return 0;
    if (!render_bg_rgba(g, style, img, 840, 500, 0)) {
        free(img);
        return 0;
    }
    int ok = write_indexed_png_8bit(dst_path, img, 840, 500);
    free(img);
    return ok;
}

int nexus_bubble_render_sheet_rgba(const NexusGameEntry *g, const NexusBubbleStyle *style, uint8_t *out_rgba, int out_w, int out_h)
{
    if (!g || !out_rgba || out_w < 64 || out_h < 40)
        return 0;

    render_bg_rgba(g, style, out_rgba, out_w, out_h, 1);

    int place = style ? style->startup_placement : NEXUS_BPLACE_A1;
    int gw = (out_w * 94) / 268;
    int gh = (gw * 158) / 280;
    int gx = (out_w - gw) / 2;
    int gy = (out_h - gh) / 2;

    switch (place) {
    case NEXUS_BPLACE_A2:
        gx = (out_w - gw) / 2;
        gy = (out_h * 26) / 160;
        fill_rect(out_rgba, out_w, out_h, 14, out_h - 38, (out_w / 2) - 22, 24, 14, 24, 38);
        fill_rect(out_rgba, out_w, out_h, (out_w / 2) + 8, out_h - 38, (out_w / 2) - 22, 24, 14, 24, 38);
        break;
    case NEXUS_BPLACE_A3:
        gx = (out_w - gw) / 2;
        gy = (out_h * 84) / 160;
        fill_rect(out_rgba, out_w, out_h, 14, 18, out_w - 28, 22, 14, 24, 38);
        break;
    case NEXUS_BPLACE_A4:
        gx = (out_w * 16) / 268;
        gy = (out_h - gh) / 2;
        fill_rect(out_rgba, out_w, out_h, gx + gw + 10, 26, out_w - (gx + gw + 24), out_h - 52, 14, 24, 38);
        break;
    case NEXUS_BPLACE_A5:
        gx = (out_w - gw) / 2;
        gy = (out_h * 18) / 160;
        for (int i = 0; i < 3; i++) {
            int fx = 14 + i * ((out_w - 20) / 3);
            fill_rect(out_rgba, out_w, out_h, fx, gy + gh + 10, ((out_w - 36) / 3), out_h - (gy + gh + 20), 14, 24, 38);
        }
        break;
    case NEXUS_BPLACE_PSM:
        gx = out_w - gw - (out_w * 14) / 268;
        gy = out_h - gh - (out_h * 22) / 160;
        fill_rect(out_rgba, out_w, out_h, 14, 24, gx - 24, out_h - 46, 14, 24, 38);
        break;
    default:
        gx = (out_w - gw) / 2;
        gy = (out_h - gh) / 2 - 4;
        fill_rect(out_rgba, out_w, out_h, 12, (out_h / 2) - 18, gx - 20, 36, 14, 24, 38);
        fill_rect(out_rgba, out_w, out_h, gx + gw + 8, (out_h / 2) - 18, out_w - (gx + gw + 20), 36, 14, 24, 38);
        break;
    }

    if (style && style->manual_dir[0]) {
        fill_rect(out_rgba, out_w, out_h, out_w - 50, 4, 46, 11, 10, 44, 72);
        draw_mini_text(out_rgba, out_w, out_h, out_w - 46, 7, "MANUAL", 130, 235, 255);
    }

    uint8_t *s280 = (uint8_t *)malloc(280u * 158u * 4u);
    if (s280) {
        if (render_startup_280x158_rgba(g, style, s280, 1)) {
            fill_rect(out_rgba, out_w, out_h, gx - 2, gy - 2, gw + 4, gh + 16, 4, 10, 18);
            blit_bilinear_mode(out_rgba, out_w, out_h, s280, 280, 158, gx, gy, gw, gh, 1, 1.0f);
            fill_rect(out_rgba, out_w, out_h, gx, gy + gh, gw, 12, 10, 52, 92);
            draw_mini_text(out_rgba, out_w, out_h, gx + (gw / 2) - 10, gy + gh + 3, "START", 255, 255, 255);
            fill_rect(out_rgba, out_w, out_h, gx - 2, gy - 2, gw + 4, 2, 0, 200, 255);
            fill_rect(out_rgba, out_w, out_h, gx - 2, gy + gh + 12, gw + 4, 2, 0, 200, 255);
            fill_rect(out_rgba, out_w, out_h, gx - 2, gy - 2, 2, gh + 16, 0, 200, 255);
            fill_rect(out_rgba, out_w, out_h, gx + gw, gy - 2, 2, gh + 16, 0, 200, 255);
        }
        free(s280);
    }
    return 1;
}

static int build_bubble_param_sfo(const char *src_path, const char *dst_path, const char *title, const char *title_id)
{
    FILE *in = fopen(src_path, "rb");
    if (!in)
        return 0;
    fseek(in, 0, SEEK_END);
    long sz = ftell(in);
    fseek(in, 0, SEEK_SET);
    if (sz < 64 || sz > 65536) {
        fclose(in);
        return 0;
    }
    uint8_t *buf = (uint8_t *)malloc((size_t)sz);
    if (!buf) {
        fclose(in);
        return 0;
    }
    if (fread(buf, 1, (size_t)sz, in) != (size_t)sz) {
        free(buf);
        fclose(in);
        return 0;
    }
    fclose(in);

    uint32_t magic = read_le32(buf);
    uint32_t key_off = read_le32(buf + 8);
    uint32_t data_off = read_le32(buf + 12);
    uint32_t count = read_le32(buf + 16);
    if (magic != 0x46535000u || data_off > (uint32_t)sz || count > 128) {
        free(buf);
        return 0;
    }

    char clean_title[128];
    snprintf(clean_title, sizeof(clean_title), "%s", (title && title[0]) ? title : "AmigaGame");
    char stitle[52];
    char ltitle[128];
    char cid[48];
    utf8_trunc(clean_title, stitle, sizeof(stitle));
    utf8_trunc(clean_title, ltitle, sizeof(ltitle));
    snprintf(cid, sizeof(cid), "EP9000-%s_00-0000000000000000", title_id);

    for (uint32_t i = 0; i < count; i++) {
        uint8_t *ent = buf + 20 + i * 16;
        uint16_t krel = read_le16(ent);
        uint32_t mlen = read_le32(ent + 8);
        uint32_t drel = read_le32(ent + 12);
        if (key_off + krel >= data_off || data_off + drel + mlen > (uint32_t)sz)
            continue;
        const char *kname = (const char *)(buf + key_off + krel);
        uint8_t *dst = buf + data_off + drel;
        if (!strcmp(kname, "STITLE")) {
            memset(dst, 0, mlen);
            utf8_trunc(stitle, (char *)dst, mlen);
            write_le32(ent + 4, (uint32_t)(strlen((const char *)dst) + 1));
        } else if (!strcmp(kname, "TITLE")) {
            memset(dst, 0, mlen);
            utf8_trunc(ltitle, (char *)dst, mlen);
            write_le32(ent + 4, (uint32_t)(strlen((const char *)dst) + 1));
        } else if (!strcmp(kname, "TITLE_ID")) {
            memset(dst, 0, mlen);
            utf8_trunc(title_id, (char *)dst, mlen);
            write_le32(ent + 4, (uint32_t)(strlen((const char *)dst) + 1));
        } else if (!strcmp(kname, "CONTENT_ID")) {
            memset(dst, 0, mlen);
            utf8_trunc(cid, (char *)dst, mlen);
            write_le32(ent + 4, (uint32_t)(strlen((const char *)dst) + 1));
        }
    }

    FILE *out = fopen(dst_path, "wb");
    if (!out) {
        free(buf);
        return 0;
    }
    int ok = fwrite(buf, 1, (size_t)sz, out) == (size_t)sz;
    if (fclose(out) != 0)
        ok = 0;
    free(buf);
    return ok;
}

static void fpkg_hmac_calc(const uint8_t *data, unsigned int len, uint8_t hmac[16])
{
    uint8_t sha1[20];
    uint8_t buf[64];
    SHA1(data, len, sha1);
    memset(buf, 0, sizeof(buf));
    memcpy(&buf[0], &sha1[4], 8);
    memcpy(&buf[8], &sha1[4], 8);
    memcpy(&buf[16], &sha1[12], 4);
    buf[20] = sha1[16];
    buf[21] = sha1[1];
    buf[22] = sha1[2];
    buf[23] = sha1[3];
    memcpy(&buf[24], &buf[16], 8);
    SHA1(buf, sizeof(buf), sha1);
    memcpy(hmac, sha1, 16);
}

static void fill_deterministic_digest(uint8_t *dst, size_t dst_len, const char *cid, uint8_t tag)
{
    uint8_t seed[64];
    size_t cl = strlen(cid);
    if (cl > 48) cl = 48;
    memset(seed, tag, sizeof(seed));
    memcpy(seed, cid, cl);
    for (size_t off = 0; off < dst_len; off += 32) {
        uint8_t d[32];
        seed[63] = (uint8_t)(tag + (uint8_t)(off / 32));
        SHA256(seed, sizeof(seed), d);
        size_t take = dst_len - off;
        if (take > 32) take = 32;
        memcpy(dst + off, d, take);
    }
}

static int build_pkg_head_bin(const char *head_path, const char *title_id)
{
    uint8_t hdr[1072];
    memset(hdr, 0, sizeof(hdr));

    char cid[48];
    memset(cid, 0, sizeof(cid));
    snprintf(cid, sizeof(cid), "EP9000-%s_00-0000000000000000", title_id);

    write_be32(&hdr[0x00], 0x7F504B47u);
    write_be32(&hdr[0x04], 0x00000001u);
    write_be32(&hdr[0x08], 0x00000280u);
    write_be32(&hdr[0x0C], 0x0000000Bu);
    write_be32(&hdr[0x10], 0x00000190u);
    write_be32(&hdr[0x14], 0x00000003u);
    write_be64(&hdr[0x18], 0x00019000ULL);
    write_be64(&hdr[0x20], 0x00000A90ULL);
    write_be64(&hdr[0x28], 0x00000310ULL);
    memcpy(&hdr[0x30], cid, sizeof(cid));
    fill_deterministic_digest(&hdr[0x60], 0x60, cid, 0x11u);

    write_be32(&hdr[0xC0], 0x7F657874u);
    write_be32(&hdr[0xC4], 0x00000001u);
    write_be32(&hdr[0xC8], 0x00000040u);
    write_be32(&hdr[0xCC], 0x00000180u);
    write_be32(&hdr[0xD0], 0x00000100u);
    write_be32(&hdr[0xD4], 0x00000410u);
    write_be32(&hdr[0xDC], 0x00000DE0u);
    write_be32(&hdr[0xE4], 0xC0000002u);
    write_be32(&hdr[0xE8], 0x00000420u);

    memset(&hdr[0x100], 0xFF, 0x10);
    fill_deterministic_digest(&hdr[0x110], 0x170, cid, 0x22u);

    write_be32(&hdr[0x280], 0x01u); write_be32(&hdr[0x284], 0x04u); write_be32(&hdr[0x288], 0x00000002u);
    write_be32(&hdr[0x28C], 0x02u); write_be32(&hdr[0x290], 0x04u); write_be32(&hdr[0x294], 0x00000015u);
    write_be32(&hdr[0x298], 0x03u); write_be32(&hdr[0x29C], 0x04u); write_be32(&hdr[0x2A0], 0x0000000Eu);
    write_be32(&hdr[0x2A4], 0x04u); write_be32(&hdr[0x2A8], 0x08u); write_be64(&hdr[0x2AC], 0x00019000ULL);
    write_be32(&hdr[0x2B4], 0x05u); write_be32(&hdr[0x2B8], 0x04u); write_be32(&hdr[0x2BC], 0x19670100u);
    write_be32(&hdr[0x2C0], 0x08u); write_be32(&hdr[0x2C4], 0x08u); write_be64(&hdr[0x2C8], 0ULL);
    write_be32(&hdr[0x2D0], 0x09u); write_be32(&hdr[0x2D4], 0x08u); write_be64(&hdr[0x2D8], 0x00240000ULL);

    write_be32(&hdr[0x2E0], 0x0Du); write_be32(&hdr[0x2E4], 0x28u); write_be64(&hdr[0x2E8], 0x000000B0ULL);
    fill_deterministic_digest(&hdr[0x2F0], 0x20, cid, 0x33u);

    write_be32(&hdr[0x310], 0x0Fu); write_be32(&hdr[0x314], 0x48u);
    write_be32(&hdr[0x318], 0x00000590u); write_be32(&hdr[0x31C], 0x00000320u);
    write_be32(&hdr[0x32C], 0x01010101u);
    fill_deterministic_digest(&hdr[0x340], 0x20, cid, 0x44u);

    write_be32(&hdr[0x360], 0x10u); write_be32(&hdr[0x364], 0x38u);
    write_be32(&hdr[0x368], 0x00000A30u); write_be32(&hdr[0x36C], 0x00000060u);
    write_be32(&hdr[0x370], 0xC2000000u); write_be32(&hdr[0x374], 0x00000001u);
    fill_deterministic_digest(&hdr[0x380], 0x20, cid, 0x55u);

    write_be32(&hdr[0x3A0], 0x11u); write_be32(&hdr[0x3A4], 0x28u);
    write_be32(&hdr[0x3A8], 0x01720000u);
    memset(&hdr[0x410], 0xFF, 0x20);

    uint8_t hmac[16];
    uint32_t len = read_be32(&hdr[0xD0]);
    fpkg_hmac_calc(hdr, len, hmac);
    memcpy(&hdr[len], hmac, 16);

    uint32_t moff = read_be32(&hdr[0x08]);
    uint32_t mlen = read_be32(&hdr[0x10]);
    uint32_t mout = read_be32(&hdr[0xD4]);
    fpkg_hmac_calc(&hdr[moff], mlen - 64u, hmac);
    memcpy(&hdr[mout], hmac, 16);

    uint32_t alen = read_be32(&hdr[0xE8]);
    fpkg_hmac_calc(hdr, alen, hmac);
    memcpy(&hdr[alen], hmac, 16);

    FILE *f = fopen(head_path, "wb");
    if (!f)
        return 0;
    int ok = fwrite(hdr, 1, sizeof(hdr), f) == sizeof(hdr);
    if (fclose(f) != 0)
        ok = 0;
    return ok;
}

static int promoter_begin(void)
{
    static uint32_t scepaf_argp[] = { 0x180000u, 0xFFFFFFFFu, 0xFFFFFFFFu, 1u, 0xFFFFFFFFu, 0xFFFFFFFFu };
    int result = -1;
    SceSysmoduleOpt opt;
    memset(&opt, 0, sizeof(opt));
    opt.flags = sizeof(opt);
    opt.result = &result;
    opt.unused[0] = -1;
    opt.unused[1] = -1;

    int r = sceSysmoduleLoadModuleInternalWithArg(SCE_SYSMODULE_INTERNAL_PAF, sizeof(scepaf_argp), scepaf_argp, &opt);
    if (r < 0)
        return r;
    r = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
    if (r < 0) {
        SceSysmoduleOpt uopt;
        memset(&uopt, 0, sizeof(uopt));
        sceSysmoduleUnloadModuleInternalWithArg(SCE_SYSMODULE_INTERNAL_PAF, 0, NULL, &uopt);
        return r;
    }
    r = scePromoterUtilityInit();
    if (r < 0) {
        sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
        SceSysmoduleOpt uopt;
        memset(&uopt, 0, sizeof(uopt));
        sceSysmoduleUnloadModuleInternalWithArg(SCE_SYSMODULE_INTERNAL_PAF, 0, NULL, &uopt);
        return r;
    }
    return 0;
}

static void promoter_end(void)
{
    scePromoterUtilityExit();
    sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
    SceSysmoduleOpt uopt;
    memset(&uopt, 0, sizeof(uopt));
    sceSysmoduleUnloadModuleInternalWithArg(SCE_SYSMODULE_INTERNAL_PAF, 0, NULL, &uopt);
}

int nexus_bubble_create(NexusGameEntry *g, const NexusBubbleStyle *style, NexusBubbleProgressCb cb, void *user, char *out_tid, size_t out_tid_sz, char *out_err, size_t out_err_sz)
{
    if (!g || !nexus_bubble_supported(g)) {
        if (out_err && out_err_sz > 0)
            snprintf(out_err, out_err_sz, "WHDLoad / LHA / HDF / ADF / CD32 only");
        return 0;
    }

    nexus_ensure_dirs();
    nexus_mkdir_p(NEXUS_BUBBLES_DIR);

    NexusBubbleStyle st;
    if (style) {
        st = *style;
    } else {
        nexus_bubble_style_load(g, &st);
    }
    if (!st.title[0])
        snprintf(st.title, sizeof(st.title), "%s", g->title);

    char tid[16];
    nexus_bubble_get_titleid(g, tid, sizeof(tid));
    if (out_tid && out_tid_sz > 0)
        snprintf(out_tid, out_tid_sz, "%s", tid);

    if (cb) cb("Preparazione pacchetto...", 4, user);

    rm_tree_recursive(NEXUS_BUBBLE_PKG_TMP);
    nexus_mkdir_p(NEXUS_BUBBLE_PKG_TMP "/sce_sys/livearea/contents");
    nexus_mkdir_p(NEXUS_BUBBLE_PKG_TMP "/sce_sys/package");

    char src_path[NEXUS_MAX_PATH];
    resolve_app_asset("eboot.bin", src_path, sizeof(src_path));
    if (!copy_binary_file_cb(src_path, NEXUS_BUBBLE_PKG_TMP "/eboot.bin", "Copia eboot standalone...", cb, user, 6, 40)) {
        if (out_err && out_err_sz > 0)
            snprintf(out_err, out_err_sz, "Missing app0:eboot.bin");
        rm_tree_recursive(NEXUS_BUBBLE_PKG_TMP);
        return 0;
    }

    FILE *bf = fopen(NEXUS_BUBBLE_PKG_TMP "/bubble.txt", "wb");
    if (bf) {
        fprintf(bf, "%s\n", tid);
        fclose(bf);
    }
    write_bubble_cfg_file(NEXUS_BUBBLE_PKG_TMP "/bubble.cfg", tid, g, st.title);

    if (cb) cb("Creazione icona 8-bit...", 46, user);
    uint8_t *icon_rgba = (uint8_t *)malloc(128u * 128u * 4u);
    if (!icon_rgba || !nexus_bubble_render_preview_rgba(g, &st, icon_rgba, NULL) ||
        !write_indexed_png_8bit(NEXUS_BUBBLE_PKG_TMP "/sce_sys/icon0.png", icon_rgba, 128, 128)) {
        free(icon_rgba);
        resolve_app_asset("sce_sys/icon0.png", src_path, sizeof(src_path));
        copy_binary_file(src_path, NEXUS_BUBBLE_PKG_TMP "/sce_sys/icon0.png");
    } else {
        free(icon_rgba);
    }

    if (cb) cb("Creazione sfondo LiveArea...", 60, user);
    if (!generate_bg_png(g, &st, NEXUS_BUBBLE_PKG_TMP "/sce_sys/livearea/contents/bg.png")) {
        resolve_app_asset("sce_sys/livearea/contents/bg.png", src_path, sizeof(src_path));
        copy_binary_file(src_path, NEXUS_BUBBLE_PKG_TMP "/sce_sys/livearea/contents/bg.png");
    }

    if (!write_bubble_template_xml(st.startup_placement, NEXUS_BUBBLE_PKG_TMP "/sce_sys/livearea/contents/template.xml")) {
        resolve_app_asset("sce_sys/livearea/contents/template.xml", src_path, sizeof(src_path));
        copy_binary_file(src_path, NEXUS_BUBBLE_PKG_TMP "/sce_sys/livearea/contents/template.xml");
    }

    if (!generate_startup_png(g, &st, NEXUS_BUBBLE_PKG_TMP "/sce_sys/livearea/contents/startup.png")) {
        resolve_app_asset("sce_sys/livearea/contents/startup.png", src_path, sizeof(src_path));
        copy_binary_file(src_path, NEXUS_BUBBLE_PKG_TMP "/sce_sys/livearea/contents/startup.png");
    }

    build_manual_pages(&st, cb, user);

    if (cb) cb("Generazione param.sfo & PKG...", 74, user);
    resolve_app_asset("sce_sys/param.sfo", src_path, sizeof(src_path));
    if (!build_bubble_param_sfo(src_path, NEXUS_BUBBLE_PKG_TMP "/sce_sys/param.sfo", st.title, tid) ||
        !build_pkg_head_bin(NEXUS_BUBBLE_PKG_TMP "/sce_sys/package/head.bin", tid)) {
        if (out_err && out_err_sz > 0)
            snprintf(out_err, out_err_sz, "Failed SFO/PKG header");
        rm_tree_recursive(NEXUS_BUBBLE_PKG_TMP);
        return 0;
    }

    if (cb) cb("Installazione su LiveArea...", 82, user);
    if (nexus_bubble_is_installed(g, NULL, 0))
        sceAppMgrDestroyOtherApp();
    int r = promoter_begin();
    if (r < 0) {
        if (out_err && out_err_sz > 0)
            snprintf(out_err, out_err_sz, "Promoter init error: 0x%08X", (unsigned int)r);
        rm_tree_recursive(NEXUS_BUBBLE_PKG_TMP);
        return 0;
    }

    int r2 = scePromoterUtilityPromotePkg(NEXUS_BUBBLE_PKG_TMP, 0);
    if (r2 >= 0) {
        int state = 1;
        int wait_loops = 0;
        while (state && wait_loops < 150) {
            int p = 84 + (wait_loops < 15 ? wait_loops : 15);
            if (cb) cb("Registrazione su LiveArea...", p, user);
            if (scePromoterUtilityGetState(&state) < 0)
                break;
            if (!state)
                break;
            sceKernelDelayThread(100000);
            wait_loops++;
        }
        int pres = 0;
        r = (scePromoterUtilityGetResult(&pres) >= 0) ? pres : -1;
    } else {
        r = scePromoterUtilityPromotePkgWithRif(NEXUS_BUBBLE_PKG_TMP, 1);
    }
    promoter_end();
    rm_tree_recursive(NEXUS_BUBBLE_PKG_TMP);

    if (r < 0) {
        if (out_err && out_err_sz > 0)
            snprintf(out_err, out_err_sz, "Promote error: 0x%08X", (unsigned int)r);
        return 0;
    }

    char cfg_path[NEXUS_MAX_PATH];
    snprintf(cfg_path, sizeof(cfg_path), "%s/%s.cfg", NEXUS_BUBBLES_DIR, tid);
    write_bubble_cfg_file(cfg_path, tid, g, st.title);
    save_bubble_style(g, &st);

    char sk[128];
    safe_clean_key_file(g->clean_key, sk, sizeof(sk));
    char id_file[NEXUS_MAX_PATH];
    snprintf(id_file, sizeof(id_file), "%s/%s.id", NEXUS_BUBBLES_DIR, sk);
    FILE *idf = fopen(id_file, "wb");
    if (idf) {
        fprintf(idf, "%s\n", tid);
        fclose(idf);
    }

    if (cb) cb(nexus_tr(STR_READY), 100, user);
    return 1;
}

int nexus_bubble_delete(const NexusGameEntry *g, char *out_err, size_t out_err_sz)
{
    if (!g)
        return 0;
    char tid[16];
    nexus_bubble_get_titleid(g, tid, sizeof(tid));

    sceAppMgrDestroyOtherApp();
    int r = promoter_begin();
    if (r < 0) {
        if (out_err && out_err_sz > 0)
            snprintf(out_err, out_err_sz, "Promoter init error: 0x%08X", (unsigned int)r);
        return 0;
    }
    r = scePromoterUtilityDeletePkg(tid);
    promoter_end();

    char cfg_path[NEXUS_MAX_PATH];
    snprintf(cfg_path, sizeof(cfg_path), "%s/%s.cfg", NEXUS_BUBBLES_DIR, tid);
    sceIoRemove(cfg_path);

    char sk[128];
    safe_clean_key_file(g->clean_key, sk, sizeof(sk));
    char id_file[NEXUS_MAX_PATH];
    snprintf(id_file, sizeof(id_file), "%s/%s.id", NEXUS_BUBBLES_DIR, sk);
    sceIoRemove(id_file);

    if (r < 0 && nexus_dir_exists(cfg_path)) {
        if (out_err && out_err_sz > 0)
            snprintf(out_err, out_err_sz, "Delete error: 0x%08X", (unsigned int)r);
        return 0;
    }
    return 1;
}

void nexus_set_skip_bubble(void)
{
    nexus_ensure_dirs();
    FILE *f = fopen(NEXUS_SKIP_BUBBLE_PATH, "wb");
    if (f)
        fclose(f);
}

int nexus_take_skip_bubble(void)
{
    int had = nexus_file_exists(NEXUS_SKIP_BUBBLE_PATH) ? 1 : 0;
    if (had)
        sceIoRemove(NEXUS_SKIP_BUBBLE_PATH);
    return had;
}

int nexus_bubble_resolve_direct(NexusLaunchContext *out_ctx)
{
    if (!out_ctx || !nexus_file_exists("app0:bubble.cfg"))
        return 0;
    nexus_ensure_dirs();
    nexus_scan_kickstarts();
    NexusGameEntry g;
    if (!read_bubble_cfg_path("app0:bubble.cfg", &g, NULL, 0))
        return 0;
    if (!nexus_file_exists(g.primary_path) && !nexus_dir_exists(g.primary_path))
        return 0;
    return nexus_build_launch_context(&g, out_ctx);
}

int nexus_bubble_resolve_launch(const char *app_param, NexusLaunchContext *out_ctx)
{
    if (!app_param || !app_param[0] || !out_ctx)
        return 0;

    const char *p = strstr(app_param, "nx_");
    if (!p)
        return 0;
    p += 3;

    char tid[16];
    int j = 0;
    for (int i = 0; p[i] && j < 9; i++) {
        char c = p[i];
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
            tid[j++] = c;
        else if (c >= 'a' && c <= 'z')
            tid[j++] = (char)(c - ('a' - 'A'));
        else
            break;
    }
    tid[j] = '\0';
    if (j != 9)
        return 0;

    nexus_ensure_dirs();
    nexus_scan_kickstarts();

    NexusGameEntry g;
    char cfg1[NEXUS_MAX_PATH];
    char cfg2[NEXUS_MAX_PATH];
    snprintf(cfg1, sizeof(cfg1), "%s/%s.cfg", NEXUS_BUBBLES_DIR, tid);
    snprintf(cfg2, sizeof(cfg2), "ux0:app/%s/bubble.cfg", tid);
    if (!read_bubble_cfg_path(cfg1, &g, NULL, 0)) {
        if (!read_bubble_cfg_path(cfg2, &g, NULL, 0))
            return 0;
    }
    if (!nexus_file_exists(g.primary_path) && !nexus_dir_exists(g.primary_path))
        return 0;

    return nexus_build_launch_context(&g, out_ctx);
}
