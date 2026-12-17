// ESP32-S3 replacements for Chocolate Doom's SDL layer (C side).
// Display, input and storage hardware live in doom_s3.ino.
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include "config.h"
#include "doomtype.h"
#include "doomkeys.h"
#include "d_event.h"
#include "i_input.h"
#include "i_sound.h"
#include "i_system.h"
#include "i_timer.h"
#include "i_video.h"
#include "v_video.h"
#include "w_file.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// ---- provided by doom_s3.ino
void s3_show(const uint8_t *fb, const uint16_t *pal);
void s3_poll_input(void);
extern const uint8_t *s3_wad; extern unsigned s3_wad_len;

// ---- video
pixel_t *I_VideoBuffer;
static uint16_t pal565[256]; static uint8_t pal8[768];
should_be_const constcharstar video_driver = ""; should_be_const constcharstar window_position = "";
boolean screenvisible = true, screensaver_mode = false;
int vanilla_keyboard_mapping = 1, screen_width = 320, screen_height = 240, fullscreen = 1;
int aspect_ratio_correct = 1, integer_scaling, vga_porch_flash, force_software_renderer;
isb_int8_t usegamma = 0; unsigned int joywait;
float mouse_acceleration = 1; int mouse_threshold = 10;
extern const byte gammatable[5][256];

void I_InitGraphics(void) {
    if (!I_VideoBuffer) I_VideoBuffer = heap_caps_calloc(1, SCREENWIDTH*SCREENHEIGHT, MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    if (!I_VideoBuffer) I_VideoBuffer = heap_caps_calloc(1, SCREENWIDTH*SCREENHEIGHT, MALLOC_CAP_SPIRAM);
    if (!I_VideoBuffer) I_Error("no memory for screen");
    V_RestoreBuffer();
}
void I_ShutdownGraphics(void) {}
void I_GraphicsCheckCommandLine(void) {}
void I_SetPalette(should_be_const byte *p) {
    for (int i = 0; i < 256; i++) {
        int r = pal8[i*3] = gammatable[usegamma][p[i*3]], g = pal8[i*3+1] = gammatable[usegamma][p[i*3+1]], b = pal8[i*3+2] = gammatable[usegamma][p[i*3+2]];
        uint16_t c = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
        pal565[i] = (c >> 8) | (c << 8);           // display wants big-endian
    }
}
int I_GetPaletteIndex(int r, int g, int b) {
    int best = 0, bd = 1 << 30;
    for (int i = 0; i < 256; i++) { int dr=r-pal8[i*3], dg=g-pal8[i*3+1], db=b-pal8[i*3+2], d=dr*dr+dg*dg+db*db; if (d < bd) { bd = d; best = i; } }
    return best;
}
void I_UpdateNoBlit(void) {}
void I_FinishUpdate(void) { s3_show(I_VideoBuffer, pal565); }
void I_ReadScreen(pixel_t *s) { memcpy(s, I_VideoBuffer, SCREENWIDTH*SCREENHEIGHT); }
void I_BeginRead(void) {}
void I_SetWindowTitle(const char *t) {}
void I_CheckIsScreensaver(void) {}
void I_SetGrabMouseCallback(grabmouse_callback_t f) {}
void I_DisplayFPSDots(boolean b) {}
void I_BindVideoVariables(void) {}
void I_InitWindowTitle(void) {}
void I_InitWindowIcon(void) {}
void I_EnableLoadingDisk(int x, int y) {}
void I_StartFrame(void) {}
void I_StartTic(void) { s3_poll_input(); }

// ---- input
void s3_key(int key, int down) {
    event_t e = {0};
    e.type = down ? ev_keydown : ev_keyup; e.data1 = key; e.data2 = down && key < 128 ? key : 0;
    e.data3 = e.data2;
    D_PostEvent(&e);
}
void I_BindInputVariables(void) {}
void I_ReadMouse(void) {}
void I_StartTextInput(int a, int b, int c, int d) {}
void I_StopTextInput(void) {}

// ---- time
int I_GetTime(void) { return (int)(esp_timer_get_time() * TICRATE / 1000000); }
int I_GetTimeMS(void) { return (int)(esp_timer_get_time() / 1000); }
void I_Sleep(int ms) { vTaskDelay(ms > 0 ? pdMS_TO_TICKS(ms) : 1); }
void I_WaitVBL(int n) { I_Sleep(n * 1000 / 70); }
void I_InitTimer(void) {}

// ---- system
byte *I_ZoneBase(int *size) {
    *size = 5 * 1024 * 1024;
    byte *p = heap_caps_malloc(*size, MALLOC_CAP_SPIRAM);
    if (!p) I_Error("no PSRAM for zone");
    return p;
}
void I_Init(void) {}
boolean I_ConsoleStdout(void) { return true; }
void I_BindVariables(void) {}
void I_Tactile(int a, int b, int c) {}
void I_AtExit(atexit_func_t f, boolean e) {}
void I_PrintBanner(const char *m) { printf("%s\n", m); }
void I_PrintDivider(void) { printf("----\n"); }
void I_PrintStartupBanner(const char *m) { printf("%s\n", m); }
boolean I_GetMemoryValue(unsigned int o, void *v, int s) { return false; }
void *I_Realloc(void *p, size_t n) { void *r = realloc(p, n); if (n && !r) I_Error("realloc %u failed", (unsigned)n); return r; }
void I_Quit(void) { extern void M_SaveDefaults(void); M_SaveDefaults(); esp_restart(); for (;;); }
void I_Error(const char *fmt, ...) {
    char b[256]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
    for (;;) { printf("DOOM ERROR: %s\n", b); vTaskDelay(pdMS_TO_TICKS(2000)); }   // stay put so it can be read
}

// ---- sound: no speaker is wired. Add an I2S sound_module_t here if one ever is.
int snd_samplerate = 44100, snd_cachesize = 0, snd_maxslicetime_ms = 28, snd_musicdevice = SNDDEVICE_NONE, snd_sfxdevice = SNDDEVICE_NONE;
should_be_const constcharstar snd_musiccmd = ""; isb_int8_t snd_pitchshift = -1;
void I_InitSound(boolean p) {} void I_ShutdownSound(void) {} void I_UpdateSound(void) {}
int I_GetSfxLumpNum(should_be_const sfxinfo_t *s) { return 0; }
void I_UpdateSoundParams(int c, int v, int s) {}
int I_StartSound(should_be_const sfxinfo_t *s, int c, int v, int p, int q) { return -1; }
void I_StopSound(int c) {} boolean I_SoundIsPlaying(int c) { return false; }
void I_PrecacheSounds(should_be_const sfxinfo_t *s, int n) {}
void I_InitMusic(void) {} void I_ShutdownMusic(void) {} void I_SetMusicVolume(int v) {}
void I_PauseSong(void) {} void I_ResumeSong(void) {}
void *I_RegisterSong(should_be_const void *d, int l) { return NULL; } void I_UnRegisterSong(void *h) {}
void I_PlaySong(void *h, boolean l) {} void I_StopSong(void) {} boolean I_MusicIsPlaying(void) { return false; }
void I_BindSoundVariables(void) {} void I_SetOPLDriverVer(opl_driver_ver_t v) {}

// ---- WAD: memory-mapped straight out of flash
static wad_file_t *open_(const char *p) {
    extern wad_file_class_t stdc_wad_file; static wad_file_t f;
    if (strcmp(p, "doom1.wad")) return NULL;
    f.file_class = &stdc_wad_file; f.mapped = s3_wad; f.length = s3_wad_len; f.path = "doom1.wad"; return &f;
}
static void close_(wad_file_t *f) {}
static size_t read_(wad_file_t *f, unsigned o, void *b, size_t n) {
    if (o >= f->length) return 0; if (n > f->length - o) n = f->length - o; memcpy(b, f->mapped + o, n); return n;
}
wad_file_class_t stdc_wad_file = { open_, close_, read_ };

// ---- leftovers referenced by menu/net code
int usemouse = 0;
boolean drone = false;
void I_OPL_DevMessages(char *r, size_t n) { if (n) *r = 0; }
