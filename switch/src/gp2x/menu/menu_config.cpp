#define _MENU_CONFIG_CPP

#include "sysconfig.h"
#include "sysdeps.h"
#include "config.h"
#include "menu.h"
#include "menu_config.h"
#include "autoconf.h"
#include "options.h"
#include "gui.h"
#include "sound.h"
#include "disk_sound.h"
#include "custom.h"
#include "gp2x.h"
#include "cfgfile.h"
#include "cdrom.h"
#if defined(__PSP2__) || defined(__SWITCH__)
#include "midi_synth.h"
#endif

extern int kickstart;
extern int bReloadKickstart;
extern int blitter_in_partial_mode;
extern int sound_rate;
extern int skipintro;
extern int screenWidth;
extern int moveX;
extern int moveY;


#ifdef __SWITCH__
#include "memory-uae.h"
#include "xwin.h"
#include "drawing.h"
#include "switch_kbd.h"
#include "switch/whdload_manager_switch.h"
extern "C" {
extern int switch_set_kickstart(int index, int load_rom);
extern void switch_mark_config_preserved(void);
}
extern int kickstart_warning;
#endif

#ifdef __PSP2__
#include "psp2_kbdvita.h"
#endif

#if !( defined(PANDORA) || defined(ANDROIDSDL) )
extern int timeslice_mode;
#endif
extern char launchDir[300];
extern char currentDir[300];
extern int nr_drives;
#if defined(__PSP2__) || defined(__SWITCH__)
static char config_filename[255] = "uae4all.cfg";
#else
extern char *config_filename;
#endif

extern void extractFileName(char * str,char *buffer);


char filename0[256] = "";
char filename1[256] = "";
char filename2[256] = "";
char filename3[256] = "";

char config_load_filename[300] = "";

int mainMenu_chipMemory = DEFAULT_CHIPMEM_SELECT;
int mainMenu_slowMemory = 0;
int mainMenu_fastMemory = 0;
int mainMenu_rtgMemory = 0;

int mainMenu_bootHD = DEFAULT_ENABLE_HD;
int mainMenu_filesysUnits = 0;

int mainMenu_drives = DEFAULT_DRIVES;
int mainMenu_floppyspeed = 100;
int mainMenu_CPU_model = DEFAULT_CPU_MODEL;
int mainMenu_chipset = DEFAULT_CHIPSET_SELECT;
int mainMenu_spriteCollisions = DEFAULT_SPRITECOLLISIONS;
int mainMenu_sound = DEFAULT_SOUND;
int mainMenu_soundStereo = 1;
int mainMenu_soundStereoSep = 4;
int mainMenu_diskSoundVolume = 35;
int mainMenu_CPU_speed = 0;

int mainMenu_cpuSpeed = 600;

int mainMenu_joyConf = 0;
int mainMenu_joyPort = 2;
int mainMenu_autofireRate = 8;
int mainMenu_customAutofireButton = 0;
int mainMenu_showStatus = DEFAULT_STATUSLN;
int mainMenu_background = 0;
int mainMenu_font = 0;
int mainMenu_mouseMultiplier = DEFAULT_MOUSEMULTIPLIER;
int mainMenu_mouseEmulation = 1;
int mainMenu_mouseDevice = 0;
int mainMenu_mouseAcceleration = 0;
int mainMenu_mouseSlowFactor = 2;
int mainMenu_mouseSlowButton = 1;
int mainMenu_mouseFastFactor = 2;
int mainMenu_mouseFastButton = 2;
int mainMenu_mouseSwapButtons = 0;
int mainMenu_stylusOffset = 0;
int mainMenu_tapDelay = 10;
int mainMenu_customControls = 0;
int mainMenu_custom_currentlyEditingControllerNr = 0;
int mainMenu_custom_dpad = 0;
int mainMenu_custom_up[MAX_NUM_CONTROLLERS] = { };
int mainMenu_custom_down[MAX_NUM_CONTROLLERS] = { };
int mainMenu_custom_left[MAX_NUM_CONTROLLERS] = { };
int mainMenu_custom_right[MAX_NUM_CONTROLLERS] = { };
int mainMenu_custom_stickup[MAX_NUM_CONTROLLERS] = { };
int mainMenu_custom_stickdown[MAX_NUM_CONTROLLERS] = { };
int mainMenu_custom_stickleft[MAX_NUM_CONTROLLERS] = { };
int mainMenu_custom_stickright[MAX_NUM_CONTROLLERS] = { };
int mainMenu_custom_A[MAX_NUM_CONTROLLERS] = { };
int mainMenu_custom_B[MAX_NUM_CONTROLLERS] = { };
int mainMenu_custom_X[MAX_NUM_CONTROLLERS] = { };
int mainMenu_custom_Y[MAX_NUM_CONTROLLERS] = { };
int mainMenu_custom_L[MAX_NUM_CONTROLLERS] = { };
int mainMenu_custom_R[MAX_NUM_CONTROLLERS] = { };
#ifdef __SWITCH__
int mainMenu_custom_L2[MAX_NUM_CONTROLLERS] = { };
int mainMenu_custom_R2[MAX_NUM_CONTROLLERS] = { };
int mainMenu_custom_L3[MAX_NUM_CONTROLLERS] = { };
int mainMenu_custom_R3[MAX_NUM_CONTROLLERS] = { };
#endif
#if defined(__PSP2__) || defined(__SWITCH__)
int mainMenu_custom_controlSet = 0;
int mainMenu_customPreset_up[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS] = { };
int mainMenu_customPreset_down[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS] = { };
int mainMenu_customPreset_left[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS] = { };
int mainMenu_customPreset_right[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS] = { };
int mainMenu_customPreset_stickup[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS] = { };
int mainMenu_customPreset_stickdown[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS] = { };
int mainMenu_customPreset_stickleft[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS] = { };
int mainMenu_customPreset_stickright[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS] = { };
int mainMenu_customPreset_A[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS] = { };
int mainMenu_customPreset_B[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS] = { };
int mainMenu_customPreset_X[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS] = { };
int mainMenu_customPreset_Y[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS] = { };
int mainMenu_customPreset_L[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS] = { };
int mainMenu_customPreset_R[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS] = { };
#ifdef __SWITCH__
int mainMenu_customPreset_L2[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS] = { };
int mainMenu_customPreset_R2[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS] = { };
int mainMenu_customPreset_L3[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS] = { };
int mainMenu_customPreset_R3[MAX_NUM_CUSTOM_PRESETS][MAX_NUM_CONTROLLERS] = { };
#endif
#endif
int mainMenu_autofire = 0;
int mainMenu_autofireMode = 0;

int mainMenu_displayedLines = 240;
int mainMenu_displayHires = 0;
char presetMode[20] = "320x240 upscaled";
int presetModeId = 2;
int mainMenu_cutLeft = 0;
int mainMenu_cutRight = 0;
int mainMenu_footerSize = 0;
int mainMenu_screenOffsetY = 0;
int mainMenu_screenOffsetX = 0;
int mainMenu_autoCrop = 0;
int mainMenu_displayAuto = 1;
int mainMenu_ntsc = DEFAULT_NTSC;
int mainMenu_frameskip = 0;
int mainMenu_vkbdLanguage = 0;
int mainMenu_vkbdStyle = 0;
int mainMenu_vkbdTransparency = 1;
int mainMenu_vkbdPosition = 0;
int visibleAreaWidth = 320;


int saveMenu_n_savestate = 0;

#if defined(__PSP2__) || defined(__SWITCH__)
#if defined(__SWITCH__)
int mainMenu_shader = 1;
#else
int mainMenu_shader = 5;
#endif
int mainMenu_leftStickMouse = 0;
int mainMenu_touchControls = 1;
int mainMenu_deadZone = 1000;
int mainMenu_autoEjectFloppy = 1;
int mainMenu_midiSynth = 0;
int mainMenu_pinballMode = 0;
char mainMenu_whdload_game[128] = "";
char mainMenu_whdload_args[256] = "";
int mainMenu_whdload_mode = 0;
int mainMenu_whdload_blitter = 0;
int mainMenu_floppyWriteProtect[4] = { 0, 0, 0, 0 };
int mainMenu_cycleExact = 0;
#endif
#ifdef __SWITCH__
int mainMenu_swapAB = DEFAULT_SWAPAB;
int mainMenu_singleJoycons = DEFAULT_SINGLEJOYCONS;
int mainMenu_numPlayers = 1;
#endif

int mainMenu_autosave = DEFAULT_AUTOSAVE;
int mainMenu_libraryAutoScan = 1;
int mainMenu_button1 = GP2X_BUTTON_X;
int mainMenu_button2 = GP2X_BUTTON_A;
int mainMenu_autofireButton1 = GP2X_BUTTON_B;
int mainMenu_jump = -1;

int gp2xClockSpeed = -1;
int mainMenu_scanlines = 0;
int mainMenu_enableScreenshots = DEFAULT_ENABLESCREENSHOTS;
int mainMenu_enableScripts = DEFAULT_ENABLESCRIPTS;
int mainMenu_quickSwitch = 0;

#ifdef ANDROIDSDL
int mainMenu_onScreen = 1;
int mainMenu_onScreen_textinput = 1;
int mainMenu_onScreen_dpad = 1;
int mainMenu_onScreen_button1 = 1;
int mainMenu_onScreen_button2 = 1;
int mainMenu_onScreen_button3 = 1;
int mainMenu_onScreen_button4 = 1;
int mainMenu_onScreen_button5 = 0;
int mainMenu_onScreen_button6 = 0;
int mainMenu_custom_position = 0;
int mainMenu_pos_x_textinput = 0;
int mainMenu_pos_y_textinput = 0;
int mainMenu_pos_x_dpad = 4;
int mainMenu_pos_y_dpad = 215;
int mainMenu_pos_x_button1 = 430;
int mainMenu_pos_y_button1 = 286;
int mainMenu_pos_x_button2 = 378;
int mainMenu_pos_y_button2 = 286;
int mainMenu_pos_x_button3 = 430;
int mainMenu_pos_y_button3 = 214;
int mainMenu_pos_x_button4 = 378;
int mainMenu_pos_y_button4 = 214;
int mainMenu_pos_x_button5 = 430;
int mainMenu_pos_y_button5 = 142;
int mainMenu_pos_x_button6 = 378;
int mainMenu_pos_y_button6 = 142;
float mainMenu_button_size = 1.0;
int menuLoad_extfilter=1;
int mainMenu_FloatingJoystick=0;
#endif
#if defined(ANDROIDSDL) || defined(AROS)
int mainMenu_vsync=0;
#endif
char custom_kickrom[256] = "./kick.rom\0";
int mainMenu_useSavesFolder = DEFAULT_USESAVESFOLDER;

void SetDefaultMenuSettings(int general)
{
    mainMenu_chipMemory = DEFAULT_CHIPMEM_SELECT;
    mainMenu_slowMemory = 0;
    mainMenu_fastMemory = 0;
    UpdateMemorySettings();

	if(general < 2)
	{
		mainMenu_bootHD=DEFAULT_ENABLE_HD;
		kill_hd_configs();
    }

    if(general > 0) {
        uae4all_image_file0[0] = '\0';
        uae4all_image_file1[0] = '\0';
        uae4all_image_file2[0] = '\0';
        uae4all_image_file3[0] = '\0';

        mainMenu_drives = DEFAULT_DRIVES;
    }

    if (general == 1) {
        nr_drives = DEFAULT_DRIVES;
        uae4all_hard_dir[0] = '\0';
        uae4all_hard_file0[0] = '\0';
        uae4all_hard_file1[0] = '\0';
        uae4all_hard_file2[0] = '\0';
        uae4all_hard_file3[0] = '\0';
        uae4all_hard_file_ro[0] = 0;
        uae4all_hard_file_ro[1] = 0;
        uae4all_hard_file_ro[2] = 0;
        uae4all_hard_file_ro[3] = 0;
        strcpy(custom_kickrom, "./kick.rom");
        kickstart = DEFAULT_KICKSTART;
        snprintf(romfile, sizeof(romfile), "%s/kickstarts/%s", launchDir, kickstarts_rom_names[kickstart]);
        FILE *kick_file = fopen(romfile, "rb");
        if (!kick_file) {
            strcpy(romfile, "kick.rom");
        } else {
            fclose(kick_file);
        }
        if (extended_rom_names[kickstart][0] != '\0')
            snprintf(extfile, sizeof(extfile), "%s/kickstarts/%s", launchDir, extended_rom_names[kickstart]);
        else
            extfile[0] = '\0';
#if defined(__PSP2__) || defined(__SWITCH__)
        cdrom_close_image();
#endif
        bReloadKickstart = 1;
    }
    mainMenu_floppyspeed = 100;

    mainMenu_CPU_model = DEFAULT_CPU_MODEL;
    mainMenu_chipset = DEFAULT_CHIPSET_SELECT;
    UpdateCPUModelSettings();
    UpdateChipsetSettings();
    mainMenu_spriteCollisions = DEFAULT_SPRITECOLLISIONS;
    kickstart = DEFAULT_KICKSTART;
    mainMenu_sound = DEFAULT_SOUND;
    sound_rate = DEFAULT_SOUND_FREQ;
    mainMenu_soundStereo = 1;
    mainMenu_soundStereoSep = 4;
    mainMenu_diskSoundVolume = 35;
    disk_sound_set_volume(mainMenu_diskSoundVolume);
    disk_sound_reset();
    mainMenu_CPU_speed = 0;

    mainMenu_cpuSpeed = 600;
    mainMenu_joyConf = 0;
    mainMenu_joyPort = 2;
    mainMenu_autofireRate = 8;
    mainMenu_customAutofireButton = 0;
    mainMenu_showStatus = DEFAULT_STATUSLN;
    mainMenu_background = 0;
    mainMenu_font = 0;
    mainMenu_mouseMultiplier = DEFAULT_MOUSEMULTIPLIER;
    mainMenu_mouseEmulation = 1;
    mainMenu_mouseDevice = 0;
    mainMenu_mouseAcceleration = 0;
    mainMenu_mouseSlowFactor = 2;
    mainMenu_mouseSlowButton = 1;
    mainMenu_mouseFastFactor = 2;
    mainMenu_mouseFastButton = 2;
    mainMenu_mouseSwapButtons = 0;
    mainMenu_stylusOffset = 0;
    mainMenu_tapDelay = 10;
    mainMenu_customControls = 0;
	mainMenu_custom_currentlyEditingControllerNr = 0;
    mainMenu_custom_dpad = 0;
	 for (int i=0; i<MAX_NUM_CONTROLLERS; i++)
	 {
		 mainMenu_custom_up[i] = 0;
		 mainMenu_custom_down[i] = 0;
		 mainMenu_custom_left[i] = 0;
		 mainMenu_custom_right[i] = 0;
		 mainMenu_custom_stickup[i] = 0;
		 mainMenu_custom_stickdown[i] = 0;
		 mainMenu_custom_stickleft[i] = 0;
		 mainMenu_custom_stickright[i] = 0;
		 mainMenu_custom_A[i] = 0;
		 mainMenu_custom_B[i] = 0;
		 mainMenu_custom_X[i] = 0;
		 mainMenu_custom_Y[i] = 0;
		 mainMenu_custom_L[i] = 0;
		 mainMenu_custom_R[i] = 0;
#ifdef __SWITCH__
		 mainMenu_custom_L2[i] = 0;
		 mainMenu_custom_R2[i] = 0;
		 mainMenu_custom_L3[i] = 0;
		 mainMenu_custom_R3[i] = 0;
#endif
	}
#if defined(__PSP2__) || defined(__SWITCH__)
	 mainMenu_custom_controlSet = 0;
	 for (int i=0; i<MAX_NUM_CONTROLLERS; i++)
	 {
		 for (int j=0; j<MAX_NUM_CUSTOM_PRESETS; j++)
		 {
			mainMenu_customPreset_up[j][i] = 0;
			mainMenu_customPreset_down[j][i] = 0;
			mainMenu_customPreset_left[j][i] = 0;
			mainMenu_customPreset_right[j][i] = 0;
			mainMenu_customPreset_stickup[j][i] = 0;
			mainMenu_customPreset_stickdown[j][i] = 0;
			mainMenu_customPreset_stickleft[j][i] = 0;
			mainMenu_customPreset_stickright[j][i] = 0;
			mainMenu_customPreset_A[j][i] = 0;
			mainMenu_customPreset_B[j][i] = 0;
			mainMenu_customPreset_X[j][i] = 0;
			mainMenu_customPreset_Y[j][i] = 0;
			mainMenu_customPreset_L[j][i] = 0;
			mainMenu_customPreset_R[j][i] = 0;
#ifdef __SWITCH__
			mainMenu_customPreset_L2[j][i] = 0;
			mainMenu_customPreset_R2[j][i] = 0;
			mainMenu_customPreset_L3[j][i] = 0;
			mainMenu_customPreset_R3[j][i] = 0;
#endif
		}
	}
	mainMenu_customPreset_up[0][0] = -5;
	mainMenu_customPreset_down[0][0] = -6;
	mainMenu_customPreset_left[0][0] = -7;
	mainMenu_customPreset_right[0][0] = -8;
	mainMenu_customPreset_stickup[0][0] = -5;
	mainMenu_customPreset_stickdown[0][0] = -6;
	mainMenu_customPreset_stickleft[0][0] = -7;
	mainMenu_customPreset_stickright[0][0] = -8;
	mainMenu_customPreset_X[0][0] = -5;
	mainMenu_customPreset_B[0][0] = 23;
	mainMenu_customPreset_A[0][0] = -3;
	mainMenu_customPreset_Y[0][0] = -4;
	mainMenu_customPreset_L[0][0] = -2;
	mainMenu_customPreset_R[0][0] = -1;
#ifdef __SWITCH__
	mainMenu_customPreset_L2[0][0] = -26;
	mainMenu_customPreset_R2[0][0] = -25;
	mainMenu_customPreset_L3[0][0] = 0;
	mainMenu_customPreset_R3[0][0] = 0;
#endif
	mainMenu_customPreset_up[0][1] = -9;
	mainMenu_customPreset_down[0][1] = -10;
	mainMenu_customPreset_left[0][1] = -11;
	mainMenu_customPreset_right[0][1] = -12;
	mainMenu_customPreset_stickup[0][1] = -9;
	mainMenu_customPreset_stickdown[0][1] = -10;
	mainMenu_customPreset_stickleft[0][1] = -11;
	mainMenu_customPreset_stickright[0][1] = -12;
	mainMenu_customPreset_X[0][1] = -9;
	mainMenu_customPreset_B[0][1] = 0;
	mainMenu_customPreset_A[0][1] = -1;
	mainMenu_customPreset_Y[0][1] = -2;
	mainMenu_customPreset_L[0][1] = 0;
	mainMenu_customPreset_R[0][1] = 0;
#ifdef __SWITCH__
	mainMenu_customPreset_L2[0][1] = 0;
	mainMenu_customPreset_R2[0][1] = 0;
	mainMenu_customPreset_L3[0][1] = 0;
	mainMenu_customPreset_R3[0][1] = 0;
#endif
	mainMenu_customPreset_up[0][2] = -15;
	mainMenu_customPreset_down[0][2] = -16;
	mainMenu_customPreset_left[0][2] = -17;
	mainMenu_customPreset_right[0][2] = -18;
	mainMenu_customPreset_stickup[0][2] = -15;
	mainMenu_customPreset_stickdown[0][2] = -16;
	mainMenu_customPreset_stickleft[0][2] = -17;
	mainMenu_customPreset_stickright[0][2] = -18;
	mainMenu_customPreset_X[0][2] = -15;
	mainMenu_customPreset_B[0][2] = 0;
	mainMenu_customPreset_A[0][2] = -13;
	mainMenu_customPreset_Y[0][2] = -14;
	mainMenu_customPreset_L[0][2] = 0;
	mainMenu_customPreset_R[0][2] = 0;
#ifdef __SWITCH__
	mainMenu_customPreset_L2[0][2] = 0;
	mainMenu_customPreset_R2[0][2] = 0;
	mainMenu_customPreset_L3[0][2] = 0;
	mainMenu_customPreset_R3[0][2] = 0;
#endif
	mainMenu_customPreset_up[0][3] = -21;
	mainMenu_customPreset_down[0][3] = -22;
	mainMenu_customPreset_left[0][3] = -23;
	mainMenu_customPreset_right[0][3] = -24;
	mainMenu_customPreset_stickup[0][3] = -21;
	mainMenu_customPreset_stickdown[0][3] = -22;
	mainMenu_customPreset_stickleft[0][3] = -23;
	mainMenu_customPreset_stickright[0][3] = -24;
	mainMenu_customPreset_X[0][3] = -21;
	mainMenu_customPreset_B[0][3] = 0;
	mainMenu_customPreset_A[0][3] = -19;
	mainMenu_customPreset_Y[0][3] = -20;
	mainMenu_customPreset_L[0][3] = 0;
	mainMenu_customPreset_R[0][3] = 0;
#ifdef __SWITCH__
	mainMenu_customPreset_L2[0][3] = 0;
	mainMenu_customPreset_R2[0][3] = 0;
	mainMenu_customPreset_L3[0][3] = 0;
	mainMenu_customPreset_R3[0][3] = 0;
#endif

	mainMenu_customPreset_up[1][0] = 0;
	mainMenu_customPreset_down[1][0] = 2;
	mainMenu_customPreset_left[1][0] = 33;
	mainMenu_customPreset_right[1][0] = 30;
	mainMenu_customPreset_stickup[1][0] = 0;
	mainMenu_customPreset_stickdown[1][0] = 2;
	mainMenu_customPreset_stickleft[1][0] = 33;
	mainMenu_customPreset_stickright[1][0] = 30;
	mainMenu_customPreset_X[1][0] = 23;
	mainMenu_customPreset_B[1][0] = 34;
	mainMenu_customPreset_A[1][0] = 26;
	mainMenu_customPreset_Y[1][0] = 87;
	mainMenu_customPreset_L[1][0] = 33;
	mainMenu_customPreset_R[1][0] = 34;
#ifdef __SWITCH__
	mainMenu_customPreset_L2[1][0] = 33;
	mainMenu_customPreset_R2[1][0] = 34;
	mainMenu_customPreset_L3[1][0] = 0;
	mainMenu_customPreset_R3[1][0] = 0;
#endif

	mainMenu_customPreset_up[1][1] = 0;
	mainMenu_customPreset_down[1][1] = 2;
	mainMenu_customPreset_left[1][1] = 33;
	mainMenu_customPreset_right[1][1] = 30;
	mainMenu_customPreset_stickup[1][1] = 0;
	mainMenu_customPreset_stickdown[1][1] = 2;
	mainMenu_customPreset_stickleft[1][1] = 33;
	mainMenu_customPreset_stickright[1][1] = 30;
	mainMenu_customPreset_X[1][1] = 23;
	mainMenu_customPreset_B[1][1] = 34;
	mainMenu_customPreset_A[1][1] = 26;
	mainMenu_customPreset_Y[1][1] = 88;
	mainMenu_customPreset_L[1][1] = 33;
	mainMenu_customPreset_R[1][1] = 34;
#ifdef __SWITCH__
	mainMenu_customPreset_L2[1][1] = 33;
	mainMenu_customPreset_R2[1][1] = 34;
	mainMenu_customPreset_L3[1][1] = 0;
	mainMenu_customPreset_R3[1][1] = 0;
#endif

	mainMenu_customPreset_up[1][2] = 0;
	mainMenu_customPreset_down[1][2] = 2;
	mainMenu_customPreset_left[1][2] = 33;
	mainMenu_customPreset_right[1][2] = 30;
	mainMenu_customPreset_stickup[1][2] = 0;
	mainMenu_customPreset_stickdown[1][2] = 2;
	mainMenu_customPreset_stickleft[1][2] = 33;
	mainMenu_customPreset_stickright[1][2] = 30;
	mainMenu_customPreset_X[1][2] = 23;
	mainMenu_customPreset_B[1][2] = 34;
	mainMenu_customPreset_A[1][2] = 26;
	mainMenu_customPreset_Y[1][2] = 89;
	mainMenu_customPreset_L[1][2] = 33;
	mainMenu_customPreset_R[1][2] = 34;
#ifdef __SWITCH__
	mainMenu_customPreset_L2[1][2] = 33;
	mainMenu_customPreset_R2[1][2] = 34;
	mainMenu_customPreset_L3[1][2] = 0;
	mainMenu_customPreset_R3[1][2] = 0;
#endif

	mainMenu_customPreset_up[1][3] = 0;
	mainMenu_customPreset_down[1][3] = 2;
	mainMenu_customPreset_left[1][3] = 33;
	mainMenu_customPreset_right[1][3] = 30;
	mainMenu_customPreset_stickup[1][3] = 0;
	mainMenu_customPreset_stickdown[1][3] = 2;
	mainMenu_customPreset_stickleft[1][3] = 33;
	mainMenu_customPreset_stickright[1][3] = 30;
	mainMenu_customPreset_X[1][3] = 23;
	mainMenu_customPreset_B[1][3] = 34;
	mainMenu_customPreset_A[1][3] = 26;
	mainMenu_customPreset_Y[1][3] = 90;
	mainMenu_customPreset_L[1][3] = 33;
	mainMenu_customPreset_R[1][3] = 34;
#ifdef __SWITCH__
	mainMenu_customPreset_L2[1][3] = 33;
	mainMenu_customPreset_R2[1][3] = 34;
	mainMenu_customPreset_L3[1][3] = 0;
	mainMenu_customPreset_R3[1][3] = 0;
#endif
	remap_custom_controls();
#endif
    SetPresetMode(2);
    moveX = 0;
    moveY = 16;
    mainMenu_cutLeft = 0;
    mainMenu_cutRight = 0;
    mainMenu_footerSize = 0;
    mainMenu_screenOffsetY = 0;
    mainMenu_screenOffsetX = 0;
    mainMenu_autoCrop = 0;
    mainMenu_displayAuto = 1;
    mainMenu_ntsc = DEFAULT_NTSC;
    mainMenu_frameskip = 0;
    mainMenu_vkbdLanguage = 0;
    mainMenu_vkbdStyle = 0;
    mainMenu_vkbdTransparency = 1;
    mainMenu_vkbdPosition = 0;
    mainMenu_autofire = 0;
    mainMenu_autofireMode = 0;

#if defined(__PSP2__) || defined(__SWITCH__)
#ifdef __SWITCH__
    mainMenu_shader = 1;
#else
    mainMenu_shader = 5;
#endif
    mainMenu_leftStickMouse = 0;
    mainMenu_touchControls = 1;
    mainMenu_deadZone = 1000;
    mainMenu_autoEjectFloppy = 1;
    mainMenu_midiSynth = 0;
    mainMenu_pinballMode = 0;
    mainMenu_whdload_game[0] = '\0';
#endif
#ifdef __SWITCH__
    mainMenu_swapAB = DEFAULT_SWAPAB;
    mainMenu_singleJoycons = DEFAULT_SINGLEJOYCONS;
    mainMenu_numPlayers = 1;
#endif
    skipintro = DEFAULT_SKIPINTRO;
    mainMenu_autosave = DEFAULT_AUTOSAVE;
    mainMenu_libraryAutoScan = 1;
    mainMenu_button1 = GP2X_BUTTON_X;
    mainMenu_button2 = GP2X_BUTTON_A;
    mainMenu_autofireButton1 = GP2X_BUTTON_B;
    mainMenu_jump = -1;

    gp2xClockSpeed = -1;
    mainMenu_scanlines = 0;
    mainMenu_enableScreenshots = DEFAULT_ENABLESCREENSHOTS;
    mainMenu_enableScripts = DEFAULT_ENABLESCRIPTS;
    mainMenu_useSavesFolder = DEFAULT_USESAVESFOLDER;
}


void UpdateCPUModelSettings()
{
    switch (mainMenu_CPU_model) {
    case 1:
        changed_prefs.cpu_level = M68020;
        break;
    default:
        changed_prefs.cpu_level = M68000;
        break;
    }
}


void UpdateMemorySettings()
{
    prefs_chipmem_size = 0x000080000 << mainMenu_chipMemory;

    if ((mainMenu_chipMemory > 2) && (mainMenu_fastMemory > 0)) {
        mainMenu_fastMemory = 0;
        changed_prefs.fastmem_size = 0;
    }

    switch (mainMenu_slowMemory) {
    case 1:
    case 2:
        prefs_bogomem_size = 0x00080000 << (mainMenu_slowMemory - 1);
        break;
    case 3:
        prefs_bogomem_size = 0x00180000;
        break;
    case 4:
        prefs_bogomem_size = 0x001C0000;
        break;
    default:
        prefs_bogomem_size = 0;
        break;
    }

    if (mainMenu_rtgMemory > 0) {
        if (mainMenu_fastMemory > 2) {
            mainMenu_fastMemory = 2;
        }
    }

    switch (mainMenu_fastMemory) {
    case 0:
        changed_prefs.fastmem_size = 0;
        break;
    default:
        changed_prefs.fastmem_size = 0x00080000 << mainMenu_fastMemory;
    }

    switch (mainMenu_rtgMemory) {
    case 1:
        changed_prefs.gfxmem_size = 0x200000;
        break;
    case 2:
        changed_prefs.gfxmem_size = 0x400000;
        break;
    default:
        changed_prefs.gfxmem_size = 0;
        break;
    }
}


static int has_hdf_files(void)
{
    return uae4all_hard_file0[0] || uae4all_hard_file1[0] ||
           uae4all_hard_file2[0] || uae4all_hard_file3[0];
}

void ApplyA500Profile(void)
{
    cdrom_close_image();
    cdrom_set_cd32_mode(0);
    kickstart = 1;
    extfile[0] = '\0';
    mainMenu_CPU_model = 0;
    mainMenu_chipset = 0;
    mainMenu_chipMemory = 0;
    mainMenu_slowMemory = 1;
    mainMenu_fastMemory = 0;
    mainMenu_rtgMemory = 0;
    mainMenu_bootHD = 0;
    mainMenu_autoCrop = 0;
    if (mainMenu_drives < 1)
        mainMenu_drives = 1;
    nr_drives = mainMenu_drives;
    UpdateCPUModelSettings();
    UpdateMemorySettings();
    UpdateChipsetSettings();
    reset_hdConf();
    bReloadKickstart = 1;
}

void ApplyA1200Profile(void)
{
    cdrom_close_image();
    cdrom_set_cd32_mode(0);
    kickstart = 3;
    extfile[0] = '\0';
    mainMenu_CPU_model = 1;
    mainMenu_chipset = 2 | 0x100;
    mainMenu_chipMemory = 2;
    mainMenu_slowMemory = 0;
    mainMenu_fastMemory = (mainMenu_rtgMemory > 0) ? 2 : 3;
    mainMenu_bootHD = has_hdf_files() ? 2 : 0;
    mainMenu_autoCrop = 0;
    if (mainMenu_drives < 1)
        mainMenu_drives = 1;
    nr_drives = mainMenu_drives;
    UpdateCPUModelSettings();
    UpdateMemorySettings();
    UpdateChipsetSettings();
    reset_hdConf();
    bReloadKickstart = 1;
}

void ApplyCd32Profile(void)
{
    disk_sound_reset();
    cdrom_set_cd32_mode(1);
    kickstart = 6;
    mainMenu_CPU_model = 1;
    mainMenu_chipset = 2 | 0x100;
    mainMenu_chipMemory = 2;
    mainMenu_fastMemory = 0;
    mainMenu_slowMemory = 0;
    mainMenu_rtgMemory = 0;
    mainMenu_bootHD = 0;
    mainMenu_autoCrop = 0;
    mainMenu_drives = 0;
    nr_drives = 0;
    UpdateCPUModelSettings();
    UpdateMemorySettings();
    UpdateChipsetSettings();
    reset_hdConf();
    bReloadKickstart = 1;
}

void ApplyWHDLoadA500Profile(void)
{
    cdrom_close_image();
    cdrom_set_cd32_mode(0);
    kickstart = 3;
    extfile[0] = '\0';
    mainMenu_CPU_model = 0;
    mainMenu_chipset = 0;
    mainMenu_chipMemory = 2;
    mainMenu_slowMemory = 0;
    mainMenu_fastMemory = 3;
    mainMenu_rtgMemory = 0;
    mainMenu_bootHD = 1;
    mainMenu_autoCrop = 0;
    if (mainMenu_drives < 1)
        mainMenu_drives = 1;
    nr_drives = mainMenu_drives;
    UpdateCPUModelSettings();
    UpdateMemorySettings();
    UpdateChipsetSettings();
    reset_hdConf();
    bReloadKickstart = 1;
}

void ApplyWHDLoadPreset(const char *game_name)
{
    mainMenu_rtgMemory = 0;

    ApplyA1200Profile();

    int blit_mode = 0;
    if (mainMenu_whdload_blitter == 1) {
        blit_mode = 0x000;
    } else if (mainMenu_whdload_blitter == 2) {
        blit_mode = 0x100;
    } else if (mainMenu_whdload_blitter == 3) {
        blit_mode = 0x200;
    } else {
#ifdef __SWITCH__
        if (switch_whdload_needs_immediate_blitter(game_name)) {
            blit_mode = 0x100;
        } else if (switch_whdload_needs_improved_blitter(game_name)) {
            blit_mode = 0x200;
        } else {
            blit_mode = 0x000;
        }
#else
        blit_mode = 0x000;
#endif
    }
    mainMenu_chipset = (mainMenu_chipset & 0x00ff) | blit_mode;
    UpdateChipsetSettings();

    if (uae4all_hard_dir[0] != '\0') {
        mainMenu_bootHD = 1;
        reset_hdConf();
    }
}

void ApplyAutomaticGamePreset(int media_type)
{
    if (media_type != 3)
        cdrom_set_cd32_mode(0);
    if (media_type == 3) {
        ApplyCd32Profile();
    } else if (media_type == 2) {
        ApplyWHDLoadPreset(mainMenu_whdload_game[0] ? mainMenu_whdload_game : NULL);
    } else if (media_type == 1) {
        ApplyA1200Profile();
    } else {
        ApplyA500Profile();
    }
}

void UpdateChipsetSettings()
{
    switch (mainMenu_chipset & 0xff) {
    case 1:
        changed_prefs.chipset_mask = CSMASK_ECS_AGNUS | CSMASK_ECS_DENISE;
        break;
    case 2:
        changed_prefs.chipset_mask = CSMASK_ECS_AGNUS | CSMASK_ECS_DENISE | CSMASK_AGA;
        break;
    default:
        changed_prefs.chipset_mask = CSMASK_ECS_AGNUS;
        break;
    }
    switch (mainMenu_chipset & 0xff00) {
    case 0x100:
        changed_prefs.immediate_blits = mainMenu_cycleExact ? false : true;
        blitter_in_partial_mode = 0;
        break;
    case 0x200:
        changed_prefs.immediate_blits = false;
        blitter_in_partial_mode = mainMenu_cycleExact ? 0 : 1;
        break;
    default:
        changed_prefs.immediate_blits = false;
        blitter_in_partial_mode = 0;
        break;
    }
    if (mainMenu_cycleExact) {
        changed_prefs.immediate_blits = false;
        blitter_in_partial_mode = 0;
        mainMenu_spriteCollisions = 1;
    }
}


void SetPresetMode(int mode)
{
    presetModeId = mode;

    switch(mode) {
    case 0:
        mainMenu_displayedLines = 200;
        screenWidth = 768;
        strcpy(presetMode, "320x200 upscaled");
        break;

    case 1:
        mainMenu_displayedLines = 216;
        screenWidth = 716;
        strcpy(presetMode, "320x216 upscaled");
        break;

    case 2:
        mainMenu_displayedLines = 240;
        screenWidth = 640;
        strcpy(presetMode, "320x240 upscaled");
        break;

    case 3:
        mainMenu_displayedLines = 256;
        screenWidth = 600;
        strcpy(presetMode, "320x256 upscaled");
        break;

    case 4:
        mainMenu_displayedLines = 262;
        screenWidth = 588;
        strcpy(presetMode, "320x262 upscaled");
        break;

    case 5:
        mainMenu_displayedLines = 270;
        screenWidth = 570;
        strcpy(presetMode, "320x270 upscaled");
        break;

    case 6:
        mainMenu_displayedLines = 200;
        screenWidth = 640;
        strcpy(presetMode, "320x200 NTSC");
        break;

    case 7:
        mainMenu_displayedLines = 200;
        screenWidth = 800;
        strcpy(presetMode, "320x200 fullscreen");
        break;

    case 8:
        mainMenu_displayedLines = 256;
        screenWidth = 600;
        strcpy(presetMode, "320x256 5:4");
        break;

    case 9:
        mainMenu_displayedLines = 240;
        screenWidth = 640;
        strcpy(presetMode, "320x240 16:10");
        break;

    case 10:
        mainMenu_displayedLines = 200;
        screenWidth = 768;
        strcpy(presetMode, "640x200 upscaled");
        break;

    case 11:
        mainMenu_displayedLines = 216;
        screenWidth = 716;
        strcpy(presetMode, "640x216 upscaled");
        break;

    case 12:
        mainMenu_displayedLines = 240;
        screenWidth = 640;
        strcpy(presetMode, "640x240 upscaled");
        break;

    case 13:
        mainMenu_displayedLines = 256;
        screenWidth = 600;
        strcpy(presetMode, "640x256 upscaled");
        break;

    case 14:
        mainMenu_displayedLines = 262;
        screenWidth = 588;
        strcpy(presetMode, "640x262 upscaled");
        break;

    case 15:
        mainMenu_displayedLines = 270;
        screenWidth = 570;
        strcpy(presetMode, "640x270 upscaled");
        break;

    case 16:
        mainMenu_displayedLines = 200;
        screenWidth = 640;
        strcpy(presetMode, "640x200 NTSC");
        break;

    case 17:
        mainMenu_displayedLines = 200;
        screenWidth = 800;
        strcpy(presetMode, "640x200 fullscreen");
        break;

    case 18:
        mainMenu_displayedLines = 256;
        screenWidth = 600;
        strcpy(presetMode, "640x256 5:4");
        break;

    case 19:
        mainMenu_displayedLines = 240;
        screenWidth = 640;
        strcpy(presetMode, "640x240 16:10");
        break;

    case 20:
        mainMenu_displayedLines = 200;
        screenWidth = 800;
        strcpy(presetMode, "352x200 upscaled");
        break;

    case 21:
        mainMenu_displayedLines = 216;
        screenWidth = 784;
        strcpy(presetMode, "352x216 upscaled");
        break;

    case 22:
        mainMenu_displayedLines = 240;
        screenWidth = 704;
        strcpy(presetMode, "352x240 upscaled");
        break;

    case 23:
        mainMenu_displayedLines = 256;
        screenWidth = 660;
        strcpy(presetMode, "352x256 upscaled");
        break;

    case 24:
        mainMenu_displayedLines = 262;
        screenWidth = 640;
        strcpy(presetMode, "352x262 upscaled");
        break;

    case 25:
        mainMenu_displayedLines = 270;
        screenWidth = 624;
        strcpy(presetMode, "352x270 upscaled");
        break;

    case 26:
        mainMenu_displayedLines = 200;
        screenWidth = 704;
        strcpy(presetMode, "352x200 NTSC");
        break;

    case 27:
        mainMenu_displayedLines = 200;
        screenWidth = 800;
        strcpy(presetMode, "352x200 fullscreen");
        break;

    case 28:
        mainMenu_displayedLines = 256;
        screenWidth = 660;
        strcpy(presetMode, "352x256 5:4");
        break;

    case 29:
        mainMenu_displayedLines = 240;
        screenWidth = 704;
        strcpy(presetMode, "352x240 16:10");
        break;

    case 30:
        mainMenu_displayedLines = 200;
        screenWidth = 800;
        strcpy(presetMode, "704x200 upscaled");
        break;

    case 31:
        mainMenu_displayedLines = 216;
        screenWidth = 784;
        strcpy(presetMode, "704x216 upscaled");
        break;

    case 32:
        mainMenu_displayedLines = 240;
        screenWidth = 704;
        strcpy(presetMode, "704x240 upscaled");
        break;

    case 33:
        mainMenu_displayedLines = 256;
        screenWidth = 660;
        strcpy(presetMode, "704x256 upscaled");
        break;

    case 34:
        mainMenu_displayedLines = 262;
        screenWidth = 640;
        strcpy(presetMode, "704x262 upscaled");
        break;

    case 35:
        mainMenu_displayedLines = 270;
        screenWidth = 624;
        strcpy(presetMode, "704x270 upscaled");
        break;

    case 36:
        mainMenu_displayedLines = 200;
        screenWidth = 704;
        strcpy(presetMode, "704x200 NTSC");
        break;

    case 37:
        mainMenu_displayedLines = 200;
        screenWidth = 800;
        strcpy(presetMode, "704x200 fullscreen");
        break;

    case 38:
        mainMenu_displayedLines = 256;
        screenWidth = 660;
        strcpy(presetMode, "704x256 5:4");
        break;

    case 39:
        mainMenu_displayedLines = 240;
        screenWidth = 704;
        strcpy(presetMode, "704x240 16:10");
        break;

    case 40:
        mainMenu_displayedLines = 200;
        screenWidth = 800;
        strcpy(presetMode, "384x200 upscaled");
        break;

    case 41:
        mainMenu_displayedLines = 216;
        screenWidth = 800;
        strcpy(presetMode, "384x216 upscaled");
        break;

    case 42:
        mainMenu_displayedLines = 240;
        screenWidth = 768;
        strcpy(presetMode, "384x240 upscaled");
        break;

    case 43:
        mainMenu_displayedLines = 256;
        screenWidth = 720;
        strcpy(presetMode, "384x256 upscaled");
        break;

    case 44:
        mainMenu_displayedLines = 262;
        screenWidth = 704;
        strcpy(presetMode, "384x262 upscaled");
        break;

    case 45:
        mainMenu_displayedLines = 270;
        screenWidth = 684;
        strcpy(presetMode, "384x270 upscaled");
        break;

    case 46:
        mainMenu_displayedLines = 200;
        screenWidth = 800;
        strcpy(presetMode, "384x200 NTSC");
        break;

    case 47:
        mainMenu_displayedLines = 200;
        screenWidth = 800;
        strcpy(presetMode, "384x200 fullscreen");
        break;

    case 48:
        mainMenu_displayedLines = 256;
        screenWidth = 720;
        strcpy(presetMode, "384x256 5:4");
        break;

    case 49:
        mainMenu_displayedLines = 240;
        screenWidth = 768;
        strcpy(presetMode, "384x240 16:10");
        break;

    case 50:
        mainMenu_displayedLines = 200;
        screenWidth = 800;
        strcpy(presetMode, "768x200 upscaled");
        break;

    case 51:
        mainMenu_displayedLines = 216;
        screenWidth = 800;
        strcpy(presetMode, "768x216 upscaled");
        break;

    case 52:
        mainMenu_displayedLines = 240;
        screenWidth = 768;
        strcpy(presetMode, "768x240 upscaled");
        break;

    case 53:
        mainMenu_displayedLines = 256;
        screenWidth = 720;
        strcpy(presetMode, "768x256 upscaled");
        break;

    case 54:
        mainMenu_displayedLines = 262;
        screenWidth = 704;
        strcpy(presetMode, "768x262 upscaled");
        break;

    case 55:
        mainMenu_displayedLines = 270;
        screenWidth = 684;
        strcpy(presetMode, "768x270 upscaled");
        break;

    case 56:
        mainMenu_displayedLines = 200;
        screenWidth = 800;
        strcpy(presetMode, "768x200 NTSC");
        break;

    case 57:
        mainMenu_displayedLines = 200;
        screenWidth = 800;
        strcpy(presetMode, "768x200 fullscreen");
        break;

    case 58:
        mainMenu_displayedLines = 256;
        screenWidth = 720;
        strcpy(presetMode, "768x256 5:4");
        break;

    case 59:
        mainMenu_displayedLines = 240;
        screenWidth = 768;
        strcpy(presetMode, "768x240 16:10");
        break;

    default:
        mainMenu_displayedLines = 240;
        screenWidth = 640;
        strcpy(presetMode, "320x240 upscaled");
        presetModeId = 2;
        break;
    }

    switch(presetModeId / 10) {
    case 0:
        mainMenu_displayHires = 0;
        visibleAreaWidth = 320;
        break;

    case 1:
        mainMenu_displayHires = 1;
        visibleAreaWidth = 640;
        break;

    case 2:
        mainMenu_displayHires = 0;
        visibleAreaWidth = 352;
        break;

    case 3:
        mainMenu_displayHires = 1;
        visibleAreaWidth = 704;
        break;

    case 4:
        mainMenu_displayHires = 0;
        visibleAreaWidth = 384;
        break;

    case 5:
        mainMenu_displayHires = 1;
        visibleAreaWidth = 768;
        break;
    }
}


void set_joyConf()
{
    if(mainMenu_joyConf==0) {
        mainMenu_button1=GP2X_BUTTON_X;
        mainMenu_button2=GP2X_BUTTON_A;
        mainMenu_jump=-1;
        mainMenu_autofireButton1=GP2X_BUTTON_B;
    } else if(mainMenu_joyConf==1) {
        mainMenu_button1=GP2X_BUTTON_B;
        mainMenu_button2=GP2X_BUTTON_A;
        mainMenu_jump=-1;
        mainMenu_autofireButton1=GP2X_BUTTON_X;
    } else if(mainMenu_joyConf==2) {
        mainMenu_button1=GP2X_BUTTON_Y;
        mainMenu_button2=GP2X_BUTTON_A;
        mainMenu_jump=GP2X_BUTTON_X;
        mainMenu_autofireButton1=GP2X_BUTTON_B;
    } else if(mainMenu_joyConf==3) {
        mainMenu_button1=GP2X_BUTTON_B;
        mainMenu_button2=GP2X_BUTTON_A;
        mainMenu_jump=GP2X_BUTTON_X;
        mainMenu_autofireButton1=GP2X_BUTTON_Y;
    }
}

void kill_hd_configs()
{
	if (currprefs.mountinfo) {
		while (nr_units(currprefs.mountinfo) > 0) {
			kill_filesys_unit(currprefs.mountinfo, 0);
		}
	}
	mainMenu_filesysUnits = 0;
}

void reset_hdConf()
{
	 kill_hd_configs();

    switch (mainMenu_bootHD) {
    case 0:
        break;
    case 1:
        if (uae4all_hard_dir[0] != '\0') {
            parse_filesys_spec(0, uae4all_hard_dir);
            mainMenu_filesysUnits++;
        }
        if (uae4all_hard_file0[0] != '\0') {
            parse_hardfile_spec(uae4all_hard_file_ro[0], uae4all_hard_file0);
            mainMenu_filesysUnits++;
        }
        if (uae4all_hard_file1[0] != '\0') {
            parse_hardfile_spec(uae4all_hard_file_ro[1], uae4all_hard_file1);
            mainMenu_filesysUnits++;
        }
        if (uae4all_hard_file2[0] != '\0') {
            parse_hardfile_spec(uae4all_hard_file_ro[2], uae4all_hard_file2);
            mainMenu_filesysUnits++;
        }
        if (uae4all_hard_file3[0] != '\0') {
            parse_hardfile_spec(uae4all_hard_file_ro[3], uae4all_hard_file3);
            mainMenu_filesysUnits++;
        }
        break;
    case 2:
        if (uae4all_hard_file0[0] != '\0') {
            parse_hardfile_spec(uae4all_hard_file_ro[0], uae4all_hard_file0);
            mainMenu_filesysUnits++;
        }
        if (uae4all_hard_file1[0] != '\0') {
            parse_hardfile_spec(uae4all_hard_file_ro[1], uae4all_hard_file1);
            mainMenu_filesysUnits++;
        }
        if (uae4all_hard_file2[0] != '\0') {
            parse_hardfile_spec(uae4all_hard_file_ro[2], uae4all_hard_file2);
            mainMenu_filesysUnits++;
        }
        if (uae4all_hard_file3[0] != '\0') {
            parse_hardfile_spec(uae4all_hard_file_ro[3], uae4all_hard_file3);
            mainMenu_filesysUnits++;
        }
        if (uae4all_hard_dir[0] != '\0') {
            parse_filesys_spec(0, uae4all_hard_dir);
            mainMenu_filesysUnits++;
        }
        break;
    }
}


static void replace(char * str,char replace, char toreplace)
{
    while(*str) {
        if (*str==toreplace) *str=replace;
        str++;
    }
}


static const char *get_config_base_dir(void)
{
    if (launchDir[0] != '\0')
        return launchDir;
#ifdef __SWITCH__
    return ".";
#else
    return "ux0:/data/uae4all";
#endif
}

int create_configfilename(char *dest, char *basename, int fromDir)
{
    if (!dest || !basename || basename[0] == '\0') return 0;

    const char *slash = strrchr(basename, '/');
    const char *bslash = strrchr(basename, '\\');
    const char *p = basename;
    if (slash && (!bslash || slash > bslash))
        p = slash + 1;
    else if (bslash)
        p = bslash + 1;
    if (p == basename) {
        const char *colon = strrchr(p, ':');
        if (colon)
            p = colon + 1;
    }

    char filename[256];
    strncpy(filename, p, sizeof(filename) - 1);
    filename[sizeof(filename) - 1] = '\0';

    if (fromDir == 0) {
        char *pch = strrchr(filename, '.');
        if (pch) *pch = '\0';
    }

    snprintf(dest, 300, "%s/conf/%s.conf", get_config_base_dir(), filename);
    return 1;
}

static int file_exists_rb(const char *p)
{
    if (!p || p[0] == '\0') return 0;
    FILE *f = fopen(p, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

static void resolve_config_read_path(char *path, size_t path_size)
{
    if (!path || path[0] == '\0' || file_exists_rb(path))
        return;
#ifdef __SWITCH__
    const char *conf_part = strstr(path, "/conf/");
    if (!conf_part)
        conf_part = strstr(path, "\\conf\\");
    if (conf_part) {
        const char *fname = conf_part + 6;
        if (fname[0] != '\0') {
            char alt[320];
            snprintf(alt, sizeof(alt), "%s/data/conf/%s", get_config_base_dir(), fname);
            if (file_exists_rb(alt)) {
                snprintf(path, path_size, "%s", alt);
                return;
            }
            snprintf(alt, sizeof(alt), "./data/conf/%s", fname);
            if (file_exists_rb(alt)) {
                snprintf(path, path_size, "%s", alt);
                return;
            }
        }
    }
#endif
}

static int resolve_media_config_path(int general, char *path, size_t path_size, int for_save)
{
    const char *base_dir = get_config_base_dir();
    if (!path || path_size == 0) return 0;
    path[0] = '\0';

    if (general == 0) {
        if (uae4all_image_file0[0])
            return create_configfilename(path, uae4all_image_file0, 0);
        if (mainMenu_bootHD == 2 && uae4all_hard_file0[0])
            return create_configfilename(path, uae4all_hard_file0, 0);
        if (mainMenu_bootHD == 1 && mainMenu_whdload_game[0])
            return create_configfilename(path, mainMenu_whdload_game, 1);
        if (mainMenu_bootHD == 1 && uae4all_hard_dir[0])
            return create_configfilename(path, uae4all_hard_dir, 1);
#if defined(__PSP2__) || defined(__SWITCH__)
        if (current_cd_image[0])
            return create_configfilename(path, current_cd_image, 0);
#endif
        snprintf(path, path_size, "%s/conf/default.conf", base_dir);
        return 1;
    }
    if (general == 1) {
        if (!for_save && config_load_filename[0] != '\0')
            snprintf(path, path_size, "%s", config_load_filename);
        else
            snprintf(path, path_size, "%s/conf/uaeconfig.conf", base_dir);
        return 1;
    }
    if (general == 2) {
        if (mainMenu_bootHD == 1 && mainMenu_whdload_game[0] != '\0')
            return create_configfilename(path, mainMenu_whdload_game, 1);
        if (mainMenu_bootHD == 1 && uae4all_hard_dir[0] != '\0')
            return create_configfilename(path, uae4all_hard_dir, 1);
        if (uae4all_hard_file0[0] != '\0')
            return create_configfilename(path, uae4all_hard_file0, 0);
        if (uae4all_hard_dir[0] != '\0')
            return create_configfilename(path, uae4all_hard_dir, 1);
        if (!for_save) return 0;
        snprintf(path, path_size, "%s/conf/uaeconfig.conf", base_dir);
        return 1;
    }
    if (general == 3) {
        snprintf(path, path_size, config_filename, base_dir);
        return 1;
    }
    if (general == 4 && !for_save) {
        if (mainMenu_whdload_game[0] != '\0')
            return create_configfilename(path, mainMenu_whdload_game, 1);
        if (uae4all_hard_dir[0] != '\0')
            return create_configfilename(path, uae4all_hard_dir, 1);
        return 0;
    }
    if (general == 5) {
        if (config_load_filename[0] == '\0') return 0;
        snprintf(path, path_size, "%s", config_load_filename);
        return 1;
    }
    if (general == 6) {
#if defined(__PSP2__) || defined(__SWITCH__)
        if (current_cd_image[0] != '\0')
            return create_configfilename(path, current_cd_image, 0);
#endif
        return 0;
    }
    return 0;
}

int has_media_config(int media_type)
{
    char path[300];
    path[0] = '\0';
    if (media_type == 0) {
        if (!uae4all_image_file0[0] || !create_configfilename(path, uae4all_image_file0, 0))
            return 0;
    } else if (media_type == 1) {
        if (!uae4all_hard_file0[0] || !create_configfilename(path, uae4all_hard_file0, 0))
            return 0;
    } else if (media_type == 2) {
        if (mainMenu_whdload_game[0]) {
            if (!create_configfilename(path, mainMenu_whdload_game, 1))
                return 0;
        } else if (uae4all_hard_dir[0]) {
            if (!create_configfilename(path, uae4all_hard_dir, 1))
                return 0;
        } else {
            return 0;
        }
    } else if (media_type == 3) {
#if defined(__PSP2__) || defined(__SWITCH__)
        if (!current_cd_image[0] || !create_configfilename(path, current_cd_image, 0))
            return 0;
#else
        return 0;
#endif
    } else {
        return 0;
    }
    resolve_config_read_path(path, sizeof(path));
    return file_exists_rb(path);
}

static void copy_escaped_path(char *dst, size_t dst_size, const char *src, char old_c, char new_c)
{
    if (!dst || dst_size == 0) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    strncpy(dst, src, dst_size - 1);
    dst[dst_size - 1] = '\0';
    replace(dst, new_c, old_c);
}

#if defined(__PSP2__) || defined(__SWITCH__)
static int parse_custom_preset_kv(const char *key, int val, int legacy_set)
{
    static const struct {
        const char *name;
        int (*arr)[MAX_NUM_CONTROLLERS];
    } btn_map[] = {
        { "up", mainMenu_customPreset_up },
        { "down", mainMenu_customPreset_down },
        { "left", mainMenu_customPreset_left },
        { "right", mainMenu_customPreset_right },
        { "stickup", mainMenu_customPreset_stickup },
        { "stickdown", mainMenu_customPreset_stickdown },
        { "stickleft", mainMenu_customPreset_stickleft },
        { "stickright", mainMenu_customPreset_stickright },
        { "A", mainMenu_customPreset_A },
        { "B", mainMenu_customPreset_B },
        { "X", mainMenu_customPreset_X },
        { "Y", mainMenu_customPreset_Y },
        { "L", mainMenu_customPreset_L },
        { "R", mainMenu_customPreset_R }
#ifdef __SWITCH__
        ,{ "L2", mainMenu_customPreset_L2 },
        { "R2", mainMenu_customPreset_R2 },
        { "L3", mainMenu_customPreset_L3 },
        { "R3", mainMenu_customPreset_R3 }
#endif
    };

    int set_num = 0;
    const char *rest = NULL;
    if (strncmp(key, "custom", 6) == 0 && key[6] >= '1' && key[6] <= '9') {
        char *endp = NULL;
        set_num = (int)strtol(key + 6, &endp, 10);
        if (!endp || *endp != '_') return 0;
        rest = endp + 1;
    } else if (key[0] == '_' && legacy_set >= 1 && legacy_set <= MAX_NUM_CUSTOM_PRESETS) {
        set_num = legacy_set;
        rest = key + 1;
    } else {
        return 0;
    }

    int set_idx = set_num - 1;
    if (set_idx < 0 || set_idx >= MAX_NUM_CUSTOM_PRESETS)
        return 0;

    const char *ply = strstr(rest, "_Ply");
    if (!ply) return 0;
    int ply_idx = atoi(ply + 4);
    if (ply_idx < 0 || ply_idx >= MAX_NUM_CONTROLLERS)
        return 0;

    size_t btn_len = (size_t)(ply - rest);
    for (size_t k = 0; k < sizeof(btn_map) / sizeof(btn_map[0]); k++) {
        if (strlen(btn_map[k].name) == btn_len && strncmp(rest, btn_map[k].name, btn_len) == 0) {
            btn_map[k].arr[set_idx][ply_idx] = val;
            return 1;
        }
    }
    return 0;
}
#endif

const char *config_save_as_name = NULL;

int saveconfig(int general)
{
    char path[300];
    char conf_dir[300];
    const char *base_dir = get_config_base_dir();
    snprintf(conf_dir, sizeof(conf_dir), "%s/conf", base_dir);
    mkdir(base_dir, 0777);
    mkdir(conf_dir, 0777);
#ifdef __SWITCH__
    mkdir("./tmp", 0777);
#endif

    if (general == 4) {
#if defined(__SWITCH__) || defined(__PSP2__)
        char buf[100] = "";
#ifdef __SWITCH__
        if (config_save_as_name && config_save_as_name[0] != '\0') {
            strncpy(buf, config_save_as_name, sizeof(buf) - 1);
            buf[sizeof(buf) - 1] = '\0';
        } else {
            kbdswitch_get("Enter config name:", "", 100, 0, buf);
        }
#else
        if (config_save_as_name && config_save_as_name[0] != '\0') {
            strncpy(buf, config_save_as_name, sizeof(buf) - 1);
            buf[sizeof(buf) - 1] = '\0';
        } else {
            char *ime_name = kbdvita_get("Enter config name:", "", 100, 0);
            if (!ime_name || ime_name[0] == '\0')
                return 0;
            strncpy(buf, ime_name, sizeof(buf) - 1);
            buf[sizeof(buf) - 1] = '\0';
        }
#endif
        if (buf[0] == 0)
            return 0;
        snprintf(path, sizeof(path), "%s/conf/%s.conf", base_dir, buf);
#else
        return 0;
#endif
    } else if (!resolve_media_config_path(general, path, sizeof(path), 1)) {
        return 0;
    }

    FILE *f=fopen(path,"w");
    if (!f) return 0;
    char buffer[255];

    snprintf((char*)buffer, 255, "kickstart=%d\n",kickstart);
    fputs(buffer,f);
#if defined(PANDORA) || defined(ANDROIDSDL)
    snprintf((char*)buffer, 255, "scaling=%d\n",0);
#else
    snprintf((char*)buffer, 255, "scaling=%d\n",mainMenu_enableHWscaling);
#endif
    fputs(buffer,f);
#if defined(__PSP2__) || defined(__SWITCH__)
    snprintf((char*)buffer, 255, "shader=%d\n",mainMenu_shader);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "leftstickmouse=%d\n",mainMenu_leftStickMouse);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "touchcontrols=%d\n",mainMenu_touchControls);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "deadzone=%d\n",mainMenu_deadZone);
    fputs(buffer,f);
#endif
    snprintf((char*)buffer, 255, "showstatus=%d\n",mainMenu_showStatus);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "background=%d\n",mainMenu_background);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "font=%d\n",mainMenu_font);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "mousemultiplier=%d\n",mainMenu_mouseMultiplier);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "mouseemulation=%d\n",mainMenu_mouseEmulation);
    fputs(buffer,f);
#if defined(PANDORA) || defined(ANDROIDSDL)
    snprintf((char*)buffer, 255, "systemclock=%d\n",5);
#else
    snprintf((char*)buffer, 255, "systemclock=%d\n",mainMenu_throttle);
#endif
    fputs(buffer,f);
#if defined(PANDORA) || defined(ANDROIDSDL)
    snprintf((char*)buffer, 255, "syncthreshold=%d\n",2);
#else
    snprintf((char*)buffer, 255, "syncthreshold=%d\n",timeslice_mode);
#endif
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "frameskip=%d\n",mainMenu_frameskip);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "vkbdlanguage=%d\n",mainMenu_vkbdLanguage);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "vkbdstyle=%d\n",mainMenu_vkbdStyle);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "vkbdtransparency=%d\n",mainMenu_vkbdTransparency);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "vkbdposition=%d\n",mainMenu_vkbdPosition);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "sound=%d\n",mainMenu_sound + mainMenu_soundStereo * 10);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "soundstereosep=%d\n",mainMenu_soundStereoSep);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "soundrate=%d\n",sound_rate);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "autosave=%d\n",mainMenu_autosave);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "libraryautoscan=%d\n",mainMenu_libraryAutoScan);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "gp2xclock=%d\n",gp2xClockSpeed);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "joyconf=%d\n",mainMenu_joyConf + (mainMenu_joyPort << 4));
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "autofireRate=%d\n",mainMenu_autofireRate);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "autofire=%d\n",mainMenu_autofire);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "autofireMode=%d\n",mainMenu_autofireMode);
    fputs(buffer,f);
#if defined(__PSP2__) || defined(__SWITCH__)
    snprintf((char*)buffer, 255, "whdload_game=%s\n",mainMenu_whdload_game);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "whdload_args=%s\n",mainMenu_whdload_args);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "whdload_mode=%d\n",mainMenu_whdload_mode);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "whdload_blitter=%d\n",mainMenu_whdload_blitter);
    fputs(buffer,f);
    for (int i = 0; i < 4; i++) {
        snprintf((char*)buffer, 255, "floppyWriteProtect%d=%d\n", i, mainMenu_floppyWriteProtect[i]);
        fputs(buffer, f);
    }
    snprintf((char*)buffer, 255, "cycleExact=%d\n", mainMenu_cycleExact);
    fputs(buffer, f);
#endif
    snprintf((char*)buffer, 255, "customAutofireButton=%d\n",mainMenu_customAutofireButton);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "stylusOffset=%d\n",mainMenu_stylusOffset);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "tapDelay=%d\n",mainMenu_tapDelay);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "scanlines=%d\n",mainMenu_scanlines);
    fputs(buffer,f);
#if defined(PANDORA) || defined(ANDROIDSDL)
    snprintf((char*)buffer, 255, "ham=%d\n",1);
#else
    snprintf((char*)buffer, 255, "ham=%d\n",mainMenu_ham);
#endif
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "enableScreenshots=%d\n",mainMenu_enableScreenshots);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "floppyspeed=%d\n",mainMenu_floppyspeed);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "drives=%d\n",nr_drives);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "videomode=%d\n",mainMenu_ntsc);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "mainMenu_cpuSpeed=%d\n",mainMenu_cpuSpeed);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "presetModeId=%d\n",presetModeId);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "moveX=%d\n",moveX);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "moveY=%d\n",moveY-16);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "displayedLines=%d\n",mainMenu_displayedLines);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "screenWidth=%d\n",screenWidth);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "cutLeft=%d\n",mainMenu_cutLeft);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "cutRight=%d\n",mainMenu_cutRight);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "customControls=%d\n",mainMenu_customControls);
    fputs(buffer,f);
#if !defined(__PSP2__) && !defined(__SWITCH__)
    snprintf((char*)buffer, 255, "custom_dpad=%d\n",mainMenu_custom_dpad[0]);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "custom_up=%d\n",mainMenu_custom_up[0]);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "custom_down=%d\n",mainMenu_custom_down[0]);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "custom_left=%d\n",mainMenu_custom_left[0]);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "custom_right=%d\n",mainMenu_custom_right[0]);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "custom_A=%d\n",mainMenu_custom_A[0]);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "custom_B=%d\n",mainMenu_custom_B[0]);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "custom_X=%d\n",mainMenu_custom_X[0]);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "custom_Y=%d\n",mainMenu_custom_Y[0]);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "custom_L=%d\n",mainMenu_custom_L[0]);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "custom_R=%d\n",mainMenu_custom_R[0]);
    fputs(buffer,f);
#else
	snprintf((char*)buffer, 255, "custom_controlSet=%d\n",mainMenu_custom_controlSet);
	fputs(buffer,f);
	for (int i=0; i<MAX_NUM_CONTROLLERS; i++)
	{
		for (int j=0; j<MAX_NUM_CUSTOM_PRESETS; j++)
		{
			snprintf((char*)buffer, 255, "custom%d_up_Ply%d=%d\n",j+1,i,mainMenu_customPreset_up[j][i]);
			fputs(buffer,f);
			snprintf((char*)buffer, 255, "custom%d_down_Ply%d=%d\n",j+1,i,mainMenu_customPreset_down[j][i]);
			fputs(buffer,f);
			snprintf((char*)buffer, 255, "custom%d_left_Ply%d=%d\n",j+1,i,mainMenu_customPreset_left[j][i]);
			fputs(buffer,f);
			snprintf((char*)buffer, 255, "custom%d_right_Ply%d=%d\n",j+1,i,mainMenu_customPreset_right[j][i]);
			fputs(buffer,f);
			snprintf((char*)buffer, 255, "custom%d_stickup_Ply%d=%d\n",j+1,i,mainMenu_customPreset_stickup[j][i]);
			fputs(buffer,f);
			snprintf((char*)buffer, 255, "custom%d_stickdown_Ply%d=%d\n",j+1,i,mainMenu_customPreset_stickdown[j][i]);
			fputs(buffer,f);
			snprintf((char*)buffer, 255, "custom%d_stickleft_Ply%d=%d\n",j+1,i,mainMenu_customPreset_stickleft[j][i]);
			fputs(buffer,f);
			snprintf((char*)buffer, 255, "custom%d_stickright_Ply%d=%d\n",j+1,i,mainMenu_customPreset_stickright[j][i]);
			fputs(buffer,f);
			snprintf((char*)buffer, 255, "custom%d_A_Ply%d=%d\n",j+1,i,mainMenu_customPreset_A[j][i]);
			fputs(buffer,f);
			snprintf((char*)buffer, 255, "custom%d_B_Ply%d=%d\n",j+1,i,mainMenu_customPreset_B[j][i]);
			fputs(buffer,f);
			snprintf((char*)buffer, 255, "custom%d_X_Ply%d=%d\n",j+1,i,mainMenu_customPreset_X[j][i]);
			fputs(buffer,f);
			snprintf((char*)buffer, 255, "custom%d_Y_Ply%d=%d\n",j+1,i,mainMenu_customPreset_Y[j][i]);
			fputs(buffer,f);
			snprintf((char*)buffer, 255, "custom%d_L_Ply%d=%d\n",j+1,i,mainMenu_customPreset_L[j][i]);
			fputs(buffer,f);
			snprintf((char*)buffer, 255, "custom%d_R_Ply%d=%d\n",j+1,i,mainMenu_customPreset_R[j][i]);
			fputs(buffer,f);
#ifdef __SWITCH__
			snprintf((char*)buffer, 255, "custom%d_L2_Ply%d=%d\n",j+1,i,mainMenu_customPreset_L2[j][i]);
			fputs(buffer,f);
			snprintf((char*)buffer, 255, "custom%d_R2_Ply%d=%d\n",j+1,i,mainMenu_customPreset_R2[j][i]);
			fputs(buffer,f);
			snprintf((char*)buffer, 255, "custom%d_L3_Ply%d=%d\n",j+1,i,mainMenu_customPreset_L3[j][i]);
			fputs(buffer,f);
			snprintf((char*)buffer, 255, "custom%d_R3_Ply%d=%d\n",j+1,i,mainMenu_customPreset_R3[j][i]);
			fputs(buffer,f);
#endif
		}
	}
#endif
    snprintf((char*)buffer, 255, "cpu=%d\n",mainMenu_CPU_model);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "chipset=%d\n",mainMenu_chipset);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "spritecollisions=%d\n",mainMenu_spriteCollisions);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "cpuspeed=%d\n",-mainMenu_CPU_speed);
    fputs(buffer,f);

    char namebuffer[256];
    if (uae4all_image_file0[0]) {
        strcpy(namebuffer,uae4all_image_file0);
        replace (namebuffer,'|',' ');
        snprintf((char*)buffer, 255, "df0=%s\n",namebuffer);
        fputs(buffer,f);
    } else {
        fputs("df0=\n",f);
    }
    if (uae4all_image_file1[0] && nr_drives > 1) {
        strcpy(namebuffer,uae4all_image_file1);
        replace (namebuffer,'|',' ');
        snprintf((char*)buffer, 255, "df1=%s\n",namebuffer);
        fputs(buffer,f);
    } else {
        fputs("df1=\n",f);
    }
    if (uae4all_image_file2[0] && nr_drives > 2) {
        strcpy(namebuffer,uae4all_image_file2);
        replace (namebuffer,'|',' ');
        snprintf((char*)buffer, 255, "df2=%s\n",namebuffer);
        fputs(buffer,f);
    } else {
            fputs("df2=\n",f);
    }
    if (uae4all_image_file3[0] && nr_drives > 3) {
        strcpy(namebuffer,uae4all_image_file3);
        replace (namebuffer,'|',' ');
        snprintf((char*)buffer, 255, "df3=%s\n",namebuffer);
        fputs(buffer,f);
    } else {
            fputs("df3=\n",f);
    }
#if defined(__PSP2__) || defined(__SWITCH__)
    snprintf((char*)buffer, 255, "cdimage=%s\n", current_cd_image[0] ? current_cd_image : "");
    fputs(buffer,f);
#endif
    snprintf((char*)buffer, 255, "script=%d\n",mainMenu_enableScripts);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "screenshot=%d\n",mainMenu_enableScreenshots);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "skipintro=%d\n",skipintro);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "boot_hd=%d\n",mainMenu_bootHD);
    fputs(buffer,f);
    if (uae4all_hard_dir[0] == '\0')
        snprintf((char*)buffer, 255, "hard_disk_dir=%s\n","*");
    else
        snprintf((char*)buffer, 255, "hard_disk_dir=%s\n",uae4all_hard_dir);
    fputs(buffer,f);
    if (uae4all_hard_file0[0] == '\0')
        snprintf((char*)buffer, 255, "hard_disk_file0=%s\n","*");
    else
        snprintf((char*)buffer, 255, "hard_disk_file0=%s\n",uae4all_hard_file0);
    fputs(buffer,f);
    if (uae4all_hard_file1[0] == '\0')
        snprintf((char*)buffer, 255, "hard_disk_file1=%s\n","*");
    else
        snprintf((char*)buffer, 255, "hard_disk_file1=%s\n",uae4all_hard_file1);
    fputs(buffer,f);
    if (uae4all_hard_file2[0] == '\0')
        snprintf((char*)buffer, 255, "hard_disk_file2=%s\n","*");
    else
        snprintf((char*)buffer, 255, "hard_disk_file2=%s\n",uae4all_hard_file2);
    fputs(buffer,f);
    if (uae4all_hard_file3[0] == '\0')
        snprintf((char*)buffer, 255, "hard_disk_file3=%s\n","*");
    else
        snprintf((char*)buffer, 255, "hard_disk_file3=%s\n",uae4all_hard_file3);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "hard_disk_file_ro=%d,%d,%d,%d\n",
             uae4all_hard_file_ro[0], uae4all_hard_file_ro[1],
             uae4all_hard_file_ro[2], uae4all_hard_file_ro[3]);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "chipmemory=%d\n",mainMenu_chipMemory);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "slowmemory=%d\n",mainMenu_slowMemory);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "fastmemory=%d\n",mainMenu_fastMemory);
    fputs(buffer,f);
#ifdef ANDROIDSDL
    snprintf((char*)buffer, 255, "onscreen=%d\n",mainMenu_onScreen);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "onScreen_textinput=%d\n",mainMenu_onScreen_textinput);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "onScreen_dpad=%d\n",mainMenu_onScreen_dpad);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "onScreen_button1=%d\n",mainMenu_onScreen_button1);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "onScreen_button2=%d\n",mainMenu_onScreen_button2);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "onScreen_button3=%d\n",mainMenu_onScreen_button3);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "onScreen_button4=%d\n",mainMenu_onScreen_button4);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "onScreen_button5=%d\n",mainMenu_onScreen_button5);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "onScreen_button6=%d\n",mainMenu_onScreen_button6);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "custom_position=%d\n",mainMenu_custom_position);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "pos_x_textinput=%d\n",mainMenu_pos_x_textinput);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "pos_y_textinput=%d\n",mainMenu_pos_y_textinput);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "pos_x_dpad=%d\n",mainMenu_pos_x_dpad);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "pos_y_dpad=%d\n",mainMenu_pos_y_dpad);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "pos_x_button1=%d\n",mainMenu_pos_x_button1);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "pos_y_button1=%d\n",mainMenu_pos_y_button1);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "pos_x_button2=%d\n",mainMenu_pos_x_button2);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "pos_y_button2=%d\n",mainMenu_pos_y_button2);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "pos_x_button3=%d\n",mainMenu_pos_x_button3);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "pos_y_button3=%d\n",mainMenu_pos_y_button3);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "pos_x_button4=%d\n",mainMenu_pos_x_button4);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "pos_y_button4=%d\n",mainMenu_pos_y_button4);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "pos_x_button5=%d\n",mainMenu_pos_x_button5);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "pos_y_button5=%d\n",mainMenu_pos_y_button5);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "pos_x_button6=%d\n",mainMenu_pos_x_button6);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "pos_y_button6=%d\n",mainMenu_pos_y_button6);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "quick_switch=%d\n",mainMenu_quickSwitch);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "FloatingJoystick=%d\n",mainMenu_FloatingJoystick);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "button_size=%f\n",mainMenu_button_size);
    fputs(buffer,f);
#endif
#if defined(ANDROIDSDL) || defined(AROS)
	snprintf((char*)buffer, 255, "VSync=%d\n",mainMenu_vsync);
 	fputs(buffer,f);
#endif

    strcpy(namebuffer,custom_kickrom);
    replace (namebuffer,'|',' ');
    snprintf((char*)buffer, 255, "custom_kickrom=%s\n",namebuffer);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "useSavesFolder=%d\n",mainMenu_useSavesFolder);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "footerSize=%d\n",mainMenu_footerSize);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "screenOffsetY=%d\n",mainMenu_screenOffsetY);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "screenOffsetX=%d\n",mainMenu_screenOffsetX);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "autoCrop=%d\n",mainMenu_autoCrop);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "displayAuto=%d\n",mainMenu_displayAuto);
    fputs(buffer,f);
#ifdef __SWITCH__
    snprintf((char*)buffer, 255, "swapAB=%d\n",mainMenu_swapAB);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "singleJoycons=%d\n",mainMenu_singleJoycons);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "mouseDevice=%d\n",mainMenu_mouseDevice);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "mouseAcceleration=%d\n",mainMenu_mouseAcceleration);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "mouseSlowFactor=%d\n",mainMenu_mouseSlowFactor);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "mouseSlowButton=%d\n",mainMenu_mouseSlowButton);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "mouseFastFactor=%d\n",mainMenu_mouseFastFactor);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "mouseFastButton=%d\n",mainMenu_mouseFastButton);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "mouseSwapButtons=%d\n",mainMenu_mouseSwapButtons);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "rtgMemory=%d\n", mainMenu_rtgMemory);
    fputs(buffer,f);
#endif
#if defined(__PSP2__) || defined(__SWITCH__)
    snprintf((char*)buffer, 255, "diskSoundVolume=%d\n", mainMenu_diskSoundVolume);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "diskSoundVolumeConfigured=1\n");
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "autoEjectFloppy=%d\n", mainMenu_autoEjectFloppy);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "midiSynth=%d\n", mainMenu_midiSynth);
    fputs(buffer,f);
    snprintf((char*)buffer, 255, "pinballMode=%d\n", mainMenu_pinballMode);
    fputs(buffer,f);
#endif
    fclose(f);
    return 1;
}


void loadconfig(int general)
{
    char path[300];
    const char *base_dir = get_config_base_dir();

    if (general == 1) {
        snprintf(path, sizeof(path), "%s/conf/adfdir.conf", base_dir);
        resolve_config_read_path(path, sizeof(path));
        FILE *f1 = fopen(path, "rt");
        if (!f1) {
            printf("No config file %s!\n", path);
            strcpy(currentDir, base_dir);
#ifdef ANDROIDSDL
            char *dirname = "../../com.cloanto.amigaforever.essentials/files/adf/";
            struct stat statbuf;
            stat(dirname, &statbuf);
            if ((statbuf.st_mode & S_IFMT) == S_IFDIR)
                strcat(currentDir, "/../../com.cloanto.amigaforever.essentials/files/adf");
            else
#endif
                strcat(currentDir, "/roms/");
        } else {
            char dirline[320];
            if (fgets(dirline, sizeof(dirline), f1)) {
                size_t len = strcspn(dirline, "\r\n");
                dirline[len] = '\0';
                if (strncmp(dirline, "path=", 5) == 0 && dirline[5] != '\0')
                    snprintf(currentDir, sizeof(currentDir), "%s", dirline + 5);
            }
            fclose(f1);
            printf("adfdir loaded. currentDir=%s\n", currentDir);
        }
    }

    if (!resolve_media_config_path(general, path, sizeof(path), 0))
        return;

    resolve_config_read_path(path, sizeof(path));

    FILE *f = fopen(path, "rt");
    if (!f) {
        printf("No config file %s!\n", path);
    } else {
        SetDefaultMenuSettings(general);

        char line[640];
#if defined(__PSP2__) || defined(__SWITCH__)
        int legacy_custom_set = 0;
        char loaded_cd_path[256] = "";
        int has_cd_key = 0;
        int disk_sound_volume_configured = 0;
#endif
        int had_boot_hd_key = 0;

        while (fgets(line, sizeof(line), f)) {
            size_t len = strcspn(line, "\r\n");
            line[len] = '\0';
            if (line[0] == '\0' || line[0] == '#')
                continue;

            char *eq = strchr(line, '=');
            if (!eq) {
#if defined(__PSP2__) || defined(__SWITCH__)
                int set_id = 0;
                if (sscanf(line, "custom%d", &set_id) == 1 && set_id >= 1 && set_id <= MAX_NUM_CUSTOM_PRESETS)
                    legacy_custom_set = set_id;
#endif
                continue;
            }

            *eq = '\0';
            const char *key = line;
            char *val = eq + 1;
            int ival = atoi(val);

            if (strcmp(key, "kickstart") == 0) {
                if (ival >= 0 && ival < KICKSTART_ROM_COUNT)
                    kickstart = ival;
            } else if (strcmp(key, "scaling") == 0) {
#if !defined(PANDORA) && !defined(ANDROIDSDL)
                mainMenu_enableHWscaling = ival;
#endif
            } else if (strcmp(key, "shader") == 0) {
#if defined(__PSP2__) || defined(__SWITCH__)
                mainMenu_shader = ival;
#endif
            } else if (strcmp(key, "leftstickmouse") == 0) {
#if defined(__PSP2__) || defined(__SWITCH__)
                mainMenu_leftStickMouse = ival;
#endif
            } else if (strcmp(key, "touchcontrols") == 0) {
#if defined(__PSP2__) || defined(__SWITCH__)
                mainMenu_touchControls = ival;
#endif
            } else if (strcmp(key, "deadzone") == 0) {
#if defined(__PSP2__) || defined(__SWITCH__)
                mainMenu_deadZone = ival;
#endif
            } else if (strcmp(key, "showstatus") == 0) {
                mainMenu_showStatus = ival;
            } else if (strcmp(key, "background") == 0) {
                mainMenu_background = ival;
            } else if (strcmp(key, "font") == 0) {
                mainMenu_font = ival;
            } else if (strcmp(key, "mousemultiplier") == 0) {
                mainMenu_mouseMultiplier = ival;
                if (mainMenu_mouseMultiplier < 10) {
                    if (mainMenu_mouseMultiplier == 1 || mainMenu_mouseMultiplier == 2 || mainMenu_mouseMultiplier == 4)
                        mainMenu_mouseMultiplier *= 100;
                    else
                        mainMenu_mouseMultiplier = DEFAULT_MOUSEMULTIPLIER;
                }
            } else if (strcmp(key, "mouseemulation") == 0) {
                mainMenu_mouseEmulation = ival;
            } else if (strcmp(key, "systemclock") == 0) {
#if !defined(PANDORA) && !defined(ANDROIDSDL)
                mainMenu_throttle = ival;
#endif
            } else if (strcmp(key, "syncthreshold") == 0) {
#if !defined(PANDORA) && !defined(ANDROIDSDL)
                timeslice_mode = ival;
#endif
            } else if (strcmp(key, "frameskip") == 0) {
                mainMenu_frameskip = ival;
            } else if (strcmp(key, "vkbdlanguage") == 0) {
                mainMenu_vkbdLanguage = ival;
            } else if (strcmp(key, "vkbdstyle") == 0) {
                mainMenu_vkbdStyle = ival;
            } else if (strcmp(key, "vkbdtransparency") == 0) {
                mainMenu_vkbdTransparency = ival;
            } else if (strcmp(key, "vkbdposition") == 0) {
                mainMenu_vkbdPosition = ival;
            } else if (strcmp(key, "sound") == 0) {
                mainMenu_sound = ival;
                if (mainMenu_sound >= 10) {
                    mainMenu_soundStereo = 1;
                    mainMenu_sound -= 10;
                } else {
                    mainMenu_soundStereo = 0;
                }
            } else if (strcmp(key, "soundstereosep") == 0) {
                mainMenu_soundStereoSep = ival;
            } else if (strcmp(key, "soundrate") == 0) {
                sound_rate = ival;
            } else if (strcmp(key, "autosave") == 0) {
                mainMenu_autosave = ival;
            } else if (strcmp(key, "libraryautoscan") == 0) {
                mainMenu_libraryAutoScan = ival ? 1 : 0;
            } else if (strcmp(key, "gp2xclock") == 0) {
                gp2xClockSpeed = ival;
            } else if (strcmp(key, "joyconf") == 0) {
                mainMenu_joyConf = (ival & 0x0f);
                mainMenu_joyPort = ((ival >> 4) & 0x0f);
                if (mainMenu_joyPort == 0)
                    mainMenu_joyPort = 2;
            } else if (strcmp(key, "autofireRate") == 0) {
                mainMenu_autofireRate = ival;
            } else if (strcmp(key, "autofire") == 0) {
                mainMenu_autofire = ival;
            } else if (strcmp(key, "autofireMode") == 0) {
                mainMenu_autofireMode = ival;
#if defined(__PSP2__) || defined(__SWITCH__)
            } else if (strcmp(key, "whdload_game") == 0) {
                strncpy(mainMenu_whdload_game, val, sizeof(mainMenu_whdload_game) - 1);
                mainMenu_whdload_game[sizeof(mainMenu_whdload_game) - 1] = '\0';
            } else if (strcmp(key, "whdload_args") == 0) {
                strncpy(mainMenu_whdload_args, val, sizeof(mainMenu_whdload_args) - 1);
                mainMenu_whdload_args[sizeof(mainMenu_whdload_args) - 1] = '\0';
            } else if (strcmp(key, "whdload_mode") == 0) {
                mainMenu_whdload_mode = ival;
            } else if (strcmp(key, "whdload_blitter") == 0) {
                mainMenu_whdload_blitter = ival;
            } else if (strncmp(key, "floppyWriteProtect", 18) == 0 && key[18] >= '0' && key[18] <= '3' && key[19] == '\0') {
                mainMenu_floppyWriteProtect[key[18] - '0'] = ival ? 1 : 0;
            } else if (strcmp(key, "cycleExact") == 0) {
                mainMenu_cycleExact = ival ? 1 : 0;
#endif
            } else if (strcmp(key, "customAutofireButton") == 0) {
                mainMenu_customAutofireButton = 0;
            } else if (strcmp(key, "stylusOffset") == 0) {
                mainMenu_stylusOffset = ival;
            } else if (strcmp(key, "tapDelay") == 0) {
                mainMenu_tapDelay = ival;
            } else if (strcmp(key, "scanlines") == 0) {
                mainMenu_scanlines = ival;
            } else if (strcmp(key, "ham") == 0) {
#if !defined(PANDORA) && !defined(ANDROIDSDL)
                mainMenu_ham = ival;
#endif
            } else if (strcmp(key, "enableScreenshots") == 0 || strcmp(key, "screenshot") == 0) {
                mainMenu_enableScreenshots = ival;
            } else if (strcmp(key, "floppyspeed") == 0) {
                mainMenu_floppyspeed = ival;
            } else if (strcmp(key, "drives") == 0) {
                nr_drives = ival;
            } else if (strcmp(key, "videomode") == 0) {
                mainMenu_ntsc = ival;
            } else if (strcmp(key, "mainMenu_cpuSpeed") == 0) {
                mainMenu_cpuSpeed = ival;
            } else if (strcmp(key, "presetModeId") == 0) {
                presetModeId = ival;
            } else if (strcmp(key, "moveX") == 0) {
                moveX = ival;
            } else if (strcmp(key, "moveY") == 0) {
                moveY = ival + 16;
            } else if (strcmp(key, "displayedLines") == 0) {
                mainMenu_displayedLines = ival;
            } else if (strcmp(key, "screenWidth") == 0) {
                screenWidth = ival;
            } else if (strcmp(key, "cutLeft") == 0) {
                mainMenu_cutLeft = ival;
            } else if (strcmp(key, "cutRight") == 0) {
                mainMenu_cutRight = ival;
            } else if (strcmp(key, "customControls") == 0) {
                mainMenu_customControls = ival;
#if !defined(__PSP2__) && !defined(__SWITCH__)
            } else if (strcmp(key, "custom_dpad") == 0) { mainMenu_custom_dpad = ival;
            } else if (strcmp(key, "custom_up") == 0) { mainMenu_custom_up[0] = ival;
            } else if (strcmp(key, "custom_down") == 0) { mainMenu_custom_down[0] = ival;
            } else if (strcmp(key, "custom_left") == 0) { mainMenu_custom_left[0] = ival;
            } else if (strcmp(key, "custom_right") == 0) { mainMenu_custom_right[0] = ival;
            } else if (strcmp(key, "custom_A") == 0) { mainMenu_custom_A[0] = ival;
            } else if (strcmp(key, "custom_B") == 0) { mainMenu_custom_B[0] = ival;
            } else if (strcmp(key, "custom_X") == 0) { mainMenu_custom_X[0] = ival;
            } else if (strcmp(key, "custom_Y") == 0) { mainMenu_custom_Y[0] = ival;
            } else if (strcmp(key, "custom_L") == 0) { mainMenu_custom_L[0] = ival;
            } else if (strcmp(key, "custom_R") == 0) { mainMenu_custom_R[0] = ival;
#else
            } else if (strcmp(key, "custom_controlSet") == 0) {
                mainMenu_custom_controlSet = ival;
            } else if (parse_custom_preset_kv(key, ival, legacy_custom_set)) {
#endif
            } else if (strcmp(key, "cpu") == 0 || strcmp(key, "pu") == 0) {
                mainMenu_CPU_model = ival;
            } else if (strcmp(key, "chipset") == 0) {
                mainMenu_chipset = ival;
            } else if (strcmp(key, "spritecollisions") == 0) {
                mainMenu_spriteCollisions = ival;
            } else if (strcmp(key, "cpuspeed") == 0) {
                mainMenu_CPU_speed = (ival < 0) ? -ival : ival;
            } else if (strncmp(key, "df", 2) == 0 && key[2] >= '0' && key[2] <= '3' && key[3] == '\0') {
                char *df_targets[4] = { uae4all_image_file0, uae4all_image_file1, uae4all_image_file2, uae4all_image_file3 };
                char *fn_targets[4] = { filename0, filename1, filename2, filename3 };
                int idx = key[2] - '0';
                if (val[0] == '\0') {
                    if (general != 0 || idx > 0 || uae4all_image_file0[0] == '\0') {
                        memset(df_targets[idx], 0, 256);
                        memset(fn_targets[idx], 0, 256);
                    }
                } else {
                    copy_escaped_path(df_targets[idx], 256, val, '|', ' ');
                    extractFileName(df_targets[idx], fn_targets[idx]);
                }
            } else if (strcmp(key, "script") == 0) {
                mainMenu_enableScripts = ival;
            } else if (strcmp(key, "skipintro") == 0) {
                skipintro = ival;
            } else if (strcmp(key, "boot_hd") == 0) {
                mainMenu_bootHD = ival;
                had_boot_hd_key = 1;
            } else if (strcmp(key, "hard_disk_dir") == 0) {
                if (val[0] == '*' || val[0] == '\0')
                    uae4all_hard_dir[0] = '\0';
                else {
                    strncpy(uae4all_hard_dir, val, 255);
                    uae4all_hard_dir[255] = '\0';
                }
            } else if (strncmp(key, "hard_disk_file", 14) == 0 && key[14] >= '0' && key[14] <= '3' && key[15] == '\0') {
                char *hdf_targets[4] = { uae4all_hard_file0, uae4all_hard_file1, uae4all_hard_file2, uae4all_hard_file3 };
                int idx = key[14] - '0';
                if (val[0] == '*' || val[0] == '\0') {
                    if (!(general == 2 && idx == 0 && uae4all_hard_file0[0] != '\0'))
                        hdf_targets[idx][0] = '\0';
                } else {
                    strncpy(hdf_targets[idx], val, 255);
                    hdf_targets[idx][255] = '\0';
                }
            } else if (strcmp(key, "hard_disk_file_ro") == 0) {
                sscanf(val, "%d,%d,%d,%d",
                       &uae4all_hard_file_ro[0], &uae4all_hard_file_ro[1],
                       &uae4all_hard_file_ro[2], &uae4all_hard_file_ro[3]);
            } else if (strcmp(key, "chipmemory") == 0) {
                mainMenu_chipMemory = ival;
            } else if (strcmp(key, "slowmemory") == 0) {
                mainMenu_slowMemory = ival;
            } else if (strcmp(key, "fastmemory") == 0) {
                mainMenu_fastMemory = ival;
#ifdef ANDROIDSDL
            } else if (strcmp(key, "onscreen") == 0) { mainMenu_onScreen = ival;
            } else if (strcmp(key, "onScreen_textinput") == 0) { mainMenu_onScreen_textinput = ival;
            } else if (strcmp(key, "onScreen_dpad") == 0) { mainMenu_onScreen_dpad = ival;
            } else if (strcmp(key, "onScreen_button1") == 0) { mainMenu_onScreen_button1 = ival;
            } else if (strcmp(key, "onScreen_button2") == 0) { mainMenu_onScreen_button2 = ival;
            } else if (strcmp(key, "onScreen_button3") == 0) { mainMenu_onScreen_button3 = ival;
            } else if (strcmp(key, "onScreen_button4") == 0) { mainMenu_onScreen_button4 = ival;
            } else if (strcmp(key, "onScreen_button5") == 0) { mainMenu_onScreen_button5 = ival;
            } else if (strcmp(key, "onScreen_button6") == 0) { mainMenu_onScreen_button6 = ival;
            } else if (strcmp(key, "custom_position") == 0) { mainMenu_custom_position = ival;
            } else if (strcmp(key, "pos_x_textinput") == 0) { mainMenu_pos_x_textinput = ival;
            } else if (strcmp(key, "pos_y_textinput") == 0) { mainMenu_pos_y_textinput = ival;
            } else if (strcmp(key, "pos_x_dpad") == 0) { mainMenu_pos_x_dpad = ival;
            } else if (strcmp(key, "pos_y_dpad") == 0) { mainMenu_pos_y_dpad = ival;
            } else if (strcmp(key, "pos_x_button1") == 0) { mainMenu_pos_x_button1 = ival;
            } else if (strcmp(key, "pos_y_button1") == 0) { mainMenu_pos_y_button1 = ival;
            } else if (strcmp(key, "pos_x_button2") == 0) { mainMenu_pos_x_button2 = ival;
            } else if (strcmp(key, "pos_y_button2") == 0) { mainMenu_pos_y_button2 = ival;
            } else if (strcmp(key, "pos_x_button3") == 0) { mainMenu_pos_x_button3 = ival;
            } else if (strcmp(key, "pos_y_button3") == 0) { mainMenu_pos_y_button3 = ival;
            } else if (strcmp(key, "pos_x_button4") == 0) { mainMenu_pos_x_button4 = ival;
            } else if (strcmp(key, "pos_y_button4") == 0) { mainMenu_pos_y_button4 = ival;
            } else if (strcmp(key, "pos_x_button5") == 0) { mainMenu_pos_x_button5 = ival;
            } else if (strcmp(key, "pos_y_button5") == 0) { mainMenu_pos_y_button5 = ival;
            } else if (strcmp(key, "pos_x_button6") == 0) { mainMenu_pos_x_button6 = ival;
            } else if (strcmp(key, "pos_y_button6") == 0) { mainMenu_pos_y_button6 = ival;
            } else if (strcmp(key, "quick_switch") == 0) { mainMenu_quickSwitch = ival;
            } else if (strcmp(key, "FloatingJoystick") == 0) { mainMenu_FloatingJoystick = ival;
            } else if (strcmp(key, "button_size") == 0) { mainMenu_button_size = (float)atof(val);
#endif
#if defined(ANDROIDSDL) || defined(AROS)
            } else if (strcmp(key, "VSync") == 0) {
                mainMenu_vsync = ival;
#endif
            } else if (strcmp(key, "custom_kickrom") == 0) {
                if (val[0] != '\0')
                    copy_escaped_path(custom_kickrom, sizeof(custom_kickrom), val, '|', ' ');
            } else if (strcmp(key, "useSavesFolder") == 0) {
                mainMenu_useSavesFolder = DEFAULT_USESAVESFOLDER;
            } else if (strcmp(key, "footerSize") == 0) {
                mainMenu_footerSize = ival;
            } else if (strcmp(key, "screenOffsetY") == 0) {
                mainMenu_screenOffsetY = ival;
            } else if (strcmp(key, "screenOffsetX") == 0) {
                mainMenu_screenOffsetX = ival;
            } else if (strcmp(key, "autoCrop") == 0) {
                mainMenu_autoCrop = ival;
            } else if (strcmp(key, "displayAuto") == 0) {
                mainMenu_displayAuto = ival ? 1 : 0;
#ifdef __SWITCH__
            } else if (strcmp(key, "swapAB") == 0) {
                mainMenu_swapAB = ival;
            } else if (strcmp(key, "singleJoycons") == 0) {
                mainMenu_singleJoycons = ival;
            } else if (strcmp(key, "mouseDevice") == 0) {
                mainMenu_mouseDevice = ival;
            } else if (strcmp(key, "mouseAcceleration") == 0) {
                mainMenu_mouseAcceleration = ival;
            } else if (strcmp(key, "mouseSlowFactor") == 0) {
                mainMenu_mouseSlowFactor = ival;
            } else if (strcmp(key, "mouseSlowButton") == 0) {
                mainMenu_mouseSlowButton = ival;
            } else if (strcmp(key, "mouseFastFactor") == 0) {
                mainMenu_mouseFastFactor = ival;
            } else if (strcmp(key, "mouseFastButton") == 0) {
                mainMenu_mouseFastButton = ival;
            } else if (strcmp(key, "mouseSwapButtons") == 0) {
                mainMenu_mouseSwapButtons = ival;
            } else if (strcmp(key, "rtgMemory") == 0) {
                mainMenu_rtgMemory = ival;
#endif
#if defined(__PSP2__) || defined(__SWITCH__)
            } else if (strcmp(key, "cdimage") == 0) {
                has_cd_key = 1;
                strncpy(loaded_cd_path, val, sizeof(loaded_cd_path) - 1);
                loaded_cd_path[sizeof(loaded_cd_path) - 1] = '\0';
            } else if (strcmp(key, "diskSoundVolume") == 0) {
                mainMenu_diskSoundVolume = ival;
            } else if (strcmp(key, "diskSoundVolumeConfigured") == 0) {
                disk_sound_volume_configured = ival;
            } else if (strcmp(key, "autoEjectFloppy") == 0) {
                mainMenu_autoEjectFloppy = ival ? 1 : 0;
            } else if (strcmp(key, "midiSynth") == 0) {
                mainMenu_midiSynth = ival ? 1 : 0;
            } else if (strcmp(key, "pinballMode") == 0) {
                mainMenu_pinballMode = ival ? 1 : 0;
#endif
            }
        }
        fclose(f);

#ifdef __SWITCH__
        sound_rate = DEFAULT_SOUND_FREQ;
        if (mainMenu_shader < 0 || mainMenu_shader > 9) mainMenu_shader = 1;
        if (mainMenu_rtgMemory < 0 || mainMenu_rtgMemory > 2) mainMenu_rtgMemory = 0;
#endif
#if defined(__PSP2__) || defined(__SWITCH__)
        if (!disk_sound_volume_configured && mainMenu_diskSoundVolume == 100)
            mainMenu_diskSoundVolume = 35;
        if (mainMenu_diskSoundVolume < 0) mainMenu_diskSoundVolume = 0;
        if (mainMenu_diskSoundVolume > 100) mainMenu_diskSoundVolume = 100;
        disk_sound_set_volume(mainMenu_diskSoundVolume);
        midi_synth_set_enabled(mainMenu_midiSynth);
        if (has_cd_key) {
            if (loaded_cd_path[0] != '\0') {
                if (cdrom_open_image(loaded_cd_path))
                    ApplyCd32Profile();
            } else if (general == 1 || general == 5) {
                cdrom_close_image();
            }
        } else if (general == 1 || general == 5) {
            cdrom_close_image();
        }
        remap_custom_controls();
#endif
        if (mainMenu_footerSize < -64) mainMenu_footerSize = -64;
        if (mainMenu_footerSize > 160) mainMenu_footerSize = 160;
        if (mainMenu_screenOffsetY < -256) mainMenu_screenOffsetY = -256;
        if (mainMenu_screenOffsetY > 256) mainMenu_screenOffsetY = 256;
        if (mainMenu_screenOffsetX < -256) mainMenu_screenOffsetX = -256;
        if (mainMenu_screenOffsetX > 256) mainMenu_screenOffsetX = 256;
        if (mainMenu_autoCrop < 0 || mainMenu_autoCrop > 3) mainMenu_autoCrop = 0;

        if (!had_boot_hd_key && mainMenu_bootHD == 0) {
            if (has_hdf_files()) mainMenu_bootHD = 2;
            else if (uae4all_hard_dir[0] != '\0') mainMenu_bootHD = 1;
        }
        mainMenu_drives = nr_drives;
        mainMenu_useSavesFolder = DEFAULT_USESAVESFOLDER;

#ifdef __SWITCH__
        if (kickstart == 4 && custom_kickrom[0] != '\0') {
            FILE *kf = fopen(custom_kickrom, "rb");
            if (kf) {
                fclose(kf);
                strncpy(romfile, custom_kickrom, sizeof(romfile) - 1);
                romfile[sizeof(romfile) - 1] = '\0';
                extfile[0] = '\0';
                kickstart_warning = 0;
            } else {
                switch_set_kickstart(kickstart, 0);
            }
        } else {
            switch_set_kickstart(kickstart, 0);
        }
        if (general != 1)
            switch_mark_config_preserved();
#endif
    }

    int old_displayedLines = mainMenu_displayedLines;
    SetPresetMode(presetModeId);
    mainMenu_displayedLines = old_displayedLines;
#ifdef __SWITCH__
    if (displayAutoMode && mainMenu_displayAuto) {
        visibleAreaWidth = AUTO_DISPLAY_SURFACE_WIDTH;
        mainMenu_displayedLines = AUTO_DISPLAY_SURFACE_HEIGHT;
    }
#endif
    UpdateCPUModelSettings();
    UpdateChipsetSettings();
#ifdef USE_GUICHAN
    if (running==false)
#endif
    {
#if !defined(__PSP2__) && !defined(__SWITCH__)
        update_display();
#endif
    }
    UpdateMemorySettings();
    reset_hdConf();
    set_joyConf();
}
