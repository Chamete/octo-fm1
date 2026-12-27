/* SETTINGS: held GLO. Four pages of four at most, as everywhere: SCREEN, PLAY, MIDI, INFO. They are the FM-1's, not a
 * clip's, and save themselves. */
#define SET_PAGES 4u
typedef struct { const char *name; const char *const *list; uint8_t n, first; } setting_t;     /* first: as it comes */
static const char *const COLOR_NAME[9] = {"AMBER", "RED", "PINK", "PURPLE", "BLUE", "CYAN", "GREEN", "GOLD", "TRACKS"};
static const char *const LIGHTS_NAME[2] = {"LOW", "HIGH"};
static const char *const POPUP_NAME[3] = {"OFF", "SHORT", "LONG"}, *const CLICK_NAME[3] = {"OFF", "REC", "ON"};
static const char *const ONOFF_NAME[2] = {"OFF", "ON"}, *const HOLD_NAME[3] = {"SHORT", "MID", "LONG"};
static const char *const LOOK_NAME[3] = {"DARK", "COLOR", "PLAIN"};
static const char *const MIN_NAME[3] = {"OFF", "TRACKS", "SELECT"};
static const char *const SYNC_NAME[3] = {"OFF", "IN", "OUT"};
static const char *const MCH_NAME[9] = {"1", "2", "3", "4", "5", "6", "7", "8", "9"};
static const setting_t SETTING[NSET] = {
    [SET_COLOR] = {"COLOR", COLOR_NAME, 9, 8},
    [SET_POPUP] = {"POPUP", POPUP_NAME, 3, 2}, [SET_LIGHTS] = {"LIGHTS", LIGHTS_NAME, 2, 1},
    [SET_LOOK] = {"LOOK", LOOK_NAME, 3, 0},
    [SET_CLICK] = {"CLICK", CLICK_NAME, 3, 0}, [SET_CLVOL] = {"LEVEL", 0, 128, 80},
    [SET_TOUCH] = {"TOUCH", ONOFF_NAME, 2, 1}, [SET_HOLD] = {"HOLD", HOLD_NAME, 3, 1},
    [SET_MIN] = {"IN", MIN_NAME, 3, 1}, [SET_MCH] = {"CHAN", MCH_NAME, 9, 0},
    [SET_SYNC] = {"SYNC", SYNC_NAME, 3, 0},
};
static uint32_t hold_ms(void) { return set_v[SET_HOLD] == 0u ? 300u : set_v[SET_HOLD] == 1u ? 500u : 800u; }
static uint16_t track_color(uint32_t t) { return set_v[SET_COLOR] < 8u ? ui_acc : COLOR[t]; }
static void color_now(void) { ui_acc = COLOR[set_v[SET_COLOR] < 8u ? set_v[SET_COLOR] : ui.track]; }

/* ------------------------------------------------- kept in the flash --- */
/* Two sectors that nothing else uses, not side by side, so not a store object. Each save is one more page of 256 bytes; a
 * full sector gives way to the other one, erased then. A sector with anything else in it is left as it is */
#define SET_MAGIC 0x5345544Fu
/* form 2: v as the enum is now. In form 1 there was no LOOK, and COLOR was for one colour: TRACKS now, as the posters
 * need. Before it (255) there was BRIGHT, which made the FM-1 misread its knobs, so what those
 * records hold may not be what anybody chose: all as it comes */
typedef struct { uint32_t magic, seq; uint8_t v[NSET], form, proj, rsv[50 - NSET]; uint32_t sum; } set_rec_t;
_Static_assert(sizeof(set_rec_t) == 64u, "a settings record");
static const uint32_t SET_AT[2] = {0x9E000u, 0xAA000u};
static struct { uint8_t late, failed; uint32_t t, seq; int8_t at; uint8_t proj; } sets = {.at = -1, .proj = 255};      /* at: the newest
                                          * record, 0..31. proj: the project open last (project.c), 255: there never was one */

static uint32_t set_sum(const set_rec_t *r)
{
    const uint8_t *p = (const uint8_t *)r;
    uint32_t h = 2166136261u, i;
    for (i = 0; i < sizeof *r - 4u; i++)
        h = (h ^ p[i]) * 16777619u;
    return h;
}
static int page_blank(uint32_t off)
{
    const uint8_t *p = plat_data(off);
    uint32_t i;
    for (i = 0; p && i < 256u; i++)
        if (p[i] != 0xFFu)
            return 0;
    return p != 0;
}
static void settings_load(void)
{
    uint32_t i, k;
    set_rec_t r;
    sets.at = -1;
    sets.seq = 0;
    sets.late = 0;
    sets.proj = 255;
    for (k = 0; k < NSET; k++)
        set_v[k] = SETTING[k].first;
    for (i = 0; i < 32u; i++) {
        const uint8_t *p = plat_data(SET_AT[i >> 4] + (i & 15u) * 256u);
        if (!p)
            continue;
        memcpy(&r, p, sizeof r);
        if (r.magic != SET_MAGIC || r.sum != set_sum(&r) || r.seq <= sets.seq)
            continue;
        sets.seq = r.seq;
        sets.at = (int8_t)i;
        sets.proj = r.proj;
        for (k = 0; k < NSET; k++)
            set_v[k] = (r.form == 2u || (r.form == 1u && k != SET_LOOK && k != SET_COLOR)) && r.v[k] < SETTING[k].n ? r.v[k] : SETTING[k].first;      /* (rsv is 255: a later one's first) */
    }
}
static int settings_save(void)
{
    static uint8_t page[256];
    set_rec_t r;
    uint32_t s = sets.at >= 0 ? (uint32_t)sets.at >> 4 : 0u, i, magic = 0;
    memset(&r, 0xFF, sizeof r);
    r.magic = SET_MAGIC;
    r.form = 2;
    r.proj = sets.proj;
    r.seq = sets.seq + 1u;
    for (i = 0; i < NSET; i++)
        r.v[i] = set_v[i];
    r.sum = set_sum(&r);
    memset(page, 0xFF, sizeof page);
    memcpy(page, &r, sizeof r);
    if (sets.at < 0) {                   /* the first time: only where there is nothing at all */
        for (i = 0; i < 16u && page_blank(SET_AT[0] + i * 256u); i++)
            ;
        if (i < 16u)
            return -1;
    }
    for (i = 0; i < 16u && !page_blank(SET_AT[s] + i * 256u); i++)
        ;
    if (i == 16u) {                      /* full: the other one */
        s ^= 1u;
        for (i = 0; i < 16u && page_blank(SET_AT[s] + i * 256u); i++)
            ;
        if (i < 16u) {
            memcpy(&magic, plat_data(SET_AT[s]), 4);
            if (magic != SET_MAGIC || plat_data_erase(SET_AT[s]) != 0)
                return -1;
        }
        i = 0;
    }
    if (plat_data_write(SET_AT[s] + i * 256u, page, 256u) != 0 || memcmp(plat_data(SET_AT[s] + i * 256u), page, 256u))
        return -1;
    sets.seq = r.seq;
    sets.at = (int8_t)(s * 16u + i);
    return 0;
}
static void settings_tick(void)          /* a while after the last turn, and in silence: a write stops the sound a moment */
{
    uint32_t t;
    if (!sets.late || plat_ms() - sets.t < 1200u || want_play || seq_on)
        return;
    for (t = 0; t < NTRACKS; t++)
        if (loud[t] > 0.0005f)
            return;
    sets.late = 0;
    if (settings_save() != 0 && !sets.failed) {
        sets.failed = 1;
        overlay("SETTINGS", "NOT SAVED", -1);
    }
}
static void settings_apply(void)
{
    color_now();
}
static void settings_page(uint32_t p)
{
    ui.set = (uint8_t)(p % SET_PAGES);
    ui.set_last = 0;
    ui.dirty_all = 1;
}
static void settings_knob(uint32_t i, int32_t d)
{
    uint32_t k = ui.set * 4u + i;
    if (ui.set == 3u) {                  /* INFO has nothing to turn: to the first page, and not a dead knob */
        settings_page(0);
        return;
    }
    if (k >= NSET || !SETTING[k].name || (k == SET_MCH && set_v[SET_MIN] != 1u))
        return;
    if (SETTING[k].list)
        d = d > 0 ? 1 : -1;
    set_v[k] = (uint8_t)clamp((int32_t)set_v[k] + d, 0, SETTING[k].n - 1);
    ui.set_last = (uint8_t)i;
    sets.late = 1;
    sets.t = plat_ms();
    settings_apply();
    ui.dirty_all = 1;
}

/* what the setting turned last does, in two lines */
static const char *const SET_HELP[NSET][3][2] = {
    [SET_LIGHTS] = {{"DIM KEYS", "SOFTER"}, {"DIM KEYS", "BRIGHTER"}},
    [SET_POPUP] = {{"NO BIG VALUES", "WHEN YOU TURN"}, {"BIG VALUES", "HALF A SECOND"}, {"BIG VALUES", "ONE SECOND"}},
    [SET_LOOK] = {{"DARK, AND AN", "OCTOPUS AT REST"}, {"ALL COLOR, AND", "THE OCTOPUS"}, {"DARK, WITHOUT", "THE OCTOPUS"}},
    [SET_CLICK] = {{"NO METRONOME", ""}, {"METRONOME", "WHILE RECORDING"}, {"METRONOME", "ALWAYS"}},
    [SET_CLVOL] = {{"METRONOME", "LOUDNESS"}, {"METRONOME", "LOUDNESS"}, {"METRONOME", "LOUDNESS"}},
    [SET_TOUCH] = {{"ALL NOTES", "EQUALLY LOUD"}, {"HARDER IS", "LOUDER"}},
    [SET_HOLD] = {{"HOLD A STEP", "0.3 SECONDS"}, {"HOLD A STEP", "0.5 SECONDS"}, {"HOLD A STEP", "0.8 SECONDS"}},
    [SET_SYNC] = {{"ITS OWN TEMPO", "AND PLAY"}, {"", ""}, {"TEMPO AND PLAY", "GO OUT BY USB"}},
    [SET_MIN] = {{"NOTES FROM MIDI", "DO NOT PLAY"}, {"EACH CHANNEL", "PLAYS A TRACK"}, {"ALL CHANNELS", "PLAY THIS TRACK"}},
};
static void draw_settings(void)
{
    static const char *const PAGE[SET_PAGES] = {"SCREEN", "PLAY", "MIDI", "INFO"};
    uint32_t i, k = ui.set * 4u + ui.set_last;
    char t[24], n[12];
    cards = ui.set != 3u;
    draw_top(0, PAGE[ui.set], C_WHITE, 0, ui.set, SET_PAGES);
    draw_help("SETTINGS. SELECT: THE NEXT PAGE");
    if (ui.set == 3u) {
        draw_info();
        return;
    }
    if (k == SET_COLOR) {                /* the eight; the one chosen stands out */
        for (i = 0; i < 8u; i++) {
            int on = set_v[SET_COLOR] == i || set_v[SET_COLOR] == 8u;
            int32_t x = 8 + 28 * (int32_t)i + (i > 3u ? 4 : 0), y = on ? 61 : 82;
            box(x, y, 24, on ? 72 : 30, th.poster ? C_WHITE : COLOR[i]);         /* framed: the page is of one of them */
            box(x + 3, y + 3, 18, on ? 66 : 24, COLOR[i]);
        }
    } else if (k == SET_MCH || (k == SET_MIN && set_v[SET_MIN] == 1u)) {
        t[0] = 0;
        str_cat(t, sizeof t, "CHANNELS ");
        int_str(set_v[SET_MCH] + 1, n);
        str_cat(t, sizeof t, n);
        str_cat(t, sizeof t, "-");
        int_str(set_v[SET_MCH] + 8, n);
        str_cat(t, sizeof t, n);
        text_c(120, 67, &FONT_OM, t, C_WHITE);
        text_c(120, 98, &FONT_OM, "PLAY TRACKS 1-8", C_WHITE);
    } else if (k == SET_SYNC && sync_state()) {
        t[0] = 0;
        if (sync_state() == 2)
            int_str((int32_t)(tempo_now() + 0.5f), t);
        str_cat(t, sizeof t, sync_state() == 2 ? " BPM" : "NO CLOCK YET");
        text_c(120, 67, &FONT_OM, sync_state() == 2 ? "FOLLOWS MIDI" : "WAITS FOR MIDI", C_WHITE);
        text_c(120, 98, &FONT_OM, t, C_WHITE);
    } else {
        const char *const *h = SET_HELP[k][set_v[k] < 3u ? set_v[k] : 0u];
        text_c(120, h[1][0] ? 67 : 82, &FONT_OM, h[0], C_WHITE);
        text_c(120, 98, &FONT_OM, h[1], C_WHITE);
    }
    for (i = ui.set * 4u; i < ui.set * 4u + 4u && i < NSET; i++)
        picks(SETTING[i].list, SETTING[i].n);
    for (i = 0; i < 4u; i++) {
        const setting_t *q;
        k = ui.set * 4u + i;
        if (k >= NSET || !SETTING[k].name)
            continue;
        q = &SETTING[k];
        if (q->list)
            draw_pick((int32_t)i, q->name, k == SET_MCH && set_v[SET_MIN] != 1u ? "-" : q->list[set_v[k]], set_v[k], q->n, C_LAB);
        else
            int_str(set_v[k], t), draw_knob((int32_t)i, q->name, t, set_v[k], C_LAB);
    }
}
