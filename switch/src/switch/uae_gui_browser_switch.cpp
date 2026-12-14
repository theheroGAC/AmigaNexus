#ifdef __SWITCH__

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>

#include <SDL.h>
#include <SDL_image.h>

#include "sysconfig.h"
#include "sysdeps.h"
#include "config.h"
#include "options.h"
#include "uae.h"
#include "menu.h"
#include "menu_config.h"

#include "uae_gui_switch.h"

extern SDL_Surface *prSDLScreen;

static inline Uint32 to_sdl_color(unsigned int col)
{
    Uint8 r = (col >> 0) & 0xFF;
    Uint8 g = (col >> 8) & 0xFF;
    Uint8 b = (col >> 16) & 0xFF;
    return SDL_MapRGB(prSDLScreen->format, r, g, b);
}

#define MAX_ENTRIES 8192
#define MAX_PATH_LEN 512

typedef struct {
    char name[256];
    bool is_dir;
    size_t size;
} FileEntry;

static FileEntry s_entries[MAX_ENTRIES];
static int s_num_entries = 0;
static char s_current_dir[MAX_PATH_LEN] = "./roms";
static bool s_hdf_mode = false;
static bool s_cd_mode = false;
static bool s_conf_mode = false;
static bool s_lha_mode = false;
static bool s_state_mode = false;
static bool s_dir_picker_mode = false;
static bool s_rom_mode = false;
static SDL_Surface *s_cover_surf = NULL;
static char s_cover_loaded_path[MAX_PATH_LEN] = "";
static int s_last_cover_x = 0;
static int s_last_cover_y = 0;

static void free_browser_cover(void)
{
    if (s_cover_surf) {
        SDL_FreeSurface(s_cover_surf);
        s_cover_surf = NULL;
    }
    s_cover_loaded_path[0] = '\0';
}

static bool dir_exists_local(const char *path)
{
    if (!path || path[0] == '\0') return false;
    struct stat st;
    return (stat(path, &st) == 0 && S_ISDIR(st.st_mode));
}

static bool is_supported_ext(const char *name)
{
    const char *ext = strrchr(name, '.');
    if (s_dir_picker_mode)
        return true;
    if (s_rom_mode) {
        if (!ext) return (strncasecmp(name, "kick", 4) == 0);
        return (strcasecmp(ext, ".rom") == 0 || strcasecmp(ext, ".bin") == 0 ||
                strcasecmp(ext, ".a500") == 0 || strcasecmp(ext, ".a600") == 0 ||
                strcasecmp(ext, ".a1200") == 0 || strcasecmp(ext, ".a4000") == 0 ||
                strcasecmp(ext, ".cd32") == 0 || strcasecmp(ext, ".cdtv") == 0 ||
                strcasecmp(ext, ".ext") == 0);
    }
    if (!ext) return false;
    if (s_conf_mode)
        return (strcasecmp(ext, ".conf") == 0);
    if (s_lha_mode)
        return (strcasecmp(ext, ".lha") == 0 || strcasecmp(ext, ".lzh") == 0);
    if (s_state_mode)
        return (strcasecmp(ext, ".asf") == 0);
    if (s_cd_mode) {
        return (strcasecmp(ext, ".iso") == 0 || strcasecmp(ext, ".cue") == 0 ||
                strcasecmp(ext, ".chd") == 0 || strcasecmp(ext, ".bin") == 0 ||
                strcasecmp(ext, ".img") == 0 || strcasecmp(ext, ".zip") == 0 ||
                strcasecmp(ext, ".7z") == 0);
    }
    if (s_hdf_mode) {
        return (strcasecmp(ext, ".hdf") == 0 || strcasecmp(ext, ".hda") == 0 ||
                strcasecmp(ext, ".vhd") == 0 || strcasecmp(ext, ".chd") == 0 ||
                strcasecmp(ext, ".zip") == 0 || strcasecmp(ext, ".7z") == 0 ||
                strcasecmp(ext, ".gz") == 0 || strcasecmp(ext, ".xz") == 0);
    }

    if (strcasecmp(ext, ".adf") == 0 || strcasecmp(ext, ".adz") == 0 ||
        strcasecmp(ext, ".dms") == 0 || strcasecmp(ext, ".m3u") == 0 ||
        strcasecmp(ext, ".chd") == 0 || strcasecmp(ext, ".lha") == 0 ||
        strcasecmp(ext, ".lzh") == 0 || strcasecmp(ext, ".ipf") == 0 ||
        strcasecmp(ext, ".hdf") == 0 || strcasecmp(ext, ".zip") == 0 ||
        strcasecmp(ext, ".7z") == 0 || strcasecmp(ext, ".gz") == 0 ||
        strcasecmp(ext, ".xz") == 0 || strcasecmp(ext, ".bz2") == 0 ||
        strcasecmp(ext, ".iso") == 0 || strcasecmp(ext, ".cue") == 0 ||
        strcasecmp(ext, ".fdi") == 0) {
        return true;
    }
    return false;
}

static int compare_entries(const void *a, const void *b)
{
    const FileEntry *ea = (const FileEntry *)a;
    const FileEntry *eb = (const FileEntry *)b;

    if (strcmp(ea->name, "..") == 0) return -1;
    if (strcmp(eb->name, "..") == 0) return 1;

    if (ea->is_dir && !eb->is_dir) return -1;
    if (!ea->is_dir && eb->is_dir) return 1;

    return strcasecmp(ea->name, eb->name);
}

static void scan_directory(const char *path)
{
    s_num_entries = 0;

    if (strcmp(path, "/") != 0 && strcmp(path, "sdmc:/") != 0 && strcmp(path, "sdmc:") != 0) {
        strncpy(s_entries[0].name, "..", sizeof(s_entries[0].name));
        s_entries[0].is_dir = true;
        s_entries[0].size = 0;
        s_num_entries = 1;
    }

    DIR *dfd = opendir(path);
    if (dfd) {
        struct dirent *dir;
        while ((dir = readdir(dfd)) != NULL && s_num_entries < MAX_ENTRIES) {
            if (dir->d_name[0] == '.' && dir->d_name[1] != '.') {
                continue;
            }
            char full[1024];
            snprintf(full, sizeof(full), "%s/%s", path, dir->d_name);
            struct stat st;
            bool is_dir = false;
            size_t fsz = 0;
            if (stat(full, &st) == 0) {
                is_dir = S_ISDIR(st.st_mode);
                fsz = (size_t)st.st_size;
            }
            bool supported = is_supported_ext(dir->d_name);
            if (is_dir || supported) {
                strncpy(s_entries[s_num_entries].name, dir->d_name, sizeof(s_entries[s_num_entries].name) - 1);
                s_entries[s_num_entries].name[sizeof(s_entries[s_num_entries].name) - 1] = '\0';
                s_entries[s_num_entries].is_dir = is_dir;
                s_entries[s_num_entries].size = fsz;
                s_num_entries++;
            }
        }
        closedir(dfd);
    }

    if (s_num_entries > 0) {
        qsort(s_entries, s_num_entries, sizeof(FileEntry), compare_entries);
    }
}

static SDL_Surface *prescale_browser_cover(SDL_Surface *raw)
{
    if (!raw || !prSDLScreen || raw->w <= 0 || raw->h <= 0) return NULL;
    SDL_Surface *conv = SDL_DisplayFormat(raw);
    if (!conv) return NULL;
    float max_w = SWITCH_PREVIEW_W - 12.0f;
    float max_h = SWITCH_PREVIEW_H - 12.0f;
    float sx = max_w / (float)conv->w;
    float sy = max_h / (float)conv->h;
    float sc = (sx < sy) ? sx : sy;
    if (sc > 2.0f) sc = 2.0f;
    int dw = (int)((float)conv->w * sc);
    int dh = (int)((float)conv->h * sc);
    if (dw < 1) dw = 1;
    if (dh < 1) dh = 1;
    if (dw > (int)max_w) dw = (int)max_w;
    if (dh > (int)max_h) dh = (int)max_h;

    SDL_PixelFormat *pf = prSDLScreen->format;
    SDL_Surface *scaled = SDL_CreateRGBSurface(SDL_SWSURFACE, dw, dh, pf->BitsPerPixel,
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

static void try_load_cover(const char *dir_path, const char *filename)
{
    free_browser_cover();
    if (!filename || filename[0] == '\0')
        return;

    char base_no_ext[256];
    strncpy(base_no_ext, filename, sizeof(base_no_ext) - 1);
    base_no_ext[sizeof(base_no_ext) - 1] = '\0';
    char *dot = strrchr(base_no_ext, '.');
    if (dot) *dot = '\0';

    char test_paths[6][MAX_PATH_LEN];
    snprintf(test_paths[0], MAX_PATH_LEN, "%s/%s.png", dir_path, base_no_ext);
    snprintf(test_paths[1], MAX_PATH_LEN, "%s/%s.jpg", dir_path, base_no_ext);
    snprintf(test_paths[2], MAX_PATH_LEN, "./data/covers/%s.png", base_no_ext);
    snprintf(test_paths[3], MAX_PATH_LEN, "./data/covers/%s.jpg", base_no_ext);
    snprintf(test_paths[4], MAX_PATH_LEN, "./covers/%s.png", base_no_ext);
    snprintf(test_paths[5], MAX_PATH_LEN, "./data/thumbs/%s.png", base_no_ext);

    for (int i = 0; i < 6; i++) {
        struct stat st;
        if (stat(test_paths[i], &st) == 0 && st.st_size > 0) {
            SDL_Surface *raw = IMG_Load(test_paths[i]);
            if (raw) {
                s_cover_surf = prescale_browser_cover(raw);
                SDL_FreeSurface(raw);
                if (s_cover_surf) {
                    strncpy(s_cover_loaded_path, test_paths[i], sizeof(s_cover_loaded_path) - 1);
                    s_cover_loaded_path[sizeof(s_cover_loaded_path) - 1] = '\0';
                    s_last_cover_x = (int)(SWITCH_PREVIEW_X + (SWITCH_PREVIEW_W - (float)s_cover_surf->w) * 0.5f);
                    s_last_cover_y = (int)(SWITCH_PREVIEW_Y + (SWITCH_PREVIEW_H - (float)s_cover_surf->h) * 0.5f);
                    break;
                }
            }
        }
    }
}

static const char *get_browser_section_label(int disk_drive_idx)
{
    if (s_dir_picker_mode) return "FOLDER";
    if (s_rom_mode) return "ROM";
    if (s_lha_mode) return "LHA";
    if (s_conf_mode) return "CONF";
    if (s_state_mode) return "SAVE";
    if (s_hdf_mode) return "HDF";
    if (s_cd_mode) return "CD32";
    static char df_lbl[16];
    snprintf(df_lbl, sizeof(df_lbl), "DF%d", disk_drive_idx);
    return df_lbl;
}

static const char *get_file_tag(const FileEntry *e)
{
    if (e->is_dir) {
        if (strcmp(e->name, "..") == 0) return "BACK";
        return "DIR";
    }
    const char *ext = strrchr(e->name, '.');
    if (!ext) return "FILE";
    if (!strcasecmp(ext, ".adf") || !strcasecmp(ext, ".adz") || !strcasecmp(ext, ".ipf") || !strcasecmp(ext, ".dms"))
        return "ADF";
    if (!strcasecmp(ext, ".m3u")) return "M3U";
    if (!strcasecmp(ext, ".lha") || !strcasecmp(ext, ".lzh")) return "LHA";
    if (!strcasecmp(ext, ".zip") || !strcasecmp(ext, ".7z")) return "ZIP";
    if (!strcasecmp(ext, ".iso") || !strcasecmp(ext, ".cue") || !strcasecmp(ext, ".bin") || !strcasecmp(ext, ".img") || !strcasecmp(ext, ".chd"))
        return "CD32";
    if (!strcasecmp(ext, ".hdf") || !strcasecmp(ext, ".hda") || !strcasecmp(ext, ".vhd")) return "HDF";
    if (!strcasecmp(ext, ".conf")) return "CONF";
    if (!strcasecmp(ext, ".asf")) return "SAVE";
    if (!strcasecmp(ext, ".rom") || !strcasecmp(ext, ".ext")) return "ROM";
    return "FILE";
}

static const char *get_file_type_desc(const char *name)
{
    const char *ext = strrchr(name, '.');
    if (!ext) return "Amiga File";
    if (!strcasecmp(ext, ".adf")) return "Standard ADF Floppy";
    if (!strcasecmp(ext, ".m3u")) return "M3U Multi-Disk Playlist";
    if (!strcasecmp(ext, ".chd")) return "CHD Compressed Image";
    if (!strcasecmp(ext, ".ipf")) return "CAPS / IPF Preservation";
    if (!strcasecmp(ext, ".adz")) return "Compressed ADF";
    if (!strcasecmp(ext, ".dms")) return "DMS Disk Masher";
    if (!strcasecmp(ext, ".iso") || !strcasecmp(ext, ".cue") || !strcasecmp(ext, ".bin") || !strcasecmp(ext, ".img")) return "CD32 Optical Disc";
    if (!strcasecmp(ext, ".lha") || !strcasecmp(ext, ".lzh")) return "LHA WHDLoad Archive";
    if (!strcasecmp(ext, ".zip") || !strcasecmp(ext, ".7z")) return "Compressed Archive";
    if (!strcasecmp(ext, ".hdf") || !strcasecmp(ext, ".hda")) return "Hard Disk Image";
    if (!strcasecmp(ext, ".conf")) return "Amiga Configuration";
    if (!strcasecmp(ext, ".asf")) return "Emulator Save State";
    if (!strcasecmp(ext, ".rom") || !strcasecmp(ext, ".ext")) return "Amiga Kickstart ROM";
    return "Amiga File";
}

static char get_entry_letter(const char *name)
{
    if (!name || name[0] == '\0') return ' ';
    int idx = 0;
    while (name[idx] != '\0' && (name[idx] == '[' || name[idx] == '(' || name[idx] == '_' || name[idx] == '.' || name[idx] == ' ' || name[idx] == '-')) {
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
            if (c != cur_char) {
                return i;
            }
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

static int browser_hold_step(int frames)
{
    if (frames <= 8) return 0;
    if (frames <= 22) return 1;
    if (frames <= 40) return 2;
    if (frames <= 60) return 4;
    if (frames <= 90) return 6;
    return 10;
}

int switch_gui_run_browser(char *out_path, const char *start_dir, int disk_drive_idx)
{
    s_hdf_mode = (disk_drive_idx >= 4 && disk_drive_idx < 8);
    s_cd_mode = (disk_drive_idx == 8);
    s_conf_mode = (disk_drive_idx == 9);
    s_state_mode = (disk_drive_idx == 10);
    s_lha_mode = (disk_drive_idx == 11);
    s_dir_picker_mode = (disk_drive_idx == 12);
    s_rom_mode = (disk_drive_idx == 13);

    if (start_dir && start_dir[0] != '\0' && dir_exists_local(start_dir)) {
        strncpy(s_current_dir, start_dir, sizeof(s_current_dir) - 1);
        s_current_dir[sizeof(s_current_dir) - 1] = '\0';
    } else if (!dir_exists_local(s_current_dir)) {
        if (dir_exists_local("./roms")) strcpy(s_current_dir, "./roms");
        else if (dir_exists_local("./data")) strcpy(s_current_dir, "./data");
        else strcpy(s_current_dir, ".");
    }

    scan_directory(s_current_dir);
    free_browser_cover();

    int selected_idx = 0;
    int scroll_offset = 0;
    const int items_per_page = SWITCH_VISION_ROWS;
    int last_cover_idx = -1;

    if (s_num_entries > 1 && strcmp(s_entries[0].name, "..") == 0)
        selected_idx = 1;

    int hold_up_counter = 0;
    int hold_down_counter = 0;
    int cover_pending_idx = -1;
    int cover_pending_wait = 0;

    SwitchInputState input;
    memset(&input, 0, sizeof(input));
    switch_gui_update_input(&input);
    input.prev_pad = input.pad;
    input.pressed = 0;
    SwitchSystemInfo sysinfo;
    memset(&sysinfo, 0, sizeof(sysinfo));

    while (1) {
        switch_gui_update_input(&input);
        switch_gui_update_system_info(&sysinfo);

        if ((input.pressed & SWITCH_BTN_UP) && s_num_entries > 0) {
            selected_idx--;
            if (selected_idx < 0) selected_idx = s_num_entries - 1;
        }
        if ((input.pressed & SWITCH_BTN_DOWN) && s_num_entries > 0) {
            selected_idx++;
            if (selected_idx >= s_num_entries) selected_idx = 0;
        }

        if ((input.held & SWITCH_BTN_UP) && s_num_entries > 0) {
            hold_up_counter++;
            int step = browser_hold_step(hold_up_counter);
            if (step > 0) {
                selected_idx -= step;
                while (selected_idx < 0) selected_idx += s_num_entries;
            }
        } else {
            hold_up_counter = 0;
        }

        if ((input.held & SWITCH_BTN_DOWN) && s_num_entries > 0) {
            hold_down_counter++;
            int step = browser_hold_step(hold_down_counter);
            if (step > 0) {
                selected_idx += step;
                while (selected_idx >= s_num_entries) selected_idx -= s_num_entries;
            }
        } else {
            hold_down_counter = 0;
        }

        if (input.pressed & SWITCH_BTN_ZL) {
            selected_idx -= items_per_page;
            if (selected_idx < 0) selected_idx = 0;
        }
        if ((input.pressed & SWITCH_BTN_ZR) && s_num_entries > 0) {
            selected_idx += items_per_page;
            if (selected_idx >= s_num_entries) selected_idx = s_num_entries - 1;
        }

        if (input.pressed & (SWITCH_BTN_L | SWITCH_BTN_LEFT))
            selected_idx = find_next_letter_index(selected_idx, -1);
        if (input.pressed & (SWITCH_BTN_R | SWITCH_BTN_RIGHT))
            selected_idx = find_next_letter_index(selected_idx, 1);

        if (input.touch_tap) {
            float list_x0 = SWITCH_VISION_LIST_X + SWITCH_VISION_LIST_PAD_X;
            float list_y0 = SWITCH_VISION_LIST_PAD_Y;
            float list_y1 = list_y0 + (float)items_per_page * (SWITCH_VISION_ROW_H + SWITCH_VISION_ROW_GAP);
            if (input.touch_x >= list_x0 && input.touch_x <= list_x0 + SWITCH_VISION_ITEM_W &&
                input.touch_y >= list_y0 && input.touch_y < list_y1) {
                int hit = scroll_offset + (int)((input.touch_y - list_y0) / (SWITCH_VISION_ROW_H + SWITCH_VISION_ROW_GAP));
                if (hit >= 0 && hit < s_num_entries) {
                    if (hit == selected_idx)
                        input.pressed |= SWITCH_BTN_A;
                    else
                        selected_idx = hit;
                }
            }
        }

        if (selected_idx < scroll_offset)
            scroll_offset = selected_idx;
        if (selected_idx >= scroll_offset + items_per_page)
            scroll_offset = selected_idx - items_per_page + 1;
        if (scroll_offset < 0) scroll_offset = 0;

        if (selected_idx != last_cover_idx && selected_idx >= 0 && selected_idx < s_num_entries) {
            last_cover_idx = selected_idx;
            cover_pending_idx = selected_idx;
            cover_pending_wait = 4;
        } else if (cover_pending_idx == selected_idx && selected_idx >= 0 && selected_idx < s_num_entries) {
            if (cover_pending_wait > 0) {
                cover_pending_wait--;
            } else {
                if (!s_entries[selected_idx].is_dir)
                    try_load_cover(s_current_dir, s_entries[selected_idx].name);
                else
                    free_browser_cover();
                cover_pending_idx = -1;
            }
        }

        if (input.pressed & SWITCH_BTN_A) {
            if (selected_idx >= 0 && selected_idx < s_num_entries) {
                FileEntry *ent = &s_entries[selected_idx];
                if (ent->is_dir) {
                    if (strcmp(ent->name, "..") == 0) {
                        if (strcmp(s_current_dir, ".") == 0 || strcmp(s_current_dir, "./") == 0 ||
                            strncmp(s_current_dir, "./", 2) == 0 ||
                            (s_current_dir[0] != '/' && strncmp(s_current_dir, "sdmc:/", 6) != 0)) {
                            char resolved[MAX_PATH_LEN];
                            if (getcwd(resolved, sizeof(resolved)) != NULL && resolved[0] != '\0') {
                                if (strcmp(s_current_dir, ".") == 0 || strcmp(s_current_dir, "./") == 0) {
                                    strncpy(s_current_dir, resolved, sizeof(s_current_dir) - 1);
                                } else {
                                    const char *rel = strncmp(s_current_dir, "./", 2) == 0 ? (s_current_dir + 2) : s_current_dir;
                                    size_t rlen = strlen(resolved);
                                    if (rlen > 0 && resolved[rlen - 1] == '/')
                                        snprintf(s_current_dir, sizeof(s_current_dir), "%s%s", resolved, rel);
                                    else
                                        snprintf(s_current_dir, sizeof(s_current_dir), "%s/%s", resolved, rel);
                                }
                                s_current_dir[sizeof(s_current_dir) - 1] = '\0';
                            }
                        }
                        size_t cur_len = strlen(s_current_dir);
                        while (cur_len > 1 && s_current_dir[cur_len - 1] == '/') {
                            if (strncmp(s_current_dir, "sdmc:/", 6) == 0 && cur_len == 6)
                                break;
                            s_current_dir[--cur_len] = '\0';
                        }
                        char *last_slash = strrchr(s_current_dir, '/');
                        if (strncmp(s_current_dir, "sdmc:/", 6) == 0 && last_slash == s_current_dir + 5) {
                            last_slash[1] = '\0';
                        } else if (last_slash == s_current_dir) {
                            s_current_dir[1] = '\0';
                        } else if (last_slash) {
                            *last_slash = '\0';
                        } else {
                            strcpy(s_current_dir, "/");
                        }
                    } else {
                        char new_dir[MAX_PATH_LEN];
                        if (strcmp(s_current_dir, "/") == 0)
                            snprintf(new_dir, sizeof(new_dir), "/%s", ent->name);
                        else
                            snprintf(new_dir, sizeof(new_dir), "%s/%s", s_current_dir, ent->name);
                        strncpy(s_current_dir, new_dir, sizeof(s_current_dir) - 1);
                        s_current_dir[sizeof(s_current_dir) - 1] = '\0';
                    }
                    scan_directory(s_current_dir);
                    selected_idx = 0;
                    scroll_offset = 0;
                    last_cover_idx = -1;
                    free_browser_cover();
                } else {
                    if (s_dir_picker_mode) {
                        strncpy(out_path, s_current_dir, MAX_PATH_LEN - 1);
                        out_path[MAX_PATH_LEN - 1] = '\0';
                    } else {
                        snprintf(out_path, MAX_PATH_LEN, "%s/%s", s_current_dir, ent->name);
                    }
                    free_browser_cover();
                    while (1) {
                        switch_gui_update_input(&input);
                        if (!(input.pad.buttons & (SWITCH_BTN_A | SWITCH_BTN_B | SWITCH_BTN_X | SWITCH_BTN_Y)))
                            break;
                        SDL_Delay(10);
                    }
                    return 1;
                }
            }
        }

        if (s_dir_picker_mode && (input.pressed & SWITCH_BTN_Y)) {
            strncpy(out_path, s_current_dir, MAX_PATH_LEN - 1);
            out_path[MAX_PATH_LEN - 1] = '\0';
            free_browser_cover();
            while (1) {
                switch_gui_update_input(&input);
                if (!(input.pad.buttons & (SWITCH_BTN_A | SWITCH_BTN_B | SWITCH_BTN_X | SWITCH_BTN_Y)))
                    break;
                SDL_Delay(10);
            }
            return 1;
        }

        if (input.pressed & SWITCH_BTN_B) {
            free_browser_cover();
            while (1) {
                switch_gui_update_input(&input);
                if (!(input.pad.buttons & (SWITCH_BTN_A | SWITCH_BTN_B | SWITCH_BTN_X | SWITCH_BTN_Y)))
                    break;
                SDL_Delay(10);
            }
            return 0;
        }

        if ((input.pressed & SWITCH_BTN_X) && disk_drive_idx <= 8) {
            if (out_path) out_path[0] = '\0';
            free_browser_cover();
            while (1) {
                switch_gui_update_input(&input);
                if (!(input.pad.buttons & (SWITCH_BTN_A | SWITCH_BTN_B | SWITCH_BTN_X | SWITCH_BTN_Y)))
                    break;
                SDL_Delay(10);
            }
            return 2;
        }

        const char *sec = get_browser_section_label(disk_drive_idx);
        switch_draw_vision_frame(sec);

        if (s_num_entries == 0) {
            switch_draw_vision_row(0, "[ Empty Directory ]", "--", true, true, false);
        } else {
            for (int row = 0; row < items_per_page; row++) {
                int idx = scroll_offset + row;
                if (idx >= s_num_entries) break;
                FileEntry *e = &s_entries[idx];
                char disp[128];
                if (strcmp(e->name, "..") == 0)
                    strcpy(disp, "< Parent Directory >");
                else
                    snprintf(disp, sizeof(disp), "%s", e->name);
                switch_draw_vision_row(row, disp, get_file_tag(e), idx == selected_idx, e->is_dir, false);
            }
        }

        switch_draw_vision_scrollbar(selected_idx, s_num_entries, items_per_page);

        char badge_mid[24];
        snprintf(badge_mid, sizeof(badge_mid), "%03d/%03d", s_num_entries > 0 ? (selected_idx + 1) : 0, s_num_entries);
        bool has_file = (selected_idx >= 0 && selected_idx < s_num_entries && !s_entries[selected_idx].is_dir);
        char seed_buf[16];
        if (selected_idx >= 0 && selected_idx < s_num_entries)
            snprintf(seed_buf, sizeof(seed_buf), "%c", get_entry_letter(s_entries[selected_idx].name));
        else
            strcpy(seed_buf, "-");

        switch_draw_vision_side_panel(&sysinfo, sec, badge_mid, s_dir_picker_mode ? "DIR" : "SDMC", seed_buf, has_file);

        switch_draw_preview_panel_box(NULL);
        if (s_cover_surf && has_file) {
            SDL_Rect dst_r = {
                (Sint16)s_last_cover_x, (Sint16)s_last_cover_y,
                (Uint16)s_cover_surf->w, (Uint16)s_cover_surf->h
            };
            SDL_BlitSurface(s_cover_surf, NULL, prSDLScreen, &dst_r);
        } else {
            float cx = SWITCH_PREVIEW_X + SWITCH_PREVIEW_W * 0.5f;
            float cy = SWITCH_PREVIEW_Y + SWITCH_PREVIEW_H * 0.5f;
            switch_draw_boing_ball_icon(cx, cy - 26.0f, 38.0f, 0.0f);
            if (has_file) {
                switch_draw_text_centered(cx, cy + 32.0f, SWITCH_COLOR_CYAN_BRIGHT, 0.90f, s_entries[selected_idx].name);
                switch_draw_text_centered(cx, cy + 58.0f, SWITCH_COLOR_TEXT_DIM, 0.78f, "NO COVER ART FOUND");
            } else {
                switch_draw_text_centered(cx, cy + 32.0f, SWITCH_COLOR_TEXT_FOLDER, 0.90f,
                    s_dir_picker_mode ? "SELECT ROM FOLDER" : "FOLDER BROWSER");
                switch_draw_text_centered(cx, cy + 58.0f, SWITCH_COLOR_TEXT_DIM, 0.78f, s_current_dir);
            }
        }

        if (selected_idx >= 0 && selected_idx < s_num_entries) {
            FileEntry *sel = &s_entries[selected_idx];
            switch_draw_vision_info_line(SWITCH_INFO_Y + 8.0f, sel->is_dir ? "Folder:" : "Title:",
                strcmp(sel->name, "..") == 0 ? "Parent Directory" : sel->name, SWITCH_COLOR_TEXT_WHITE);
            switch_draw_vision_info_line(SWITCH_INFO_Y + 32.0f, "Path:", s_current_dir, SWITCH_COLOR_TEXT_FOLDER);
            if (sel->is_dir) {
                switch_draw_vision_info_line(SWITCH_INFO_Y + 56.0f, "Format:", "Directory", SWITCH_COLOR_TEXT_MUTED);
                switch_draw_vision_info_line(SWITCH_INFO_Y + 80.0f, "Keys:", "L/R: A-Z  |  ZL/ZR: Page Up/Down", SWITCH_COLOR_TEXT_MUTED);
            } else {
                char size_str[64];
                if (sel->size >= 1048576ULL)
                    snprintf(size_str, sizeof(size_str), "%.1f MB (%llu bytes)", (double)sel->size / 1048576.0, (unsigned long long)sel->size);
                else
                    snprintf(size_str, sizeof(size_str), "%llu KB (%llu bytes)", (unsigned long long)(sel->size / 1024ULL), (unsigned long long)sel->size);
                switch_draw_vision_info_line(SWITCH_INFO_Y + 56.0f, "Format:", get_file_type_desc(sel->name), SWITCH_COLOR_CYAN_BRIGHT);
                switch_draw_vision_info_line(SWITCH_INFO_Y + 80.0f, "Size:", size_str, SWITCH_COLOR_TEXT_WHITE);
            }
        }

        if (s_dir_picker_mode) {
            switch_draw_info_hints_3(SWITCH_GLYPH_A, "Open Dir", SWITCH_GLYPH_Y, "Use Folder", SWITCH_GLYPH_B, "Cancel");
        } else if (disk_drive_idx <= 8) {
            switch_draw_info_hints_3(SWITCH_GLYPH_A, "Insert", SWITCH_GLYPH_X, "Eject", SWITCH_GLYPH_B, "Back");
        } else {
            switch_draw_info_hints_3(SWITCH_GLYPH_A, "Select", SWITCH_GLYPH_R, "Next A-Z", SWITCH_GLYPH_B, "Cancel");
        }

        SDL_Flip(prSDLScreen);
        SDL_Delay(16);
    }
}

#endif
