#ifdef __PSP2__

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <ctype.h>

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
#include "cfgfile.h"
#include "cdrom.h"
#include "whdload_manager.h"
#include "hdf_manager.h"
#include "library_manager.h"
#include "midi_synth.h"
#include "cover_downloader.h"
#include "ftp_server.h"
#include "vita_updater.h"
#include <SDL_image.h>
#include <psp2/io/stat.h>
#include <psp2/io/dirent.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/rtc.h>

#include "uae_gui_vita.h"

extern SDL_Surface *prSDLScreen;

extern char uae4all_image_file0[256];
extern char uae4all_image_file1[256];
extern char uae4all_image_file2[256];
extern char uae4all_image_file3[256];
extern char uae4all_hard_file0[256];
extern char uae4all_hard_file1[256];
extern char uae4all_hard_file2[256];
extern char uae4all_hard_file3[256];
extern char uae4all_hard_dir[256];
extern int uae4all_hard_file_ro[4];
extern int mainMenu_bootHD;
extern char currentDir[300];
extern char launchDir[300];
extern int mainMenu_drives;
extern int mainMenu_floppyspeed;
extern int mainMenu_CPU_model;
extern int mainMenu_chipset;
extern int mainMenu_chipMemory;
extern int mainMenu_slowMemory;
extern int mainMenu_fastMemory;
extern int kickstart;
extern int bReloadKickstart;
extern int uae4all_init_rom(const char *romfile);
extern void uae4all_rom_reinit(void);
extern const char *kickstarts_rom_names[];
extern const char *extended_rom_names[];
extern char romfile[256];
extern char extfile[256];
extern int mainMenu_shader;
extern int mainMenu_ntsc;
extern int mainMenu_showStatus;
extern int mainMenu_leftStickMouse;
extern int mainMenu_touchControls;
extern int mainMenu_autofire;
extern int mainMenu_autofireRate;
extern bool switch_autofire;
extern int mainMenu_pinballMode;
extern int moveY;
extern int mainMenu_soundStereo;
extern int mainMenu_soundStereoSep;
extern int mainMenu_diskSoundVolume;
extern void disk_sound_set_volume(int percent);
extern unsigned int sound_rate;
extern int saveMenu_n_savestate;
extern char *savestate_filename;
extern char *screenshot_filename;
extern int savestate_state;
extern int presetModeId;
extern int mainMenu_frameskip;
extern int mainMenu_floppyWriteProtect[4];
extern int mainMenu_cycleExact;
extern int mainMenu_joyPort;
extern int mainMenu_mouseEmulation;
extern int mainMenu_deadZone;
extern int mainMenu_scanlines;
extern int mainMenu_autosave;
extern int mainMenu_libraryAutoScan;
extern int mainMenu_cd32Remap;
extern int mainMenu_cd32Map[7];
extern char mainMenu_whdload_args[256];
extern void disk_set_write_protect(int num, int enabled);
extern int disk_get_write_protect(int num);
extern int mainMenu_cutLeft;
extern int mainMenu_cutRight;
extern int mainMenu_screenOffsetY;
extern int mainMenu_screenOffsetX;
extern int mainMenu_autoCrop;
extern int mainMenu_displayAuto;
extern int visibleAreaWidth;
extern int mainMenu_displayHires;
extern int mainMenu_case;
extern int emulating;
extern int kickstart_warning;
extern volatile int vita_screenshot_request;
extern int mainMenu_sound;
extern int mainMenu_CPU_speed;
extern int mainMenu_spriteCollisions;
extern int mainMenu_customControls;
extern int mainMenu_custom_currentlyEditingControllerNr;
extern int mainMenu_custom_controlSet;
extern int mainMenu_custom_up[MAX_NUM_CONTROLLERS];
extern int mainMenu_custom_down[MAX_NUM_CONTROLLERS];
extern int mainMenu_custom_left[MAX_NUM_CONTROLLERS];
extern int mainMenu_custom_right[MAX_NUM_CONTROLLERS];
extern int mainMenu_custom_stickup[MAX_NUM_CONTROLLERS];
extern int mainMenu_custom_stickdown[MAX_NUM_CONTROLLERS];
extern int mainMenu_custom_stickleft[MAX_NUM_CONTROLLERS];
extern int mainMenu_custom_stickright[MAX_NUM_CONTROLLERS];
extern int mainMenu_custom_A[MAX_NUM_CONTROLLERS];
extern int mainMenu_custom_B[MAX_NUM_CONTROLLERS];
extern int mainMenu_custom_X[MAX_NUM_CONTROLLERS];
extern int mainMenu_custom_Y[MAX_NUM_CONTROLLERS];
extern int mainMenu_custom_L[MAX_NUM_CONTROLLERS];
extern int mainMenu_custom_R[MAX_NUM_CONTROLLERS];
extern int mainMenu_mouseMultiplier;
extern int mainMenu_vkbdLanguage;
extern int mainMenu_vkbdStyle;
extern int mainMenu_vkbdTransparency;
extern int mainMenu_vkbdPosition;
extern char config_load_filename[300];
extern char save_import_filename[300];
extern int saveconfig(int general);
extern const char *config_save_as_name;
extern void loadconfig(int general);
extern void SetDefaultMenuSettings(int general);
extern void remap_custom_controls(void);
extern void mapback_custom_controls(void);
extern void check_all_prefs(void);
extern void update_display(void);
extern void getChanges(void);
extern "C" char *kbdvita_get(char *title, const char *initial_text, int maxLen, int multiline);
extern void stateFilenameToThumbFilename(char *src, char *dst);
extern void make_savestate_filenames(char *save, char *thumb);
extern int vkbd_init(void);
extern void vkbd_quit(void);

static int s_scroll_offset[VITA_SCREEN_COUNT] = { 0 };
static VitaMenuScreen s_hdf_parent_screen = VITA_SCREEN_SYSTEM_HUB;

static const char *get_filename_only(const char *path)
{
    if (!path || path[0] == '\0') return "Empty";
    const char *p = strrchr(path, '/');
    if (p) return p + 1;
    p = strrchr(path, '\\');
    if (p) return p + 1;
    return path;
}

static void copy_drive_path(char *destination, const char *source)
{
    if (!destination) return;
    if (!source) {
        destination[0] = '\0';
        return;
    }
    strncpy(destination, source, 255);
    destination[255] = '\0';
}

static bool vita_copy_file(const char *src_path, const char *dst_path)
{
    if (!src_path || !dst_path || src_path[0] == '\0' || dst_path[0] == '\0') return false;
    FILE *src = fopen(src_path, "rb");
    if (!src) return false;
    FILE *dst = fopen(dst_path, "wb");
    if (!dst) {
        fclose(src);
        return false;
    }
    char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), src)) > 0) {
        fwrite(buf, 1, n, dst);
    }
    fclose(src);
    fclose(dst);
    return true;
}

static void vita_ensure_app_dirs(void)
{
    sceIoMkdir("ux0:/data/amiganexus", 0777);
    sceIoMkdir("ux0:/data/amiganexus/conf", 0777);
    sceIoMkdir("ux0:/data/amiganexus/saves", 0777);
    sceIoMkdir("ux0:/data/amiganexus/covers", 0777);
    sceIoMkdir("ux0:/data/amiganexus/backups", 0777);
}

static const char *vita_conf_browse_dir(void)
{
    SceIoStat st;
    if (sceIoGetstat("ux0:/data/amiganexus/conf", &st) >= 0) {
        SceUID d = sceIoDopen("ux0:/data/amiganexus/conf");
        if (d >= 0) {
            SceIoDirent ent;
            memset(&ent, 0, sizeof(ent));
            while (sceIoDread(d, &ent) > 0) {
                if (ent.d_name[0] != '.') {
                    sceIoDclose(d);
                    return "ux0:/data/amiganexus/conf";
                }
                memset(&ent, 0, sizeof(ent));
            }
            sceIoDclose(d);
        }
    }
    if (sceIoGetstat("ux0:/data/uae4all/conf", &st) >= 0)
        return "ux0:/data/uae4all/conf";
    return "ux0:/data/amiganexus/conf";
}

static SDL_Surface *vita_prescale_surface(SDL_Surface *raw, float box_w, float box_h)
{
    if (!raw || !prSDLScreen || raw->w <= 0 || raw->h <= 0) return NULL;
    SDL_Surface *conv = SDL_DisplayFormat(raw);
    if (!conv) return NULL;

    float sw = (float)conv->w;
    float sh = (float)conv->h;
    float sx = box_w / sw;
    float sy = box_h / sh;
    float sc = (sx < sy) ? sx : sy;
    if (sc > 2.0f) sc = 2.0f;

    int dw = (int)(sw * sc);
    int dh = (int)(sh * sc);
    if (dw < 1) dw = 1;
    if (dh < 1) dh = 1;
    if (dw > (int)box_w) dw = (int)box_w;
    if (dh > (int)box_h) dh = (int)box_h;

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

static void vita_sync_list_scroll(VitaMenuScreen screen, int selected, int total)
{
    if (total <= VITA_LIST_ROWS) {
        s_scroll_offset[screen] = 0;
        return;
    }
    int scr = s_scroll_offset[screen];
    if (selected < scr) scr = selected;
    if (selected >= scr + VITA_LIST_ROWS) scr = selected - VITA_LIST_ROWS + 1;
    if (scr > total - VITA_LIST_ROWS) scr = total - VITA_LIST_ROWS;
    if (scr < 0) scr = 0;
    s_scroll_offset[screen] = scr;
}

static int vita_handle_list_touch(VitaInputState *input, int *selected, int scroll, int total, int *tapped_same)
{
    if (tapped_same) *tapped_same = 0;
    if (!input->touch_tap || total <= 0) return 0;

    float lx0 = VITA_LIST_X + VITA_LIST_PAD_X;
    float ly0 = VITA_LIST_Y + VITA_LIST_PAD_Y;
    float ly1 = ly0 + (float)VITA_LIST_ROWS * VITA_LIST_ROW_H;

    if (input->touch_x >= lx0 && input->touch_x <= lx0 + VITA_LIST_ITEM_W &&
        input->touch_y >= ly0 && input->touch_y < ly1) {
        int hit = scroll + (int)((input->touch_y - ly0) / VITA_LIST_ROW_H);
        if (hit >= 0 && hit < total) {
            if (hit == *selected) {
                if (tapped_same) *tapped_same = 1;
            } else {
                *selected = hit;
            }
            return 1;
        }
    }
    return 0;
}

static void vita_handle_list_nav(
    VitaMenuScreen screen,
    VitaInputState *input,
    int *selected_item,
    int total_items,
    int page_jump,
    int *activate_out,
    int *dir_out,
    int *back_out)
{
    if (activate_out) *activate_out = 0;
    if (dir_out) *dir_out = 0;
    if (back_out) *back_out = 0;

    if (total_items <= 0) {
        *selected_item = 0;
        s_scroll_offset[screen] = 0;
        if (input->pressed & SCE_CTRL_CIRCLE) {
            if (back_out) *back_out = 1;
        }
        return;
    }

    if (*selected_item < 0) *selected_item = 0;
    if (*selected_item >= total_items) *selected_item = total_items - 1;

    if (input->pressed & SCE_CTRL_UP) {
        (*selected_item)--;
        if (*selected_item < 0) *selected_item = total_items - 1;
    }
    if (input->pressed & SCE_CTRL_DOWN) {
        (*selected_item)++;
        if (*selected_item >= total_items) *selected_item = 0;
    }
    if (input->pressed & SCE_CTRL_LTRIGGER) {
        *selected_item -= page_jump;
        if (*selected_item < 0) *selected_item = 0;
    }
    if (input->pressed & SCE_CTRL_RTRIGGER) {
        *selected_item += page_jump;
        if (*selected_item >= total_items) *selected_item = total_items - 1;
    }

    int tapped_same = 0;
    vita_handle_list_touch(input, selected_item, s_scroll_offset[screen], total_items, &tapped_same);
    vita_sync_list_scroll(screen, *selected_item, total_items);

    if (input->pressed & SCE_CTRL_LEFT) {
        if (dir_out) *dir_out = -1;
    }
    if (input->pressed & SCE_CTRL_RIGHT) {
        if (dir_out) *dir_out = 1;
    }
    if ((input->pressed & SCE_CTRL_CROSS) || tapped_same) {
        if (activate_out) *activate_out = 1;
    }
    if (input->pressed & SCE_CTRL_CIRCLE) {
        if (back_out) *back_out = 1;
    }
}

static void vita_draw_preview_panel_box(const char *title_badge)
{
    vita_draw_rounded_rect(
        VITA_PREVIEW_X + 4.0f, VITA_PREVIEW_Y + 4.0f,
        VITA_PREVIEW_W - 8.0f, VITA_PREVIEW_H - 8.0f,
        0.0f, RGBA8(4, 10, 20, 255));
    if (title_badge && title_badge[0] != '\0') {
        vita_draw_badge(VITA_PREVIEW_X + 12.0f, VITA_PREVIEW_Y + 12.0f,
                        title_badge, VITA_COLOR_CYAN_DIM, VITA_COLOR_CYAN_BRIGHT);
    }
}

static void vita_draw_info_hints_3(VitaButtonGlyph g1, const char *l1,
                                   VitaButtonGlyph g2, const char *l2,
                                   VitaButtonGlyph g3, const char *l3)
{
    float hx = VITA_INFO_X + 6.0f;
    float hy = 492.0f;
    if (l1) {
        vita_draw_hint_item(hx, hy, g1, l1);
        hx = vita_hint_item_end_x(hx, g1, l1) + 14.0f;
    }
    if (l2) {
        vita_draw_hint_item(hx, hy, g2, l2);
        hx = vita_hint_item_end_x(hx, g2, l2) + 14.0f;
    }
    if (l3) {
        vita_draw_hint_item(hx, hy, g3, l3);
    }
}

static const char *vita_kickstart_aliases[KICKSTART_ROM_COUNT][16] = {
    { "kick12.rom", "kick33180.A500", "amiga-os-120.rom", "kick1.2.rom", NULL },
    { "kick13.rom", "kick34005.A500", "amiga-os-130.rom", "kick1.3.rom", NULL },
    { "kick20.rom", "kick37175.A500", "amiga-os-204.rom", "kick204.rom", "kick2.04.rom", NULL },
    { "kick31.rom", "kick40068.A1200", "amiga-os-310-a1200.rom", "kick3.1.rom", NULL },
    { "kickcustom.rom", "custom.rom", "kick32.rom", "kick322.rom", "kick47102.A1200", "kick47102.A500", "kick3.2.rom", "kick3.2.2.rom", "diagrom.rom", NULL },
    { "aros-amiga-m68k-rom.bin", "aros.rom", NULL },
    { "kick40060.CD32", "kick40060.cd32", "kick40060.CD32.rom", "kick40060.rom", "amiga-os-310-cd32.rom", "kick31cd32.rom", "cd32.rom", "Kickstart-v3.1-rev40.60-1993-Commodore-CD32.rom", "Kickstart v3.1 rev 40.60 (1993)(Commodore)(CD32).rom", "CD32 ROM r40.60 (1993)(Commodore)(CD32).rom", "CD32-ROM-r40.60-1993-Commodore-CD32.rom", NULL },
    { "kick31034.A1000", "amiga-os-110-ntsc.rom", NULL },
    { "kick32034.A1000", "amiga-os-110-pal.rom", NULL },
    { "kick33180.A500", "amiga-os-120.rom", "kick12.rom", "kick1.2.rom", NULL },
    { "kick37175.A500", "amiga-os-204.rom", "kick20.rom", "kick204.rom", NULL },
    { "kick37350.A600", "amiga-os-205-a600.rom", "kick205.rom", "kick2.05.rom", "kick600.rom", "kick20.rom", NULL },
    { "kick40063.A600", "amiga-os-310-a600.rom", "kick31.rom", "kick40068.A1200", NULL },
    { "kick39106.A1200", "amiga-os-300-a1200.rom", "kick30.rom", "kick3.0.rom", NULL },
    { "kick40068.A1200", "amiga-os-310-a1200.rom", "kick31.rom", "kick3.1.rom", NULL },
    { "kick39106.A4000", "amiga-os-300-a4000.rom", "kick30.rom", NULL },
    { "kick40068.A4000", "amiga-os-310-a4000.rom", "kick31.rom", NULL },
    { "kick13.rom", "amiga-os-130.rom", "kick34005.A500", "kick1.3.rom", NULL }
};

static const char *vita_extended_rom_aliases[KICKSTART_ROM_COUNT][16] = {
    { NULL },
    { NULL },
    { NULL },
    { NULL },
    { NULL },
    { "aros-amiga-m68k-ext.bin", "aros-ext.bin", NULL },
    { "kick40060.CD32.ext", "kick40060.cd32.ext", "kick40060.CD32.ext.rom", "kick40060.ext", "amiga-os-310-cd32-ext.rom", "cd32.ext", "cd32_ext.rom", "cd32ext.rom", "kick31cd32.ext", "CD32 Extended-ROM r40.60 (1993)(Commodore)(CD32).rom", "CD32 Extended-ROM rev 40.60 (1993)(Commodore)(CD32).rom", "CD32-Extended-ROM-r40.60-1993-Commodore-CD32.rom", "CD32 Extended-ROM r40.60 (1993)(Commodore)(CD32)[!].rom", NULL },
    { NULL },
    { NULL },
    { NULL },
    { NULL },
    { NULL },
    { NULL },
    { NULL },
    { NULL },
    { NULL },
    { NULL },
    { "kick34005.CDTV", "amiga-os-130-cdtv-ext.rom", "amiga-os-130-cdtv.rom", "cdtv.rom", NULL }
};

static int vita_find_rom_in_dir(const char *dir, const char * const *aliases, const char *fallback_name, char *out, size_t out_size)
{
    if (!dir || dir[0] == '\0')
        return 0;

    if (fallback_name && fallback_name[0] != '\0') {
        char direct[300];
        snprintf(direct, sizeof(direct), "%s/%s", dir, fallback_name);
        FILE *f = fopen(direct, "rb");
        if (f) {
            fclose(f);
            if (out && out_size > 0) {
                strncpy(out, direct, out_size - 1);
                out[out_size - 1] = '\0';
            }
            return 1;
        }
    }

    SceUID dfd = sceIoDopen(dir);
    if (dfd < 0)
        return 0;

    SceIoDirent entry;
    memset(&entry, 0, sizeof(entry));
    while (sceIoDread(dfd, &entry) > 0) {
        if (entry.d_name[0] == '.') {
            memset(&entry, 0, sizeof(entry));
            continue;
        }
        int matched = 0;
        if (fallback_name && fallback_name[0] != '\0' && strcasecmp(entry.d_name, fallback_name) == 0)
            matched = 1;
        if (!matched && aliases) {
            for (int i = 0; aliases[i] != NULL; i++) {
                if (strcasecmp(entry.d_name, aliases[i]) == 0) {
                    matched = 1;
                    break;
                }
            }
        }
        if (matched) {
            char cand[300];
            snprintf(cand, sizeof(cand), "%s/%s", dir, entry.d_name);
            FILE *f = fopen(cand, "rb");
            if (f) {
                fclose(f);
                if (out && out_size > 0) {
                    strncpy(out, cand, out_size - 1);
                    out[out_size - 1] = '\0';
                }
                sceIoDclose(dfd);
                return 1;
            }
        }
        memset(&entry, 0, sizeof(entry));
    }
    sceIoDclose(dfd);
    return 0;
}

static int vita_find_rom_anywhere(const char * const *aliases, const char *fallback_name, char *out, size_t out_size)
{
    static const char *subdirs[] = { "kickstarts", "kick", "kickstart", "bios", "roms", "" };
    const char *roots[6];
    int root_count = 0;

    if (launchDir[0] != '\0')
        roots[root_count++] = launchDir;
    if (launchDir[0] == '\0' || strcasecmp(launchDir, "ux0:/data/amiganexus") != 0)
        roots[root_count++] = "ux0:/data/amiganexus";
    if (launchDir[0] == '\0' || strcasecmp(launchDir, "ux0:/data/uae4all") != 0)
        roots[root_count++] = "ux0:/data/uae4all";
    roots[root_count++] = "uma0:/data/amiganexus";
    roots[root_count++] = "uma0:/data/uae4all";

    for (int r = 0; r < root_count; r++) {
        SceIoStat rstat;
        if (sceIoGetstat(roots[r], &rstat) < 0 || !SCE_S_ISDIR(rstat.st_mode))
            continue;
        for (int s = 0; s < 6; s++) {
            char dir[300];
            if (subdirs[s][0] != '\0')
                snprintf(dir, sizeof(dir), "%s/%s", roots[r], subdirs[s]);
            else
                snprintf(dir, sizeof(dir), "%s", roots[r]);
            SceIoStat dstat;
            if (sceIoGetstat(dir, &dstat) < 0 || !SCE_S_ISDIR(dstat.st_mode))
                continue;
            if (vita_find_rom_in_dir(dir, aliases, fallback_name, out, out_size))
                return 1;
        }
        SceUID dfd = sceIoDopen(roots[r]);
        if (dfd >= 0) {
            SceIoDirent entry;
            memset(&entry, 0, sizeof(entry));
            while (sceIoDread(dfd, &entry) > 0) {
                if (entry.d_name[0] == '.') {
                    memset(&entry, 0, sizeof(entry));
                    continue;
                }
                int match_sub = 0;
                for (int s = 0; s < 5; s++) {
                    if (strcasecmp(entry.d_name, subdirs[s]) == 0 && strcmp(entry.d_name, subdirs[s]) != 0) {
                        match_sub = 1;
                        break;
                    }
                }
                if (match_sub) {
                    char dir[300];
                    snprintf(dir, sizeof(dir), "%s/%s", roots[r], entry.d_name);
                    if (vita_find_rom_in_dir(dir, aliases, fallback_name, out, out_size)) {
                        sceIoDclose(dfd);
                        return 1;
                    }
                }
                memset(&entry, 0, sizeof(entry));
            }
            sceIoDclose(dfd);
        }
    }
    return 0;
}

static int vita_probe_kickstart_files(int index, char *rom_out, size_t rom_size, char *ext_out, size_t ext_size, int *has_cd32_ext)
{
    int found = 0;
    int ext_found = 0;
    if (rom_out && rom_size > 0) rom_out[0] = '\0';
    if (ext_out && ext_size > 0) ext_out[0] = '\0';
    if (has_cd32_ext) *has_cd32_ext = 0;

    if (index < 0 || index >= KICKSTART_ROM_COUNT)
        return 0;

    if (index == 4 && custom_kickrom[0] != '\0') {
        FILE *cf = fopen(custom_kickrom, "rb");
        if (cf) {
            fclose(cf);
            if (rom_out && rom_size > 0) {
                strncpy(rom_out, custom_kickrom, rom_size - 1);
                rom_out[rom_size - 1] = '\0';
            }
            found = 1;
        }
    }

    if (!found)
        found = vita_find_rom_anywhere(vita_kickstart_aliases[index], kickstarts_rom_names[index], rom_out, rom_size);
    if (!found && rom_out && rom_size > 0) {
        snprintf(rom_out, rom_size, "%s/kickstarts/%s",
                 launchDir[0] ? launchDir : "ux0:/data/amiganexus", kickstarts_rom_names[index]);
    }

    if (extended_rom_names[index][0] != '\0') {
        ext_found = vita_find_rom_anywhere(vita_extended_rom_aliases[index], extended_rom_names[index], ext_out, ext_size);
        if (!ext_found && ext_out && ext_size > 0) {
            snprintf(ext_out, ext_size, "%s/kickstarts/%s",
                     launchDir[0] ? launchDir : "ux0:/data/amiganexus", extended_rom_names[index]);
        }
    }

    if (index == 6 && found) {
        int cd32_ext_ok = ext_found;
        if (!cd32_ext_ok && rom_out && rom_out[0] != '\0') {
            FILE *fr = fopen(rom_out, "rb");
            if (fr) {
                fseek(fr, 0, SEEK_END);
                long rsz = ftell(fr);
                fclose(fr);
                if (rsz >= 1000000L)
                    cd32_ext_ok = 1;
            }
        }
        if (has_cd32_ext) *has_cd32_ext = cd32_ext_ok;
    }

    return found;
}

static int vita_load_kickstart(const char *path)
{
    if (uae4all_init_rom(path) == -1) {
        kickstart_warning = 1;
        write_log("[VITA] Kickstart load failed: %s\n", path ? path : "");
        vita_show_kickstart_missing_box("The selected Kickstart ROM could not be opened.", path ? path : "ROM unreadable", -1);
        return 0;
    }
    kickstart_warning = 0;
    write_log("[VITA] Kickstart loaded: %s\n", path ? path : "");
    return 1;
}

static int s_ks_avail_cache[KICKSTART_ROM_COUNT] = {
    -1, -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1, -1
};
static int s_ks_ready_cached = -1;
static int s_ks_ready_last_ks = -1;
static char s_ks_ready_last_rom[256] = "";

void vita_invalidate_kickstart_cache(void)
{
    for (int i = 0; i < KICKSTART_ROM_COUNT; i++)
        s_ks_avail_cache[i] = -1;
    s_ks_ready_cached = -1;
}

int vita_set_kickstart(int index, int load_rom)
{
    if (index < 0 || index >= KICKSTART_ROM_COUNT)
        return 0;

    vita_invalidate_kickstart_cache();

    int cd32_ext_ok = 0;
    int found = vita_probe_kickstart_files(index, romfile, sizeof(romfile), extfile, sizeof(extfile), &cd32_ext_ok);

    if (!found) {
        kickstart_warning = 1;
        write_log("[VITA] Kickstart unavailable: %s\n", romfile);
        return 0;
    }

    if (index == 6 && !cd32_ext_ok) {
        kickstart_warning = 1;
        write_log("[VITA] CD32 Extended ROM missing (extfile=%s, romfile=%s)\n", extfile, romfile);
        return 0;
    }

    int ok = 1;
    if (load_rom)
        ok = vita_load_kickstart(romfile);
    else {
        uae4all_rom_reinit();
        kickstart_warning = 0;
    }
    s_ks_avail_cache[index] = ok ? 1 : 0;
    return ok;
}

int vita_kickstart_available(int index)
{
    if (index < 0 || index >= KICKSTART_ROM_COUNT)
        return 0;
    if (index != 4 && s_ks_avail_cache[index] >= 0)
        return s_ks_avail_cache[index];

    char rom_tmp[256];
    char ext_tmp[256];
    int cd32_ext_ok = 0;
    int ok = 1;
    if (!vita_probe_kickstart_files(index, rom_tmp, sizeof(rom_tmp), ext_tmp, sizeof(ext_tmp), &cd32_ext_ok))
        ok = 0;
    else if (index == 6 && !cd32_ext_ok)
        ok = 0;

    s_ks_avail_cache[index] = ok;
    return ok;
}

int vita_kickstart_ready(void)
{
    if (s_ks_ready_cached >= 0 &&
        s_ks_ready_last_ks == kickstart &&
        strcmp(s_ks_ready_last_rom, romfile) == 0) {
        return s_ks_ready_cached;
    }

    int ok = 0;
    if (kickstart == 6) {
        ok = vita_kickstart_available(6);
    } else if (romfile[0] != '\0') {
        FILE *file = fopen(romfile, "rb");
        if (file) {
            fclose(file);
            ok = 1;
        }
    }
    if (!ok && kickstart != 6)
        ok = vita_kickstart_available(kickstart);

    s_ks_ready_last_ks = kickstart;
    strncpy(s_ks_ready_last_rom, romfile, sizeof(s_ks_ready_last_rom) - 1);
    s_ks_ready_last_rom[sizeof(s_ks_ready_last_rom) - 1] = '\0';
    s_ks_ready_cached = ok;
    return ok;
}

static int vita_preset_kickstart(int media_type)
{
    switch (media_type) {
    case 0:
        if (vita_kickstart_available(1))  return 1;
        if (vita_kickstart_available(17)) return 17;
        if (vita_kickstart_available(0))  return 0;
        if (vita_kickstart_available(9))  return 9;
        if (vita_kickstart_available(2))  return 2;
        if (vita_kickstart_available(10)) return 10;
        if (vita_kickstart_available(11)) return 11;
        if (vita_kickstart_available(12)) return 12;
        if (vita_kickstart_available(3))  return 3;
        if (vita_kickstart_available(14)) return 14;
        if (vita_kickstart_available(13)) return 13;
        if (vita_kickstart_available(15)) return 15;
        if (vita_kickstart_available(16)) return 16;
        for (int i = 0; i < KICKSTART_ROM_COUNT; i++) {
            if (vita_kickstart_available(i)) return i;
        }
        return 1;
    case 1:
    case 2:
        if (vita_kickstart_available(3))  return 3;
        if (vita_kickstart_available(14)) return 14;
        if (vita_kickstart_available(12)) return 12;
        if (vita_kickstart_available(16)) return 16;
        if (vita_kickstart_available(13)) return 13;
        if (vita_kickstart_available(15)) return 15;
        if (vita_kickstart_available(2))  return 2;
        if (vita_kickstart_available(1))  return 1;
        for (int i = 0; i < KICKSTART_ROM_COUNT; i++) {
            if (vita_kickstart_available(i)) return i;
        }
        return 3;
    case 3:
        return 6;
    default:
        return -1;
    }
}

int vita_apply_media_preset(int media_type)
{
    int target_ks = vita_preset_kickstart(media_type);
    if (target_ks < 0)
        return 0;

    ApplyAutomaticGamePreset(media_type);
    kickstart = target_ks;
    if (kickstart == 3 || kickstart == 13 || kickstart == 14 || kickstart == 15 || kickstart == 16) {
        mainMenu_CPU_model = 1;
        mainMenu_chipset = 2 | 0x100;
        UpdateCPUModelSettings();
        UpdateChipsetSettings();
    }
    if (!vita_set_kickstart(kickstart, 0))
        return 0;
    return 1;
}

static int vita_try_load_media_config(int media_type)
{
    if (!has_media_config(media_type))
        return 0;

    char cd_backup[256] = "";
    if (media_type == 3 && current_cd_image[0] != '\0') {
        strncpy(cd_backup, current_cd_image, sizeof(cd_backup) - 1);
        cd_backup[sizeof(cd_backup) - 1] = '\0';
    }

    if (media_type == 0) loadconfig(0);
    else if (media_type == 1) loadconfig(2);
    else if (media_type == 2) loadconfig(4);
    else if (media_type == 3) {
        loadconfig(6);
        if (cd_backup[0] != '\0' && (!cdrom_is_inserted || strcasecmp(current_cd_image, cd_backup) != 0))
            cdrom_open_image(cd_backup);
    }
    return 1;
}

static int vita_has_inserted_floppy(void)
{
    return uae4all_image_file0[0] != '\0' ||
           uae4all_image_file1[0] != '\0' ||
           uae4all_image_file2[0] != '\0' ||
           uae4all_image_file3[0] != '\0';
}

static int vita_has_mounted_hdf(void)
{
    return uae4all_hard_file0[0] != '\0' ||
           uae4all_hard_file1[0] != '\0' ||
           uae4all_hard_file2[0] != '\0' ||
           uae4all_hard_file3[0] != '\0';
}

static int vita_has_bootable_hdf(void)
{
    const char *hdfs[4] = {
        uae4all_hard_file0, uae4all_hard_file1,
        uae4all_hard_file2, uae4all_hard_file3
    };
    for (int i = 0; i < 4; i++) {
        if (hdfs[i][0] != '\0' && hdf_is_bootable(hdfs[i]))
            return 1;
    }
    return 0;
}

static int vita_has_inserted_cd(void)
{
    return current_cd_image[0] != '\0' || cdrom_is_inserted != 0;
}

static void vita_eject_all_floppies(void)
{
    uae4all_image_file0[0] = '\0';
    uae4all_image_file1[0] = '\0';
    uae4all_image_file2[0] = '\0';
    uae4all_image_file3[0] = '\0';
    gui_update();
}

static void vita_eject_all_hdf(void)
{
    uae4all_hard_file0[0] = '\0';
    uae4all_hard_file1[0] = '\0';
    uae4all_hard_file2[0] = '\0';
    uae4all_hard_file3[0] = '\0';
    uae4all_hard_file_ro[0] = 0;
    uae4all_hard_file_ro[1] = 0;
    uae4all_hard_file_ro[2] = 0;
    uae4all_hard_file_ro[3] = 0;
    uae4all_hard_dir[0] = '\0';
    mainMenu_whdload_game[0] = '\0';
    reset_hdConf();
    gui_update();
}

int vita_prepare_floppy_media(int fresh_start)
{
    (void)fresh_start;
    if (mainMenu_drives < 1)
        mainMenu_drives = DEFAULT_DRIVES;

    vita_eject_all_hdf();
    cdrom_close_image();
    cdrom_audio_stop();
    uae4all_hard_dir[0] = '\0';
    mainMenu_whdload_game[0] = '\0';
    mainMenu_bootHD = 0;
    reset_hdConf();

    if (!vita_is_config_preserved())
        vita_apply_media_preset(0);
    return 1;
}

int vita_confirm_eject_for_hard_disk_launch(void)
{
    int has_floppy = vita_has_inserted_floppy();
    int has_cd = vita_has_inserted_cd();
    int eject_floppy = has_floppy;

    if (has_floppy && uae4all_hard_dir[0] == '\0' && mainMenu_whdload_game[0] == '\0')
        eject_floppy = vita_has_bootable_hdf();

    if (!eject_floppy && !has_cd)
        return 1;
    const char *message;
    if (eject_floppy && has_cd)
        message = "A floppy disk and a CD image are inserted. Eject them before launching this hard-disk game?";
    else if (has_cd)
        message = "A CD image is inserted. Eject it before launching this hard-disk game?";
    else
        message = "A floppy disk is inserted. Eject it before launching this hard-disk game?";
    int choice = vita_show_choice4_box("Media Detected",
            message,
            "Eject and Launch (X)", "Keep and Launch ([])", "Keep (/\\)", "Cancel Launch (O)");
    if (choice == 0)
        return 0;
    if (choice == 1) {
        if (eject_floppy)
            vita_eject_all_floppies();
        if (has_cd) {
            cdrom_close_image();
            cdrom_audio_stop();
        }
        return 2;
    }
    if (choice == 2)
        return 1;
    return 3;
}

int vita_confirm_eject_for_floppy_launch(void)
{
    int has_hdf = vita_has_mounted_hdf() || uae4all_hard_dir[0] != '\0' || mainMenu_whdload_game[0] != '\0';
    int has_cd = vita_has_inserted_cd();
    if (!has_hdf && !has_cd)
        return 1;
    int choice = vita_show_choice3_box(
        "Media Detected",
        "Hard disk or CD media is currently mounted. Eject other media before booting floppy?",
        "Eject Others (X)", "Keep Mounted ([])", "Cancel (O)");
    if (choice == 0) return 0;
    if (choice == 1) {
        if (has_hdf) vita_eject_all_hdf();
        if (has_cd) {
            cdrom_close_image();
            cdrom_audio_stop();
        }
        mainMenu_bootHD = 0;
        reset_hdConf();
        return 2;
    }
    return 1;
}

static int vita_confirm_eject_for_whdload_launch(void)
{
    int has_floppy = vita_has_inserted_floppy();
    int has_hdf = vita_has_mounted_hdf();
    int has_cd = vita_has_inserted_cd();
    if (!has_floppy && !has_hdf && !has_cd)
        return 1;
    const char *message;
    if (has_cd && (has_floppy || has_hdf))
        message = "A CD image and disk media are mounted. Eject them before launching this WHDLoad game?";
    else if (has_cd)
        message = "A CD image is mounted. Eject it before launching this WHDLoad game?";
    else if (has_floppy && has_hdf)
        message = "A floppy disk and an HDF image are mounted. Eject them before launching this WHDLoad game?";
    else if (has_hdf)
        message = "An HDF image is mounted. Eject it before launching this WHDLoad game?";
    else
        message = "A floppy disk is inserted. Eject it before launching this WHDLoad game?";
    int choice = vita_show_choice4_box("Media Detected", message,
            "Eject and Launch (X)", "Keep and Launch ([])", "Keep (/\\)", "Cancel Launch (O)");
    if (choice == 0)
        return 0;
    if (choice == 1) {
        if (has_floppy)
            vita_eject_all_floppies();
        if (has_hdf)
            vita_eject_all_hdf();
        if (has_cd) {
            cdrom_close_image();
            cdrom_audio_stop();
        }
        return 2;
    }
    if (choice == 2)
        return 1;
    return 3;
}

#define WHDLOAD_MAX_FAVS 256
#define WHDLOAD_MAX_RECENT 16
#define WHDLOAD_FAVORITES_FILE "ux0:/data/amiganexus/favorites.txt"
#define WHDLOAD_FAVORITES_ALT  "ux0:/data/uae4all/favorites.txt"
#define WHDLOAD_RECENT_FILE    "ux0:/data/amiganexus/recent.txt"
#define WHDLOAD_RECENT_ALT     "ux0:/data/uae4all/recent.txt"

static char s_whd_favs[WHDLOAD_MAX_FAVS][128];
static int s_whd_fav_count = 0;
static char s_whd_recents[WHDLOAD_MAX_RECENT][128];
static int s_whd_recent_count = 0;
static bool s_whd_meta_loaded = false;

static int whdload_load_list_file(const char *path, char arr[][128], int max_items)
{
    int count = 0;
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char line[160];
    while (count < max_items && fgets(line, sizeof(line), f)) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
            line[--len] = '\0';
        }
        if (len > 0) {
            strncpy(arr[count], line, 127);
            arr[count][127] = '\0';
            count++;
        }
    }
    fclose(f);
    return count;
}

static void whdload_refresh_meta(int force)
{
    if (s_whd_meta_loaded && !force) return;
    s_whd_meta_loaded = true;

    s_whd_fav_count = whdload_load_list_file(WHDLOAD_FAVORITES_FILE, s_whd_favs, WHDLOAD_MAX_FAVS);
    if (s_whd_fav_count == 0) {
        s_whd_fav_count = whdload_load_list_file(WHDLOAD_FAVORITES_ALT, s_whd_favs, WHDLOAD_MAX_FAVS);
    }

    s_whd_recent_count = whdload_load_list_file(WHDLOAD_RECENT_FILE, s_whd_recents, WHDLOAD_MAX_RECENT);
    if (s_whd_recent_count == 0) {
        s_whd_recent_count = whdload_load_list_file(WHDLOAD_RECENT_ALT, s_whd_recents, WHDLOAD_MAX_RECENT);
    }
}

static int whdload_is_favorite(const char *game_name)
{
    whdload_refresh_meta(0);
    if (!game_name || !game_name[0]) return 0;
    for (int i = 0; i < s_whd_fav_count; i++) {
        if (strcasecmp(s_whd_favs[i], game_name) == 0)
            return 1;
    }
    return 0;
}

static int whdload_is_recent(const char *game_name)
{
    whdload_refresh_meta(0);
    if (!game_name || !game_name[0]) return 0;
    for (int i = 0; i < s_whd_recent_count; i++) {
        if (strcasecmp(s_whd_recents[i], game_name) == 0)
            return 1;
    }
    return 0;
}

static void whdload_save_favorites(void)
{
    vita_ensure_app_dirs();
    FILE *f = fopen(WHDLOAD_FAVORITES_FILE, "w");
    if (!f) return;
    for (int i = 0; i < s_whd_fav_count; i++) {
        fprintf(f, "%s\n", s_whd_favs[i]);
    }
    fclose(f);
}

static void whdload_toggle_favorite(const char *game_name)
{
    if (!game_name || !game_name[0]) return;
    whdload_refresh_meta(0);

    int found = -1;
    for (int i = 0; i < s_whd_fav_count; i++) {
        if (strcasecmp(s_whd_favs[i], game_name) == 0) {
            found = i;
            break;
        }
    }
    if (found >= 0) {
        for (int i = found; i < s_whd_fav_count - 1; i++) {
            strcpy(s_whd_favs[i], s_whd_favs[i + 1]);
        }
        s_whd_fav_count--;
    } else if (s_whd_fav_count < WHDLOAD_MAX_FAVS) {
        strncpy(s_whd_favs[s_whd_fav_count], game_name, 127);
        s_whd_favs[s_whd_fav_count][127] = '\0';
        s_whd_fav_count++;
    }
    whdload_save_favorites();
}

static void whdload_mark_recent(const char *game_name)
{
    if (!game_name || !game_name[0]) return;
    whdload_refresh_meta(0);

    int found = -1;
    for (int i = 0; i < s_whd_recent_count; i++) {
        if (strcasecmp(s_whd_recents[i], game_name) == 0) {
            found = i;
            break;
        }
    }
    if (found == 0) return;

    if (found > 0) {
        char tmp[128];
        strcpy(tmp, s_whd_recents[found]);
        for (int i = found; i > 0; i--) {
            strcpy(s_whd_recents[i], s_whd_recents[i - 1]);
        }
        strcpy(s_whd_recents[0], tmp);
    } else {
        int limit = (s_whd_recent_count < WHDLOAD_MAX_RECENT) ? s_whd_recent_count : (WHDLOAD_MAX_RECENT - 1);
        for (int i = limit; i > 0; i--) {
            strcpy(s_whd_recents[i], s_whd_recents[i - 1]);
        }
        strncpy(s_whd_recents[0], game_name, 127);
        s_whd_recents[0][127] = '\0';
        if (s_whd_recent_count < WHDLOAD_MAX_RECENT) s_whd_recent_count++;
    }

    vita_ensure_app_dirs();
    FILE *f = fopen(WHDLOAD_RECENT_FILE, "w");
    if (f) {
        for (int i = 0; i < s_whd_recent_count; i++) {
            fprintf(f, "%s\n", s_whd_recents[i]);
        }
        fclose(f);
    }
}

static SDL_Surface *s_cover_cache_surf = NULL;
static char s_cover_cache_game[128] = "";
static int s_cover_cache_w = 0;
static int s_cover_cache_h = 0;

static void whdload_cover_clear(void)
{
    if (s_cover_cache_surf) {
        SDL_FreeSurface(s_cover_cache_surf);
        s_cover_cache_surf = NULL;
    }
    s_cover_cache_game[0] = '\0';
    s_cover_cache_w = 0;
    s_cover_cache_h = 0;
}

void vita_invalidate_cover_cache(void)
{
    whdload_cover_clear();
}

static void whdload_cover_load(const char *game_name, int force_reload)
{
    if (!game_name || !game_name[0]) {
        whdload_cover_clear();
        return;
    }
    if (!force_reload && strcmp(s_cover_cache_game, game_name) == 0) {
        return;
    }
    whdload_cover_clear();
    strncpy(s_cover_cache_game, game_name, sizeof(s_cover_cache_game) - 1);

    char clean[128];
    int cidx = 0;
    for (int i = 0; game_name[i] != '\0' && cidx < 120; i++) {
        if (game_name[i] == '(' || game_name[i] == '[') break;
        clean[cidx++] = game_name[i];
    }
    while (cidx > 0 && clean[cidx - 1] == ' ') cidx--;
    clean[cidx] = '\0';

    char test_paths[10][320];
    snprintf(test_paths[0], 320, "ux0:/data/amiganexus/covers/%s.png", game_name);
    snprintf(test_paths[1], 320, "ux0:/data/amiganexus/covers/%s.jpg", game_name);
    snprintf(test_paths[2], 320, "ux0:/data/uae4all/covers/%s.png", game_name);
    snprintf(test_paths[3], 320, "ux0:/data/uae4all/covers/%s.jpg", game_name);
    snprintf(test_paths[4], 320, "ux0:/data/amiganexus/covers/%s.png", clean);
    snprintf(test_paths[5], 320, "ux0:/data/amiganexus/covers/%s.jpg", clean);
    snprintf(test_paths[6], 320, "ux0:/data/uae4all/covers/%s.png", clean);
    snprintf(test_paths[7], 320, "ux0:/data/uae4all/covers/%s.jpg", clean);
    snprintf(test_paths[8], 320, "ux0:/data/amiganexus/thumbs/%s.png", game_name);
    snprintf(test_paths[9], 320, "ux0:/data/uae4all/thumbs/%s.png", game_name);

    for (int i = 0; i < 10; i++) {
        if (i >= 4 && i <= 7 && clean[0] == '\0') continue;
        SceIoStat st;
        if (sceIoGetstat(test_paths[i], &st) >= 0 && st.st_size > 0) {
            SDL_Surface *raw = IMG_Load(test_paths[i]);
            if (raw) {
                s_cover_cache_surf = vita_prescale_surface(raw, VITA_PREVIEW_W - 14.0f, VITA_PREVIEW_H - 14.0f);
                SDL_FreeSurface(raw);
                if (s_cover_cache_surf) {
                    s_cover_cache_w = s_cover_cache_surf->w;
                    s_cover_cache_h = s_cover_cache_surf->h;
                    break;
                }
            }
        }
    }
}

static void whdload_blit_cached_cover(void)
{
    if (!s_cover_cache_surf || !prSDLScreen) return;
    int dx = (int)(VITA_PREVIEW_X + (VITA_PREVIEW_W - (float)s_cover_cache_w) * 0.5f);
    int dy = (int)(VITA_PREVIEW_Y + (VITA_PREVIEW_H - (float)s_cover_cache_h) * 0.5f);
    SDL_Rect dst_r = { (Sint16)dx, (Sint16)dy, (Uint16)s_cover_cache_w, (Uint16)s_cover_cache_h };
    SDL_BlitSurface(s_cover_cache_surf, NULL, prSDLScreen, &dst_r);
}

static void whdload_ensure_game_dir(const char *game)
{
    vita_ensure_app_dirs();
    char dir[256];
    snprintf(dir, sizeof(dir), "ux0:/data/amiganexus/saves/%s", game);
    sceIoMkdir(dir, 0777);
}

static int vita_whdload_launch_game(const char *game_name, int auto_run)
{
    if (!game_name || game_name[0] == '\0')
        return 0;

    vita_gui_show_launch_loading(game_name);

    if (!vita_whdload_prepare_launch(game_name))
        return 0;

    strncpy(mainMenu_whdload_game, game_name, sizeof(mainMenu_whdload_game) - 1);
    mainMenu_whdload_game[sizeof(mainMenu_whdload_game) - 1] = '\0';
    whdload_ensure_game_dir(game_name);
    whdload_mark_recent(game_name);

    cdrom_close_image();
    cdrom_audio_stop();

    const char *wroot = vita_whdload_game_root(game_name);
    strncpy(uae4all_hard_dir, wroot, 255);
    uae4all_hard_dir[255] = '\0';

    if (has_media_config(2)) {
        loadconfig(4);
        strncpy(uae4all_hard_dir, wroot, 255);
        uae4all_hard_dir[255] = '\0';
        mainMenu_bootHD = 1;
        reset_hdConf();
        vita_set_kickstart(kickstart, 0);
        bReloadKickstart = 1;
        vita_mark_config_preserved();
    } else {
        vita_apply_media_preset(2);
        mainMenu_bootHD = 1;
        reset_hdConf();
        vita_set_kickstart(kickstart, 0);
        bReloadKickstart = 1;
    }

    gui_update();

    if (auto_run) {
        mainMenu_case = MAIN_MENU_CASE_RUN;
        vita_gui_show_launch_loading(game_name);
    }

    return 1;
}

static const char *vita_get_active_game_path(void)
{
    if (mainMenu_whdload_game[0] != '\0') return mainMenu_whdload_game;
    if (current_cd_image[0] != '\0') return current_cd_image;
    if (uae4all_image_file0[0] != '\0') return uae4all_image_file0;
    if (uae4all_hard_file0[0] != '\0') return uae4all_hard_file0;
    if (uae4all_hard_dir[0] != '\0') return uae4all_hard_dir;
    return "";
}

static void vita_get_game_label(char *destination, size_t destination_size)
{
    if (!destination || destination_size == 0) return;
    if (mainMenu_whdload_game[0] != '\0') {
        strncpy(destination, mainMenu_whdload_game, destination_size - 1);
        destination[destination_size - 1] = '\0';
        return;
    }
    const char *path = vita_get_active_game_path();
    const char *name = get_filename_only(path);
    strncpy(destination, name, destination_size - 1);
    destination[destination_size - 1] = '\0';
    char *ext = strrchr(destination, '.');
    if (ext && ext != destination) *ext = '\0';
    if (destination[0] == '\0' || strcmp(destination, "Empty") == 0)
        strncpy(destination, "No game loaded", destination_size - 1);
    destination[destination_size - 1] = '\0';
}

static char s_active_remap_name[128] = "";
static char s_last_seen_game_path[256] = "";
static int s_remap_manual_override = 0;

typedef struct {
    int valid;
    char label[128];
    int custom_controls;
    int control_set;
    int joy_port;
    int cd32_remap;
    int cd32_map[7];
    int up[4], down[4], left[4], right[4];
    int sup[4], sdown[4], sleft[4], sright[4];
    int x[4], b[4], a[4], y[4], l[4], r[4];
} VitaRemapBackup;

static VitaRemapBackup s_remap_backup = { 0 };
static char s_remap_applied_game[128] = "";

static void vita_remap_sanitize_name(const char *raw, char *out, size_t out_size)
{
    if (!out || out_size == 0) return;
    out[0] = '\0';
    if (!raw) return;
    while (*raw == ' ' || *raw == '\t') raw++;
    size_t len = 0;
    for (size_t i = 0; raw[i] != '\0' && len < out_size - 1; i++) {
        char c = raw[i];
        if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' ||
            c == '"' || c == '<' || c == '>' || c == '|') {
            c = '_';
        }
        out[len++] = c;
    }
    out[len] = '\0';
    while (len > 0 && (out[len - 1] == ' ' || out[len - 1] == '\t' || out[len - 1] == '.'))
        out[--len] = '\0';
    if (len >= 4 && strcasecmp(out + len - 4, ".cfg") == 0) {
        len -= 4;
        out[len] = '\0';
        while (len > 0 && (out[len - 1] == ' ' || out[len - 1] == '\t' || out[len - 1] == '.'))
            out[--len] = '\0';
    }
    if (strncasecmp(out, "remap_", 6) == 0)
        memmove(out, out + 6, strlen(out + 6) + 1);
}

static void vita_remap_build_path_for_name(const char *raw_name, char *out, size_t out_size, int alt_uae4all)
{
    if (!out || out_size == 0) return;
    out[0] = '\0';
    char clean[128];
    vita_remap_sanitize_name(raw_name, clean, sizeof(clean));
    if (clean[0] == '\0') return;
    snprintf(out, out_size, "ux0:/data/%s/conf/remap_%s.cfg",
             alt_uae4all ? "uae4all" : "amiganexus", clean);
}

static void vita_remap_build_path(char *out, size_t out_size, int alt_uae4all)
{
    char label[128];
    vita_get_game_label(label, sizeof(label));
    if (label[0] == '\0' || strcmp(label, "No game loaded") == 0) {
        if (out && out_size > 0) out[0] = '\0';
        return;
    }
    vita_remap_build_path_for_name(label, out, out_size, alt_uae4all);
}

static void vita_remap_extract_display_name(const char *path, char *out, size_t out_size)
{
    if (!out || out_size == 0) return;
    out[0] = '\0';
    if (!path || path[0] == '\0') return;
    const char *slash1 = strrchr(path, '/');
    const char *slash2 = strrchr(path, '\\');
    const char *base = path;
    if (slash1 && slash1 + 1 > base) base = slash1 + 1;
    if (slash2 && slash2 + 1 > base) base = slash2 + 1;
    if (strncasecmp(base, "remap_", 6) == 0) base += 6;
    strncpy(out, base, out_size - 1);
    out[out_size - 1] = '\0';
    size_t len = strlen(out);
    if (len >= 4 && strcasecmp(out + len - 4, ".cfg") == 0)
        out[len - 4] = '\0';
    if (out[0] == '\0') {
        strncpy(out, "Default", out_size - 1);
        out[out_size - 1] = '\0';
    }
}

static int vita_remap_file_exists(const char *path)
{
    if (!path || path[0] == '\0') return 0;
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

static int vita_remap_resolve_existing(char *out, size_t out_size)
{
    vita_remap_build_path(out, out_size, 0);
    if (vita_remap_file_exists(out)) return 1;
    vita_remap_build_path(out, out_size, 1);
    if (vita_remap_file_exists(out)) return 1;
    out[0] = '\0';
    return 0;
}

static void vita_remap_sync_seen_game_path(void)
{
    const char *cur_path = vita_get_active_game_path();
    if (!cur_path) cur_path = "";
    strncpy(s_last_seen_game_path, cur_path, sizeof(s_last_seen_game_path) - 1);
    s_last_seen_game_path[sizeof(s_last_seen_game_path) - 1] = '\0';
}

static void vita_remap_capture_backup(void)
{
    s_remap_backup.custom_controls = mainMenu_customControls;
    s_remap_backup.control_set = mainMenu_custom_controlSet;
    s_remap_backup.joy_port = mainMenu_joyPort;
    s_remap_backup.cd32_remap = mainMenu_cd32Remap;
    for (int i = 0; i < 7; i++)
        s_remap_backup.cd32_map[i] = mainMenu_cd32Map[i];
    for (int c = 0; c < 4; c++) {
        s_remap_backup.up[c] = mainMenu_custom_up[c];
        s_remap_backup.down[c] = mainMenu_custom_down[c];
        s_remap_backup.left[c] = mainMenu_custom_left[c];
        s_remap_backup.right[c] = mainMenu_custom_right[c];
        s_remap_backup.sup[c] = mainMenu_custom_stickup[c];
        s_remap_backup.sdown[c] = mainMenu_custom_stickdown[c];
        s_remap_backup.sleft[c] = mainMenu_custom_stickleft[c];
        s_remap_backup.sright[c] = mainMenu_custom_stickright[c];
        s_remap_backup.x[c] = mainMenu_custom_X[c];
        s_remap_backup.b[c] = mainMenu_custom_B[c];
        s_remap_backup.a[c] = mainMenu_custom_A[c];
        s_remap_backup.y[c] = mainMenu_custom_Y[c];
        s_remap_backup.l[c] = mainMenu_custom_L[c];
        s_remap_backup.r[c] = mainMenu_custom_R[c];
    }
    s_remap_backup.valid = 1;
}

static void vita_remap_restore_backup(void)
{
    if (!s_remap_backup.valid) return;
    mainMenu_customControls = s_remap_backup.custom_controls;
    mainMenu_custom_controlSet = s_remap_backup.control_set;
    mainMenu_joyPort = s_remap_backup.joy_port;
    mainMenu_cd32Remap = s_remap_backup.cd32_remap;
    for (int i = 0; i < 7; i++)
        mainMenu_cd32Map[i] = s_remap_backup.cd32_map[i];
    for (int c = 0; c < 4; c++) {
        mainMenu_custom_up[c] = s_remap_backup.up[c];
        mainMenu_custom_down[c] = s_remap_backup.down[c];
        mainMenu_custom_left[c] = s_remap_backup.left[c];
        mainMenu_custom_right[c] = s_remap_backup.right[c];
        mainMenu_custom_stickup[c] = s_remap_backup.sup[c];
        mainMenu_custom_stickdown[c] = s_remap_backup.sdown[c];
        mainMenu_custom_stickleft[c] = s_remap_backup.sleft[c];
        mainMenu_custom_stickright[c] = s_remap_backup.sright[c];
        mainMenu_custom_X[c] = s_remap_backup.x[c];
        mainMenu_custom_B[c] = s_remap_backup.b[c];
        mainMenu_custom_A[c] = s_remap_backup.a[c];
        mainMenu_custom_Y[c] = s_remap_backup.y[c];
        mainMenu_custom_L[c] = s_remap_backup.l[c];
        mainMenu_custom_R[c] = s_remap_backup.r[c];
    }
    mapback_custom_controls();
    remap_custom_controls();
    s_remap_backup.valid = 0;
    s_remap_applied_game[0] = '\0';
    s_active_remap_name[0] = '\0';
    s_remap_manual_override = 0;
}

static int vita_remap_save_to_path(const char *path, const char *display_name, int is_manual)
{
    if (!path || path[0] == '\0') return 0;
    vita_ensure_app_dirs();
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    fprintf(f, "vita_remap=1\n");
    fprintf(f, "custom=%d set=%d joyport=%d\n", mainMenu_customControls, mainMenu_custom_controlSet, mainMenu_joyPort);
    for (int c = 0; c < 4; c++) {
        fprintf(f, "pad%d=%d %d %d %d %d %d %d %d %d %d %d %d %d %d\n", c,
            mainMenu_custom_up[c], mainMenu_custom_down[c], mainMenu_custom_left[c], mainMenu_custom_right[c],
            mainMenu_custom_stickup[c], mainMenu_custom_stickdown[c], mainMenu_custom_stickleft[c], mainMenu_custom_stickright[c],
            mainMenu_custom_X[c], mainMenu_custom_B[c], mainMenu_custom_A[c], mainMenu_custom_Y[c],
            mainMenu_custom_L[c], mainMenu_custom_R[c]);
    }
    fprintf(f, "cd32=%d %d %d %d %d %d %d %d\n",
            mainMenu_cd32Remap, mainMenu_cd32Map[0], mainMenu_cd32Map[1], mainMenu_cd32Map[2],
            mainMenu_cd32Map[3], mainMenu_cd32Map[4], mainMenu_cd32Map[5], mainMenu_cd32Map[6]);
    fclose(f);
    if (display_name && display_name[0] != '\0') {
        strncpy(s_active_remap_name, display_name, sizeof(s_active_remap_name) - 1);
        s_active_remap_name[sizeof(s_active_remap_name) - 1] = '\0';
    } else {
        vita_remap_extract_display_name(path, s_active_remap_name, sizeof(s_active_remap_name));
    }
    if (is_manual) {
        s_remap_manual_override = 1;
        vita_remap_sync_seen_game_path();
    }
    return 1;
}

static int vita_remap_load_from_path(const char *path, int is_manual)
{
    if (!path || path[0] == '\0') return 0;
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    char line[256];
    int saw_custom = 0;
    int saw_pads = 0;
    int saw_cd32 = 0;
    int tmp_custom = mainMenu_customControls;
    int tmp_set = mainMenu_custom_controlSet;
    int tmp_joy = mainMenu_joyPort;
    int tmp_cd32_remap = 0;
    int tmp_cd32_map[7] = { 1, 2, 0, 3, 5, 4, 7 };
    int tmp_pads[4][14];
    memset(tmp_pads, 0, sizeof(tmp_pads));

    if (!fgets(line, sizeof(line), f) || strncmp(line, "vita_remap=", 11) != 0) {
        fclose(f);
        return 0;
    }
    while (fgets(line, sizeof(line), f)) {
        if (sscanf(line, "custom=%d set=%d joyport=%d", &tmp_custom, &tmp_set, &tmp_joy) == 3) {
            saw_custom = 1;
        } else if (sscanf(line, "cd32=%d %d %d %d %d %d %d %d", &tmp_cd32_remap,
            &tmp_cd32_map[0], &tmp_cd32_map[1], &tmp_cd32_map[2], &tmp_cd32_map[3],
            &tmp_cd32_map[4], &tmp_cd32_map[5], &tmp_cd32_map[6]) == 8) {
            saw_cd32 = 1;
        } else {
            int tag = -1;
            int vals[14];
            if (sscanf(line, "pad%d=%d %d %d %d %d %d %d %d %d %d %d %d %d %d", &tag,
                &vals[0], &vals[1], &vals[2], &vals[3], &vals[4], &vals[5], &vals[6], &vals[7],
                &vals[8], &vals[9], &vals[10], &vals[11], &vals[12], &vals[13]) == 15 &&
                tag >= 0 && tag < 4) {
                for (int k = 0; k < 14; k++) tmp_pads[tag][k] = vals[k];
                saw_pads |= (1 << tag);
            }
        }
    }
    fclose(f);
    if (!saw_custom || saw_pads != 0x0F) return 0;

    mainMenu_customControls = tmp_custom;
    mainMenu_custom_controlSet = tmp_set;
    mainMenu_joyPort = tmp_joy;
    for (int c = 0; c < 4; c++) {
        mainMenu_custom_up[c] = tmp_pads[c][0];
        mainMenu_custom_down[c] = tmp_pads[c][1];
        mainMenu_custom_left[c] = tmp_pads[c][2];
        mainMenu_custom_right[c] = tmp_pads[c][3];
        mainMenu_custom_stickup[c] = tmp_pads[c][4];
        mainMenu_custom_stickdown[c] = tmp_pads[c][5];
        mainMenu_custom_stickleft[c] = tmp_pads[c][6];
        mainMenu_custom_stickright[c] = tmp_pads[c][7];
        mainMenu_custom_X[c] = tmp_pads[c][8];
        mainMenu_custom_B[c] = tmp_pads[c][9];
        mainMenu_custom_A[c] = tmp_pads[c][10];
        mainMenu_custom_Y[c] = tmp_pads[c][11];
        mainMenu_custom_L[c] = tmp_pads[c][12];
        mainMenu_custom_R[c] = tmp_pads[c][13];
    }
    if (saw_cd32) {
        mainMenu_cd32Remap = tmp_cd32_remap;
        for (int i = 0; i < 7; i++)
            mainMenu_cd32Map[i] = tmp_cd32_map[i];
    }
    mapback_custom_controls();
    remap_custom_controls();
    vita_remap_extract_display_name(path, s_active_remap_name, sizeof(s_active_remap_name));
    if (is_manual) {
        s_remap_manual_override = 1;
        vita_remap_sync_seen_game_path();
    }
    return 1;
}

static int vita_remap_save_as(void)
{
    char label[128];
    vita_get_game_label(label, sizeof(label));
    const char *initial = (strcmp(label, "No game loaded") == 0) ? "" : label;
    char *raw = kbdvita_get((char *)"Save Remap Profile As:", initial, 64, 0);
    if (!raw || raw[0] == '\0') return -1;
    char path[300];
    vita_remap_build_path_for_name(raw, path, sizeof(path), 0);
    if (path[0] == '\0') return 0;
    char clean[128];
    vita_remap_sanitize_name(raw, clean, sizeof(clean));
    return vita_remap_save_to_path(path, clean, 1);
}

int vita_remap_browse_and_load(void)
{
    vita_ensure_app_dirs();
    char sel_path[512];
    sel_path[0] = '\0';
    int res = vita_gui_run_browser(sel_path, vita_conf_browse_dir(), 13);
    if (res != 1 || sel_path[0] == '\0') return -1;
    if (!s_remap_backup.valid)
        vita_remap_capture_backup();
    return vita_remap_load_from_path(sel_path, 1) ? 1 : 0;
}

static int vita_remap_browse_and_delete(void)
{
    vita_ensure_app_dirs();
    char sel_path[512];
    sel_path[0] = '\0';
    int res = vita_gui_run_browser(sel_path, vita_conf_browse_dir(), 13);
    if (res != 1 || sel_path[0] == '\0') return -1;
    if (!vita_show_confirm_box("Delete Remap Profile", "Delete selected remap profile permanently?", "Delete", "Cancel"))
        return -1;
    return (remove(sel_path) == 0) ? 1 : 0;
}

void vita_remap_get_active_name(char *out, size_t out_size)
{
    if (!out || out_size == 0) return;
    if (s_active_remap_name[0] != '\0')
        strncpy(out, s_active_remap_name, out_size - 1);
    else
        strncpy(out, "Default", out_size - 1);
    out[out_size - 1] = '\0';
}

void vita_remap_apply_for_active_game(void)
{
    const char *cur_path = vita_get_active_game_path();
    if (!cur_path) cur_path = "";
    int media_changed = (strcmp(s_last_seen_game_path, cur_path) != 0);
    if (media_changed) {
        int prev_had_media = (s_last_seen_game_path[0] != '\0');
        strncpy(s_last_seen_game_path, cur_path, sizeof(s_last_seen_game_path) - 1);
        s_last_seen_game_path[sizeof(s_last_seen_game_path) - 1] = '\0';
        if (prev_had_media) {
            s_remap_manual_override = 0;
            s_active_remap_name[0] = '\0';
        }
    }
    if (s_remap_manual_override) return;

    char label[128];
    vita_get_game_label(label, sizeof(label));
    if (!mainMenu_autoLoadRemap) {
        if (s_remap_applied_game[0] != '\0')
            vita_remap_restore_backup();
        return;
    }
    if (strcmp(label, "No game loaded") == 0 || label[0] == '\0') return;
    if (s_remap_applied_game[0] != '\0' && strcmp(s_remap_applied_game, label) == 0) return;

    char existing[300];
    if (vita_remap_resolve_existing(existing, sizeof(existing))) {
        if (!s_remap_backup.valid)
            vita_remap_capture_backup();
        if (vita_remap_load_from_path(existing, 0)) {
            strncpy(s_remap_applied_game, label, sizeof(s_remap_applied_game) - 1);
            s_remap_applied_game[sizeof(s_remap_applied_game) - 1] = '\0';
        }
    } else if (s_remap_applied_game[0] != '\0' || s_remap_backup.valid) {
        vita_remap_restore_backup();
    }
}

void vita_record_active_recent(void)
{
    char label[128];
    if (mainMenu_whdload_game[0] != '\0') {
        whdload_mark_recent(mainMenu_whdload_game);
        return;
    }
    vita_get_game_label(label, sizeof(label));
    if (label[0] != '\0' && strcmp(label, "No game loaded") != 0)
        whdload_mark_recent(label);
}

#define VITA_LIB_FILTER_ALL        0
#define VITA_LIB_FILTER_FAVOURITES 1
#define VITA_LIB_FILTER_RECENT     2
#define VITA_LIB_FILTER_FLOPPY     3
#define VITA_LIB_FILTER_HDF        4
#define VITA_LIB_FILTER_WHDLOAD    5
#define VITA_LIB_FILTER_LHA        6
#define VITA_LIB_FILTER_CD         7
#define VITA_LIB_FILTER_COUNT      8

static const char *s_lib_filter_names[VITA_LIB_FILTER_COUNT] = {
    "All Games", "Favourites", "Recent", "Floppy", "Hard Disk", "WHDLoad", "LHA", "CD32"
};

static const char *s_lib_filter_short[VITA_LIB_FILTER_COUNT] = {
    "ALL", "FAV", "REC", "DF0", "HDF", "WHD", "LHA", "CD32"
};

typedef struct {
    char label[128];
    int kind;
    int source;
    int index;
} VitaLibraryRow;

static int s_lib_filter = VITA_LIB_FILTER_ALL;
static char s_lib_search[64] = "";
static char s_lib_status[160] = "";
static int s_lib_init_done = 0;
static int s_lib_rows_ready = 0;
static int s_lib_first_focus_done = 0;
static int s_lib_watch_alert = 0;
static VitaLibraryRow s_lib_rows[VITA_LIBRARY_MAX + 512];
static int s_lib_row_count = 0;
static char s_lib_whd_names[512][128];
static int s_lib_whd_count = 0;

static void vita_lib_label_for_path(const char *path, char *out, size_t out_size)
{
    const char *base = get_filename_only(path);
    strncpy(out, base, out_size - 1);
    out[out_size - 1] = '\0';
    char *dot = strrchr(out, '.');
    if (dot && dot != out) *dot = '\0';
}

static void vita_lib_dir_for_path(const char *path, char *out, size_t out_size)
{
    const char *slash;
    size_t len;
    if (!path || path[0] == '\0') {
        out[0] = '\0';
        return;
    }
    slash = strrchr(path, '/');
    if (!slash) {
        out[0] = '\0';
        return;
    }
    len = (size_t)(slash - path);
    if (len >= out_size) len = out_size - 1;
    memcpy(out, path, len);
    out[len] = '\0';
}

static void vita_lib_format_size(unsigned long long size, char *out, size_t out_size)
{
    if (size >= 1048576ULL)
        snprintf(out, out_size, "%.1f MB", (double)size / 1048576.0);
    else if (size >= 1024ULL)
        snprintf(out, out_size, "%llu KB", size / 1024ULL);
    else
        snprintf(out, out_size, "%llu B", size);
}

static int vita_lib_strcasestr(const char *haystack, const char *needle)
{
    size_t nlen;
    if (!needle || needle[0] == '\0') return 1;
    if (!haystack || haystack[0] == '\0') return 0;
    nlen = strlen(needle);
    for (const char *p = haystack; *p != '\0'; p++) {
        if (strncasecmp(p, needle, nlen) == 0) return 1;
    }
    return 0;
}

static int vita_lib_row_matches_filter(int kind, const char *label)
{
    if (s_lib_search[0] != '\0' && !vita_lib_strcasestr(label, s_lib_search))
        return 0;
    switch (s_lib_filter) {
    case VITA_LIB_FILTER_FLOPPY:     return kind == VITA_LIB_KIND_FLOPPY;
    case VITA_LIB_FILTER_HDF:        return kind == VITA_LIB_KIND_HDF;
    case VITA_LIB_FILTER_WHDLOAD:    return kind == VITA_LIB_KIND_WHDLOAD;
    case VITA_LIB_FILTER_LHA:        return kind == VITA_LIB_KIND_LHA;
    case VITA_LIB_FILTER_CD:         return kind == VITA_LIB_KIND_CD;
    case VITA_LIB_FILTER_FAVOURITES: return whdload_is_favorite(label);
    case VITA_LIB_FILTER_RECENT:     return whdload_is_recent(label);
    default:                         return 1;
    }
}

static int vita_lib_compare_rows(const void *a, const void *b)
{
    const VitaLibraryRow *ra = (const VitaLibraryRow *)a;
    const VitaLibraryRow *rb = (const VitaLibraryRow *)b;
    int cmp = strcasecmp(ra->label, rb->label);
    if (cmp != 0) return cmp;
    if (ra->kind != rb->kind) return ra->kind - rb->kind;
    return ra->source - rb->source;
}

static const char *vita_lib_tag_text(const VitaLibraryRow *row)
{
    if (!row) return "";
    if (row->source == 1) return "WHD";
    switch (row->kind) {
    case VITA_LIB_KIND_FLOPPY:  return "ADF";
    case VITA_LIB_KIND_HDF:     return "HDF";
    case VITA_LIB_KIND_WHDLOAD: return "WHD";
    case VITA_LIB_KIND_LHA:     return "LHA";
    case VITA_LIB_KIND_CD:      return "CD32";
    default:                    return "ROM";
    }
}

static const char *vita_lib_format_long(const VitaLibraryRow *row)
{
    if (!row) return "Unknown";
    if (row->source == 1) return "WHDLoad Installed Package";
    switch (row->kind) {
    case VITA_LIB_KIND_FLOPPY:  return "Amiga Floppy Disk Image";
    case VITA_LIB_KIND_HDF:     return "Amiga Hard Disk Image (HDF)";
    case VITA_LIB_KIND_WHDLOAD: return "WHDLoad Game Folder";
    case VITA_LIB_KIND_LHA:     return "WHDLoad LHA Archive (Auto-Install)";
    case VITA_LIB_KIND_CD:      return "Amiga CD32 Optical Image";
    default:                    return "Amiga Media";
    }
}

static const char *vita_lib_sys_target(const VitaLibraryRow *row)
{
    if (!row) return "Amiga 500";
    if (row->source == 1 || row->kind == VITA_LIB_KIND_WHDLOAD ||
        row->kind == VITA_LIB_KIND_LHA || row->kind == VITA_LIB_KIND_HDF)
        return "A1200 AGA / 68020 + Fast RAM";
    if (row->kind == VITA_LIB_KIND_CD)
        return "Amiga CD32 / 68EC020 + Akiko";
    if (vita_lib_strcasestr(row->label, "AGA") || vita_lib_strcasestr(row->label, "A1200"))
        return "A1200 AGA Profile";
    return "A500 OCS / ECS Kickstart 1.3";
}

static void vita_lib_show_scan_message(const char *msg)
{
    vita_gui_draw_progress("AMIGANEXUS INDEXER", msg, -1.0f, "");
    SDL_Flip(prSDLScreen);
}

static void vita_lib_rebuild_rows(void)
{
    int i;
    int entry_count = vita_library_count();
    int max_rows = (int)(sizeof(s_lib_rows) / sizeof(s_lib_rows[0]));

    s_lib_row_count = 0;
    s_lib_whd_count = vita_whdload_list(s_lib_whd_names, 512);
    whdload_refresh_meta(1);

    for (i = 0; i < entry_count && s_lib_row_count < max_rows; i++) {
        const VitaLibraryEntry *entry = vita_library_entry(i);
        char label[128];
        VitaLibraryRow *row;

        if (!entry) continue;
        vita_lib_label_for_path(entry->path, label, sizeof(label));
        if (label[0] == '\0') continue;
        if (!vita_lib_row_matches_filter(entry->kind, label)) continue;

        row = &s_lib_rows[s_lib_row_count];
        snprintf(row->label, sizeof(row->label), "%s", label);
        row->kind = entry->kind;
        row->source = 0;
        row->index = i;
        s_lib_row_count++;
    }

    if (s_lib_filter == VITA_LIB_FILTER_ALL || s_lib_filter == VITA_LIB_FILTER_WHDLOAD ||
        s_lib_filter == VITA_LIB_FILTER_FAVOURITES || s_lib_filter == VITA_LIB_FILTER_RECENT) {
        for (i = 0; i < s_lib_whd_count && s_lib_row_count < max_rows; i++) {
            VitaLibraryRow *row;
            if (s_lib_search[0] != '\0' && !vita_lib_strcasestr(s_lib_whd_names[i], s_lib_search))
                continue;
            if (s_lib_filter == VITA_LIB_FILTER_FAVOURITES && !whdload_is_favorite(s_lib_whd_names[i]))
                continue;
            if (s_lib_filter == VITA_LIB_FILTER_RECENT && !whdload_is_recent(s_lib_whd_names[i]))
                continue;

            row = &s_lib_rows[s_lib_row_count];
            snprintf(row->label, sizeof(row->label), "%s", s_lib_whd_names[i]);
            row->kind = VITA_LIB_KIND_WHDLOAD;
            row->source = 1;
            row->index = i;
            s_lib_row_count++;
        }
    }

    if (s_lib_row_count > 1)
        qsort(s_lib_rows, s_lib_row_count, sizeof(VitaLibraryRow), vita_lib_compare_rows);

    s_lib_rows_ready = 1;
}

static void vita_lib_rescan(void)
{
    vita_lib_show_scan_message("Scanning Amiga media folders (TRIANGLE cancels)...");
    vita_library_scan(1);
    if (vita_library_scan_aborted())
        snprintf(s_lib_status, sizeof(s_lib_status), "Scan cancelled (partial index loaded)");
    else
        snprintf(s_lib_status, sizeof(s_lib_status), "Library index refreshed cleanly");
    vita_lib_rebuild_rows();
}

static int vita_lib_prepare_row(int row_index)
{
    if (row_index < 0 || row_index >= s_lib_row_count)
        return 0;

    const VitaLibraryRow *row = &s_lib_rows[row_index];

    if (row->source == 1) {
        const char *name = s_lib_whd_names[row->index];
        if (!vita_whdload_launch_game(name, 0))
            return -1;
        if (!has_media_config(2))
            vita_set_launch_media(2);
        snprintf(s_lib_status, sizeof(s_lib_status), "WHDLoad ready: %s", name);
        return 1;
    }

    const VitaLibraryEntry *entry = vita_library_entry(row->index);
    if (!entry) return 0;

    if (row->kind == VITA_LIB_KIND_FLOPPY) {
        if (current_cd_image[0] != '\0' || cdrom_is_inserted) {
            cdrom_close_image();
            cdrom_audio_stop();
        }
        vita_eject_all_hdf();
        vita_eject_all_floppies();
        mainMenu_bootHD = 0;
        reset_hdConf();
        if (mainMenu_drives < 1)
            mainMenu_drives = DEFAULT_DRIVES;
        copy_drive_path(uae4all_image_file0, entry->path);
        mainMenu_whdload_game[0] = '\0';
        if (!vita_try_load_media_config(0))
            vita_set_launch_media(0);
        whdload_mark_recent(row->label);
        gui_update();
        snprintf(s_lib_status, sizeof(s_lib_status), "Inserted DF0: %s", row->label);
        return 1;
    }

    if (row->kind == VITA_LIB_KIND_HDF) {
        if (current_cd_image[0] != '\0' || cdrom_is_inserted) {
            cdrom_close_image();
            cdrom_audio_stop();
        }
        vita_eject_all_hdf();
        copy_drive_path(uae4all_hard_file0, entry->path);
        uae4all_hard_file_ro[0] = 0;
        make_hard_file_cfg_line(uae4all_hard_file0);
        mainMenu_whdload_game[0] = '\0';
        mainMenu_bootHD = 2;
        reset_hdConf();
        if (!vita_try_load_media_config(1))
            vita_set_launch_media(1);
        else if (kickstart == 6 || (kickstart >= 2 && (mainMenu_fastMemory == 0 || changed_prefs.fastmem_size == 0))) {
            vita_apply_media_preset(1);
            bReloadKickstart = 1;
        }
        whdload_mark_recent(row->label);
        gui_update();
        snprintf(s_lib_status, sizeof(s_lib_status), "Mounted HDF1: %s", row->label);
        return 1;
    }

    if (row->kind == VITA_LIB_KIND_CD) {
        if (!cdrom_open_image(entry->path))
            return -1;
        vita_eject_all_hdf();
        mainMenu_bootHD = 0;
        reset_hdConf();
        mainMenu_whdload_game[0] = '\0';
        vita_eject_all_floppies();
        if (!vita_try_load_media_config(3))
            vita_set_launch_media(3);
        whdload_mark_recent(row->label);
        gui_update();
        snprintf(s_lib_status, sizeof(s_lib_status), "CD32 mounted: %s", row->label);
        return 1;
    }

    if (row->kind == VITA_LIB_KIND_LHA) {
        char installed[512];
        installed[0] = '\0';
        vita_lib_show_scan_message("Installing LHA package...");
        if (!vita_whdload_install_lha(entry->path, installed, sizeof(installed)))
            return -1;
        if (!vita_whdload_launch_game(installed, 0))
            return -1;
        if (!has_media_config(2))
            vita_set_launch_media(2);
        snprintf(s_lib_status, sizeof(s_lib_status), "Installed: %s", installed);
        return 1;
    }

    return 0;
}

static char lib_first_letter(const char *s)
{
    if (!s || !s[0]) return ' ';
    int idx = 0;
    while (s[idx] != '\0' && (s[idx] == '[' || s[idx] == '(' || s[idx] == ' ' || s[idx] == '-'))
        idx++;
    return s[idx] ? (char)toupper((unsigned char)s[idx]) : (char)toupper((unsigned char)s[0]);
}

static int lib_jump_letter(int cur_row, int dir)
{
    if (s_lib_row_count <= 1) return 0;
    if (cur_row < 0) cur_row = 0;
    if (cur_row >= s_lib_row_count) cur_row = s_lib_row_count - 1;
    char cur_c = lib_first_letter(s_lib_rows[cur_row].label);
    if (dir > 0) {
        for (int i = cur_row + 1; i < s_lib_row_count; i++) {
            if (lib_first_letter(s_lib_rows[i].label) != cur_c) return i;
        }
        return 0;
    } else {
        for (int i = cur_row - 1; i >= 0; i--) {
            char c = lib_first_letter(s_lib_rows[i].label);
            if (c != cur_c) {
                while (i > 0 && lib_first_letter(s_lib_rows[i - 1].label) == c) i--;
                return i;
            }
        }
        return s_lib_row_count - 1;
    }
}

void vita_view_library(VitaInputState *input, int *selected_item, const VitaSystemInfo *sysinfo)
{
    if (!s_lib_init_done) {
        s_lib_init_done = 1;
        vita_ensure_app_dirs();
        if (vita_library_count() == 0)
            vita_library_preload();
        if (vita_library_count() == 0 || (mainMenu_libraryAutoScan && vita_library_is_stale()))
            vita_library_scan(vita_library_count() == 0);
        else
            s_lib_watch_alert = vita_library_check_stale();
        vita_lib_rebuild_rows();
    } else if (!s_lib_rows_ready) {
        vita_lib_rebuild_rows();
    }

    const int has_resume = (emulating != 0) ? 1 : 0;
    const int header_count = 3 + has_resume;
    const int total_items = header_count + s_lib_row_count;

    if (!s_lib_first_focus_done) {
        s_lib_first_focus_done = 1;
        if (!emulating && s_lib_row_count > 0)
            *selected_item = header_count;
    }

    int activate = 0;
    int lr_dir = 0;
    int back_btn = 0;
    vita_handle_list_nav(VITA_SCREEN_LIBRARY, input, selected_item, total_items, 18, &activate, &lr_dir, &back_btn);

    if (input->pressed & SCE_CTRL_SELECT) {
        s_lib_filter = (s_lib_filter + 1) % VITA_LIB_FILTER_COUNT;
        vita_lib_rebuild_rows();
        *selected_item = (s_lib_row_count > 0) ? header_count : 0;
        vita_sync_list_scroll(VITA_SCREEN_LIBRARY, *selected_item, header_count + s_lib_row_count);
    }

    int row_idx = *selected_item - header_count;
    bool on_game_row = (*selected_item >= header_count && row_idx >= 0 && row_idx < s_lib_row_count);

    if (lr_dir != 0) {
        int flt_pos = has_resume ? 2 : 1;
        if (*selected_item == flt_pos) {
            s_lib_filter = (s_lib_filter + lr_dir + VITA_LIB_FILTER_COUNT) % VITA_LIB_FILTER_COUNT;
            vita_lib_rebuild_rows();
            vita_sync_list_scroll(VITA_SCREEN_LIBRARY, *selected_item, header_count + s_lib_row_count);
        } else if (on_game_row && s_lib_row_count > 1) {
            int nj = lib_jump_letter(row_idx, lr_dir);
            *selected_item = header_count + nj;
            vita_sync_list_scroll(VITA_SCREEN_LIBRARY, *selected_item, header_count + s_lib_row_count);
        }
    }

    if (input->pressed & SCE_CTRL_SQUARE) {
        vita_lib_rescan();
        s_lib_watch_alert = 0;
        *selected_item = (s_lib_row_count > 0) ? header_count : 0;
        vita_sync_list_scroll(VITA_SCREEN_LIBRARY, *selected_item, header_count + s_lib_row_count);
    }

    if (input->pressed & SCE_CTRL_TRIANGLE && on_game_row) {
        const char *fav_label = s_lib_rows[row_idx].label;
        int keep = *selected_item;
        whdload_toggle_favorite(fav_label);
        whdload_refresh_meta(1);
        snprintf(s_lib_status, sizeof(s_lib_status), "%s: %s",
                 whdload_is_favorite(fav_label) ? "Favourited" : "Unfavourited", fav_label);
        vita_lib_rebuild_rows();
        int new_total = header_count + s_lib_row_count;
        if (keep >= new_total) keep = (new_total > 0) ? (new_total - 1) : 0;
        *selected_item = keep;
        vita_sync_list_scroll(VITA_SCREEN_LIBRARY, *selected_item, new_total);
    }

    if (back_btn) {
        const char *sel_name = on_game_row ? s_lib_rows[row_idx].label : "";
        char act_msg[192];
        if (s_lib_search[0] != '\0')
            snprintf(act_msg, sizeof(act_msg), "Search: \"%s\"  |  Title: %s", s_lib_search, sel_name[0] ? sel_name : "None");
        else
            snprintf(act_msg, sizeof(act_msg), "Selected: %s", sel_name[0] ? sel_name : "System / Controls");
        int action = vita_show_choice4_box(
            "AmigaNexus Actions", act_msg,
            "Search (OSK)", "Boxart Cover",
            on_game_row ? "Mount Only" : "Clear Filter", "System Hub");
        if (action == 1) {
            char *q = kbdvita_get((char *)"Filter Library Titles (empty shows all):", s_lib_search, sizeof(s_lib_search) - 1, 0);
            if (q) {
                strncpy(s_lib_search, q, sizeof(s_lib_search) - 1);
                s_lib_search[sizeof(s_lib_search) - 1] = '\0';
                vita_lib_rebuild_rows();
                *selected_item = (s_lib_row_count > 0) ? header_count : 0;
            }
        } else if (action == 2) {
            if (sel_name[0] != '\0') {
                int c_mode = vita_show_choice3_box(
                    "Boxart Options", sel_name,
                    "Use Screenshot (PNG/JPG)", "Download Online", "Cancel");
                if (c_mode == 1) {
                    vita_ensure_app_dirs();
                    const char *shot_dir = "ux0:/data/amiganexus/screenshots";
                    SceIoStat sst;
                    if (sceIoGetstat(shot_dir, &sst) < 0)
                        shot_dir = "ux0:/data/uae4all/screenshots";
                    if (sceIoGetstat(shot_dir, &sst) < 0)
                        shot_dir = "ux0:/data/amiganexus";
                    char img_path[512] = "";
                    int bres = vita_gui_run_browser(img_path, shot_dir, 14);
                    if (bres == 1 && img_path[0] != '\0') {
                        const char *ext = strrchr(img_path, '.');
                        bool is_jpg = (ext && (!strcasecmp(ext, ".jpg") || !strcasecmp(ext, ".jpeg")));
                        char dst_png[320], dst_jpg[320];
                        snprintf(dst_png, sizeof(dst_png), "ux0:/data/amiganexus/covers/%s.png", sel_name);
                        snprintf(dst_jpg, sizeof(dst_jpg), "ux0:/data/amiganexus/covers/%s.jpg", sel_name);
                        if (is_jpg) {
                            remove(dst_png);
                            if (vita_copy_file(img_path, dst_jpg)) {
                                whdload_cover_load(sel_name, 1);
                                snprintf(s_lib_status, sizeof(s_lib_status), "Screenshot set as boxart: %s", sel_name);
                                vita_show_message_box("Boxart Updated", dst_jpg, "OK (X)");
                            }
                        } else {
                            remove(dst_jpg);
                            if (vita_copy_file(img_path, dst_png)) {
                                whdload_cover_load(sel_name, 1);
                                snprintf(s_lib_status, sizeof(s_lib_status), "Screenshot set as boxart: %s", sel_name);
                                vita_show_message_box("Boxart Updated", dst_png, "OK (X)");
                            }
                        }
                    }
                } else if (c_mode == 2) {
                    char out_path[512];
                    out_path[0] = '\0';
                    int rc = vita_cover_download(sel_name, out_path, sizeof(out_path));
                    if (rc == 0) {
                        whdload_cover_load(sel_name, 1);
                        snprintf(s_lib_status, sizeof(s_lib_status), "Cover saved: %s", sel_name);
                        vita_show_message_box("Cover Downloaded", "Boxart saved to:\nux0:/data/amiganexus/covers/", "OK (X)");
                    } else if (rc == -6) {
                        vita_show_message_box("Cover Not Found", "No matching artwork found for this title.", "OK (X)");
                    } else {
                        vita_show_message_box("Download Error", "Check Wi-Fi connection or source.txt settings.", "OK (X)");
                    }
                }
            } else {
                vita_show_message_box("Boxart Cover", "Highlight a game in the list first.", "OK (X)");
            }
        } else if (action == 3) {
            if (on_game_row) {
                int pr = vita_lib_prepare_row(row_idx);
                if (pr > 0) {
                    vita_show_message_box("Media Mounted", s_lib_status, "OK (X)");
                } else if (pr < 0) {
                    const char *err = vita_whdload_get_last_error();
                    vita_show_message_box("Mount Error", (err && err[0]) ? err : "Could not mount media.", "OK (X)");
                }
            } else {
                s_lib_search[0] = '\0';
                s_lib_filter = VITA_LIB_FILTER_ALL;
                vita_lib_rebuild_rows();
            }
        } else if (action == 4) {
            vita_gui_set_screen(VITA_SCREEN_SYSTEM_HUB);
            return;
        }
        input->pressed = 0;
    }

    if (activate) {
        if (has_resume && *selected_item == 0) {
            vita_start_action();
            return;
        }
        int sys_pos = has_resume ? 1 : 0;
        int flt_pos = sys_pos + 1;
        int sch_pos = sys_pos + 2;

        if (*selected_item == sys_pos) {
            vita_gui_set_screen(VITA_SCREEN_SYSTEM_HUB);
            return;
        } else if (*selected_item == flt_pos) {
            s_lib_filter = (s_lib_filter + 1) % VITA_LIB_FILTER_COUNT;
            vita_lib_rebuild_rows();
            vita_sync_list_scroll(VITA_SCREEN_LIBRARY, *selected_item, header_count + s_lib_row_count);
        } else if (*selected_item == sch_pos) {
            char *q = kbdvita_get((char *)"Search Titles (empty clears filter):", s_lib_search, sizeof(s_lib_search) - 1, 0);
            if (q) {
                strncpy(s_lib_search, q, sizeof(s_lib_search) - 1);
                s_lib_search[sizeof(s_lib_search) - 1] = '\0';
                vita_lib_rebuild_rows();
                *selected_item = (s_lib_row_count > 0) ? header_count : 0;
                vita_sync_list_scroll(VITA_SCREEN_LIBRARY, *selected_item, header_count + s_lib_row_count);
            }
        } else if (on_game_row) {
            int result = vita_lib_prepare_row(row_idx);
            if (result < 0) {
                const char *err = vita_whdload_get_last_error();
                vita_show_message_box("Launch Error", (err && err[0]) ? err : "Could not prepare selected game.", "OK (X)");
            } else if (result > 0) {
                if (vita_start_action_restart()) return;
            }
        }
    }

    int cur_game_row = *selected_item - header_count;
    bool sel_is_game = (*selected_item >= header_count && cur_game_row >= 0 && cur_game_row < s_lib_row_count);
    if (sel_is_game) {
        whdload_cover_load(s_lib_rows[cur_game_row].label, 0);
    } else {
        whdload_cover_clear();
    }

    vita_draw_vision_frame("INFO");

    const int cur_total = header_count + s_lib_row_count;
    int scr = s_scroll_offset[VITA_SCREEN_LIBRARY];
    for (int slot = 0; slot < VITA_LIST_ROWS; slot++) {
        int item = scr + slot;
        if (item >= cur_total) break;

        if (has_resume && item == 0) {
            vita_draw_vision_row(slot, "[ Resume Emulation ]", "PLAY", *selected_item == item, true, true);
        } else if (item == (has_resume ? 1 : 0)) {
            vita_draw_vision_row(slot, "[ System & Drives ]", "MENU", *selected_item == item, true, false);
        } else if (item == (has_resume ? 2 : 1)) {
            char flt_txt[64];
            snprintf(flt_txt, sizeof(flt_txt), "[ %s ]", s_lib_filter_names[s_lib_filter]);
            vita_draw_vision_row(slot, flt_txt, "FLT", *selected_item == item, true, false);
        } else if (item == (has_resume ? 3 : 2)) {
            char sch_txt[80];
            if (s_lib_search[0] != '\0')
                snprintf(sch_txt, sizeof(sch_txt), "[ Search: \"%s\" ]", s_lib_search);
            else
                strcpy(sch_txt, "[ Search Titles ]");
            vita_draw_vision_row(slot, sch_txt, "FIND", *selected_item == item, true, false);
        } else {
            const VitaLibraryRow *row = &s_lib_rows[item - header_count];
            bool fav = whdload_is_favorite(row->label) != 0;
            vita_draw_vision_row(slot, row->label, vita_lib_tag_text(row), *selected_item == item, false, fav);
        }
    }

    vita_draw_vision_scrollbar(*selected_item, cur_total, VITA_LIST_ROWS);

    char mid_badge[24];
    snprintf(mid_badge, sizeof(mid_badge), "%03d/%03d",
             sel_is_game ? (cur_game_row + 1) : 0, s_lib_row_count);
    char seed_buf[16];
    if (sel_is_game)
        snprintf(seed_buf, sizeof(seed_buf), "%c", lib_first_letter(s_lib_rows[cur_game_row].label));
    else
        strcpy(seed_buf, "SYS");

    const char *top_badge = sel_is_game ? vita_lib_tag_text(&s_lib_rows[cur_game_row]) : "NEXUS";
    vita_draw_vision_side_panel(sysinfo, top_badge, mid_badge, s_lib_filter_short[s_lib_filter], seed_buf, sel_is_game);

    if (sel_is_game && s_cover_cache_surf) {
        whdload_blit_cached_cover();
    } else if (sel_is_game) {
        vita_draw_preview_panel_box(vita_lib_tag_text(&s_lib_rows[cur_game_row]));
        float cx = VITA_PREVIEW_X + VITA_PREVIEW_W * 0.5f;
        float cy = VITA_PREVIEW_Y + VITA_PREVIEW_H * 0.5f;
        static float s_boing_rot = 0.0f;
        s_boing_rot += 0.03f;
        vita_draw_boing_ball_icon(cx, cy - 28.0f, 40.0f, s_boing_rot);
        vita_draw_text_centered(cx, cy + 28.0f, VITA_COLOR_CYAN_BRIGHT, 0.92f, s_lib_rows[cur_game_row].label);
        vita_draw_text_centered(cx, cy + 54.0f, VITA_COLOR_TEXT_DIM, 0.78f, "PRESS (O) TO FETCH BOXART");
    } else {
        vita_draw_preview_panel_box("AMIGANEXUS");
        float cx = VITA_PREVIEW_X + VITA_PREVIEW_W * 0.5f;
        float cy = VITA_PREVIEW_Y + VITA_PREVIEW_H * 0.5f;
        static float s_hub_rot = 0.0f;
        s_hub_rot += 0.035f;
        vita_draw_boing_ball_icon(cx, cy - 34.0f, 42.0f, s_hub_rot);
        vita_draw_text_centered(cx, cy + 26.0f, VITA_COLOR_CYAN_BRIGHT, 0.96f, "AMIGANEXUS VISION LAUNCHER");
        vita_draw_text_centered(cx, cy + 52.0f, VITA_COLOR_TEXT_MUTED, 0.80f, "Kickstart 1.2 - 3.2  |  AGA / OCS / CD32 / WHDLoad");
    }

    if (sel_is_game) {
        const VitaLibraryRow *row = &s_lib_rows[cur_game_row];
        char path_info[180];
        if (row->source == 1) {
            snprintf(path_info, sizeof(path_info), "%s/%s", vita_whdload_game_root(row->label), row->label);
        } else {
            const VitaLibraryEntry *entry = vita_library_entry(row->index);
            char dir_buf[128];
            char sz_buf[32];
            vita_lib_dir_for_path(entry ? entry->path : "", dir_buf, sizeof(dir_buf));
            vita_lib_format_size(entry ? entry->size : 0, sz_buf, sizeof(sz_buf));
            snprintf(path_info, sizeof(path_info), "%s  |  %s", sz_buf, dir_buf);
        }
        vita_draw_vision_info_line(348.0f, "Title:", row->label, VITA_COLOR_TEXT_WHITE);
        vita_draw_vision_info_line(372.0f, "Format:", vita_lib_format_long(row), VITA_COLOR_CYAN_BRIGHT);
        vita_draw_vision_info_line(396.0f, "Location:", path_info, VITA_COLOR_TEXT_FOLDER);
        vita_draw_vision_info_line(420.0f, "Hardware:", vita_lib_sys_target(row), VITA_COLOR_TEXT_WHITE);
        if (s_lib_watch_alert)
            vita_draw_vision_info_line(444.0f, "Notice:", "Media folders changed - press ([]) to Refresh", VITA_COLOR_AMIGA_ORANGE);
        else
            vita_draw_vision_info_line(444.0f, "Status:",
                s_lib_status[0] ? s_lib_status : (whdload_is_favorite(row->label) ? "Starred Favourite  |  Ready to Launch" : "Indexed  |  Auto-Preset Ready"),
                whdload_is_favorite(row->label) ? VITA_COLOR_ACCENT_GOLD : VITA_COLOR_TEXT_MUTED);
    } else {
        char media_buf[160];
        char game_lbl[128];
        vita_get_game_label(game_lbl, sizeof(game_lbl));
        snprintf(media_buf, sizeof(media_buf), "%s  (Total: %d games)", game_lbl, s_lib_row_count);
        vita_draw_vision_info_line(348.0f, "Active:", media_buf, VITA_COLOR_TEXT_WHITE);
        vita_draw_vision_info_line(372.0f, "System:",
            mainMenu_CPU_model ? "Motorola 68020  |  AGA Profile" : "Motorola 68000  |  OCS / ECS Profile",
            VITA_COLOR_CYAN_BRIGHT);
        vita_draw_vision_info_line(396.0f, "Kickstart:", kickstarts_rom_names[kickstart % KICKSTART_ROM_COUNT],
            vita_kickstart_ready() ? VITA_COLOR_SUCCESS : VITA_COLOR_AMIGA_ORANGE);
        vita_draw_vision_info_line(420.0f, "Shader:", vita_shader_label(mainMenu_shader), VITA_COLOR_TEXT_WHITE);
        vita_draw_vision_info_line(444.0f, "Storage:", "ux0:/data/amiganexus (+ uae4all fallback)", VITA_COLOR_TEXT_MUTED);
    }

    float hx = VITA_INFO_X + 6.0f;
    float hy = 492.0f;
    const char *cross_lbl = sel_is_game ? "Launch" : "Select";
    vita_draw_hint_item(hx, hy, VITA_BTN_CROSS, cross_lbl);
    hx = vita_hint_item_end_x(hx, VITA_BTN_CROSS, cross_lbl) + 10.0f;
    vita_draw_hint_item(hx, hy, VITA_BTN_CIRCLE, "Actions");
    hx = vita_hint_item_end_x(hx, VITA_BTN_CIRCLE, "Actions") + 10.0f;
    vita_draw_hint_item(hx, hy, VITA_BTN_TRIANGLE, "Fav");
    hx = vita_hint_item_end_x(hx, VITA_BTN_TRIANGLE, "Fav") + 10.0f;
    vita_draw_hint_item(hx, hy, VITA_BTN_SQUARE, "Scan");
    hx = vita_hint_item_end_x(hx, VITA_BTN_SQUARE, "Scan") + 10.0f;
    vita_draw_hint_item(hx, hy, VITA_BTN_SELECT, "Filter");
}

void vita_view_system_hub(VitaInputState *input, int *selected_item, const VitaSystemInfo *sysinfo)
{
    static const struct {
        const char *title;
        const char *tag;
        const char *desc;
        bool is_dir;
    } hub_items[17] = {
        { "< Back to Game Library",   "BACK",   "Return to main Amiga Vision game launcher", true },
        { "Start / Resume Amiga",     "RUN",    "Boot mounted drives or resume active session", true },
        { "Quick Amiga Presets",      "MODEL",  "One-click A500, A600, A1200, A4000, CD32 specs", true },
        { "Floppy Drives (DF0-DF3)",  "DISK",   "Insert ADF/IPF/DMS, swap disks, write-protect", true },
        { "Hard Disks & Workbench",   "HDF",    "Mount up to 4 HDFs, boot priority, HD folder", true },
        { "HDF Manager & Backups",    "MGR",    "Inspect RDB/OFS/FFS geometry and create backups", true },
        { "Create Blank HDF Image",   "NEW",    "Create 10MB - 512MB blank hard disk image", true },
        { "WHDLoad Games & LHA",      "WHD",    "Launch installed WHDLoad packages or unpack .LHA", true },
        { "Amiga CD32 & Optical",     "CD32",   "Mount ISO/CUE/CHD discs and remap CD32 pad", true },
        { "Hardware (CPU/RAM/Audio)","HW",     "Kickstart ROMs, 68k CPU, Memory, Audio & MIDI", true },
        { "Display & CRT Shaders",    "VIDEO",  "Vita shaders, CRT curve, PAL/NTSC, overscan", true },
        { "Controls & 4-Pad Remap",   "INPUT",  "Joyports, mouse speed, VKBD, autofire, custom pad", true },
        { "Save States (11 Slots)",   "SAVE",   "Save/Load slots 1-10 + Auto with screenshots", true },
        { "Configs & System Tools",   "CONF",   "Save/load .conf profiles, auto-scan, clock, reset", true },
        { "FTP Wireless Server",      "FTP",    "Transfer ROMs/covers over Wi-Fi wirelessly", true },
        { "About AmigaNexus",         "ABOUT",  "Version, AmigaVision UI credits & UAE4All core", false },
        { "Quit to LiveArea",         "EXIT",   "Exit AmigaNexus cleanly back to PS Vita OS", false }
    };

    const int total_items = 17;
    int activate = 0, lr_dir = 0, back_btn = 0;
    vita_handle_list_nav(VITA_SCREEN_SYSTEM_HUB, input, selected_item, total_items, 10, &activate, &lr_dir, &back_btn);

    if (back_btn || (activate && *selected_item == 0)) {
        vita_gui_set_screen(VITA_SCREEN_LIBRARY);
        return;
    }

    if (activate) {
        switch (*selected_item) {
        case 1:  vita_start_action(); return;
        case 2:  vita_gui_set_screen(VITA_SCREEN_PRESETS); return;
        case 3:  vita_gui_set_screen(VITA_SCREEN_FLOPPY); return;
        case 4:  vita_gui_set_screen(VITA_SCREEN_HARD_DISK); return;
        case 5:  s_hdf_parent_screen = VITA_SCREEN_SYSTEM_HUB; vita_gui_set_screen(VITA_SCREEN_HDF_MANAGER); return;
        case 6:  s_hdf_parent_screen = VITA_SCREEN_SYSTEM_HUB; vita_gui_set_screen(VITA_SCREEN_HDF_CREATE); return;
        case 7:  vita_gui_set_screen(VITA_SCREEN_WHDLOAD); return;
        case 8:  vita_gui_set_screen(VITA_SCREEN_CD32); return;
        case 9:  vita_gui_set_screen(VITA_SCREEN_HARDWARE); return;
        case 10: vita_gui_set_screen(VITA_SCREEN_DISPLAY); return;
        case 11: vita_gui_set_screen(VITA_SCREEN_CONTROLS); return;
        case 12: vita_gui_set_screen(VITA_SCREEN_SAVESTATES); return;
        case 13: vita_gui_set_screen(VITA_SCREEN_SYSTEM_TOOLS); return;
        case 14:
            if (vita_ftp_start() == 0)
                vita_gui_set_screen(VITA_SCREEN_FTP);
            else
                vita_show_message_box("FTP Error", "Unable to start FTP server. Check PS Vita Wi-Fi connection.", "OK (X)");
            return;
        case 15: vita_show_about_box(); break;
        case 16:
            if (vita_show_confirm_box("Quit AmigaNexus", "Close emulator and return to PS Vita LiveArea?", "Quit", "Cancel"))
                mainMenu_case = MAIN_MENU_CASE_QUIT;
            return;
        }
    }

    vita_draw_vision_frame("HUB");
    int scr = s_scroll_offset[VITA_SCREEN_SYSTEM_HUB];
    for (int slot = 0; slot < VITA_LIST_ROWS; slot++) {
        int i = scr + slot;
        if (i >= total_items) break;
        vita_draw_vision_row(slot, hub_items[i].title, hub_items[i].tag, *selected_item == i, hub_items[i].is_dir, i == 1);
    }
    vita_draw_vision_scrollbar(*selected_item, total_items, VITA_LIST_ROWS);

    char mid_b[24];
    snprintf(mid_b, sizeof(mid_b), "%02d/%02d", *selected_item + 1, total_items);
    vita_draw_vision_side_panel(sysinfo, "SYSTEM", mid_b, emulating ? "LIVE" : "IDLE",
                                mainMenu_vitaCpuProfile ? "333M" : "444M", true);

    vita_draw_preview_panel_box("AMIGA HARDWARE STATUS");
    float px = VITA_PREVIEW_X + 16.0f;
    float py = VITA_PREVIEW_Y + 48.0f;
    vita_draw_textf(px, py, VITA_COLOR_CYAN_BRIGHT, 0.85f, "CPU: %s  |  Chipset: %s  |  Audio: %s",
                    mainMenu_CPU_model ? "68020" : "68000",
                    (mainMenu_chipset & 3) == 2 ? "AGA" : ((mainMenu_chipset & 3) == 1 ? "ECS" : "OCS"),
                    mainMenu_sound ? "ON" : "MUTE");
    py += 26.0f;
    vita_draw_textf(px, py, VITA_COLOR_TEXT_WHITE, 0.82f, "ROM: %s (%s)",
                    kickstarts_rom_names[kickstart % KICKSTART_ROM_COUNT],
                    vita_kickstart_ready() ? "LOADED" : "MISSING");
    py += 30.0f;

    vita_draw_led(px, py, "PWR", true, VITA_COLOR_AMIGA_RED);
    vita_draw_led(px + 68.0f, py, "DF0", uae4all_image_file0[0] != '\0', VITA_COLOR_AMIGA_GREEN);
    vita_draw_led(px + 136.0f, py, "DF1", uae4all_image_file1[0] != '\0', VITA_COLOR_AMIGA_GREEN);
    vita_draw_led(px + 204.0f, py, "HDF", uae4all_hard_file0[0] != '\0', VITA_COLOR_AMIGA_ORANGE);
    vita_draw_led(px + 272.0f, py, "CD32", cdrom_is_inserted != 0, VITA_COLOR_CYAN_BRIGHT);
    vita_draw_led(px + 346.0f, py, "FTP", vita_ftp_is_running() != 0, VITA_COLOR_SUCCESS);
    py += 34.0f;

    char m_df0[96];
    vita_truncate_text(get_filename_only(uae4all_image_file0), 390.0f, 0.80f, m_df0, sizeof(m_df0));
    vita_draw_textf(px, py, VITA_COLOR_TEXT_MUTED, 0.80f, "DF0:  %s", m_df0);
    py += 24.0f;
    char m_hd[96];
    const char *hd_src = mainMenu_whdload_game[0] ? mainMenu_whdload_game :
                         (uae4all_hard_file0[0] ? get_filename_only(uae4all_hard_file0) :
                         (uae4all_hard_dir[0] ? uae4all_hard_dir : "Unmounted"));
    vita_truncate_text(hd_src, 390.0f, 0.80f, m_hd, sizeof(m_hd));
    vita_draw_textf(px, py, VITA_COLOR_TEXT_MUTED, 0.80f, "HD/WHD: %s", m_hd);
    py += 24.0f;
    vita_draw_textf(px, py, VITA_COLOR_TEXT_MUTED, 0.80f, "Shader: %s  |  FTP: %s",
                    vita_shader_label(mainMenu_shader),
                    vita_ftp_is_running() ? "ACTIVE" : "OFF");

    vita_draw_vision_info_line(348.0f, "Module:", hub_items[*selected_item].title, VITA_COLOR_TEXT_WHITE);
    vita_draw_vision_info_line(372.0f, "Summary:", hub_items[*selected_item].desc, VITA_COLOR_CYAN_BRIGHT);
    vita_draw_vision_info_line(396.0f, "Vita Clock:", mainMenu_vitaCpuProfile ? "333 MHz Battery Saver" : "444 MHz Maximum Performance", VITA_COLOR_TEXT_WHITE);
    vita_draw_vision_info_line(420.0f, "Media State:", emulating ? "Emulation Paused in Memory" : "Cold Boot Ready", emulating ? VITA_COLOR_SUCCESS : VITA_COLOR_TEXT_MUTED);
    vita_draw_vision_info_line(444.0f, "Data Dir:", "ux0:/data/amiganexus", VITA_COLOR_TEXT_FOLDER);
    vita_draw_info_hints_3(VITA_BTN_CROSS, "Enter", VITA_BTN_CIRCLE, "Library", VITA_BTN_START, "Boot Amiga");
}

void vita_view_presets(VitaInputState *input, int *selected_item, const VitaSystemInfo *sysinfo)
{
    static const struct {
        const char *name;
        const char *tag;
        const char *spec;
        int preset_id;
        int ks_index;
    } presets[10] = {
        { "< Back to System Hub",     "BACK", "Return to System Hub", -1, -1 },
        { "Amiga 500 (KS 1.2 OCS)",   "A500", "68000 7MHz | KS 1.2 | 512KB Chip", 0, 0 },
        { "Amiga 500 (KS 1.3 OCS)",   "A500", "68000 7MHz | KS 1.3 | 512K+512K Slow", 0, 1 },
        { "Amiga 500+ (KS 2.04 ECS)", "A500+","68000 7MHz | KS 2.04 | 1MB Chip", 0, 2 },
        { "Amiga 600 (KS 2.05 ECS)",  "A600", "68000 7MHz | KS 2.05 | 1MB Chip + IDE", 0, 11 },
        { "Amiga 1200 (KS 3.0 AGA)",  "A1200","68020 14MHz | KS 3.0 | 2MB Chip", 1, 13 },
        { "Amiga 1200 (KS 3.1 AGA)",  "A1200","68020 14MHz | KS 3.1 | 2MB Chip", 1, 3 },
        { "Amiga 1200+ (WHDLoad 8MB)","WHD",  "68020 28MHz | KS 3.1 | 2MB Chip + 8MB Fast", 2, 3 },
        { "Amiga 4000 (KS 3.1 AGA)",  "A4000","68020 28MHz | KS 3.1 A4000 | 8MB Fast", 2, 16 },
        { "Amiga CD32 Console",       "CD32", "68EC020 14MHz | CD32 ROM+EXT | Akiko", 3, 6 }
    };

    const int total_items = 10;
    int activate = 0, lr_dir = 0, back_btn = 0;
    vita_handle_list_nav(VITA_SCREEN_PRESETS, input, selected_item, total_items, 8, &activate, &lr_dir, &back_btn);

    if (back_btn || (activate && *selected_item == 0)) {
        vita_gui_set_screen(VITA_SCREEN_SYSTEM_HUB);
        return;
    }

    if (activate && *selected_item >= 1) {
        int idx = *selected_item;
        ApplyAutomaticGamePreset(presets[idx].preset_id);
        if (idx == 1) {
            mainMenu_chipMemory = 0; mainMenu_slowMemory = 0; mainMenu_fastMemory = 0;
        } else if (idx == 2) {
            mainMenu_chipMemory = 0; mainMenu_slowMemory = 1; mainMenu_fastMemory = 0;
        } else if (idx == 3 || idx == 4) {
            mainMenu_chipMemory = 1; mainMenu_slowMemory = 0; mainMenu_fastMemory = 0;
            mainMenu_chipset = (mainMenu_chipset & 0xff00) | 1;
        } else if (idx == 5 || idx == 6) {
            mainMenu_CPU_model = 1; mainMenu_chipset = (mainMenu_chipset & 0xff00) | 2;
            mainMenu_chipMemory = 2; mainMenu_fastMemory = 0;
        } else if (idx == 7 || idx == 8) {
            mainMenu_CPU_model = 1; mainMenu_CPU_speed = 2;
            mainMenu_chipset = (mainMenu_chipset & 0xff00) | 2;
            mainMenu_chipMemory = 2; mainMenu_fastMemory = 4;
        } else if (idx == 9) {
            ApplyCd32Profile();
        }
        kickstart = presets[idx].ks_index;
        UpdateCPUModelSettings();
        UpdateChipsetSettings();
        UpdateMemorySettings();
        vita_mark_config_preserved();
        bReloadKickstart = 1;
        if (vita_set_kickstart(kickstart, 1))
            vita_show_message_box("Preset Applied", presets[idx].name, "OK (X)");
        else
            vita_show_message_box("Preset Applied (ROM Missing)", "Settings loaded, copy Kickstart ROM to ux0:/data/amiganexus/kickstarts/", "OK (X)");
    }

    vita_draw_vision_frame("MODEL");
    for (int slot = 0; slot < VITA_LIST_ROWS && slot < total_items; slot++) {
        bool avail = (slot == 0) ? true : (vita_kickstart_available(presets[slot].ks_index) != 0);
        const char *tag = (slot == 0) ? "BACK" : (avail ? presets[slot].tag : "MISS");
        vita_draw_vision_row(slot, presets[slot].name, tag, *selected_item == slot, slot == 0,
                             (slot > 0 && kickstart == presets[slot].ks_index));
    }
    vita_draw_vision_scrollbar(*selected_item, total_items, VITA_LIST_ROWS);

    char mid_b[24];
    snprintf(mid_b, sizeof(mid_b), "%02d/%02d", *selected_item + 1, total_items);
    vita_draw_vision_side_panel(sysinfo, "PRESET", mid_b,
                                (*selected_item > 0 && vita_kickstart_available(presets[*selected_item].ks_index)) ? "OK" : "ROM",
                                presets[*selected_item].tag, *selected_item > 0);

    vita_draw_preview_panel_box("HARDWARE PROFILE SPECIFICATION");
    vita_draw_boing_ball_icon(VITA_PREVIEW_X + VITA_PREVIEW_W * 0.5f, VITA_PREVIEW_Y + 115.0f, 36.0f, 0.0f);
    vita_draw_text_centered(VITA_PREVIEW_X + VITA_PREVIEW_W * 0.5f, VITA_PREVIEW_Y + 170.0f,
                            VITA_COLOR_CYAN_BRIGHT, 0.96f, presets[*selected_item].name);
    vita_draw_text_centered(VITA_PREVIEW_X + VITA_PREVIEW_W * 0.5f, VITA_PREVIEW_Y + 198.0f,
                            VITA_COLOR_TEXT_WHITE, 0.82f, presets[*selected_item].spec);
    if (*selected_item > 0) {
        int ksi = presets[*selected_item].ks_index;
        bool ok = vita_kickstart_available(ksi) != 0;
        vita_draw_text_centered(VITA_PREVIEW_X + VITA_PREVIEW_W * 0.5f, VITA_PREVIEW_Y + 230.0f,
                                ok ? VITA_COLOR_SUCCESS : VITA_COLOR_AMIGA_RED, 0.80f,
                                ok ? "Kickstart ROM Detected & Ready" : "Required Kickstart ROM Missing");
    }

    vita_draw_vision_info_line(348.0f, "Profile:", presets[*selected_item].name, VITA_COLOR_TEXT_WHITE);
    vita_draw_vision_info_line(372.0f, "Specs:", presets[*selected_item].spec, VITA_COLOR_CYAN_BRIGHT);
    vita_draw_vision_info_line(396.0f, "Active ROM:", kickstarts_rom_names[kickstart % KICKSTART_ROM_COUNT], VITA_COLOR_TEXT_WHITE);
    vita_draw_vision_info_line(420.0f, "ROM Status:", vita_kickstart_ready() ? "Loaded & Verified" : "Copy to kickstarts/",
                               vita_kickstart_ready() ? VITA_COLOR_SUCCESS : VITA_COLOR_AMIGA_ORANGE);
    vita_draw_info_hints_3(VITA_BTN_CROSS, "Apply Model", VITA_BTN_CIRCLE, "Back", VITA_BTN_START, "Boot");
}

void vita_view_floppy(VitaInputState *input, int *selected_item, const VitaSystemInfo *sysinfo)
{
    for (int i = 0; i < 4; i++)
        disk_set_write_protect(i, mainMenu_floppyWriteProtect[i]);

    const int total_items = 14;
    int activate = 0, lr_dir = 0, back_btn = 0;
    vita_handle_list_nav(VITA_SCREEN_FLOPPY, input, selected_item, total_items, 10, &activate, &lr_dir, &back_btn);

    if (back_btn || (activate && *selected_item == 0)) {
        vita_gui_set_screen(VITA_SCREEN_SYSTEM_HUB);
        return;
    }

    char *drive_ptrs[4] = { uae4all_image_file0, uae4all_image_file1, uae4all_image_file2, uae4all_image_file3 };

    if ((input->pressed & SCE_CTRL_SQUARE) && *selected_item >= 1 && *selected_item <= 4) {
        drive_ptrs[*selected_item - 1][0] = '\0';
        gui_update();
    }

    if (activate && *selected_item >= 1 && *selected_item <= 4) {
        int d = *selected_item - 1;
        if (mainMenu_drives < d + 1) mainMenu_drives = d + 1;
        char new_file[512];
        new_file[0] = '\0';
        int res = vita_gui_run_browser(new_file, currentDir, d);
        input->pressed = 0;
        if (res == 1) {
            copy_drive_path(drive_ptrs[d], new_file);
            if (d == 0 && !emulating && !vita_try_load_media_config(0))
                vita_set_launch_media(0);
            gui_update();
        } else if (res == 2) {
            drive_ptrs[d][0] = '\0';
            gui_update();
        }
    }

    int dir = lr_dir;
    if (activate && *selected_item > 4) dir = 1;
    if (dir != 0) {
        switch (*selected_item) {
        case 5:
            mainMenu_drives = ((mainMenu_drives - 1 + dir + 4) % 4) + 1;
            break;
        case 6: {
            static const int spds[4] = { 100, 200, 400, 800 };
            int si = 0;
            for (int k = 0; k < 4; k++) if (spds[k] == mainMenu_floppyspeed) si = k;
            mainMenu_floppyspeed = spds[(si + dir + 4) % 4];
            break;
        }
        case 7:
            if (activate) {
                char tmp[256];
                strcpy(tmp, uae4all_image_file0);
                strcpy(uae4all_image_file0, uae4all_image_file1);
                strcpy(uae4all_image_file1, tmp);
                gui_update();
            }
            break;
        case 8: case 9: case 10: case 11: {
            int idx = *selected_item - 8;
            mainMenu_floppyWriteProtect[idx] = 1 - mainMenu_floppyWriteProtect[idx];
            disk_set_write_protect(idx, mainMenu_floppyWriteProtect[idx]);
            break;
        }
        case 12:
            mainMenu_diskSoundVolume += dir * 10;
            if (mainMenu_diskSoundVolume < 0) mainMenu_diskSoundVolume = 0;
            if (mainMenu_diskSoundVolume > 100) mainMenu_diskSoundVolume = 100;
            disk_sound_set_volume(mainMenu_diskSoundVolume);
            break;
        case 13:
            if (activate) {
                vita_eject_all_floppies();
            }
            break;
        }
    }

    if (input->pressed & SCE_CTRL_TRIANGLE) {
        if (!emulating && vita_has_inserted_floppy()) {
            if (vita_confirm_eject_for_floppy_launch()) {
                vita_prepare_floppy_media(0);
                vita_start_action_restart();
                return;
            }
        }
    }

    vita_draw_vision_frame("FLOPPY");
    const char *labels[14] = {
        "< Back to System Hub",
        "DF0: Boot Floppy",
        "DF1: External Drive 1",
        "DF2: External Drive 2",
        "DF3: External Drive 3",
        "Active Floppy Drives",
        "Floppy Emulation Speed",
        "Swap Disks DF0 <-> DF1",
        "Write Protect DF0",
        "Write Protect DF1",
        "Write Protect DF2",
        "Write Protect DF3",
        "Drive Click Sound Vol",
        "Eject All Floppies"
    };
    char tag_buf[16];
    for (int slot = 0; slot < VITA_LIST_ROWS && slot < total_items; slot++) {
        const char *tag = "";
        if (slot == 0) tag = "BACK";
        else if (slot >= 1 && slot <= 4) tag = drive_ptrs[slot - 1][0] ? "INS" : "--";
        else if (slot == 5) { snprintf(tag_buf, sizeof(tag_buf), "%d", mainMenu_drives); tag = tag_buf; }
        else if (slot == 6) { snprintf(tag_buf, sizeof(tag_buf), "%d%%", mainMenu_floppyspeed); tag = tag_buf; }
        else if (slot == 7) tag = "SWAP";
        else if (slot >= 8 && slot <= 11) tag = mainMenu_floppyWriteProtect[slot - 8] ? "RO" : "RW";
        else if (slot == 12) { snprintf(tag_buf, sizeof(tag_buf), "%d%%", mainMenu_diskSoundVolume); tag = tag_buf; }
        else tag = "EJCT";

        char row_txt[96];
        if (slot >= 1 && slot <= 4 && drive_ptrs[slot - 1][0])
            snprintf(row_txt, sizeof(row_txt), "DF%d: %s", slot - 1, get_filename_only(drive_ptrs[slot - 1]));
        else
            snprintf(row_txt, sizeof(row_txt), "%s", labels[slot]);

        vita_draw_vision_row(slot, row_txt, tag, *selected_item == slot, slot == 0, (slot >= 1 && slot <= 4 && drive_ptrs[slot - 1][0]));
    }
    vita_draw_vision_scrollbar(*selected_item, total_items, VITA_LIST_ROWS);

    char spd_str[16];
    snprintf(spd_str, sizeof(spd_str), "%d%%", mainMenu_floppyspeed);
    vita_draw_vision_side_panel(sysinfo, "DF0-3", spd_str, mainMenu_drives > 1 ? "MULTI" : "1 DRV", "ADF", true);

    vita_draw_preview_panel_box("3.5\" FLOPPY DRIVE RACK");
    for (int d = 0; d < 4; d++) {
        float y = VITA_PREVIEW_Y + 52.0f + (float)d * 56.0f;
        bool active = (d < mainMenu_drives);
        bool has = (drive_ptrs[d][0] != '\0');
        vita_draw_rounded_rect_outline(VITA_PREVIEW_X + 16.0f, y, VITA_PREVIEW_W - 32.0f, 44.0f, 0.0f, 1.0f,
            (*selected_item == d + 1) ? VITA_COLOR_CYAN_BRIGHT : (active ? VITA_COLOR_CARD_BORDER : VITA_COLOR_CYAN_DIM));
        vita_draw_badge(VITA_PREVIEW_X + 24.0f, y + 11.0f,
                        d == 0 ? "DF0" : (d == 1 ? "DF1" : (d == 2 ? "DF2" : "DF3")),
                        has ? VITA_COLOR_SUCCESS : RGBA8(24, 44, 70, 255), VITA_COLOR_TEXT_WHITE);
        char fn[64];
        vita_truncate_text(has ? get_filename_only(drive_ptrs[d]) : (active ? "< Empty >" : "< Disabled >"),
                           280.0f, 0.80f, fn, sizeof(fn));
        vita_draw_text(VITA_PREVIEW_X + 86.0f, y + 13.0f, has ? VITA_COLOR_TEXT_WHITE : VITA_COLOR_TEXT_DIM, 0.80f, fn);
        vita_draw_text_right(VITA_PREVIEW_X + VITA_PREVIEW_W - 26.0f, y + 14.0f,
                             mainMenu_floppyWriteProtect[d] ? VITA_COLOR_AMIGA_ORANGE : VITA_COLOR_CYAN, 0.72f,
                             mainMenu_floppyWriteProtect[d] ? "[RO]" : "[RW]");
    }

    if (*selected_item >= 1 && *selected_item <= 4) {
        int d = *selected_item - 1;
        vita_draw_vision_info_line(348.0f, "Drive:", d == 0 ? "DF0 (Internal Boot)" : "External 3.5\" Floppy", VITA_COLOR_CYAN_BRIGHT);
        vita_draw_vision_info_line(372.0f, "Image:", drive_ptrs[d][0] ? drive_ptrs[d] : "No disk inserted", VITA_COLOR_TEXT_WHITE);
        vita_draw_vision_info_line(396.0f, "Protect:", mainMenu_floppyWriteProtect[d] ? "Read-Only Tab Closed" : "Read-Write Enabled", VITA_COLOR_TEXT_WHITE);
    } else {
        vita_draw_vision_info_line(348.0f, "Option:", labels[*selected_item], VITA_COLOR_TEXT_WHITE);
        vita_draw_vision_info_line(372.0f, "Speed:", spd_str, VITA_COLOR_CYAN_BRIGHT);
        vita_draw_vision_info_line(396.0f, "Tip:", "Press (/\\) anytime to boot DF0 floppy cleanly", VITA_COLOR_TEXT_MUTED);
    }
    vita_draw_vision_info_line(420.0f, "Drives:", mainMenu_drives == 1 ? "1 Active" : (mainMenu_drives == 2 ? "2 Active" : "Multi-Drive Active"), VITA_COLOR_TEXT_MUTED);
    vita_draw_info_hints_3(VITA_BTN_CROSS, "Browse / Toggle", VITA_BTN_SQUARE, "Eject", VITA_BTN_TRIANGLE, "Boot Disk");
}

static int s_hdf_mgr_slot = 0;
static HdfInfo s_hdf_mgr_info;
static bool s_hdf_mgr_bootable = false;
static bool s_hdf_mgr_dirty = true;
static char s_hdf_mgr_last_path[512] = "";

static void vita_hdf_mgr_sync(char *hdf_files[4])
{
    const char *p = hdf_files[s_hdf_mgr_slot];
    if (!s_hdf_mgr_dirty && strcmp(s_hdf_mgr_last_path, p) == 0)
        return;
    s_hdf_mgr_dirty = false;
    strncpy(s_hdf_mgr_last_path, p, sizeof(s_hdf_mgr_last_path) - 1);
    s_hdf_mgr_last_path[sizeof(s_hdf_mgr_last_path) - 1] = '\0';
    memset(&s_hdf_mgr_info, 0, sizeof(s_hdf_mgr_info));
    s_hdf_mgr_bootable = false;
    if (p && p[0] != '\0') {
        hdf_analyze(p, &s_hdf_mgr_info);
        s_hdf_mgr_bootable = (hdf_is_bootable(p) != 0);
    }
}

void vita_view_hard_disk(VitaInputState *input, int *selected_item, const VitaSystemInfo *sysinfo)
{
    char *hdf_files[4] = { uae4all_hard_file0, uae4all_hard_file1, uae4all_hard_file2, uae4all_hard_file3 };
    const int total_items = 14;
    int activate = 0, lr_dir = 0, back_btn = 0;
    vita_handle_list_nav(VITA_SCREEN_HARD_DISK, input, selected_item, total_items, 10, &activate, &lr_dir, &back_btn);

    if (back_btn || (activate && *selected_item == 0)) {
        vita_gui_set_screen(VITA_SCREEN_SYSTEM_HUB);
        return;
    }

    if ((input->pressed & SCE_CTRL_SQUARE) && *selected_item >= 1 && *selected_item <= 4) {
        int slot = *selected_item - 1;
        hdf_files[slot][0] = '\0';
        uae4all_hard_file_ro[slot] = 0;
        reset_hdConf();
        gui_update();
        s_hdf_mgr_dirty = true;
    }

    if (activate && *selected_item >= 1 && *selected_item <= 4) {
        int slot = *selected_item - 1;
        char new_hdf[512];
        new_hdf[0] = '\0';
        int res = vita_gui_run_browser(new_hdf, currentDir, 4 + slot);
        input->pressed = 0;
        if (res == 1) {
            copy_drive_path(hdf_files[slot], new_hdf);
            uae4all_hard_file_ro[slot] = 0;
            if (slot == 0) {
                make_hard_file_cfg_line(uae4all_hard_file0);
                mainMenu_bootHD = 2;
                if (!emulating && !vita_try_load_media_config(1))
                    vita_set_launch_media(1);
            }
            reset_hdConf();
            gui_update();
            s_hdf_mgr_slot = slot;
            s_hdf_mgr_dirty = true;
        } else if (res == 2) {
            hdf_files[slot][0] = '\0';
            reset_hdConf();
            gui_update();
            s_hdf_mgr_dirty = true;
        }
    }

    int dir = lr_dir;
    if (activate && *selected_item >= 5) dir = 1;
    if (dir != 0) {
        switch (*selected_item) {
        case 5: case 6: case 7: case 8: {
            int s = *selected_item - 5;
            uae4all_hard_file_ro[s] = 1 - uae4all_hard_file_ro[s];
            reset_hdConf();
            break;
        }
        case 9:
            mainMenu_bootHD = (mainMenu_bootHD + dir + 3) % 3;
            reset_hdConf();
            break;
        case 10:
            if (activate) {
                vita_eject_all_hdf();
                s_hdf_mgr_dirty = true;
            }
            break;
        case 11:
            if (activate) {
                s_hdf_parent_screen = VITA_SCREEN_HARD_DISK;
                vita_gui_set_screen(VITA_SCREEN_HDF_MANAGER);
                return;
            }
            break;
        case 12:
            if (activate) {
                s_hdf_parent_screen = VITA_SCREEN_HARD_DISK;
                vita_gui_set_screen(VITA_SCREEN_HDF_CREATE);
                return;
            }
            break;
        case 13:
            if (activate) {
                if (vita_confirm_eject_for_hard_disk_launch()) {
                    vita_start_action_restart();
                    return;
                }
            }
            break;
        }
    }

    if (*selected_item >= 1 && *selected_item <= 4)
        s_hdf_mgr_slot = *selected_item - 1;
    vita_hdf_mgr_sync(hdf_files);

    vita_draw_vision_frame("HDD");
    const char *boot_names[3] = { "OFF", "HD DIR", "HDF1" };
    const char *labels[14] = {
        "< Back to System Hub",
        "HDF1 Image Slot",
        "HDF2 Image Slot",
        "HDF3 Image Slot",
        "HDF4 Image Slot",
        "HDF1 Read-Only Mode",
        "HDF2 Read-Only Mode",
        "HDF3 Read-Only Mode",
        "HDF4 Read-Only Mode",
        "Hard Disk Boot Mode",
        "Unmount All Hard Drives",
        "Open HDF Inspector & Backups",
        "Create New Blank HDF",
        "Launch Hard Disk Now"
    };

    for (int slot = 0; slot < VITA_LIST_ROWS && slot < total_items; slot++) {
        const char *tag = "";
        if (slot == 0) tag = "BACK";
        else if (slot >= 1 && slot <= 4) tag = hdf_files[slot - 1][0] ? "HDF" : "--";
        else if (slot >= 5 && slot <= 8) tag = uae4all_hard_file_ro[slot - 5] ? "RO" : "RW";
        else if (slot == 9) tag = boot_names[mainMenu_bootHD % 3];
        else if (slot == 10) tag = "EJCT";
        else if (slot == 11 || slot == 12) tag = "TOOL";
        else tag = "BOOT";

        char txt[96];
        if (slot >= 1 && slot <= 4 && hdf_files[slot - 1][0])
            snprintf(txt, sizeof(txt), "HDF%d: %s", slot, get_filename_only(hdf_files[slot - 1]));
        else
            snprintf(txt, sizeof(txt), "%s", labels[slot]);

        vita_draw_vision_row(slot, txt, tag, *selected_item == slot, (slot == 0 || slot >= 11),
                             (slot >= 1 && slot <= 4 && hdf_files[slot - 1][0]));
    }
    vita_draw_vision_scrollbar(*selected_item, total_items, VITA_LIST_ROWS);

    vita_draw_vision_side_panel(sysinfo, "HDF", boot_names[mainMenu_bootHD % 3],
                                s_hdf_mgr_info.valid ? s_hdf_mgr_info.filesystem : "--", "IDE", true);

    vita_draw_preview_panel_box("HARD DISK RACK & GEOMETRY");
    for (int s = 0; s < 4; s++) {
        float y = VITA_PREVIEW_Y + 52.0f + (float)s * 54.0f;
        bool mounted = (hdf_files[s][0] != '\0');
        vita_draw_rounded_rect_outline(VITA_PREVIEW_X + 16.0f, y, VITA_PREVIEW_W - 32.0f, 44.0f, 0.0f, 1.0f,
            (s_hdf_mgr_slot == s) ? VITA_COLOR_CYAN_BRIGHT : VITA_COLOR_CYAN_DIM);
        char hd_tag[8];
        snprintf(hd_tag, sizeof(hd_tag), "HD%d", s + 1);
        vita_draw_badge(VITA_PREVIEW_X + 24.0f, y + 11.0f, hd_tag,
                        mounted ? VITA_COLOR_AMIGA_ORANGE : RGBA8(24, 44, 70, 255), VITA_COLOR_TEXT_WHITE);
        char fn[64];
        vita_truncate_text(mounted ? get_filename_only(hdf_files[s]) : "< Empty >", 285.0f, 0.80f, fn, sizeof(fn));
        vita_draw_text(VITA_PREVIEW_X + 86.0f, y + 13.0f, mounted ? VITA_COLOR_TEXT_WHITE : VITA_COLOR_TEXT_DIM, 0.80f, fn);
        vita_draw_text_right(VITA_PREVIEW_X + VITA_PREVIEW_W - 26.0f, y + 14.0f,
                             uae4all_hard_file_ro[s] ? VITA_COLOR_AMIGA_ORANGE : VITA_COLOR_CYAN, 0.72f,
                             uae4all_hard_file_ro[s] ? "[RO]" : "[RW]");
    }

    if (s_hdf_mgr_info.valid) {
        char geom[96];
        snprintf(geom, sizeof(geom), "FS: %s | RDB: %s | %.1f MB | C/H/S: %d/%d/%d",
                 s_hdf_mgr_info.filesystem, s_hdf_mgr_info.is_rdb ? "Yes" : "No",
                 (double)s_hdf_mgr_info.size / 1048576.0,
                 s_hdf_mgr_info.cylinders, s_hdf_mgr_info.surfaces, s_hdf_mgr_info.sectors_per_track);
        vita_draw_vision_info_line(348.0f, "Selected:", get_filename_only(hdf_files[s_hdf_mgr_slot]), VITA_COLOR_TEXT_WHITE);
        vita_draw_vision_info_line(372.0f, "Geometry:", geom, VITA_COLOR_CYAN_BRIGHT);
        vita_draw_vision_info_line(396.0f, "Bootable:", s_hdf_mgr_bootable ? "Bootable AmigaDOS/RDB" : "Data Volume / Unformatted", VITA_COLOR_TEXT_WHITE);
    } else {
        vita_draw_vision_info_line(348.0f, "Selected:", labels[*selected_item], VITA_COLOR_TEXT_WHITE);
        vita_draw_vision_info_line(372.0f, "Boot Mode:", boot_names[mainMenu_bootHD % 3], VITA_COLOR_CYAN_BRIGHT);
        vita_draw_vision_info_line(396.0f, "WHD Dir:", uae4all_hard_dir[0] ? uae4all_hard_dir : "Not Mounted", VITA_COLOR_TEXT_MUTED);
    }
    vita_draw_vision_info_line(420.0f, "Tip:", "Mount Workbench HDF in HDF1 for classic OS", VITA_COLOR_TEXT_MUTED);
    vita_draw_info_hints_3(VITA_BTN_CROSS, "Select / Browse", VITA_BTN_SQUARE, "Unmount", VITA_BTN_CIRCLE, "Back");
}

void vita_view_hdf_manager(VitaInputState *input, int *selected_item, const VitaSystemInfo *sysinfo)
{
    char *hdf_files[4] = { uae4all_hard_file0, uae4all_hard_file1, uae4all_hard_file2, uae4all_hard_file3 };
    const int total_items = 6;
    int activate = 0, lr_dir = 0, back_btn = 0;
    vita_handle_list_nav(VITA_SCREEN_HDF_MANAGER, input, selected_item, total_items, 5, &activate, &lr_dir, &back_btn);

    if (back_btn || (activate && *selected_item == 0)) {
        vita_gui_set_screen(s_hdf_parent_screen);
        return;
    }

    if (lr_dir != 0 && *selected_item == 1) {
        s_hdf_mgr_slot = (s_hdf_mgr_slot + lr_dir + 4) % 4;
        s_hdf_mgr_dirty = true;
    }

    if (activate) {
        switch (*selected_item) {
        case 1:
            s_hdf_mgr_slot = (s_hdf_mgr_slot + 1) % 4;
            s_hdf_mgr_dirty = true;
            break;
        case 2:
            if (hdf_files[s_hdf_mgr_slot][0] == '\0') {
                vita_show_message_box("HDF Backup", "Mount an HDF image in this slot first.", "OK (X)");
            } else if (vita_show_confirm_box("Backup HDF", "Create backup copy in ux0:/data/amiganexus/backups/ ?", "Backup", "Cancel")) {
                vita_ensure_app_dirs();
                char err[256] = "";
                vita_lib_show_scan_message("Backing up HDF image...");
                int rc = hdf_backup(hdf_files[s_hdf_mgr_slot], "ux0:/data/amiganexus/backups", err, sizeof(err));
                if (rc == 0)
                    vita_show_message_box("Backup Complete", "HDF backup created in ux0:/data/amiganexus/backups/", "OK (X)");
                else
                    vita_show_message_box("Backup Failed", err[0] ? err : "Could not copy HDF file.", "OK (X)");
            }
            break;
        case 3:
            if (hdf_files[s_hdf_mgr_slot][0] != '\0') {
                uae4all_hard_file_ro[s_hdf_mgr_slot] = 1 - uae4all_hard_file_ro[s_hdf_mgr_slot];
                reset_hdConf();
                s_hdf_mgr_dirty = true;
            }
            break;
        case 4:
            if (hdf_files[s_hdf_mgr_slot][0] != '\0' &&
                vita_show_confirm_box("Unmount HDF", "Eject selected HDF slot?", "Unmount", "Cancel")) {
                hdf_files[s_hdf_mgr_slot][0] = '\0';
                uae4all_hard_file_ro[s_hdf_mgr_slot] = 0;
                reset_hdConf();
                gui_update();
                s_hdf_mgr_dirty = true;
            }
            break;
        case 5:
            vita_gui_set_screen(VITA_SCREEN_HDF_CREATE);
            return;
        }
    }

    vita_hdf_mgr_sync(hdf_files);
    vita_draw_vision_frame("HDFMGR");

    char slot_lbl[32];
    snprintf(slot_lbl, sizeof(slot_lbl), "Target Slot: HDF%d", s_hdf_mgr_slot + 1);
    const char *items[6] = {
        "< Back",
        slot_lbl,
        "Backup Active HDF to Storage",
        "Toggle Read-Only Protection",
        "Unmount Selected HDF Slot",
        "Create New Blank HDF..."
    };
    const char *tags[6] = {
        "BACK", "SLOT", "COPY", uae4all_hard_file_ro[s_hdf_mgr_slot] ? "RO" : "RW", "EJCT", "NEW"
    };
    for (int i = 0; i < total_items; i++) {
        vita_draw_vision_row(i, items[i], tags[i], *selected_item == i, i == 0 || i == 5, false);
    }
    vita_draw_vision_scrollbar(*selected_item, total_items, VITA_LIST_ROWS);
    vita_draw_vision_side_panel(sysinfo, "HDFMGR", s_hdf_mgr_info.valid ? "OK" : "--",
                                s_hdf_mgr_info.is_rdb ? "RDB" : "OFS", "DISK", s_hdf_mgr_info.valid != 0);

    vita_draw_preview_panel_box("HDF STRUCTURE INSPECTOR");
    if (s_hdf_mgr_info.valid) {
        float px = VITA_PREVIEW_X + 18.0f;
        float py = VITA_PREVIEW_Y + 56.0f;
        vita_draw_textf(px, py, VITA_COLOR_CYAN_BRIGHT, 0.88f, "File: %s", get_filename_only(hdf_files[s_hdf_mgr_slot]));
        vita_draw_textf(px, py + 28.0f, VITA_COLOR_TEXT_WHITE, 0.84f, "Size: %.2f MB  (%llu blocks @ %d B)",
                        (double)s_hdf_mgr_info.size / 1048576.0, s_hdf_mgr_info.total_blocks, s_hdf_mgr_info.blocksize);
        vita_draw_textf(px, py + 54.0f, VITA_COLOR_TEXT_WHITE, 0.84f, "Geometry: %d Cyl / %d Heads / %d Sec",
                        s_hdf_mgr_info.cylinders, s_hdf_mgr_info.surfaces, s_hdf_mgr_info.sectors_per_track);
        vita_draw_textf(px, py + 80.0f, VITA_COLOR_CYAN, 0.84f, "Filesystem: %s  |  RDB: %s",
                        s_hdf_mgr_info.filesystem, s_hdf_mgr_info.is_rdb ? "Rigid Disk Block" : "Single Partition");
        vita_draw_textf(px, py + 106.0f, s_hdf_mgr_bootable ? VITA_COLOR_SUCCESS : VITA_COLOR_AMIGA_ORANGE,
                        0.84f, "Status: %s", s_hdf_mgr_bootable ? "Bootable Volume" : "Non-Boot / Unformatted");
    } else {
        vita_draw_text_centered(VITA_PREVIEW_X + VITA_PREVIEW_W * 0.5f, VITA_PREVIEW_Y + 140.0f,
                                VITA_COLOR_TEXT_MUTED, 0.90f, "Selected HDF slot is empty");
    }

    vita_draw_vision_info_line(348.0f, "Action:", items[*selected_item], VITA_COLOR_TEXT_WHITE);
    vita_draw_vision_info_line(372.0f, "Path:", hdf_files[s_hdf_mgr_slot][0] ? hdf_files[s_hdf_mgr_slot] : "Empty Slot", VITA_COLOR_TEXT_FOLDER);
    vita_draw_vision_info_line(396.0f, "Backup Dir:", "ux0:/data/amiganexus/backups/", VITA_COLOR_TEXT_MUTED);
    vita_draw_info_hints_3(VITA_BTN_CROSS, "Execute", VITA_BTN_CIRCLE, "Back", VITA_BTN_DPAD, "Slot");
}

void vita_view_hdf_create(VitaInputState *input, int *selected_item, const VitaSystemInfo *sysinfo)
{
    static const unsigned long s_hdf_sizes[6] = { 10, 20, 50, 100, 250, 512 };
    static int s_size_idx = 2;
    static char s_custom_name[64] = "";

    const int total_items = 4;
    int activate = 0, lr_dir = 0, back_btn = 0;
    vita_handle_list_nav(VITA_SCREEN_HDF_CREATE, input, selected_item, total_items, 4, &activate, &lr_dir, &back_btn);

    if (back_btn || (activate && *selected_item == 0)) {
        vita_gui_set_screen(s_hdf_parent_screen);
        return;
    }

    if (lr_dir != 0 && *selected_item == 1) {
        s_size_idx = (s_size_idx + lr_dir + 6) % 6;
    }
    if (activate) {
        if (*selected_item == 1) {
            s_size_idx = (s_size_idx + 1) % 6;
        } else if (*selected_item == 2) {
            char def_name[64];
            if (s_custom_name[0]) strcpy(def_name, s_custom_name);
            else snprintf(def_name, sizeof(def_name), "blank_%luMB", s_hdf_sizes[s_size_idx]);
            char *res = kbdvita_get((char *)"Enter HDF Filename (no extension):", def_name, 48, 0);
            if (res && res[0] != '\0') {
                strncpy(s_custom_name, res, sizeof(s_custom_name) - 1);
                s_custom_name[sizeof(s_custom_name) - 1] = '\0';
            }
        } else if (*selected_item == 3) {
            vita_ensure_app_dirs();
            char out_path[320];
            unsigned long mb = s_hdf_sizes[s_size_idx];
            if (s_custom_name[0]) {
                snprintf(out_path, sizeof(out_path), "ux0:/data/amiganexus/%s.hdf", s_custom_name);
            } else {
                snprintf(out_path, sizeof(out_path), "ux0:/data/amiganexus/blank_%luMB.hdf", mb);
                FILE *chk = fopen(out_path, "rb");
                int n = 1;
                while (chk) {
                    fclose(chk);
                    snprintf(out_path, sizeof(out_path), "ux0:/data/amiganexus/blank_%luMB_%d.hdf", mb, n++);
                    chk = fopen(out_path, "rb");
                }
            }
            char err[256] = "";
            vita_lib_show_scan_message("Allocating blank HDF disk blocks...");
            int rc = hdf_create_blank(out_path, mb, err, sizeof(err));
            if (rc == 0) {
                if (vita_show_confirm_box("HDF Created", "Mount new blank HDF image into HDF1 slot now?", "Mount HDF1", "Done")) {
                    copy_drive_path(uae4all_hard_file0, out_path);
                    uae4all_hard_file_ro[0] = 0;
                    make_hard_file_cfg_line(uae4all_hard_file0);
                    mainMenu_bootHD = 2;
                    reset_hdConf();
                    gui_update();
                    s_hdf_mgr_dirty = true;
                }
                vita_gui_set_screen(VITA_SCREEN_HARD_DISK);
                return;
            } else {
                vita_show_message_box("HDF Creation Failed", err[0] ? err : "Write error.", "OK (X)");
            }
        }
    }

    vita_draw_vision_frame("NEWHDF");
    char sz_str[32];
    snprintf(sz_str, sizeof(sz_str), "Capacity: %lu MB", s_hdf_sizes[s_size_idx]);
    char nm_str[80];
    snprintf(nm_str, sizeof(nm_str), "Name: %s.hdf", s_custom_name[0] ? s_custom_name : "Auto (blank_XXMB)");
    const char *rows[4] = { "< Back", sz_str, nm_str, "[ Create Blank HDF Image ]" };
    char mb_tag[16];
    snprintf(mb_tag, sizeof(mb_tag), "%luM", s_hdf_sizes[s_size_idx]);
    const char *tags[4] = { "BACK", mb_tag, "OSK", "MAKE" };
    for (int i = 0; i < total_items; i++)
        vita_draw_vision_row(i, rows[i], tags[i], *selected_item == i, i == 0 || i == 3, false);
    vita_draw_vision_scrollbar(*selected_item, total_items, VITA_LIST_ROWS);
    vita_draw_vision_side_panel(sysinfo, "NEWHDF", mb_tag, "BLANK", "HDF", true);

    vita_draw_preview_panel_box("BLANK HDF GENERATOR");
    vita_draw_boing_ball_icon(VITA_PREVIEW_X + VITA_PREVIEW_W * 0.5f, VITA_PREVIEW_Y + 110.0f, 36.0f, 0.0f);
    vita_draw_text_centered(VITA_PREVIEW_X + VITA_PREVIEW_W * 0.5f, VITA_PREVIEW_Y + 170.0f,
                            VITA_COLOR_CYAN_BRIGHT, 0.96f, sz_str);
    vita_draw_text_centered(VITA_PREVIEW_X + VITA_PREVIEW_W * 0.5f, VITA_PREVIEW_Y + 200.0f,
                            VITA_COLOR_TEXT_MUTED, 0.80f, "Output: ux0:/data/amiganexus/");

    vita_draw_vision_info_line(348.0f, "Destination:", "ux0:/data/amiganexus/", VITA_COLOR_TEXT_FOLDER);
    vita_draw_vision_info_line(372.0f, "Capacity:", sz_str, VITA_COLOR_CYAN_BRIGHT);
    vita_draw_vision_info_line(396.0f, "Formatting:", "Format inside Workbench HDToolBox/Workbench", VITA_COLOR_TEXT_MUTED);
    vita_draw_info_hints_3(VITA_BTN_CROSS, "Create / Edit", VITA_BTN_CIRCLE, "Back", VITA_BTN_DPAD, "Size");
}

static char s_whd_view_games[256][128];
static int s_whd_view_count = 0;
static int s_whd_vis_indices[256];
static int s_whd_vis_count = 0;
static int s_whd_filter = 0;
static bool s_whd_list_loaded = false;
static bool s_whd_list_dirty = true;
static int s_whd_last_filter = -1;

static void vita_whd_rebuild_view_list(int force_scan)
{
    if (!s_whd_list_loaded || force_scan || s_whd_list_dirty) {
        s_whd_view_count = vita_whdload_list(s_whd_view_games, 256);
        whdload_refresh_meta(1);
        s_whd_list_loaded = true;
        s_whd_list_dirty = false;
        s_whd_last_filter = -1;
    }
    if (s_whd_last_filter != s_whd_filter) {
        s_whd_last_filter = s_whd_filter;
        s_whd_vis_count = 0;
        for (int i = 0; i < s_whd_view_count; i++) {
            if (s_whd_filter == 1 && !whdload_is_favorite(s_whd_view_games[i])) continue;
            if (s_whd_filter == 2 && !whdload_is_recent(s_whd_view_games[i])) continue;
            s_whd_vis_indices[s_whd_vis_count++] = i;
        }
    }
}

static void whdload_install_lha_flow(void)
{
    char lha_path[512];
    lha_path[0] = '\0';
    const char *start = "ux0:/data/amiganexus";
    SceIoStat st;
    if (sceIoGetstat("ux0:/data/amiganexus/roms", &st) >= 0) start = "ux0:/data/amiganexus/roms";
    else if (sceIoGetstat("ux0:/data/uae4all/lha", &st) >= 0) start = "ux0:/data/uae4all/lha";
    else if (sceIoGetstat("ux0:/data/uae4all/roms", &st) >= 0) start = "ux0:/data/uae4all/roms";

    int res = vita_gui_run_browser(lha_path, start, 11);
    if (res == 1 && lha_path[0] != '\0') {
        char installed[512] = "";
        vita_lib_show_scan_message("Extracting .LHA archive to WHDLoad folder...");
        if (vita_whdload_install_lha(lha_path, installed, sizeof(installed))) {
            s_whd_list_dirty = true;
            s_lib_rows_ready = 0;
            vita_whd_rebuild_view_list(1);
            char msg[320];
            snprintf(msg, sizeof(msg), "Installed cleanly:\n%s\n\nLaunch this game right now?", installed);
            if (vita_show_confirm_box("WHDLoad Install Complete", msg, "Launch Now", "Done")) {
                vita_whdload_launch_game(installed, 1);
            }
        } else {
            const char *err = vita_whdload_get_last_error();
            vita_show_message_box("LHA Install Failed", (err && err[0]) ? err : "Archive unpack error.", "OK (X)");
        }
    }
}

void vita_view_whdload(VitaInputState *input, int *selected_item, const VitaSystemInfo *sysinfo)
{
    vita_whd_rebuild_view_list(0);
    const int header_count = 5;
    const int total_items = header_count + s_whd_vis_count;

    int activate = 0, lr_dir = 0, back_btn = 0;
    vita_handle_list_nav(VITA_SCREEN_WHDLOAD, input, selected_item, total_items, 16, &activate, &lr_dir, &back_btn);

    if (back_btn || (activate && *selected_item == 0)) {
        vita_gui_set_screen(VITA_SCREEN_SYSTEM_HUB);
        return;
    }

    if (lr_dir != 0 && *selected_item == 3) {
        s_whd_filter = (s_whd_filter + lr_dir + 3) % 3;
        vita_whd_rebuild_view_list(0);
    }

    if (input->pressed & SCE_CTRL_SQUARE) {
        whdload_install_lha_flow();
        return;
    }
    if (input->pressed & SCE_CTRL_SELECT && *selected_item >= header_count) {
        const char *g = s_whd_view_games[s_whd_vis_indices[*selected_item - header_count]];
        whdload_toggle_favorite(g);
        whdload_refresh_meta(1);
        s_whd_last_filter = -1;
        vita_whd_rebuild_view_list(0);
    }
    if (input->pressed & SCE_CTRL_TRIANGLE) {
        char *args = kbdvita_get((char *)"Global WHDLoad Slave Arguments:", mainMenu_whdload_args, 200, 0);
        if (args) {
            strncpy(mainMenu_whdload_args, args, sizeof(mainMenu_whdload_args) - 1);
            mainMenu_whdload_args[sizeof(mainMenu_whdload_args) - 1] = '\0';
        }
    }

    if (activate) {
        switch (*selected_item) {
        case 1:
            whdload_install_lha_flow();
            return;
        case 2:
            vita_whd_rebuild_view_list(1);
            break;
        case 3:
            s_whd_filter = (s_whd_filter + 1) % 3;
            vita_whd_rebuild_view_list(0);
            break;
        case 4:
            strncpy(uae4all_hard_dir, vita_whdload_root(), 255);
            uae4all_hard_dir[255] = '\0';
            mainMenu_bootHD = 1;
            mainMenu_whdload_game[0] = '\0';
            reset_hdConf();
            gui_update();
            vita_show_message_box("WHDLoad Root Mounted", "Mounted WHDLoad folder as HD Directory.", "OK (X)");
            break;
        default:
            if (*selected_item >= header_count) {
                const char *g = s_whd_view_games[s_whd_vis_indices[*selected_item - header_count]];
                if (!vita_confirm_eject_for_whdload_launch()) return;
                if (!vita_whdload_launch_game(g, 1))
                    vita_show_message_box("WHDLoad Error", "No .slave file found or startup script failed.", "OK (X)");
                return;
            }
            break;
        }
    }

    bool sel_game = (*selected_item >= header_count && (*selected_item - header_count) < s_whd_vis_count);
    const char *sel_name = sel_game ? s_whd_view_games[s_whd_vis_indices[*selected_item - header_count]] : NULL;
    if (sel_name) whdload_cover_load(sel_name, 0);
    else whdload_cover_clear();

    const char *flt_lbls[3] = { "All Installed", "Favourites", "Recent" };
    vita_draw_vision_frame("WHDLOAD");
    int scr = s_scroll_offset[VITA_SCREEN_WHDLOAD];
    for (int slot = 0; slot < VITA_LIST_ROWS; slot++) {
        int i = scr + slot;
        if (i >= total_items) break;
        if (i == 0)      vita_draw_vision_row(slot, "< Back to System Hub", "BACK", *selected_item == i, true, false);
        else if (i == 1) vita_draw_vision_row(slot, "[ Install .LHA Package ]", "LHA", *selected_item == i, true, false);
        else if (i == 2) vita_draw_vision_row(slot, "[ Rescan WHDLoad Dirs ]", "SCAN", *selected_item == i, true, false);
        else if (i == 3) {
            char fl[64];
            snprintf(fl, sizeof(fl), "[ Filter: %s ]", flt_lbls[s_whd_filter]);
            vita_draw_vision_row(slot, fl, "FLT", *selected_item == i, true, false);
        } else if (i == 4) vita_draw_vision_row(slot, "[ Mount WHDLoad Root Dir ]", "DIR", *selected_item == i, true, false);
        else {
            const char *gn = s_whd_view_games[s_whd_vis_indices[i - header_count]];
            bool fav = whdload_is_favorite(gn) != 0;
            vita_draw_vision_row(slot, gn, "WHD", *selected_item == i, false, fav);
        }
    }
    vita_draw_vision_scrollbar(*selected_item, total_items, VITA_LIST_ROWS);

    char mid_b[24];
    snprintf(mid_b, sizeof(mid_b), "%03d/%03d", sel_game ? (*selected_item - header_count + 1) : 0, s_whd_vis_count);
    vita_draw_vision_side_panel(sysinfo, "WHD", mid_b, flt_lbls[s_whd_filter], "AGA", sel_game);

    if (sel_game && s_cover_cache_surf) {
        whdload_blit_cached_cover();
    } else {
        vita_draw_preview_panel_box("WHDLOAD HARD-DISK PACKAGES");
        vita_draw_boing_ball_icon(VITA_PREVIEW_X + VITA_PREVIEW_W * 0.5f, VITA_PREVIEW_Y + 110.0f, 36.0f, 0.0f);
        vita_draw_text_centered(VITA_PREVIEW_X + VITA_PREVIEW_W * 0.5f, VITA_PREVIEW_Y + 170.0f,
                                VITA_COLOR_CYAN_BRIGHT, 0.92f, sel_name ? sel_name : "WHDLoad Manager");
        vita_draw_text_centered(VITA_PREVIEW_X + VITA_PREVIEW_W * 0.5f, VITA_PREVIEW_Y + 198.0f,
                                VITA_COLOR_TEXT_MUTED, 0.78f, "Fast 68020 + Auto Kickstart + Preload");
    }

    vita_draw_vision_info_line(348.0f, "Package:", sel_name ? sel_name : "WHDLoad Control", VITA_COLOR_TEXT_WHITE);
    vita_draw_vision_info_line(372.0f, "Root:", sel_name ? vita_whdload_game_root(sel_name) : vita_whdload_root(), VITA_COLOR_TEXT_FOLDER);
    vita_draw_vision_info_line(396.0f, "Args:", mainMenu_whdload_args[0] ? mainMenu_whdload_args : "Default (Preload)", VITA_COLOR_CYAN_BRIGHT);
    vita_draw_vision_info_line(420.0f, "Installed:", s_whd_view_count ? "Dual-Path Indexed (AmigaNexus + UAE4All)" : "None found", VITA_COLOR_TEXT_MUTED);
    vita_draw_info_hints_3(VITA_BTN_CROSS, "Launch", VITA_BTN_SQUARE, "Install LHA", VITA_BTN_TRIANGLE, "Args (OSK)");
}

void vita_view_cd32(VitaInputState *input, int *selected_item, const VitaSystemInfo *sysinfo)
{
    const int total_items = 12;
    int activate = 0, lr_dir = 0, back_btn = 0;
    vita_handle_list_nav(VITA_SCREEN_CD32, input, selected_item, total_items, 10, &activate, &lr_dir, &back_btn);

    if (back_btn || (activate && *selected_item == 0)) {
        vita_gui_set_screen(VITA_SCREEN_SYSTEM_HUB);
        return;
    }

    if ((input->pressed & SCE_CTRL_SQUARE) && *selected_item == 1) {
        cdrom_close_image();
        cdrom_audio_stop();
        gui_update();
    }

    if (activate) {
        switch (*selected_item) {
        case 1: {
            char new_cd[512];
            new_cd[0] = '\0';
            int res = vita_gui_run_browser(new_cd, currentDir, 8);
            input->pressed = 0;
            if (res == 1 && new_cd[0] != '\0') {
                if (!cdrom_open_image(new_cd)) {
                    vita_show_message_box("CD32 Error", "Failed to mount ISO/CUE/CHD image.", "OK (X)");
                } else {
                    vita_eject_all_hdf();
                    mainMenu_bootHD = 0;
                    reset_hdConf();
                    mainMenu_whdload_game[0] = '\0';
                    vita_eject_all_floppies();
                    if (!emulating && !vita_try_load_media_config(3))
                        vita_set_launch_media(3);
                    gui_update();
                }
            } else if (res == 2) {
                cdrom_close_image();
                cdrom_audio_stop();
                gui_update();
            }
            break;
        }
        case 2:
            ApplyCd32Profile();
            bReloadKickstart = 1;
            if (vita_set_kickstart(6, 1))
                vita_show_message_box("CD32 Profile Applied", "CD32 Extended ROM & Akiko chipset active.", "OK (X)");
            else
                vita_show_kickstart_missing_box("CD32 requires kick40060.CD32 + kick40060.CD32.ext", "ux0:/data/amiganexus/kickstarts/", 4);
            break;
        case 3:
            mainMenu_cd32Remap = 1 - mainMenu_cd32Remap;
            break;
        case 11:
            if (vita_show_confirm_box("Clear CD32 NVRAM", "Reset all saved CD32 console progress?", "Reset", "Cancel")) {
                remove("ux0:/data/amiganexus/saves/cd32.nvram");
                remove("ux0:/data/uae4all/saves/cd32.nvram");
                vita_show_message_box("NVRAM Cleared", "CD32 non-volatile memory erased.", "OK (X)");
            }
            break;
        }
    }

    int dir = lr_dir;
    if (activate && *selected_item >= 4 && *selected_item <= 10) dir = 1;
    if (dir != 0) {
        if (*selected_item == 3) {
            mainMenu_cd32Remap = 1 - mainMenu_cd32Remap;
        } else if (*selected_item >= 4 && *selected_item <= 10) {
            int btn = *selected_item - 4;
            mainMenu_cd32Map[btn] = vita_cd32_cycle_source(mainMenu_cd32Map[btn], dir);
            mainMenu_cd32Remap = 1;
        }
    }

    if (input->pressed & SCE_CTRL_TRIANGLE) {
        if (cdrom_is_inserted) {
            vita_eject_all_hdf();
            vita_eject_all_floppies();
            mainMenu_bootHD = 0;
            reset_hdConf();
            if (!vita_try_load_media_config(3)) vita_set_launch_media(3);
            vita_start_action_restart();
            return;
        }
    }

    vita_draw_vision_frame("CD32");
    const char *labels[12] = {
        "< Back to System Hub",
        "Insert CD32 Image",
        "Apply CD32 Hardware Profile",
        "Enable Custom CD32 Pad Map",
        "CD32 RED Button (Fire 1)",
        "CD32 BLUE Button (Fire 2)",
        "CD32 GREEN Button",
        "CD32 YELLOW Button",
        "CD32 REWIND Trigger",
        "CD32 FORWARD Trigger",
        "CD32 PLAY / PAUSE",
        "Clear CD32 NVRAM"
    };
    for (int i = 0; i < total_items; i++) {
        const char *tag = "";
        char txt[96];
        snprintf(txt, sizeof(txt), "%s", labels[i]);
        if (i == 0) tag = "BACK";
        else if (i == 1) {
            tag = cdrom_is_inserted ? "DISC" : "--";
            if (cdrom_is_inserted)
                snprintf(txt, sizeof(txt), "CD: %s", get_filename_only(current_cd_image));
        } else if (i == 2) tag = "SPEC";
        else if (i == 3) tag = mainMenu_cd32Remap ? "ON" : "OFF";
        else if (i >= 4 && i <= 10) tag = vita_cd32_source_name(mainMenu_cd32Map[i - 4]);
        else tag = "CLR";

        vita_draw_vision_row(i, txt, tag, *selected_item == i, i <= 2, (i == 1 && cdrom_is_inserted));
    }
    vita_draw_vision_scrollbar(*selected_item, total_items, VITA_LIST_ROWS);
    vita_draw_vision_side_panel(sysinfo, "CD32", cdrom_is_inserted ? "IN" : "--",
                                vita_kickstart_available(6) ? "ROM+" : "NO ROM", "AKIKO", true);

    vita_draw_preview_panel_box("AMIGA CD32 OPTICAL UNIT");
    float px = VITA_PREVIEW_X + 18.0f;
    float py = VITA_PREVIEW_Y + 56.0f;
    vita_draw_textf(px, py, VITA_COLOR_CYAN_BRIGHT, 0.88f, "Disc: %s",
                    cdrom_is_inserted ? get_filename_only(current_cd_image) : "< No Optical Disc Inserted >");
    vita_draw_textf(px, py + 28.0f, vita_kickstart_available(6) ? VITA_COLOR_SUCCESS : VITA_COLOR_AMIGA_RED, 0.84f,
                    "CD32 ROM + Ext: %s", vita_kickstart_available(6) ? "Verified (kick40060)" : "Missing ROM/Extended ROM");
    vita_draw_textf(px, py + 58.0f, VITA_COLOR_TEXT_WHITE, 0.82f, "RED: %-10s  BLUE: %-10s",
                    vita_cd32_source_name(mainMenu_cd32Map[0]), vita_cd32_source_name(mainMenu_cd32Map[1]));
    vita_draw_textf(px, py + 84.0f, VITA_COLOR_TEXT_WHITE, 0.82f, "GRN: %-10s  YLW:  %-10s",
                    vita_cd32_source_name(mainMenu_cd32Map[2]), vita_cd32_source_name(mainMenu_cd32Map[3]));
    vita_draw_textf(px, py + 110.0f, VITA_COLOR_TEXT_WHITE, 0.82f, "REW: %-10s  FWD:  %-10s",
                    vita_cd32_source_name(mainMenu_cd32Map[4]), vita_cd32_source_name(mainMenu_cd32Map[5]));
    vita_draw_textf(px, py + 136.0f, VITA_COLOR_TEXT_WHITE, 0.82f, "PLY: %-10s",
                    vita_cd32_source_name(mainMenu_cd32Map[6]));

    vita_draw_vision_info_line(348.0f, "Drive:", cdrom_is_inserted ? current_cd_image : "Empty Optical Bay", VITA_COLOR_TEXT_WHITE);
    vita_draw_vision_info_line(372.0f, "Formats:", "CHD / CUE+BIN / ISO / M3U / NRG", VITA_COLOR_CYAN_BRIGHT);
    vita_draw_vision_info_line(396.0f, "Custom Pad:", mainMenu_cd32Remap ? "Active" : "Standard Vita Mapping", VITA_COLOR_TEXT_MUTED);
    vita_draw_info_hints_3(VITA_BTN_CROSS, "Browse / Set", VITA_BTN_SQUARE, "Eject Disc", VITA_BTN_TRIANGLE, "Boot CD32");
}

void vita_view_hardware(VitaInputState *input, int *selected_item, const VitaSystemInfo *sysinfo)
{
    const int total_items = 16;
    int activate = 0, lr_dir = 0, back_btn = 0;
    vita_handle_list_nav(VITA_SCREEN_HARDWARE, input, selected_item, total_items, 10, &activate, &lr_dir, &back_btn);

    if (back_btn || (activate && *selected_item == 0)) {
        vita_gui_set_screen(VITA_SCREEN_SYSTEM_HUB);
        return;
    }

    if ((input->pressed & SCE_CTRL_SQUARE) && *selected_item == 1) {
        char new_rom[512] = "";
        int res = vita_gui_run_browser(new_rom, "ux0:/data/amiganexus", 12);
        input->pressed = 0;
        if (res == 1 && new_rom[0] != '\0') {
            strncpy(custom_kickrom, new_rom, sizeof(custom_kickrom) - 1);
            custom_kickrom[sizeof(custom_kickrom) - 1] = '\0';
            kickstart = 4;
            bReloadKickstart = 1;
            vita_set_kickstart(4, 1);
            vita_mark_config_preserved();
        }
        return;
    }

    int dir = lr_dir;
    if (activate && *selected_item > 0) dir = 1;
    if (dir != 0) {
        switch (*selected_item) {
        case 1:
            kickstart = (kickstart + dir + KICKSTART_ROM_COUNT) % KICKSTART_ROM_COUNT;
            bReloadKickstart = 1;
            vita_set_kickstart(kickstart, 1);
            break;
        case 2:
            mainMenu_CPU_model = (mainMenu_CPU_model + dir + 2) % 2;
            bReloadKickstart = 1;
            UpdateCPUModelSettings();
            break;
        case 3:
            mainMenu_CPU_speed = (mainMenu_CPU_speed + dir + 4) % 4;
            break;
        case 4: {
            int cs = (mainMenu_chipset & 0x00ff);
            cs = (cs + dir + 3) % 3;
            mainMenu_chipset = (mainMenu_chipset & 0xff00) | cs;
            bReloadKickstart = 1;
            UpdateChipsetSettings();
            break;
        }
        case 5: {
            int blit = (mainMenu_chipset & 0xff00) >> 8;
            blit = (blit + dir + 3) % 3;
            mainMenu_chipset = (mainMenu_chipset & 0x00ff) | (blit << 8);
            UpdateChipsetSettings();
            break;
        }
        case 6:
            mainMenu_cycleExact = 1 - mainMenu_cycleExact;
            UpdateChipsetSettings();
            break;
        case 7:
            mainMenu_spriteCollisions = 1 - mainMenu_spriteCollisions;
            break;
        case 8:
            mainMenu_chipMemory = (mainMenu_chipMemory + dir + 4) % 4;
            bReloadKickstart = 1;
            UpdateMemorySettings();
            break;
        case 9:
            mainMenu_fastMemory = (mainMenu_fastMemory + dir + 5) % 5;
            bReloadKickstart = 1;
            UpdateMemorySettings();
            break;
        case 10:
            mainMenu_slowMemory = (mainMenu_slowMemory + dir + 4) % 4;
            bReloadKickstart = 1;
            UpdateMemorySettings();
            break;
        case 11: {
            int si = !mainMenu_sound ? 0 : (sound_rate == 22050 ? 1 : (sound_rate == 48000 ? 3 : 2));
            si = (si + dir + 4) % 4;
            if (si == 0) mainMenu_sound = 0;
            else {
                mainMenu_sound = 1;
                sound_rate = (si == 1) ? 22050 : (si == 3 ? 48000 : 44100);
            }
            getChanges();
            break;
        }
        case 12:
            mainMenu_soundStereo = 1 - mainMenu_soundStereo;
            getChanges();
            break;
        case 13:
            mainMenu_soundStereoSep = (mainMenu_soundStereoSep + dir + 4) % 4;
            getChanges();
            break;
        case 14:
            mainMenu_midiSynth = 1 - mainMenu_midiSynth;
            midi_synth_set_enabled(mainMenu_midiSynth);
            break;
        case 15:
            mainMenu_vitaCpuProfile = 1 - mainMenu_vitaCpuProfile;
            vita_apply_cpu_clock();
            break;
        }
        if (*selected_item >= 1 && *selected_item <= 10)
            vita_mark_config_preserved();
    }

    static const char *ks_short[KICKSTART_ROM_COUNT] = {
        "KS 1.2", "KS 1.3", "KS 2.04", "KS 3.1", "CUSTOM", "AROS", "CD32",
        "1.1 NT", "1.1 PL", "A500 1.2", "A500 2.0", "A600 2.05", "A600 3.1",
        "A12 3.0", "A12 3.1", "A40 3.0", "A40 3.1", "CDTV 1.3"
    };
    static const char *cpu_spd[4] = { "7 MHz", "14 MHz", "28 MHz", "56 MHz" };
    static const char *cs_names[3] = { "OCS", "ECS", "AGA" };
    static const char *blit_names[3] = { "NORM", "FAST", "IMP" };
    static const char *chip_names[4] = { "512K", "1 MB", "2 MB", "NONE" };
    static const char *fast_names[5] = { "NONE", "1 MB", "2 MB", "4 MB", "8 MB" };
    static const char *slow_names[4] = { "NONE", "512K", "1 MB", "1.5M" };

    int cs_i = mainMenu_chipset & 3; if (cs_i > 2) cs_i = 0;
    int bl_i = (mainMenu_chipset >> 8) & 3; if (bl_i > 2) bl_i = 0;

    const char *labels[16] = {
        "< Back to System Hub",
        "Kickstart ROM ([]: Browse)",
        "CPU Architecture",
        "CPU Clock Speed",
        "Amiga Chipset",
        "Blitter Timing",
        "Cycle-Exact Emulation",
        "Sprite Collisions",
        "Chip RAM",
        "Fast RAM (Zorro)",
        "Slow / Trapdoor RAM",
        "Audio Sample Rate",
        "Audio Output Mode",
        "Stereo Separation",
        "Serial MIDI Synth",
        "PS Vita CPU Clock"
    };
    char snd_t[16], sep_t[16];
    snprintf(snd_t, sizeof(snd_t), "%s", !mainMenu_sound ? "MUTE" : (sound_rate == 22050 ? "22K" : (sound_rate == 48000 ? "48K" : "44K")));
    snprintf(sep_t, sizeof(sep_t), "%d%%", (mainMenu_soundStereoSep + 1) * 25);

    const char *tags[16] = {
        "BACK", ks_short[kickstart % KICKSTART_ROM_COUNT],
        mainMenu_CPU_model ? "020" : "000", cpu_spd[mainMenu_CPU_speed % 4],
        cs_names[cs_i], blit_names[bl_i], mainMenu_cycleExact ? "ON" : "OFF",
        mainMenu_spriteCollisions ? "ON" : "OFF",
        chip_names[mainMenu_chipMemory % 4], fast_names[mainMenu_fastMemory % 5],
        slow_names[mainMenu_slowMemory % 4], snd_t,
        mainMenu_soundStereo ? "STER" : "MONO", sep_t,
        mainMenu_midiSynth ? "ON" : "OFF", mainMenu_vitaCpuProfile ? "333M" : "444M"
    };

    vita_draw_vision_frame("HARDWARE");
    for (int slot = 0; slot < VITA_LIST_ROWS && slot < total_items; slot++) {
        vita_draw_vision_row(slot, labels[slot], tags[slot], *selected_item == slot, slot == 0, false);
    }
    vita_draw_vision_scrollbar(*selected_item, total_items, VITA_LIST_ROWS);
    vita_draw_vision_side_panel(sysinfo, cs_names[cs_i], cpu_spd[mainMenu_CPU_speed % 4],
                                chip_names[mainMenu_chipMemory % 4], fast_names[mainMenu_fastMemory % 5], true);

    vita_draw_preview_panel_box("HARDWARE MATRIX");
    float px = VITA_PREVIEW_X + 18.0f;
    float py = VITA_PREVIEW_Y + 56.0f;
    vita_draw_textf(px, py, VITA_COLOR_CYAN_BRIGHT, 0.88f, "Kickstart: %s (%s)",
                    kickstarts_rom_names[kickstart % KICKSTART_ROM_COUNT],
                    vita_kickstart_ready() ? "OK" : "MISSING");
    vita_draw_textf(px, py + 28.0f, VITA_COLOR_TEXT_WHITE, 0.84f, "Processor: %s @ %s  |  Cycle-Exact: %s",
                    mainMenu_CPU_model ? "MC68020" : "MC68000", cpu_spd[mainMenu_CPU_speed % 4],
                    mainMenu_cycleExact ? "Yes" : "No");
    vita_draw_textf(px, py + 54.0f, VITA_COLOR_TEXT_WHITE, 0.84f, "Graphics: %s Chipset  |  Blitter: %s",
                    cs_names[cs_i], blit_names[bl_i]);
    vita_draw_textf(px, py + 80.0f, VITA_COLOR_CYAN, 0.84f, "Memory: %s Chip + %s Slow + %s Fast",
                    chip_names[mainMenu_chipMemory % 4], slow_names[mainMenu_slowMemory % 4], fast_names[mainMenu_fastMemory % 5]);
    vita_draw_textf(px, py + 106.0f, VITA_COLOR_TEXT_MUTED, 0.82f, "Audio: %s %s (Sep %s)  |  MIDI: %s",
                    snd_t, mainMenu_soundStereo ? "Stereo" : "Mono", sep_t, mainMenu_midiSynth ? "ON" : "OFF");

    vita_draw_vision_info_line(348.0f, "Parameter:", labels[*selected_item], VITA_COLOR_TEXT_WHITE);
    vita_draw_vision_info_line(372.0f, "Setting:", tags[*selected_item], VITA_COLOR_CYAN_BRIGHT);
    vita_draw_vision_info_line(396.0f, "ROM File:", romfile[0] ? romfile : "Not located", VITA_COLOR_TEXT_FOLDER);
    vita_draw_vision_info_line(420.0f, "Vita Clock:", mainMenu_vitaCpuProfile ? "333 MHz Power-Saving" : "444 MHz Full Speed", VITA_COLOR_TEXT_MUTED);
    vita_draw_info_hints_3(VITA_BTN_DPAD, "Cycle", VITA_BTN_SQUARE, "Browse ROM", VITA_BTN_CIRCLE, "Back");
}

void vita_view_display(VitaInputState *input, int *selected_item, const VitaSystemInfo *sysinfo)
{
    const int total_items = 16;
    int activate = 0, lr_dir = 0, back_btn = 0;
    vita_handle_list_nav(VITA_SCREEN_DISPLAY, input, selected_item, total_items, 10, &activate, &lr_dir, &back_btn);

    if (back_btn || (activate && *selected_item == 0)) {
        vita_gui_set_screen(VITA_SCREEN_SYSTEM_HUB);
        return;
    }

    int dir = lr_dir;
    if (activate && *selected_item > 0) dir = 1;
    if (dir != 0) {
        switch (*selected_item) {
        case 1:
            mainMenu_displayAuto = 1 - mainMenu_displayAuto;
            break;
        case 2:
            mainMenu_shader = vita_shader_cycle(mainMenu_shader, dir);
            break;
        case 3:
            mainMenu_vitaCrtCurvature = 1 - mainMenu_vitaCrtCurvature;
            vita_crt_curvature_save();
            break;
        case 4:
            mainMenu_scanlines = 1 - mainMenu_scanlines;
            break;
        case 5:
            mainMenu_ntsc = 1 - mainMenu_ntsc;
            break;
        case 6:
            mainMenu_showStatus = (mainMenu_showStatus + dir + 4) % 4;
            break;
        case 7:
            mainMenu_frameskip += dir;
            if (mainMenu_frameskip < 0) mainMenu_frameskip = 8;
            if (mainMenu_frameskip > 8) mainMenu_frameskip = 0;
            break;
        case 8:
            if (!mainMenu_displayAuto) {
                int wg = (presetModeId / 10 + dir + 6) % 6;
                int hm = presetModeId % 10;
                SetPresetMode(wg * 10 + hm);
            }
            break;
        case 9:
            if (!mainMenu_displayAuto) {
                int wg = (presetModeId / 10) * 10;
                int hm = (presetModeId % 10 + dir + 9) % 9;
                SetPresetMode(wg + hm);
            }
            break;
        case 10:
            if (!mainMenu_displayAuto) mainMenu_autoCrop = 1 - mainMenu_autoCrop;
            break;
        case 11:
            mainMenu_cutLeft += dir * 2;
            if (mainMenu_cutLeft < 0) mainMenu_cutLeft = 0;
            if (mainMenu_cutLeft > 100) mainMenu_cutLeft = 100;
            break;
        case 12:
            mainMenu_cutRight += dir * 2;
            if (mainMenu_cutRight < 0) mainMenu_cutRight = 0;
            if (mainMenu_cutRight > 100) mainMenu_cutRight = 100;
            break;
        case 13:
            if (!mainMenu_displayAuto) {
                moveY += dir * 2;
                if (moveY < -40) moveY = -40;
                if (moveY > 128) moveY = 128;
            }
            break;
        case 14:
            if (!mainMenu_displayAuto) {
                mainMenu_screenOffsetX += dir * 8;
                if (mainMenu_screenOffsetX < -128) mainMenu_screenOffsetX = -128;
                if (mainMenu_screenOffsetX > 128) mainMenu_screenOffsetX = 128;
            }
            break;
        case 15:
            if (!mainMenu_displayAuto) {
                mainMenu_screenOffsetY += dir * 8;
                if (mainMenu_screenOffsetY < -128) mainMenu_screenOffsetY = -128;
                if (mainMenu_screenOffsetY > 128) mainMenu_screenOffsetY = 128;
            }
            break;
        }
        getChanges();
    }

    if (input->pressed & SCE_CTRL_SQUARE) {
        update_display();
        vita_show_message_box("Display Updated", "Framebuffer scaling and shader settings applied.", "OK (X)");
    }

    static const char *status_short[4] = { "BOT", "TOP", "OFF", "VERT" };
    static const char *w_labels[6] = { "320", "640", "352", "704", "384", "768" };
    static const char *labels[16] = {
        "< Back to System Hub",
        "Auto Display Scaling",
        "GPU Scaling Shader",
        "CRT Curvature Geometry",
        "Overlay Scanlines",
        "Video Standard",
        "On-Screen Drive LEDs",
        "Frame Skip",
        "Preset Width",
        "Preset Height Mode",
        "Auto Crop Black Borders",
        "Crop Left Margin",
        "Crop Right Margin",
        "Amiga Y Start Offset",
        "Screen Center X Offset",
        "Screen Center Y Offset"
    };

    char fs_t[12], cl_t[12], cr_t[12], my_t[12], ox_t[12], oy_t[12], ph_t[12];
    snprintf(fs_t, sizeof(fs_t), "%d", mainMenu_frameskip);
    snprintf(cl_t, sizeof(cl_t), "%d", mainMenu_cutLeft);
    snprintf(cr_t, sizeof(cr_t), "%d", mainMenu_cutRight);
    snprintf(my_t, sizeof(my_t), "%d", moveY);
    snprintf(ox_t, sizeof(ox_t), "%d", mainMenu_screenOffsetX);
    snprintf(oy_t, sizeof(oy_t), "%d", mainMenu_screenOffsetY);
    snprintf(ph_t, sizeof(ph_t), "H%d", presetModeId % 10);

    const char *tags[16] = {
        "BACK", mainMenu_displayAuto ? "AUTO" : "MAN", "SHDR",
        mainMenu_vitaCrtCurvature ? "ON" : "OFF", mainMenu_scanlines ? "ON" : "OFF",
        mainMenu_ntsc ? "NTSC" : "PAL", status_short[mainMenu_showStatus % 4],
        fs_t, mainMenu_displayAuto ? "AUTO" : w_labels[(presetModeId / 10) % 6],
        mainMenu_displayAuto ? "AUTO" : ph_t, mainMenu_autoCrop ? "ON" : "OFF",
        cl_t, cr_t, my_t, ox_t, oy_t
    };

    vita_draw_vision_frame("DISPLAY");
    for (int slot = 0; slot < VITA_LIST_ROWS && slot < total_items; slot++) {
        vita_draw_vision_row(slot, labels[slot], tags[slot], *selected_item == slot, slot == 0, false);
    }
    vita_draw_vision_scrollbar(*selected_item, total_items, VITA_LIST_ROWS);
    vita_draw_vision_side_panel(sysinfo, mainMenu_ntsc ? "NTSC" : "PAL",
                                mainMenu_vitaCrtCurvature ? "CRT" : "FLAT",
                                mainMenu_displayAuto ? "AUTO" : "MAN", "SHDR", true);

    vita_draw_preview_panel_box("VIDEO & SHADER PIPELINE");
    float px = VITA_PREVIEW_X + 18.0f;
    float py = VITA_PREVIEW_Y + 56.0f;
    vita_draw_textf(px, py, VITA_COLOR_CYAN_BRIGHT, 0.88f, "Shader: %s", vita_shader_label(mainMenu_shader));
    vita_draw_textf(px, py + 28.0f, VITA_COLOR_TEXT_WHITE, 0.84f, "Timing: %s  |  CRT Curve: %s  |  Scanlines: %s",
                    mainMenu_ntsc ? "NTSC 60Hz" : "PAL 50Hz",
                    mainMenu_vitaCrtCurvature ? "Enabled" : "Off",
                    mainMenu_scanlines ? "Enabled" : "Off");
    vita_draw_textf(px, py + 54.0f, VITA_COLOR_TEXT_WHITE, 0.84f, "Scaling: %s  |  Crop L/R: %d / %d  |  Frameskip: %d",
                    mainMenu_displayAuto ? "Automatic Fit" : "Manual Geometry",
                    mainMenu_cutLeft, mainMenu_cutRight, mainMenu_frameskip);
    vita_draw_textf(px, py + 80.0f, VITA_COLOR_TEXT_MUTED, 0.82f, "Drive LEDs: %s  |  Offsets X/Y: %d, %d",
                    status_short[mainMenu_showStatus % 4], mainMenu_screenOffsetX, mainMenu_screenOffsetY);

    vita_draw_vision_info_line(348.0f, "Option:", labels[*selected_item], VITA_COLOR_TEXT_WHITE);
    vita_draw_vision_info_line(372.0f, "Active Shader:", vita_shader_label(mainMenu_shader), VITA_COLOR_CYAN_BRIGHT);
    vita_draw_vision_info_line(396.0f, "Note:", "Disable Auto Display Scaling to tune width/height", VITA_COLOR_TEXT_MUTED);
    vita_draw_info_hints_3(VITA_BTN_DPAD, "Adjust", VITA_BTN_SQUARE, "Apply Display", VITA_BTN_CIRCLE, "Back");
}

void vita_view_controls(VitaInputState *input, int *selected_item, const VitaSystemInfo *sysinfo)
{
    static const int s_mouse_mult_table[] = { 25, 50, 75, 100, 125, 150, 200, 300, 400 };
    static const int s_num_mouse_mults = 9;

    const int total_items = 20;
    int activate = 0, lr_dir = 0, back_btn = 0;
    vita_handle_list_nav(VITA_SCREEN_CONTROLS, input, selected_item, total_items, 10, &activate, &lr_dir, &back_btn);

    if (back_btn || (activate && *selected_item == 0)) {
        vita_gui_set_screen(VITA_SCREEN_SYSTEM_HUB);
        return;
    }

    int dir = lr_dir;
    if (activate && *selected_item > 0) dir = 1;

    if (activate) {
        switch (*selected_item) {
        case 1:
            vita_gui_set_screen(VITA_SCREEN_CUSTOM_REMAP);
            return;
        case 16: {
            char rp[300];
            vita_remap_build_path(rp, sizeof(rp), 0);
            if (rp[0] == '\0') vita_show_message_box("Save Remap", "Load a game before saving a per-game remap.", "OK (X)");
            else if (vita_remap_save_to_path(rp, NULL, 1)) vita_show_message_box("Remap Saved", rp, "OK (X)");
            return;
        }
        case 17:
            vita_remap_save_as();
            return;
        case 18:
            if (vita_remap_browse_and_load() == 1)
                vita_show_message_box("Remap Loaded", s_active_remap_name[0] ? s_active_remap_name : "Profile loaded", "OK (X)");
            return;
        case 19:
            vita_remap_browse_and_delete();
            return;
        }
    }

    if (dir != 0 && *selected_item >= 2 && *selected_item <= 15) {
        switch (*selected_item) {
        case 2:  mainMenu_joyPort = (mainMenu_joyPort == 1) ? 2 : 1; break;
        case 3:  mainMenu_mouseEmulation = 1 - mainMenu_mouseEmulation; break;
        case 4:  mainMenu_leftStickMouse = 1 - mainMenu_leftStickMouse; break;
        case 5: {
            int cur = 3;
            for (int m = 0; m < s_num_mouse_mults; m++) if (s_mouse_mult_table[m] == mainMenu_mouseMultiplier) cur = m;
            mainMenu_mouseMultiplier = s_mouse_mult_table[(cur + dir + s_num_mouse_mults) % s_num_mouse_mults];
            break;
        }
        case 6:  mainMenu_rightStickAction = (mainMenu_rightStickAction + dir + 3) % 3; break;
        case 7:  mainMenu_touchControls = (mainMenu_touchControls + dir + 3) % 3; break;
        case 8:  mainMenu_vkbdLanguage = (mainMenu_vkbdLanguage + dir + 4) % 4; vkbd_quit(); vkbd_init(); break;
        case 9:  mainMenu_vkbdStyle = (mainMenu_vkbdStyle + dir + 4) % 4; vkbd_quit(); vkbd_init(); break;
        case 10: mainMenu_vkbdTransparency = (mainMenu_vkbdTransparency + dir + 4) % 4; vkbd_quit(); vkbd_init(); break;
        case 11: mainMenu_vkbdPosition = (mainMenu_vkbdPosition + dir + 3) % 3; vkbd_quit(); vkbd_init(); break;
        case 12:
            mainMenu_autofire = (mainMenu_autofire + dir + 4) % 4;
            if (mainMenu_autofire == 1) mainMenu_autofireRate = 12;
            else if (mainMenu_autofire == 2) mainMenu_autofireRate = 8;
            else if (mainMenu_autofire == 3) mainMenu_autofireRate = 4;
            switch_autofire = (mainMenu_autofire > 0);
            break;
        case 13: mainMenu_autofireMode = 1 - mainMenu_autofireMode; break;
        case 14: mainMenu_pinballMode = (mainMenu_pinballMode + dir + 3) % 3; break;
        case 15:
            mainMenu_deadZone += dir * 500;
            if (mainMenu_deadZone < 0) mainMenu_deadZone = 0;
            if (mainMenu_deadZone > 8000) mainMenu_deadZone = 8000;
            break;
        }
    }
    if (input->pressed & SCE_CTRL_SQUARE) {
        mainMenu_autoLoadRemap = 1 - mainMenu_autoLoadRemap;
    }

    const char *labels[20] = {
        "< Back to System Hub",
        "[ Custom Controls & 4-Pad Remap ]",
        "Primary Joyport Mode",
        "Mouse Cursor Mode",
        "Left Analog as Mouse",
        "Mouse Sensitivity",
        "Right Analog Action",
        "Touchscreen Control Mode",
        "Virtual Keyboard Layout",
        "Virtual Keyboard Theme",
        "Virtual Keyboard Opacity",
        "Virtual Keyboard Position",
        "Autofire Rate",
        "Autofire Method",
        "Pinball Flipper Triggers",
        "Analog Stick Deadzone",
        "[ Save Remap for Active Game ]",
        "[ Save Remap Profile As... ]",
        "[ Load Remap Profile... ]",
        "[ Delete Remap Profile... ]"
    };

    char mm_t[12], dz_t[12], rs_t[12];
    snprintf(mm_t, sizeof(mm_t), "%d%%", mainMenu_mouseMultiplier);
    snprintf(dz_t, sizeof(dz_t), "%d", mainMenu_deadZone);
    static const char *rs_lbls[3] = { "OFF", "JOY2", "KEYS" };
    snprintf(rs_t, sizeof(rs_t), "%s", rs_lbls[mainMenu_rightStickAction % 3]);
    static const char *tch_lbls[3] = { "OFF", "DIR", "PAD" };
    static const char *lang_l[4] = { "US", "UK", "DE", "FR" };
    static const char *af_l[4] = { "OFF", "SLOW", "MED", "FAST" };
    static const char *pin_l[3] = { "OFF", "L/R", "ALT" };

    const char *tags[20] = {
        "BACK", mainMenu_customControls ? "CUST" : "EDIT",
        mainMenu_joyPort == 1 ? "P1" : "P2", mainMenu_mouseEmulation ? "JOY" : "MOUS",
        mainMenu_leftStickMouse ? "ON" : "OFF", mm_t, rs_t, tch_lbls[mainMenu_touchControls % 3],
        lang_l[mainMenu_vkbdLanguage % 4], "STY", "ALPHA", "POS",
        af_l[mainMenu_autofire % 4], mainMenu_autofireMode ? "HOLD" : "TOGL",
        pin_l[mainMenu_pinballMode % 3], dz_t, "SAVE", "OSK", "LOAD", "DEL"
    };

    vita_draw_vision_frame("CONTROLS");
    int scr = s_scroll_offset[VITA_SCREEN_CONTROLS];
    for (int slot = 0; slot < VITA_LIST_ROWS; slot++) {
        int i = scr + slot;
        if (i >= total_items) break;
        vita_draw_vision_row(slot, labels[i], tags[i], *selected_item == i, (i == 0 || i == 1 || i >= 16), i == 1);
    }
    vita_draw_vision_scrollbar(*selected_item, total_items, VITA_LIST_ROWS);

    char remap_name[64];
    vita_remap_get_active_name(remap_name, sizeof(remap_name));
    vita_draw_vision_side_panel(sysinfo, "INPUT", mainMenu_customControls ? "CUST" : "STD",
                                mainMenu_autoLoadRemap ? "AUTO" : "MAN", mainMenu_joyPort == 1 ? "P1" : "P2", true);

    vita_draw_preview_panel_box("PS VITA INPUT PROFILE");
    float px = VITA_PREVIEW_X + 18.0f;
    float py = VITA_PREVIEW_Y + 56.0f;
    vita_draw_textf(px, py, VITA_COLOR_CYAN_BRIGHT, 0.88f, "Active Remap: %s", remap_name);
    vita_draw_textf(px, py + 28.0f, VITA_COLOR_TEXT_WHITE, 0.84f, "Custom Map: %s  |  Auto-Load Per Game: %s",
                    mainMenu_customControls ? "Enabled" : "Off", mainMenu_autoLoadRemap ? "ON" : "OFF");
    vita_draw_textf(px, py + 54.0f, VITA_COLOR_TEXT_WHITE, 0.84f, "Joyport: Port %d  |  Touch: %s  |  Autofire: %s",
                    mainMenu_joyPort, tch_lbls[mainMenu_touchControls % 3], af_l[mainMenu_autofire % 4]);
    vita_draw_textf(px, py + 80.0f, VITA_COLOR_TEXT_MUTED, 0.82f, "Mouse Speed: %d%%  |  Deadzone: %d  |  Pinball: %s",
                    mainMenu_mouseMultiplier, mainMenu_deadZone, pin_l[mainMenu_pinballMode % 3]);

    vita_draw_vision_info_line(348.0f, "Control:", labels[*selected_item], VITA_COLOR_TEXT_WHITE);
    vita_draw_vision_info_line(372.0f, "Value:", tags[*selected_item], VITA_COLOR_CYAN_BRIGHT);
    vita_draw_vision_info_line(396.0f, "Auto-Remap:", mainMenu_autoLoadRemap ? "Enabled (press [] to toggle)" : "Disabled (press [] to toggle)", VITA_COLOR_TEXT_MUTED);
    vita_draw_info_hints_3(VITA_BTN_CROSS, "Enter / Edit", VITA_BTN_SQUARE, "Auto-Remap", VITA_BTN_CIRCLE, "Back");
}

void vita_view_custom_remap(VitaInputState *input, int *selected_item, const VitaSystemInfo *sysinfo)
{
    typedef struct { const char *name; int x, b, a, y, l, r; } Tmpl;
    static const Tmpl tmpls[4] = {
        { "Default Amiga", -3, -4, 23, 27, 0, 0 },
        { "Platformer", -5, -4, -3, 23, 27, 26 },
        { "Pinball L/R", -6, -3, 23, 87, 33, 34 },
        { "Action + Keys", -3, -4, 23, 26, 27, 87 }
    };
    static int s_tmpl_idx = 0;

    const int total_items = 20;
    int activate = 0, lr_dir = 0, back_btn = 0;
    vita_handle_list_nav(VITA_SCREEN_CUSTOM_REMAP, input, selected_item, total_items, 10, &activate, &lr_dir, &back_btn);

    if (back_btn || (activate && *selected_item == 0)) {
        vita_gui_set_screen(VITA_SCREEN_CONTROLS);
        return;
    }

    int c = mainMenu_custom_currentlyEditingControllerNr;
    if (c < 0 || c >= MAX_NUM_CONTROLLERS) c = 0;

    if (input->pressed & SCE_CTRL_SQUARE) {
        mainMenu_customControls = 1;
        mainMenu_custom_up[c] = -5; mainMenu_custom_down[c] = -6;
        mainMenu_custom_left[c] = -7; mainMenu_custom_right[c] = -8;
        mainMenu_custom_stickup[c] = -5; mainMenu_custom_stickdown[c] = -6;
        mainMenu_custom_stickleft[c] = -7; mainMenu_custom_stickright[c] = -8;
        mainMenu_custom_X[c] = -3; mainMenu_custom_B[c] = -4;
        mainMenu_custom_A[c] = 23; mainMenu_custom_Y[c] = 27;
        mainMenu_custom_L[c] = 0;  mainMenu_custom_R[c] = 0;
        mapback_custom_controls();
        remap_custom_controls();
        vita_show_message_box("Pad Reset", "Reset controller to default Amiga pad.", "OK (X)");
    }

    int dir = lr_dir;
    if (activate && *selected_item > 0) dir = 1;
    if (dir != 0) {
        switch (*selected_item) {
        case 1: mainMenu_customControls = 1 - mainMenu_customControls; break;
        case 2: mainMenu_custom_currentlyEditingControllerNr = (mainMenu_custom_currentlyEditingControllerNr + dir + 4) % 4; c = mainMenu_custom_currentlyEditingControllerNr; break;
        case 3: mainMenu_custom_controlSet = (mainMenu_custom_controlSet + dir + 6) % 6; remap_custom_controls(); break;
        case 4: mainMenu_custom_up[c] = vita_cycle_custom_action(mainMenu_custom_up[c], dir); break;
        case 5: mainMenu_custom_down[c] = vita_cycle_custom_action(mainMenu_custom_down[c], dir); break;
        case 6: mainMenu_custom_left[c] = vita_cycle_custom_action(mainMenu_custom_left[c], dir); break;
        case 7: mainMenu_custom_right[c] = vita_cycle_custom_action(mainMenu_custom_right[c], dir); break;
        case 8: mainMenu_custom_stickup[c] = vita_cycle_custom_action(mainMenu_custom_stickup[c], dir); break;
        case 9: mainMenu_custom_stickdown[c] = vita_cycle_custom_action(mainMenu_custom_stickdown[c], dir); break;
        case 10: mainMenu_custom_stickleft[c] = vita_cycle_custom_action(mainMenu_custom_stickleft[c], dir); break;
        case 11: mainMenu_custom_stickright[c] = vita_cycle_custom_action(mainMenu_custom_stickright[c], dir); break;
        case 12: mainMenu_custom_X[c] = vita_cycle_custom_action(mainMenu_custom_X[c], dir); break;
        case 13: mainMenu_custom_B[c] = vita_cycle_custom_action(mainMenu_custom_B[c], dir); break;
        case 14: mainMenu_custom_A[c] = vita_cycle_custom_action(mainMenu_custom_A[c], dir); break;
        case 15: mainMenu_custom_Y[c] = vita_cycle_custom_action(mainMenu_custom_Y[c], dir); break;
        case 16: mainMenu_custom_L[c] = vita_cycle_custom_action(mainMenu_custom_L[c], dir); break;
        case 17: mainMenu_custom_R[c] = vita_cycle_custom_action(mainMenu_custom_R[c], dir); break;
        case 18:
            s_tmpl_idx = (s_tmpl_idx + dir + 4) % 4;
            mainMenu_custom_up[c] = -5; mainMenu_custom_down[c] = -6;
            mainMenu_custom_left[c] = -7; mainMenu_custom_right[c] = -8;
            mainMenu_custom_stickup[c] = -5; mainMenu_custom_stickdown[c] = -6;
            mainMenu_custom_stickleft[c] = -7; mainMenu_custom_stickright[c] = -8;
            mainMenu_custom_X[c] = tmpls[s_tmpl_idx].x; mainMenu_custom_B[c] = tmpls[s_tmpl_idx].b;
            mainMenu_custom_A[c] = tmpls[s_tmpl_idx].a; mainMenu_custom_Y[c] = tmpls[s_tmpl_idx].y;
            mainMenu_custom_L[c] = tmpls[s_tmpl_idx].l; mainMenu_custom_R[c] = tmpls[s_tmpl_idx].r;
            break;
        case 19:
            if (activate) {
                char rp[300];
                vita_remap_build_path(rp, sizeof(rp), 0);
                if (rp[0]) vita_remap_save_to_path(rp, NULL, 1);
                else vita_remap_save_as();
            }
            break;
        }
        if (*selected_item >= 4 && *selected_item <= 18) {
            mainMenu_customControls = 1;
            mapback_custom_controls();
            remap_custom_controls();
        }
    }

    const int vals[14] = {
        mainMenu_custom_up[c], mainMenu_custom_down[c], mainMenu_custom_left[c], mainMenu_custom_right[c],
        mainMenu_custom_stickup[c], mainMenu_custom_stickdown[c], mainMenu_custom_stickleft[c], mainMenu_custom_stickright[c],
        mainMenu_custom_X[c], mainMenu_custom_B[c], mainMenu_custom_A[c], mainMenu_custom_Y[c],
        mainMenu_custom_L[c], mainMenu_custom_R[c]
    };
    const char *labels[20] = {
        "< Back to Controls",
        "Custom Remapping Active",
        "Editing Controller Port",
        "Preset Memory Bank",
        "D-Pad UP", "D-Pad DOWN", "D-Pad LEFT", "D-Pad RIGHT",
        "L-Stick UP", "L-Stick DOWN", "L-Stick LEFT", "L-Stick RIGHT",
        "Cross (X)", "Circle (O)", "Square ([])", "Triangle (/\\)",
        "L Trigger", "R Trigger",
        "Apply Quick Template",
        "[ Save Active Game Remap ]"
    };

    char pc_t[12], pr_t[12];
    snprintf(pc_t, sizeof(pc_t), "PAD%d", c + 1);
    snprintf(pr_t, sizeof(pr_t), "SET%d", mainMenu_custom_controlSet + 1);

    vita_draw_vision_frame("REMAP");
    int scr = s_scroll_offset[VITA_SCREEN_CUSTOM_REMAP];
    for (int slot = 0; slot < VITA_LIST_ROWS; slot++) {
        int i = scr + slot;
        if (i >= total_items) break;
        const char *tag = "";
        if (i == 0) tag = "BACK";
        else if (i == 1) tag = mainMenu_customControls ? "ON" : "OFF";
        else if (i == 2) tag = pc_t;
        else if (i == 3) tag = pr_t;
        else if (i >= 4 && i <= 17) tag = "KEY";
        else if (i == 18) tag = tmpls[s_tmpl_idx].name;
        else tag = "SAVE";
        vita_draw_vision_row(slot, labels[i], tag, *selected_item == i, (i <= 3 || i >= 18), false);
    }
    vita_draw_vision_scrollbar(*selected_item, total_items, VITA_LIST_ROWS);
    vita_draw_vision_side_panel(sysinfo, pc_t, pr_t, mainMenu_customControls ? "ON" : "OFF", "MAP", true);

    vita_draw_preview_panel_box("BUTTON & KEYBOARD MAPPING");
    float px = VITA_PREVIEW_X + 18.0f;
    float py = VITA_PREVIEW_Y + 52.0f;
    for (int r = 0; r < 6; r++) {
        const char *f_lbls[6] = { "Cross (X)", "Circle (O)", "Square ([])", "Triangle (/\\)", "L Trigger", "R Trigger" };
        vita_draw_textf(px, py + (float)r * 34.0f, VITA_COLOR_CYAN_BRIGHT, 0.84f, "%-14s ->  %s",
                        f_lbls[r], vita_get_custom_action_name(vals[8 + r]));
    }

    vita_draw_vision_info_line(348.0f, "Input:", labels[*selected_item], VITA_COLOR_TEXT_WHITE);
    vita_draw_vision_info_line(372.0f, "Mapped To:",
        (*selected_item >= 4 && *selected_item <= 17) ? vita_get_custom_action_name(vals[*selected_item - 4]) : "Profile Management",
        VITA_COLOR_CYAN_BRIGHT);
    vita_draw_vision_info_line(396.0f, "Active Pad:", pc_t, VITA_COLOR_TEXT_MUTED);
    vita_draw_info_hints_3(VITA_BTN_DPAD, "Cycle Key", VITA_BTN_SQUARE, "Reset Pad", VITA_BTN_CIRCLE, "Back");
}

static SDL_Surface *s_save_thumbs[11] = { NULL };
static char s_save_thumb_paths[11][256] = { {0} };
static bool s_save_slot_exists[11] = { false };
static char s_save_slot_mtime[11][24] = { {0} };
static int s_save_cache_counter = 90;
static char s_save_cache_game[128] = "";

static void vita_savestates_clear_thumb(int idx)
{
    if (s_save_thumbs[idx]) {
        SDL_FreeSurface(s_save_thumbs[idx]);
        s_save_thumbs[idx] = NULL;
    }
    s_save_thumb_paths[idx][0] = '\0';
}

static void vita_savestates_sync(const char *game_label, int force)
{
    if (!force && strcmp(s_save_cache_game, game_label) == 0 && s_save_cache_counter < 90) {
        s_save_cache_counter++;
        return;
    }
    s_save_cache_counter = 0;
    strncpy(s_save_cache_game, game_label, sizeof(s_save_cache_game) - 1);
    int old_slot = saveMenu_n_savestate;

    for (int i = 0; i < 11; i++) {
        int slot_num = (i < 10) ? (i + 1) : 0;
        char state_path[256] = "";
        char thumb_path[256] = "";
        saveMenu_n_savestate = slot_num;
        make_savestate_filenames(state_path, thumb_path);

        SceIoStat st;
        if (state_path[0] != '\0' && sceIoGetstat(state_path, &st) >= 0) {
            s_save_slot_exists[i] = true;
            snprintf(s_save_slot_mtime[i], sizeof(s_save_slot_mtime[i]),
                     "%02d/%02d %02d:%02d", st.st_mtime.day, st.st_mtime.month, st.st_mtime.hour, st.st_mtime.minute);
            if (thumb_path[0] != '\0' && strcmp(s_save_thumb_paths[i], thumb_path) != 0) {
                vita_savestates_clear_thumb(i);
                if (sceIoGetstat(thumb_path, &st) >= 0) {
                    SDL_Surface *raw = IMG_Load(thumb_path);
                    if (raw) {
                        s_save_thumbs[i] = vita_prescale_surface(raw, VITA_PREVIEW_W - 14.0f, VITA_PREVIEW_H - 14.0f);
                        SDL_FreeSurface(raw);
                    }
                }
                strncpy(s_save_thumb_paths[i], thumb_path, 255);
            }
        } else {
            s_save_slot_exists[i] = false;
            s_save_slot_mtime[i][0] = '\0';
            vita_savestates_clear_thumb(i);
        }
    }
    saveMenu_n_savestate = old_slot;
}

void vita_view_savestates(VitaInputState *input, int *selected_item, const VitaSystemInfo *sysinfo)
{
    char game_label[128];
    vita_get_game_label(game_label, sizeof(game_label));
    vita_savestates_sync(game_label, 0);

    const int total_items = 14;
    int activate = 0, lr_dir = 0, back_btn = 0;
    vita_handle_list_nav(VITA_SCREEN_SAVESTATES, input, selected_item, total_items, 8, &activate, &lr_dir, &back_btn);

    if (back_btn || (activate && *selected_item == 0)) {
        vita_gui_set_screen(VITA_SCREEN_SYSTEM_HUB);
        return;
    }

    int slot_idx = (*selected_item >= 1 && *selected_item <= 11) ? (*selected_item - 1) : 0;
    int active_slot = (slot_idx < 10) ? (slot_idx + 1) : 0;

    bool do_load = (activate && *selected_item >= 1 && *selected_item <= 11);
    bool do_save = (input->pressed & SCE_CTRL_SQUARE) && (*selected_item >= 1 && *selected_item <= 11);
    bool do_del  = (input->pressed & SCE_CTRL_TRIANGLE) && (*selected_item >= 1 && *selected_item <= 11);

    if (do_save) {
        if (!emulating) {
            vita_show_message_box("Save State", "Boot or launch a game before saving state.", "OK (X)");
        } else {
            saveMenu_n_savestate = active_slot;
            make_savestate_filenames(savestate_filename, screenshot_filename);
            savestate_state = STATE_DOSAVE;
            vita_savestates_clear_thumb(slot_idx);
            s_save_cache_counter = 90;
            mainMenu_case = MAIN_MENU_CASE_RUN;
            return;
        }
    }

    if (do_load) {
        if (!emulating) {
            vita_show_message_box("Load State", "Boot or launch a game before loading state.", "OK (X)");
        } else {
            saveMenu_n_savestate = active_slot;
            make_savestate_filenames(savestate_filename, screenshot_filename);
            SceIoStat st;
            if (sceIoGetstat(savestate_filename, &st) < 0) {
                vita_show_message_box("Empty Slot", "No savestate exists in this slot. Press ([]) to Save.", "OK (X)");
            } else {
                savestate_state = STATE_DORESTORE;
                mainMenu_case = MAIN_MENU_CASE_RUN;
                return;
            }
        }
    }

    if (do_del) {
        int old_s = saveMenu_n_savestate;
        char sp[256], tp[256];
        saveMenu_n_savestate = active_slot;
        make_savestate_filenames(sp, tp);
        saveMenu_n_savestate = old_s;
        SceIoStat st;
        if (sceIoGetstat(sp, &st) >= 0 &&
            vita_show_confirm_box("Delete Savestate", "Remove state file and screenshot preview?", "Delete", "Cancel")) {
            remove(sp);
            if (sceIoGetstat(tp, &st) >= 0) remove(tp);
            vita_savestates_clear_thumb(slot_idx);
            vita_savestates_sync(game_label, 1);
        }
    }

    if (activate && *selected_item == 12) {
        int old_s = saveMenu_n_savestate;
        char sp[256], tp[256];
        saveMenu_n_savestate = active_slot;
        make_savestate_filenames(sp, tp);
        saveMenu_n_savestate = old_s;
        SceIoStat st;
        if (sceIoGetstat(sp, &st) < 0) {
            vita_show_message_box("Export State", "Selected slot is empty.", "OK (X)");
        } else {
            char *exp_name = kbdvita_get((char *)"Export Savestate As:", game_label, 64, 0);
            if (exp_name && exp_name[0] != '\0') {
                vita_ensure_app_dirs();
                char out_asf[300], out_png[300];
                snprintf(out_asf, sizeof(out_asf), "ux0:/data/amiganexus/saves/%s.asf", exp_name);
                snprintf(out_png, sizeof(out_png), "ux0:/data/amiganexus/saves/%s.png", exp_name);
                vita_copy_file(sp, out_asf);
                if (sceIoGetstat(tp, &st) >= 0) vita_copy_file(tp, out_png);
                vita_show_message_box("Export Complete", "Saved to ux0:/data/amiganexus/saves/", "OK (X)");
            }
        }
    }

    if (activate && *selected_item == 13) {
        char imp[512] = "";
        int res = vita_gui_run_browser(imp, "ux0:/data/amiganexus/saves", 10);
        input->pressed = 0;
        if (res == 1 && imp[0] != '\0') {
            int old_s = saveMenu_n_savestate;
            char sp[256], tp[256];
            saveMenu_n_savestate = active_slot;
            make_savestate_filenames(sp, tp);
            saveMenu_n_savestate = old_s;
            vita_copy_file(imp, sp);
            char imp_png[512];
            strncpy(imp_png, imp, sizeof(imp_png) - 1);
            imp_png[sizeof(imp_png) - 1] = '\0';
            char *dot = strrchr(imp_png, '.');
            if (dot) strcpy(dot, ".png");
            SceIoStat st;
            if (sceIoGetstat(imp_png, &st) >= 0) vita_copy_file(imp_png, tp);
            vita_savestates_clear_thumb(slot_idx);
            vita_savestates_sync(game_label, 1);
            vita_show_message_box("Import Complete", "State imported into Slot 1 cleanly.", "OK (X)");
        }
    }

    vita_draw_vision_frame("SAVES");
    for (int slot = 0; slot < VITA_LIST_ROWS && slot < total_items; slot++) {
        if (slot == 0) {
            vita_draw_vision_row(slot, "< Back to System Hub", "BACK", *selected_item == slot, true, false);
        } else if (slot >= 1 && slot <= 11) {
            int idx = slot - 1;
            char lbl[64];
            if (idx < 10)
                snprintf(lbl, sizeof(lbl), "State Slot %02d  %s", idx + 1, s_save_slot_exists[idx] ? s_save_slot_mtime[idx] : "(Empty)");
            else
                snprintf(lbl, sizeof(lbl), "Auto-Save Slot  %s", s_save_slot_exists[idx] ? s_save_slot_mtime[idx] : "(Empty)");
            vita_draw_vision_row(slot, lbl, s_save_slot_exists[idx] ? "SAVED" : "--",
                                 *selected_item == slot, false, s_save_slot_exists[idx]);
        } else if (slot == 12) {
            vita_draw_vision_row(slot, "[ Export Slot to .ASF... ]", "EXP", *selected_item == slot, true, false);
        } else {
            vita_draw_vision_row(slot, "[ Import .ASF into Slot ]", "IMP", *selected_item == slot, true, false);
        }
    }
    vita_draw_vision_scrollbar(*selected_item, total_items, VITA_LIST_ROWS);
    vita_draw_vision_side_panel(sysinfo, "STATE",
                                (*selected_item >= 1 && *selected_item <= 11 && s_save_slot_exists[slot_idx]) ? "FULL" : "EMPTY",
                                emulating ? "LIVE" : "IDLE", "ASF", true);

    if (*selected_item >= 1 && *selected_item <= 11 && s_save_thumbs[slot_idx]) {
        SDL_Surface *ts = s_save_thumbs[slot_idx];
        int dx = (int)(VITA_PREVIEW_X + (VITA_PREVIEW_W - (float)ts->w) * 0.5f);
        int dy = (int)(VITA_PREVIEW_Y + (VITA_PREVIEW_H - (float)ts->h) * 0.5f);
        SDL_Rect dst_r = { (Sint16)dx, (Sint16)dy, (Uint16)ts->w, (Uint16)ts->h };
        SDL_BlitSurface(ts, NULL, prSDLScreen, &dst_r);
    } else {
        vita_draw_preview_panel_box("SAVESTATE SNAPSHOT");
        vita_draw_boing_ball_icon(VITA_PREVIEW_X + VITA_PREVIEW_W * 0.5f, VITA_PREVIEW_Y + 115.0f, 34.0f, 0.0f);
        vita_draw_text_centered(VITA_PREVIEW_X + VITA_PREVIEW_W * 0.5f, VITA_PREVIEW_Y + 170.0f,
                                VITA_COLOR_TEXT_MUTED, 0.88f, s_save_slot_exists[slot_idx] ? "Saved State (No Thumbnail)" : "Slot Empty");
    }

    vita_draw_vision_info_line(348.0f, "Active Game:", game_label, VITA_COLOR_TEXT_WHITE);
    vita_draw_vision_info_line(372.0f, "Slot Status:", s_save_slot_exists[slot_idx] ? s_save_slot_mtime[slot_idx] : "Unused Slot", VITA_COLOR_CYAN_BRIGHT);
    vita_draw_vision_info_line(396.0f, "Directory:", "ux0:/data/amiganexus/saves/", VITA_COLOR_TEXT_FOLDER);
    vita_draw_info_hints_3(VITA_BTN_CROSS, "Load State", VITA_BTN_SQUARE, "Save State", VITA_BTN_TRIANGLE, "Delete");
}

void vita_view_system_tools(VitaInputState *input, int *selected_item, const VitaSystemInfo *sysinfo)
{
    const int total_items = 14;
    int activate = 0, lr_dir = 0, back_btn = 0;
    vita_handle_list_nav(VITA_SCREEN_SYSTEM_TOOLS, input, selected_item, total_items, 10, &activate, &lr_dir, &back_btn);

    if (back_btn || (activate && *selected_item == 0)) {
        vita_gui_set_screen(VITA_SCREEN_SYSTEM_HUB);
        return;
    }

    int dir = lr_dir;
    if (activate && (*selected_item == 7 || *selected_item == 8 || *selected_item == 9)) dir = 1;

    if (dir != 0) {
        if (*selected_item == 7) {
            mainMenu_autosave = 1 - mainMenu_autosave;
        } else if (*selected_item == 8) {
            mainMenu_libraryAutoScan = 1 - mainMenu_libraryAutoScan;
            vita_library_autoscan_save();
        } else if (*selected_item == 9) {
            mainMenu_vitaCpuProfile = 1 - mainMenu_vitaCpuProfile;
            vita_apply_cpu_clock();
        }
    }

    if (activate) {
        switch (*selected_item) {
        case 1: {
            int has_media = (uae4all_image_file0[0] || (mainMenu_bootHD == 2 && uae4all_hard_file0[0]) ||
                             (mainMenu_bootHD == 1 && (mainMenu_whdload_game[0] || uae4all_hard_dir[0])) || current_cd_image[0]);
            if (has_media ? saveconfig(0) : saveconfig(1))
                vita_show_message_box("Config Saved", "Saved per-game configuration successfully.", "OK (X)");
            else
                vita_show_message_box("Save Failed", "Could not save configuration.", "OK (X)");
            break;
        }
        case 2: {
            char *cfg_name = kbdvita_get((char *)"Save Config As (no .conf):", "custom_profile", 48, 0);
            if (cfg_name && cfg_name[0] != '\0') {
                config_save_as_name = cfg_name;
                int res = saveconfig(4);
                config_save_as_name = NULL;
                if (res == 1) vita_show_message_box("Config Saved", "Saved custom configuration file.", "OK (X)");
            }
            break;
        }
        case 3: {
            char load_path[512] = "";
            int res = vita_gui_run_browser(load_path, vita_conf_browse_dir(), 9);
            input->pressed = 0;
            if (res == 1 && load_path[0] != '\0') {
                strncpy(config_load_filename, load_path, sizeof(config_load_filename) - 1);
                config_load_filename[sizeof(config_load_filename) - 1] = '\0';
                loadconfig(5);
                if (kickstart != 4 || uae4all_init_rom(romfile) == -1)
                    vita_set_kickstart(kickstart, 1);
                bReloadKickstart = 1;
                UpdateChipsetSettings();
                UpdateCPUModelSettings();
                UpdateMemorySettings();
                getChanges();
                check_all_prefs();
                gui_update();
                vita_show_message_box("Config Loaded", "Applied custom .conf profile cleanly.", "OK (X)");
            }
            break;
        }
        case 4:
            if (saveconfig(1)) vita_show_message_box("Default Saved", "Saved default uaeconfig.conf.", "OK (X)");
            break;
        case 5:
            loadconfig(1);
            if (kickstart != 4 || uae4all_init_rom(romfile) == -1)
                vita_set_kickstart(kickstart, 1);
            bReloadKickstart = 1;
            UpdateChipsetSettings();
            UpdateCPUModelSettings();
            UpdateMemorySettings();
            getChanges();
            check_all_prefs();
            gui_update();
            vita_show_message_box("Default Loaded", "Reloaded uaeconfig.conf cleanly.", "OK (X)");
            break;
        case 6:
            if (vita_show_confirm_box("Restore Defaults", "Reset all AmigaNexus settings to defaults?", "Reset", "Cancel")) {
                SetDefaultMenuSettings(1);
                vita_reset_config_preserved();
                vita_library_autoscan_save();
                vita_ui_mode_save();
                vita_crt_curvature_save();
                vita_set_kickstart(kickstart, 1);
                bReloadKickstart = 1;
                UpdateChipsetSettings();
                UpdateCPUModelSettings();
                UpdateMemorySettings();
                getChanges();
                check_all_prefs();
                gui_update();
                vita_show_message_box("Defaults Restored", "All settings returned to default profile.", "OK (X)");
            }
            break;
        case 10:
            bReloadKickstart = 1;
            if (emulating || vita_start_action_restart())
                mainMenu_case = MAIN_MENU_CASE_RESET;
            return;
        case 11:
            if (emulating) {
                vita_screenshot_request = 1;
                mainMenu_case = MAIN_MENU_CASE_RUN;
                return;
            } else {
                vita_show_message_box("Screenshot", "Launch an Amiga title first.", "OK (X)");
            }
            break;
        case 12:
            if (vita_ftp_start() == 0) {
                vita_gui_set_screen(VITA_SCREEN_FTP);
                return;
            } else {
                vita_show_message_box("FTP Error", "Connect PS Vita to Wi-Fi before starting FTP.", "OK (X)");
            }
            break;
        case 13:
            vita_show_about_box();
            break;
        }
    }

    const char *labels[14] = {
        "< Back to System Hub",
        "Save Per-Game Configuration",
        "Save Configuration As... (OSK)",
        "Load Configuration (.conf)",
        "Save As Default (uaeconfig.conf)",
        "Reload Default Configuration",
        "Restore Factory Defaults",
        "Auto-Save Floppy Writes",
        "Auto-Scan Library on Boot",
        "Vita Hardware Clock Profile",
        "Hard Reset Amiga",
        "Capture In-Game Screenshot",
        "Launch Wireless FTP Server",
        "About AmigaNexus"
    };
    const char *tags[14] = {
        "BACK", "SAVE", "OSK", "LOAD", "DEF", "DEF", "RST",
        mainMenu_autosave ? "ON" : "OFF",
        mainMenu_libraryAutoScan ? "ON" : "OFF",
        mainMenu_vitaCpuProfile ? "333M" : "444M",
        "BOOT", "SHOT", vita_ftp_is_running() ? "LIVE" : "FTP", "INFO"
    };

    vita_draw_vision_frame("TOOLS");
    for (int slot = 0; slot < VITA_LIST_ROWS && slot < total_items; slot++) {
        vita_draw_vision_row(slot, labels[slot], tags[slot], *selected_item == slot, slot == 0 || slot == 12, false);
    }
    vita_draw_vision_scrollbar(*selected_item, total_items, VITA_LIST_ROWS);
    vita_draw_vision_side_panel(sysinfo, "TOOLS", mainMenu_vitaCpuProfile ? "333M" : "444M",
                                mainMenu_libraryAutoScan ? "SCAN+" : "MAN", "CONF", true);

    vita_draw_preview_panel_box("AMIGANEXUS SYSTEM SUITE");
    vita_draw_boing_ball_icon(VITA_PREVIEW_X + VITA_PREVIEW_W * 0.5f, VITA_PREVIEW_Y + 115.0f, 36.0f, 0.0f);
    vita_draw_text_centered(VITA_PREVIEW_X + VITA_PREVIEW_W * 0.5f, VITA_PREVIEW_Y + 170.0f,
                            VITA_COLOR_CYAN_BRIGHT, 0.90f, labels[*selected_item]);
    vita_draw_text_centered(VITA_PREVIEW_X + VITA_PREVIEW_W * 0.5f, VITA_PREVIEW_Y + 198.0f,
                            VITA_COLOR_TEXT_MUTED, 0.78f, "Data Root: ux0:/data/amiganexus/conf/");

    vita_draw_vision_info_line(348.0f, "Action:", labels[*selected_item], VITA_COLOR_TEXT_WHITE);
    vita_draw_vision_info_line(372.0f, "Vita Clock:", mainMenu_vitaCpuProfile ? "333 MHz" : "444 MHz Boost", VITA_COLOR_CYAN_BRIGHT);
    vita_draw_vision_info_line(396.0f, "Config Dir:", "ux0:/data/amiganexus/conf/", VITA_COLOR_TEXT_FOLDER);
    vita_draw_info_hints_3(VITA_BTN_CROSS, "Execute", VITA_BTN_CIRCLE, "Back", VITA_BTN_START, "Boot");
}

void vita_view_ftp(VitaInputState *input, int *selected_item, const VitaSystemInfo *sysinfo)
{
    const int total_items = 2;
    int activate = 0, lr_dir = 0, back_btn = 0;
    vita_handle_list_nav(VITA_SCREEN_FTP, input, selected_item, total_items, 2, &activate, &lr_dir, &back_btn);

    if (back_btn || (activate && *selected_item == 0)) {
        if (vita_ftp_is_running()) vita_ftp_stop();
        vita_gui_set_screen(VITA_SCREEN_SYSTEM_HUB);
        return;
    }

    if (activate && *selected_item == 1) {
        if (vita_ftp_is_running()) vita_ftp_stop();
        else if (vita_ftp_start() != 0)
            vita_show_message_box("FTP Error", "Unable to start FTP server. Check Wi-Fi.", "OK (X)");
    }

    char ip[64] = "0.0.0.0";
    bool up = (vita_ftp_is_running() != 0);
    if (up) vita_ftp_get_ip(ip, sizeof(ip));
    int port = vita_ftp_get_port();

    vita_draw_vision_frame("FTP");
    vita_draw_vision_row(0, "< Back & Stop FTP", "BACK", *selected_item == 0, true, false);
    vita_draw_vision_row(1, up ? "Stop FTP Server" : "Start FTP Server", up ? "LIVE" : "OFF", *selected_item == 1, false, up);
    vita_draw_vision_scrollbar(*selected_item, total_items, VITA_LIST_ROWS);
    vita_draw_vision_side_panel(sysinfo, "FTP", up ? "LIVE" : "OFF", "WIFI", "PORT", up);

    vita_draw_preview_panel_box("WIRELESS FILE TRANSFER");
    char url[96];
    if (up) snprintf(url, sizeof(url), "ftp://%s:%d/", ip, port);
    else strcpy(url, "Server Inactive");
    vita_draw_boing_ball_icon(VITA_PREVIEW_X + VITA_PREVIEW_W * 0.5f, VITA_PREVIEW_Y + 100.0f, 34.0f, 0.0f);
    vita_draw_text_centered(VITA_PREVIEW_X + VITA_PREVIEW_W * 0.5f, VITA_PREVIEW_Y + 156.0f,
                            up ? VITA_COLOR_SUCCESS : VITA_COLOR_TEXT_DIM, 1.05f, url);
    vita_draw_text_centered(VITA_PREVIEW_X + VITA_PREVIEW_W * 0.5f, VITA_PREVIEW_Y + 190.0f,
                            VITA_COLOR_TEXT_MUTED, 0.80f, "Upload ROMs/Covers to ux0:/data/amiganexus/");

    vita_draw_vision_info_line(348.0f, "Address:", url, up ? VITA_COLOR_CYAN_BRIGHT : VITA_COLOR_TEXT_MUTED);
    vita_draw_vision_info_line(372.0f, "Login:", "Anonymous (No Password)", VITA_COLOR_TEXT_WHITE);
    vita_draw_vision_info_line(396.0f, "Target Dir:", "ux0:/data/amiganexus/", VITA_COLOR_TEXT_FOLDER);
    vita_draw_info_hints_3(VITA_BTN_CROSS, up ? "Stop Server" : "Start Server", VITA_BTN_CIRCLE, "Stop & Back", VITA_BTN_CROSS, "");
}

void vita_render_active_screen(VitaInputState *input, const VitaSystemInfo *sysinfo, int *selected_item)
{
    VitaMenuScreen scr = vita_gui_get_screen();
    switch (scr) {
    case VITA_SCREEN_LIBRARY:      vita_view_library(input, selected_item, sysinfo); break;
    case VITA_SCREEN_SYSTEM_HUB:   vita_view_system_hub(input, selected_item, sysinfo); break;
    case VITA_SCREEN_PRESETS:      vita_view_presets(input, selected_item, sysinfo); break;
    case VITA_SCREEN_FLOPPY:       vita_view_floppy(input, selected_item, sysinfo); break;
    case VITA_SCREEN_HARD_DISK:    vita_view_hard_disk(input, selected_item, sysinfo); break;
    case VITA_SCREEN_HDF_MANAGER:  vita_view_hdf_manager(input, selected_item, sysinfo); break;
    case VITA_SCREEN_HDF_CREATE:   vita_view_hdf_create(input, selected_item, sysinfo); break;
    case VITA_SCREEN_WHDLOAD:      vita_view_whdload(input, selected_item, sysinfo); break;
    case VITA_SCREEN_CD32:         vita_view_cd32(input, selected_item, sysinfo); break;
    case VITA_SCREEN_HARDWARE:     vita_view_hardware(input, selected_item, sysinfo); break;
    case VITA_SCREEN_DISPLAY:      vita_view_display(input, selected_item, sysinfo); break;
    case VITA_SCREEN_CONTROLS:     vita_view_controls(input, selected_item, sysinfo); break;
    case VITA_SCREEN_CUSTOM_REMAP: vita_view_custom_remap(input, selected_item, sysinfo); break;
    case VITA_SCREEN_SAVESTATES:   vita_view_savestates(input, selected_item, sysinfo); break;
    case VITA_SCREEN_SYSTEM_TOOLS: vita_view_system_tools(input, selected_item, sysinfo); break;
    case VITA_SCREEN_FTP:          vita_view_ftp(input, selected_item, sysinfo); break;
    default:                       vita_view_library(input, selected_item, sysinfo); break;
    }
}

#endif
