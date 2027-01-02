#include "nexus_compat.h"
#include "nexus_lang.h"
#include "nexus_library.h"
#include "nexus_whdload.h"
#include "nexus_ftp.h"
#include "nexus_vkbd.h"
#include "nexus_bubble.h"
#include "nexus_ui.h"

#include <vita2d.h>
#include <psp2/appmgr.h>
#include <psp2/apputil.h>
#include <psp2/audioout.h>
#include <psp2/common_dialog.h>
#include <psp2/ctrl.h>
#include <psp2/display.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/power.h>
#include <psp2/rtc.h>
#include <psp2/sysmodule.h>
#include <psp2/touch.h>
#include <png.h>
#include <vorbis/vorbisfile.h>
#include <malloc.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <string>
#include <vector>

#include "libretro.h"
#include "sound_buffer.h"
#include "touchpad.h"
#include "whdload.h"
#include "vita/rtg_video.h"
#include "vita/vita_port.h"

#include "sysconfig.h"
#include "sysdeps.h"
#include "options.h"
#include "gui.h"
#include "inputdevice.h"
#include "keyboard.h"
#include "disk.h"
#include "savestate.h"
#include "zfile.h"

extern "C" {
int _newlib_heap_size_user = 128 * 1024 * 1024;
unsigned int sceUserMainThreadStackSize = 1024 * 1024;
volatile int nexus_input_ready = 0;
}

std::vector<std::string> vita_core_options;
bool vita_core_drives = false;
uint32_t vita_render_wait_us = 0;
uint32_t vita_compile_us = 0;
uint32_t vita_compiled = 0;
volatile uint32_t vita_rtg_vblanks = 0;

struct Rect {
    int left, top, right, bottom;
};

extern Rect vita_picture;
extern void vita_set_screen(uint8_t *pixels);
extern bool vita_waited;
extern int screen_is_picasso;
extern float vblank_hz;
extern struct zfile *retro_deserialize_file;
extern void disk_insert(int num, const char *name);
extern void uae_reset(int hardreset, int keyboardreset);
extern void setmousestate(int mouse, int axis, int data, int isabs);
extern "C" void copy_screen_8bit(uint8_t *dst, const uint8_t *src, int bytes, const uint32_t *clut);
extern "C" void copy_screen_16bit_swap(uint8_t *dst, const uint8_t *src, int bytes);
extern "C" void copy_screen_32bit_to_16bit(uint8_t *dst, const uint8_t *src, int bytes);

static vita2d_pgf *g_pgf = NULL;
static char g_sys_kick_dir[NEXUS_MAX_PATH] = NEXUS_KICK_DIR;

static int g_emu_paused = 0;
static int g_emu_turbo = 0;
static int g_turbo_active = 0;
static int g_turbo_saved_vsync = 0;
static int g_turbo_saved_framerate = 0;
static int g_turbo_saved_m68k_speed = 0;
static uint32_t g_turbo_toast_until = 0;
static uint32_t g_shot_toast_until = 0;
static char g_shot_toast_msg[64] = {0};
static void take_screenshot(void);
static int g_emu_exit_mode = 0;
static volatile bool g_audio_mute = false;
static volatile bool g_finishing = false;

static int g_floppy_prev_track[4] = { -1, -1, -1, -1 };
static int g_floppy_prev_motor[4] = { 0, 0, 0, 0 };
static int16_t *g_floppy_ogg_samples = NULL;
static int g_floppy_ogg_frames = 0;
static int g_floppy_ogg_rate = 0;
static int g_floppy_pending_step = 0;
static int g_floppy_pending_motor = 0;
static int g_floppy_pending_read = 0;
static int g_floppy_pending_write = 0;
static uint64_t g_floppy_act_pos = 0;
static uint64_t g_floppy_act_end = 0;
static uint64_t g_floppy_act_step = 0;
static int g_floppy_act_vol = 0;
static int g_floppy_act_kind = 0;
static int g_floppy_ogg_tried = 0;
static int g_is_floppy_media = 0;

static int decode_floppy_ogg_file(const char *path)
{
    OggVorbis_File vf;
    if (ov_fopen(path, &vf) < 0)
        return 0;
    vorbis_info *info = ov_info(&vf, -1);
    if (!info || info->channels <= 0 || info->rate <= 0) {
        ov_clear(&vf);
        return 0;
    }
    int src_rate = (int)info->rate;
    int channels = info->channels;
    int16_t *out = NULL;
    int out_frames = 0;
    int cap = 0;
    char buf[8192];
    for (;;) {
        int bs = 0;
        long bytes = ov_read(&vf, buf, sizeof(buf), 0, 2, 1, &bs);
        if (bytes <= 0)
            break;
        int infr = (int)bytes / (2 * channels);
        if (infr <= 0)
            continue;
        if (out_frames + infr > cap) {
            int ncap = cap ? cap * 2 : 4096;
            while (ncap < out_frames + infr)
                ncap *= 2;
            int16_t *nb = (int16_t *)realloc(out, (size_t)ncap * sizeof(int16_t));
            if (!nb) {
                free(out);
                ov_clear(&vf);
                return 0;
            }
            out = nb;
            cap = ncap;
        }
        const int16_t *in = (const int16_t *)buf;
        for (int i = 0; i < infr; i++) {
            int32_t sum = 0;
            for (int ch = 0; ch < channels; ch++)
                sum += in[i * channels + ch];
            out[out_frames + i] = (int16_t)(sum / channels);
        }
        out_frames += infr;
    }
    int cl = ov_clear(&vf);
    if (cl < 0 || out_frames <= 0) {
        free(out);
        return 0;
    }
    g_floppy_ogg_samples = out;
    g_floppy_ogg_frames = out_frames;
    g_floppy_ogg_rate = src_rate;
    return 1;
}

static void floppy_audio_init(void)
{
    if (g_floppy_ogg_samples || g_floppy_ogg_tried)
        return;
    g_floppy_ogg_tried = 1;
    if (decode_floppy_ogg_file("app0:/data/sounds/floppy_drive.ogg"))
        return;
    if (decode_floppy_ogg_file("app0:data/sounds/floppy_drive.ogg"))
        return;
    if (decode_floppy_ogg_file("ux0:app/AMGNXS001/data/sounds/floppy_drive.ogg"))
        return;
    if (decode_floppy_ogg_file("ux0:data/amiganexus/sounds/floppy_drive.ogg"))
        return;
    decode_floppy_ogg_file("ux0:data/uae4all/sounds/floppy_drive.ogg");
}

static void floppy_audio_reset(void)
{
    g_floppy_pending_step = 0;
    g_floppy_pending_motor = 0;
    g_floppy_pending_read = 0;
    g_floppy_pending_write = 0;
    g_floppy_act_pos = 0;
    g_floppy_act_end = 0;
    g_floppy_act_step = 0;
    g_floppy_act_vol = 0;
    g_floppy_act_kind = 0;
}

static void floppy_audio_shutdown(void)
{
    floppy_audio_reset();
    free(g_floppy_ogg_samples);
    g_floppy_ogg_samples = NULL;
    g_floppy_ogg_frames = 0;
    g_floppy_ogg_rate = 0;
    g_floppy_ogg_tried = 0;
}

static void floppy_start_segment(int event, int output_rate)
{
    if (!g_floppy_ogg_samples || g_floppy_ogg_frames <= 0 || g_floppy_ogg_rate <= 0 || output_rate <= 0)
        return;
    int start_sec = (event == 2) ? 0 : (event == 4) ? 8 : 3;
    int len_ms = (event == 2) ? 2800 : (event == 1) ? 500 : 900;
    int base_vol = (event == 1) ? 950 : (event == 2) ? 500 : (event == 4) ? 340 : 300;
    int start = start_sec * g_floppy_ogg_rate;
    int len = (len_ms * g_floppy_ogg_rate) / 1000;
    if (start >= g_floppy_ogg_frames)
        start = 0;
    if (len > g_floppy_ogg_frames - start)
        len = g_floppy_ogg_frames - start;
    if (len <= 0)
        return;
    g_floppy_act_pos = ((uint64_t)start) << 32;
    g_floppy_act_end = ((uint64_t)(start + len)) << 32;
    g_floppy_act_step = ((uint64_t)g_floppy_ogg_rate << 32) / (uint32_t)output_rate;
    g_floppy_act_vol = (base_vol * 35) / 100;
    g_floppy_act_kind = event;
}

static void update_floppy_audio_state(void)
{
    if (!g_is_floppy_media || !g_nexus_settings.floppy_sound || g_emu_turbo) {
        floppy_audio_reset();
        return;
    }
    if (!g_floppy_ogg_samples && !g_floppy_ogg_tried)
        floppy_audio_init();
    int any_motor = 0;
    int any_write = 0;
    for (int d = 0; d < 4; d++) {
        int tr = gui_data.drive_track[d];
        int mt = gui_data.drive_motor[d] ? 1 : 0;
        int wr = gui_data.drive_writing[d] ? 1 : 0;
        if (mt) {
            any_motor = 1;
            if (wr)
                any_write = 1;
        }
        if (mt && !g_floppy_prev_motor[d]) {
            if (g_floppy_pending_motor < 8)
                g_floppy_pending_motor++;
        }
        if (g_floppy_prev_track[d] >= 0 && tr >= 0 && tr != g_floppy_prev_track[d] && mt) {
            if (g_floppy_pending_step < 8)
                g_floppy_pending_step++;
        }
        g_floppy_prev_track[d] = tr;
        g_floppy_prev_motor[d] = mt;
    }
    if (any_motor) {
        if (g_floppy_act_kind == 0 && g_floppy_pending_step == 0 && g_floppy_pending_motor == 0 &&
            g_floppy_pending_read == 0 && g_floppy_pending_write == 0) {
            if (any_write)
                g_floppy_pending_write = 1;
            else
                g_floppy_pending_read = 1;
        }
    } else {
        g_floppy_pending_read = 0;
        g_floppy_pending_write = 0;
    }
}

static int16_t next_floppy_sample(void)
{
    if (!g_floppy_ogg_samples || g_floppy_ogg_frames <= 0)
        return 0;
    if (g_floppy_pending_step > 0 && (g_floppy_act_kind == 0 || g_floppy_act_kind == 3)) {
        g_floppy_pending_step--;
        floppy_start_segment(1, 44100);
    } else if (g_floppy_act_kind == 0) {
        if (g_floppy_pending_motor > 0) {
            g_floppy_pending_motor--;
            floppy_start_segment(2, 44100);
        } else if (g_floppy_pending_read > 0) {
            g_floppy_pending_read--;
            floppy_start_segment(3, 44100);
        } else if (g_floppy_pending_write > 0) {
            g_floppy_pending_write--;
            floppy_start_segment(4, 44100);
        }
    }
    if (g_floppy_act_kind == 0)
        return 0;
    uint32_t idx = (uint32_t)(g_floppy_act_pos >> 32);
    if (g_floppy_act_pos >= g_floppy_act_end || (int)idx >= g_floppy_ogg_frames) {
        g_floppy_act_kind = 0;
        return 0;
    }
    int32_t v = ((int32_t)g_floppy_ogg_samples[idx] * g_floppy_act_vol * g_nexus_settings.floppy_vol) / 100000;
    g_floppy_act_pos += g_floppy_act_step;
    if (v > 32767) v = 32767;
    if (v < -32768) v = -32768;
    return (int16_t)v;
}

enum { RATE = 44100, OUT_FRAMES = 256, RING_FRAMES = 8192 };
static int16_t ring[RING_FRAMES][2];
static volatile uint32_t ring_read = 0, ring_write = 0;
static volatile uint32_t underruns = 0;
static SoundReserve reserve;
static uint32_t sound_left = ~0u;
static bool sound_full = false;
static volatile bool sounding = false;
static uint32_t frame_audio = 0;
static uint64_t audio_wait_us = 0;
static SceUID g_audio_thr = -1;

static int audio_thread(SceSize, void *)
{
    static int16_t out[2][OUT_FRAMES][2];
    int port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_BGM, OUT_FRAMES, RATE, SCE_AUDIO_OUT_MODE_STEREO);
    if (port < 0)
        printf("audio port: 0x%08X\n", port);
    for (int n = 0;; n ^= 1) {
        uint32_t queued = __atomic_load_n(&ring_write, __ATOMIC_ACQUIRE) - ring_read;
        uint32_t take = std::min<uint32_t>(queued, OUT_FRAMES);
        if (g_audio_mute) {
            memset(out[n], 0, sizeof(out[n]));
            __atomic_store_n(&ring_read, ring_read + queued, __ATOMIC_RELEASE);
            __atomic_store_n(&sound_left, reserve.limit, __ATOMIC_RELAXED);
        } else {
            for (uint32_t i = 0; i < take; i++)
                memcpy(out[n][i], ring[(ring_read + i) % RING_FRAMES], 4);
            memset(out[n][take], 0, (OUT_FRAMES - take) * 4);
            if (take < OUT_FRAMES && sounding)
                underruns = underruns + 1;
            __atomic_store_n(&ring_read, ring_read + take, __ATOMIC_RELEASE);
            if (queued - take < __atomic_load_n(&sound_left, __ATOMIC_RELAXED))
                __atomic_store_n(&sound_left, queued - take, __ATOMIC_RELAXED);
        }
        if (port < 0)
            sceKernelDelayThread(1000000ll * OUT_FRAMES / RATE);
        else
            sceAudioOutOutput(port, out[n]);
    }
    return 0;
}

static size_t audio_batch(const int16_t *data, size_t frames)
{
    if (g_audio_mute || __atomic_load_n(&g_emu_turbo, __ATOMIC_RELAXED))
        return frames;
    uint64_t t = sceKernelGetProcessTimeWide();
    int mvol = g_nexus_settings.master_vol;
    if (mvol < 0) mvol = 0;
    if (mvol > 100) mvol = 100;
    int fvol = g_nexus_settings.floppy_vol;
    int use_floppy = g_is_floppy_media && g_nexus_settings.floppy_sound && fvol > 0 && !g_emu_turbo;
    for (size_t i = 0; i < frames; i++) {
        while (ring_write - __atomic_load_n(&ring_read, __ATOMIC_ACQUIRE) >= reserve.limit) {
            vita_waited = sound_full = true;
            sceKernelDelayThread(500);
        }
        if (use_floppy || mvol != 100) {
            int16_t fm = use_floppy ? next_floppy_sample() : 0;
            int32_t l = ((int32_t)data[i * 2 + 0] * mvol) / 100 + fm;
            int32_t r = ((int32_t)data[i * 2 + 1] * mvol) / 100 + fm;
            if (l > 32767) l = 32767; else if (l < -32768) l = -32768;
            if (r > 32767) r = 32767; else if (r < -32768) r = -32768;
            ring[ring_write % RING_FRAMES][0] = (int16_t)l;
            ring[ring_write % RING_FRAMES][1] = (int16_t)r;
        } else {
            memcpy(ring[ring_write % RING_FRAMES], data + i * 2, 4);
        }
        __atomic_store_n(&ring_write, ring_write + 1, __ATOMIC_RELEASE);
    }
    audio_wait_us += sceKernelGetProcessTimeWide() - t;
    frame_audio += (uint32_t)frames;
    return frames;
}

static void audio_sample(int16_t l, int16_t r)
{
    int16_t s[2] = { l, r };
    audio_batch(s, 1);
}

static vita2d_texture *tex[2] = { NULL, NULL };
static int tex_index = 0;
static volatile uint32_t rtg_us = 0, rtg_shown = 0;
static uint32_t copy_us = 0, draw_us = 0, show_wait_us = 0;
static unsigned video_w = 768, video_h = 280;
static volatile int shown_fps = 0;

enum { CORE_W = 768, CORE_H = 280, MIN_H = 180 };

static Rect join_rect(const Rect &a, const Rect &b)
{
    return { std::min(a.left, b.left), std::min(a.top, b.top), std::max(a.right, b.right), std::max(a.bottom, b.bottom) };
}

static bool plain_line(const uint16_t *p, int left, int right)
{
    for (int x = left + 1; x < right; x++)
        if (p[x] != p[left])
            return false;
    return true;
}

static Rect picture_part(const uint8_t *data, size_t pitch, Rect now)
{
    static const Rect none = { CORE_W, CORE_H, 0, 0 };
    static Rect recent[2] = { none, none };
    static int frames = 0;
    now.left = std::max(now.left, 0);
    now.top = std::max(now.top, 0);
    now.right = std::min(now.right, (int)CORE_W);
    now.bottom = std::min(now.bottom, (int)CORE_H);
    if (now.right <= now.left || now.bottom <= now.top)
        now = { 64, 18, 704, 274 };
    if (++frames >= 25) {
        frames = 0;
        recent[0] = recent[1];
        recent[1] = now;
    } else {
        recent[1] = join_rect(recent[1], now);
    }
    Rect r = join_rect(recent[0], recent[1]);

    struct Used {
        Rect screen;
        int top, bottom, frames;
    };
    static Used used[8];
    static int next = 0;
    Used *u = NULL;
    for (Used &k : used)
        if (k.frames && !memcmp(&k.screen, &r, sizeof r))
            u = &k;
    if (!u) {
        u = &used[next++ % 8];
        *u = { r, r.bottom, r.top, 1 };
    }
    const auto line = [&](int y) { return (const uint16_t *)(data + y * pitch); };
    for (int y = r.top; y < u->top; y++)
        if (!plain_line(line(y), r.left, r.right))
            u->top = y;
    for (int y = r.bottom; y > u->bottom && y > u->top; y--)
        if (!plain_line(line(y - 1), r.left, r.right))
            u->bottom = y;
    if (u->bottom > u->top && u->frames < 200)
        u->frames++;
    if (u->frames >= 150) {
        r.top = std::max(r.top, u->top - 2);
        r.bottom = std::min(r.bottom, u->bottom + 2);
    }
    const int missing = MIN_H - (r.bottom - r.top);
    if (missing > 0) {
        r.top = std::min(std::max(r.top - missing / 2, 0), CORE_H - MIN_H);
        r.bottom = r.top + MIN_H;
    }
    return r;
}

static float part[4];

static void follow_part(const Rect &r)
{
    const float want[4] = { (float)r.left, (float)r.top, (float)r.right, (float)r.bottom };
    for (int i = 0; i < 4; i++) {
        const float d = want[i] - part[i];
        part[i] = part[2] <= 0 || fabsf(d) < 0.5f ? want[i] : part[i] + d * 0.2f;
    }
}

static void draw_led_pill(vita2d_pgf *pgf, float x, float y, const char *label, int active, uint32_t on_col)
{
    void *f = pgf ? (void *)pgf : (void *)g_pgf;
    if (!f)
        return;
    uint32_t bg = 0xB8101620u;
    uint32_t dot = active ? on_col : 0xFF3A4452u;
    vita2d_draw_rectangle(x, y, 52, 18, bg);
    vita2d_draw_fill_circle(x + 9, y + 9, 4.0f, dot);
    if (active)
        vita2d_draw_fill_circle(x + 8, y + 8, 1.5f, 0xFFFFFFFFu);
    nexus_font_draw_fitted(f, (int)(x + 15.0f), (int)(y + 14), 34.0f, 1, active ? 0xFFFFFFFFu : 0xFF8C9AADu, 0.62f, label);
}

static void apply_turbo_state(int enable)
{
    int want = enable ? 1 : 0;
    __atomic_store_n(&g_emu_turbo, want, __ATOMIC_RELEASE);
    if (want == g_turbo_active)
        return;
    if (want) {
        g_turbo_saved_vsync = changed_prefs.gfx_apmode[0].gfx_vsync;
        g_turbo_saved_framerate = changed_prefs.gfx_framerate;
        g_turbo_saved_m68k_speed = changed_prefs.m68k_speed;
        changed_prefs.gfx_apmode[0].gfx_vsync = 1;
        currprefs.gfx_apmode[0].gfx_vsync = 1;
        changed_prefs.gfx_framerate = 4;
        currprefs.gfx_framerate = 4;
        if (changed_prefs.m68k_speed < 0)
            changed_prefs.m68k_speed = 0;
        set_config_changed();
        sounding = false;
        g_turbo_active = 1;
    } else {
        changed_prefs.gfx_apmode[0].gfx_vsync = g_turbo_saved_vsync;
        currprefs.gfx_apmode[0].gfx_vsync = g_turbo_saved_vsync;
        changed_prefs.gfx_framerate = g_turbo_saved_framerate;
        currprefs.gfx_framerate = g_turbo_saved_framerate;
        changed_prefs.m68k_speed = g_turbo_saved_m68k_speed;
        set_config_changed();
        g_turbo_active = 0;
        reserve.interrupted();
    }
}

static void apply_filter(void)
{
    SceGxmTextureFilter filt = (g_nexus_settings.filter_mode == NEXUS_FILTER_LINEAR)
        ? SCE_GXM_TEXTURE_FILTER_LINEAR
        : SCE_GXM_TEXTURE_FILTER_POINT;
    for (auto &t : tex) {
        if (t)
            vita2d_texture_set_filters(t, filt, filt);
    }
}

static void place_picture(vita2d_texture *t, unsigned width, unsigned height, bool rtg)
{
    if (!t || !width || !height)
        return;

    int vkbd_on = nexus_vkbd_is_visible();
    int vkbd_top = vkbd_on && nexus_vkbd_is_top();
    float view_y = vkbd_top ? 240.0f : 0.0f;
    float room = vkbd_on ? 304.0f : 544.0f;

    float dx = 0.0f, dy = view_y, dw = 960.0f, dh = room;
    float tex_x = 0.0f, tex_y = 0.0f, tex_w = (float)width, tex_h = (float)height;
    float sx = 1.0f, sy = 1.0f;

    if (rtg) {
        if (g_nexus_settings.picture_mode == NEXUS_PIC_AUTO169 && !vkbd_on) {
            dx = 0.0f;
            dy = 0.0f;
            dw = 960.0f;
            dh = 544.0f;
        } else {
            float scale = std::min(960.0f / (float)width, room / (float)height);
            dw = floorf((float)width * scale);
            dh = floorf((float)height * scale);
            dx = floorf((960.0f - dw) * 0.5f);
            dy = view_y + floorf((room - dh) * 0.5f);
        }
        sx = dw / tex_w;
        sy = dh / tex_h;
    } else {
        float pleft = part[0], ptop = part[1], pw = part[2] - part[0], ph = part[3] - part[1];
        if (pw <= 1.0f || ph <= 1.0f) {
            pleft = 0.0f;
            ptop = 0.0f;
            pw = (float)width;
            ph = (float)height;
        }
        if (g_nexus_settings.picture_mode == NEXUS_PIC_FULL43) {
            pleft = (width > 128) ? 64.0f : 0.0f;
            ptop = (height > 24) ? 12.0f : 0.0f;
            pw = std::min(640.0f, std::max(1.0f, (float)width - pleft * 2.0f));
            ph = std::min(256.0f, std::max(1.0f, (float)height - ptop));
        }
        if (pleft < 0.0f) pleft = 0.0f;
        if (ptop < 0.0f) ptop = 0.0f;
        if (pleft + pw > (float)width) pw = std::max(1.0f, (float)width - pleft);
        if (ptop + ph > (float)height) ph = std::max(1.0f, (float)height - ptop);
        tex_x = pleft;
        tex_y = ptop;
        tex_w = pw;
        tex_h = ph;
        const float aspect = 270.0f / 768.0f * (4.0f / 3.0f) * (vblank_hz > 55.0f ? 0.89f : 1.0f);
        sy = room / ph;
        if (vkbd_on) {
            sx = std::min(sy * aspect, 960.0f / pw);
        } else if (g_nexus_settings.picture_mode == NEXUS_PIC_PIXEL11) {
            sx = 1.0f;
            sy = 2.0f;
            if (ph > 272.0f) {
                tex_y += (ph - 272.0f) * 0.5f;
                tex_h = 272.0f;
            }
        } else if (g_nexus_settings.picture_mode == NEXUS_PIC_AUTO169) {
            sx = 960.0f / tex_w;
        } else {
            sx = std::min(sy * aspect, 960.0f / tex_w);
        }
        dw = tex_w * sx;
        dh = tex_h * sy;
        dx = (float)(int)((960.0f - dw) * 0.5f);
        dy = view_y + (float)(int)((room - dh) * 0.5f);
    }

    vita2d_draw_texture_part_scale(t, dx, dy, tex_x, tex_y, tex_w, tex_h, sx, sy);

    if (g_nexus_settings.scanlines != NEXUS_SCAN_OFF) {
        uint32_t alpha = (g_nexus_settings.scanlines == NEXUS_SCAN_CRT) ? 110u : 52u;
        uint32_t scol = (alpha << 24);
        for (int y = (int)dy; y < (int)(dy + dh); y += 2) {
            vita2d_draw_rectangle(dx, (float)y, dw, 1.0f, scol);
        }
    }
}

static void draw_picture(vita2d_texture *t, unsigned width, unsigned height, bool rtg, uint32_t now_ms)
{
    vita2d_start_drawing();
    vita2d_clear_screen();
    place_picture(t, width, height, rtg);

    int turbo_on = __atomic_load_n(&g_emu_turbo, __ATOMIC_ACQUIRE);
    uint32_t toast_until = __atomic_load_n(&g_turbo_toast_until, __ATOMIC_ACQUIRE);

    if (g_nexus_settings.show_leds && !g_emu_paused && !nexus_vkbd_is_visible() && g_pgf) {
        float lx = 10.0f;
        float ly = 516.0f;
        draw_led_pill(g_pgf, lx, ly, "PWR", gui_data.powerled > 0 ? 1 : 0, 0xFF55EE32u); lx += 56.0f;
        if (!g_nexus_launch.is_cd) {
            draw_led_pill(g_pgf, lx, ly, "DF0", gui_data.drive_motor[0] > 0 ? 1 : 0, 0xFF1498FFu); lx += 56.0f;
            for (int d = 1; d < 4; d++) {
                if (currprefs.floppyslots[d].dfxtype >= 0 && currprefs.floppyslots[d].df[0]) {
                    char dlbl[8];
                    snprintf(dlbl, sizeof(dlbl), "DF%d", d);
                    draw_led_pill(g_pgf, lx, ly, dlbl, gui_data.drive_motor[d] > 0 ? 1 : 0, 0xFF1498FFu);
                    lx += 56.0f;
                }
            }
        }
        if (g_nexus_launch.is_whdload || g_nexus_launch.is_hdf || gui_data.hd >= 0) {
            draw_led_pill(g_pgf, lx, ly, "HD", gui_data.hd > 0 ? 1 : 0, 0xFFFFD200u); lx += 56.0f;
        }
        if (g_nexus_launch.is_cd || gui_data.cd >= 0) {
            draw_led_pill(g_pgf, lx, ly, "CD", gui_data.cd > 0 ? 1 : 0, 0xFFFFAA40u); lx += 56.0f;
        }
        if (currprefs.cachesize > 0) {
            draw_led_pill(g_pgf, lx, ly, "JIT", 1, 0xFF3BFFFAu); lx += 56.0f;
        }
        if (turbo_on) {
            draw_led_pill(g_pgf, lx, ly, "FF", 1, 0xFF3BEBFFu);
        }
    }

    if (g_nexus_settings.show_fps && !g_emu_paused && shown_fps > 0 && g_pgf) {
        char fps_txt[32];
        snprintf(fps_txt, sizeof(fps_txt), "%d FPS", shown_fps);
        vita2d_draw_rectangle(872, 10, 78, 22, 0xC0101620u);
        nexus_font_draw_fitted(g_pgf, 874, 26, 74.0f, 1, 0xFF64FFDAu, 0.78f, fps_txt);
    }

    if (turbo_on && !g_emu_paused && !g_finishing && g_pgf) {
        float bx = (g_nexus_settings.show_fps && shown_fps > 0) ? 774.0f : 860.0f;
        vita2d_draw_rectangle(bx, 10, 90, 22, 0xD4101A28u);
        vita2d_draw_rectangle(bx, 10, 90, 2, 0xFF3BEBFFu);
        vita2d_draw_fill_circle(bx + 12.0f, 22.0f, 4.0f, 0xFF3BEBFFu);
        nexus_font_draw_fitted(g_pgf, (int)(bx + 20.0f), 26, 66.0f, 1, 0xFF3BEBFFu, 0.76f, "TURBO");
    }

    if (toast_until && (int32_t)(toast_until - now_ms) > 0 && !g_emu_paused && !g_finishing && g_pgf) {
        const char *tmsg = turbo_on ? "FAST FORWARD: ON" : "FAST FORWARD: OFF";
        uint32_t brd = turbo_on ? 0xFF3BEBFFu : 0xFF8C9AADu;
        uint32_t txt = turbo_on ? 0xFF3BEBFFu : 0xFFE8F0F8u;
        vita2d_draw_rectangle(330, 12, 300, 28, 0xE60B1828u);
        vita2d_draw_rectangle(330, 12, 300, 2, brd);
        vita2d_draw_rectangle(330, 38, 300, 2, brd);
        nexus_font_draw_fitted(g_pgf, 338, 31, 284.0f, 1, txt, 0.80f, tmsg);
    }

    uint32_t shot_until = __atomic_load_n(&g_shot_toast_until, __ATOMIC_ACQUIRE);
    if (shot_until && (int32_t)(shot_until - now_ms) > 0 && !g_emu_paused && !g_finishing && g_pgf) {
        char smsg[64];
        smsg[0] = '\0';
        snprintf(smsg, sizeof(smsg), "%s", g_shot_toast_msg);
        vita2d_draw_rectangle(330, 46, 300, 28, 0xE60B1828u);
        vita2d_draw_rectangle(330, 46, 300, 2, 0xFF55EE32u);
        vita2d_draw_rectangle(330, 72, 300, 2, 0xFF55EE32u);
        nexus_font_draw_fitted(g_pgf, 338, 65, 284.0f, 1, 0xFF9CFF8Au, 0.80f, smsg);
    }

    if (nexus_vkbd_is_visible()) {
        nexus_vkbd_draw(g_pgf, now_ms);
    }

    if (g_finishing && g_pgf) {
        vita2d_draw_rectangle(280, 240, 400, 64, 0xEE0B1828u);
        vita2d_draw_rectangle(280, 240, 400, 2, 0xFF00C8F0u);
        vita2d_draw_rectangle(280, 302, 400, 2, 0xFF00C8F0u);
        const char *msg = "Flushing disk writes...";
        nexus_font_draw_fitted(g_pgf, 292, 280, 376.0f, 1, 0xFFFFFFFFu, 0.85f, msg);
    }

    vita2d_end_drawing();
    vita2d_swap_buffers();
}

static void rtg_convert(const RtgFrame &f, uint8_t *dst, int pitch)
{
    const int step = f.bytes_per_pixel == 2 ? 128 : 64;
    const int bytes = (f.width * f.bytes_per_pixel + step - 1) & ~(step - 1);
    const uint8_t *src = f.src;
    for (int y = 0; y < f.height; y++, src += f.bytes_per_row, dst += pitch) {
        if (f.bytes_per_pixel == 1) copy_screen_8bit(dst, src, bytes, f.clut);
        else if (f.bytes_per_pixel == 2) copy_screen_16bit_swap(dst, src, bytes);
        else copy_screen_32bit_to_16bit(dst, src, bytes);
    }
}

static RtgFrame rtg_frame;
static SceUID rtg_start = -1, rtg_frame_lock, rtg_busy_lock;
static volatile bool rtg_active = false;
static SceUID show_start = -1, show_idle;
static struct {
    const uint8_t *data;
    unsigned width, height;
    size_t pitch;
    Rect picture;
} to_show;

static void wait_for_picture(void)
{
    if (show_start < 0)
        return;
    sceKernelWaitSema(show_idle, 1, NULL);
    sceKernelSignalSema(show_idle, 1);
}

static int rtg_thread(SceSize, void *)
{
    static RtgFrame f;
    for (;;) {
        sceKernelWaitSema(rtg_start, 1, NULL);
        while (rtg_active) {
            sceDisplayWaitVblankStart();
            vita_rtg_vblanks = vita_rtg_vblanks + 1;
            sceKernelLockMutex(rtg_busy_lock, 1, NULL);
            if (rtg_active) {
                sceKernelLockMutex(rtg_frame_lock, 1, NULL);
                f = rtg_frame;
                sceKernelUnlockMutex(rtg_frame_lock, 1);
                const uint64_t t0 = sceKernelGetProcessTimeWide();
                tex_index ^= 1;
                vita2d_texture *t = tex[tex_index];
                rtg_convert(f, (uint8_t *)vita2d_texture_get_datap(t), vita2d_texture_get_stride(t));
                draw_picture(t, f.width, f.height, true, nexus_get_ticks_ms());
                rtg_us += (uint32_t)(sceKernelGetProcessTimeWide() - t0);
                rtg_shown++;
            }
            sceKernelUnlockMutex(rtg_busy_lock, 1);
        }
    }
    return 0;
}

bool vita_rtg_show(const RtgFrame &f)
{
    if (f.width > 1280 || f.height > 1024)
        return false;
    if (rtg_start < 0) {
        rtg_start = sceKernelCreateSema("rtg start", 0, 0, 1, NULL);
        rtg_frame_lock = sceKernelCreateMutex("rtg frame", 0, 0, NULL);
        rtg_busy_lock = sceKernelCreateMutex("rtg busy", 0, 0, NULL);
        SceUID t = sceKernelCreateThread("rtg", rtg_thread, 0x10000100 - 10, 64 * 1024, 0, SCE_KERNEL_CPU_MASK_USER_2, NULL);
        sceKernelStartThread(t, 0, NULL);
    }
    sceKernelLockMutex(rtg_frame_lock, 1, NULL);
    rtg_frame = f;
    sceKernelUnlockMutex(rtg_frame_lock, 1);
    video_w = f.width;
    video_h = f.height;
    if (!rtg_active) {
        wait_for_picture();
        rtg_active = true;
        sceKernelSignalSema(rtg_start, 1);
    }
    return true;
}

void vita_rtg_stop(void)
{
    if (!rtg_active)
        return;
    rtg_active = false;
    sceKernelLockMutex(rtg_busy_lock, 1, NULL);
    sceKernelUnlockMutex(rtg_busy_lock, 1);
}

static int show_thread(SceSize, void *)
{
    for (;;) {
        sceKernelWaitSema(show_start, 1, NULL);
        __sync_synchronize();
        const uint64_t t0 = sceKernelGetProcessTimeWide();
        const auto f = to_show;
        tex_index ^= 1;
        vita2d_texture *t = tex[tex_index];
        uint8_t *dst = (uint8_t *)vita2d_texture_get_datap(t);
        const unsigned stride = vita2d_texture_get_stride(t);
        for (unsigned y = 0; y < f.height; y++)
            memcpy(dst + y * stride, f.data + y * f.pitch, f.width * 2);
        if (f.width == CORE_W && f.height == CORE_H)
            follow_part(picture_part(f.data, f.pitch, f.picture));
        const uint64_t t1 = sceKernelGetProcessTimeWide();
        copy_us += (uint32_t)(t1 - t0);
        draw_picture(t, f.width, f.height, false, nexus_get_ticks_ms());
        draw_us += (uint32_t)(sceKernelGetProcessTimeWide() - t1);
        __sync_synchronize();
        sceKernelSignalSema(show_idle, 1);
    }
    return 0;
}

static void video_refresh(const void *data, unsigned width, unsigned height, size_t pitch)
{
    if (!data || !width || !height || width > 1280 || height > 1024)
        return;
    if (screen_is_picasso)
        return;
    vita_rtg_stop();
    static uint8_t *buffer[2] = { NULL, NULL };
    if (show_start < 0) {
        buffer[0] = (uint8_t *)data;
        buffer[1] = (uint8_t *)memalign(64, 1280 * 1024 * 2);
        if (!buffer[1])
            abort();
        memset(buffer[1], 0, 1280 * 1024 * 2);
        show_idle = sceKernelCreateSema("picture shown", 0, 1, 1, NULL);
        show_start = sceKernelCreateSema("picture", 0, 0, 1, NULL);
        sceKernelStartThread(sceKernelCreateThread("picture", show_thread, 0x10000100 - 10, 64 * 1024, 0, SCE_KERNEL_CPU_MASK_USER_2, NULL), 0, NULL);
    }
    const uint64_t t0 = sceKernelGetProcessTimeWide();
    sceKernelWaitSema(show_idle, 1, NULL);
    show_wait_us += (uint32_t)(sceKernelGetProcessTimeWide() - t0);
    video_w = width;
    video_h = height;
    to_show = { (const uint8_t *)data, width, height, pitch, vita_picture };
    vita_set_screen(buffer[data == buffer[0]]);
    __sync_synchronize();
    sceKernelSignalSema(show_start, 1);
}

static SceCtrlData pad;
static SceCtrlData pad2;
static uint32_t prev_btn = 0;
static unsigned ignored = ~0u;
static int prev_touch = 0;
static bool menu_wanted = false;
static Touchpad touch_mouse;
static int old_space = 0;
static float g_mouse_acc_x = 0.0f;
static float g_mouse_acc_y = 0.0f;

static float mouse_sens_scale(int sens)
{
    static const float tbl[4] = { 0.5f, 1.0f, 1.5f, 2.2f };
    if (sens < 0) sens = 0;
    if (sens > 3) sens = 3;
    return tbl[sens];
}

static int16_t autofire_pulse(void)
{
    static const uint32_t half_ms[3] = { 83u, 42u, 25u };
    int spd = g_nexus_settings.autofire_speed;
    if (spd < 0) spd = 0;
    if (spd > 2) spd = 2;
    return (int16_t)(((nexus_get_ticks_ms() / half_ms[spd]) & 1u) == 0u);
}

static const int g_key_ak[NEXUS_KEY_COUNT] = {
    -1, AK_SPC, AK_RET, AK_ESC, AK_TAB, AK_BS, AK_DEL,
    AK_UP, AK_DN, AK_LF, AK_RT,
    AK_F1, AK_F2, AK_F3, AK_F4, AK_F5, AK_F6, AK_F7, AK_F8, AK_F9, AK_F10,
    AK_A, AK_B, AK_C, AK_D, AK_E, AK_F, AK_G, AK_H, AK_I, AK_J, AK_K, AK_L, AK_M,
    AK_N, AK_O, AK_P, AK_Q, AK_R, AK_S, AK_T, AK_U, AK_V, AK_W, AK_X, AK_Y, AK_Z,
    AK_LALT, AK_RALT, AK_LSH, AK_RSH, AK_CTRL, AK_LAMI, AK_RAMI, AK_HELP,
    AK_0, AK_1, AK_2, AK_3, AK_4, AK_5, AK_6, AK_7, AK_8, AK_9
};

static int eff_btn_key_id(int b)
{
    if (b < 0 || b >= NEXUS_KEYMAP_BUTTONS)
        return NEXUS_KEY_NONE;
    int k = g_nexus_launch.hw.map_keys[b];
    if (k >= 0 && k < NEXUS_KEY_COUNT)
        return k;
    return g_nexus_settings.map_keys[b];
}

static int btn_mask_for_map(int map_id)
{
    switch (map_id) {
    case NEXUS_BTN_CROSS: return SCE_CTRL_CROSS;
    case NEXUS_BTN_CIRCLE: return SCE_CTRL_CIRCLE;
    case NEXUS_BTN_SQUARE: return SCE_CTRL_SQUARE;
    case NEXUS_BTN_TRIANGLE: return SCE_CTRL_TRIANGLE;
    case NEXUS_BTN_L: return SCE_CTRL_LTRIGGER;
    case NEXUS_BTN_R: return SCE_CTRL_RTRIGGER;
    default: return 0;
    }
}

static bool pressed(unsigned button)
{
    return button != 0 && (pad.buttons & ~ignored & button) != 0;
}

static void read_buttons(void)
{
    memset(&pad, 0, sizeof(pad));
    sceCtrlPeekBufferPositive(0, &pad, 1);
    ignored &= pad.buttons;

    memset(&pad2, 0, sizeof(pad2));
    if (g_nexus_settings.p2_mode == 2 && !nexus_vkbd_is_visible() && !menu_wanted) {
        SceCtrlPortInfo pinfo;
        memset(&pinfo, 0, sizeof(pinfo));
        int p2_port = 2;
        if (sceCtrlGetControllerPortInfo(&pinfo) >= 0 && pinfo.port[0] != SCE_CTRL_TYPE_UNPAIRED)
            p2_port = (pinfo.port[1] != SCE_CTRL_TYPE_UNPAIRED) ? 1 : 2;
        sceCtrlPeekBufferPositiveExt2(p2_port, &pad2, 1);
    }

    uint32_t raw_held = pad.buttons;
    uint32_t raw_newly = raw_held & ~prev_btn;
    prev_btn = raw_held;

    SceTouchData fingers, rear;
    memset(&fingers, 0, sizeof(fingers));
    memset(&rear, 0, sizeof(rear));
    int has_touch_err = sceTouchPeek(SCE_TOUCH_PORT_FRONT, &fingers, 1);
    int has_rear_err = sceTouchPeek(SCE_TOUCH_PORT_BACK, &rear, 1);
    int t_down = (has_touch_err >= 0 && fingers.reportNum > 0);
    int t_click = t_down && !prev_touch;
    int tx = t_down ? (fingers.report[0].x / 2) : 0;
    int ty = t_down ? (fingers.report[0].y / 2) : 0;
    prev_touch = t_down;

    if (raw_newly & SCE_CTRL_SELECT) {
        menu_wanted = true;
        touchpad_reset();
        return;
    }

    if (raw_newly & SCE_CTRL_START) {
        if (!g_nexus_launch.is_cd32 || nexus_vkbd_is_visible()) {
            nexus_vkbd_toggle();
            ignored |= SCE_CTRL_START;
            touchpad_reset();
            if (nexus_vkbd_is_visible()) {
                old_space = 0;
                inputdevice_do_keyboard(AK_SPC, 0);
            }
        }
    }

    if (!nexus_vkbd_is_visible() &&
        (raw_held & SCE_CTRL_RTRIGGER) && (raw_held & SCE_CTRL_SQUARE) &&
        (raw_newly & (SCE_CTRL_RTRIGGER | SCE_CTRL_SQUARE))) {
        int next_turbo = !__atomic_load_n(&g_emu_turbo, __ATOMIC_RELAXED);
        apply_turbo_state(next_turbo);
        __atomic_store_n(&g_turbo_toast_until, nexus_get_ticks_ms() + 1800u, __ATOMIC_RELEASE);
        ignored |= (SCE_CTRL_RTRIGGER | SCE_CTRL_SQUARE);
    }

    if (!nexus_vkbd_is_visible() &&
        (raw_held & SCE_CTRL_RTRIGGER) && (raw_held & SCE_CTRL_TRIANGLE) &&
        (raw_newly & (SCE_CTRL_RTRIGGER | SCE_CTRL_TRIANGLE))) {
        take_screenshot();
        ignored |= (SCE_CTRL_RTRIGGER | SCE_CTRL_TRIANGLE);
    }

    if (nexus_vkbd_is_visible()) {
        uint32_t vkbd_held = raw_held & ~ignored;
        if (pad.ly < 64) vkbd_held |= SCE_CTRL_UP;
        if (pad.ly > 192) vkbd_held |= SCE_CTRL_DOWN;
        if (pad.lx < 64) vkbd_held |= SCE_CTRL_LEFT;
        if (pad.lx > 192) vkbd_held |= SCE_CTRL_RIGHT;
        static uint32_t vkbd_prev_held = 0;
        uint32_t vkbd_newly = (vkbd_held & ~vkbd_prev_held) | (raw_newly & ~SCE_CTRL_START);
        vkbd_prev_held = vkbd_held;
        int tc = (has_touch_err >= 0) ? (int)fingers.reportNum : 0;
        if (tc > 4) tc = 4;
        int tx_arr[4] = {0}, ty_arr[4] = {0};
        for (int ti = 0; ti < tc; ti++) {
            tx_arr[ti] = fingers.report[ti].x / 2;
            ty_arr[ti] = fingers.report[ti].y / 2;
        }
        int prev_hold = nexus_vkbd_get_mod_hold();
        nexus_vkbd_update_multi(vkbd_newly, vkbd_held, tc, tx_arr, ty_arr, nexus_get_ticks_ms());
        if (nexus_vkbd_get_mod_hold() != prev_hold) {
            g_nexus_settings.vkbd_mod_hold = nexus_vkbd_get_mod_hold();
            nexus_settings_save();
        }
        if (!nexus_vkbd_is_visible()) {
            ignored |= raw_held;
            touchpad_reset();
        }
    }

    touch_mouse = Touchpad();
    static int touch_src = -1;
    int rear_on = g_nexus_settings.rear_touch && has_rear_err >= 0;
    int use_front = t_down;
    int use_rear = !use_front && rear_on && rear.reportNum > 0;
    if (!g_nexus_settings.touch_mouse || menu_wanted || nexus_vkbd_is_visible()) {
        touchpad_reset();
        touch_src = -1;
        g_mouse_acc_x = 0.0f;
        g_mouse_acc_y = 0.0f;
    } else {
        SceTouchData none;
        memset(&none, 0, sizeof(none));
        const SceTouchData *td = &none;
        int src = touch_src >= 0 ? touch_src : 0;
        if (use_front) {
            td = &fingers;
            src = 0;
        } else if (use_rear) {
            td = &rear;
            src = 1;
        }
        if ((use_front || use_rear) && touch_src >= 0 && src != touch_src) {
            touchpad_reset();
            g_mouse_acc_x = 0.0f;
            g_mouse_acc_y = 0.0f;
        }
        touch_src = src;
        touch_mouse = touchpad(*td, 544, sceKernelGetProcessTimeWide());
        float msc = mouse_sens_scale(g_nexus_settings.mouse_sens);
        g_mouse_acc_x += (float)touch_mouse.dx * msc;
        g_mouse_acc_y += (float)touch_mouse.dy * msc;
        int mdx = (int)g_mouse_acc_x;
        int mdy = (int)g_mouse_acc_y;
        g_mouse_acc_x -= (float)mdx;
        g_mouse_acc_y -= (float)mdy;
        if (mdx) setmousestate(0, 0, mdx, 0);
        if (mdy) setmousestate(0, 1, mdy, 0);
    }

    int map_sp = (g_nexus_launch.hw.map_space >= 0) ? g_nexus_launch.hw.map_space : g_nexus_settings.map_space;
    int keys_on = nexus_input_ready && !nexus_vkbd_is_visible();
    int space_want = (keys_on && !g_nexus_launch.is_cd32 && pressed((unsigned)btn_mask_for_map(map_sp))) ? 1 : 0;
    if (space_want != old_space) {
        inputdevice_do_keyboard(AK_SPC, space_want);
        old_space = space_want;
    }
    static int prev_keys[NEXUS_KEYMAP_BUTTONS];
    static int prev_ak[NEXUS_KEYMAP_BUTTONS];
    for (int b = 0; b < NEXUS_KEYMAP_BUTTONS; b++) {
        int kid = eff_btn_key_id(b);
        int ak = (kid > NEXUS_KEY_NONE && kid < NEXUS_KEY_COUNT) ? g_key_ak[kid] : -1;
        int want = (keys_on && ak >= 0 && pressed((unsigned)btn_mask_for_map(b))) ? 1 : 0;
        if (prev_keys[b] && (prev_ak[b] != ak || !want) && prev_ak[b] >= 0)
            inputdevice_do_keyboard(prev_ak[b], 0);
        if (want && (!prev_keys[b] || prev_ak[b] != ak) && ak >= 0)
            inputdevice_do_keyboard(ak, 1);
        prev_keys[b] = want;
        prev_ak[b] = ak;
    }
    (void)t_click;
}

static int16_t stick_axis(uint8_t v);

static void input_poll(void) {}

static int16_t stick_axis(uint8_t v)
{
    return (int16_t)std::max(-32767, std::min(32767, (v - 128) * 256));
}

static int16_t input_state(unsigned port, unsigned device, unsigned index, unsigned id)
{
    if (device == RETRO_DEVICE_ANALOG && index == RETRO_DEVICE_INDEX_ANALOG_RIGHT && port == 0) {
        if (g_nexus_settings.p2_mode > 0)
            return 0;
        int32_t ax = stick_axis(id == RETRO_DEVICE_ID_ANALOG_X ? pad.rx : pad.ry);
        int32_t scaled = (int32_t)((float)ax * mouse_sens_scale(g_nexus_settings.mouse_sens));
        if (scaled > 32767) scaled = 32767;
        if (scaled < -32767) scaled = -32767;
        return (int16_t)scaled;
    }

    if (device != RETRO_DEVICE_JOYPAD)
        return 0;

    unsigned target_port = g_nexus_settings.joy_swap ? 1u : 0u;
    unsigned p2_port = target_port ^ 1u;
    if (port == 0 && (id == RETRO_DEVICE_ID_JOYPAD_L2 || id == RETRO_DEVICE_ID_JOYPAD_R2)) {
        int mb = (id == RETRO_DEVICE_ID_JOYPAD_L2) ? g_nexus_settings.map_mouse_l : g_nexus_settings.map_mouse_r;
        bool btn = pressed((unsigned)btn_mask_for_map(mb));
        if (mb >= 0 && mb < NEXUS_KEYMAP_BUTTONS && eff_btn_key_id(mb) > NEXUS_KEY_NONE)
            btn = false;
        if (g_nexus_launch.is_cd32 && (mb == NEXUS_BTN_L || mb == NEXUS_BTN_R))
            btn = false;
        if (g_nexus_settings.p2_mode == 1 && (mb == NEXUS_BTN_R || mb == NEXUS_BTN_L))
            btn = false;
        if (id == RETRO_DEVICE_ID_JOYPAD_L2)
            return btn || touch_mouse.left;
        return btn || touch_mouse.right;
    }

    if (nexus_vkbd_is_visible())
        return 0;

    if (port == p2_port && g_nexus_settings.p2_mode > 0) {
        if (g_nexus_settings.p2_mode == 1) {
            switch (id) {
            case RETRO_DEVICE_ID_JOYPAD_UP:    return pad.ry < 64;
            case RETRO_DEVICE_ID_JOYPAD_DOWN:  return pad.ry > 192;
            case RETRO_DEVICE_ID_JOYPAD_LEFT:  return pad.rx < 64;
            case RETRO_DEVICE_ID_JOYPAD_RIGHT: return pad.rx > 192;
            case RETRO_DEVICE_ID_JOYPAD_B:     return pressed(SCE_CTRL_RTRIGGER);
            case RETRO_DEVICE_ID_JOYPAD_A:     return !g_nexus_launch.is_cd32 && pressed(SCE_CTRL_LTRIGGER);
            default: return 0;
            }
        }
        if (g_nexus_settings.p2_mode == 2) {
            switch (id) {
            case RETRO_DEVICE_ID_JOYPAD_UP:    return (pad2.buttons & SCE_CTRL_UP) || pad2.ly < 64;
            case RETRO_DEVICE_ID_JOYPAD_DOWN:  return (pad2.buttons & SCE_CTRL_DOWN) || pad2.ly > 192;
            case RETRO_DEVICE_ID_JOYPAD_LEFT:  return (pad2.buttons & SCE_CTRL_LEFT) || pad2.lx < 64;
            case RETRO_DEVICE_ID_JOYPAD_RIGHT: return (pad2.buttons & SCE_CTRL_RIGHT) || pad2.lx > 192;
            case RETRO_DEVICE_ID_JOYPAD_B:     return (pad2.buttons & SCE_CTRL_CROSS) != 0;
            case RETRO_DEVICE_ID_JOYPAD_A:     return (pad2.buttons & SCE_CTRL_CIRCLE) != 0;
            case RETRO_DEVICE_ID_JOYPAD_Y:     return (pad2.buttons & SCE_CTRL_SQUARE) != 0;
            case RETRO_DEVICE_ID_JOYPAD_X:     return (pad2.buttons & SCE_CTRL_TRIANGLE) != 0;
            default: return 0;
            }
        }
        return 0;
    }

    if (port != target_port)
        return 0;

    int map_f1 = (g_nexus_launch.hw.map_fire1 >= 0) ? g_nexus_launch.hw.map_fire1 : g_nexus_settings.map_fire1;
    int map_f2 = (g_nexus_launch.hw.map_fire2 >= 0) ? g_nexus_launch.hw.map_fire2 : g_nexus_settings.map_fire2;
    int map_uj = (g_nexus_launch.hw.map_up_jump >= 0) ? g_nexus_launch.hw.map_up_jump : g_nexus_settings.map_up_jump;
    bool jump = !g_nexus_launch.is_cd32 && pressed((unsigned)btn_mask_for_map(map_uj));

    switch (id) {
    case RETRO_DEVICE_ID_JOYPAD_UP:    return pressed(SCE_CTRL_UP) || pad.ly < 64 || jump;
    case RETRO_DEVICE_ID_JOYPAD_DOWN:  return (pressed(SCE_CTRL_DOWN) || pad.ly > 192) && !jump;
    case RETRO_DEVICE_ID_JOYPAD_LEFT:  return pressed(SCE_CTRL_LEFT) || pad.lx < 64;
    case RETRO_DEVICE_ID_JOYPAD_RIGHT: return pressed(SCE_CTRL_RIGHT) || pad.lx > 192;
    case RETRO_DEVICE_ID_JOYPAD_B: {
        bool rf1 = g_nexus_launch.is_cd32 ? pressed(SCE_CTRL_CROSS) : pressed((unsigned)btn_mask_for_map(map_f1));
        if (rf1 && (g_nexus_settings.autofire_mode == 1 || g_nexus_settings.autofire_mode == 3))
            return autofire_pulse();
        return rf1;
    }
    case RETRO_DEVICE_ID_JOYPAD_A: {
        bool rf2 = g_nexus_launch.is_cd32 ? pressed(SCE_CTRL_CIRCLE) : pressed((unsigned)btn_mask_for_map(map_f2));
        if (rf2 && (g_nexus_settings.autofire_mode == 2 || g_nexus_settings.autofire_mode == 3))
            return autofire_pulse();
        return rf2;
    }
    case RETRO_DEVICE_ID_JOYPAD_Y:     return pressed(SCE_CTRL_SQUARE);
    case RETRO_DEVICE_ID_JOYPAD_X:     return pressed(SCE_CTRL_TRIANGLE);
    case RETRO_DEVICE_ID_JOYPAD_START: return g_nexus_launch.is_cd32 ? pressed(SCE_CTRL_START) : 0;
    case RETRO_DEVICE_ID_JOYPAD_L:     return g_nexus_launch.is_cd32 ? pressed(SCE_CTRL_LTRIGGER) : 0;
    case RETRO_DEVICE_ID_JOYPAD_R:     return g_nexus_launch.is_cd32 ? pressed(SCE_CTRL_RTRIGGER) : 0;
    default: return 0;
    }
}

static void core_log(enum retro_log_level, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
}

static bool environment(unsigned cmd, void *data)
{
    switch (cmd) {
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
        *(const char **)data = g_sys_kick_dir;
        return true;
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
        *(const char **)data = NEXUS_SAVES_DIR;
        return true;
    case RETRO_ENVIRONMENT_GET_CONTENT_DIRECTORY:
        *(const char **)data = VITA_DATA_DIR;
        return true;
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
        return *(const enum retro_pixel_format *)data == RETRO_PIXEL_FORMAT_RGB565;
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
        ((struct retro_log_callback *)data)->log = core_log;
        return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE: {
        struct retro_variable *var = (struct retro_variable *)data;
        var->value = NULL;
        static char fspd[16];
        int fs = g_nexus_launch.hw.floppy_speed > 0 ? g_nexus_launch.hw.floppy_speed : 200;
        snprintf(fspd, sizeof(fspd), "%d", fs);
        if (!strcmp(var->key, "uae4arm_model")) {
            if (g_nexus_launch.is_cd32) var->value = "CD32";
            else if (g_nexus_launch.is_cdtv) var->value = "CDTV";
            else if (g_nexus_launch.is_uae) var->value = "Auto";
            else var->value = (g_nexus_launch.hw.chipset == 2) ? "A1200" : "A500";
        } else if (!strcmp(var->key, "uae4arm_resolution")) {
            var->value = "768x280";
        } else if (!strcmp(var->key, "uae4arm_fastmem")) {
            var->value = "None";
        } else if (!strcmp(var->key, "uae4arm_leds_on_screen")) {
            var->value = "off";
        } else if (!strcmp(var->key, "uae4arm_floppy_speed")) {
            var->value = fspd;
        } else if (!strcmp(var->key, "uae4arm_linedoubling")) {
            var->value = g_nexus_launch.hw.line_doubling ? "on" : "off";
        } else if (!strcmp(var->key, "uae4arm_fastcopper")) {
            var->value = g_nexus_launch.hw.fast_copper ? "on" : "off";
        }
        return var->value != NULL;
    }
    case RETRO_ENVIRONMENT_SET_MESSAGE:
        printf("message: %s\n", ((const struct retro_message *)data)->msg);
        return true;
    }
    return false;
}

static int save_screen_png(const char *path, int out_w, int out_h)
{
    vita2d_texture *t = tex[tex_index];
    if (!t || !video_w || !video_h)
        return 0;
    nexus_ensure_dirs();

    int cx = 0, cy = 0, cw = (int)video_w, ch = (int)video_h;
    if (!screen_is_picasso && part[2] > part[0] && part[3] > part[1]) {
        cx = (int)part[0];
        cy = (int)part[1];
        cw = (int)(part[2] - part[0]);
        ch = (int)(part[3] - part[1]);
    }
    if (cx < 0) cx = 0;
    if (cy < 0) cy = 0;
    if (cx + cw > (int)video_w) cw = (int)video_w - cx;
    if (cy + ch > (int)video_h) ch = (int)video_h - cy;
    if (cw <= 0 || ch <= 0)
        return 0;

    float src_x = (float)cx, src_y = (float)cy, src_w = (float)cw, src_h = (float)ch;
    float dst_x = 0.0f, dst_y = 0.0f, dst_w = (float)out_w, dst_h = (float)out_h;
    if (screen_is_picasso) {
        float s = std::min((float)out_w / src_w, (float)out_h / src_h);
        dst_w = src_w * s;
        dst_h = src_h * s;
        dst_x = ((float)out_w - dst_w) * 0.5f;
        dst_y = ((float)out_h - dst_h) * 0.5f;
    }

    uint8_t *img = (uint8_t *)calloc((size_t)out_w * (size_t)out_h * 3u, 1);
    if (!img)
        return 0;
    const uint16_t *src = (const uint16_t *)vita2d_texture_get_datap(t);
    const int stride_px = (int)(vita2d_texture_get_stride(t) / 2);
    for (int y = 0; y < out_h; y++) {
        float fy = (float)y + 0.5f;
        if (fy < dst_y || fy >= dst_y + dst_h)
            continue;
        float syf = ((fy - dst_y) / dst_h) * src_h + src_y - 0.5f;
        if (syf < src_y) syf = src_y;
        if (syf > src_y + src_h - 1.0f) syf = src_y + src_h - 1.0f;
        int y0 = (int)syf;
        int y1 = (y0 + 1 < (int)video_h) ? (y0 + 1) : y0;
        float wy = syf - (float)y0;
        uint8_t *row = img + (size_t)y * (size_t)out_w * 3u;
        for (int x = 0; x < out_w; x++) {
            float fx = (float)x + 0.5f;
            if (fx < dst_x || fx >= dst_x + dst_w)
                continue;
            float sxf = ((fx - dst_x) / dst_w) * src_w + src_x - 0.5f;
            if (sxf < src_x) sxf = src_x;
            if (sxf > src_x + src_w - 1.0f) sxf = src_x + src_w - 1.0f;
            int x0 = (int)sxf;
            int x1 = (x0 + 1 < (int)video_w) ? (x0 + 1) : x0;
            float wx = sxf - (float)x0;
            const uint16_t *p00 = src + (size_t)y0 * (size_t)stride_px + x0;
            const uint16_t *p10 = src + (size_t)y0 * (size_t)stride_px + x1;
            const uint16_t *p01 = src + (size_t)y1 * (size_t)stride_px + x0;
            const uint16_t *p11 = src + (size_t)y1 * (size_t)stride_px + x1;
            const uint16_t pv[4] = { *p00, *p10, *p01, *p11 };
            const float pw[4] = { (1.0f - wx) * (1.0f - wy), wx * (1.0f - wy), (1.0f - wx) * wy, wx * wy };
            float acc0 = 0.0f, acc1 = 0.0f, acc2 = 0.0f;
            for (int k = 0; k < 4; k++) {
                uint16_t v = pv[k];
                acc0 += ((v >> 11) & 0x1F) * (255.0f / 31.0f) * pw[k];
                acc1 += ((v >> 5) & 0x3F) * (255.0f / 63.0f) * pw[k];
                acc2 += (v & 0x1F) * (255.0f / 31.0f) * pw[k];
            }
            int r = (int)(acc0 + 0.5f), g = (int)(acc1 + 0.5f), b = (int)(acc2 + 0.5f);
            row[x * 3 + 0] = (unsigned char)(r < 0 ? 0 : (r > 255 ? 255 : r));
            row[x * 3 + 1] = (unsigned char)(g < 0 ? 0 : (g > 255 ? 255 : g));
            row[x * 3 + 2] = (unsigned char)(b < 0 ? 0 : (b > 255 ? 255 : b));
        }
    }

    FILE *fp = fopen(path, "wb");
    if (!fp) {
        free(img);
        return 0;
    }
    png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    if (!png) {
        free(img);
        fclose(fp);
        return 0;
    }
    png_infop info = png_create_info_struct(png);
    if (!info) {
        free(img);
        png_destroy_write_struct(&png, NULL);
        fclose(fp);
        return 0;
    }
    if (setjmp(png_jmpbuf(png))) {
        free(img);
        png_destroy_write_struct(&png, &info);
        fclose(fp);
        return 0;
    }
    png_init_io(png, fp);
    png_set_IHDR(png, info, out_w, out_h, 8, PNG_COLOR_TYPE_RGB, PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
    png_write_info(png, info);
    for (int y = 0; y < out_h; y++)
        png_write_row(png, &img[(size_t)y * (size_t)out_w * 3u]);
    png_write_end(png, info);
    png_destroy_write_struct(&png, &info);
    fclose(fp);
    free(img);
    return 1;
}

static void take_screenshot(void)
{
    nexus_ensure_dirs();
    __atomic_store_n(&g_shot_toast_until, 0, __ATOMIC_RELEASE);
    char path[NEXUS_MAX_PATH];
    int ok = 0;
    for (int i = 1; i < 1000; i++) {
        snprintf(path, sizeof(path), "%s/%s_%03d.png", NEXUS_SHOTS_DIR, g_nexus_launch.game.clean_key, i);
        if (nexus_file_exists(path))
            continue;
        ok = save_screen_png(path, 640, 480);
        break;
    }
    snprintf(g_shot_toast_msg, sizeof(g_shot_toast_msg), "%s", ok ? nexus_tr(STR_SHOT_SAVED) : nexus_tr(STR_SHOT_FAIL));
    __atomic_store_n(&g_shot_toast_until, nexus_get_ticks_ms() + 2200u, __ATOMIC_RELEASE);
}

static void state_key_safe(char *out, size_t out_sz)
{
    size_t j = 0;
    const char *k = g_nexus_launch.game.clean_key;
    for (size_t i = 0; k[i] && j + 1 < out_sz; i++) {
        char c = k[i];
        out[j++] = ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_') ? c : '_';
    }
    out[j] = '\0';
}

static void state_slot_path(int slot, char *out, size_t out_sz)
{
    char safe[128];
    state_key_safe(safe, sizeof(safe));
    snprintf(out, out_sz, "%s/%s_slot%d.uss", NEXUS_SAVES_DIR, safe, slot);
}

static void auto_state_path(const char *ext, char *out, size_t out_sz)
{
    char safe[128];
    state_key_safe(safe, sizeof(safe));
    snprintf(out, out_sz, "%s/%s_auto%s", NEXUS_SAVES_DIR, safe, ext);
}

static void now_stamp(char *out, size_t out_sz)
{
    SceDateTime dt;
    memset(&dt, 0, sizeof(dt));
    if (out_sz)
        out[0] = '\0';
    if (sceRtcGetCurrentClockLocalTime(&dt) < 0)
        return;
    snprintf(out, out_sz, "%02d/%02d %02d:%02d", (int)dt.day, (int)dt.month, (int)dt.hour, (int)dt.minute);
}

static void state_meta_write(const char *uss_path)
{
    char base[NEXUS_MAX_PATH];
    snprintf(base, sizeof(base), "%s", uss_path);
    char *dot = strrchr(base, '.');
    if (dot)
        *dot = '\0';
    char path[NEXUS_MAX_PATH];
    snprintf(path, sizeof(path), "%s.png", base);
    save_screen_png(path, 320, 240);
    snprintf(path, sizeof(path), "%s.txt", base);
    char stamp[32];
    now_stamp(stamp, sizeof(stamp));
    FILE *f = fopen(path, "wb");
    if (f) {
        fprintf(f, "%s\n", stamp);
        fclose(f);
    }
}

static int save_state_file(const char *path)
{
    struct zfile *zf = save_state("libretro", 0);
    if (!zf)
        return 0;
    FILE *f = fopen(path, "wb");
    if (!f) {
        zfile_fclose(zf);
        return 0;
    }
    uae_s64 total = zfile_size(zf);
    zfile_fseek(zf, 0, SEEK_SET);
    unsigned char buf[16384];
    int ok = total > 0 ? 1 : 0;
    uae_s64 rem = total;
    while (rem > 0) {
        size_t chunk = (size_t)(rem > (uae_s64)sizeof(buf) ? (uae_s64)sizeof(buf) : rem);
        size_t got = zfile_fread(buf, 1, chunk, zf);
        if (got == 0 || fwrite(buf, 1, got, f) != got) {
            ok = 0;
            break;
        }
        rem -= (uae_s64)got;
    }
    if (fclose(f) != 0)
        ok = 0;
    zfile_fclose(zf);
    if (!ok) {
        remove(path);
        return 0;
    }
    state_meta_write(path);
    return 1;
}

static int do_save_state(int slot)
{
    char path[NEXUS_MAX_PATH];
    state_slot_path(slot, path, sizeof(path));
    return save_state_file(path);
}

static void do_autosave(void)
{
    char path[NEXUS_MAX_PATH];
    auto_state_path(".uss", path, sizeof(path));
    save_state_file(path);
}

static void clear_autosave(void)
{
    static const char *const exts[3] = { ".uss", ".png", ".txt" };
    char path[NEXUS_MAX_PATH];
    for (int i = 0; i < 3; i++) {
        auto_state_path(exts[i], path, sizeof(path));
        remove(path);
    }
}

static int load_state_file(const char *path)
{
    if (savestate_state)
        return 0;
    FILE *f = fopen(path, "rb");
    if (!f)
        return 0;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0) {
        fclose(f);
        return 0;
    }
    if (retro_deserialize_file) {
        zfile_fclose(retro_deserialize_file);
        retro_deserialize_file = NULL;
    }
    retro_deserialize_file = zfile_fopen_empty(NULL, "libretro", (uae_u64)sz);
    if (!retro_deserialize_file) {
        fclose(f);
        return 0;
    }
    unsigned char buf[16384];
    long rem = sz;
    int ok = 1;
    while (rem > 0) {
        size_t chunk = (size_t)(rem > (long)sizeof(buf) ? (long)sizeof(buf) : rem);
        size_t got = fread(buf, 1, chunk, f);
        if (got == 0 || zfile_fwrite(buf, 1, got, retro_deserialize_file) != got) {
            ok = 0;
            break;
        }
        rem -= (long)got;
    }
    fclose(f);
    if (!ok) {
        zfile_fclose(retro_deserialize_file);
        retro_deserialize_file = NULL;
        return 0;
    }
    zfile_fseek(retro_deserialize_file, 0, SEEK_SET);
    savestate_state = STATE_DORESTORE;
    return 1;
}

static int do_load_state(int slot)
{
    char path[NEXUS_MAX_PATH];
    state_slot_path(slot, path, sizeof(path));
    return load_state_file(path);
}

static int pause_menu_loop(vita2d_pgf *pgf)
{
    g_audio_mute = true;
    sounding = false;
    vita_rtg_stop();
    wait_for_picture();
    vita2d_wait_rendering_done();
    vita2d_set_vblank_wait(1);
    nexus_vkbd_set_visible(0);
    nexus_vkbd_release_all();
    nexus_ui_pause_open(&g_nexus_launch);
    nexus_ui_pause_set_drives4(currprefs.floppyslots[0].df, currprefs.floppyslots[1].df, currprefs.floppyslots[2].df, currprefs.floppyslots[3].df);
    int pause_turbo = __atomic_load_n(&g_emu_turbo, __ATOMIC_RELAXED);
    if (g_turbo_active) {
        apply_turbo_state(0);
        __atomic_store_n(&g_emu_turbo, pause_turbo, __ATOMIC_RELEASE);
    }
    g_emu_paused = 1;
    int last_filt = g_nexus_settings.filter_mode;

    SceCtrlData cp;
    memset(&cp, 0, sizeof(cp));
    sceCtrlPeekBufferPositive(0, &cp, 1);
    uint32_t p_prev = cp.buttons;
    SceTouchData ct;
    memset(&ct, 0, sizeof(ct));
    sceTouchPeek(SCE_TOUCH_PORT_FRONT, &ct, 1);
    int p_ptouch = ct.reportNum > 0;

    int res = NEXUS_PAUSE_RESUME;
    for (;;) {
        uint32_t now_ms = nexus_get_ticks_ms();
        memset(&cp, 0, sizeof(cp));
        sceCtrlPeekBufferPositive(0, &cp, 1);
        memset(&ct, 0, sizeof(ct));
        sceTouchPeek(SCE_TOUCH_PORT_FRONT, &ct, 1);

        uint32_t held = cp.buttons;
        uint32_t newly = held & ~p_prev;
        p_prev = held;
        int td = ct.reportNum > 0;
        int tc = td && !p_ptouch;
        int tx = td ? (ct.report[0].x / 2) : 0;
        int ty = td ? (ct.report[0].y / 2) : 0;
        p_ptouch = td;

        int slot = 0;
        const char *disk_path = NULL;
        int pact = nexus_ui_pause_update(newly, held, tc, tx, ty, &slot, &disk_path, &g_emu_turbo);
        if (pact == NEXUS_PAUSE_RESUME) {
            res = NEXUS_PAUSE_RESUME;
            break;
        } else if (pact == NEXUS_PAUSE_SAVE_SLOT) {
            nexus_ui_pause_set_status(do_save_state(slot) ? nexus_tr(STR_SLOT_SAVED) : nexus_tr(STR_SLOT_FAIL));
        } else if (pact == NEXUS_PAUSE_LOAD_SLOT) {
            if (do_load_state(slot)) {
                nexus_ui_pause_set_status(nexus_tr(STR_SLOT_LOADED));
                res = NEXUS_PAUSE_RESUME;
                break;
            } else {
                nexus_ui_pause_set_status(nexus_tr(STR_SLOT_FAIL));
            }
        } else if ((pact == NEXUS_PAUSE_SWAP_DF0 || pact == NEXUS_PAUSE_SWAP_DF1 || pact == NEXUS_PAUSE_SWAP_DF2 || pact == NEXUS_PAUSE_SWAP_DF3) && disk_path) {
            int drv = (pact == NEXUS_PAUSE_SWAP_DF3) ? 3 : ((pact == NEXUS_PAUSE_SWAP_DF2) ? 2 : ((pact == NEXUS_PAUSE_SWAP_DF1) ? 1 : 0));
            if (drv >= 1 && disk_path[0] && changed_prefs.nr_floppies <= drv) {
                changed_prefs.nr_floppies = currprefs.nr_floppies = drv + 1;
                for (int k = 1; k <= drv; k++) {
                    if (changed_prefs.floppyslots[k].dfxtype < 0)
                        changed_prefs.floppyslots[k].dfxtype = currprefs.floppyslots[k].dfxtype = DRV_35_DD;
                }
                set_config_changed();
            }
            if (disk_path[0]) {
                disk_insert(drv, disk_path);
                const char *sl = strrchr(disk_path, '/');
                const char *bn = sl ? sl + 1 : disk_path;
                char smsg[128];
                snprintf(smsg, sizeof(smsg), "DF%d OK: %s", drv, bn);
                nexus_ui_pause_set_status(smsg);
            } else {
                disk_eject(drv);
                char smsg[64];
                snprintf(smsg, sizeof(smsg), "DF%d: %s", drv, nexus_tr(STR_SLOT_EMPTY));
                nexus_ui_pause_set_status(smsg);
            }
            nexus_ui_pause_set_drives4(currprefs.floppyslots[0].df, currprefs.floppyslots[1].df, currprefs.floppyslots[2].df, currprefs.floppyslots[3].df);
        } else if (pact == NEXUS_PAUSE_CAPTURE_COVER) {
            char cpath[NEXUS_MAX_PATH];
            snprintf(cpath, sizeof(cpath), "%s/%s.png", NEXUS_COVERS_DIR, g_nexus_launch.game.clean_key);
            nexus_ui_pause_set_status(save_screen_png(cpath, 640, 480) ? nexus_tr(STR_COVER_SAVED) : nexus_tr(STR_COVER_FAIL));
        } else if (pact == NEXUS_PAUSE_VKBD) {
            nexus_vkbd_set_mod_hold(g_nexus_settings.vkbd_mod_hold);
            nexus_vkbd_set_visible(1);
            res = NEXUS_PAUSE_RESUME;
            break;
        } else if (pact == NEXUS_PAUSE_RESET) {
            res = NEXUS_PAUSE_RESET;
            break;
        } else if (pact == NEXUS_PAUSE_EXIT_MENU) {
            res = NEXUS_PAUSE_EXIT_MENU;
            break;
        } else if (pact == NEXUS_PAUSE_QUIT_VITA) {
            res = NEXUS_PAUSE_QUIT_VITA;
            break;
        }

        if (g_nexus_settings.filter_mode != last_filt) {
            vita2d_wait_rendering_done();
            apply_filter();
            last_filt = g_nexus_settings.filter_mode;
        }

        vita2d_start_drawing();
        vita2d_clear_screen();
        place_picture(tex[tex_index], video_w, video_h, screen_is_picasso != 0);
        nexus_ui_pause_draw(&g_nexus_launch, g_emu_turbo, now_ms);
        vita2d_end_drawing();
        vita2d_swap_buffers();
    }

    vita2d_wait_rendering_done();
    apply_filter();
    vita2d_set_vblank_wait(0);
    g_emu_paused = 0;
    memset(&cp, 0, sizeof(cp));
    sceCtrlPeekBufferPositive(0, &cp, 1);
    prev_btn = cp.buttons;
    ignored = cp.buttons;
    prev_touch = 0;
    menu_wanted = false;
    touchpad_reset();
    g_mouse_acc_x = 0.0f;
    g_mouse_acc_y = 0.0f;
    reserve.interrupted();
    if (res == NEXUS_PAUSE_RESUME || res == NEXUS_PAUSE_RESET) {
        g_audio_mute = false;
        apply_turbo_state(g_emu_turbo);
    }
    (void)pgf;
    return res;
}

static void draw_exit_overlay(const char *msg)
{
    vita2d_wait_rendering_done();
    vita2d_set_vblank_wait(1);
    vita2d_start_drawing();
    vita2d_clear_screen();
    nexus_ui_draw_exit_overlay(msg);
    vita2d_end_drawing();
    vita2d_swap_buffers();
}

static void pace_frame(void)
{
    static uint64_t due = 0;
    if (g_emu_turbo) {
        due = 0;
        frame_audio = 0;
        sound_full = false;
        return;
    }
    sounding = frame_audio != 0;
    reserve.frame(sounding, underruns, __atomic_exchange_n(&sound_left, ~0u, __ATOMIC_RELAXED), sound_full);
    sound_full = false;
    frame_audio = 0;
    uint64_t now = sceKernelGetProcessTimeWide();
    if (sounding) {
        due = 0;
        return;
    }
    const uint64_t period = (uint64_t)(1000000.0f / (vblank_hz > 1.0f ? vblank_hz : 50.0f));
    due = due && now < due + 4 * period ? due + period : now;
    if (due > now) {
        vita_waited = true;
        sceKernelDelayThread((SceUInt)(due - now));
        audio_wait_us += due - now;
    }
}

static void finish_writing(void)
{
    if (!g_nexus_launch.is_hdf && !g_nexus_launch.is_uae)
        return;
    memset(&pad, 0, sizeof(pad));
    pad.lx = pad.ly = pad.rx = pad.ry = 128;
    touch_mouse = Touchpad();
    g_finishing = true;
    const uint64_t end = sceKernelGetProcessTimeWide() + 7000000ull;
    while (sceKernelGetProcessTimeWide() < end) {
        retro_run();
        pace_frame();
    }
    g_finishing = false;
}

static bool whd_ended(void)
{
    static int frames = 0;
    struct stat st;
    return g_nexus_launch.is_whdload && ++frames % 50 == 0 && !stat(whd_end_mark(VITA_DATA_DIR).c_str(), &st);
}

static void count_fps(void)
{
    static uint64_t since = 0;
    static int frames = 0;
    int step = (!screen_is_picasso && currprefs.gfx_framerate > 0) ? (currprefs.gfx_framerate + 1) : 1;
    frames += step;
    const uint64_t now = sceKernelGetProcessTimeWide(), us = now - since;
    if (us < 1000000ull)
        return;
    if (us < 2000000ull)
        shown_fps = (int)(frames * 1e6 / us + 0.5);
    since = now;
    frames = 0;
}

static void draw_prep_status(const char *stage, int done_kb, int total_kb, int pct, void *user)
{
    vita2d_pgf *pgf = (vita2d_pgf *)user;
    const uint32_t c_bg = RGBA8(8, 18, 32, 255);
    const uint32_t c_grid = RGBA8(14, 62, 96, 255);
    const uint32_t c_cyan_dim = RGBA8(0, 145, 190, 255);
    const uint32_t c_cyan = RGBA8(0, 200, 240, 255);
    const uint32_t c_cyan_bright = RGBA8(75, 240, 255, 255);
    const uint32_t c_white = RGBA8(245, 250, 255, 255);
    const uint32_t c_gold = RGBA8(255, 185, 65, 255);
    const uint32_t c_dim = RGBA8(150, 180, 210, 255);

    int clamped = pct;
    if (clamped < 0) clamped = 0;
    if (clamped > 100) clamped = 100;

    vita2d_start_drawing();
    vita2d_clear_screen();
    vita2d_draw_rectangle(0, 0, 960, 544, c_bg);

    for (int gx = 0; gx <= 960; gx += 64) {
        vita2d_draw_rectangle((float)gx, 468.0f, 1.0f, 76.0f, c_grid);
    }
    for (int gy = 468; gy < 544; gy += 19) {
        vita2d_draw_rectangle(0.0f, (float)gy, 960.0f, 1.0f, c_grid);
    }

    vita2d_draw_rectangle(12, 12, 936, 2, c_cyan_dim);
    vita2d_draw_rectangle(12, 530, 936, 2, c_cyan_dim);
    vita2d_draw_rectangle(12, 12, 2, 520, c_cyan_dim);
    vita2d_draw_rectangle(946, 12, 2, 520, c_cyan_dim);

    if (pgf) {
        const char *title = "AMIGANEXUS";
        int tw = nexus_font_width(pgf, 1.24f, title);
        float tx = (960.0f - ((float)tw + 70.0f)) * 0.5f;
        nexus_font_draw(pgf, (int)tx, 168, c_white, 1.24f, title);
        vita2d_draw_rectangle(tx + (float)tw + 10.0f, 143, 58, 26, c_cyan);
        nexus_font_draw_fitted(pgf, (int)(tx + (float)tw + 12.0f), 163, 54.0f, 1, c_bg, 0.86f, "1.07");

        nexus_font_draw_fitted(pgf, 24, 212, 912.0f, 1, c_cyan_bright, 0.86f, g_nexus_launch.game.title);

        char pctbuf[16];
        snprintf(pctbuf, sizeof(pctbuf), "%d%%", clamped);
        int pw = nexus_font_width(pgf, 0.84f, pctbuf);
        nexus_font_draw(pgf, 780 - pw, 264, c_cyan_bright, 0.84f, pctbuf);
        float stage_w = (float)(780 - pw - 196);
        nexus_font_draw_fitted(pgf, 180, 264, stage_w > 80.0f ? stage_w : 80.0f, 0, c_gold, 0.80f, stage ? stage : nexus_tr(STR_LAUNCHING));

        vita2d_draw_rectangle(180, 278, 600, 22, c_cyan);
        vita2d_draw_rectangle(182, 280, 596, 18, c_bg);
        float bw = (596.0f * (float)clamped) / 100.0f;
        if (bw > 2.0f) {
            vita2d_draw_rectangle(182, 280, bw, 18, c_cyan_bright);
            vita2d_draw_rectangle(182, 280, bw, 4, c_white);
        }

        char info[128];
        if (total_kb > 0)
            snprintf(info, sizeof(info), "%d / %d KB  (%d%%)", done_kb, total_kb, clamped);
        else if (done_kb > 0)
            snprintf(info, sizeof(info), "%d KB  (%d%%)", done_kb, clamped);
        else
            snprintf(info, sizeof(info), "WHDLoad / LHA / HDF / CD32 / ADF - AmigaNexus 1.07");
        nexus_font_draw_fitted(pgf, 24, 330, 912.0f, 1, c_dim, 0.72f, info);
    }

    vita2d_end_drawing();
    vita2d_swap_buffers();
}

static void run_emulation_session(vita2d_pgf *pgf)
{
    g_pgf = pgf;
    freopen(VITA_DATA_DIR "/stdout.txt", "w", stdout);
    setvbuf(stdout, NULL, _IOLBF, 1024);

    nexus_ftp_stop();
    nexus_ui_set_font(pgf);

    draw_prep_status(nexus_tr(STR_LAUNCHING), 0, 0, 50, pgf);

    if (g_nexus_launch.is_whdload) {
        if (!nexus_whdload_prepare_game(&g_nexus_launch, NULL, NULL, pgf)) {
            draw_prep_status(nexus_tr(STR_WHD_ERROR), 0, 0, 100, pgf);
            sceKernelDelayThread(1800000);
            nexus_set_skip_scan();
            nexus_set_skip_bubble();
            vita2d_fini();
            sceAppMgrLoadExec("app0:eboot.bin", NULL, NULL);
            return;
        }
    }

    char launch_file[NEXUS_MAX_PATH];
    char launch_err[128];
    if (!nexus_prepare_vita_launch(&g_nexus_launch, launch_file, sizeof(launch_file), g_sys_kick_dir, sizeof(g_sys_kick_dir), launch_err, sizeof(launch_err))) {
        draw_prep_status(launch_err[0] ? launch_err : nexus_tr(STR_KICKSTART_MISSING), 0, 0, 100, pgf);
        sceKernelDelayThread(2000000);
        nexus_set_skip_scan();
        nexus_set_skip_bubble();
        vita2d_fini();
        sceAppMgrLoadExec("app0:eboot.bin", NULL, NULL);
        return;
    }

    draw_prep_status(nexus_tr(STR_LAUNCHING), 0, 0, 100, pgf);

    for (auto &t : tex) {
        t = vita2d_create_empty_texture_format(1280, 1024, SCE_GXM_TEXTURE_FORMAT_U5U6U5_RGB);
        if (!t) {
            printf("no texture memory\n");
            nexus_set_skip_scan();
            nexus_set_skip_bubble();
            vita2d_fini();
            sceAppMgrLoadExec("app0:eboot.bin", NULL, NULL);
            return;
        }
    }

    vita2d_wait_rendering_done();
    apply_filter();
    vita2d_set_clear_color(RGBA8(0, 0, 0, 255));
    vita2d_set_vblank_wait(0);

    nexus_vkbd_init();
    nexus_vkbd_set_theme(g_nexus_settings.vkbd_theme);
    nexus_vkbd_set_lang(g_nexus_settings.vkbd_lang);
    nexus_vkbd_set_mod_hold(g_nexus_settings.vkbd_mod_hold);
    nexus_vkbd_set_visible(0);

    g_is_floppy_media = (!g_nexus_launch.is_whdload && !g_nexus_launch.is_hdf && !g_nexus_launch.is_cd && !g_nexus_launch.is_system) ? 1 : 0;
    for (int i = 0; i < 4; i++) {
        g_floppy_prev_track[i] = -1;
        g_floppy_prev_motor[i] = 0;
    }
    floppy_audio_reset();
    if (g_is_floppy_media && g_nexus_settings.floppy_sound)
        floppy_audio_init();

    g_emu_paused = 0;
    g_turbo_active = 0;
    g_emu_turbo = g_nexus_settings.turbo_default ? 1 : 0;
    g_turbo_toast_until = 0;
    g_shot_toast_until = 0;
    g_emu_exit_mode = 0;
    g_audio_mute = false;
    part[0] = part[1] = part[2] = part[3] = 0.0f;

    g_audio_thr = sceKernelCreateThread("audio", audio_thread, 0x10000100 - 20, 64 * 1024, 0, OTHER_CORES, NULL);
    if (g_audio_thr >= 0)
        sceKernelStartThread(g_audio_thr, 0, NULL);

    retro_set_environment(environment);
    retro_set_video_refresh(video_refresh);
    retro_set_audio_sample(audio_sample);
    retro_set_audio_sample_batch(audio_batch);
    retro_set_input_poll(input_poll);
    retro_set_input_state(input_state);
    retro_init();

    struct retro_game_info ginfo;
    memset(&ginfo, 0, sizeof(ginfo));
    ginfo.path = launch_file;
    retro_load_game(&ginfo);
    apply_turbo_state(g_emu_turbo);
    if (g_nexus_settings.autosave_exit) {
        char apath[NEXUS_MAX_PATH];
        auto_state_path(".uss", apath, sizeof(apath));
        struct stat ast;
        if (stat(apath, &ast) == 0)
            load_state_file(apath);
    }

    nexus_input_ready = 1;
    nexus_stats_record_launch(g_nexus_launch.game.clean_key);
    uint64_t active_play_us = 0;
    uint64_t slice_start_us = sceKernelGetProcessTimeWide();
    SceCtrlData initp;
    memset(&initp, 0, sizeof(initp));
    sceCtrlPeekBufferPositive(0, &initp, 1);
    prev_btn = initp.buttons;
    ignored = initp.buttons;
    touchpad_reset();
    g_mouse_acc_x = 0.0f;
    g_mouse_acc_y = 0.0f;

    for (;;) {
        read_buttons();
        if (menu_wanted) {
            uint64_t p0 = sceKernelGetProcessTimeWide();
            if (p0 > slice_start_us)
                active_play_us += p0 - slice_start_us;
            int pr = pause_menu_loop(pgf);
            slice_start_us = sceKernelGetProcessTimeWide();
            if (pr == NEXUS_PAUSE_EXIT_MENU || pr == NEXUS_PAUSE_QUIT_VITA) {
                int to_menu = (pr == NEXUS_PAUSE_EXIT_MENU);
                if (g_nexus_settings.autosave_exit) {
                    draw_exit_overlay(nexus_tr(STR_SAVING_GAME));
                    do_autosave();
                } else if (to_menu) {
                    draw_exit_overlay(nexus_tr(STR_RETURNING_MENU));
                }
                g_emu_exit_mode = to_menu ? 1 : 2;
                finish_writing();
                break;
            }
            if (pr == NEXUS_PAUSE_RESET) {
                clear_autosave();
                uae_reset(1, 1);
            }
        }
        retro_run();
        update_floppy_audio_state();
        pace_frame();
        if (whd_ended()) {
            uint64_t p0 = sceKernelGetProcessTimeWide();
            if (p0 > slice_start_us)
                active_play_us += p0 - slice_start_us;
            g_emu_exit_mode = 1;
            apply_turbo_state(0);
            finish_writing();
            break;
        }
        count_fps();
    }

    uint32_t add_sec = (uint32_t)(active_play_us / 1000000ull);
    if (add_sec == 0 && active_play_us >= 500000ull)
        add_sec = 1;
    nexus_stats_add_playtime(g_nexus_launch.game.clean_key, add_sec);

    nexus_input_ready = 0;
    g_audio_mute = true;
    sounding = false;
    floppy_audio_shutdown();
    vita_rtg_stop();
    wait_for_picture();
    nexus_vkbd_release_all();
    nexus_settings_save();
    nexus_clear_pending_launch();
    vita2d_set_vblank_wait(1);
    vita2d_wait_rendering_done();
    nexus_ui_shutdown();
    fflush(stdout);

    if (g_emu_exit_mode == 2) {
        sceKernelExitProcess(0);
    } else {
        nexus_set_skip_scan();
        nexus_set_skip_bubble();
        sceAppMgrLoadExec("app0:eboot.bin", NULL, NULL);
        sceKernelExitProcess(0);
    }
}

struct NexusSplashState {
    vita2d_pgf *pgf;
    vita2d_texture *boing[2];
    int boing_idx;
    uint32_t start_ms;
    volatile int skipped;
    volatile int done;
    volatile int pct;
    volatile int games_found;
    volatile int kicks_found;
    char stage[96];
    char path[128];
};

static int splash_check_skip_input(void)
{
    SceCtrlData sp;
    memset(&sp, 0, sizeof(sp));
    sceCtrlPeekBufferPositive(0, &sp, 1);
    if (sp.buttons & (SCE_CTRL_CROSS | SCE_CTRL_CIRCLE | SCE_CTRL_START))
        return 1;
    SceTouchData touch;
    memset(&touch, 0, sizeof(touch));
    sceTouchPeek(SCE_TOUCH_PORT_FRONT, &touch, 1);
    if (touch.reportNum > 0) {
        int tx = touch.report[0].x / 2;
        int ty = touch.report[0].y / 2;
        if (tx >= 320 && tx <= 640 && ty >= 410 && ty <= 500)
            return 1;
    }
    return 0;
}

static void draw_splash_screen(NexusSplashState *st, const char *stage, const char *curr_path, int games_found, int kicks_found, float smooth_pct, uint32_t now_ms)
{
    const uint32_t c_bg = RGBA8(8, 18, 32, 255);
    const uint32_t c_grid = RGBA8(14, 62, 96, 255);
    const uint32_t c_cyan_dim = RGBA8(0, 145, 190, 255);
    const uint32_t c_cyan = RGBA8(0, 200, 240, 255);
    const uint32_t c_cyan_bright = RGBA8(75, 240, 255, 255);
    const uint32_t c_shadow = RGBA8(5, 14, 26, 230);
    const uint32_t c_white = RGBA8(245, 250, 255, 255);
    const uint32_t c_dim = RGBA8(150, 180, 210, 255);
    const uint32_t c_gold = RGBA8(255, 185, 65, 255);
    const uint32_t c_btn_bg = RGBA8(14, 34, 58, 255);

    vita2d_start_drawing();
    vita2d_clear_screen();

    vita2d_draw_rectangle(0, 0, 960, 544, c_bg);

    for (int gx = 0; gx <= 960; gx += 64) {
        vita2d_draw_rectangle((float)gx, 468.0f, 1.0f, 76.0f, c_grid);
    }
    for (int gy = 468; gy < 544; gy += 19) {
        vita2d_draw_rectangle(0.0f, (float)gy, 960.0f, 1.0f, c_grid);
    }

    vita2d_draw_rectangle(12, 12, 936, 2, c_cyan_dim);
    vita2d_draw_rectangle(12, 530, 936, 2, c_cyan_dim);
    vita2d_draw_rectangle(12, 12, 2, 520, c_cyan_dim);
    vita2d_draw_rectangle(946, 12, 2, 520, c_cyan_dim);

    float tsec = (float)(now_ms - st->start_ms) * 0.001f;
    float bx = 480.0f + sinf(tsec * 1.35f) * 290.0f;
    float bounce = fabsf(sinf(tsec * 3.1f));
    float floor_y = 248.0f;
    float radius = 62.0f;
    float by = floor_y - radius - bounce * 102.0f;
    float sh_w = 128.0f - bounce * 46.0f;
    vita2d_draw_rectangle(bx - sh_w * 0.5f, floor_y - 3.0f, sh_w, 10.0f, c_shadow);
    st->boing_idx ^= 1;
    if (st->boing[st->boing_idx]) {
        nexus_draw_boing_ball_3d(st->boing[st->boing_idx], bx, by, radius, 0.36f, tsec * 2.5f);
    }

    if (st->pgf) {
        const char *title = "AMIGANEXUS";
        int tw = nexus_font_width(st->pgf, 1.36f, title);
        float group_w = (float)tw + 74.0f;
        float tx = (960.0f - group_w) * 0.5f;
        nexus_font_draw(st->pgf, (int)tx, 290, c_white, 1.36f, title);
        vita2d_draw_rectangle(tx + (float)tw + 10.0f, 263, 62, 28, c_cyan);
        nexus_font_draw_fitted(st->pgf, (int)(tx + (float)tw + 12.0f), 285, 58.0f, 1, c_bg, 0.90f, "1.07");

        const char *sub = "Amiga Vision Game Launcher for PlayStation Vita";
        nexus_font_draw_fitted(st->pgf, 24, 318, 912.0f, 1, c_cyan_bright, 0.80f, sub);

        int clamped = (int)(smooth_pct + 0.5f);
        if (clamped < 0) clamped = 0;
        if (clamped > 100) clamped = 100;
        char pctbuf[16];
        snprintf(pctbuf, sizeof(pctbuf), "%d%%", clamped);
        int pw = nexus_font_width(st->pgf, 0.78f, pctbuf);
        nexus_font_draw(st->pgf, 780 - pw, 356, c_cyan_bright, 0.78f, pctbuf);
        float stage_w = (float)(780 - pw - 196);
        nexus_font_draw_fitted(st->pgf, 180, 356, stage_w > 80.0f ? stage_w : 80.0f, 0, c_gold, 0.78f, stage && stage[0] ? stage : nexus_tr(STR_SPLASH_LOADING));

        vita2d_draw_rectangle(180, 368, 600, 20, c_cyan);
        vita2d_draw_rectangle(182, 370, 596, 16, c_bg);
        float bw = (596.0f * (smooth_pct < 0.0f ? 0.0f : (smooth_pct > 100.0f ? 100.0f : smooth_pct))) / 100.0f;
        if (bw > 2.0f) {
            vita2d_draw_rectangle(182, 370, bw, 16, c_cyan_bright);
            vita2d_draw_rectangle(182, 370, bw, 4, c_white);
        }

        char pdisp[72];
        if (curr_path && curr_path[0]) {
            size_t len = strlen(curr_path);
            if (len > 42)
                snprintf(pdisp, sizeof(pdisp), "...%s", curr_path + len - 39);
            else
                snprintf(pdisp, sizeof(pdisp), "%s", curr_path);
        } else {
            pdisp[0] = '\0';
        }
        char stats[160];
        if (pdisp[0])
            snprintf(stats, sizeof(stats), "%s: %d  |  %s: %d  |  %s", nexus_tr(STR_SPLASH_KICKS), kicks_found, nexus_tr(STR_SPLASH_GAMES), games_found, pdisp);
        else
            snprintf(stats, sizeof(stats), "%s: %d  |  %s: %d  |  WHDLoad - HDF - CD32 - ADF", nexus_tr(STR_SPLASH_KICKS), kicks_found, nexus_tr(STR_SPLASH_GAMES), games_found);
        nexus_font_draw_fitted(st->pgf, 24, 412, 912.0f, 1, c_dim, 0.68f, stats);

        vita2d_draw_rectangle(330, 428, 300, 32, c_cyan_dim);
        vita2d_draw_rectangle(332, 430, 296, 28, c_btn_bg);
        const char *skip_lbl = nexus_tr(STR_SPLASH_SKIP);
        float skip_sc = 0.74f;
        int slw = nexus_font_width(st->pgf, skip_sc, skip_lbl);
        for (int i = 0; i < 4 && slw > 236 && slw > 0; i++) {
            skip_sc *= (236.0f / (float)slw) * 0.96f;
            slw = nexus_font_width(st->pgf, skip_sc, skip_lbl);
        }
        float tot_w = 18.0f + 6.0f + 18.0f + 8.0f + (float)slw;
        float hx = (960.0f - tot_w) * 0.5f;
        hx += nexus_draw_ps_btn(st->pgf, hx, 435.0f, NEXUS_PS_CROSS, 0.90f) + 6.0f;
        hx += nexus_draw_ps_btn(st->pgf, hx, 435.0f, NEXUS_PS_CIRCLE, 0.90f) + 8.0f;
        nexus_font_draw(st->pgf, (int)hx, 449, c_white, skip_sc, skip_lbl);
    }

    vita2d_end_drawing();
    vita2d_swap_buffers();
}

static int splash_scan_cb(const char *stage, const char *curr_path, int games_found, int kicks_found, int pct, void *user)
{
    NexusSplashState *st = (NexusSplashState *)user;
    if (stage)
        snprintf(st->stage, sizeof(st->stage), "%s", stage);
    if (curr_path)
        snprintf(st->path, sizeof(st->path), "%s", curr_path);
    __atomic_store_n(&st->games_found, games_found, __ATOMIC_RELAXED);
    __atomic_store_n(&st->kicks_found, kicks_found, __ATOMIC_RELAXED);
    __atomic_store_n(&st->pct, pct, __ATOMIC_RELAXED);
    return __atomic_load_n(&st->skipped, __ATOMIC_RELAXED);
}

static int splash_scan_thread(SceSize args, void *argp)
{
    (void)args;
    NexusSplashState *st = *(NexusSplashState **)argp;
    nexus_scan_library_cb(splash_scan_cb, st);
    nexus_whdload_sync_legacy();
    __atomic_store_n(&st->pct, 100, __ATOMIC_RELAXED);
    __atomic_store_n(&st->done, 1, __ATOMIC_RELEASE);
    return sceKernelExitDeleteThread(0);
}

static void run_splash_and_scan(vita2d_pgf *pgf)
{
    nexus_ui_set_font(pgf);
    NexusSplashState st;
    memset(&st, 0, sizeof(st));
    st.pgf = pgf;
    st.start_ms = nexus_get_ticks_ms();
    st.boing_idx = 0;
    for (int i = 0; i < 2; i++) {
        st.boing[i] = vita2d_create_empty_texture_format(96, 96, SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ABGR);
        if (st.boing[i])
            vita2d_texture_set_filters(st.boing[i], SCE_GXM_TEXTURE_FILTER_LINEAR, SCE_GXM_TEXTURE_FILTER_LINEAR);
    }
    snprintf(st.stage, sizeof(st.stage), "%s", nexus_tr(STR_SPLASH_LOADING));

    NexusSplashState *st_ptr = &st;
    SceUID thr = sceKernelCreateThread(
        "nexus_scan",
        splash_scan_thread,
        0x10000100,
        256 * 1024,
        0,
        SCE_KERNEL_CPU_MASK_USER_1,
        NULL);
    if (thr >= 0) {
        sceKernelStartThread(thr, sizeof(st_ptr), &st_ptr);
    } else {
        nexus_scan_library_cb(splash_scan_cb, &st);
        nexus_whdload_sync_legacy();
        st.done = 1;
        st.pct = 100;
    }

    float smooth_pct = 2.0f;
    uint32_t done_t0 = 0;
    while (1) {
        uint32_t now_ms = nexus_get_ticks_ms();
        if (splash_check_skip_input())
            __atomic_store_n(&st.skipped, 1, __ATOMIC_RELAXED);
        int done = __atomic_load_n(&st.done, __ATOMIC_ACQUIRE);
        int target_pct = __atomic_load_n(&st.pct, __ATOMIC_RELAXED);
        int gf = __atomic_load_n(&st.games_found, __ATOMIC_RELAXED);
        int kf = __atomic_load_n(&st.kicks_found, __ATOMIC_RELAXED);
        smooth_pct += ((float)target_pct - smooth_pct) * 0.28f;
        draw_splash_screen(&st, st.stage, st.path, gf, kf, smooth_pct, now_ms);
        if (done) {
            if (__atomic_load_n(&st.skipped, __ATOMIC_RELAXED))
                break;
            if (done_t0 == 0)
                done_t0 = now_ms;
            if ((now_ms - done_t0) >= 550u && smooth_pct >= 98.5f)
                break;
        }
    }

    if (thr >= 0) {
        sceKernelWaitThreadEnd(thr, NULL, NULL);
        sceKernelDeleteThread(thr);
    }
    vita2d_wait_rendering_done();
    for (int i = 0; i < 2; i++) {
        if (st.boing[i]) {
            vita2d_free_texture(st.boing[i]);
            st.boing[i] = NULL;
        }
    }
    for (int w = 0; w < 20; w++) {
        SceCtrlData rpad;
        memset(&rpad, 0, sizeof(rpad));
        sceCtrlPeekBufferPositive(0, &rpad, 1);
        if ((rpad.buttons & (SCE_CTRL_CROSS | SCE_CTRL_CIRCLE | SCE_CTRL_START)) == 0)
            break;
        sceKernelDelayThread(15000);
    }
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;

    scePowerSetArmClockFrequency(444);
    scePowerSetBusClockFrequency(222);
    scePowerSetGpuClockFrequency(222);
    scePowerSetGpuXbarClockFrequency(166);

    SceAppUtilInitParam init_param;
    SceAppUtilBootParam boot_param;
    memset(&init_param, 0, sizeof(init_param));
    memset(&boot_param, 0, sizeof(boot_param));
    sceAppUtilInit(&init_param, &boot_param);
    SceCommonDialogConfigParam cd_param;
    sceCommonDialogConfigParamInit(&cd_param);
    sceCommonDialogSetConfigParam(&cd_param);

    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
    sceTouchSetSamplingState(SCE_TOUCH_PORT_BACK, SCE_TOUCH_SAMPLING_STATE_START);
    sceSysmoduleLoadModule(SCE_SYSMODULE_PGF);

    nexus_lang_init();
    nexus_settings_load();

    vita2d_init_advanced(4 * 1024 * 1024);
    vita2d_set_clear_color(RGBA8(8, 18, 32, 255));
    vita2d_pgf *pgf = vita2d_load_default_pgf();

    if (nexus_load_pending_launch(&g_nexus_launch) && g_nexus_launch.game.title[0]) {
        nexus_take_skip_bubble();
        run_emulation_session(pgf);
        return 0;
    }

    if (!nexus_take_skip_bubble()) {
        if (nexus_bubble_resolve_direct(&g_nexus_launch) && g_nexus_launch.game.title[0]) {
            nexus_ui_set_font(pgf);
            run_emulation_session(pgf);
            return 0;
        }
        char app_param[1024];
        memset(app_param, 0, sizeof(app_param));
        if (sceAppMgrGetAppParam(app_param) >= 0 && strstr(app_param, "nx_")) {
            nexus_ui_set_font(pgf);
            if (nexus_bubble_resolve_launch(app_param, &g_nexus_launch) && g_nexus_launch.game.title[0]) {
                run_emulation_session(pgf);
                return 0;
            }
            draw_prep_status(nexus_tr(STR_WHD_ERROR), 0, 0, 100, pgf);
            sceKernelDelayThread(1800000);
        }
    }

    nexus_ensure_dirs();

    if (nexus_take_skip_scan() && nexus_load_library_cache() && g_nexus_game_count > 0) {
        nexus_whdload_sync_legacy();
        nexus_ui_init(pgf);
    } else {
        run_splash_and_scan(pgf);
        nexus_ui_init(pgf);
    }

    SceCtrlData init_pad;
    memset(&init_pad, 0, sizeof(init_pad));
    sceCtrlPeekBufferPositive(0, &init_pad, 1);
    uint32_t ui_prev_btn = init_pad.buttons;
    int ui_prev_touch = 0;
    int running = 1;

    while (running) {
        uint32_t now_ms = nexus_get_ticks_ms();
        SceCtrlData up;
        memset(&up, 0, sizeof(up));
        sceCtrlPeekBufferPositive(0, &up, 1);
        SceTouchData ut;
        memset(&ut, 0, sizeof(ut));
        sceTouchPeek(SCE_TOUCH_PORT_FRONT, &ut, 1);

        uint32_t held = up.buttons;
        uint32_t newly = held & ~ui_prev_btn;
        ui_prev_btn = held;

        int t_down = ut.reportNum > 0;
        int t_click = t_down && !ui_prev_touch;
        int tx = t_down ? (ut.report[0].x / 2) : 0;
        int ty = t_down ? (ut.report[0].y / 2) : 0;
        ui_prev_touch = t_down;

        int launch_idx = -1;
        int act = nexus_ui_run_frame(newly, held, (int)up.lx - 128, (int)up.ly - 128, t_down, t_click, tx, ty, now_ms, &launch_idx);

        if (act == NEXUS_ACT_LAUNCH_GAME && launch_idx >= 0 && launch_idx < g_nexus_game_count) {
            NexusLaunchContext ctx;
            if (nexus_build_launch_context(&g_nexus_games[launch_idx], &ctx)) {
                nexus_mark_recent(launch_idx);
                nexus_ftp_stop();
                nexus_settings_save();
                nexus_save_pending_launch(&ctx);
                nexus_ui_shutdown();
                vita2d_fini();
                sceAppMgrLoadExec("app0:eboot.bin", NULL, NULL);
                return 0;
            }
        } else if (act == NEXUS_ACT_QUIT_LIVEAREA) {
            running = 0;
            break;
        }

        vita2d_start_drawing();
        vita2d_clear_screen();
        nexus_ui_draw(now_ms);
        vita2d_end_drawing();
        vita2d_common_dialog_update();
        vita2d_swap_buffers();
    }

    nexus_ftp_stop();
    nexus_settings_save();
    nexus_ui_shutdown();
    vita2d_fini();
    sceKernelExitProcess(0);
    return 0;
}
