int kickstart=1;
int oldkickstart=-1;

extern char launchDir[300];

extern "C" int main( int argc, char *argv[] );

#include "sysconfig.h"
#include "sysdeps.h"
#include <assert.h>
#include <stdio.h>
#include <stdarg.h>
#ifdef USE_UAE4ALL_VKBD
#include "vkbd.h"
#endif
#include "config.h"
#include "uae.h"
#include "options.h"
#include "thread.h"
#include "debug_uae4all.h"
#include "gensound.h"
#include "events.h"
#include "memory-uae.h"
#include "audio.h"
#include "sound.h"
#include "custom.h"
#include "m68k/m68k_intrf.h"
#include "disk.h"
#include "disk_sound.h"
#include "debug.h"
#include "xwin.h"
#include "joystick.h"
#include "keybuf.h"
#include "gui.h"
#include "zfile.h"
#include "autoconf.h"
#ifdef PICASSO96
#include "picasso96.h"
#endif
#include "osemu.h"
#include "exectasks.h"
#include "bsdsocket.h"
#include "drawing.h"
#include "menu.h"
#include "menu_config.h"
#include "gp2xutil.h"
#include "akiko.h"
#include "cdrom.h"
#ifdef __SWITCH__
#include "switch/whdload_manager_switch.h"
#include "switch/uae_gui_switch.h"
#endif
#include "native2amiga.h"

#ifdef USE_SDL
#include "SDL.h"
#ifdef __PSP2__
#include <SDL_ttf.h>
#endif
#ifdef __SWITCH__
#include <SDL_image.h>
#include <SDL_ttf.h>
#include "sdl2_to_sdl1.h"
extern void update_joycon_mode(void);
#endif
extern SDL_Surface *current_screenshot;
#endif
#ifdef GP2X
#include "gp2xutil.h"
#endif

#ifdef USE_UAE4ALL_VKBD
#include "vkbd.h"
#endif

#if defined(__PSP2__)
#include <psp2/shellutil.h>
#include "psp2_touch.h"
#include <psp2/appmgr.h>
#ifdef DEBUG_UAE4ALL
#endif
#endif

#if defined(__SWITCH__)
#include "switch_touch.h"
#endif

long int version = 256*65536L*UAEMAJOR + 65536L*UAEMINOR + UAESUBREV;

struct uae_prefs currprefs, changed_prefs;

int no_gui = 0;
int joystickpresent = 0;
int cloanto_rom = 0;

int64_t g_uae_epoch = 0;

struct gui_info gui_data;

char warning_buffer[256];

#ifdef __PSP2__
static FILE *vita_debug_log_file = NULL;

static void vita_debug_log_init(void)
{
    mkdir("ux0:/data/uae4all", 0777);
    mkdir("ux0:/data/uae4all/roms", 0777);
    mkdir("ux0:/data/uae4all/saves", 0777);
    mkdir("ux0:/data/uae4all/conf", 0777);
    mkdir("ux0:/data/uae4all/kickstarts", 0777);
    mkdir("ux0:/data/uae4all/thumbs", 0777);
    mkdir("ux0:/data/uae4all/tmp", 0777);
    vita_debug_log_file = fopen("ux0:/data/uae4all/crash.log", "w");
    if (vita_debug_log_file) {
        fprintf(vita_debug_log_file, "[VITA] vita_debug_log_init() open\n");
        fflush(vita_debug_log_file);
    }
}

void vita_write_log (const char *fmt, ...)
{
    if (!vita_debug_log_file)
        return;
    va_list ap;
    va_start(ap, fmt);
    vfprintf(vita_debug_log_file, fmt, ap);
    fflush(vita_debug_log_file);
    va_end(ap);
}

static void vita_debug_log_close(void)
{
    if (vita_debug_log_file) {
        fprintf(vita_debug_log_file, "[VITA] vita_debug_log_close()\n");
        fclose(vita_debug_log_file);
        vita_debug_log_file = NULL;
    }
}
#endif

bool resetOnStartingApp = false;
extern char config_load_filename[300];


void discard_prefs ()
{
}

void default_prefs ()
{
    produce_sound = 2;
    prefs_gfx_framerate = 0;

    strcpy (prefs_df[0], ROM_PATH_PREFIX "df0.adf");
    strcpy (prefs_df[1], ROM_PATH_PREFIX "df1.adf");

	snprintf(romfile, 256, "%s/kickstarts/%s",launchDir,kickstarts_rom_names[kickstart]);
	if(strlen(extended_rom_names[kickstart]) == 0)
	  snprintf(extfile, 256, "");
	else
	  snprintf(extfile, 256, "%s/kickstarts/%s",launchDir,extended_rom_names[kickstart]);
	FILE *f=fopen (romfile, "r" );
	if(!f){
		strcpy (romfile, "kick.rom");
	}
	else fclose(f);

	snprintf(romkeyfile, 256, "%s/kickstarts/%s",launchDir,"rom.key");

	f=fopen (romkeyfile, "r" );
	if(!f)
	{
#ifdef __SWITCH__
		static const char *romkey_paths[] = {
			"rom.key",
			"/switch/uae4all/kickstarts/rom.key",
			"/switch/uae4all/rom.key",
			"/switch/uae4all2/kickstarts/rom.key",
			"/switch/uae4all2hd/kickstarts/rom.key",
			"/switch/amiganexus/kickstarts/rom.key",
			"/uae4all/kickstarts/rom.key",
			"/uae4all2hd/kickstarts/rom.key",
			"sdmc:/switch/uae4all/kickstarts/rom.key",
			"sdmc:/switch/uae4all2hd/kickstarts/rom.key",
			NULL
		};
		int key_found = 0;
		for (int ki = 0; romkey_paths[ki]; ki++) {
			FILE *kf = fopen(romkey_paths[ki], "rb");
			if (kf) {
				fclose(kf);
				strncpy(romkeyfile, romkey_paths[ki], 255);
				romkeyfile[255] = '\0';
				key_found = 1;
				break;
			}
		}
		if (!key_found)
			strcpy(romkeyfile, "rom.key");
#else
		strcpy (romkeyfile, "rom.key");
#endif
	}
	else fclose(f);

#ifdef ANDROIDSDL
	if (uae4all_init_rom(romfile)==-1)
	{
	  snprintf(romfile, 256, "%s/Android/data/com.cloanto.amigaforever.essentials/files/rom/%s",getenv("SDCARD"),af_kickstarts_rom_names[kickstart]);
	  FILE *f3=fopen (romfile, "r" );
	  if(!f3)
	  {
		  strcpy (romfile, "kick.rom");
	  }
	  else fclose(f3);

	  snprintf(romkeyfile, 256, "%s/Android/data/com.cloanto.amigaforever.essentials/files/rom/%s",getenv("SDCARD"),"rom.key");
	  FILE *f4=fopen (romkeyfile, "r" );
	  if(!f4)
	  {
		strcpy (romkeyfile, "rom.key");
	  }
	  else fclose(f4);
	}
#endif

    prefs_chipmem_size = 0x00100000;
    prefs_bogomem_size = 0;
	changed_prefs.fastmem_size = 0;
}

int quit_program = 0;

void uae_reset (void)
{
    gui_purge_events();
#ifdef USE_UAE4ALL_VKBD
	vkbd_reset_sticky_keys();
#endif
    cdrom_audio_stop();
    black_screen_now();
    quit_program = 2;
    set_special (SPCFLAG_BRK);
}

void uae_quit (void)
{
    if (quit_program != -1)
	quit_program = -1;
}

void reset_all_systems (void)
{
    cdrom_audio_stop();
    init_eventtab ();
    memory_reset ();
    filesys_prepare_reset ();
    filesys_reset ();
#ifdef __SWITCH__
    if (mainMenu_whdload_game[0] != '\0') {
        write_log("[SWITCH] reset_all_systems: preparing whdload launch for '%s'\n", mainMenu_whdload_game);
        switch_whdload_prepare_launch(mainMenu_whdload_game);
    }
#endif
    reset_hdConf();
#ifdef __SWITCH__
    {
        extern void reset_auto_display(void);
        extern void switch_reset_auto_display_scaling(void);
        reset_auto_display();
        switch_reset_auto_display_scaling();
    }
    {
        extern int kickstart;
        extern int mainMenu_CPU_model;
        extern int mainMenu_chipMemory;
        extern int mainMenu_fastMemory;
        extern int mainMenu_bootHD;
        extern int mainMenu_displayAuto;
        extern int displayAutoMode;
        extern int cdrom_is_inserted;
        extern int cdrom_is_cd32_mode(void);
        extern int nr_units(struct uaedev_mount_info *mountinfo);
        extern void switch_trace(const char *fmt, ...);
        switch_trace("reset_all_systems ks=%d rom='%s' ext='%s' bootHD=%d units=%d cd=%d cd32=%d cpu=%d chip=0x%x mem=%d/%d auto=%d dispAuto=%d",
            kickstart, romfile, extfile, mainMenu_bootHD, nr_units(currprefs.mountinfo),
            cdrom_is_inserted, cdrom_is_cd32_mode(), mainMenu_CPU_model, changed_prefs.chipset_mask,
            mainMenu_chipMemory, mainMenu_fastMemory, mainMenu_displayAuto, displayAutoMode);
        extern int mainMenu_chipset;
        extern int mainMenu_cycleExact;
        extern int blitter_in_partial_mode;
        switch_trace("bootprefs chipset=%d cycleExact=%d immblit=%d partial=%d cpu_level=%d fastmem=0x%x gfxmem=0x%x",
            mainMenu_chipset, mainMenu_cycleExact, changed_prefs.immediate_blits ? 1 : 0,
            blitter_in_partial_mode, changed_prefs.cpu_level,
            changed_prefs.fastmem_size, changed_prefs.gfxmem_size);
    }
#endif
    filesys_start_threads ();
}

#ifdef __SWITCH__
#include <unistd.h>
static int s_auto_guard_frames = -1;

void switch_trace(const char *fmt, ...)
{
    static int s_first = 1;
    if (s_first) {
        if (access("./crash_trace.log", F_OK) == 0) {
            remove("./crash_trace_prev.log");
            rename("./crash_trace.log", "./crash_trace_prev.log");
        }
    }
    FILE *f = fopen("./crash_trace.log", s_first ? "w" : "a");
    if (!f)
        return;
    s_first = 0;
    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
}

void switch_auto_guard_startup(void)
{
    if (access("./auto_screen.off", F_OK) == 0)
        remove("./auto_screen.off");
    if (access("./auto_screen.guard", F_OK) == 0) {
        remove("./auto_screen.guard");
        switch_trace("previous session did not complete disarm");
    }
}

void switch_auto_unblock(void)
{
    remove("./auto_screen.off");
}

void switch_auto_guard_arm(void)
{
    FILE *f = fopen("./auto_screen.guard", "w");
    if (f) {
        fputs("1", f);
        fclose(f);
    }
    s_auto_guard_frames = 0;
}

void switch_auto_guard_disarm(void)
{
    if (s_auto_guard_frames >= 0)
        remove("./auto_screen.guard");
    s_auto_guard_frames = -1;
}

void switch_auto_guard_tick(void)
{
    if (s_auto_guard_frames < 0)
        return;
    if (++s_auto_guard_frames >= 900) {
        remove("./auto_screen.guard");
        s_auto_guard_frames = -1;
        switch_trace("auto screen stable for 900 frames");
    }
}
#endif

void do_start_program (void)
{
#ifdef __SWITCH__
	extern void switch_trace(const char *fmt, ...);
	switch_trace("m68k_go enter");
#endif
	quit_program = 2;
	m68k_go (1);
}

void do_leave_program (void)
{
#ifdef __SWITCH__
    static int s_switch_left = 0;
    if (s_switch_left)
        return;
    s_switch_left = 1;
    switch_auto_guard_disarm();
    mainMenu_singleJoycons = 0;
    update_joycon_mode();
    switch_gui_shutdown_final();
#endif
#ifdef USE_SDL
#if defined(__PSP2__) || defined(__SWITCH__)
#ifdef USE_UAE4ALL_VKBD
	vkbd_quit();
#endif
#ifdef __PSP2__
	psp2QuitTouch();
#endif
#endif
  if(current_screenshot != NULL) {
    SDL_FreeSurface(current_screenshot);
    current_screenshot = NULL;
  }
#endif

    akiko_nvram_flush ();
#if defined(__PSP2__) || defined(__SWITCH__)
    cdrom_close_image ();
#endif
    graphics_leave ();
#ifdef PICASSO96
    picasso_shutdown ();
#endif
    close_joystick ();
    close_sound ();
#ifdef __SWITCH__
    switch_video_shutdown();
    if (TTF_WasInit())
        TTF_Quit();
    if (IMG_Init(0))
        IMG_Quit();
#endif
    zfile_exit ();
#ifdef USE_SDL
    SDL_Quit ();
#endif
    memory_cleanup ();
#ifdef __SWITCH__
    socketExit();
    romfsExit();
#endif
}

void start_program (void)
{
    do_start_program ();
}

void leave_program (void)
{
    do_leave_program ();
#ifdef __PSP2__
    vita_debug_log_close();
#endif
}

void real_main (int argc, char **argv)
{
#if defined(__PSP2__)
    vita_debug_log_init();
	write_log("[VITA] real_main() start argc=%d argv=%p\n", argc, argv);
#ifdef DEBUG_UAE4ALL
	write_log("[VITA] DEBUG_UAE4ALL active, shell log disabled\n");
#endif
#endif

#if defined(__PSP2__)
	write_log("[VITA] init touch\n");
	psp2InitTouch();
	write_log("[VITA] touch init done\n");
#endif

#if defined(__SWITCH__)
    romfsInit();
    socketInitializeDefault();
    switch_auto_guard_startup();
    switch_trace("real_main start");
#endif

#ifdef USE_SDL
    SDL_Init (SDL_INIT_VIDEO | SDL_INIT_JOYSTICK
#if !defined(NO_SOUND) && !defined(GP2X)
 			| SDL_INIT_AUDIO
#endif
	);
#endif

#if defined(__PSP2__)
    {
        SDL_Surface *loading_screen = SDL_SetVideoMode(960, 544, 16, SDL_HWSURFACE | SDL_DOUBLEBUF);
        if (!loading_screen)
            loading_screen = SDL_SetVideoMode(960, 544, 16, SDL_SWSURFACE | SDL_DOUBLEBUF);
        if (loading_screen) {
            SDL_FillRect(loading_screen, NULL, SDL_MapRGB(loading_screen->format, 8, 10, 16));
            SDL_Rect bar = { 240, 330, 480, 8 };
            SDL_FillRect(loading_screen, &bar, SDL_MapRGB(loading_screen->format, 255, 140, 0));
            if (TTF_Init() == 0) {
                TTF_Font *font = TTF_OpenFont("app0:/data/font.ttf", 28);
                TTF_Font *small = TTF_OpenFont("app0:/data/font.ttf", 18);
                SDL_Color white = { 255, 255, 255, 255 };
                SDL_Color orange = { 255, 140, 0, 255 };
                if (font) {
                    SDL_Surface *text = TTF_RenderUTF8_Blended(font, "Loading UAE4ALL2 HD...", white);
                    if (text) {
                        SDL_Rect dst = { (Sint16)((960 - text->w) / 2), 210, (Uint16)text->w, (Uint16)text->h };
                        SDL_BlitSurface(text, NULL, loading_screen, &dst);
                        SDL_FreeSurface(text);
                    }
                    TTF_CloseFont(font);
                }
                if (small) {
                    SDL_Surface *text = TTF_RenderUTF8_Blended(small, "Please wait", orange);
                    if (text) {
                        SDL_Rect dst = { (Sint16)((960 - text->w) / 2), 260, (Uint16)text->w, (Uint16)text->h };
                        SDL_BlitSurface(text, NULL, loading_screen, &dst);
                        SDL_FreeSurface(text);
                    }
                    TTF_CloseFont(small);
                }
                TTF_Quit();
            }
            SDL_Flip(loading_screen);
        }
    }
	scePowerSetArmClockFrequency(444);
    write_log("[VITA] set arm clock\n");
    scePowerSetGpuClockFrequency(222);
    write_log("[VITA] set gpu clock\n");
    scePowerSetBusClockFrequency(222);
    write_log("[VITA] set bus clock\n");
    scePowerSetGpuXbarClockFrequency(222);
    write_log("[VITA] set gpu xbar\n");
#endif

  g_uae_epoch = read_processor_time();
  syncbase = 1000000;

#if defined(__PSP2__)
	mkdir("ux0:/data/uae4all", 0777);
	mkdir("ux0:/data/uae4all/roms", 0777);
	mkdir("ux0:/data/uae4all/saves", 0777);
	mkdir("ux0:/data/uae4all/conf", 0777);
	mkdir("ux0:/data/uae4all/kickstarts", 0777);
    mkdir("ux0:/data/uae4all/thumbs", 0777);
    mkdir("ux0:/data/uae4all/tmp", 0777);
	strcpy(launchDir, "ux0:/data/uae4all");
#elif defined(__SWITCH__)
    if (argc >= 1 && argv != NULL && argv[0] != NULL && argv[0][0] != '\0') {
        strncpy(launchDir, argv[0], sizeof(launchDir) - 1);
        launchDir[sizeof(launchDir) - 1] = '\0';
        char *sl = strrchr(launchDir, '/');
        char *bs = strrchr(launchDir, '\\');
        char *cut = (sl && (!bs || sl > bs)) ? sl : bs;
        if (cut && cut > launchDir) {
            *cut = '\0';
            if (chdir(launchDir) != 0)
                strcpy(launchDir, ".");
        } else {
            strcpy(launchDir, ".");
        }
    } else {
        strcpy(launchDir, ".");
    }
    mkdir("./data", 0777);
    mkdir("./data/covers", 0777);
    mkdir("./data/whdload", 0777);
    mkdir("./roms", 0777);
    mkdir("./saves", 0777);
    mkdir("./conf", 0777);
    mkdir("./kickstarts", 0777);
    mkdir("./thumbs", 0777);
    mkdir("./tmp", 0777);
    mkdir("./screenshots", 0777);
    mkdir("./backups", 0777);
#else
	getcwd(launchDir,250);
#endif
    default_prefs_uae (&currprefs);
    default_prefs();

#ifdef GP2X
    gp2x_init(argc, argv);
#endif
	SetDefaultMenuSettings(1);
#if defined(__SWITCH__)
    if (argc >= 2 && argv != NULL && argv[1] != NULL && argv[1][0] != '\0') {
        snprintf(config_load_filename, 300, "%s", argv[1]);
        resetOnStartingApp = true;
    }
#endif
#if defined(__PSP2__)
    char boot_params[1024];
    sceAppMgrGetAppParam(boot_params);
	if (strstr(boot_params,"psgm:play") && strstr(boot_params, "&param=")) {
		snprintf(config_load_filename, 300, strstr(boot_params, "&param=") + 7);
        resetOnStartingApp = true;
    }
#endif
    loadconfig (1);
    write_log("[VITA] loadconfig done\n");
    if (! graphics_setup ()) {
	    write_log("[VITA] graphics_setup failed\n");
	    exit (1);
    }
    write_log("[VITA] graphics_setup done\n");
    rtarea_init ();
    write_log("[VITA] rtarea_init done\n");

    hardfile_install();
    write_log("[VITA] hardfile_install done\n");

    if (! setup_sound ()) {
	write_log ("Sound driver unavailable: Sound output disabled\n");
	produce_sound = 0;
    }
    write_log("[VITA] setup_sound done produce_sound=%d\n", produce_sound);
    init_joystick ();
    write_log("[VITA] init_joystick done\n");

	int err = gui_init ();
	if (err == -1) {
	    write_log ("Failed to initialize the GUI\n");
#ifdef __PSP2__
        vita_debug_log_close();
        return;
#elif defined(__SWITCH__)
        leave_program();
        return;
#endif
	} else if (err == -2) {
	    write_log ("GUI returned exit status -2\n");
#ifdef __SWITCH__
        leave_program();
        return;
#else
	    exit (0);
#endif
	}
    write_log("[VITA] gui_init returned %d\n", err);
    if (sound_available && produce_sound > 1 && ! init_audio ()) {
	write_log ("Sound driver unavailable: Sound output disabled\n");
	produce_sound = 0;
    }
    write_log("[VITA] init_audio done produce_sound=%d sound_available=%d\n", produce_sound, sound_available);
    rtarea_setup ();

    keybuf_init ();

#ifdef USE_AUTOCONFIG
    expansion_init ();
#endif

    memory_init ();

    filesys_install ();
    native2amiga_install ();

    custom_init ();
    DISK_init ();
#if defined(__PSP2__) || defined(__SWITCH__)
    disk_sound_reset ();
#endif

    m68k_init(0);

    gui_update ();

#ifdef GP2X
    switch_trace("switch_to_hw_sdl begin");
    switch_to_hw_sdl(1);
    switch_trace("switch_to_hw_sdl end");
#endif
	{
		switch_trace("start_program enter");
		start_program ();
	}
    leave_program ();
}

#ifndef NO_MAIN_IN_MAIN_C
int main (int argc, char *argv[])
{
    real_main (argc, argv);
    return 0;
}


void default_prefs_uae (struct uae_prefs *p)
{
    p->chipset_mask = CSMASK_ECS_AGNUS;

    p->cpu_level = M68000;

    p->fastmem_size = 0x00000000;
#if !( defined(PANDORA) || defined(ANDROIDSDL) )
    p->z3fastmem_size = 0x00000000;
#endif
#if !( defined(PANDORA) || defined(ANDROIDSDL) ) || defined(PICASSO96)
    p->gfxmem_size = 0x00000000;
#endif

    p->mountinfo = alloc_mountinfo ();
}

void discard_prefs_uae (struct uae_prefs *p)
{
    free_mountinfo (p->mountinfo);
}
#endif
