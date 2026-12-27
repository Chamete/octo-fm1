# What OCTO changed in base/

`base/` is fm1-base at commit `f5a9d4f89765a285c2d32b9acdf99bae33dc76ec` (https://github.com/charlesvestal/fm1-base) with
felucca-bsp at `3b42718c7987da38df2fa1f74c78d764a286e0ab` (https://github.com/hugelton/felucca-bsp) in `bsp/`.
Their `examples/`, `template/`, `tests/`, `skill/` and `web/m-bootloader/` folders are left out. These lines were changed
for OCTO, under the same licence, MPL-2.0:

```diff
diff --git a/device/plat_fm1.c b/device/plat_fm1.c
index 96ab073..2e5eae0 100644
--- a/device/plat_fm1.c
+++ b/device/plat_fm1.c
@@ -153,6 +153,18 @@ void plat_dim_ns(uint32_t ns)                       /* any width of the dim puls
     }
 }
 #endif
+#ifdef APP_KEY_LEVELS
+static uint32_t lv_keys;                            /* the keys plat_key_levels has, and their levels */
+static uint8_t lv_of[NKEYS];
+void plat_key_levels(uint32_t keys, const uint8_t *level)
+{
+    uint32_t i;
+    for (i = 0; i < NKEYS; i++)
+        if (keys >> i & 1u)
+            lv_of[i] = level[i];
+    lv_keys = keys;
+}
+#endif
 /* the dim ones: felucca-bsp's glow, a short pulse on every scan frame, in two strengths (fm1_led_dim_level) */
 void plat_lights(uint32_t buttons, uint32_t keys, uint32_t dim_buttons, uint32_t dim_keys, int glow)
 {
@@ -178,6 +190,9 @@ void plat_lights(uint32_t buttons, uint32_t keys, uint32_t dim_buttons, uint32_t
         int on = i < NB ? (buttons >> i) & 1u : (keys >> (i - NB)) & 1u;
         int dim = glow > 0 && (i < NB ? (dim_buttons >> i) & 1u : (dim_keys >> (i - NB)) & 1u);
         uint8_t q = led_pos[id];
+#ifdef APP_KEY_LEVELS
+        fm1_led_lv[id] = i >= NB && (lv_keys >> (i - NB) & 1u) ? lv_of[i - NB] : on ? 64u : dim ? LEVEL_GLOW : 0u;
+#endif
         if (q == 0xFF)
             continue;
         if (on)
@@ -190,10 +205,18 @@ void plat_lights(uint32_t buttons, uint32_t keys, uint32_t dim_buttons, uint32_t
         nl[8] |= 1u << 1;
     else if (glow > 0 && (dim_buttons & LED_PLAY_GREEN))
         dl[8] |= 1u << 1;
+#ifdef APP_KEY_LEVELS                                /* the scan draws them all from fm1_led_lv */
+    fm1_led_also[8] = nl[8] & 1u << 1;
+    fm1_led_also_dim[8] = dl[8] & 1u << 1;
+    if (!fm1_led_levels_on())
+        fm1_led_levels_start();
+    (void)c;
+#else
     for (c = 0; c < FM1_NCOL; c++) {
         fm1_led[c] = nl[c];
         fm1_led_dim[c] = dl[c];
     }
+#endif
     {   /* the mirror's view: PLAY lit (either LED), and bit 15 PLAY lit red; the dim ones the same way */
         uint32_t play = 1u << B_PLAY, lit = buttons & ((1u << NB) - 1u);
         uint32_t db = glow > 0 ? dim_buttons : 0u, dk = glow > 0 ? dim_keys : 0u;
diff --git a/device/unity.c b/device/unity.c
index 24c2178..9e3369c 100644
--- a/device/unity.c
+++ b/device/unity.c
@@ -107,6 +107,9 @@
 #define FM1B_T5_APP_DIV (FM1B_T5_HZ / 1000)
 #define FM1B_T5_WRAP (FM1B_T5_HZ == 2000 ? 2 : 10)   /* a multiple of the three */
 #define FM1B_T5_LATE_US (3000000u / FM1B_T5_HZ)       /* a gap of over 3 ticks: the tick held up (300 us at 10 kHz) */
+#ifdef APP_KEY_LEVELS
+#define FM1_LED_LV_ALSO           /* PLAY's green beside the levels (plat_fm1.c plat_lights) */
+#endif
 #include "fm1_input.h"
 #include "fm1_timer.h"
 #include "fm1_audio.h"
diff --git a/host/plat_host.c b/host/plat_host.c
index f80bafd..3b77553 100644
--- a/host/plat_host.c
+++ b/host/plat_host.c
@@ -80,7 +80,7 @@
  *                                store's objects from it (then "reboot": a power-on with it). FM1B_FLASH=FILE in the
  *                                environment: the simulator starts with that flash
  *   fbdump FILE                  the screen's pixels raw (240 x 240 RGB565, high byte first) into FILE
- *   flash_fail 0|1               every store save fails (1) or works (0); expect store_tries counts the attempts
+ *   flash_fail 0|1               every store save and plat_data_write fails (1) or works (0); expect store_tries counts the attempts
  *   clock N [MS]                 N MIDI clocks in (F8) over USB, MS apart (default 21: 119 bpm)
  *   usbdrive FILE | usbdrive out     (usb_drive) a USB drive's image on the port, or pulled out: found 150 ms after the
  *                                port is a host (plat_drive_select), as a card selected (plat_sd_*); FM1B_USB_IMAGE too
@@ -369,10 +369,28 @@ static uint32_t dim_pulse(void) { return dim_ns_app ? dim_ns_app : dim_glow == 1
 #endif
 static int host_hp;                                /* the headphone jack: a script's "jack in" / "jack out" (0: none) */
 int plat_headphones(void) { return host_hp; }   /* (debounced on the device: here the script's state at once) */
+#ifdef APP_KEY_LEVELS
+static uint32_t lv_keys;                /* plat_key_levels: shown as lit from half up, as dim below */
+static uint8_t lv_of[NKEYS];
+void plat_key_levels(uint32_t keys, const uint8_t *level)
+{
+    for (uint32_t i = 0; i < NKEYS; i++)
+        if (keys >> i & 1u)
+            lv_of[i] = level[i];
+    lv_keys = keys;
+}
+#endif
 /* the lights ("leds"): bright, and dim (glow 0: none); PLAY's green counts as PLAY */
 void plat_lights(uint32_t b, uint32_t k, uint32_t db, uint32_t dk, int glow)
 {
     lights_b = b, lights_db = db, lights_glow = glow;
+#ifdef APP_KEY_LEVELS
+    for (uint32_t i = 0; i < NKEYS; i++)
+        if (lv_keys >> i & 1u) {
+            k = (k & ~(1u << i)) | (uint32_t)((lv_of[i] & 0x7Fu) >= 32u) << i;
+            dk = (dk & ~(1u << i)) | (uint32_t)(lv_of[i] != 0u) << i;
+        }
+#endif
 #ifdef APP_DIM_LEVELS
     dim_glow = glow > 0 ? (uint32_t)glow : 0u;
 #endif
@@ -417,6 +435,10 @@ static uint32_t min_q[MQ], mi_w, mi_r;
 static FILE *midi_log;
 static uint32_t midi_out_count, clock_out_count;
 static uint32_t min_port[MQ];
+static double audio_due_ms;
+static double min_ms[MQ];                         /* when each came in, script time (0: when it is read) */
+static uint32_t min_t_last;
+static double mck_gap, mck_next, mck_late;        /* midiclock: a tick every so many ms, up to so late */
 static uint32_t out_pkt[4096], out_to[4096], n_out;   /* what went out since the script's last "out" */
 static int ble_state, ble_conn, bdev_state;   /* bdev_state: the Bluetooth MIDI device (BLE_DEV_*) */
 static uint32_t midi_n[NPORTS][2], midi_t[NPORTS][2];   /* plat_midi_count */
@@ -648,7 +670,7 @@ uint32_t plat_midi_ago(int port, int out)
 }
 static uint32_t midi_in_from;
 uint32_t plat_midi_in_from(void) { return midi_in_from; }
-uint32_t plat_midi_in_t24(void) { return plat_ticks24(); }   /* (the script's messages come in when they are read) */
+uint32_t plat_midi_in_t24(void) { return min_t_last; }
 int plat_midi_in(uint32_t *pkt, int *port)       /* the script's "midi" (BLE-DEV's on cable 1, as radio.c has them) */
 {
     int p;
@@ -658,6 +680,8 @@ int plat_midi_in(uint32_t *pkt, int *port)       /* the script's "midi" (BLE-DEV
     p = (int)min_port[mi_r % MQ];
     if (port)
         *port = p;
+    min_t_last = plat_ticks24() - (min_ms[mi_r % MQ] > 0.0 ? (uint32_t)(int32_t)((audio_due_ms - min_ms[mi_r % MQ]) * 24000.0) : 0u);
+    min_ms[mi_r % MQ] = 0.0;
     q = min_q[mi_r++ % MQ];
     midi_in_from = p == PORT_USB ? TO_USB : p != PORT_BLE ? 0u : (q >> 4 & 0xFu) == 1u ? TO_BLE_DEV : TO_BLE_HOST;
     *pkt = q & ~0xF0u;
@@ -1203,6 +1227,7 @@ static uint8_t *const data_area = PLAT_DATA_AREA;   /* the embedder's own (host/
 static uint8_t data_area[DATA_TOP - DATA_BASE];
 #endif
 static uint8_t data_ready;
+static int store_fail;                    /* (below: flash_fail) */
 static int data_cmd_rc;                   /* the last script data_erase / data_write: what it returned (expect data_rc) */
 static uint32_t data_writes;            /* every erase and write */
 static void data_init(void)
@@ -1255,7 +1280,7 @@ int plat_data_write(uint32_t off, const void *src, uint32_t n)
 {
     uint32_t i;
     data_init();
-    if (!PLAT_DATA_OK(off, n) || DATA_STORE_HIT(off, n))
+    if (!PLAT_DATA_OK(off, n) || DATA_STORE_HIT(off, n) || store_fail)
         return -1;
     for (i = 0; i < n; i++)                       /* as flash: bits only go from 1 to 0 */
         data_area[off - DATA_BASE + i] &= ((const uint8_t *)src)[i];
@@ -2936,7 +2961,7 @@ static int usb_play_open(const char *path)          /* 0, or -1: no stereo 44.1
 }
 
 /* --------------------------------------------------------- the device --- */
-static double audio_due_ms, render_ns_total, render_budget_ns_total;
+static double render_ns_total, render_budget_ns_total;
 static uint32_t ui_due;
 static double now_ns(void)
 {
@@ -3228,6 +3253,14 @@ static void run_ms(uint32_t ms)
         }
 #endif
         sim_ms_begin(now_ms + 1u);
+        while (mck_gap > 0.0 && mck_next + mck_late <= (double)now_ms) {
+            static uint32_t seed = 1;
+            seed = seed * 1664525u + 1013904223u;
+            min_ms[mi_w % MQ] = mck_next + mck_late * (double)(seed >> 16) / 65536.0;
+            min_port[mi_w % MQ] = PORT_USB;
+            min_q[mi_w++ % MQ] = 0x0Fu | 0xF8u << 8;
+            mck_next += mck_gap;
+        }
         while (audio_due_ms <= (double)now_ms) {      /* APP_BLOCK-frame blocks, as the device renders them */
             sim_render(blk);
 #ifdef PLAT_WEB
@@ -4012,6 +4045,14 @@ int main(int argc, char **argv)
             printf("\n");
         } else if (!strcmp(cmd, "expect"))
             fails += expect(a, b);
+#ifdef APP_HOST_EXPECT
+        else if (!strcmp(cmd, "until")) {         /* until WHAT N: time runs till the app's own state is that, 20 s at most */
+            int got = 0, n;
+            for (n = 0; n < 20000 && !(app_expect(a, &got) && got == atoi(b)); n++)
+                run_ms(1);
+            fails += expect(a, b);
+        }
+#endif
 #if FM1B_RES
         else if (!strcmp(cmd, "res"))             /* res 0|1: the resource region there or not */
             res_there = atoi(a) != 0;
@@ -4156,6 +4197,11 @@ int main(int argc, char **argv)
             fclose(f);
         } else if (!strcmp(cmd, "flash_fail")) {
             store_fail = atoi(a);
+        } else if (!strcmp(cmd, "midiclock")) {       /* midiclock BPM [LATE_MS [on]]: ticks from now on, beside the script, each up to so late; on: the next one keeps its place. 0: none */
+            mck_gap = atof(a) > 0.0 ? 2500.0 / atof(a) : 0.0;
+            mck_late = b[0] ? atof(b) : 0.0;
+            if (!c[0])
+                mck_next = (double)now_ms;
         } else if (!strcmp(cmd, "clock")) {           /* clock N [MS]: N MIDI clocks in (F8), MS apart (default 21) */
             int n = atoi(a), gap = b[0] ? atoi(b) : 21;
             for (; n > 0; n--) {
diff --git a/include/plat.h b/include/plat.h
index 84b20a7..12e3b2b 100644
--- a/include/plat.h
+++ b/include/plat.h
@@ -94,6 +94,11 @@ void plat_lights(uint32_t buttons, uint32_t keys, uint32_t dim_buttons, uint32_t
 /* a third level, between the glow and lit (~12 % of lit; ~8 % with glow 1): these buttons and keys, unless lit, until
  * the next call (0, 0: none). Call it after plat_lights each time the lights change */
 void plat_lights_mid(uint32_t buttons, uint32_t keys);
+/* keys at levels of their own (an app with APP_KEY_LEVELS): each key in the mask at level[key], 0..64 of 64 of lit, with
+ * LEVEL_GLOW the glow under it (4 is the lowest without flicker; below it use the glow alone). Call it before each
+ * plat_lights, which then shows the other lights as always; mask 0: none */
+#define LEVEL_GLOW 0x80u
+void plat_key_levels(uint32_t keys, const uint8_t *level);
 /* the dim ones at any brightness, not the glow's two (an app with APP_DIM_LEVELS): ns is the pulse each scan frame, in
  * nanoseconds (a lit LED is lit ~95 us a frame, plat_lights' glow 2 is 3,200 ns and glow 1 1,600 ns); the FM-1 takes
  * 500 .. 4,000, a value outside it is clamped to it. 0 hands the dim ones back to plat_lights' glow. One pulse serves
diff --git a/bsp/boards/fm1/fm1_input.h b/bsp/boards/fm1/fm1_input.h
index 4f614a6..bad76b4 100644
--- a/bsp/boards/fm1/fm1_input.h
+++ b/bsp/boards/fm1/fm1_input.h
@@ -682,6 +682,9 @@ static void fm1__breath_frame(void)               /* (a new frame, before column
  * button down does not end it. So the UI can fade any LED (a press flashing out, a breath while idle) with the sweep's
  * own sigma-delta, until fm1_led_anim_stop */
 static volatile uint8_t fm1_led_lv[FM1_NKEY];
+#ifdef FM1_LED_LV_ALSO                /* an LED with no id (PLAY's green) beside the UI's levels: lit, and in the glow */
+static volatile uint8_t fm1_led_also[FM1_NCOL], fm1_led_also_dim[FM1_NCOL];
+#endif
 #define FM1_ANIM_STEP FM1__MAX((FM1_TICK_US + 50u) / 100u, 1u)   /* the sweep's frames (1.1 ms, fm1_led_anim.h) a frame */
 static uint16_t fm1__an_f;
 static uint8_t fm1__an_glow, fm1__an_idle, fm1__an_cb[FM1_NKEY], fm1__an_acc[FM1_NKEY];   /* each LED: column << 3 | row,
@@ -715,8 +718,18 @@ static __attribute__((noinline)) void fm1__anim_frame(void)
         fm1_led_dim[i] = d[i];
         fm1_led[i] = !idle && f >= FM1_ANIM_FRAMES ? 0u : l[i];
     }
+#ifdef FM1_LED_LV_ALSO
+    for (i = 0; idle == 2u && i < FM1_NCOL; i++) {
+        fm1_led[i] |= fm1_led_also[i];
+        fm1_led_dim[i] |= fm1_led_also_dim[i];
+    }
+#endif
     fm1__an_f = (uint16_t)(idle ? f + 1u : f >= FM1_ANIM_FRAMES ? 0u : f + 1u + FM1_ANIM_STEP);   /* (the sweep's last
                                                                                    * picture stays for the UI to take over) */
+#ifdef FM1_LED_LV_ALSO
+    if (idle == 2u)                                /* (column 0 a frame later: a key may be being read there, dark) */
+        return;
+#endif
     fm1__led_lines(FM1__LIT(0u));                  /* column 0, lit a moment ago with the last frame's: this one's */
 }
 /* start the sweep (main loop, before the scan runs or with it): `glow` the idle glow is on (MENU > LEDS DIM HI / LO);
```
