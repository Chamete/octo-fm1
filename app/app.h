/* OCTO: an 8-track groovebox for the FM-1. The app's half of the contract with fm1-base's platform. */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "OCTO"
#define APP_SPLASH_RGB RGB(255, 150, 40)
#define APP_BLOCK 256u                   /* 5.8 ms at 44.1 kHz */
#define APP_TOUCH                        /* velocity from the keys */

/* saved by number: add at the end. OBJ_CLIP, clip 1 from before there were projects, stays here so that its sectors are
 * left alone; the others (2-16: 2..16, the song: 17) are read, and their sectors used again, by project.c */
enum { OBJ_CLIP, OBJ_PANEL, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u}

#define APP_KEY_LEVELS                   /* the black keys follow their tracks */
#define APP_SYSEX                        /* link.c: the clip read by the computer */
int app_sysex(const uint8_t *p, uint32_t n);
void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

#define FM1B_ERASE_SLICED 1              /* SAVE while it plays: the flash erased a millisecond at a time, the sound on between */
#define APP_TICK_FAST                    /* clock_out.c: SYNC OUT's ticks, on time */
void app_tick_fast(void);
#define APP_SPLASH                       /* octopus.c */
void app_splash(void);
#define APP_REDRAW                       /* the mirror lost a part of the screen */
void app_redraw(void);
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
