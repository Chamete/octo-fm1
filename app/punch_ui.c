/* FX held, or their page (SCR_PUNCH): the effects to play (punch.c). A black key only chooses one; a white one plays it while held, and
 * says how much: the higher, the more. With several black keys held, a white one plays them all. Part of ui.c */
#define FX_TAP_MS 500u                   /* FX let go before: a tap, the pages of settings. Held for longer: SCR_PUNCH, to stay */
static const char *const PUNCH_NAME[NPUNCH] = {"REPEAT", "REVERSE", "SCRATCH", "STOP", "PITCH", "LOW", "HIGH", "CRUSH",
                                               "ECHO", "VERB", "GATE"};
static const char *const PUNCH_LEN_NAME[NAMOUNT] = {"1/64", "1/32T", "1/32", "1/16T", "1/32D", "1/16", "1/8T", "1/16D",
                                                    "1/8", "1/4T", "1/8D", "1/4", "1/4D", "1/2", "1/2D", "1 BAR"};
static struct {
    uint8_t fx;                          /* the FX button: 1 a tap so far, 2 used with a key, 3 with another button, 0 up */
    uint8_t shown, sel, clear;           /* clear: how far K4 is turned */
    uint32_t clear_t, now, has;          /* the last turn; what sounded, and what the clip kept, when it was drawn */
    uint32_t t, turn;
    uint32_t black, white;               /* the keys held as effects, a bit each */
    uint32_t since[NPUNCH], wsince[NAMOUNT];     /* which came last */
} pu;
static int punching(void) { return ui.scr == SCR_PUNCH || pu.fx == 1u || pu.fx == 2u || pu.black || pu.white; }
static void punch_apply(void)            /* what is held, for the sound */
{
    static const uint8_t GROUP[NPUNCH] = {0, 1, 1, 1, 0, 2, 2, 0, 0, 0, 0};      /* one of 1 and one of 2 at a time */
    uint32_t i, k, on = !pu.white ? 0u : pu.black ? pu.black : 1u << pu.sel;
    for (i = 0; i < NPUNCH; i++)
        for (k = 0; k < NPUNCH; k++)
            if (i != k && GROUP[i] && GROUP[i] == GROUP[k] && on >> i & on >> k & 1u && pu.since[k] > pu.since[i])
                on &= ~(1u << i);
    if (pu.white) {
        for (i = k = 0; i < NAMOUNT; i++)
            if (pu.white >> i & 1u && (!(pu.white >> k & 1u) || pu.wsince[i] > pu.wsince[k]))
                k = i;
        for (i = 0; i < NPUNCH; i++)
            if (on >> i & 1u)
                punch_amt[i] = (uint8_t)k;
    }
    punch_on = on;
    ui.dirty_all = 1;
}
static void punch_down(int32_t w, int32_t b)
{
    pu.fx = pu.fx ? 2u : 0u;             /* (never 3: punching) */
    if (b >= 0) {
        pu.black |= 1u << b;
        pu.clear = 0;
        pu.sel = (uint8_t)b;
        pu.since[b] = ++pu.turn;
        if (ann_on())
            ann_say(PUNCH_NAME[b], 0, ANN_NOW);
    } else {
        pu.white |= 1u << w;
        pu.wsince[w] = ++pu.turn;
    }
    overlay_off();
    punch_apply();
}
static int punch_up(int32_t w, int32_t b)        /* 1: the key was one of these */
{
    uint32_t i, last = 0;
    if (w >= 0 && pu.white >> w & 1u) {
        pu.white &= ~(1u << w);
    } else if (b >= 0 && pu.black >> b & 1u) {
        pu.black &= ~(1u << b);
        pu.clear = 0;
        for (i = 0; b == pu.sel && i < NPUNCH; i++)        /* the one still held, if any */
            if (pu.black >> i & 1u && pu.since[i] > last)
                last = pu.since[i], pu.sel = (uint8_t)i;
    } else {
        return 0;
    }
    punch_apply();
    return 1;
}
static void screen_set(uint32_t scr);
static void punch_tick(void)             /* every frame */
{
    uint8_t show;
    uint32_t c = 0;
    int bad = lane_take(&c);             /* what was played with REC on */
    if (c) {
        uint32_t i;
        for (i = 0; i < NCLIPS; i++)
            if (c >> i & 1u)
                clips[i].empty = 0;
        ui.unsaved |= (uint16_t)c;
        ui.dirty_all = 1;
    }
    if (bad)
        warn("LOCKS", "FULL");
    if ((pu.fx == 1u || pu.fx == 2u) && plat_ms() - pu.t >= FX_TAP_MS) {
        pu.fx = 2;
        if (ui.scr != SCR_PUNCH)
            screen_set(SCR_PUNCH);
    }
    show = ui.scr == SCR_PUNCH || pu.fx == 2u || pu.black || pu.white;
    if (show != pu.shown) {
        pu.shown = show;
        ui.dirty_all = 1;
    }
    punch_arm = punching() != 0;
    if (punch_tgt && !punching() && !(ui.glo && ui.glo_from == SCR_PUNCH))
        punch_tgt = 0;                   /* left: the next time, all */
    if (pu.shown && (pu.now != punch_now || pu.has != lane_has(LANE_ANY))) {
        pu.now = punch_now;
        pu.has = lane_has(LANE_ANY);
        ui.dirty_all = 1;
    }
}
static void punch_str(char *b, uint32_t size)    /* how much of the chosen one */
{
    uint32_t a = punch_amt[pu.sel] & 15u;
    b[0] = 0;
    if (pu.sel == PU_REPEAT)
        str_cat(b, size, PUNCH_LEN_NAME[a]);
    else if (pu.sel == PU_PITCH)
        sign_str(PUNCH_SEMI[a], b);
    else
        int_str((int32_t)a + 1, b);
}
/* what the clip keeps of the chosen one, step by step: a line over how much */
#define LANE_Y 43
#define LANE_H 10
static int lane_shown(void) { return (recording || pu.has) != 0; }
static void draw_lane(void)
{
    uint32_t i, m = lane_mask(pu.sel, lane_bar(), LANE_ANY), own = lane_mask(pu.sel, lane_bar(), punch_tgt);
    int32_t at = seq_step >= 0 && clip.lane ? seq_step % 16 : -1;
    if (!lane_shown())
        return;
    for (i = 0; i < 16u; i++)
        cv_rect(8 + 14 * (int32_t)i, (int32_t)i == at ? LANE_Y : LANE_Y + 3, 12, (int32_t)i == at ? 9 : 5, own >> i & 1u ? C_HOT : m >> i & 1u ? C_LAB : C_BAR);      /* the others: over something else */
}
static uint32_t punch_kept(void) { return lane_has(punch_tgt ? punch_tgt : LANE_ANY) & pu.black; }
/* K4 with black keys held: what the clip keeps of those goes, or with a track chosen what it keeps over it. 1: the turn was for this */
static int punch_wipe(int32_t d)
{
    uint32_t i, n = 0, has;
    char t[12] = "";
    if (!pu.black) {                     /* let go in the middle of the turn */
        if (!pu.clear_t || plat_ms() - pu.clear_t > 400u)
            return 0;
        pu.clear_t = plat_ms() | 1u;
        return 1;
    }
    pu.clear_t = plat_ms() | 1u;
    has = punch_kept();
    for (i = 0; i < NPUNCH; i++)
        n += pu.black >> i & 1u;
    str_cat(t, sizeof t, n > 1u ? "EFFECTS" : PUNCH_NAME[pu.sel]);
    ui.knobbing = 0;
    if (!has) {
        if (pu.clear < CLEAR_N)          /* (after CLEARED it goes on saying so) */
            overlay(t, "EMPTY", -1);
        return 1;
    }
    pu.clear = (uint8_t)clamp((pu.clear >= CLEAR_N ? 0 : pu.clear) + clamp(d, -4, 4), 0, CLEAR_N);
    if (pu.clear < CLEAR_N) {
        overlay(t, "CLEAR", pu.clear * 127 / CLEAR_N);
        return 1;
    }
    lane_clear(has, punch_tgt ? punch_tgt : LANE_ANY);
    changed();
    overlay(t, "CLEARED", -1);
    return 1;
}
static void over_str(char *b, uint32_t size)     /* what they are played over */
{
    b[0] = 0;
    if (punch_tgt) {
        int_str(punch_tgt, b);
        str_cat(b, size, " ");
    }
    str_cat(b, size, punch_tgt ? ENGINE[clip.tr[punch_tgt - 1u].engine].name : "ALL");
}
static void punch_over(uint32_t to)
{
    char t[16];
    if (to)
        track_set((int32_t)to - 1);
    punch_tgt = (uint8_t)to;
    over_str(t, sizeof t);
    ui.knobbing = 0;
    overlay("EFFECTS ON", t, -1);
}
static void draw_punch(void)             /* the chosen one, how much as the white keys lie, and all of them as the black ones do */
{
    static const uint8_t ROW[5] = {0, 3, 5, 8, 11};
    uint32_t i, r, a = punch_amt[pu.sel] & 15u;
    char t[12];
    punch_str(t, sizeof t);
    draw_top(0, PUNCH_NAME[pu.sel], C_WHITE, !pu.white && punch_kept() ? "K4: CLEAR" : t, 0, 0);
    draw_lane();
    for (i = 0; i < NAMOUNT; i++) {
        int32_t h = 6 + 5 * (int32_t)i / 2;
        int in = pu.sel == PU_PITCH ? (a > 7u ? i > 7u && i <= a : i < 8u && i >= a) : i <= a;
        cv_rect(8 + 14 * (int32_t)i, 102 - h, 12, h, in ? C_HOT : C_DEEP);
    }
    if (punch_on && octopus_on()) {  /* it sounds: the names give way to the octopus */
        draw_punch_octopus();
        return;
    }
    over_str(t, sizeof t);               /* where the black keys have none */
    box(160, 141, 72, 30, C_HOT);        /* a frame: not one more to choose */
    box(162, 143, 68, 26, C_BLACK);
    text_c(196, 147, &FONT_OS, t, C_HOT);
    for (r = 0; r < 4u; r++)
        for (i = ROW[r]; i < ROW[r + 1u]; i++) {
            int32_t x = 8 + 76 * (int32_t)(i - ROW[r]), y = 108 + 33 * (int32_t)r;
            int on = punch_now >> i & 1u, sel = i == pu.sel;
            if (on || sel)
                box(x, y, 72, 30, on ? C_ACC : C_WHITE);
            text_c(x + 36, y + 6, &FONT_OS, PUNCH_NAME[i], on ? C_ONACC : sel ? C_BLACK : C_LAB);
        }
}
static uint16_t punch_color(void) { return COLOR[(pu.sel * 3u + 4u) % 8u]; }     /* each its own; REPEAT blue */
static void punch_lights(uint32_t *k, uint32_t *dk)
{
    uint32_t i, a = punch_amt[pu.sel] & 15u;
    for (i = 0; i < NPUNCH; i++)
        *(i == pu.sel || punch_now >> i & 1u ? k : dk) |= 1u << BLACK[i];
    for (i = 0; i < NAMOUNT; i++)
        *(i == a ? k : dk) |= 1u << WHITE[i];
}
