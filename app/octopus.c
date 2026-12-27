/* The octopus: an arm a track, that lashes when its track plays; headphones, and a face. On the first screen; dancing when
 * nobody has touched anything for a while, another dance every two bars; asleep after a minute with no music; and on the page
 * of the effects to play. Part of ui.c */
#define DANCE_AFTER 15000u               /* ms of music with nothing touched */
#define SLEEP_AFTER 60000u               /* and of silence */
#define DANCE_EVERY 50u
#define HELLO_MS 700u                    /* it says hello as the first page comes; whatever is touched ends it */
static struct {
    uint32_t touched, drawn, woke;       /* woke: by a knob, whose whole turn does nothing else */
    float len[NTRACKS], whip[NTRACKS];   /* how loud each track is; 1 as it plays a note, and gone in a moment */
    float look;                          /* where it looks: -1 left, 1 right */
    uint32_t step_t;                     /* when seq_step last changed */
    int32_t step;
    uint8_t playing, on, was[NTRACKS], hello;     /* on: 1 dances, 2 sleeps. hello: 0 not yet, 1 now, 2 done */
} oc;
typedef struct {
    float x, y, size;                    /* the middle of its head, and how big: 1 is a head 38 high from there */
    float squash;                        /* 0: as it is; + wide and low, - tall and thin */
    float tilt, turn;                    /* turns: leaning; and round itself, 0 facing us */
    float reach, thick, wave;            /* the arms: how long and thick (1), and where their wave is, in turns */
    float up;                            /* 0 hanging, 1 raised */
    float curl;                          /* how far they roll up (1) */
    float lookx, looky, mouth;           /* -1..1; the mouth, 0 a smile, 1 wide open */
    const float *len, *whip;             /* 0..1 an arm */
    uint16_t arm, skin, ink, phones;     /* arm 0xFFFF: each its track's; ink: its eyes */
    int32_t block;                       /* over 1: drawn in squares this big */
    uint8_t shut, bare;                  /* its eyes; only its arms */
} octopus_t;
static void blob(const octopus_t *o, int32_t x, int32_t y, int32_t r, uint16_t c)
{
    if (o->block > 1) {
        x -= (x - r) % o->block, y -= (y - r) % o->block;
        r = (2 * r / o->block + 1) * o->block;
        cv_rect(x - r / 2, y - r / 2, r, r, c);
    } else {
        disc(x, y, r, c);
    }
}
static float cosine(float turns) { turns += 0.25f; return fm_sin_turns(turns - fm_floorf(turns)); }
static float sine(float turns) { return fm_sin_turns(turns - fm_floorf(turns)); }
static void oval(const octopus_t *o, float x, float y, float rx, float ry, uint16_t c)
{
    int32_t h = o->block > 1 ? o->block : 1, i, w;
    for (i = -(int32_t)ry; i <= (int32_t)ry; i += h) {
        float u = ((float)i + 0.5f * (float)(h - 1)) / (ry + 0.5f), q = 1.0f - u * u;
        if (q <= 0.0f)
            continue;
        w = (int32_t)(rx * fm_sqrtf(q) + 0.5f);
        w = h > 1 ? (w + h / 2) / h * h : w;
        cv_rect((int32_t)x - w, (int32_t)y + i, 2 * w + 1, h, c);
    }
}
static void draw_arm(const octopus_t *o, uint32_t i)
{
    float side = (float)(2 * (int32_t)i - 7) / 7.0f, way = side < 0.0f ? -1.0f : 1.0f, out = fm_fabsf(side), z = o->size;
    float l = o->reach * z * (26.0f + 44.0f * o->len[i] + 10.0f * out), a, x, y, d = l / 11.0f, w = o->whip[i];
    uint16_t c = o->arm == 0xFFFFu ? COLOR[i] : o->arm;
    uint32_t k;
    x = o->x + side * 25.0f * z * (1.0f + o->squash);
    y = o->y + (24.0f - 9.0f * out * out) * z * (1.0f - 0.6f * o->squash);
    a = way * (0.03f + 0.19f * out + 0.2f * o->up * (0.35f + 0.65f * out) + 0.05f * w) + o->tilt;       /* from straight down, round to its side */
    for (k = 0; k < 12u; k++) {
        float u = (float)k / 11.0f, r = z * o->thick * (10.0f - 6.0f * u);
        float b = a + way * (0.16f * o->up * u - 0.34f * o->curl * (1.0f - 0.8f * o->len[i]) * u * u)
                  + (0.035f + 0.05f * o->len[i]) * sine(o->wave + 0.13f * (float)i - 0.75f * u) * (0.3f + u)
                  - way * 0.16f * w * cosine(0.9f * u - 0.8f * (1.0f - w)) * u;
        blob(o, (int32_t)x, (int32_t)y, (int32_t)fm_maxf(1.0f, r), c);
        if (o->block <= 1 && !o->bare && (k & 1u) && k > 2u && r > 4.0f)        /* its suckers */
            disc((int32_t)(x + cosine(b) * r * 0.35f * way), (int32_t)y, (int32_t)(r * 0.28f), o->arm == 0xFFFFu ? shade(c, 18) : o->skin);
        x += d * sine(b);
        y += d * cosine(b);
    }
}
static void draw_octopus(const octopus_t *o)
{
    static const uint8_t ORDER[NTRACKS] = {0, 7, 2, 5, 1, 6, 3, 4};
    float z = o->size, rx = 34.0f * z * (1.0f + o->squash), ry = 37.0f * z * (1.0f - o->squash), lean = sine(o->tilt), f = cosine(o->turn), sx = sine(o->turn);
    float cx = o->x + lean * 8.0f * z, cy = o->y - 4.0f * z;
    uint32_t i;
    for (i = 0; i < NTRACKS; i++)
        draw_arm(o, ORDER[i]);
    if (o->bare)
        return;
    if (o->phones != o->skin) {          /* the band, behind */
        oval(o, cx + lean * 10.0f * z, cy - 4.0f * z, rx + 5.0f * z, ry + 5.0f * z, o->phones);
    }
    oval(o, cx + lean * 10.0f * z, cy - 1.0f * z, rx, ry, o->skin);
    oval(o, o->x, o->y + 16.0f * z, rx * 0.9f, 17.0f * z * (1.0f - 0.6f * o->squash), o->skin);
    if (f > -0.4f) {                     /* its face, on a round head: each part where the turn takes it */
        float my = o->y + 5.0f * z, ex = cx + sx * rx * 0.86f, m = o->mouth;
        for (i = 0; i < 2u; i++) {
            float way = i ? 1.0f : -1.0f, n = cosine(o->turn + way * 0.065f), r = 7.5f * z;
            float x = cx + sine(o->turn + way * 0.065f) * rx * 0.94f + o->lookx * 3.0f * z;
            if (n < 0.25f)
                continue;
            if (o->shut) {
                cv_rect((int32_t)(x - r * n), (int32_t)my, (int32_t)(2.0f * r * n) + 1, (int32_t)fm_maxf(2.0f, 3.0f * z), o->ink);
                continue;
            }
            oval(o, x, my, r * n, r * 1.25f, o->ink);
            if (o->block <= 1)           /* the light in them, on the side it looks to */
                disc((int32_t)(x + (o->lookx * 3.0f + 1.5f) * z * n), (int32_t)(my + (o->looky * 3.0f - 3.0f) * z), (int32_t)fm_maxf(1.0f, 2.6f * z), o->skin);
        }
        if (f > 0.35f && o->block <= 1) {
            if (m > 0.15f)
                oval(o, ex, my + 14.0f * z, (3.0f + 2.0f * m) * z * f, (1.5f + 5.0f * m) * z, o->ink);
            else
                for (i = 0; i < 9u; i++) {
                    float u = ((float)i - 4.0f) * 0.25f;
                    disc((int32_t)(ex + u * 6.0f * z * f), (int32_t)(my + (14.0f - 3.0f * u * u) * z), (int32_t)fm_maxf(1.0f, 1.3f * z), o->ink);
                }
        }
    }
    if (o->phones != o->skin)            /* and what covers its ears: turned, one comes to the front and the other goes behind */
        for (i = 0; i < 2u; i++) {
            float way = i ? 1.0f : -1.0f;
            if (-way * sx > -0.35f)
                oval(o, cx + way * f * (rx + 1.0f * z), cy + (6.0f + way * lean * 20.0f) * z, (7.0f + 5.0f * fm_fabsf(sx)) * z, 13.0f * z, o->phones);
        }
}
static int blinks(uint32_t ms) { return ms % 4300u < 130u; }
static float arms_move(void)             /* towards how loud each track is, and a lash for each note. The longest */
{
    float most = 0.0f, to = 0.0f, all = 0.0f;
    uint32_t t;
    for (t = 0; t < NTRACKS; t++) {
        float l = fm_sqrtf(fm_clampf(loud[t] * 1.6f, 0.0f, 1.0f));
        oc.len[t] += (l - oc.len[t]) * (l > oc.len[t] ? 0.7f : 0.25f);
        oc.whip[t] = oc.was[t] != hits[t] && !clip.tr[t].mute ? 1.0f : oc.whip[t] * 0.72f;
        oc.was[t] = hits[t];
        most = fm_maxf(most, oc.len[t]);
        to += oc.whip[t] * (float)(2 * (int32_t)t - 7) / 7.0f;
        all += oc.whip[t];
    }
    oc.look += ((all > 0.2f ? to / all : 0.0f) - oc.look) * 0.35f;       /* at the arm that has just moved */
    return most;
}
static float steps_now(uint32_t now)     /* where the music is, in steps and parts of one: seq_step moves only by whole ones */
{
    float f;
    if (oc.step != seq_step) {
        oc.step = seq_step;
        oc.step_t = now;
    }
    f = (float)(now - oc.step_t) * tempo_now() / 15000.0f;
    return seq_step < 0 ? 0.0f : (float)(seq_step % 512) + fm_minf(f, 0.99f);
}
static void octopus_screen(const octopus_t *o, uint16_t paper, uint16_t ring, float beat, const char *word)
{
    int32_t y;
    for (y = 0; y < 240; y += 120) {
        cv_begin(240, 120, paper);
        cv_oy = -y;
        if (ring != paper && beat < 0.9f) {      /* a ring opens with every beat */
            disc(120, 120, 60 + (int32_t)(80.0f * beat), ring);
            disc(120, 120, 60 + (int32_t)(80.0f * beat) - (int32_t)(16.0f * (1.0f - beat)), paper);
        }
        draw_octopus(o);
        if (word)
            text_c(120, 186, &FONT_OX, word, 0xFFFFu);
        cv_oy = 0;
        cv_blit(0, (uint32_t)y);
    }
}
static const float LEN_REST[NTRACKS] = {0.55f, 0.35f, 0.5f, 0.3f, 0.3f, 0.5f, 0.35f, 0.55f}, STILL[NTRACKS];
static octopus_t octopus_new(void)
{
    const octopus_t o = {.x = 120.0f, .y = 100.0f, .size = 1.0f, .reach = 1.0f, .thick = 1.0f, .curl = 1.0f, .len = oc.len, .whip = oc.whip,
                         .arm = 0xFFFFu, .skin = 0xFFFFu, .ink = 0, .phones = RGB(255, 150, 40)};
    return o;
}
void app_splash(void)                    /* before anything else is ready */
{
    octopus_t o = octopus_new();
    o.y = 74.0f, o.wave = 0.2f, o.len = LEN_REST, o.whip = STILL;
    octopus_screen(&o, 0, 0, 1.0f, "OCTO");
}
static int hello(uint32_t now)           /* the first screen comes to life for a moment. Nothing waits for it */
{
    static uint32_t from;
    octopus_t o = octopus_new();
    float u;
    if (!oc.hello) {
        oc.hello = 1;
        from = now;
        oc.touched = now | 1u;
    }
    if (oc.hello == 2u)
        return 0;
    if (now - from >= HELLO_MS || ui.btn || ui.keys || want_play || !octopus_on() || ui.ov_until || oc.touched != (from | 1u)) {
        oc.hello = 2;
        ui.dirty_all = 1;
        return 0;
    }
    if (now - oc.drawn < DANCE_EVERY)
        return 1;
    oc.drawn = now;
    u = (float)(now - from) / (float)HELLO_MS;
    o.y = 74.0f - 14.0f * sine(0.5f * u);
    o.squash = -0.1f * sine(u);
    o.up = sine(0.5f * u);
    o.wave = 0.2f + 1.5f * u;
    o.mouth = sine(0.5f * u);
    o.len = LEN_REST, o.whip = STILL;
    octopus_screen(&o, 0, 0, 1.0f, "OCTO");
    return 1;
}
static void sleep_draw(uint32_t now)
{
    octopus_t o = octopus_new();
    float b = sine((float)(now % 4000u) / 4000.0f);
    uint32_t i, k;
    int32_t y;
    o.y = 132.0f, o.squash = 0.12f + 0.04f * b, o.shut = 1, o.len = STILL, o.whip = STILL;
    o.wave = (float)(now % 9000u) / 9000.0f, o.curl = 1.3f, o.reach = 0.8f;
    for (y = 0; y < 240; y += 120) {
        cv_begin(240, 120, 0);
        cv_oy = -y;
        draw_octopus(&o);
        for (i = 0; i < 3u; i++) {       /* Z, Z, Z: up and away */
            float u = (float)((now + i * 1000u) % 3000u) / 3000.0f;
            k = (uint32_t)(32.0f * sine(0.5f * u));
            text_c(164 + (int32_t)(34.0f * u), 84 - (int32_t)(70.0f * u), u < 0.4f ? &FONT_OS : u < 0.75f ? &FONT_OM : &FONT_OL, "Z", shade(0xFFFFu, k));
        }
        cv_oy = 0;
        cv_blit(0, (uint32_t)y);
    }
}
static void dance_draw(uint32_t now)
{
    octopus_t o = octopus_new();
    float at = steps_now(now), beat = at * 0.25f - fm_floorf(at * 0.25f), two = at * 0.125f - fm_floorf(at * 0.125f), hit = (1.0f - beat) * (1.0f - beat);
    uint32_t bar = (uint32_t)at / 16u, move = bar / 2u % 6u, scene = bar / 4u % 4u;
    uint16_t paper = 0, ring = RGB(46, 46, 46);
    (void)arms_move();
    o.wave = 0.25f * at * 0.5f;
    o.lookx = oc.look, o.looky = 0.6f * hit - 0.2f;
    o.mouth = fm_maxf(oc.whip[1], oc.whip[3]);
    o.shut = (uint8_t)blinks(now);
    o.squash = 0.13f * hit - 0.04f;      /* down on the beat, and up again */
    o.y += 10.0f * hit;
    if (move == 0u) {                    /* from side to side */
        o.x += 26.0f * sine(two);
        o.tilt = 0.045f * sine(two);
    } else if (move == 1u) {             /* jumps */
        float h = sine(0.5f * beat);
        o.y += 14.0f - 34.0f * h;
        o.squash = 0.16f * (1.0f - h) - 0.1f * h;
        o.up = 0.8f * h;
    } else if (move == 2u) {             /* its arms up */
        o.up = 0.75f + 0.25f * hit;
        o.y += 16.0f;
        o.tilt = 0.03f * sine(two);
    } else if (move == 3u) {             /* round and round, once a bar */
        o.turn = at / 16.0f - fm_floorf(at / 16.0f);
        o.up = 0.45f;
        o.curl = 0.4f;
    } else if (move == 4u) {             /* comes and goes */
        o.size = 1.0f + 0.22f * sine(two);
    } else {                             /* swims */
        o.tilt = 0.07f * sine(two);
        o.x += 30.0f * sine(two + 0.1f);
        o.y += 12.0f * sine(2.0f * two);
        o.curl = 0.2f;
    }
    if (scene & 1u) {                    /* every other four bars, a poster: all colour, and its arms black */
        paper = COLOR[(scene + bar / 16u * 3u + (scene == 3u ? 2u : 3u)) % 8u];
        ring = shade(paper, 26);
        o.arm = 0;
        o.phones = 0;
    }
    octopus_screen(&o, paper, ring, beat, 0);
}
static int sounds(void)
{
    uint32_t t;
    for (t = 0; t < NTRACKS; t++)
        if (loud[t] > 0.001f)
            return 1;
    return 0;
}
static int dance(void)                   /* every frame. 1: the screen is the octopus's */
{
    uint32_t now = plat_ms();
    if (hello(now))
        return 1;
    if (!oc.on) {
        if (recording || !octopus_on() || ui.btn || ui.keys || ui.scr == SCR_SET || ui.scr == SCR_PUNCH || ui.scr == SCR_PROJ ||
            (oc.hello == 2u && oc.touched == 0u)) {
            oc.touched = now | 1u;
            return 0;
        }
        if (oc.playing != want_play) {
            oc.playing = want_play;
            oc.touched = now | 1u;
        }
        if (!want_play && sounds())      /* played from outside */
            oc.touched = now | 1u;
        if ((int32_t)(now - oc.touched) < (int32_t)(want_play ? DANCE_AFTER : SLEEP_AFTER))      /* (touched may be 1 ms ahead: | 1) */
            return 0;
        oc.on = want_play ? 1u : 2u;
        overlay_off();
    } else if ((oc.on == 1u) != (want_play != 0) || (oc.on == 2u && sounds())) {      /* the song is over, or it begins from outside */
        oc.on = 0;
        oc.touched = now | 1u;
        ui.dirty_all = 1;
        return 0;
    }
    if (now - oc.drawn < (oc.on == 2u ? 2u * DANCE_EVERY : DANCE_EVERY))
        return 1;
    oc.drawn = now;
    if (oc.on == 2u)
        sleep_draw(now);
    else
        dance_draw(now);
    return 1;
}
/* on the page of the effects to play, while one sounds: black on its colour, and each does something to it */
#define PO_Y 104
#define PO_H 136
static struct { uint32_t drawn, since, was; float wave, still; } po = {.still = 1.0f};
static float po_amt(uint32_t i) { return (float)(punch_amt[i] & 15u) / 15.0f; }
static int po_on(uint32_t i) { return punch_on >> i & 1u; }
static void draw_punch_octopus(void)
{
    uint32_t now = plat_ms(), i;
    float step = 15000.0f / tempo_now(), at = (float)(now - po.since) / step, len[NTRACKS];     /* at: steps */
    octopus_t o = octopus_new();
    o.x = 120.0f, o.y = (float)(PO_Y + 48), o.size = 0.8f, o.wave = po.wave, o.len = len;
    o.arm = o.phones = C_WHITE;
    o.lookx = oc.look, o.mouth = oc.whip[1];
    for (i = 0; i < NTRACKS; i++)
        len[i] = 0.25f + 0.75f * oc.len[i];
    o.shut = (uint8_t)blinks(now);
    if (po_on(PU_REPEAT)) {              /* jumps each time it comes round */
        float l = PUNCH_LEN[punch_amt[PU_REPEAT] & 15u], n = fm_floorf(at / l), f = at / l - n;
        o.x += (n - 2.0f * fm_floorf(n * 0.5f) < 0.5f ? 14.0f : -14.0f) * (1.0f - f);
    }
    if (po_on(PU_REVERSE))               /* leans back; its wave runs the other way (punch_dance) */
        o.tilt = -0.07f;
    if (po_on(PU_SCRATCH)) {             /* turned to and fro, twice a beat */
        float f = at * 0.5f - fm_floorf(at * 0.5f);
        o.tilt = (0.04f + 0.06f * po_amt(PU_SCRATCH)) * fm_sin_turns(f);
        o.turn = 0.12f * fm_sin_turns(f);
    }
    if (po_on(PU_STOP)) {                /* falls asleep */
        for (i = 0; i < NTRACKS; i++)
            len[i] *= po.still;
        o.y += 10.0f * (1.0f - po.still);
        o.squash = 0.15f * (1.0f - po.still);
        o.shut |= po.still < 0.4f;
    }
    if (po_on(PU_PITCH))                 /* high: small; low: big */
        o.size *= fm_exp2f(-(float)PUNCH_SEMI[punch_amt[PU_PITCH] & 15u] / 36.0f);
    if (po_on(PU_LOW)) {
        o.thick *= 1.25f;
        o.reach *= 0.8f - 0.5f * po_amt(PU_LOW);
    }
    if (po_on(PU_HIGH)) {
        o.thick *= 0.7f - 0.4f * po_amt(PU_HIGH);
        o.reach *= 1.15f;
    }
    if (po_on(PU_CRUSH))
        o.block = 4 + (int32_t)(8.0f * po_amt(PU_CRUSH));
    if (po_on(PU_GATE)) {
        float f = at - fm_floorf(at);
        for (i = 0; i < NTRACKS; i++)
            len[i] *= f < 0.5f ? 1.0f : 1.0f - (0.4f + 0.6f * po_amt(PU_GATE));
    }
    if (po_on(PU_VERB))                  /* a room round it */
        for (i = 0; i < 3u; i++)
            disc(120, PO_Y + 60, 38 + (int32_t)((float)(3u - i) * (4.0f + 7.0f * po_amt(PU_VERB))), shade(C_BLACK, 22u + 3u * i));
    if (po_on(PU_ECHO)) {                /* its arms again behind it, a little later */
        octopus_t e = o;
        e.arm = shade(C_BLACK, 20);
        e.bare = 1;
        e.reach *= 1.1f + 0.25f * po_amt(PU_ECHO);
        e.wave -= 0.2f;
        e.up += 0.15f;
        draw_octopus(&e);
    }
    draw_octopus(&o);
}
static void punch_dance(void)            /* every frame while that page is there */
{
    uint32_t now = plat_ms(), dt = now - po.drawn;
    if (!punch_on || !octopus_on()) {
        po.was = 0;
        return;
    }
    if (punch_on != po.was) {
        if (!po.was)
            po.still = 1.0f;
        po.was = punch_on;
        po.since = now;
    }
    if (dt < 60u || ui.ov_until || ui.names)
        return;
    po.drawn = now;
    dt = dt > 200u ? 200u : dt;
    (void)arms_move();
    if (po_on(PU_STOP))
        po.still = fm_maxf(0.0f, po.still - (float)dt / (120.0f + 600.0f * po_amt(PU_STOP)));
    else
        po.still = 1.0f;
    po.wave += (float)dt * 0.00065f * (po_on(PU_REVERSE) ? -2.0f : po_on(PU_STOP) ? po.still : 1.0f);
    po.wave -= fm_floorf(po.wave);
    draw_rows(PO_Y, PO_H);
}
static uint32_t dance_lights(uint8_t *lv)        /* two white keys and a black one a track */
{
    uint32_t i, m = 0;
    for (i = 0; i < 16u; i++) {
        uint32_t v = (uint32_t)(64.0f * oc.len[i / 2u] * oc.len[i / 2u]);
        lv[WHITE[i]] = (uint8_t)((v < 4u ? 0u : v) | LEVEL_GLOW);
        m |= 1u << WHITE[i];
        if (i < NTRACKS) {
            v = (uint32_t)(64.0f * oc.len[i] * oc.len[i]);
            lv[BLACK[i]] = (uint8_t)((v < 4u ? 0u : v) | LEVEL_GLOW);
            m |= 1u << BLACK[i];
        }
    }
    return m;
}
static int dance_wake(uint32_t btn, uint32_t keys)      /* something touched: back to the screen it was on. 1: that is all it does */
{
    uint32_t e, turned = 0, any = (btn & ~ui.btn) | (keys & ~ui.keys), play = (btn & ~ui.btn) >> B_PLAY & 1u;
    if (!oc.on) {
        if (any || btn || keys)
            oc.touched = plat_ms() | 1u;
        return 0;
    }
    for (e = 0; e < NE; e++)
        turned |= plat_enc((int)e) != 0;
    if (!any && !turned)
        return 0;
    play |= oc.on == 2u && !(btn & ~ui.btn) && (keys & ~ui.keys) && !keys_steps();       /* asleep: a note is played as well */
    oc.on = 0;
    oc.touched = plat_ms() | 1u;
    oc.woke = turned ? plat_ms() : 0u;
    ui.dirty_all = 1;
    return !play;                        /* (PLAY starts or stops the music as well) */
}
