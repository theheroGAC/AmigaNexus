#ifdef __PSP2__

#include <psp2/io/dirent.h>
#include <psp2/io/stat.h>
#include <psp2/ctrl.h>
#include <psp2/kernel/threadmgr.h>
#include <SDL.h>
#include <SDL_image.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <dirent.h>

#include "uae_gui_vita.h"

#define MAX_FILES 1500
#define MAX_PATH_LEN 512

extern SDL_Surface *prSDLScreen;
extern int emulating;

typedef struct {
    char name[256];
    bool is_dir;
    unsigned long long size;
} FileEntry;

static FileEntry s_entries[MAX_FILES];
static int s_num_entries = 0;

static char s_current_dir[MAX_PATH_LEN] = "";
static int s_hdf_mode = 0;
static int s_cd_mode = 0;
static int s_conf_mode = 0;
static int s_state_mode = 0;
static int s_lha_mode = 0;
static int s_rom_mode = 0;
static int s_remap_mode = 0;
static int s_img_mode = 0;

static SDL_Surface *s_cover_scaled = NULL;
static char s_cover_loaded_path[MAX_PATH_LEN] = "";
static char s_last_selected_file[MAX_PATH_LEN] = "";
static int s_last_cover_x = 0;
static int s_last_cover_y = 0;

static const char *s_partitions[] = { "ux0:/", "uma0:/", "imc0:/", "xmc0:/" };
static int s_partition_idx = 0;

static bool dir_exists(const char *path)
{
    if (!path || !path[0]) return false;
    SceIoStat st;
    if (sceIoGetstat(path, &st) < 0) return false;
    return SCE_S_ISDIR(st.st_mode) != 0;
}

static bool has_ext_ci(const char *name, const char *ext)
{
    size_t nl = strlen(name);
    size_t el = strlen(ext);
    if (nl < el) return false;
    return strcasecmp(name + nl - el, ext) == 0;
}

static int is_valid_ext(const char *filename)
{
    if (!filename) return 0;
    const char *dot = strrchr(filename, '.');
    if (!dot) return 0;

    if (s_hdf_mode) {
        return !strcasecmp(dot, ".hdf");
    }
    if (s_cd_mode) {
        return (!strcasecmp(dot, ".iso") || !strcasecmp(dot, ".cue") ||
                !strcasecmp(dot, ".chd") || !strcasecmp(dot, ".nrg") ||
                !strcasecmp(dot, ".mds") || !strcasecmp(dot, ".ccd") ||
                !strcasecmp(dot, ".m3u"));
    }
    if (s_conf_mode) {
        return !strcasecmp(dot, ".conf");
    }
    if (s_state_mode) {
        return !strcasecmp(dot, ".asf");
    }
    if (s_lha_mode) {
        return (!strcasecmp(dot, ".lha") || !strcasecmp(dot, ".lzh"));
    }
    if (s_rom_mode) {
        return (!strcasecmp(dot, ".rom") || !strcasecmp(dot, ".bin"));
    }
    if (s_remap_mode) {
        return !strcasecmp(dot, ".cfg");
    }
    if (s_img_mode) {
        return (!strcasecmp(dot, ".png") || !strcasecmp(dot, ".jpg") || !strcasecmp(dot, ".jpeg"));
    }

    return (!strcasecmp(dot, ".adf") || !strcasecmp(dot, ".adz") ||
            !strcasecmp(dot, ".dms") || !strcasecmp(dot, ".ipf") ||
            !strcasecmp(dot, ".fdi") || !strcasecmp(dot, ".zip"));
}

static const char *get_file_tag(const FileEntry *e)
{
    if (!e) return "";
    if (e->is_dir) {
        if (strcmp(e->name, "..") == 0) return "UP";
        return "DIR";
    }
    const char *dot = strrchr(e->name, '.');
    if (!dot || strlen(dot) < 2 || strlen(dot) > 5) return ">";
    static char tag_buf[8];
    int n = 0;
    for (const char *p = dot + 1; *p && n < 4; p++, n++) {
        tag_buf[n] = (char)toupper((unsigned char)*p);
    }
    tag_buf[n] = '\0';
    return tag_buf;
}

static const char *get_file_type_desc(const char *name)
{
    const char *ext = strrchr(name, '.');
    if (!ext) return "Disk Image";
    if (!strcasecmp(ext, ".adf")) return "Standard ADF Floppy";
    if (!strcasecmp(ext, ".adz")) return "Compressed ADZ Floppy";
    if (!strcasecmp(ext, ".dms")) return "DMS Disk Archive";
    if (!strcasecmp(ext, ".ipf")) return "CAPS / IPF Preservation";
    if (!strcasecmp(ext, ".fdi")) return "FDI Formatted Disk";
    if (!strcasecmp(ext, ".zip")) return "ZIP Compressed Disk";
    if (!strcasecmp(ext, ".hdf")) return "Amiga Hard Disk (HDF)";
    if (!strcasecmp(ext, ".iso")) return "CD-ROM ISO Image";
    if (!strcasecmp(ext, ".cue")) return "CD-ROM CUE Sheet";
    if (!strcasecmp(ext, ".chd")) return "Compressed CD (CHD)";
    if (!strcasecmp(ext, ".m3u")) return "Multi-Disc M3U List";
    if (!strcasecmp(ext, ".lha") || !strcasecmp(ext, ".lzh")) return "WHDLoad LHA Archive";
    if (!strcasecmp(ext, ".rom") || !strcasecmp(ext, ".bin")) return "Amiga Kickstart ROM";
    if (!strcasecmp(ext, ".conf")) return "Emulator Config Profile";
    if (!strcasecmp(ext, ".asf")) return "Amiga Save State";
    if (!strcasecmp(ext, ".cfg")) return "Controller Remap Profile";
    if (!strcasecmp(ext, ".png") || !strcasecmp(ext, ".jpg") || !strcasecmp(ext, ".jpeg")) return "Boxart / Screenshot Image";
    return "Data File";
}

static const char *get_browser_section_label(int mode)
{
    if (mode >= 0 && mode <= 3) {
        static const char *df[4] = { "DF0:", "DF1:", "DF2:", "DF3:" };
        return df[mode];
    }
    if (mode >= 4 && mode <= 7) {
        static const char *hd[4] = { "HDF1", "HDF2", "HDF3", "HDF4" };
        return hd[mode - 4];
    }
    switch (mode) {
        case 8:  return "CD32";
        case 9:  return "CONF";
        case 10: return "STATE";
        case 11: return "LHA";
        case 12: return "KICK";
        case 13: return "REMAP";
        case 14: return "SHOT";
        default: return "FILES";
    }
}

static int compare_entries(const void *a, const void *b)
{
    const FileEntry *fa = (const FileEntry *)a;
    const FileEntry *fb = (const FileEntry *)b;

    if (strcmp(fa->name, "..") == 0) return -1;
    if (strcmp(fb->name, "..") == 0) return 1;

    if (fa->is_dir && !fb->is_dir) return -1;
    if (!fa->is_dir && fb->is_dir) return 1;

    return strcasecmp(fa->name, fb->name);
}

static int entry_is_hidden_cue_bin(const FileEntry *candidate)
{
    if (!s_cd_mode || candidate->is_dir || !has_ext_ci(candidate->name, ".bin")) {
        return 0;
    }
    char stem[256];
    strncpy(stem, candidate->name, sizeof(stem) - 1);
    stem[sizeof(stem) - 1] = '\0';
    size_t len = strlen(stem);
    if (len < 4) return 0;
    stem[len - 4] = '\0';
    for (int i = 0; i < s_num_entries; i++) {
        if (s_entries[i].is_dir) continue;
        if (has_ext_ci(s_entries[i].name, ".cue")) {
            size_t clen = strlen(s_entries[i].name);
            if (clen == len && strncasecmp(s_entries[i].name, stem, len - 4) == 0) {
                return 1;
            }
        }
    }
    return 0;
}

static bool has_parent_dir(const char *dir)
{
    if (!dir || dir[0] == '\0') return false;
    const char *colon = strchr(dir, ':');
    if (!colon) return false;
    const char *after = colon + 1;
    while (*after == '/') after++;
    return *after != '\0';
}

static void scan_directory(const char *dir_path)
{
    s_num_entries = 0;

    if (has_parent_dir(dir_path)) {
        strcpy(s_entries[s_num_entries].name, "..");
        s_entries[s_num_entries].is_dir = true;
        s_entries[s_num_entries].size = 0;
        s_num_entries++;
    }

    SceUID dfd = sceIoDopen(dir_path);
    if (dfd >= 0) {
        SceIoDirent ent;
        memset(&ent, 0, sizeof(ent));
        while (sceIoDread(dfd, &ent) > 0 && s_num_entries < MAX_FILES) {
            if (ent.d_name[0] == '\0' || strcmp(ent.d_name, ".") == 0 || strcmp(ent.d_name, "..") == 0) {
                memset(&ent, 0, sizeof(ent));
                continue;
            }
            if (ent.d_name[0] == '.') {
                memset(&ent, 0, sizeof(ent));
                continue;
            }
            bool is_dir = SCE_S_ISDIR(ent.d_stat.st_mode) != 0;
            if (!is_dir) {
                if (!is_valid_ext(ent.d_name)) {
                    memset(&ent, 0, sizeof(ent));
                    continue;
                }
            }
            strncpy(s_entries[s_num_entries].name, ent.d_name, 255);
            s_entries[s_num_entries].name[255] = '\0';
            s_entries[s_num_entries].is_dir = is_dir;
            s_entries[s_num_entries].size = is_dir ? 0ULL : (unsigned long long)ent.d_stat.st_size;
            s_num_entries++;
            memset(&ent, 0, sizeof(ent));
        }
        sceIoDclose(dfd);
    }

    if (s_cd_mode && s_num_entries > 1) {
        int write_idx = 0;
        for (int i = 0; i < s_num_entries; i++) {
            if (entry_is_hidden_cue_bin(&s_entries[i])) continue;
            if (write_idx != i) s_entries[write_idx] = s_entries[i];
            write_idx++;
        }
        s_num_entries = write_idx;
    }

    if (s_num_entries > 0) {
        qsort(s_entries, s_num_entries, sizeof(FileEntry), compare_entries);
    }
}

static void free_cover_surface(void)
{
    if (s_cover_scaled) {
        SDL_FreeSurface(s_cover_scaled);
        s_cover_scaled = NULL;
    }
    s_cover_loaded_path[0] = '\0';
    s_last_selected_file[0] = '\0';
    s_last_cover_x = 0;
    s_last_cover_y = 0;
}

static SDL_Surface *prescale_surface_to_preview(SDL_Surface *raw)
{
    if (!raw || !prSDLScreen || raw->w <= 0 || raw->h <= 0) return NULL;
    SDL_Surface *conv = SDL_DisplayFormat(raw);
    if (!conv) return NULL;

    float max_w = VITA_PREVIEW_W - 16.0f;
    float max_h = VITA_PREVIEW_H - 16.0f;
    float sw = (float)conv->w;
    float sh = (float)conv->h;
    float scale_x = max_w / sw;
    float scale_y = max_h / sh;
    float scale = (scale_x < scale_y) ? scale_x : scale_y;
    if (scale > 2.0f) scale = 2.0f;

    int dw = (int)(sw * scale);
    int dh = (int)(sh * scale);
    if (dw < 1) dw = 1;
    if (dh < 1) dh = 1;
    if (dw > (int)max_w) dw = (int)max_w;
    if (dh > (int)max_h) dh = (int)max_h;

    SDL_PixelFormat *pf = prSDLScreen->format;
    SDL_Surface *scaled = SDL_CreateRGBSurface(
        SDL_SWSURFACE, dw, dh, pf->BitsPerPixel,
        pf->Rmask, pf->Gmask, pf->Bmask, 0);
    if (!scaled) {
        SDL_FreeSurface(conv);
        return NULL;
    }

    SDL_Rect src_r = { 0, 0, (Uint16)conv->w, (Uint16)conv->h };
    SDL_Rect dst_r = { 0, 0, (Uint16)dw, (Uint16)dh };
    SDL_SoftStretch(conv, &src_r, scaled, &dst_r);
    SDL_FreeSurface(conv);
    return scaled;
}

static void load_cover_for_entry(const char *dir_path, const FileEntry *entry)
{
    if (!entry || entry->is_dir) {
        free_cover_surface();
        return;
    }

    char full_file[MAX_PATH_LEN];
    snprintf(full_file, sizeof(full_file), "%s/%s", dir_path, entry->name);
    if (strcmp(full_file, s_last_selected_file) == 0) {
        return;
    }

    free_cover_surface();
    strncpy(s_last_selected_file, full_file, sizeof(s_last_selected_file) - 1);

    if (s_img_mode) {
        SceIoStat st;
        if (sceIoGetstat(full_file, &st) >= 0 && st.st_size > 0) {
            SDL_Surface *raw = IMG_Load(full_file);
            if (raw) {
                s_cover_scaled = prescale_surface_to_preview(raw);
                SDL_FreeSurface(raw);
                if (s_cover_scaled) {
                    strncpy(s_cover_loaded_path, full_file, sizeof(s_cover_loaded_path) - 1);
                    s_last_cover_x = (int)(VITA_PREVIEW_X + (VITA_PREVIEW_W - (float)s_cover_scaled->w) * 0.5f);
                    s_last_cover_y = (int)(VITA_PREVIEW_Y + (VITA_PREVIEW_H - (float)s_cover_scaled->h) * 0.5f);
                }
            }
        }
        return;
    }

    char base_no_ext[256];
    strncpy(base_no_ext, entry->name, sizeof(base_no_ext) - 1);
    base_no_ext[sizeof(base_no_ext) - 1] = '\0';
    char *dot = strrchr(base_no_ext, '.');
    if (dot) *dot = '\0';

    char clean_name[256];
    int cidx = 0;
    for (int i = 0; base_no_ext[i] != '\0' && cidx < 250; i++) {
        if (base_no_ext[i] == '(' || base_no_ext[i] == '[') break;
        clean_name[cidx++] = base_no_ext[i];
    }
    while (cidx > 0 && clean_name[cidx - 1] == ' ') cidx--;
    clean_name[cidx] = '\0';

    char test_paths[12][MAX_PATH_LEN];
    snprintf(test_paths[0],  MAX_PATH_LEN, "%s/%s.png", dir_path, base_no_ext);
    snprintf(test_paths[1],  MAX_PATH_LEN, "%s/%s.jpg", dir_path, base_no_ext);
    snprintf(test_paths[2],  MAX_PATH_LEN, "ux0:/data/amiganexus/covers/%s.png", base_no_ext);
    snprintf(test_paths[3],  MAX_PATH_LEN, "ux0:/data/amiganexus/covers/%s.jpg", base_no_ext);
    snprintf(test_paths[4],  MAX_PATH_LEN, "ux0:/data/uae4all/covers/%s.png", base_no_ext);
    snprintf(test_paths[5],  MAX_PATH_LEN, "ux0:/data/uae4all/covers/%s.jpg", base_no_ext);
    snprintf(test_paths[6],  MAX_PATH_LEN, "ux0:/data/amiganexus/covers/%s.png", clean_name);
    snprintf(test_paths[7],  MAX_PATH_LEN, "ux0:/data/amiganexus/covers/%s.jpg", clean_name);
    snprintf(test_paths[8],  MAX_PATH_LEN, "ux0:/data/uae4all/covers/%s.png", clean_name);
    snprintf(test_paths[9],  MAX_PATH_LEN, "ux0:/data/uae4all/covers/%s.jpg", clean_name);
    snprintf(test_paths[10], MAX_PATH_LEN, "ux0:/data/amiganexus/thumbs/%s.png", base_no_ext);
    snprintf(test_paths[11], MAX_PATH_LEN, "ux0:/data/uae4all/thumbs/%s.png", base_no_ext);

    for (int i = 0; i < 12; i++) {
        if (i >= 6 && i <= 9 && clean_name[0] == '\0') continue;
        SceIoStat st;
        if (sceIoGetstat(test_paths[i], &st) >= 0 && st.st_size > 0) {
            SDL_Surface *raw = IMG_Load(test_paths[i]);
            if (raw) {
                s_cover_scaled = prescale_surface_to_preview(raw);
                SDL_FreeSurface(raw);
                if (s_cover_scaled) {
                    strncpy(s_cover_loaded_path, test_paths[i], sizeof(s_cover_loaded_path) - 1);
                    s_last_cover_x = (int)(VITA_PREVIEW_X + (VITA_PREVIEW_W - (float)s_cover_scaled->w) * 0.5f);
                    s_last_cover_y = (int)(VITA_PREVIEW_Y + (VITA_PREVIEW_H - (float)s_cover_scaled->h) * 0.5f);
                    break;
                }
            }
        }
    }
}

static char get_entry_letter(const char *name)
{
    if (!name || name[0] == '\0') return ' ';
    if (strcmp(name, "..") == 0) return '^';
    int idx = 0;
    while (name[idx] != '\0' &&
           (name[idx] == '[' || name[idx] == '(' || name[idx] == '_' ||
            name[idx] == '.' || name[idx] == ' ' || name[idx] == '-')) {
        idx++;
    }
    if (name[idx] == '\0') return (char)toupper((unsigned char)name[0]);
    return (char)toupper((unsigned char)name[idx]);
}

static int find_next_letter_index(int current_idx, int direction)
{
    if (s_num_entries <= 1) return 0;
    if (current_idx < 0) current_idx = 0;
    if (current_idx >= s_num_entries) current_idx = s_num_entries - 1;
    char cur_char = get_entry_letter(s_entries[current_idx].name);

    if (direction > 0) {
        for (int i = current_idx + 1; i < s_num_entries; i++) {
            char c = get_entry_letter(s_entries[i].name);
            if (c != cur_char) return i;
        }
        return 0;
    } else {
        for (int i = current_idx - 1; i >= 0; i--) {
            char c = get_entry_letter(s_entries[i].name);
            if (c != cur_char) {
                while (i > 0 && get_entry_letter(s_entries[i - 1].name) == c) {
                    i--;
                }
                return i;
            }
        }
        return s_num_entries - 1;
    }
}

static const char *current_partition_label(void)
{
    if (strncasecmp(s_current_dir, "uma0:", 5) == 0) return "UMA0";
    if (strncasecmp(s_current_dir, "imc0:", 5) == 0) return "IMC0";
    if (strncasecmp(s_current_dir, "xmc0:", 5) == 0) return "XMC0";
    return "UX0";
}

int vita_gui_run_browser(char *out_path, const char *start_dir, int disk_drive_idx)
{
    s_hdf_mode   = (disk_drive_idx >= 4 && disk_drive_idx <= 7) ? 1 : 0;
    s_cd_mode    = (disk_drive_idx == 8) ? 1 : 0;
    s_conf_mode  = (disk_drive_idx == 9) ? 1 : 0;
    s_state_mode = (disk_drive_idx == 10) ? 1 : 0;
    s_lha_mode   = (disk_drive_idx == 11) ? 1 : 0;
    s_rom_mode   = (disk_drive_idx == 12) ? 1 : 0;
    s_remap_mode = (disk_drive_idx == 13) ? 1 : 0;
    s_img_mode   = (disk_drive_idx == 14) ? 1 : 0;

    if (start_dir && start_dir[0] != '\0' && dir_exists(start_dir)) {
        strncpy(s_current_dir, start_dir, sizeof(s_current_dir) - 1);
        s_current_dir[sizeof(s_current_dir) - 1] = '\0';
    } else if (s_current_dir[0] == '\0' || !dir_exists(s_current_dir)) {
        if (dir_exists("ux0:/data/amiganexus/roms"))
            strcpy(s_current_dir, "ux0:/data/amiganexus/roms");
        else if (dir_exists("ux0:/data/uae4all/roms"))
            strcpy(s_current_dir, "ux0:/data/uae4all/roms");
        else if (dir_exists("ux0:/data/amiganexus"))
            strcpy(s_current_dir, "ux0:/data/amiganexus");
        else
            strcpy(s_current_dir, "ux0:/");
    }

    size_t dlen = strlen(s_current_dir);
    while (dlen > 5 && s_current_dir[dlen - 1] == '/') {
        s_current_dir[--dlen] = '\0';
    }

    scan_directory(s_current_dir);
    free_cover_surface();

    VitaInputState input;
    memset(&input, 0, sizeof(input));
    VitaSystemInfo sysinfo;
    memset(&sysinfo, 0, sizeof(sysinfo));

    int selected_idx = 0;
    int scroll_offset = 0;
    int result = 0;
    const int visible_items = VITA_LIST_ROWS;

    if (s_num_entries > 1 && strcmp(s_entries[0].name, "..") == 0) {
        selected_idx = 1;
    }

    bool running = true;
    while (running) {
        vita_gui_update_input(&input);
        vita_gui_update_system_info(&sysinfo);

        if (input.pressed & SCE_CTRL_UP) {
            if (selected_idx > 0) selected_idx--;
            else if (s_num_entries > 0) selected_idx = s_num_entries - 1;
        }
        if (input.pressed & SCE_CTRL_DOWN) {
            if (selected_idx < s_num_entries - 1) selected_idx++;
            else selected_idx = 0;
        }
        if (input.pressed & SCE_CTRL_LTRIGGER) {
            selected_idx -= 18;
            if (selected_idx < 0) selected_idx = 0;
        }
        if (input.pressed & SCE_CTRL_RTRIGGER) {
            selected_idx += 18;
            if (selected_idx >= s_num_entries) selected_idx = (s_num_entries > 0) ? (s_num_entries - 1) : 0;
        }
        if (input.pressed & SCE_CTRL_LEFT) {
            selected_idx = find_next_letter_index(selected_idx, -1);
        }
        if ((input.pressed & SCE_CTRL_RIGHT) || (input.pressed & SCE_CTRL_TRIANGLE)) {
            selected_idx = find_next_letter_index(selected_idx, 1);
        }

        if (input.pressed & SCE_CTRL_SELECT) {
            for (int tries = 0; tries < 4; tries++) {
                s_partition_idx = (s_partition_idx + 1) % 4;
                SceUID tfd = sceIoDopen(s_partitions[s_partition_idx]);
                if (tfd >= 0) {
                    sceIoDclose(tfd);
                    strncpy(s_current_dir, s_partitions[s_partition_idx], sizeof(s_current_dir) - 1);
                    s_current_dir[sizeof(s_current_dir) - 1] = '\0';
                    scan_directory(s_current_dir);
                    selected_idx = 0;
                    scroll_offset = 0;
                    free_cover_surface();
                    break;
                }
            }
        }

        if (input.touch_tap) {
            float list_x0 = VITA_LIST_X + VITA_LIST_PAD_X;
            float list_y0 = VITA_LIST_Y + VITA_LIST_PAD_Y;
            float list_y1 = list_y0 + (float)visible_items * VITA_LIST_ROW_H;
            if (input.touch_x >= list_x0 && input.touch_x <= list_x0 + VITA_LIST_ITEM_W &&
                input.touch_y >= list_y0 && input.touch_y < list_y1) {
                int hit = scroll_offset + (int)((input.touch_y - list_y0) / VITA_LIST_ROW_H);
                if (hit >= 0 && hit < s_num_entries) {
                    if (hit == selected_idx) {
                        input.pressed |= SCE_CTRL_CROSS;
                    } else {
                        selected_idx = hit;
                    }
                }
            } else if (input.touch_x >= VITA_INFO_X && input.touch_y >= 485) {
                if (input.touch_x < 500) input.pressed |= SCE_CTRL_CROSS;
                else if (input.touch_x < 615) input.pressed |= SCE_CTRL_CIRCLE;
                else if (input.touch_x < 720) input.pressed |= SCE_CTRL_TRIANGLE;
                else if (input.touch_x < 835 && disk_drive_idx <= 8) input.pressed |= SCE_CTRL_SQUARE;
                else input.pressed |= SCE_CTRL_SELECT;
            }
        }

        if (selected_idx < scroll_offset) {
            scroll_offset = selected_idx;
        } else if (selected_idx >= scroll_offset + visible_items) {
            scroll_offset = selected_idx - visible_items + 1;
        }
        if (scroll_offset < 0) scroll_offset = 0;

        if (input.pressed & SCE_CTRL_CIRCLE) {
            result = 0;
            running = false;
            continue;
        }

        if ((input.pressed & SCE_CTRL_SQUARE) && disk_drive_idx <= 8) {
            if (out_path) out_path[0] = '\0';
            result = 2;
            running = false;
            continue;
        }

        if ((input.pressed & SCE_CTRL_CROSS) && selected_idx >= 0 && selected_idx < s_num_entries) {
            FileEntry *sel = &s_entries[selected_idx];
            if (sel->is_dir) {
                if (strcmp(sel->name, "..") == 0) {
                    char *last_slash = strrchr(s_current_dir, '/');
                    if (last_slash && last_slash > strchr(s_current_dir, ':')) {
                        if (last_slash == strchr(s_current_dir, ':') + 1) {
                            *(last_slash + 1) = '\0';
                        } else {
                            *last_slash = '\0';
                        }
                    }
                } else {
                    size_t clen = strlen(s_current_dir);
                    if (clen > 0 && s_current_dir[clen - 1] == '/') {
                        snprintf(s_current_dir + clen, sizeof(s_current_dir) - clen, "%s", sel->name);
                    } else {
                        snprintf(s_current_dir + clen, sizeof(s_current_dir) - clen, "/%s", sel->name);
                    }
                }
                scan_directory(s_current_dir);
                selected_idx = 0;
                scroll_offset = 0;
                free_cover_surface();
            } else {
                if (out_path) {
                    size_t clen = strlen(s_current_dir);
                    if (clen > 0 && s_current_dir[clen - 1] == '/') {
                        snprintf(out_path, MAX_PATH_LEN, "%s%s", s_current_dir, sel->name);
                    } else {
                        snprintf(out_path, MAX_PATH_LEN, "%s/%s", s_current_dir, sel->name);
                    }
                }
                result = 1;
                running = false;
                continue;
            }
        }

        if (selected_idx >= 0 && selected_idx < s_num_entries) {
            load_cover_for_entry(s_current_dir, &s_entries[selected_idx]);
        } else {
            free_cover_surface();
        }

        const char *sec = get_browser_section_label(disk_drive_idx);
        vita_draw_vision_frame(sec);

        if (s_num_entries == 0) {
            vita_draw_vision_row(0, "[ Empty Directory ]", "--", true, true, false);
        } else {
            for (int row = 0; row < visible_items; row++) {
                int idx = scroll_offset + row;
                if (idx >= s_num_entries) break;
                FileEntry *e = &s_entries[idx];
                char disp[128];
                if (strcmp(e->name, "..") == 0) {
                    strcpy(disp, "< Parent Directory >");
                } else {
                    snprintf(disp, sizeof(disp), "%s", e->name);
                }
                vita_draw_vision_row(row, disp, get_file_tag(e), idx == selected_idx, e->is_dir, false);
            }
        }

        vita_draw_vision_scrollbar(selected_idx, s_num_entries, visible_items);

        char badge_mid[24];
        snprintf(badge_mid, sizeof(badge_mid), "%03d/%03d",
                 s_num_entries > 0 ? (selected_idx + 1) : 0, s_num_entries);

        bool has_file = (selected_idx >= 0 && selected_idx < s_num_entries && !s_entries[selected_idx].is_dir);
        char seed_buf[16];
        if (selected_idx >= 0 && selected_idx < s_num_entries) {
            snprintf(seed_buf, sizeof(seed_buf), "%c", get_entry_letter(s_entries[selected_idx].name));
        } else {
            strcpy(seed_buf, "-");
        }
        vita_draw_vision_side_panel(&sysinfo, sec, badge_mid, current_partition_label(), seed_buf, has_file);

        if (s_cover_scaled && has_file) {
            SDL_Rect dst_r = {
                (Sint16)s_last_cover_x,
                (Sint16)s_last_cover_y,
                (Uint16)s_cover_scaled->w,
                (Uint16)s_cover_scaled->h
            };
            SDL_BlitSurface(s_cover_scaled, NULL, prSDLScreen, &dst_r);
        } else {
            float cx = VITA_PREVIEW_X + VITA_PREVIEW_W * 0.5f;
            float cy = VITA_PREVIEW_Y + VITA_PREVIEW_H * 0.5f;
            vita_draw_rounded_rect(VITA_PREVIEW_X + 6.0f, VITA_PREVIEW_Y + 6.0f,
                                   VITA_PREVIEW_W - 12.0f, VITA_PREVIEW_H - 12.0f,
                                   0.0f, RGBA8(4, 10, 20, 255));
            vita_draw_boing_ball_icon(cx, cy - 26.0f, 38.0f, 0.0f);
            if (has_file) {
                vita_draw_text_centered(cx, cy + 32.0f, VITA_COLOR_CYAN_BRIGHT, 0.90f, s_entries[selected_idx].name);
                vita_draw_text_centered(cx, cy + 58.0f, VITA_COLOR_TEXT_DIM, 0.78f, "NO COVER ART FOUND");
            } else {
                vita_draw_text_centered(cx, cy + 32.0f, VITA_COLOR_TEXT_FOLDER, 0.90f, "FOLDER BROWSER");
                vita_draw_text_centered(cx, cy + 58.0f, VITA_COLOR_TEXT_DIM, 0.78f, current_partition_label());
            }
        }

        if (selected_idx >= 0 && selected_idx < s_num_entries) {
            FileEntry *sel = &s_entries[selected_idx];
            vita_draw_vision_info_line(348.0f, sel->is_dir ? "Folder:" : "Title:",
                                       strcmp(sel->name, "..") == 0 ? "Parent Directory" : sel->name,
                                       VITA_COLOR_TEXT_WHITE);
            vita_draw_vision_info_line(372.0f, "Path:", s_current_dir, VITA_COLOR_TEXT_FOLDER);
            if (sel->is_dir) {
                vita_draw_vision_info_line(396.0f, "Format:", "Directory", VITA_COLOR_TEXT_MUTED);
                vita_draw_vision_info_line(420.0f, "Size:", "--", VITA_COLOR_TEXT_MUTED);
            } else {
                char size_str[64];
                if (sel->size >= 1073741824ULL)
                    snprintf(size_str, sizeof(size_str), "%.2f GB (%llu bytes)", (double)sel->size / 1073741824.0, sel->size);
                else if (sel->size >= 1048576ULL)
                    snprintf(size_str, sizeof(size_str), "%.1f MB (%llu bytes)", (double)sel->size / 1048576.0, sel->size);
                else
                    snprintf(size_str, sizeof(size_str), "%llu KB (%llu bytes)", sel->size / 1024ULL, sel->size);
                vita_draw_vision_info_line(396.0f, "Format:", get_file_type_desc(sel->name), VITA_COLOR_CYAN_BRIGHT);
                vita_draw_vision_info_line(420.0f, "Size:", size_str, VITA_COLOR_TEXT_WHITE);
            }
            char nav_str[64];
            snprintf(nav_str, sizeof(nav_str), "%s  |  Index [%c]  |  Target %s",
                     current_partition_label(), get_entry_letter(sel->name), sec);
            vita_draw_vision_info_line(444.0f, "Drive:", nav_str, VITA_COLOR_TEXT_MUTED);
        }

        float hx = VITA_INFO_X + 6.0f;
        float hy = 492.0f;
        vita_draw_hint_item(hx, hy, VITA_BTN_CROSS, "Open");
        hx = vita_hint_item_end_x(hx, VITA_BTN_CROSS, "Open") + 10.0f;
        vita_draw_hint_item(hx, hy, VITA_BTN_CIRCLE, "Back");
        hx = vita_hint_item_end_x(hx, VITA_BTN_CIRCLE, "Back") + 10.0f;
        vita_draw_hint_item(hx, hy, VITA_BTN_TRIANGLE, "A-Z");
        hx = vita_hint_item_end_x(hx, VITA_BTN_TRIANGLE, "A-Z") + 10.0f;
        if (disk_drive_idx <= 8) {
            vita_draw_hint_item(hx, hy, VITA_BTN_SQUARE, "Eject");
            hx = vita_hint_item_end_x(hx, VITA_BTN_SQUARE, "Eject") + 10.0f;
        }
        vita_draw_hint_item(hx, hy, VITA_BTN_SELECT, "Part.");

        SDL_Flip(prSDLScreen);
        sceKernelDelayThread(1000);
    }

    free_cover_surface();
    return result;
}

#endif
