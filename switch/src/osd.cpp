#include "sysconfig.h"
#include "sysdeps.h"
#include "osd.h"
#include "gui.h"
#ifdef __SWITCH__
#include "auto_display.h"
extern int displayAutoMode;
extern struct AutoDisplayRect autoDisplayRect;
#ifdef PICASSO96
extern int picasso_on;
#endif
#endif
#include <SDL.h>

static Uint32 s_osd_start_ticks = 0;
static bool s_osd_visible = false;
static int s_osd_disk = 1;
static bool s_osd_error = false;

static void osd_active_bounds(SDL_Surface *surface, int *out_w, int *out_h)
{
    int w = surface->w;
    int h = surface->h;
#ifdef __SWITCH__
    if (displayAutoMode && autoDisplayRect.valid
#ifdef PICASSO96
        && !picasso_on
#endif
    ) {
        int aw = autoDisplayRect.width * (autoDisplayRect.hires ? 2 : 1);
        if (aw > 0 && aw < w) w = aw;
        if (autoDisplayRect.height > 0 && autoDisplayRect.height < h) h = autoDisplayRect.height;
    }
#endif
    *out_w = w;
    *out_h = h;
}

static void draw_activity_lights(SDL_Surface *surface)
{
    int surf_w, surf_h;
    osd_active_bounds(surface, &surf_w, &surf_h);
    int size = (surf_w * 8) / 960;
    int gap = (surf_w * 3) / 960;
    int total = (size + gap) * 5 - gap;
    int start_x = surf_w - total - (surf_w * 10) / 960;
    int y = (surf_h * 8) / 544;
    int i;

    if (size < 4) size = 4;
    if (gap < 2) gap = 2;
    if (start_x < 0) start_x = 0;
    if (y < 2) y = 2;

    for (i = 0; i < 4; i++) {
        SDL_Rect rect;
        Uint32 rim = gui_data.drive_motor[i]
            ? SDL_MapRGB(surface->format, 110, 255, 170)
            : SDL_MapRGB(surface->format, 20, 60, 40);
        Uint32 color = gui_data.drive_motor[i]
            ? SDL_MapRGB(surface->format, 32, 220, 100)
            : SDL_MapRGB(surface->format, 10, 40, 20);
        rect.x = start_x + i * (size + gap);
        rect.y = y;
        rect.w = size;
        rect.h = size;
        SDL_FillRect(surface, &rect, rim);
        if (size >= 4) {
            SDL_Rect inner = { (Sint16)(rect.x + 1), (Sint16)(rect.y + 1), (Uint16)(size - 2), (Uint16)(size - 2) };
            SDL_FillRect(surface, &inner, color);
        }
    }

    {
        SDL_Rect rect;
        Uint32 rim;
        Uint32 color;
        if (gui_data.hdled == HDLED_WRITE) {
            rim = SDL_MapRGB(surface->format, 255, 210, 120);
            color = SDL_MapRGB(surface->format, 255, 110, 25);
        } else if (gui_data.hdled == HDLED_READ) {
            rim = SDL_MapRGB(surface->format, 140, 240, 255);
            color = SDL_MapRGB(surface->format, 40, 175, 255);
        } else {
            rim = SDL_MapRGB(surface->format, 30, 50, 85);
            color = SDL_MapRGB(surface->format, 12, 25, 48);
        }
        rect.x = start_x + 4 * (size + gap);
        rect.y = y;
        rect.w = size;
        rect.h = size;
        SDL_FillRect(surface, &rect, rim);
        if (size >= 4) {
            SDL_Rect inner = { (Sint16)(rect.x + 1), (Sint16)(rect.y + 1), (Uint16)(size - 2), (Uint16)(size - 2) };
            SDL_FillRect(surface, &inner, color);
        }
    }
}

void OSD_TriggerDiskSwap(int disk_number, bool is_error)
{
    s_osd_disk = disk_number;
    s_osd_error = is_error;
    s_osd_start_ticks = SDL_GetTicks();
    s_osd_visible = true;
}

void OSD_Render(SDL_Surface *surface)
{
    Uint32 elapsed;
    if (!surface) return;
    {
        static int osd_log_count = 0;
        if (osd_log_count < 2) {
            osd_log_count++;
            write_log ("[VITA] OSD_Render: surface=%dx%d bpp=%d visible=%d\n",
                       surface->w, surface->h, surface->format ? (int)surface->format->BitsPerPixel : -1, s_osd_visible ? 1 : 0);
        }
    }
    if (!s_osd_visible) return;

    elapsed = SDL_GetTicks() - s_osd_start_ticks;
    if (elapsed >= 2500) {
        s_osd_visible = false;
        return;
    }

    int active_w, active_h;
    osd_active_bounds(surface, &active_w, &active_h);
    int target_x = (900 * active_w) / 960;
    int target_y = (20 * active_h) / 544;
    int target_w = (40 * active_w) / 960;
    int target_h = (40 * active_h) / 544;

    if (target_w < 6) target_w = 6;
    if (target_h < 6) target_h = 6;

    SDL_Rect dst_rect;
    dst_rect.x = target_x;
    dst_rect.y = target_y;
    dst_rect.w = target_w;
    dst_rect.h = target_h;

    Uint8 r = 0, g = 255, b = 0, a = 200;
    if (s_osd_error) {
        r = 255; g = 0; b = 0;
    } else if (s_osd_disk == 2) {
        r = 255; g = 165; b = 0;
    }

    SDL_Surface *osd_surface = SDL_CreateRGBSurface(
        SDL_SWSURFACE,
        target_w,
        target_h,
        32,
        0x000000FF,
        0x0000FF00,
        0x00FF0000,
        0xFF000000
    );

    if (osd_surface) {
        Uint32 color = SDL_MapRGBA(osd_surface->format, r, g, b, a);
        SDL_FillRect(osd_surface, NULL, color);
        SDL_SetAlpha(osd_surface, SDL_SRCALPHA, a);
        SDL_BlitSurface(osd_surface, NULL, surface, &dst_rect);
        SDL_FreeSurface(osd_surface);
    } else {
        Uint32 fallback_color = SDL_MapRGB(surface->format, r, g, b);
        SDL_FillRect(surface, &dst_rect, fallback_color);
    }
}
