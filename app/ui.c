/* The screen, the controls and the lights. The rules are in PLAN.md section 2: one task a screen, four parameters at
 * most in the order of K1-K4, light on black, one accent (= active now), nothing told by colour alone. */
static uint16_t ui_acc = RGB(255, 150, 40);      /* SETTINGS, COLOR */
/* a screen's colours, and one skeleton for every page (the idea is PEAK's, github.com/infoarchivio01-cpu/peak-fm1; the code is
 * not): the title, the row of buttons with the one it belongs to lit, a picture, a line in plain words, and K1-K4 as dials or
 * boxes. The accent, the track's colour, is what is chosen, touched or sounds now. The number at the top left: this page is
 * that track's; without it, everybody's. LOOK on COLOR: the same, black on the track's colour (poster) */
static struct { uint16_t ink, paper, acc, hot, lab, off, free, bar, steel, deep; uint8_t poster; } th;
#undef C_WHITE
#undef C_BLACK
#define C_WHITE th.ink
#define C_BLACK th.paper
#define C_ACC th.acc                     /* what is chosen or sounds now. Black goes on it: C_ONACC */
#define C_ONACC 0x0000u
#define C_HOT th.hot                     /* words and bars that stand out */
#define C_LAB th.lab                     /* labels */
#define C_OFF th.off                     /* empty steps' outlines */
#define C_FREE th.free                   /* a free clip's outline */
#define C_BAR th.bar                     /* a bar's empty part */
#define C_STEEL th.steel                 /* values */
#define C_DEEP th.deep                   /* boxes, and what lies under a curve */

#define HOLD_MS 500u                     /* a tap is shorter; a step's hold is hold_ms(), from SETTINGS */
#define MENU_MS 900u                     /* GLO held, nothing else done: SETTINGS */
#define NAMES_MS 250u                    /* SEL held: the tracks by name */
static uint32_t hold_ms(void);
static void color_now(void);
static uint16_t shade(uint16_t c, uint32_t k);
static int colorful(void) { return set_v[SET_LOOK] == 1u; }
static int octopus_on(void) { return set_v[SET_LOOK] < 2u; }
static uint16_t track_color(uint32_t t);
static uint16_t clip_color(uint32_t c);
static void draw_rows(int32_t y, int32_t h);
enum { SCR_PLAY, SCR_SOUND, SCR_MIX, SCR_TEMPO, SCR_SET, SCR_FX, SCR_CLIPS, SCR_SONG, SCR_LFO, SCR_ENV, SCR_ARP, SCR_PUNCH, SCR_PROJ };       /* SCR_PLAY: the steps, or the note in KEYS */

static const uint16_t COLOR[8] = {RGB(255, 150, 40), RGB(255, 90, 80), RGB(255, 125, 195), RGB(190, 145, 255),
                                  RGB(90, 170, 255), RGB(60, 215, 225), RGB(90, 220, 110), RGB(250, 215, 60)};
static const uint8_t WHITE[16] = PLAT_WHITE_KEYS, BLACK[11] = PLAT_BLACK_KEYS;

static struct {
    uint8_t scr, steps;                  /* steps: the keys are steps (else notes) */
    uint8_t track;
    uint8_t bar;                         /* STEPS: which sixteen of the track's are on the keys, from 0 */
    uint8_t dirty_all, dirty_steps;
    uint16_t unsaved;                    /* a bit a clip */
    uint16_t fx_kept, fx_live;           /* a bit a clip: its saved effects are in fx_saved; they were moved since */
    int8_t pick, clip_seen;              /* CLIPS: the one held, -1 none; the one asked for at the last frame */
    uint8_t clip_used, clip_page;        /* held: not a tap any more; and long enough for COPY and CLEAR */
    uint8_t play_seen;                   /* want_play, and the tempo with where it comes from, as last drawn */
    int16_t bpm_seen;
    uint8_t clip_clear;                  /* how far CLEAR is turned */
    uint8_t clip_was;
    uint8_t part, song_unsaved;          /* SONG: the part chosen */
    uint16_t song_seen;                  /* where it was at the last frame */
    uint32_t keys, btn;                  /* held at the last input */
    uint32_t own;                        /* keys whose release belongs to a note: one per key in note_of */
    uint8_t note_of[NKEYS], track_of[NKEYS];
    int8_t hold;                         /* the step held, -1 none */
    uint8_t hold_was, hold_used;         /* it was on already; a knob changed it meanwhile */
    uint8_t hold_page;                   /* K1-K4 are the held step's: after HOLD_MS, or as soon as one turns */
    uint32_t hold_t;
    uint8_t page;                        /* SOUND: 0 the first four parameters, 1 the others */
    uint8_t fx;                          /* FX: 0 the track, 1 delay and reverb, 2 the mix */
    int32_t seen_step;
    char ov_label[12], ov_value[12];     /* the overlay: what a knob just did */
    int32_t ov_frac;                     /* 0..127, -1 no bar */
    uint32_t ov_until;
    uint8_t glo, glo_from;               /* GLO held: 1 not used yet, 2 it has picked a track; the screen it was pressed on */
    uint32_t glo_t;
    uint8_t arp_mode;                    /* what ARP pressed again turns on: the last one used */
    uint8_t glo_menu;                    /* GLO: SETTINGS may still open */
    uint8_t set, set_last;               /* SETTINGS: its page, and the knob turned last */
    uint8_t names;                       /* the tracks' names are shown, while SEL is held */
    uint32_t sel_t;
    uint8_t sel_used;                    /* SEL held: it has muted, so the names come at once */
    uint8_t knobbing;                    /* a K knob is being turned: its value is on the screen as well */
    uint8_t ov_row;                      /* the overlay is a row over the wave (SOUND) */
    uint8_t ov_sign;                     /* 1..3: with a time sign under the word */
} ui = {.steps = 1, .hold = -1, .seen_step = -1, .pick = -1, .clip_seen = -1, .arp_mode = 1};
static int keys_steps(void) { return ui.steps && ui.scr != SCR_ARP; }  /* on ARP the keys are notes */

/* ---------------------------------------------------------------- text --- */
static void str_cat(char *d, uint32_t size, const char *s)
{
    uint32_t n = 0, i;
    while (d[n])
        n++;
    for (i = 0; s[i] && n + 1u < size; i++)
        d[n++] = s[i];
    d[n] = 0;
}
static void int_str(int32_t v, char *b)
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do
        t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) && n < 11);
    if (v < 0)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
}
static void note_str(uint32_t note, char *b, uint32_t size)
{
    static const char *const N[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    char o[12];
    b[0] = 0;
    str_cat(b, size, N[note % 12u]);
    int_str((int32_t)(note / 12u) - 1, o);
    str_cat(b, size, o);
}

/* ------------------------------------------------------------- drawing --- */
static void text_l(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c) { cv_text(x, y, f, s, c); }
static void text_r(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(x - text_w(f, s), y, f, s, c);
}
static void text_c(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(x - text_w(f, s) / 2, y, f, s, c);
}
static void box(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)     /* round corners */
{
    static const uint8_t IN[4] = {4, 2, 1, 1};
    int32_t i;
    for (i = 0; i < 4; i++) {
        cv_rect(x + IN[i], y + i, w - 2 * IN[i], 1, c);
        cv_rect(x + IN[i], y + h - 1 - i, w - 2 * IN[i], 1, c);
    }
    cv_rect(x, y + 4, w, h - 8, c);
}
static void bar(int32_t x, int32_t y, int32_t w, int32_t h, int32_t v, uint16_t c)
{
    cv_rect(x, y, w, h, C_BAR);
    cv_rect(x, y, w * v / 127, h, c);
}

static const track_t *cur(void) { return &clip.tr[ui.track]; }
static const char *preset_name(const track_t *t) { return ENGINE[t->engine].preset[t->preset].name; }

#define ZONE_Y 42                        /* the picture's rows, up to the line of help */
#define ZONE_END 150
#define HOT_MS 1200u
static struct { int8_t i; uint8_t hot; uint32_t t, key; } tch = {.i = -1};       /* the knob turned last, on this page */
static uint8_t cards;                    /* this page has K1-K4 at its foot */
static uint32_t page_key(void) { return ui.scr | (uint32_t)ui.fx << 8 | (uint32_t)ui.page << 12 | (uint32_t)ui.set << 16 | (uint32_t)(ui.hold >= 0) << 20 | (uint32_t)cur()->engine << 24; }
static int32_t touched(void) { return tch.key == page_key() ? tch.i : -1; }
static int hot(int32_t i) { return tch.hot && touched() == i; }

static void pages(uint32_t at, uint32_t n)       /* which of a button's pages this is */
{
    uint32_t i;
    for (i = 0; i < n; i++)
        cv_rect(232 - 11 * (int32_t)(n - i) + 4, 16, 7, 7, i == at ? C_ACC : C_FREE);
}
static int punch_shown(void);
/* the top of every page. num: the track's number before it. right: a word there; npages: its marks instead */
static void draw_top(int num, const char *title, uint16_t c, const char *right, uint32_t at, uint32_t npages)
{
    char n[2] = {(char)('1' + ui.track), 0};
    int32_t x = num ? 44 : 8, room = 224 - (npages ? 44 : x) - 11 * (int32_t)npages;     /* (with marks: as wide with the number as without) */
    const felucca_font_t *f = text_w(&FONT_OL, title) <= room ? &FONT_OL : text_w(&FONT_OM, title) <= room ? &FONT_OM : &FONT_OS;
    if (num) {
        box(8, 3, 28, 29, cur()->mute ? C_BAR : C_ACC);
        text_c(22, 6, &FONT_OM, n, cur()->mute ? C_WHITE : C_ONACC);
    }
    text_l(x, f == &FONT_OL ? 3 : f == &FONT_OM ? 7 : 11, f, title, c);
    if (right) {
        room = 224 - x - text_w(f, title);
        if (text_w(&FONT_OM, right) <= room)
            text_r(232, 7, &FONT_OM, right, C_LAB);
        else
            text_r(232, 12, text_w(&FONT_OS, right) <= room ? &FONT_OS : &FONT_OT, right, C_LAB);
    } else if (npages) {
        pages(at, npages);
    }
}
static void draw_help(const char *t)     /* one line in plain words */
{
    if (cards)
        cv_rect(0, 167, 240, 1, C_FREE);
    text_l(8, cards ? 151 : 222, &FONT_OT, t, C_LAB);
}

/* ------------------------------------------------- the knobs' dials --- */
#define DIAL_R 14
static void dial(int32_t x, int32_t y, int32_t v, int two, uint16_t c)   /* v: 0..127 along three quarters of a turn; two: from the middle */
{
    static uint8_t map[2 * DIAL_R + 1][2 * DIAL_R + 1], made;    /* how far along each of its pixels lies, 1..129; 0: not of it */
    int32_t i, j, a = two && v > 64 ? 64 : two ? v : 0, b = two && v < 64 ? 64 : v;
    float w = 0.375f + 0.75f * (float)v / 127.0f, sx, sy;
    if (!made) {
        for (j = 0; j < 128 * 2; j++)
            for (i = 2 * (DIAL_R - 3) + 1; i <= 2 * DIAL_R; i++) {
                float u = 0.375f + 0.75f * (float)j / 255.0f, q = u + 0.25f, r = 0.5f * (float)i;
                float cx = r * fm_sin_turns(q - fm_floorf(q)), cy = r * fm_sin_turns(u - fm_floorf(u));
                map[DIAL_R + (int32_t)fm_floorf(cy + 0.5f)][DIAL_R + (int32_t)fm_floorf(cx + 0.5f)] = (uint8_t)(1 + j / 2);
            }
        made = 1;
    }
    for (j = 0; j <= 2 * DIAL_R; j++)
        for (i = 0; i <= 2 * DIAL_R; i++)
            if (map[j][i])
                cv_rect(x - DIAL_R + i, y - DIAL_R + j, 1, 1, map[j][i] - 1 >= a && map[j][i] - 1 <= b && (two || v) ? c : C_BAR);
    sy = fm_sin_turns(w - fm_floorf(w));         /* its needle */
    w += 0.25f;
    sx = fm_sin_turns(w - fm_floorf(w));
    for (i = 8; i <= 18; i++)
        cv_rect(x + (int32_t)fm_floorf(sx * 0.5f * (float)i + 0.5f), y + (int32_t)fm_floorf(sy * 0.5f * (float)i + 0.5f), 2, 2, C_WHITE);
}
#define CARD_X(i) (30 + 60 * (i))
static void card_label(int32_t i, const char *label, uint16_t lab)
{
    int32_t x = CARD_X(i);
    if (hot(i) && lab == C_LAB)
        lab = C_ACC;
    if (th.poster && lab == C_ACC) {     /* turned over: white on a colour is hard to read */
        cv_rect(x - 28, 169, 56, 18, C_WHITE);
        lab = C_BLACK;
    }
    text_c(x, 170, &FONT_OS, label, lab);
}
#define TWO_SIDED 0x100                  /* with frac: 64 is nothing */
static void draw_knob(int32_t i, const char *label, const char *value, int32_t frac, uint16_t lab)       /* a number */
{
    int32_t x = CARD_X(i);
    card_label(i, label, lab);
    dial(x, 202, frac & 0xFF, frac >> 8 & 1, hot(i) || lab == C_ACC ? C_ACC : C_STEEL);
    if (text_w(&FONT_OM, value) > 58)
        text_c(x, 220, &FONT_OS, value, C_WHITE);
    else
        text_c(x, 215, &FONT_OM, value, C_WHITE);
}
static const felucca_font_t *pick_f = &FONT_OM;  /* the boxes of a page all in one size: the large one if every name of theirs fits */
static void picks(const char *const *list, uint32_t n)
{
    while (list && n)
        if (text_w(&FONT_OM, list[--n]) > 54)
            pick_f = &FONT_OS;
}
static void draw_pick(int32_t i, const char *label, const char *value, int32_t at, int32_t n, uint16_t lab)      /* one of n names; n 0: no places */
{
    int32_t x = CARD_X(i), w = n > 1 ? (56 / n > 6 ? 56 / n : 6) : 0;
    card_label(i, label, lab);
    box(x - 28, 190, 56, 27, C_DEEP);
    text_c(x, pick_f == &FONT_OM ? 191 : 195, pick_f, value, C_WHITE);
    if (n > 1) {
        cv_rect(x - 28, 225, 56, 3, C_BAR);
        cv_rect(x - 28 + (56 - w) * at / (n - 1), 223, w, 7, hot(i) || lab == C_ACC ? C_ACC : C_STEEL);
    }
}
static void par_str(const param_t *k, uint32_t v, char *b, uint32_t size)      /* a value as it is read: a name or a number */
{
    b[0] = 0;
    if (k->list)
        str_cat(b, size, k->list[v < k->n ? v : k->n - 1u]);
    else
        int_str((int32_t)v, b);
}
static int32_t par_frac(const param_t *k, uint32_t v) { return (int32_t)(k->list ? v * 127u / (k->n - 1u) : v); }
static void draw_par(int32_t i, const param_t *k, uint32_t v, uint16_t lab)
{
    char t[12];
    par_str(k, v, t, sizeof t);
    if (k->list)
        draw_pick(i, k->name, t, (int32_t)v, k->n, lab);
    else
        draw_knob(i, k->name, t, (int32_t)v, lab);
}

/* a step's own values (locks): with a step held on SOUND or on the track's FX, K1-K4 are that step's alone */
static int lock_view(void) { return ui.hold >= 0 && (ui.scr == SCR_SOUND || (ui.scr == SCR_FX && !ui.fx)); }
static uint32_t steps_locked(void)       /* a bit a step on the keys that has values of its own */
{
    uint32_t i, m = 0;
    for (i = 0; i < NLOCKS; i++)
        if (LOCK_OF(clip.lock[i], ui.track) && clip.lock[i].b[1] >> 4 == ui.bar)
            m |= 1u << (clip.lock[i].b[1] & 15u);
    return m;
}
static int32_t own_value(uint32_t p)     /* the track's: 0..7 the engine's, 8 FILTER (signed), 9..11 the other effects */
{
    return p < NPAR ? cur()->p[p] : p == NPAR ? (int8_t)cur()->fx[0] : cur()->fx[p - NPAR];
}
static int32_t shown_value(uint32_t p, uint16_t *c)      /* and the held step's instead, its label then orange */
{
    int v = lock_view() && ui.hold_page ? lock_get(ui.track, (uint32_t)ui.hold, p) : -1;
    *c = v >= 0 ? C_ACC : C_LAB;
    return v < 0 ? own_value(p) : p == NPAR ? v - 64 : v;
}

static int32_t bars_of(void) { return (cur()->len + 15) / 16; }        /* the pages of sixteen the track has */

static void draw_knobs(uint32_t page)
{
    uint32_t i;
    for (i = 0; i < 4u; i++)
        picks(ENGINE[cur()->engine].k[page * 4u + i].list, ENGINE[cur()->engine].k[page * 4u + i].n);
    for (i = 0; i < 4u; i++) {
        uint32_t p = page * 4u + i;
        const param_t *k = &ENGINE[cur()->engine].k[p];
        uint16_t c;
        int32_t x;
        if (!k->name)
            continue;
        x = shown_value(p, &c);
        draw_par((int32_t)i, k, (uint32_t)x, c);
    }
}
/* the held step's own four, in the order of a 303 pattern sheet's rows */
static int32_t oct_base(void) { return 60 + 12 * cur()->oct; }     /* the C the middle octave starts at */
static int32_t step_oct(const step_t *st) { return (int32_t)(st->note / 12u) - oct_base() / 12; }
static void oct_str(int32_t o, char *b)
{
    b[0] = 0;
    if (o < -1 || o > 1) {               /* further off than a 303 goes */
        str_cat(b, 12, o > 0 ? "+" : "");
        int_str(o, b + (o > 0));
    } else {
        str_cat(b, 12, o < 0 ? "DOWN" : o ? "UP" : "MID");
    }
}
static const char *const STYLE[4] = {"ACC", "OFF", "SLIDE", "A+S"};
static const char *const STYLE_LONG[4] = {"ACCENT", "OFF", "SLIDE", "BOTH"};
static const uint8_t STYLE_FLAGS[4] = {ST_ACCENT, 0, ST_SLIDE, ST_ACCENT | ST_SLIDE};
static int32_t step_style(const step_t *st)
{
    int32_t i = 3;
    while (STYLE_FLAGS[i] != (st->flags & (ST_ACCENT | ST_SLIDE)))
        i--;
    return i;
}
static const char *const TIME[3] = {"NOTE", "TIE", "REST"};
static const uint8_t TIME_FLAGS[3] = {ST_TRIG, ST_TIE, 0};
static int32_t step_time(const step_t *st) { return st->flags & ST_TRIG ? 0 : st->flags & ST_TIE ? 1 : 2; }

static void disc(int32_t x, int32_t y, int32_t r, uint16_t c)
{
    int32_t i, w;
    for (i = -r; i <= r; i++) {
        for (w = r; w * w + i * i > r * r + r; w--)
            ;
        cv_rect(x - w, y + i, 2 * w + 1, 1, c);
    }
}
static void time_sign(int32_t x, int32_t y, int32_t r, int32_t k)   /* the sheet's signs: a note, a tie, a rest */
{
    if (k == 2) {
        cv_rect(x - r, y - r / 4, 2 * r + 1, r / 2, C_WHITE);
        return;
    }
    disc(x, y, r, C_WHITE);
    if (k)
        disc(x, y, r - (r > 20 ? 8 : 3), C_BLACK);
}

static uint32_t step_chance(const step_t *st) { return st->flags >> ST_CHANCE_AT; }
static void chance_str(uint32_t i, char *b, uint32_t size)
{
    int_str(CHANCE[i], b);
    str_cat(b, size, "%");
}

static void draw_step_knobs(void)
{
    static const char *const N[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    const step_t *st = &clip.st[ui.track][ui.hold];
    char v[12];
    draw_pick(0, "NOTE", N[st->note % 12u], st->note % 12u, 12, C_ACC);
    oct_str(step_oct(st), v);
    draw_pick(1, "OCT", v, clamp(step_oct(st), -1, 1) + 1, 3, C_ACC);
    draw_pick(2, "STYLE", STYLE[step_style(st)], step_style(st), 4, C_ACC);
    draw_pick(3, "TIME", "", step_time(st), 3, C_ACC);
    time_sign(CARD_X(3), 203, 9, step_time(st));
}

/* what moves while it plays */
#define STRIP_Y 42
#define STRIP_H 106
#define STEP_H 45                       /* a step, as drawn */
static void draw_steps(void)
{
    uint32_t locked = steps_locked();
    int32_t k, now = seq_step >= 0 ? seq_step % cur()->len : -1, n = bars_of(), first = 16 * ui.bar;
    uint16_t on = th.poster ? C_WHITE : C_ACC, sounds = th.poster ? C_ACC : C_WHITE;     /* a note: the track's colour; the one that sounds: white */
    for (k = 0; n > 1 && k < n; k++)     /* the track's bars: this one, and the one sounding */
        cv_rect(8 + 224 * k / n, 43, 224 / n - 4, 4, now >= 0 && now / 16 == k ? sounds : k == ui.bar ? on : C_FREE);
    for (k = 0; k < 16; k++) {
        int32_t s = first + k, x = 8 + (k % 8) * 28 + (k % 8 > 3 ? 4 : 0), y = 51 + (k / 8) * 50;
        const step_t *st = &clip.st[ui.track][s];
        int here = s == now;
        if (s >= cur()->len) {           /* past the end: no step */
            cv_rect(x + 9, y + 20, 6, 4, C_FREE);
            continue;
        }
        if (st->flags & ST_TRIG) {
            int32_t h = step_chance(st) ? clamp(STEP_H * CHANCE[step_chance(st)] / 100, 8, STEP_H) : STEP_H;
            if (h < STEP_H)                  /* only sometimes: as full as it is often */
                box(x, y, 24, STEP_H, C_DEEP);
            box(x, y + STEP_H - h, 24, h, here ? sounds : on);
            if (locked >> k & 1u)        /* values of its own: a notch */
                cv_rect(x + 6, y + 37, 12, 4, th.poster && here ? 0u : C_BLACK);
        } else {
            box(x, y, 24, STEP_H, here ? sounds : C_DEEP);
            if (here)
                box(x + 3, y + 3, 18, STEP_H - 6, C_DEEP);
            if (st->flags & ST_TIE) {    /* a tie: the sheet's ring */
                disc(x + 12, y + 22, 8, C_WHITE);
                disc(x + 12, y + 22, 5, C_DEEP);
            }
        }
        if (s == ui.hold) {              /* the step being edited: a dot in it */
            box(x + 4, y + 14, 16, 16, 0u);
            box(x + 7, y + 17, 10, 10, 0xFFFFu);
        }
    }
}
static void clip_name(uint32_t c, char *b)        /* b: 12 */
{
    char n[12];
    b[0] = 0;
    str_cat(b, 12, "CLIP ");
    int_str((int32_t)c + 1, n);
    str_cat(b, 12, n);
}

/* the engine's name lights up for a moment when its track sounds */
#define FLASH_MS 70u
static struct { uint32_t t; uint8_t seen, track, shown; } fl;
/* the big note in KEYS: the one that sounds, a step's, the arpeggiator's or a key's; in silence, the one its black key plays.
 * Taken once a frame, so both halves of the screen say the same */
static struct { uint8_t now, moved; } key_note;
static void key_note_tick(void)
{
    uint32_t t = ui.track, n;
    if (!want_play && loud[t] < 0.001f && !ui.keys)
        sung[t] = 0;
    n = sung[t] ? sung[t] : cur()->note;
    key_note.moved |= n != key_note.now;
    key_note.now = (uint8_t)n;
}
static int key_note_moved(void)          /* its rows alone */
{
    uint32_t m = key_note.moved;
    key_note.moved = 0;
    if (!m || ui.scr != SCR_PLAY || ui.steps || ui.names || ui.ov_until)
        return 0;
    draw_rows(ZONE_Y, ZONE_END - ZONE_Y);
    return 1;
}
static uint16_t flash_color(void) { return fl.shown ? 0xFFFFu : C_WHITE; }
static int flash_moved(void)
{
    uint32_t now = plat_ms();
    uint8_t was = fl.shown;
    if (ui.scr != SCR_PLAY || ui.hold >= 0 || ui.names || ui.ov_until || cur()->mute || fl.track != ui.track) {
        fl.shown = 0;
        fl.track = ui.track;
        fl.seen = hits[ui.track];
        return 0;
    }
    if (fl.seen != hits[ui.track]) {
        fl.seen = hits[ui.track];
        fl.t = now;
        fl.shown = 1;
    } else if (now - fl.t >= FLASH_MS) {
        fl.shown = 0;
    }
    if (fl.shown == was)
        return 0;
    if (ui.steps)
        draw_rows(0, 34);
    else
        draw_rows(ZONE_Y, ZONE_END - ZONE_Y);
    return 1;
}
/* ---------------------------------------------- one line a control --- */
typedef struct { const char *name, *line; } help_t;
static const char *help_in(const help_t *h, uint32_t n, const char *name)
{
    uint32_t i, k;
    for (i = 0; name && i < n; i++) {
        for (k = 0; name[k] && name[k] == h[i].name[k]; k++)
            ;
        if (name[k] == h[i].name[k])
            return h[i].line;
    }
    return 0;
}
#define HELP_IN(h, name) help_in(h, sizeof(h) / sizeof((h)[0]), name)
static const help_t H_SOUND[] = {
    {"TUNE", "HIGHER OR LOWER"}, {"DECAY", "HOW LONG IT RINGS"}, {"PUNCH", "HOW HARD IT HITS"}, {"DRIVE", "ROUGHER AND WARMER"},
    {"CLICK", "THE TICK WHERE IT BEGINS"}, {"SWEEP", "HOW FAR ITS PITCH FALLS"}, {"SNAP", "LESS DRUM, MORE RATTLE"},
    {"TONE", "DARKER OR BRIGHTER"}, {"CRACK", "A SHARPER START"}, {"ROOM", "ITS CLAPS FURTHER APART"}, {"WIDTH", "WIDER, LEFT TO RIGHT"},
    {"METAL", "MORE METAL, LESS NOISE"}, {"FM", "HARDER, LIKE A BELL"}, {"RATIO", "WHICH KIND OF BELL"}, {"NOISE", "ADDS NOISE"},
    {"FREQ", "THE FILTER: DARK TO BRIGHT"}, {"RESO", "THE FILTER SINGS WHERE IT CUTS"}, {"ENV", "BRIGHTER WHERE A NOTE BEGINS"},
    {"SHAPE", "THE FORM OF THE WAVE"}, {"SUB", "A DEEPER NOTE BELOW"}, {"ATK", "HOW SLOWLY A NOTE BEGINS"},
    {"DETUN", "OUT OF TUNE WITH ITSELF: THICKER"}, {"CHORD", "WHAT ONE KEY PLAYS"}, {"FEEDB", "ROUGHER, UP TO NOISE"},
    {"FOLD", "FOLDS THE WAVE: MORE EDGES"}, {"ACC", "HOW MUCH AN ACCENT DOES"}, {"WAVE", "SAW OR SQUARE"}, {"DIST", "DISTORTION"},
};
static const char *help_sound(uint32_t p, const char *none)
{
    const char *t = p < NPAR ? HELP_IN(H_SOUND, ENGINE[cur()->engine].k[p].name) : 0;
    return t ? t : none;
}

/* ------------------------------------------------------- the pages --- */
#define WAVE_Y 74
#define WAVE_H 74
static int16_t wave_px[NSCOPE];          /* the last wave taken, in rows from the middle */
static uint8_t wave_live;
static void draw_wave(void)
{
    int32_t x, was = wave_px[0], mid = WAVE_Y + WAVE_H / 2;
    cv_rect(8, mid, 224, 1, C_FREE);
    for (x = 0; x < (int32_t)NSCOPE; x++) {
        int32_t y = wave_px[x], a = y < was ? y : was, b = y < was ? was : y;
        cv_rect(8 + x, y < 0 ? mid + y : mid, 1, y < 0 ? -y : y, C_DEEP);
        cv_rect(8 + x, mid + a - 1, 1, b - a + 3, wave_live ? C_ACC : C_OFF);
        was = y;
    }
}
static void draw_play(void)
{
    char t[24], n[12] = "STEP ";
    cards = 1;
    if (!ui.steps) {
        draw_top(1, ENGINE[cur()->engine].name, C_WHITE, cur()->mute ? "MUTED" : "KEYS", 0, 0);
        note_str(key_note.now, t, sizeof t);
        text_c(120, 52, &FONT_OXX, t, flash_color());
        draw_help(help_sound((uint32_t)touched(), "SEQ: THE KEYS ARE STEPS AGAIN"));
        draw_knobs(0);
        return;
    }
    if (ui.hold >= 0 && ui.hold_page) {
        static const char *const H[4] = {"ITS NOTE. SELECT TURNS IT TOO", "THE SAME NOTE, LOWER OR HIGHER", "ACCENT: LOUDER. SLIDE: TO THE NEXT", "A NOTE, HELD FROM BEFORE, OR NONE"};
        char c[12];
        int_str(ui.hold + 1, t);
        str_cat(n, sizeof n, t);
        note_str(clip.st[ui.track][ui.hold].note, t, sizeof t);
        draw_top(1, n, C_WHITE, t, 0, 0);
        draw_steps();
        draw_step_knobs();
        t[0] = 0;
        if (clip.st[ui.track][ui.hold].flags & ST_TRIG) {        /* CHANCE: the ALGORITHM knob */
            chance_str(step_chance(&clip.st[ui.track][ui.hold]), c, sizeof c);
            str_cat(t, sizeof t, "ALGORITHM: CHANCE ");
            str_cat(t, sizeof t, c);
        }
        draw_help(touched() >= 0 ? H[touched()] : t);
        return;
    }
    if (ui.hold >= 0)
        note_str(clip.st[ui.track][ui.hold].note, t, sizeof t);
    else
        clip_name(clip_at, t);
    draw_top(1, ENGINE[cur()->engine].name, cur()->mute ? C_OFF : ui.hold < 0 ? flash_color() : C_WHITE, ui.hold < 0 && cur()->mute ? "MUTED" : t, 0, 0);
    draw_steps();
    draw_help(help_sound((uint32_t)touched(), "HOLD A KEY: THAT STEP'S KNOBS"));
    draw_knobs(0);
}

static void draw_sound(void)
{
    cards = 1;
    draw_top(1, "SOUND", C_WHITE, 0, ui.page, 2);
    if (ui.ov_until && ui.ov_row) {      /* the knob in hand, and the wave goes on below */
        text_l(8, 46, &FONT_OM, ui.ov_label, C_LAB);
        text_r(232, 42, &FONT_OL, ui.ov_value, C_HOT);
    } else {
        text_l(8, 46, &FONT_OM, ENGINE[cur()->engine].name, C_WHITE);
        text_r(232, 46, &FONT_OM, preset_name(cur()), C_LAB);
    }
    draw_wave();
    draw_help(help_sound(touched() < 0 ? NPAR : ui.page * 4u + (uint32_t)touched(), "EDIT AGAIN: ITS OTHER KNOBS"));
    draw_knobs(ui.page);
}
static uint8_t *fx_bytes(uint32_t page) { return page == 0u ? clip.tr[ui.track].fx : page == 1u ? clip.space : clip.mix; }
static void filter_str(int32_t f, char *b, uint32_t size)      /* LP: the highs go; HP: the lows go */
{
    char n[12];
    b[0] = 0;
    str_cat(b, size, f < 0 ? "LP" : f ? "HP" : "OFF");
    if (f) {
        int_str(f < 0 ? -f : f, n);
        str_cat(b, size, n);
    }
}
static void draw_curve(int32_t f)        /* what the filter lets through: lows on the left, highs on the right */
{
    int32_t x, y, was = -1;
    float at = fm_log2f(filter_hz((float)f / 63.0f) / 20.0f) * 23.0f;      /* 23 px an octave */
    for (x = 0; x < 224; x += 2) {
        float off = f < 0 ? (float)x - at : f ? at - (float)x : 0.0f;
        y = 56 + (off > 0.0f ? (int32_t)(off * 1.25f) : 0);
        y = y > 144 ? 144 : y;
        cv_rect(8 + x, y, 2, 146 - y, C_DEEP);
        if (was < 0)
            was = y;
        cv_rect(8 + x, y < was ? y : was, 2, (y < was ? was - y : y - was) + 3, C_WHITE);
        was = y;
    }
    if (f && at >= 0.0f && at < 223.0f)  /* where it cuts */
        cv_rect(8 + (int32_t)at, 46, 2, 100, C_ACC);
}
static void draw_sends(int32_t y, const char *name, uint32_t k)  /* how much each track sends */
{
    uint32_t t;
    text_l(8, y + 11, &FONT_OS, name, C_LAB);
    for (t = 0; t < NTRACKS; t++) {
        int32_t h = 42 * clip.tr[t].fx[k] / 127;
        cv_rect(88 + 18 * (int32_t)t, y, 14, 42, C_DEEP);
        cv_rect(88 + 18 * (int32_t)t, y + 42 - h, 14, h, t == ui.track ? C_ACC : C_STEEL);
        cv_rect(88 + 18 * (int32_t)t, y + 44, 14, 2, t == ui.track ? C_ACC : C_BLACK);
    }
}
static void draw_fx_knobs(void)
{
    const uint8_t *v = fx_bytes(ui.fx);
    char t[12];
    int32_t i;
    for (i = 0; i < 4; i++)
        picks(FX_PAR[ui.fx][i].list, FX_PAR[ui.fx][i].n);
    for (i = 0; i < 4; i++) {
        const param_t *k = &FX_PAR[ui.fx][i];
        int32_t f = k->n ? v[i] : (int8_t)v[i];
        uint16_t c = C_LAB;
        if (!k->name)
            continue;
        if (!ui.fx)
            f = shown_value(NPAR + (uint32_t)i, &c);
        if (k->n) {
            draw_par(i, k, (uint32_t)f, c);
        } else {                         /* two-sided: from the middle */
            filter_str(f, t, sizeof t);
            draw_knob(i, k->name, t, TWO_SIDED | (64 + f), c);
        }
    }
}

static const char *const SIDE_LAB[NSIDE] = {"THRES", "RATIO", "ATK", "REL"};
static int32_t side_frac(uint32_t i) { int32_t v = (int32_t)side_get(i), m = SIDE_MAX[i]; return (i == SIDE_THR ? m - v : v) * 127 / m; }
static void side_str(uint32_t i, char *b, uint32_t size)
{
    int32_t v = (int32_t)side_get(i);
    b[0] = 0;
    if (i == SIDE_RATIO)
        str_cat(b, size, SRATIO_NAME[v]);
    else if (i == SIDE_THR)
        int_str(-v, b);
    else {
        v = (int32_t)(side_ms(i, (uint32_t)v) + 0.5f);
        int_str(i == SIDE_REL ? (v + 5) / 10 * 10 : v, b);
    }
}
static void draw_side(void)              /* who pushes (S) and how far each of the others gives way */
{
    uint32_t t, src = clip.side[0];
    char s[12];
    draw_top(1, "SIDECHAIN", C_WHITE, 0, ui.fx, 5);
    for (t = 0; t < NTRACKS; t++) {
        int32_t x = 8 + (int32_t)t * 28 + (t > 3u ? 4 : 0), h = 70 * clip.duck[t] / 127;
        char n[2] = {(char)('1' + t), 0};
        if (t + 1u == src) {
            cv_rect(x, 47, 24, 70, C_ACC);
            text_c(x + 12, 70, &FONT_OM, "S", C_ONACC);
        } else {                         /* from the top: down is quieter */
            cv_rect(x, 47, 24, 70, C_DEEP);
            cv_rect(x, 47, 24, h, src ? C_STEEL : C_FREE);
        }
        if (t == ui.track)
            box(x, 122, 24, 22, C_ACC);
        text_c(x + 12, 124, &FONT_OS, n, t == ui.track ? C_ONACC : C_LAB);
    }
    draw_help(!touched() ? "THE TRACK THAT PUSHES: THE KICK" : touched() == 1 ? "HOW FAR THIS TRACK GIVES WAY" : "ONE TRACK PUSHES THE OTHERS DOWN");
    int_str((int32_t)src, s);
    draw_pick(0, "SRC", src ? s : "OFF", (int32_t)src, 9, C_LAB);
    int_str(clip.duck[ui.track], s);
    draw_knob(1, "AMT", src == ui.track + 1u ? "-" : s, src == ui.track + 1u ? 0 : clip.duck[ui.track], C_LAB);
}
#define METER_Y 48
#define METER_H 92
static int32_t meter_px(float db) { return clamp((int32_t)(176.0f * db / 60.0f), 0, 176); }
static void draw_side_how(void)          /* the source against THRES, and what is taken away: both move with the music */
{
    int32_t in = meter_px(side_in + 60.0f), at = meter_px(60.0f - (float)side_get(SIDE_THR)), i;
    char s[12];
    static const char *const H[NSIDE] = {"HOW LOUD THE SOURCE HAS TO BE", "HOW HARD IT PUSHES", "HOW FAST IT GOES DOWN", "HOW FAST IT COMES BACK"};
    draw_top(0, "SIDECHAIN", C_WHITE, 0, ui.fx, 5);
    draw_help(touched() < 0 ? "HOW IT PUSHES, FOR ALL OF THEM" : H[touched()]);
    if (!clip.side[0]) {
        text_c(120, 82, &FONT_OM, "NO SOURCE", C_LAB);
    } else {
        text_l(8, 59, &FONT_OS, "IN", C_LAB);
        cv_rect(56, 54, 176, 28, C_DEEP);
        cv_rect(56, 54, in, 28, C_STEEL);
        cv_rect(56 + clamp(at - 2, 0, 172), 49, 4, 38, C_ACC);
        text_l(8, 109, &FONT_OS, "CUT", C_LAB);
        cv_rect(56, 104, 176, 28, C_DEEP);
        cv_rect(56, 104, meter_px(side_cut), 28, C_ACC);
    }
    picks(SRATIO_NAME, NSRATIO);
    for (i = 0; i < (int32_t)NSIDE; i++) {
        side_str((uint32_t)i, s, sizeof s);
        if (i == (int32_t)SIDE_RATIO)
            draw_pick(i, SIDE_LAB[i], s, (int32_t)side_get(SIDE_RATIO), SIDE_MAX[SIDE_RATIO] + 1, C_LAB);
        else
            draw_knob(i, SIDE_LAB[i], s, side_frac((uint32_t)i), C_LAB);
    }
}
static float lfo_px(void);
static int mod_dot_moved(void);
/* the pictures that move by themselves: SOUND's wave, the point on LFO and ENV, and ARP's note. At most every 50 ms */
static int picture_moved(void)
{
    static uint32_t t;
    static int32_t arp_was;
    uint32_t now = plat_ms(), i, held;
    if (ui.names || punch_shown() || now - t < 50u || (ui.ov_until && !(ui.ov_row && ui.scr == SCR_SOUND)) || (lock_view() && ui.hold_page))
        return 0;
    t = now;
    if (ui.scr == SCR_SOUND) {
        uint8_t live = loud[ui.track] > 0.001f;
        int32_t top = 0;
        if (live == wave_live && !(live && scope_full))
            return 0;
        if (live && scope_full) {
            for (i = 0; i < NSCOPE; i++) {
                wave_px[i] = scope[i];
                top = wave_px[i] > top ? wave_px[i] : -wave_px[i] > top ? -wave_px[i] : top;
            }
            scope_full = 0;
            top = top > 1200 ? top : 1200;       /* as tall as there is room; a faint one stays small */
            for (i = 0; i < NSCOPE; i++)
                wave_px[i] = (int16_t)(-(WAVE_H / 2 - 2) * wave_px[i] / top);
        }
        wave_live = live;
        draw_rows(WAVE_Y, WAVE_H);
        return 1;
    }
    if (ui.scr == SCR_LFO || ui.scr == SCR_ENV) {
        if (!mod_dot_moved())
            return 0;
    } else if (ui.scr == SCR_ARP) {
        int32_t at = cur()->arp[1] ? arp_where(ui.track, &held) : -1;
        if (at == arp_was)
            return 0;
        arp_was = at;
    } else {
        return 0;
    }
    draw_rows(ZONE_Y, ZONE_END - ZONE_Y);
    return 1;
}
static int meter_moved(void)             /* its strip is to be drawn again: at most every 50 ms */
{
    static uint32_t t;
    static int32_t was;
    int32_t now = meter_px(side_in + 60.0f) << 8 | meter_px(side_cut);
    if (ui.scr != SCR_FX || ui.fx != 4u || !clip.side[0] || ui.ov_until || plat_ms() - t < 50u || now == was)
        return 0;
    t = plat_ms();
    was = now;
    return 1;
}

static void overlay(const char *label, const char *value, int32_t frac);
static void fx_changed(void);
static void warn(const char *a, const char *b)     /* said also when values are not (SETTINGS, POPUP) */
{
    ui.knobbing = 0;
    overlay(a, b, -1);
}
static void side_knob(uint32_t i, int32_t d)
{
    char t[24];
    if (i > 1u)
        return;
    if (i == 1u && clip.side[0] == ui.track + 1u) {
        warn("THIS IS THE", "SOURCE");
        return;
    }
    if (i == 0u)
        clip.side[0] = (uint8_t)clamp(clip.side[0] + (d > 0 ? 1 : -1), 0, NTRACKS);
    else
        clip.duck[ui.track] = (uint8_t)clamp(clip.duck[ui.track] + d, 0, 127);
    int_str(i ? clip.duck[ui.track] : clip.side[0], t);
    if (i == 0u && clip.side[0]) {
        str_cat(t, sizeof t, " ");
        str_cat(t, sizeof t, ENGINE[clip.tr[clip.side[0] - 1u].engine].name);
    }
    overlay(i ? "AMOUNT" : "SOURCE", i || clip.side[0] ? t : "OFF", i ? clip.duck[ui.track] : -1);
    fx_changed();
}
static void side_how_knob(uint32_t i, int32_t d)
{
    static const char *const NAME[NSIDE] = {"THRESHOLD", "RATIO", "ATTACK", "RELEASE"};
    char t[24];
    d = i == SIDE_RATIO ? (d > 0 ? 1 : -1) : i == SIDE_THR ? -d : d;
    side_set(i, (uint32_t)clamp((int32_t)side_get(i) + d, 0, SIDE_MAX[i]));
    side_str(i, t, sizeof t);
    if (i != SIDE_RATIO)
        str_cat(t, sizeof t, i == SIDE_THR ? " DB" : " MS");
    overlay(NAME[i], t, side_frac(i));
    fx_changed();
}

static void draw_fx(void)
{
    static const char *const TITLE[3] = {"FX", "SPACE", "MASTER"}, *const H[3][5] = {
        {"LEFT: ONLY LOWS. RIGHT: ONLY HIGHS", "ROUGHER AND WARMER", "HOW MUCH GOES TO THE ECHO", "HOW MUCH GOES TO THE ROOM", "FX AGAIN: THE ONES ALL SHARE"},
        {"TIME BETWEEN ECHOES", "HOW MANY ECHOES", "HOW BIG THE ROOM IS", "DARKER OR BRIGHTER", "WHAT EACH TRACK SENDS THERE"},
        {"LEFT: ONLY LOWS. RIGHT: ONLY HIGHS", "ROUGHER AND WARMER", "TOGETHER: LOUDER AND TIGHTER", "", "THE WHOLE MIX, ALL AT ONCE"}};
    const uint8_t *v = fx_bytes(ui.fx);
    cards = 1;
    if (ui.fx == 3u) {
        draw_side();
        return;
    }
    if (ui.fx == 4u) {
        draw_side_how();
        return;
    }
    draw_top(ui.fx == 0u, TITLE[ui.fx], C_WHITE, 0, ui.fx, 5);
    draw_help(H[ui.fx][touched() < 0 ? 4 : touched()]);
    if (ui.fx == 1u) {
        draw_sends(47, "DELAY", 2);
        draw_sends(100, "REVERB", 3);
    } else {
        draw_curve((int8_t)v[0]);
    }
    draw_fx_knobs();
}

/* LFO and ENV: the same four knobs' places, K3 DEPTH and K4 DEST in both */
static int mod_scr(void) { return ui.scr == SCR_LFO || ui.scr == SCR_ENV; }
static uint8_t *mod_bytes(void) { return ui.scr == SCR_LFO ? clip.tr[ui.track].lfo : clip.tr[ui.track].env; }
static uint32_t mod_off(uint32_t i) { return i == (ui.scr == SCR_LFO ? 0u : 1u); }       /* saved + 1: 0 is "never set" */
static int32_t mod_get(uint32_t i)
{
    uint32_t v = mod_bytes()[i];
    if (i == 2u)
        return (int8_t)v;
    return !mod_off(i) ? (int32_t)v : v ? (int32_t)v - 1 : i ? 64 : 4;
}
static const uint8_t DEST[] = {M_PITCH, M_VOL, M_PAN, M_FILTER, 0, 1, 2, 3, 4, 5, 6, 7, M_DELAY, M_VERB};
#define NDEST ((int32_t)sizeof DEST)
static const char *dest_name(uint32_t d)
{
    static const char *const N[NMOD - 8] = {"FILTER", "", "DELAY", "VERB", "PITCH", "VOL", "PAN"};
    return d < NPAR ? ENGINE[cur()->engine].k[d].name : N[d - 8u];
}
static int32_t dest_at(void)             /* its place in DEST */
{
    uint32_t d = mod_dest(cur(), mod_bytes()[3]);
    int32_t i = 0;
    while (DEST[i] != d)
        i++;
    return i;
}
static void sign_str(int32_t v, char *b)
{
    b[0] = '+';
    int_str(v, b + (v > 0));
}
static void overlay(const char *label, const char *value, int32_t frac);
static float lfo_px(void) { return cur()->lfo[1] == 4u ? 28.0f : 112.0f; }       /* a turn's width */
static struct { int32_t x, y; } mod_dot = {-1, 0};
static int mod_dot_moved(void)           /* once a frame */
{
    int32_t wx = mod_dot.x, wy = mod_dot.y, d = mod_get(2);
    mod_dot.x = -1;
    if (d && ui.scr == SCR_LFO) {
        float at = lfo_where(ui.track), n = 224.0f / lfo_px(), f = at - (float)(uint32_t)at;
        mod_dot.x = (int32_t)(224.0f * (at / n - fm_floorf(at / n)));
        mod_dot.y = 96 - (int32_t)(48.0f * lfo_at(cur()->lfo[1], f, (uint32_t)at + 97u * ui.track) * (float)d / 63.0f);
    } else if (d) {
        int rising;
        float e = env_where(ui.track, &rising), a = 80.0f * (float)mod_get(0) / 127.0f;
        if (e > 0.01f) {
            mod_dot.x = clamp((int32_t)(rising ? a * e : a - (6.0f + 60.0f * (float)mod_get(1) / 127.0f) * 0.6931f * fm_log2f(e)), 0, 223);
            mod_dot.y = 144 - (int32_t)(95.0f * e);
        }
    }
    return mod_dot.x != wx || (wx >= 0 && mod_dot.y != wy);
}
static void draw_mod(void)
{
    static const char *const H[2][5] = {
        {"HOW FAST IT MOVES", "THE FORM OF THE MOVEMENT", "HOW FAR, UP OR DOWN", "WHAT IT MOVES", "MOVES A KNOB BY ITSELF"},
        {"HOW SLOWLY IT GOES UP", "HOW SLOWLY IT COMES BACK", "HOW FAR, UP OR DOWN", "WHAT IT MOVES", "MOVES A KNOB WITH EVERY NOTE"}};
    const param_t *q = MOD_PAR[ui.scr == SCR_ENV];
    int lfo = ui.scr == SCR_LFO;
    char t[12];
    int32_t i, x, y, was = -1, d = mod_get(2);
    uint32_t from = cur()->lfo[1] == 4u && d ? (uint32_t)lfo_where(ui.track) / 8u * 8u : 0u;
    cards = 1;
    draw_top(1, lfo ? "LFO" : "ENV", C_WHITE, 0, 0, 0);
    draw_help(H[!lfo][touched() < 0 ? 4 : touched()]);
    for (x = 0; x < 224; x += 2) {       /* its shape: two turns (RAND: eight), or the rise and the fall */
        if (lfo) {
            float p = (float)x / lfo_px(), v = lfo_at(cur()->lfo[1], p - (float)(int32_t)p, (uint32_t)p + from + 97u * ui.track);
            y = 95 - (int32_t)(48.0f * v);      /* as it is; and the line, as far as DEPTH lets it go */
            cv_rect(8 + x, y < 96 ? y : 96, 2, y < 96 ? 96 - y : y - 96, C_DEEP);
            y = 95 - (int32_t)(48.0f * v * (float)d / 63.0f);
        } else {
            float a = 80.0f * (float)mod_get(0) / 127.0f, e = (float)x < a ? (float)x / a
                      : fm_expf(-((float)x - a) / (6.0f + 60.0f * (float)mod_get(1) / 127.0f));
            y = 143 - (int32_t)(95.0f * e);
            cv_rect(8 + x, y, 2, 146 - y, C_DEEP);
        }
        if (was < 0)
            was = lfo ? y : 143;
        cv_rect(8 + x, y < was ? y : was, 2, (y < was ? was - y : y - was) + 3, d ? C_WHITE : C_OFF);
        was = y;
    }
    if (mod_dot.x >= 0)                  /* where it is now */
        disc(8 + mod_dot.x, mod_dot.y, 4, C_ACC);
    pick_f = &FONT_OS;                   /* (DEST) */
    for (i = 0; i < 2; i++)
        draw_par(i, &q[i], (uint32_t)mod_get((uint32_t)i), C_LAB);
    sign_str(d, t);
    draw_knob(2, "DEPTH", t, TWO_SIDED | (64 + d), C_LAB);
    draw_pick(3, "DEST", dest_name(DEST[dest_at()]), 0, 0, C_LAB);
}
static void mod_knob(uint32_t i, int32_t d)
{
    const param_t *q = &MOD_PAR[ui.scr == SCR_ENV][i < 3u ? i : 0u];
    uint8_t *b = mod_bytes();
    char t[12];
    int32_t v;
    if (i == 3u) {                       /* only what this engine has */
        for (v = dest_at() + (d > 0 ? 1 : -1); v >= 0 && v < NDEST; v += d > 0 ? 1 : -1)
            if (mod_dest(cur(), DEST[v] + 1u) == DEST[v]) {
                b[3] = (uint8_t)(DEST[v] + 1u);
                break;
            }
        overlay("DEST", dest_name(DEST[dest_at()]), -1);
        return;
    }
    v = mod_get(i);
    if (i == 2u) {
        int32_t was = v;
        v = clamp(v + d, -63, 63);
        if ((was < 0 && v > 0) || (was > 0 && v < 0))
            v = 0;                       /* a fast turn stops at nothing */
        b[2] = (uint8_t)v;
        sign_str(v, t);
        overlay(q->name, t, (v + 63) * 127 / 126);
        return;
    }
    v = clamp(v + (q->list ? (d > 0 ? 1 : -1) : d), 0, q->n - 1);
    b[i] = (uint8_t)((uint32_t)v + mod_off(i));
    par_str(q, (uint32_t)v, t, sizeof t);
    overlay(q->name, t, par_frac(q, (uint32_t)v));
}

static int32_t arp_get(uint32_t i)
{
    uint32_t v = cur()->arp[i];
    return i == 0u ? (v ? (int32_t)v - 1 : 3) : i == 3u ? (v ? (int32_t)v - 1 : 64) : (int32_t)v;
}
static void draw_arp(void)               /* the order it plays three notes in, over its octaves; as long as GATE says */
{
    static const char *const H[5] = {"HOW FAST, WITH THE TEMPO", "THE ORDER OF THE NOTES", "HOW MANY OCTAVES IT CLIMBS", "HOW LONG EACH NOTE LASTS", "ARP AGAIN: ON OR OFF"};
    uint32_t i, held = 0, n, mode = (uint32_t)arp_get(1), from;
    int32_t at = arp_where(ui.track, &held);
    n = (held && mode ? held : 3u) * (uint32_t)(arp_get(2) + 1);         /* the notes held, or three */
    at = mode ? at : -1;
    from = at >= 0 ? (uint32_t)at / 16u * 16u : 0u;
    cards = 1;
    draw_top(1, "ARP", C_WHITE, mode ? "ON" : "OFF", 0, 0);
    draw_help(H[touched() < 0 ? 4 : touched()]);
    for (i = 0; i < 16u; i++) {
        int32_t x = 8 + 14 * (int32_t)i, now = (int32_t)(from + i) == at;
        cv_rect(x, 46, 13, 100, now ? C_BAR : C_DEEP);
        cv_rect(x, 139 - (n > 1u ? 92 * (int32_t)arp_pick(mode, from + i, n) / (int32_t)(n - 1u) : 46), 2 + arp_get(3) * 11 / 127, 6, now ? C_ACC : mode ? C_WHITE : C_OFF);
    }
    for (i = 0; i < 4u; i++)
        picks(ARP_PAR[i].list, ARP_PAR[i].n);
    for (i = 0; i < 4u; i++)
        draw_par((int32_t)i, &ARP_PAR[i], (uint32_t)arp_get(i), C_LAB);
}
static void arp_knob(uint32_t i, int32_t d)
{
    const param_t *q = &ARP_PAR[i];
    int32_t v = clamp(arp_get(i) + (q->list ? (d > 0 ? 1 : -1) : d), 0, q->n - 1);
    char t[12];
    clip.tr[ui.track].arp[i] = (uint8_t)(v + (i == 0u || i == 3u));
    if (i == 1u && v)
        ui.arp_mode = (uint8_t)v;
    par_str(q, (uint32_t)v, t, sizeof t);
    overlay(q->name, t, par_frac(q, (uint32_t)v));
}
#define BAR_Y 226
#define BAR_H 6
#define CLEAR_N 24                       /* how far CLEAR turns before it does */
static int32_t bpm_now(void) { return (int32_t)(tempo_now() + 0.5f); }
static void draw_clips(void)             /* the sixteen, as the white keys lie */
{
    char t[12];
    int32_t k, next = clip_next, now = seq_step;
    int page = ui.pick >= 0 && ui.clip_page;
    cards = 1;
    if (page) {
        clip_name((uint32_t)ui.pick, t);
    } else {
        int_str(bpm_now(), t);
        str_cat(t, sizeof t, " BPM");
    }
    draw_top(0, page ? t : "CLIPS", C_WHITE, page ? 0 : t, 0, page ? 0 : 0);
    draw_help(!page ? "HOLD A CLIP: COPY OR CLEAR" : clips[ui.pick].empty ? "NOTHING IN IT YET" : "PRESS A FREE KEY: A COPY GOES THERE");
    for (k = 0; k < 16; k++) {
        int32_t x = 8 + (k % 8) * 28 + (k % 8 > 3 ? 4 : 0), y = 46 + (k / 8) * 52;
        int here = k == clip_at, full = !clips[k].empty;
        box(x, y, 24, 44, here ? C_ACC : full ? (th.poster ? C_WHITE : clip_color((uint32_t)k)) : C_DEEP);
        if (here && !th.poster)          /* the one that plays: white, whatever its colour */
            box(x, y, 24, 44, C_WHITE);
        int_str(k + 1, t);
        text_c(x + 12, y + 13, &FONT_OS, t, !full ? C_LAB : here ? C_ONACC : th.poster ? clip_color((uint32_t)k) : C_BLACK);
        if (k == next || (page && k == ui.pick))         /* chosen: underlined */
            cv_rect(x, y + 46, 24, 4, C_HOT);
    }
    if (page) {
        if (!clips[ui.pick].empty)
            draw_knob(3, "CLEAR", "", ui.clip_clear * 127 / CLEAR_N, C_LAB);
        return;
    }
    text_l(8, 170, &FONT_OS, want_play ? "PLAYING" : "STOPPED", C_LAB);
    int_str(clip_at + 1, t);
    text_l(8, 189, &FONT_OL, t, C_WHITE);
    if (next >= 0) {
        text_r(232, 170, &FONT_OS, "NEXT", C_HOT);
        int_str(next + 1, t);
        text_r(232, 189, &FONT_OL, t, C_HOT);
    }
    cv_rect(8, BAR_Y, 224, BAR_H, C_BAR);        /* the way to the next bar */
    if (now >= 0)
        cv_rect(8, BAR_Y, 14 * (now % 16 + 1), BAR_H, C_ACC);
}

static void draw_song(void)              /* three parts of it: the chosen one filled, the number of the one playing lit */
{
    static const char *const H[5] = {"WHICH PART YOU CHANGE", "THE CLIP IT PLAYS", "HOW MANY TIMES IT PLAYS", "TURN IT ALL THE WAY: IT GOES", "A KEY ADDS ITS CLIP. PLAY: THE SONG"};
    char t[16];
    int32_t i, bars = 0, n = song.n, top;
    for (i = 0; i < n; i++)
        bars += song.part[i].times * (int32_t)clip_bars(&clips[song.part[i].which]);
    int_str(bars, t);
    str_cat(t, sizeof t, bars == 1 ? " BAR" : " BARS");
    cards = n != 0;
    draw_top(0, "SONG", C_WHITE, n ? t : 0, 0, 0);
    if (!n) {
        text_c(120, 84, &FONT_OM, "PRESS A KEY", C_WHITE);
        text_c(120, 116, &FONT_OM, "TO ADD A CLIP", C_WHITE);
        return;
    }
    draw_help(H[touched() < 0 ? 4 : touched()]);
    top = clamp((int32_t)ui.part - 1, 0, n > 3 ? n - 3 : 0);
    for (i = top; i < n && i < top + 3; i++) {
        int32_t y = 45 + 35 * (i - top);
        int on = i == ui.part, here = song_on && i == song_part;
        uint16_t own = clip_color(song.part[i].which), c = th.poster ? (on ? own : C_WHITE) : on ? C_BLACK : own;
        if (on)
            box(48, y, 184, 33, th.poster ? C_WHITE : own);
        if (here)
            box(8, y, 34, 33, C_ACC);
        int_str(i + 1, t);
        text_c(25, y + 5, &FONT_OM, t, here ? C_ONACC : C_LAB);
        clip_name(song.part[i].which, t);
        text_l(58, y + 5, &FONT_OM, t, c);
        t[0] = 0;
        if (here) {                      /* 2/4: the second time of four */
            int_str(song_time + 1, t);
            str_cat(t, sizeof t, "/");
        } else {
            str_cat(t, sizeof t, "X");
        }
        {
            char m[12];
            int_str(song.part[i].times, m);
            str_cat(t, sizeof t, m);
        }
        text_r(222, y + 5, &FONT_OM, t, c);
    }
    int_str(ui.part + 1, t);
    draw_knob(0, "PART", t, n > 1 ? ui.part * 127 / (n - 1) : 127, C_LAB);
    int_str(song.part[ui.part].which + 1, t);
    draw_pick(1, "CLIP", t, song.part[ui.part].which, NCLIPS, C_LAB);
    int_str(song.part[ui.part].times, t);
    draw_knob(2, "TIMES", t, (song.part[ui.part].times - 1) * 127 / ((int32_t)MAXTIMES - 1), C_LAB);
    draw_knob(3, "CLEAR", "", ui.clip_clear * 127 / CLEAR_N, C_LAB);
}

#define VU_Y 45                          /* the mixer's bars: rows 45..126 */
#define VU_H 82
static float vu[NTRACKS];                /* each track's level now, in rows: up at once, down a full bar in 0.7 s */
static int32_t vu_px(uint32_t t) { return clip.tr[t].mute ? 0 : clamp((int32_t)vu[t], 0, VU_H); }
static int vu_moved(void)                /* the rows that changed are drawn again: at most every 40 ms */
{
    static uint32_t t0;
    uint32_t now = plat_ms(), t;
    int32_t top = 0, low = VU_H;
    float fall = (float)(now - t0) * ((float)VU_H / 700.0f);
    if (ui.scr != SCR_MIX || ui.names || ui.ov_until || now - t0 < 40u)
        return 0;
    t0 = now;
    for (t = 0; t < NTRACKS; t++) {
        float l = loud[t], v = l > 0.0056f ? (float)VU_H * (1.0f + 6.0206f / 45.0f * fm_log2f(l)) : 0.0f;    /* 45 dB */
        int32_t was = vu_px(t), px;
        vu[t] = v > vu[t] - fall ? v : vu[t] - fall;
        vu[t] = fm_clampf(vu[t], 0.0f, (float)VU_H);
        px = vu_px(t);
        if (px != was) {
            top = px > top ? px : top, top = was > top ? was : top;
            low = px < low ? px : low, low = was < low ? was : low;
        }
    }
    if (top <= low)
        return 0;
    draw_rows(VU_Y + VU_H - top, top - low);
    return 1;
}
static void draw_mix(void)               /* eight tracks: how loud each is now, and its fader, a line across; K1-K4 move the
                                          * four with the brighter numbers */
{
    uint32_t t, bank = ui.track / 4u;
    cards = 1;
    draw_top(0, "MIX", C_WHITE, bank ? "5-8" : "1-4", 0, 0);
    draw_help(ui.glo == 1u && ui.glo_menu ? "KEEP HOLDING: SETTINGS" : "SELECT: THE OTHER FOUR. GLO: TEMPO");
    for (t = 0; t < NTRACKS; t++) {
        const track_t *k = &clip.tr[t];
        int32_t x = 8 + (int32_t)t * 28 + (t > 3u ? 4 : 0), h = VU_H * k->level / 127;
        char n[12];
        cv_rect(x, VU_Y, 24, VU_H, th.poster ? C_WHITE : C_DEEP);        /* black, for the tracks' colours */
        if (k->mute) {
            text_c(x + 12, VU_Y + 29, &FONT_OM, "M", 0xFFFFu);
        } else {
            cv_rect(x, VU_Y + VU_H - h, 24, h, shade(track_color(t), 13));
            cv_rect(x, VU_Y + VU_H - vu_px(t), 24, vu_px(t), track_color(t));
            cv_rect(x, VU_Y + clamp(VU_H - h, 0, VU_H - 4), 24, 4, t / 4u == bank ? 0xFFFFu : RGB(150, 166, 180));
        }
        n[0] = (char)('1' + t);
        n[1] = 0;
        if (t == ui.track)
            box(x, 129, 24, 19, C_ACC);
        text_c(x + 12, 131, &FONT_OS, n, t == ui.track ? C_ONACC : t / 4u == bank ? C_WHITE : C_LAB);
        if (t / 4u == bank) {
            int_str(k->level, n);
            draw_knob((int32_t)(t % 4u), ENGINE[k->engine].name, n, k->level, C_LAB);
        }
    }
}
static int32_t all_len(void)             /* every track's length, 0 if they differ */
{
    uint32_t t;
    for (t = 1; t < NTRACKS; t++)
        if (clip.tr[t].len != clip.tr[0].len)
            return 0;
    return clip.tr[0].len;
}
static void draw_tempo(void)
{
    int ext = sync_state() == 2;
    char t[12];
    int32_t n = all_len();
    static const char *const H[5] = {"BEATS A MINUTE", "EVERY SECOND STEP LATE: GROOVE", "HOW LONG THIS TRACK IS", "HOW LONG ALL THE TRACKS ARE", "FOR ALL. STEPS: THIS TRACK ONLY"};
    cards = 1;
    draw_top(1, "TEMPO", C_WHITE, 0, 0, 0);
    draw_help(ext && touched() <= 0 ? "ANOTHER MACHINE SETS IT, BY MIDI" : H[touched() < 0 ? 4 : touched()]);
    int_str(bpm_now(), t);
    text_c(120, 52, &FONT_OXX, t, C_WHITE);
    draw_knob(0, "BPM", ext ? "MIDI" : t, clamp((bpm_now() - 40) * 127 / 200, 0, 127), C_LAB);
    int_str(50 + clip.swing, t);
    draw_knob(1, "SWING", t, clip.swing * 127 / 25, C_LAB);
    int_str(cur()->len, t);
    draw_knob(2, "STEPS", t, cur()->len * 127 / 64, C_LAB);
    int_str(n, t);
    draw_knob(3, "ALL", n ? t : "-", n * 127 / 64, C_LAB);
}

static uint32_t load_peak;               /* the highest load seen since PLAY */

static void draw_info(void)              /* the render's load, its peak, and the blocks that came late */
{
    char t[12];
    text_l(8, 62, &FONT_OS, plat_cpu2_on() ? "CPU, 2 CORES" : "CPU, 1 CORE", C_LAB);
    int_str((int32_t)plat_cpu_pct(), t);
    str_cat(t, sizeof t, "%");
    text_r(232, 56, &FONT_OM, t, C_WHITE);
    text_l(8, 103, &FONT_OS, "PEAK", C_LAB);
    int_str((int32_t)load_peak, t);
    str_cat(t, sizeof t, "%");
    text_r(232, 97, &FONT_OM, t, C_WHITE);
    text_l(8, 144, &FONT_OS, "DROPOUTS", C_LAB);
    int_str((int32_t)plat_xruns(), t);
    text_r(232, 138, &FONT_OM, t, C_WHITE);
    bar(8, 186, 224, 6, clamp((int32_t)plat_cpu_pct() * 127 / 100, 0, 127), C_WHITE);
}

static void draw_overlay(void)           /* what a knob just did, large, where the page's picture was */
{
    int32_t end = cards ? ZONE_END : 214, y;
    const felucca_font_t *f = text_w(&FONT_OH, ui.ov_value) <= 224 ? &FONT_OH : text_w(&FONT_OX, ui.ov_value) <= 224 ? &FONT_OX : &FONT_OL;
    const char *s;
    for (s = ui.ov_value; *s; s++)       /* (the signs that the big face lacks) */
        if (f == &FONT_OH && *s != ' ' && !FONT_OH.adv[*s - 32])
            f = &FONT_OX;
    cv_rect(0, ZONE_Y - 2, 240, (cards ? 166 : 240) - ZONE_Y + 2, C_BLACK);
    y = (ZONE_Y + 20 + end - f->h) / 2 + (cards ? 2 : -12);
    text_c(120, cards ? 46 : y - 36, &FONT_OM, ui.ov_label, C_LAB);
    text_c(120, y + (cards ? 5 : 0), f, ui.ov_value, C_HOT);
    if (ui.ov_sign)
        time_sign(208, 112, 14, ui.ov_sign - 1);
}

static void draw_locks(void)             /* the held step, and the values it has for itself */
{
    char t[12], n[12] = "STEP ";
    int_str(ui.hold + 1, t);
    str_cat(n, sizeof n, t);
    cards = 1;
    draw_top(1, n, C_WHITE, ui.scr == SCR_FX ? "FX" : ui.page ? "2/2" : "1/2", 0, 0);
    draw_help("ONLY THIS STEP SOUNDS LIKE THIS");
    draw_steps();
    if (ui.scr == SCR_FX)
        draw_fx_knobs();
    else
        draw_knobs(ui.page);
}

static void draw_names(void)             /* SEL held: every track by name, where its key mutes it */
{
    uint32_t t;
    for (t = 0; t < NTRACKS; t++) {
        const track_t *k = &clip.tr[t];
        int32_t x = t < 4u ? 8 : 126, y = 4 + 59 * (int32_t)(t % 4u);
        char n[2] = {(char)('1' + t), 0};
        int on = t == ui.track;
        box(x, y + 6, 26, 42, on ? C_ACC : C_DEEP);
        text_c(x + 13, y + 15, &FONT_OM, n, on ? C_ONACC : C_WHITE);
        text_l(x + 34, y + 4, &FONT_OM, ENGINE[k->engine].name, k->mute ? C_OFF : C_WHITE);
        text_l(x + 34, y + 30, &FONT_OS, k->mute ? "MUTED" : preset_name(k), C_LAB);
    }
}
static void draw_settings(void);
static void draw_punch(void);
static int punch_shown(void);
static uint16_t punch_color(void);
static void draw_punch_octopus(void);
static void punch_dance(void);
static void draw_project(void);
static void draw_rows(int32_t y, int32_t h);

static void draw_page(void)
{
    cards = 0;
    pick_f = &FONT_OM;
    if (punch_shown())
        draw_punch();
    else if (lock_view() && ui.hold_page)
        draw_locks();
    else if (ui.scr == SCR_PLAY)
        draw_play();
    else if (ui.scr == SCR_SOUND)
        draw_sound();
    else if (ui.scr == SCR_FX)
        draw_fx();
    else if (mod_scr())
        draw_mod();
    else if (ui.scr == SCR_ARP)
        draw_arp();
    else if (ui.scr == SCR_CLIPS)
        draw_clips();
    else if (ui.scr == SCR_SONG)
        draw_song();
    else if (ui.scr == SCR_MIX)
        draw_mix();
    else if (ui.scr == SCR_TEMPO)
        draw_tempo();
    else if (ui.scr == SCR_PROJ)
        draw_project();
    else
        draw_settings();
}
static void draw_screen(void)
{
    if (ui.names) {
        draw_names();
        return;
    }
    draw_page();
    if (ui.ov_until && !(ui.ov_row && ui.scr == SCR_SOUND))
        draw_overlay();
}

static uint16_t clip_color(uint32_t c) { return set_v[SET_COLOR] == 8u ? COLOR[c % 8u] : 0xFFFFu; }     /* CLIPS and SONG */
static uint16_t shade(uint16_t c, uint32_t k)    /* k of 32 of it */
{
    return (uint16_t)(((c >> 11) * k >> 5) << 11 | ((c >> 5 & 63u) * k >> 5) << 5 | ((c & 31u) * k >> 5));
}
static void theme_set(void)
{
    int punch = punch_shown() && !ui.names;
    if (colorful()) {
        uint16_t c = punch ? punch_color() : ui_acc;
        th.poster = 1;
        th.ink = th.hot = 0;
        th.paper = c;
        th.acc = 0xFFFFu;
        th.lab = shade(c, 9);
        th.off = shade(c, 18);
        th.free = th.bar = shade(c, 23);
        th.deep = shade(c, 25);
        th.steel = 0;
        return;
    }
    th.poster = 0;
    th.ink = 0xFFFFu;
    th.paper = 0;
    th.acc = th.hot = punch ? punch_color() : ui_acc;
    th.lab = RGB(166, 180, 194);
    th.off = RGB(104, 116, 128);
    th.free = RGB(56, 72, 88);
    th.bar = RGB(44, 58, 72);
    th.steel = RGB(104, 134, 160);
    th.deep = RGB(26, 38, 50);
}
static void draw_rows(int32_t y, int32_t h)     /* the screen's rows y .. y+h-1: h at most 144 */
{
    theme_set();
    cv_begin(240, (uint32_t)h, C_BLACK);
    cv_oy = -y;
    draw_screen();
    cv_oy = 0;
    cv_blit(0, (uint32_t)y);
}

static void overlay_off(void);
static void overlay(const char *label, const char *value, int32_t frac)
{
    if (ui.knobbing && (ui.knobbing == 2u || (!set_v[SET_POPUP] && ui.scr != SCR_PUNCH))) {
        overlay_off();                   /* the value is on the screen already */
        return;
    }
    ui.ov_label[0] = ui.ov_value[0] = 0;
    str_cat(ui.ov_label, sizeof ui.ov_label, label);
    str_cat(ui.ov_value, sizeof ui.ov_value, value);
    ui.ov_frac = frac;
    ui.ov_sign = 0;
    ui.ov_row = ui.knobbing && ui.scr == SCR_SOUND && ui.hold < 0;
    ui.ov_until = plat_ms() + (set_v[SET_POPUP] == 1u ? 500u : 900u);
    ui.dirty_all = 1;
    if (ann_on()) {
        char t[28] = "";
        str_cat(t, sizeof t, label);
        str_cat(t, sizeof t, " ");
        str_cat(t, sizeof t, value);
        ann_say(t, 0, ANN_NOW);
    }
}
static void overlay_int(const char *label, int32_t v, int32_t frac)
{
    char t[12];
    int_str(v, t);
    overlay(label, t, frac);
}
void app_say(const char *a, const char *b) { overlay(a ? a : "", b ? b : "", -1); }

/* ------------------------------------------------------------ controls --- */
static void overlay_off(void)
{
    ui.ov_until = 0;
    ui.dirty_all = 1;
}
static void changed(void);
static void track_set(int32_t t);
#include "punch_ui.c"
#include "octopus.c"
static int punch_shown(void) { return pu.shown; }
static void changed(void)
{
    clip.empty = 0;
    ui.unsaved |= (uint16_t)(1u << clip_at);
}

/* the effects are played, not only set: once another clip comes, a clip's go back to the ones it was saved with. One
 * never saved keeps them */
static struct { uint8_t tr[NTRACKS][4], space[4], mix[4], side[2], duck[NTRACKS], press[3]; } fx_saved[NCLIPS];
static void fx_keep(uint32_t c)          /* saved as they are now */
{
    uint32_t t;
    for (t = 0; t < NTRACKS; t++)
        memcpy(fx_saved[c].tr[t], clips[c].tr[t].fx, 4);
    memcpy(fx_saved[c].space, clips[c].space, 4);
    memcpy(fx_saved[c].mix, clips[c].mix, 4);
    memcpy(fx_saved[c].side, clips[c].side, sizeof clips[c].side);
    memcpy(fx_saved[c].duck, clips[c].duck, sizeof clips[c].duck);
    memcpy(fx_saved[c].press, clips[c].press, sizeof clips[c].press);
    ui.fx_kept |= (uint16_t)(1u << c);
    ui.fx_live &= (uint16_t)~(1u << c);
}
static void fx_forget(uint32_t c)        /* another clip in its place, or none */
{
    ui.fx_kept &= (uint16_t)~(1u << c);
    ui.fx_live &= (uint16_t)~(1u << c);
}
static void fx_changed(void)
{
    if (ui.fx_kept >> clip_at & 1u)
        ui.fx_live |= (uint16_t)(1u << clip_at);
    else
        changed();
}
static void fx_back(void)                /* the clips that do not play now */
{
    uint32_t c, t;
    for (c = 0; ui.fx_live & ~(1u << clip_at) && c < NCLIPS; c++) {
        if (c == clip_at || !(ui.fx_live >> c & 1u))
            continue;
        for (t = 0; t < NTRACKS; t++)
            memcpy(clips[c].tr[t].fx, fx_saved[c].tr[t], 4);
        memcpy(clips[c].space, fx_saved[c].space, 4);
        memcpy(clips[c].mix, fx_saved[c].mix, 4);
        memcpy(clips[c].side, fx_saved[c].side, sizeof clips[c].side);
        memcpy(clips[c].duck, fx_saved[c].duck, sizeof clips[c].duck);
        memcpy(clips[c].press, fx_saved[c].press, sizeof clips[c].press);
        ui.fx_live &= (uint16_t)~(1u << c);
        ui.dirty_all = 1;
    }
}

static void bar_set(int32_t b) { ui.bar = (uint8_t)clamp(b, 0, bars_of() - 1); }

static void track_set(int32_t t)
{
    ui.track = (uint8_t)clamp(t, 0, (int32_t)NTRACKS - 1);
    if (midi_track != ui.track) {        /* the wave on SOUND was another's */
        memset(wave_px, 0, sizeof wave_px);
        wave_live = 0;
    }
    midi_track = ui.track;
    scope_full = 0;
    color_now();
    bar_set(ui.bar);
    ui.hold = -1;
    overlay_off();
}

static void screen_set(uint32_t scr)
{
    ui.scr = (uint8_t)scr;
    ui.hold = ui.pick = -1;
    ui.clip_clear = 0;
    overlay_off();
}

static void step_down(uint32_t s)
{
    step_t *st = &clip.st[ui.track][s];
    int two = ui.hold >= 0;              /* two steps held: neither goes out when released */
    ui.hold = (int8_t)s;
    ui.hold_was = (st->flags & (ST_TRIG | ST_TIE)) != 0;
    ui.hold_used = (uint8_t)two;
    ui.hold_page = 0;
    ui.hold_t = plat_ms();
    if (!ui.hold_was) {
        st->note = cur()->note;
        st->vel = 100;
        st->len = 1;
        lock_clear(ui.track, s);
        st->flags = ST_TRIG;
        changed();
    }
    overlay_off();
}
static void step_up(uint32_t s)
{
    if (ui.hold != (int8_t)s)
        return;
    if (ui.hold_was && !ui.hold_used) {
        clip.st[ui.track][s].flags = 0;
        lock_clear(ui.track, s);
        changed();
    }
    ui.hold = -1;
    overlay_off();
}
static void step_changed(void)
{
    ui.hold_used = 1;
    changed();
    if (!want_play && (clip.st[ui.track][ui.hold].flags & ST_TRIG))     /* stopped: the step is heard as it changes */
        step_preview(ui.track, (uint32_t)ui.hold);
}
static void step_note(int32_t d)         /* the held step's note */
{
    step_t *st = &clip.st[ui.track][ui.hold];
    char t[12];
    st->note = (uint8_t)clamp((int32_t)st->note + d, 12, 108);
    clip.tr[ui.track].note = (uint8_t)(step_oct(st) == 1 ? st->note - 12 : step_oct(st) == -1 ? st->note + 12 : st->note);
    step_changed();
    note_str(st->note, t, sizeof t);
    overlay("NOTE", t, -1);
}

static void step_octave(int32_t d)       /* DOWN, MID, UP: the same note an octave away */
{
    step_t *st = &clip.st[ui.track][ui.hold];
    int32_t o = step_oct(st), n = (int32_t)st->note + (d > 0 ? 12 : -12);
    char t[12];
    if ((d > 0 ? o < 1 : o > -1) && n >= 12 && n <= 108)
        st->note = (uint8_t)n;
    step_changed();                      /* (the next new step stays in the middle: the track's note is not this one) */
    oct_str(step_oct(st), t);
    overlay("OCTAVE", t, -1);
}
static void step_chance_knob(int32_t d)  /* the ALGORITHM knob with a step held, on any of its pages */
{
    step_t *st = &clip.st[ui.track][ui.hold];
    char t[12];
    int32_t c;
    ui.hold_page = ui.hold_used = 1;
    if (!(st->flags & ST_TRIG)) {
        warn("STEP", "NO NOTE");
        return;
    }
    c = clamp((int32_t)step_chance(st) + (d > 0 ? -1 : 1), 0, (int32_t)NCHANCE - 1);
    st->flags = (uint8_t)((st->flags & ~ST_CHANCE) | (uint32_t)c << ST_CHANCE_AT);
    changed();
    int_str(CHANCE[c], t);               /* (the giant face has no % sign) */
    overlay("CHANCE", t, CHANCE[c] * 127 / 100);
}
static void step_knob(uint32_t i, int32_t d)     /* K1-K4 with a step held */
{
    step_t *st = &clip.st[ui.track][ui.hold];
    int32_t v;
    ui.hold_page = 1;
    if (i == 0) {
        step_note(clamp(d, -3, 3));      /* a fast turn must not fly over the notes */
    } else if (i == 1) {
        step_octave(d);
    } else if (i == 2) {                 /* ACCENT to the left; SLIDE to the right, and both at the end */
        v = clamp(step_style(st) + (d > 0 ? 1 : -1), 0, 3);
        st->flags = (uint8_t)((st->flags & ~(ST_ACCENT | ST_SLIDE)) | STYLE_FLAGS[v]);
        step_changed();
        overlay("STYLE", STYLE_LONG[v], -1);
    } else {
        v = clamp(step_time(st) + (d > 0 ? 1 : -1), 0, 2);
        st->flags = (uint8_t)((st->flags & ~(ST_TRIG | ST_TIE)) | TIME_FLAGS[v]);
        step_changed();
        overlay("TIME", TIME[v], -1);
        ui.ov_sign = (uint8_t)(v + 1);
    }
}

/* CLIPS: a tap plays a clip; held, another key copies it there and K4 clears it */
static void clip_go(uint32_t c)
{
    song_on = 0;                         /* a clip by hand: the song lets go, the music goes on */
    if (c == clip_at) {
        clip_next = -1;                  /* stay */
    } else {
        if (clips[c].empty)
            clip_blank(&clips[c], &clip);        /* a free place starts with the sounds of now */
        clip_next = (int8_t)c;
    }
    ui.dirty_all = 1;
}
static void clip_down(uint32_t c)
{
    char t[12];
    if (ui.pick >= 0) {
        if (ui.pick == (int8_t)c)
            return;
        ui.clip_used = 1;
        if (clips[ui.pick].empty)
            return;
        if (!clips[c].empty) {           /* never over another one */
            clip_name(c, t);
            warn(t, "IN USE");
            return;
        }
        memcpy(&clips[c], &clips[ui.pick], sizeof clips[c]);
        fx_forget(c);
        ui.unsaved |= (uint16_t)(1u << c);
        overlay_int("COPIED TO", (int32_t)c + 1, -1);
        return;
    }
    ui.pick = (int8_t)c;
    ui.clip_used = ui.clip_page = ui.clip_clear = 0;
    ui.hold_t = plat_ms();
    overlay_off();
}
static void clip_up(uint32_t c)
{
    if (ui.pick != (int8_t)c)
        return;
    if (!ui.clip_used)
        clip_go(c);
    ui.pick = -1;
    ui.dirty_all = 1;
}
static void clip_knob(uint32_t e, int32_t d)
{
    char t[12];
    if (ui.pick < 0 || e != EN_K4 || clips[ui.pick].empty)
        return;
    ui.clip_used = ui.clip_page = 1;
    ui.clip_clear = (uint8_t)clamp(ui.clip_clear + clamp(d, -4, 4), 0, CLEAR_N);
    ui.dirty_all = 1;
    if (ui.clip_clear < CLEAR_N)
        return;
    clip_blank(&clips[ui.pick], &clips[ui.pick]);
    fx_forget((uint32_t)ui.pick);
    ui.unsaved |= (uint16_t)(1u << ui.pick);
    ui.clip_clear = 0;
    clip_name((uint32_t)ui.pick, t);
    warn(t, "CLEARED");
}

/* SONG: a key adds its clip after the chosen part; K1-K4 choose, change, repeat and remove */
static uint32_t song_state(void) { return (uint32_t)song_on << 15 | (uint32_t)song_part << 8 | song_time; }
static void song_changed(void)
{
    ui.song_seen = (uint16_t)song_state();       /* parts moved by hand are not the music moving on */
    ui.song_unsaved = 1;
    ui.dirty_all = 1;
}
static void song_add(uint32_t c)
{
    uint32_t i, at = song.n ? ui.part + 1u : 0u, f;
    char t[12];
    if (clips[c].empty) {
        clip_name(c, t);
        warn(t, "EMPTY");
        return;
    }
    if (song.n >= NPARTS) {
        warn("SONG", "FULL");
        return;
    }
    f = plat_lock();                     /* the render reads the list */
    for (i = song.n; i > at; i--)
        song.part[i] = song.part[i - 1u];
    song.part[at].which = (uint8_t)c;
    song.part[at].times = 1;
    song.n++;
    if (song_on && at <= song_part)
        song_part++;
    plat_unlock(f);
    ui.part = (uint8_t)at;
    ui.clip_clear = 0;
    song_changed();
}
static void song_cut(void)
{
    uint32_t i, at = ui.part, f = plat_lock();
    song.n--;
    for (i = at; i < song.n; i++)
        song.part[i] = song.part[i + 1u];
    if (song_on && at < song_part) {
        song_part--;
    } else if (song_on && at == song_part) {     /* the one playing: its bar ends, then what came after it */
        song_time = 0;
        song_skip = 1;
    }
    plat_unlock(f);
    if (ui.part >= song.n)
        ui.part = song.n ? (uint8_t)(song.n - 1u) : 0u;
    ui.clip_clear = 0;
    song_changed();
    warn("PART", "CLEARED");
}
static void song_knob(uint32_t e, int32_t d)
{
    part_t *p = &song.part[ui.part];
    int32_t c = p->which;
    if (!song.n)
        return;
    if (e != EN_K4)
        ui.clip_clear = 0;
    if (e == EN_K1) {
        ui.part = (uint8_t)clamp(ui.part + d, 0, song.n - 1);
        ui.dirty_all = 1;
    } else if (e == EN_K2) {             /* the next clip that has something */
        do
            c += d > 0 ? 1 : -1;
        while (c >= 0 && c < (int32_t)NCLIPS && clips[c].empty);
        if (c >= 0 && c < (int32_t)NCLIPS) {
            p->which = (uint8_t)c;
            song_changed();
        }
    } else if (e == EN_K3) {
        p->times = (uint8_t)clamp(p->times + d, 1, (int32_t)MAXTIMES);
        song_changed();
    } else if (e == EN_K4) {
        ui.clip_clear = (uint8_t)clamp(ui.clip_clear + clamp(d, -4, 4), 0, CLEAR_N);
        ui.dirty_all = 1;
        if (ui.clip_clear >= CLEAR_N)
            song_cut();
    }
}

static void lock_knob(uint32_t p, int32_t d)     /* the held step's own value; the track's again: no lock */
{
    uint32_t s = (uint32_t)ui.hold;
    const param_t *q = p < NPAR ? &ENGINE[cur()->engine].k[p] : &FX_PAR[0][p - NPAR];
    int32_t was, v, own = own_value(p);
    char t[12];
    ui.hold_page = ui.hold_used = 1;
    ui.dirty_all = 1;
    if (!q->name)
        return;
    if (!(clip.st[ui.track][s].flags & ST_TRIG)) {
        warn("STEP", "NO NOTE");
        return;
    }
    was = lock_get(ui.track, s, p);
    was = was < 0 ? own : p == NPAR ? was - 64 : was;
    if (q->list)
        d = d > 0 ? 1 : -1;
    v = q->n ? clamp(was + d, 0, q->n - 1) : clamp(was + d, -63, 63);
    if (!q->n && ((was < 0 && v > 0) || (was > 0 && v < 0)))
        v = 0;
    if (lock_set(ui.track, s, p, v == own ? -1 : p == NPAR ? v + 64 : v) != 0) {
        warn("LOCKS", "FULL");
        return;
    }
    step_changed();
    if (q->n)
        par_str(q, (uint32_t)v, t, sizeof t);
    else
        filter_str(v, t, sizeof t);
    overlay(p == NPAR + 3u ? "REVERB" : q->name, t, q->n ? par_frac(q, (uint32_t)v) : (v + 63) * 127 / 126);
}

static void note_down(uint32_t k, uint32_t track, uint32_t note)     /* k: its release ends the note; track: with Q_HIT or not */
{
    ui.own |= 1u << k;
    ui.note_of[k] = (uint8_t)note;
    ui.track_of[k] = (uint8_t)track;
    live_note(track, note, set_v[SET_TOUCH] && touch_vel(k) ? touch_vel(k) : 100u);
    if (recording && seq_on)
        changed();
    ui.dirty_all = 1;
}

static uint32_t mutes(void)              /* bit t: track t is muted */
{
    uint32_t t, m = 0;
    for (t = 0; t < NTRACKS; t++)
        m |= (uint32_t)(clip.tr[t].mute != 0) << t;
    return m;
}
static void mutes_set(uint32_t m)
{
    uint32_t t;
    if (m == mutes())
        return;
    for (t = 0; t < NTRACKS; t++)
        clip.tr[t].mute = (uint8_t)(m >> t & 1u);
    changed();
}
static struct { uint8_t on, track, was, clip_n; } solo;      /* the track alone, and the mutes before it */
static int solo_on(void)                 /* it still is so: no mute touched since, the same clip */
{
    return solo.on && solo.clip_n == clip_at && mutes() == (0xFFu & ~(1u << solo.track));
}
/* SEL and the three highest black keys. SWAP: what sounds is muted, and the other way round. SOLO: the chosen track
 * alone; again, the mutes as they were; with another one chosen meanwhile, that one alone. ALL: every track sounds */
static void mutes_key(uint32_t i)
{
    uint32_t alone = 0xFFu & ~(1u << ui.track);
    if (i == 0u) {
        mutes_set(0xFFu & ~mutes());
    } else if (i == 2u) {
        mutes_set(0);
    } else if (mutes() == alone) {       /* (alone by hand: there is nothing to go back to, so all) */
        mutes_set(solo_on() ? solo.was : 0u);
        solo.on = 0;
    } else {
        if (!solo_on())
            solo.was = (uint8_t)mutes();
        solo.on = 1;
        solo.track = ui.track;
        solo.clip_n = (uint8_t)clip_at;
        mutes_set(alone);
    }
}
static void key_down(uint32_t k)
{
    int32_t w = -1, b = -1, i, n, note;
    for (i = 0; i < 16; i++)
        if (WHITE[i] == k)
            w = i;
    for (i = 0; i < 11; i++)
        if (BLACK[i] == k)
            b = i;
    n = w >= 0 ? w : b;                  /* the track it stands for, with SEL or GLO */
    if (ui.btn >> B_SEL & 1u && b >= 8) {
        mutes_key((uint32_t)b - 8u);
        ui.sel_used = 1;
        ui.dirty_all = 1;
        return;
    }
    if (ui.btn >> B_SEL & 1u) {          /* SEL held: mutes, seen among the names */
        if (n < (int32_t)NTRACKS) {
            clip.tr[n].mute ^= 1u;
            changed();
            ui.sel_used = 1;
            ui.dirty_all = 1;
        }
        return;
    }
    if (punching() && !(ui.btn >> B_GLO & 1u)) {        /* their page, FX held, or one of its effects still sounds */
        punch_down(w, b);
        return;
    }
    if (ui.btn >> B_GLO & 1u) {          /* GLO held: picks a track, in silence, seen on the mixer */
        if (n < (int32_t)NTRACKS) {
            if (!ui.glo)
                ui.glo_from = ui.scr;
            ui.glo_menu = 0;
            ui.glo = 2;
            screen_set(SCR_MIX);
            track_set(n);
            if (ui.glo_from == SCR_PUNCH)
                punch_tgt = (uint8_t)(n + 1);
        }
        return;
    }
    if (ui.scr == SCR_PROJ)              /* no step or sound is touched from there */
        return;
    if (b >= 0 && (keys_steps() || ui.scr == SCR_CLIPS || ui.scr == SCR_SONG)) {     /* black: picks a track and plays it */
        if (b < (int32_t)NTRACKS) {
            if (b != ui.track && (ui.scr == SCR_CLIPS || ui.scr == SCR_SONG)) {
                track_set(b);
                overlay_int("TRACK", b + 1, -1);
            } else {
                track_set(b);
            }
            note_down(k, (uint32_t)b | Q_HIT, cur()->note);
        }
        return;
    }
    if (ui.scr == SCR_SET && ui.steps)
        return;                          /* no step is touched from there */
    if (ui.scr == SCR_CLIPS || ui.scr == SCR_SONG) {     /* white: the clips */
        if (w >= 0 && ui.scr == SCR_SONG) {
            song_add((uint32_t)w);
        } else if (w >= 0) {
            clip_down((uint32_t)w);
        }
        return;
    }
    if (keys_steps()) {
        if (w >= 0) {
            if (ui.scr != SCR_PLAY && ui.scr != SCR_SOUND && !(ui.scr == SCR_FX && !ui.fx))
                screen_set(SCR_PLAY);
            w += 16 * ui.bar;
            if (w < cur()->len)
                step_down((uint32_t)w);
            else
                overlay_int("STEPS", cur()->len, cur()->len * 127 / 64);
        }
        return;
    }
    note = 53 + (int32_t)k + 12 * cur()->oct;
    clip.tr[ui.track].note = (uint8_t)note;
    note_down(k, ui.track, (uint32_t)note);
}
static void key_up(uint32_t k)
{
    uint32_t i;
    for (i = 0; i < 16u; i++)
        if ((WHITE[i] == k && punch_up((int32_t)i, -1)) || (i < 11u && BLACK[i] == k && punch_up(-1, (int32_t)i)))
            return;
    if (ui.own >> k & 1u) {              /* a note ends where it began, whatever changed since */
        ui.own &= ~(1u << k);
        live_note(ui.track_of[k], ui.note_of[k], 0);
        return;
    }
    for (i = 0; i < 16u; i++)
        if (WHITE[i] == k) {
            if (ui.hold >= 0 && (uint32_t)(ui.hold & 15) == i)
                step_up((uint32_t)ui.hold);
            clip_up(i);
        }
}

#include "settings.c"
#include "project.c"

static void glo_up(void)                 /* a tap: the next of its screens; after picking: back to where it was */
{
    uint32_t was = ui.glo_from, used = ui.glo;
    ui.glo = 0;
    if (used == 2u)
        screen_set(was);
    else if (used && was >= SCR_MIX && was <= SCR_SET && plat_ms() - ui.glo_t < (was == SCR_SET ? MENU_MS : HOLD_MS))
    {
        if (was == SCR_SET)
            settings_page(ui.set + 1u);
        else
            screen_set(was == SCR_MIX ? SCR_TEMPO : SCR_MIX);
    }
    ui.dirty_all = 1;                    /* (its hint goes) */
}

static void fx_up(void)                  /* a tap: the track's effects, also from the ones to play; there already: what all share,
                                          * the mix, the sidechain */
{
    if (pu.fx == 1u && plat_ms() - pu.t < FX_TAP_MS) {
        ui.fx = ui.scr == SCR_FX ? (uint8_t)((ui.fx + 1u) % 5u) : 0u;
        screen_set(SCR_FX);
    }
    pu.fx = 0;
}

static void button_down(uint32_t b)
{
    char t[12];
    pu.fx = !pu.fx ? 0u : b == B_PLAY || b == B_REC || b == B_SEL ? 2u : 3u;      /* another button with it: not a tap */
    if (b != B_PLAY && b != B_REC)       /* another button: GLO goes back nowhere; these two leave it as it is */
        ui.glo = 0;
    else if (ui.glo == 1u)
        ui.glo = 2;
    ui.glo_menu = b == B_GLO;
    pj.btn = 0;
    if (b == B_SEL) {
        ui.sel_t = plat_ms();
        ui.sel_used = 0;
        return;
    }
    if (ui.hold >= 0 && (b == B_ENV || b == B_LFO || b == B_ARP))      /* the track's, not a step's */
        return;
    if (ui.hold >= 0 && (b == B_EDIT || b == B_FX || b == B_SEQ)) {      /* the held step's sound, effects, or note */
        if (b == B_EDIT)
            ui.page = ui.scr == SCR_SOUND ? ui.page ^ 1u : 0u;
        if (b == B_FX)
            ui.fx = 0;
        ui.scr = b == B_EDIT ? SCR_SOUND : b == B_FX ? SCR_FX : SCR_PLAY;
        ui.hold_page = ui.hold_used = 1;
        overlay_off();
        return;
    }
    switch (b) {
    case B_PLAY:
        if (!want_play) {                /* on SONG: the song, from the part chosen */
            song_part = ui.part;
            song_skip = 0;
            song_on = (ui.glo ? ui.glo_from : ui.scr) == SCR_SONG && song.n;
        }
        want_play ^= 1u;
        load_peak = 0;
        ui.dirty_all = 1;
        break;
    case B_REC:
        recording ^= 1u;
        overlay("RECORD", recording ? "ON" : "OFF", -1);
        break;
    case B_SEQ:                          /* back to playing; there already: steps or notes */
        if (ui.scr == SCR_PLAY)
            ui.steps ^= 1u;
        screen_set(SCR_PLAY);
        break;
    case B_EDIT:                         /* the sound; there already: its other four parameters */
        ui.page = ui.scr == SCR_SOUND ? ui.page ^ 1u : 0u;
        screen_set(SCR_SOUND);
        break;
    case B_FX:                           /* its page when let go (fx_up); held, effects to play */
        pu.fx = 1;
        pu.t = plat_ms();
        break;
    case B_GLO:
        ui.glo = 1;
        ui.glo_from = ui.scr;
        ui.glo_t = plat_ms();
        if (ui.scr < SCR_MIX || ui.scr > SCR_SET)
            screen_set(SCR_MIX);
        ui.dirty_all = 1;
        break;
    case B_HOME:                         /* the clips; there already: the song */
        screen_set(ui.scr == SCR_CLIPS ? SCR_SONG : SCR_CLIPS);
        break;
    case B_SAVE:                         /* let go soon: saved (input). Held: the projects, and there it is OK */
        pj.btn = 0;
        if (ui.scr == SCR_PROJ) {
            pj_ok();
        } else {
            pj.btn = 1;
            pj.t = plat_ms();
        }
        break;
    case B_OCTDN:
    case B_OCTUP:
        if (ui.scr == SCR_PROJ) {
            pj_oct(b == B_OCTUP);
        } else if (ui.scr == SCR_SET) {
            settings_page(ui.set + (b == B_OCTUP ? 1u : SET_PAGES - 1u));
        } else if (ui.hold >= 0) {
            step_octave(b == B_OCTUP ? 1 : -1);
        } else if (keys_steps()) {       /* the next sixteen, or the ones before */
            if (ui.scr == SCR_CLIPS || ui.scr == SCR_SONG || ui.scr == SCR_PUNCH)
                break;
            bar_set(ui.bar + (b == B_OCTUP ? 1 : -1));
            int_str(ui.bar + 1, t);
            str_cat(t, sizeof t, "/");
            {
                char n[12];
                int_str(bars_of(), n);
                str_cat(t, sizeof t, n);
            }
            overlay("BAR", t, -1);
        } else {
            track_t *k = &clip.tr[ui.track];
            k->oct = (int8_t)clamp(k->oct + (b == B_OCTUP ? 1 : -1), -3, 3);
            changed();
            int_str(k->oct, t);
            overlay("OCTAVE", t, -1);
        }
        break;
    case B_ENV: screen_set(SCR_ENV); break;
    case B_LFO: screen_set(SCR_LFO); break;
    case B_ARP:                          /* there already: on or off */
        if (ui.scr == SCR_ARP) {
            uint8_t *m = &clip.tr[ui.track].arp[1];
            if (*m)
                ui.arp_mode = *m;
            *m = *m ? 0u : ui.arp_mode;
            changed();
            overlay("ARP", *m ? ARP_PAR[1].list[*m] : "OFF", -1);
            break;
        }
        screen_set(SCR_ARP);
        break;
    default: break;
    }
}

static void knob_turned(uint32_t e, int32_t d)
{
    track_t *k = &clip.tr[ui.track];
    if (e == EN_K4 && punch_wipe(d))
        return;
    if (e == EN_SELECT) {
        if (ui.hold >= 0)
            step_note(d);
        else if (ui.scr == SCR_PUNCH)    /* ALL, and the tracks */
            punch_over((uint32_t)clamp(punch_tgt + (d > 0 ? 1 : -1), 0, (int32_t)NTRACKS));
        else
            track_set(ui.track + (d > 0 ? 1 : -1));
        return;
    }
    if (ui.scr == SCR_CLIPS && e != EN_ALGO && e != EN_PRESET) {
        clip_knob(e, d);
        return;
    }
    if (ui.scr == SCR_SONG && e != EN_ALGO && e != EN_PRESET && e != EN_SELECT) {
        song_knob(e, d);
        return;
    }
    if (ui.hold >= 0) {
        if (e != EN_ALGO && e != EN_PRESET) {
            if (lock_view())
                lock_knob(e - EN_K1 + (ui.scr == SCR_FX ? NPAR : ui.page * 4u), d);
            else
                step_knob(e - EN_K1, d);
            return;
        }
        ui.hold_used = 1;
        if (e == EN_ALGO) {
            step_chance_knob(d);
            return;
        }
    }
    if (e == EN_ALGO) {
        uint32_t was = k->engine;
        k->preset = 0;                   /* first: never a preset the new engine has not */
        k->engine = (uint8_t)clamp(k->engine + (d > 0 ? 1 : -1), 0, NENG - 1);
        preset_load(k);
        if (k->engine != was)
            lock_engine(ui.track, was, k->engine);
        overlay("ENGINE", ENGINE[k->engine].name, -1);
    } else if (e == EN_PRESET) {
        k->preset = (uint8_t)clamp(k->preset + (d > 0 ? 1 : -1), 0, ENGINE[k->engine].npreset - 1);
        preset_load(k);
        overlay("PRESET", preset_name(k), -1);
    } else {
        uint32_t i = e - EN_K1;
        if (ui.scr == SCR_TEMPO) {
            uint32_t a;
            int bad = 0;
            int32_t n = all_len() ? all_len() : k->len;
            if (i == 0u && sync_state() == 2) {
                warn("TEMPO", "FROM MIDI");
                return;
            }
            if (i == 0u)
                tempo_set((uint32_t)clamp((int32_t)clip.bpm + d, 40, 240));
            else if (i == 1u)
                clip.swing = (uint8_t)clamp(clip.swing + d, 0, 25);
            else if (i == 2u)
                bad = track_len(ui.track, (uint32_t)clamp(k->len + d, 1, 64));
            else                         /* all of them, by whole bars */
                for (n = clamp(d > 0 ? (n / 16 + 1) * 16 : (n - 1) / 16 * 16, 16, 64), a = 0; a < NTRACKS; a++)
                    bad |= track_len(a, (uint32_t)n);
            bar_set(ui.bar);
            if (bad)
                warn("LOCKS", "FULL");
            ui.dirty_all = 1;            /* the screen is the big number already */
        } else if (ui.scr == SCR_MIX) {
            track_t *m = &clip.tr[ui.track / 4u * 4u + i];
            m->level = (uint8_t)clamp(m->level + d, 0, 127);
            ui.dirty_all = 1;
        } else if (mod_scr()) {
            mod_knob(i, d);
        } else if (ui.scr == SCR_ARP) {
            arp_knob(i, d);
        } else if (ui.scr == SCR_FX && ui.fx == 3u) {
            side_knob(i, d);
            return;
        } else if (ui.scr == SCR_FX && ui.fx == 4u) {
            side_how_knob(i, d);
            return;
        } else if (ui.scr == SCR_FX) {
            const param_t *q = &FX_PAR[ui.fx][i];
            uint8_t *v = &fx_bytes(ui.fx)[i];
            char t[12];
            if (!q->name)
                return;
            if (q->n) {
                *v = (uint8_t)clamp(*v + (q->list ? (d > 0 ? 1 : -1) : d), 0, q->n - 1);
                par_str(q, *v, t, sizeof t);
                overlay(!ui.fx && i == 3u ? "REVERB" : q->name, t, par_frac(q, *v));
            } else {
                int32_t was = (int8_t)*v, f = clamp(was + d, -63, 63);
                if ((was < 0 && f > 0) || (was > 0 && f < 0))
                    f = 0;               /* a fast turn stops at OFF */
                *v = (uint8_t)f;
                filter_str(f, t, sizeof t);
                overlay(q->name, t, (f + 63) * 127 / 126);
            }
            fx_changed();
            return;
        } else {
            const param_t *q;
            char t[12];
            i += ui.scr == SCR_SOUND ? ui.page * 4u : 0u;
            q = &ENGINE[k->engine].k[i];
            if (!q->name)
                return;
            k->p[i] = (uint8_t)clamp(k->p[i] + (q->list ? (d > 0 ? 1 : -1) : d), 0, q->n - 1);
            par_str(q, k->p[i], t, sizeof t);
            overlay(q->name, t, par_frac(q, k->p[i]));
        }
    }
    changed();
}

/* a black key as bright as its track is strong: the root of its cube, near to what the ear makes of it. At rest the
 * track chosen shines a little and the others glow */
static uint32_t track_light(uint32_t t)
{
    float r = fm_sqrtf(fm_clampf(loud[t] * 1.4f, 0.0f, 1.0f));
    uint32_t v = (uint32_t)(64.0f * r * fm_sqrtf(r)), rest = t == ui.track ? 12u : 0u;
    v = v < 4u ? 0u : v;                 /* lower it would flicker */
    return (v > rest ? v : rest) | LEVEL_GLOW;
}

/* KEYS: the key of the note the chosen track is sounding, or -1. One outside the 27 keys: the same note in the nearest octave there */
static int32_t key_sounding(void)
{
    int32_t k = (int32_t)sung[ui.track] - 53 - 12 * cur()->oct;
    if (!sung[ui.track] || loud[ui.track] < 0.003f)
        return -1;
    while (k < 0)
        k += 12;
    while (k >= (int32_t)NKEYS)
        k -= 12;
    return k;
}

static void knob_page(uint32_t e, int32_t d);
static int drawn_live(uint32_t i)        /* what this knob moves is drawn as it moves: nothing goes over it */
{
    switch (ui.scr) {
    case SCR_FX: return ui.fx == 4u || (ui.fx == 3u && i == 1u && clip.side[0] != ui.track + 1u) || (i == 0u && (ui.fx == 0u || ui.fx == 2u));
    case SCR_LFO: return i == 1u || i == 2u;
    case SCR_ENV: return i < 2u;
    case SCR_ARP: return i > 0u;
    default: return 0;
    }
}
static void knob(uint32_t e, int32_t d)
{
    ui.glo_menu = 0;
    if (e >= EN_K1 && e < EN_K1 + 4) {
        tch.i = (int8_t)(e - EN_K1);
        tch.hot = 1;
        tch.t = plat_ms();
        ui.dirty_all = 1;
    }
    knob_page(e, d);
    tch.key = page_key();                /* (a page may have come with the turn) */
}
static void knob_page(uint32_t e, int32_t d)
{
    if (ui.scr == SCR_PROJ) {
        pj_knob(e, d);
        return;
    }
    if (ui.scr == SCR_SET && e == EN_SELECT) {
        settings_page(ui.set + (d > 0 ? 1u : SET_PAGES - 1u));
        return;
    }
    if (ui.scr == SCR_SET) {             /* (ALGORITHM and PRESETS: no sound changes unseen) */
        if (e >= EN_K1 && e < EN_K1 + 4)
            settings_knob(e - EN_K1, d);
        return;
    }
    ui.knobbing = e < EN_K1 || e >= EN_K1 + 4 ? 0u : ui.hold < 0 && drawn_live(e - EN_K1) ? 2u : 1u;
    knob_turned(e, d);
    ui.knobbing = 0;
}

static uint32_t play_light(void)         /* stopped: its two lights, green and red. Playing: green, the first half of every beat */
{
    if (!want_play)
        return LED_PLAY_GREEN | 1u << B_PLAY;
    return seq_step < 0 || seq_step % 4 < 2 ? LED_PLAY_GREEN : 0u;
}
static void lights(void)
{
    uint32_t b = 0, db = 0, k = 0, dk = 0, i, pads = 0;
    uint8_t lv[NKEYS];
    if (oc.on == 1u) {
        plat_key_levels(dance_lights(lv), lv);
        plat_lights(play_light(), 0, 0, 0, set_v[SET_LIGHTS] ? 2 : 1);
        return;
    }
    int32_t now = seq_step >= 0 ? seq_step % cur()->len : -1, lit = -1;
    b |= (uint32_t)keys_steps() << B_SEQ;
    b |= (uint32_t)(ui.scr == SCR_SOUND) << B_EDIT;
    b |= (uint32_t)(ui.scr >= SCR_MIX && ui.scr <= SCR_SET) << B_GLO;
    b |= (uint32_t)(ui.scr == SCR_FX || pu.shown) << B_FX;
    b |= (uint32_t)(ui.scr == SCR_LFO) << B_LFO;
    b |= (uint32_t)(ui.scr == SCR_ENV) << B_ENV;
    b |= (uint32_t)(ui.scr == SCR_ARP) << B_ARP;
    b |= (uint32_t)recording << B_REC;
    b |= (uint32_t)(ui.scr == SCR_PROJ || pj_unsaved()) << B_SAVE;
    b |= (uint32_t)(ui.scr == SCR_CLIPS || ui.scr == SCR_SONG) << B_HOME;
    b |= ui.btn & (1u << B_SEL);
    b |= play_light();
    db = ((1u << NB) - 1u) & ~b & ~(1u << B_PLAY);
    if (ui.btn >> B_SEL & 1u) {          /* the tracks that sound */
        for (i = 0; i < NTRACKS; i++)
            *(clip.tr[i].mute ? &dk : &k) |= 1u << WHITE[i] | 1u << BLACK[i];
        dk |= 1u << BLACK[8];
        *(solo_on() ? &k : &dk) |= 1u << BLACK[9];   /* lit: a track is alone */
        k |= mutes() ? 1u << BLACK[10] : 0u;         /* lit: there is something to bring back */
    } else if (pu.shown) {
        punch_lights(&k, &dk);
    } else if (ui.btn >> B_GLO & 1u) {   /* the one chosen */
        for (i = 0; i < NTRACKS; i++)
            *(i == ui.track ? &k : &dk) |= 1u << WHITE[i] | 1u << BLACK[i];
    } else if (ui.scr == SCR_CLIPS || ui.scr == SCR_SONG) {      /* a clip there: lit; the one playing breathes, the next one hurries */
        for (i = 0; i < 16u; i++) {
            uint32_t bit = 1u << WHITE[i];
            if (i == clip_at)
                *(plat_ms() & 512u ? &k : &dk) |= bit;
            else if ((int32_t)i == clip_next)
                k |= plat_ms() & 128u ? bit : 0u;
            else if (!clips[i].empty)
                k |= bit;
        }
        for (i = 0; i < NTRACKS; i++)
            pads |= 1u << BLACK[i];
    } else if (ui.scr == SCR_PROJ) {     /* (no keys there) */
    } else if (keys_steps()) {
        for (i = 0; i < 16u && ui.scr != SCR_SET; i++) {      /* a step on is bright; the playhead is the one that flips */
            int32_t s = 16 * ui.bar + (int32_t)i;
            uint32_t f = s < cur()->len ? clip.st[ui.track][s].flags : 0u;
            if (s == now)
                *(f & ST_TRIG ? &dk : &k) |= 1u << WHITE[i];
            else if (f & ST_TRIG)
                k |= 1u << WHITE[i];
            else if (f & ST_TIE)
                dk |= 1u << WHITE[i];    /* a tie: dim */
        }
        for (i = 0; i < NTRACKS; i++)
            pads |= 1u << BLACK[i];
    } else {                             /* the note that sounds, as loud as it does but never too dim to see; those held, bright, or
                                          * dim if the arpeggiator plays them one by one */
        lit = key_sounding();
        *(cur()->arp[1] ? &dk : &k) = ui.keys;
        if (lit >= 0 && k >> lit & 1u)
            lit = -1;
        pads = lit >= 0 ? 1u << lit : 0u;
    }
    if (lit >= 0) {
        i = (track_light(ui.track) & 0x7Fu) + 20u;
        lv[lit] = (uint8_t)((i > 64u ? 64u : i) | LEVEL_GLOW);
    } else {
        for (i = 0; pads && i < NTRACKS; i++)
            lv[BLACK[i]] = (uint8_t)track_light(i);
    }
    plat_key_levels(pads, lv);
    plat_lights(b, k, db, dk, set_v[SET_LIGHTS] ? 2 : 1);
}

static void input(void)
{
    uint32_t keys, btn = plat_buttons(), k, was;
    int32_t d;
    touch_poll();
    keys = touch_keys();
    if (dance_wake(btn, keys)) {
        ui.btn = btn;
        ui.keys = keys;
        lights();
        return;
    }
    was = ui.btn;
    ui.btn = btn;
    for (k = 0; k < NB; k++)
        if ((btn & ~was) >> k & 1u)
            button_down(k);
        else if (k == B_GLO && (was & ~btn) >> k & 1u)
            glo_up();
        else if (k == B_FX && (was & ~btn) >> k & 1u)
            fx_up();
        else if (k == B_SAVE && (was & ~btn) >> k & 1u) {
            if (pj.btn == 1u && !pj.busy)
                pj_tap();
            pj.btn = 0;
        }
    punch_tick();
    for (k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        if ((keys & ~ui.keys) & bit)
            key_down(k);
        else if ((ui.keys & ~keys) & bit)
            key_up(k);
    }
    ui.keys = keys;
    punch_tick();
    for (k = 0; k < NE; k++)
        if ((d = plat_enc((int)k)) != 0) {
            oc.touched = plat_ms() | 1u;
            if (oc.woke && oc.touched - oc.woke < 250u) {        /* still the turn that woke it */
                oc.woke = oc.touched;
                continue;
            }
            oc.woke = 0;
            knob(k, d);
        }
    lights();
}
void app_input_only(void) { input(); }

void app_ui_init(void)
{
    touch_on(1);
    settings_load();
    settings_apply();
    if (clips_read) {                    /* (also called after an update given up: then nothing was read again) */
        pj_took();
    }
    ui.dirty_all = 1;
}

static void speak(void)                  /* the state in words: for a screen reader, and for tools/fm1_remote.py */
{
    char t[96] = "TRACK ", n[12];
    int_str(ui.track + 1, n);
    str_cat(t, sizeof t, n);
    str_cat(t, sizeof t, " ");
    str_cat(t, sizeof t, ENGINE[cur()->engine].name);
    str_cat(t, sizeof t, " ");
    str_cat(t, sizeof t, preset_name(cur()));
    str_cat(t, sizeof t, want_play ? ". PLAYING. CPU " : ". STOPPED. CPU ");
    int_str((int32_t)plat_cpu_pct(), n);
    str_cat(t, sizeof t, n);
    str_cat(t, sizeof t, " PEAK ");
    int_str((int32_t)load_peak, n);
    str_cat(t, sizeof t, n);
    str_cat(t, sizeof t, " DROPOUTS ");
    int_str((int32_t)plat_xruns(), n);
    str_cat(t, sizeof t, n);
    str_cat(t, sizeof t, plat_cpu2_on() ? " CORES 2 " : " CORES 1 ");
    clip_name(clip_at, n);
    str_cat(t, sizeof t, n);
    ann_say(t, 0, ANN_NOW);
}

void app_redraw(void) { ui.dirty_all = 1; }
void app_frame(void)
{
    static uint32_t cpu_t;
    int32_t s;
    input();
    if (ui.hold >= 0 && !ui.hold_page && plat_ms() - ui.hold_t >= hold_ms()) {
        ui.hold_page = ui.hold_used = 1;
        ui.dirty_all = 1;
        if (ann_on())
            ann_say(lock_view() ? "STEP. ITS OWN SOUND" : "STEP. NOTE, OCTAVE, STYLE, TIME", 0, ANN_NOW);
    }
    if (ui.pick >= 0 && !ui.clip_page && plat_ms() - ui.hold_t >= hold_ms()) {
        ui.clip_page = ui.clip_used = 1;
        ui.dirty_all = 1;
    }
    pj_tick();
    fx_back();
    if (ui.clip_was != clip_at || ui.clip_seen != clip_next) {     /* another clip plays, or is asked for */
        if (ui.clip_was != clip_at) {
            ui.hold = -1;
            bar_set(ui.bar);
        }
        ui.clip_was = clip_at;
        ui.clip_seen = clip_next;
        ui.dirty_all = 1;
    }
    if (ui.song_seen != song_state()) {
        uint32_t was = ui.song_seen >> 8 & 127u;
        if (was != song_part && ui.part == was) {        /* the choice goes along, unless it was moved elsewhere */
            ui.part = song_part;
            ui.clip_clear = 0;
        }
        ui.song_seen = (uint16_t)song_state();
        ui.dirty_all = 1;
    }
    song_from = ui.part;                 /* a Start from outside: as PLAY here */
    song_want = ui.scr == SCR_SONG && song.n;
    if (ui.play_seen != want_play || ui.bpm_seen != bpm_now() + 1000 * sync_state()) {      /* it may come from outside */
        if (ui.play_seen != want_play)
            load_peak = 0;
        if (ui.play_seen != want_play || ui.scr == SCR_TEMPO || ui.scr == SCR_CLIPS || ui.scr == SCR_SET)
            ui.dirty_all = 1;
        ui.play_seen = want_play;
        ui.bpm_seen = (int16_t)(bpm_now() + 1000 * sync_state());
    }
    if (plat_cpu_pct() > load_peak)
        load_peak = plat_cpu_pct();
    if (ui.glo == 1u && ui.glo_menu && ui.btn >> B_GLO & 1u && plat_ms() - ui.glo_t >= MENU_MS) {      /* there already: its first page */
        ui.glo = 3;                      /* let go, it stays; a key meanwhile still picks a track, and goes back to where it was */
        screen_set(SCR_SET);
        settings_page(0);
    }
    if (ui.names != ((ui.btn >> B_SEL & 1u) && (ui.sel_used || plat_ms() - ui.sel_t >= NAMES_MS))) {
        ui.names ^= 1u;
        ui.dirty_all = 1;
    }
    settings_tick();
    if (ui.scr == SCR_SET && ui.set == 3u && plat_ms() - cpu_t > 500u) {
        cpu_t = plat_ms();
        ui.dirty_all = 1;
    }
    if (ann_on() && ann_where())
        speak();
    ann_tick(plat_ms());
    if (ui.ov_until && (int32_t)(plat_ms() - ui.ov_until) >= 0)
        overlay_off();
    if (tch.hot && plat_ms() - tch.t > HOT_MS) {
        tch.hot = 0;
        ui.dirty_all = 1;
    }
    s = seq_step;
    if (s != ui.seen_step) {
        ui.seen_step = s;
        ui.dirty_steps = 1;
    }
    key_note_tick();
    if (dance())
        return;
    if (ui.dirty_all)
        key_note.moved = 0;
    if (!ui.dirty_all && (flash_moved() | key_note_moved()))
        return;                          /* (the playhead at the next frame) */
    if (ui.dirty_all) {
        ui.dirty_all = ui.dirty_steps = 0;
        draw_rows(0, 120);
        draw_rows(120, 120);
    } else if (pu.shown) {               /* (nothing on it moves by itself but the octopus) */
        if (ui.dirty_steps && !(punch_on && octopus_on()) && !ui.ov_until && !ui.names && lane_shown())
            draw_rows(LANE_Y, LANE_H);
        ui.dirty_steps = 0;
        punch_dance();
    } else if (ui.dirty_steps) {         /* the playhead alone: its strip, if it is on the screen */
        ui.dirty_steps = 0;
        if (((ui.scr == SCR_PLAY && ui.steps) || (lock_view() && ui.hold_page)) && !ui.ov_until)
            draw_rows(STRIP_Y, STRIP_H);
        else if (ui.scr == SCR_CLIPS && !ui.ov_until)
            draw_rows(BAR_Y, BAR_H);
    } else if (picture_moved()) {        /* (it has drawn itself) */
    } else if (meter_moved()) {
        draw_rows(METER_Y, METER_H);
    } else {
        (void)vu_moved();
    }
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    int t, s;
    if (!strcmp(what, "playing")) *got = seq_on;
    else if (!strcmp(what, "step")) *got = seq_step;
    else if (!strcmp(what, "track")) *got = ui.track + 1;
    else if (!strcmp(what, "screen")) *got = ui.scr;
    else if (!strcmp(what, "steps")) *got = ui.steps;
    else if (!strcmp(what, "steppage")) *got = ui.hold >= 0 && ui.hold_page;
    else if (!strcmp(what, "page")) *got = ui.page;
    else if (!strcmp(what, "setpage")) *got = ui.set;
    else if (!strcmp(what, "playled")) *got = (play_light() & LED_PLAY_GREEN ? 1 : 0) + (play_light() >> B_PLAY & 1u ? 2 : 0);
    else if (!strcmp(what, "flash")) *got = fl.shown;
    else if (!strcmp(what, "dance")) *got = oc.on;
    else if (!strcmp(what, "keysound")) *got = key_sounding();
    else if (!strcmp(what, "bignote")) *got = key_note.now;
    else if (!strcmp(what, "poster")) *got = th.poster;
    else if (!strcmp(what, "punch")) *got = (int)punch_on;
    else if (!strcmp(what, "punchnow")) *got = (int)punch_now;
    else if (!strcmp(what, "lane")) *got = clip.lane;
    else if (!strcmp(what, "lanehas")) *got = (int)lane_has(LANE_ANY);
    else if (!strcmp(what, "over")) *got = punch_tgt;
    else if (sscanf(what, "lanehas%d", &t) == 1) *got = (int)lane_has((uint32_t)t);
    else if (sscanf(what, "lane%d.%d", &t, &s) == 2) *got = (int)lane_mask((uint32_t)t, (uint32_t)s - 1u, LANE_ANY);      /* the effect, the bar */
    else if (!strcmp(what, "punchscr")) *got = pu.shown;
    else if (sscanf(what, "amt%d", &t) == 1) *got = punch_amt[t % (int)NPUNCH];
    else if (!strcmp(what, "names")) *got = ui.names;
    else if (sscanf(what, "vu%d", &t) == 1) *got = vu_px((t - 1) & 7);
    else if (!strcmp(what, "setseq")) *got = (int)sets.seq;
    else if (sscanf(what, "set%d", &t) == 1) *got = set_v[t % (int)NSET];
    else if (!strcmp(what, "fxpage")) *got = ui.fx;
    else if (sscanf(what, "fx%d.%d", &t, &s) == 2) *got = s ? clip.tr[(t - 1) & 7].fx[s & 3] : (int8_t)clip.tr[(t - 1) & 7].fx[0];
    else if (sscanf(what, "space%d", &t) == 1) *got = clip.space[t & 3];
    else if (sscanf(what, "mix%d", &t) == 1) *got = t ? clip.mix[t & 3] : (int8_t)clip.mix[0];
    else if (!strcmp(what, "locks")) for (*got = 0, t = 0; t < (int)NLOCKS; t++) *got += clip.lock[t].b[0] != 0;
    else if (!strcmp(what, "unsaved")) *got = pj_unsaved();
    else if (!strcmp(what, "project")) *got = pj.id;
    else if (!strcmp(what, "projects")) *got = (int)pj_n;
    else if (!strcmp(what, "oldset")) *got = pj_old;
    else if (!strcmp(what, "projview")) *got = ui.scr == SCR_PROJ ? pj.view + 1 : 0;
    else if (!strcmp(what, "projsel")) *got = pj.sel;
    else if (!strcmp(what, "projparts")) *got = pj_find(pj.id) < 0 ? 0 : pj_list[pj_find(pj.id)].parts;
    else if (!strcmp(what, "projroom")) *got = (int)pj_room();
    else if (!strncmp(what, "named.", 6)) *got = !strcmp(what + 6, pj.name);
    else if (!strncmp(what, "typed.", 6)) *got = !strcmp(what + 6, pj.text);
    else if (!strcmp(what, "song")) *got = song_on;
    else if (!strcmp(what, "parts")) *got = song.n;
    else if (!strcmp(what, "part")) *got = ui.part + 1;
    else if (!strcmp(what, "songpart")) *got = song_part + 1;
    else if (sscanf(what, "part%d.%d", &t, &s) == 2) *got = s ? song.part[(t - 1) & 63].times : song.part[(t - 1) & 63].which + 1;
    else if (sscanf(what, "lock%d.%d", &t, &s) == 2) *got = lock_get(ui.track, (uint32_t)(t - 1) & 63u, (uint32_t)s);
    else if (sscanf(what, "lfo%d", &t) == 1) *got = t == 2 ? (int8_t)cur()->lfo[2] : t == 3 ? (int)mod_dest(cur(), cur()->lfo[3]) : cur()->lfo[t & 3];
    else if (sscanf(what, "env%d", &t) == 1) *got = t == 2 ? (int8_t)cur()->env[2] : t == 3 ? (int)mod_dest(cur(), cur()->env[3]) : cur()->env[t & 3];
    else if (sscanf(what, "arp%d", &t) == 1) *got = arp_get((uint32_t)t & 3u);
    else if (sscanf(what, "side%d", &t) == 1) *got = t ? (int)side_get((uint32_t)(t - 1) & 3u) : clip.side[0];      /* side1..4: THRES RATIO ATK REL */
    else if (!strcmp(what, "sidein")) *got = (int)side_in;
    else if (!strcmp(what, "sidecut")) *got = (int)side_cut;
    else if (sscanf(what, "duck%d", &t) == 1) *got = clip.duck[(t - 1) & 7];
    else if (!strcmp(what, "bar")) *got = ui.bar + 1;
    else if (!strcmp(what, "swing")) *got = 50 + clip.swing;
    else if (sscanf(what, "len%d", &t) == 1) *got = clip.tr[(t - 1) & 7].len;
    else if (!strcmp(what, "unsavedbits")) *got = ui.unsaved;
    else if (!strcmp(what, "clip")) *got = clip_at + 1;
    else if (!strcmp(what, "next")) *got = clip_next + 1;
    else if (sscanf(what, "full%d", &t) == 1) *got = !clips[(t - 1) & 15].empty;
    else if (!strcmp(what, "overlay")) *got = ui.ov_until != 0;
    else if (!strcmp(what, "tempo")) *got = bpm_now();
    else if (!strcmp(what, "outsent")) *got = (int)out_sent;     /* SYNC OUT: ticks since Start, and tenths of a ms between two, at least and at most */
    else if (!strcmp(what, "outmin")) *got = (int)out_min;
    else if (!strcmp(what, "outmax")) *got = (int)out_max;
    else if (!strcmp(what, "sync")) *got = sync_state();
    else if (!strcmp(what, "bpm")) *got = clip.bpm;
    else if (!strcmp(what, "engine")) *got = cur()->engine;
    else if (!strcmp(what, "preset")) *got = cur()->preset;
    else if (sscanf(what, "p%d", &t) == 1) *got = cur()->p[t & 15];
    else if (sscanf(what, "trig%d.%d", &t, &s) == 2) *got = clip.st[(t - 1) & 7][(s - 1) & 63].flags & ST_TRIG;
    else if (sscanf(what, "trigs%d", &t) == 1) for (*got = 0, s = 0; s < 64; s++) *got += clip.st[(t - 1) & 7][s].flags & ST_TRIG ? 1 : 0;
    else if (sscanf(what, "vel%d.%d", &t, &s) == 2) *got = clip.st[(t - 1) & 7][(s - 1) & 63].vel;
    else if (sscanf(what, "fired%d", &t) == 1) *got = fired[(t - 1) & 7];
    else if (sscanf(what, "chance%d.%d", &t, &s) == 2) *got = CHANCE[clip.st[(t - 1) & 7][(s - 1) & 63].flags >> ST_CHANCE_AT];
    else if (sscanf(what, "slide%d.%d", &t, &s) == 2) *got = (clip.st[(t - 1) & 7][(s - 1) & 63].flags & ST_SLIDE) != 0;
    else if (sscanf(what, "accent%d.%d", &t, &s) == 2) *got = (clip.st[(t - 1) & 7][(s - 1) & 63].flags & ST_ACCENT) != 0;
    else if (sscanf(what, "tie%d.%d", &t, &s) == 2) *got = (clip.st[(t - 1) & 7][(s - 1) & 63].flags & ST_TIE) != 0;
    else if (sscanf(what, "eng%d", &t) == 1) *got = clip.tr[(t - 1) & 7].engine;
    else if (sscanf(what, "pre%d", &t) == 1) *got = clip.tr[(t - 1) & 7].preset;
    else if (sscanf(what, "note%d.%d", &t, &s) == 2) *got = clip.st[(t - 1) & 7][(s - 1) & 63].note;
    else if (sscanf(what, "mute%d", &t) == 1) *got = clip.tr[(t - 1) & 7].mute;
    else if (sscanf(what, "level%d", &t) == 1) *got = clip.tr[(t - 1) & 7].level;
    else if (sscanf(what, "heard%d", &t) == 1) *got = heard[(t - 1) & 7];
    else if (sscanf(what, "light%d", &t) == 1) *got = (int)(track_light((uint32_t)(t - 1) & 7u) & 0x7Fu);
    else if (sscanf(what, "loud%d", &t) == 1) *got = (int)(loud[(t - 1) & 7] * 1000.0f);
    else if (!strcmp(what, "voices")) *got = voices_on();
    else return 0;
    return 1;
}
#endif
/* the platform's own again, for what comes after */
#undef C_WHITE
#undef C_BLACK
#define C_WHITE 0xFFFFu
#define C_BLACK 0x0000u
