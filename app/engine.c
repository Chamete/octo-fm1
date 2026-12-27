/* The sound engines. Every track is one voice, in stereo; a voice is only touched by the core that renders it. */
#define SRATE 44100.0f
#define CHUNK 16u                        /* frames between two looks at the slow things: filters, pitch, envelopes */


#define NCHORD 9u
static const char *const CHORD_NAME[NCHORD] = {"MIN", "MAJ", "MIN7", "MAJ7", "MIN9", "SUS2", "SUS4", "5TH", "OCT"};
static const uint8_t CHORD[NCHORD][4] = {{0, 3, 7, 12}, {0, 4, 7, 12}, {0, 3, 7, 10}, {0, 4, 7, 11}, {0, 3, 10, 14},
                                         {0, 2, 7, 12}, {0, 5, 7, 12}, {0, 7, 12, 19}, {0, 12, 12, 24}};
#define NRATIO 12u
static const char *const RATIO_NAME[NRATIO] = {"0.5", "1", "1.4", "2", "2.7", "3", "3.5", "4", "5", "6.3", "7", "9"};
static const float RATIO[NRATIO] = {0.5f, 1.0f, 1.414f, 2.0f, 2.756f, 3.0f, 3.5f, 4.0f, 5.0f, 6.27f, 7.0f, 9.0f};

#define NWAVE 2u
static const char *const WAVE_NAME[NWAVE] = {"SAW", "SQR"};
#define NTUNE 25u
static const char *const TUNE_NAME[NTUNE] = {"-12", "-11", "-10", "-9", "-8", "-7", "-6", "-5", "-4", "-3", "-2", "-1", "0",
    "+1", "+2", "+3", "+4", "+5", "+6", "+7", "+8", "+9", "+10", "+11", "+12"};

static const preset_t P_KICK[] = {       /* TUNE DECAY PUNCH DRIVE | CLICK SWEEP */
    {"PUNCHY",  {58, 58, 78, 34, 62, 50}},
    {"DEEP",    {40, 72, 48, 14, 26, 58}},
    {"808",     {38, 98, 36, 26, 18, 34}},
    {"HARD",    {62, 56, 100, 92, 88, 62}},
    {"HOUSE",   {52, 62, 62, 44, 44, 40}},
    {"RUMBLE",  {34, 106, 60, 78, 30, 84}},
    {"TIGHT",   {66, 40, 88, 40, 80, 36}},
};
static const preset_t P_SNARE[] = {      /* TUNE DECAY SNAP TONE | DRIVE CRACK */
    {"CRISP",   {66, 50, 78, 84, 30, 72}},
    {"FAT",     {44, 62, 58, 48, 58, 50}},
    {"TRAP",    {84, 44, 88, 104, 44, 96}},
    {"DUST",    {52, 42, 70, 30, 74, 34}},
    {"RIM",     {108, 24, 14, 90, 36, 110}},
    {"LONG",    {58, 86, 86, 72, 20, 58}},
};
static const preset_t P_CLAP[] = {       /* TONE DECAY SPREAD WIDTH | DRIVE */
    {"CLAP",    {62, 56, 58, 70, 24}},
    {"TIGHT",   {78, 34, 30, 50, 30}},
    {"WIDE",    {54, 74, 86, 127, 16}},
    {"SNAP",    {104, 26, 10, 60, 40}},
};
static const preset_t P_HAT[] = {        /* TUNE DECAY METAL TONE | WIDTH DRIVE */
    {"CLOSED",  {64, 24, 60, 84, 30, 24}},
    {"OPEN",    {62, 74, 66, 78, 60, 20}},
    {"SHAKER",  {64, 36, 0, 58, 50, 0}},
    {"TICK",    {96, 10, 80, 100, 20, 50}},
    {"RIDE",    {44, 100, 110, 64, 80, 10}},
    {"NOISE",   {64, 46, 14, 40, 110, 60}},
};
static const preset_t P_PERC[] = {       /* TUNE DECAY FM RATIO | SWEEP NOISE */
    {"TOM",     {44, 62, 14, 1, 40, 6}},
    {"WOOD",    {86, 26, 40, 4, 10, 4}},
    {"BELL",    {92, 78, 52, 6, 0, 0}},
    {"BLIP",    {100, 24, 20, 3, 30, 0}},
    {"ZAP",     {70, 44, 30, 1, 127, 0}},
    {"GLITCH",  {74, 30, 120, 9, 60, 40}},
    {"CONGA",   {62, 46, 18, 2, 18, 8}},
};
static const preset_t P_BASS[] = {       /* FREQ RESO ENV DECAY | SHAPE SUB DRIVE ATTACK */
    {"DEEP",    {34, 20, 40, 78, 20, 90, 36, 4}},
    {"ACID",    {30, 108, 84, 60, 0, 0, 70, 0}},
    {"REESE",   {50, 30, 20, 100, 96, 60, 84, 6}},
    {"RUBBER",  {26, 62, 72, 52, 110, 70, 30, 0}},
    {"GRIT",    {58, 44, 50, 70, 64, 50, 120, 0}},
    {"SUB",     {14, 0, 10, 86, 0, 127, 20, 6}},
};
static const preset_t P_SUPER[] = {      /* FREQ DETUNE ENV DECAY | RESO WIDTH SUB ATTACK */
    {"LEAD",    {92, 50, 30, 88, 20, 90, 20, 2}},
    {"PLUCK",   {44, 44, 84, 56, 34, 80, 30, 0}},
    {"HUGE",    {112, 80, 0, 104, 6, 127, 60, 10}},
    {"SOFT",    {56, 36, 20, 104, 10, 110, 40, 70}},
    {"HOOVER",  {80, 110, 40, 84, 50, 100, 90, 20}},
};
static const preset_t P_CHORD[] = {      /* CHORD FREQ ENV DECAY | DETUNE RESO WIDTH ATTACK */
    {"STAB",    {2, 52, 66, 62, 34, 40, 90, 0}},
    {"HOUSE",   {4, 60, 50, 54, 24, 30, 80, 0}},
    {"PAD",     {3, 58, 16, 116, 50, 14, 127, 92}},
    {"DUB",     {0, 40, 60, 70, 20, 72, 100, 0}},
    {"BRIGHT",  {1, 96, 30, 78, 60, 16, 110, 2}},
};
static const preset_t P_FM[] = {         /* RATIO FM ENV DECAY | FEEDBK DETUNE SUB ATTACK */
    {"KEYS",    {1, 34, 90, 88, 10, 24, 0, 0}},
    {"BELL",    {6, 50, 80, 104, 0, 30, 0, 0}},
    {"GLASS",   {8, 26, 110, 84, 0, 50, 10, 0}},
    {"GROWL",   {0, 90, 60, 80, 70, 40, 60, 6}},
    {"PLUCK",   {5, 60, 120, 58, 20, 16, 30, 0}},
    {"METAL",   {9, 74, 70, 70, 50, 60, 0, 0}},
};
static const preset_t P_WAVE[] = {       /* SHAPE FOLD ENV DECAY | DETUNE SUB TONE ATTACK */
    {"SOFT",    {20, 20, 40, 88, 24, 40, 70, 4}},
    {"FOLD",    {0, 78, 84, 74, 30, 40, 90, 0}},
    {"HOLLOW",  {70, 30, 30, 90, 50, 30, 64, 20}},
    {"BITE",    {110, 90, 70, 60, 20, 60, 100, 0}},
    {"AIR",     {40, 44, 20, 108, 80, 10, 54, 84}},
};
static const preset_t P_ACID[] = {       /* FREQ RESO ENV DECAY | ACC WAVE DIST TUNE */
    {"CLASSIC", {44, 96, 72, 56, 90, 0, 16, 12}},
    {"RAVE",    {34, 118, 66, 70, 80, 1, 44, 12}},
    {"SQUELCH", {24, 124, 110, 40, 110, 0, 24, 12}},
    {"DARK",    {20, 70, 36, 44, 70, 1, 10, 12}},
    {"SCREAM",  {66, 122, 84, 90, 120, 0, 110, 12}},
    {"HOLLOW",  {52, 60, 50, 50, 80, 1, 0, 12}},
};
#define COUNT(a) ((uint8_t)(sizeof(a) / sizeof((a)[0])))
#define K(name) {name, 0, 128}
#define NO {0, 0, 0}
const engine_t ENGINE[NENG] = {
    {"KICK", {K("TUNE"), K("DECAY"), K("PUNCH"), K("DRIVE"), K("CLICK"), K("SWEEP"), NO, NO}, 1, P_KICK, COUNT(P_KICK)},
    {"SNARE", {K("TUNE"), K("DECAY"), K("SNAP"), K("TONE"), K("DRIVE"), K("CRACK"), NO, NO}, 1, P_SNARE, COUNT(P_SNARE)},
    {"CLAP", {K("TONE"), K("DECAY"), K("ROOM"), K("WIDTH"), K("DRIVE"), NO, NO, NO}, 1, P_CLAP, COUNT(P_CLAP)},
    {"HAT", {K("TUNE"), K("DECAY"), K("METAL"), K("TONE"), K("WIDTH"), K("DRIVE"), NO, NO}, 1, P_HAT, COUNT(P_HAT)},
    {"PERC", {K("TUNE"), K("DECAY"), K("FM"), {"RATIO", RATIO_NAME, NRATIO}, K("SWEEP"), K("NOISE"), NO, NO}, 1,
     P_PERC, COUNT(P_PERC)},
    {"BASS", {K("FREQ"), K("RESO"), K("ENV"), K("DECAY"), K("SHAPE"), K("SUB"), K("DRIVE"), K("ATK")}, 3,
     P_BASS, COUNT(P_BASS)},
    {"SUPER", {K("FREQ"), K("DETUN"), K("ENV"), K("DECAY"), K("RESO"), K("WIDTH"), K("SUB"), K("ATK")}, 3,
     P_SUPER, COUNT(P_SUPER)},
    {"CHORD", {{"CHORD", CHORD_NAME, NCHORD}, K("FREQ"), K("ENV"), K("DECAY"), K("DETUN"), K("RESO"), K("WIDTH"),
     K("ATK")}, 3, P_CHORD, COUNT(P_CHORD)},
    {"FM", {{"RATIO", RATIO_NAME, NRATIO}, K("FM"), K("ENV"), K("DECAY"), K("FEEDB"), K("DETUN"), K("SUB"),
     K("ATK")}, 3, P_FM, COUNT(P_FM)},
    {"WAVE", {K("SHAPE"), K("FOLD"), K("ENV"), K("DECAY"), K("DETUN"), K("SUB"), K("TONE"), K("ATK")}, 3,
     P_WAVE, COUNT(P_WAVE)},
    {"ACID", {K("FREQ"), K("RESO"), K("ENV"), K("DECAY"), K("ACC"), {"WAVE", WAVE_NAME, NWAVE}, K("DIST"),
     {"TUNE", TUNE_NAME, NTUNE}}, 3, P_ACID, COUNT(P_ACID)},
};
#undef K
#undef NO

typedef struct { float a, b; } svf_t;
typedef struct {
    float inc, inc_to, slide;            /* pitch in turns a frame, where it goes, how fast */
    float vel;
    float env, amp, fen, pen, pen2;      /* level, level smoothed, filter, two pitch envelopes */
    float ph[8], fb;
    svf_t f[4];
    float lastl, lastr, dl, dr;          /* the old tail fades under a new note */
    uint32_t rnd, age;                   /* age: frames since the note began */
    int32_t hold;                        /* frames its level still holds before DECAY; ACID: its gate */
    float acc;                           /* 1: accented */
    uint8_t on, engine, released, held;
    uint16_t lock_on;                    /* the step's own parameters: one bit each, and their values */
    uint8_t lock_v[NLOCKPAR];
    float p[NPAR];                       /* the parameters now: 0..1, a list's its number */
    float m[NMOD];                       /* what LFO and ENV add to each of theirs (VOL: a factor; PITCH: semitones) */
    float men, lfo, vl, vr;              /* ENV and LFO now; the level they give each side, less 1 */
    uint8_t rising, modded;
} voice_t;
static voice_t voice[NTRACKS];
volatile uint8_t hits[NTRACKS], sung[NTRACKS];

/* ----------------------------------------------------------------- parts --- */
#define INL static inline __attribute__((always_inline))
INL float white(voice_t *v)
{
    v->rnd ^= v->rnd << 13;
    v->rnd ^= v->rnd >> 17;
    v->rnd ^= v->rnd << 5;
    return (float)(int32_t)v->rnd * (1.0f / 2147483648.0f);
}
INL float wrap(float p) { return p >= 1.0f ? p - 1.0f : p; }
INL float mixf(float a, float b, float x) { return a + (b - a) * x; }
static float ms_k(float ms) { return fm_expf(-1000.0f / (ms * SRATE)); }       /* a fall's factor a frame: time constant */
static float fall_k(float d, float t0, float oct)   /* d 0..1: t0 seconds .. t0 * 2^oct to -60 dB */
{
    return fm_exp2f(-9.97f / (t0 * fm_exp2f(d * oct) * SRATE));
}
INL float blep(float p, float d)         /* smooths a saw's step: far less aliasing */
{
    if (p < d) {
        p /= d;
        return p + p - p * p - 1.0f;
    }
    if (p > 1.0f - d) {
        p = (p - 1.0f) / d;
        return p * p + p + p + 1.0f;
    }
    return 0.0f;
}
INL float saw_at(float p, float d) { return 2.0f * p - 1.0f - blep(p, d); }

typedef struct { float g, k, a; } coef_t;
static coef_t coef(float hz, float res)  /* res 0..1 */
{
    coef_t c;
    c.g = fm_tanf(3.1415927f * fm_clampf(hz, 20.0f, 17000.0f) / SRATE);
    c.k = 1.9f - 1.8f * res;
    c.a = 1.0f / (1.0f + c.g * (c.g + c.k));
    return c;
}
INL void svf(svf_t *s, const coef_t *c, float x, float *lp, float *bp, float *hp)
{
    float h = (x - (c->g + c->k) * s->a - s->b) * c->a, b = c->g * h + s->a, l;
    s->a = c->g * h + b;
    l = c->g * b + s->b;
    s->b = c->g * b + l;
    *lp = l;
    *bp = b;
    *hp = h;
}

/* ----------------------------------------------------------------- notes --- */
static void voice_params(voice_t *v, const track_t *t)      /* each block: a knob turned is heard on a ringing note */
{
    uint32_t i;
    for (i = 0; i < NPAR; i++) {
        const param_t *k = &ENGINE[v->engine].k[i];
        uint32_t x = v->lock_on >> i & 1u ? v->lock_v[i] : t->p[i];
        if (k->list && x >= k->n)        /* the UI may be half way through changing the engine */
            x = k->n - 1u;
        v->p[i] = k->list ? (float)x : (float)x / 127.0f;
        if (v->modded && !k->list)
            v->p[i] = fm_clampf(v->p[i] + v->m[i], 0.0f, 1.0f);
    }
}

static void voice_on(voice_t *v, const track_t *t, int32_t note, uint32_t vel, int glide, int accent, int32_t hold, int held)
{
    float to, was, lv = (float)vel / 127.0f;
    int fresh = !v->on || v->engine != t->engine, i;
    if (v->engine != t->engine)
        for (i = 0; i < 4; i++)
            v->f[i].a = v->f[i].b = 0.0f;
    v->engine = t->engine;
    voice_params(v, t);
    to = fm_minf(440.0f * fm_exp2f((float)(note - 69) / 12.0f), 8000.0f) / SRATE;
    v->inc_to = to;
    if (!glide || v->inc <= 0.0f)
        v->inc = to;
    v->slide = 0.0f;
    if (glide)
        v->slide = 1.0f - fm_expf(-(float)CHUNK / ((t->engine == ENG_ACID ? 0.022f : 0.045f) * SRATE));    /* there in 60 or 150 ms */
    was = v->vel;
    v->acc = accent ? 1.0f : 0.0f;
    v->hold = hold;
    v->vel = lv * fm_sqrtf(lv) * (accent && t->engine != ENG_ACID ? 1.5f : 1.0f);    /* ACID has its own accent */
    v->dl += v->lastl;
    v->dr += v->lastr;
    if (t->engine < ENG_SYNTH || ((t->engine == ENG_FM || t->engine == ENG_WAVE) && !(glide && v->on))) {
        for (i = 0; i < 8; i++)
            v->ph[i] = 0.0f;
        for (i = 0; i < 4; i++)
            v->f[i].a = v->f[i].b = 0.0f;
        v->amp = 0.0f;
    } else {
        v->dl = v->dr = 0.0f;            /* its oscillators run on: nothing to hide */
        if (!fresh && v->vel > 0.0f)
            v->amp *= was / v->vel;      /* louder or softer than the note still ringing: from its level, no click */
        if (fresh && t->engine < ENG_FM)
            for (i = 0; i < 8; i++)      /* spread out, so a stack of saws does not start as one click */
                v->ph[i] = (float)i * 0.381966f - fm_floorf((float)i * 0.381966f);
        if (fresh && t->engine == ENG_ACID)
            v->ph[0] = v->ph[1] = v->ph[2] = v->env = 0.0f;
    }
    if (!(glide && v->on && v->env > 0.2f)) {
        v->men = 0.0f;
        v->rising = 1;
        v->fen = 1.0f;                   /* tied to the note before: its filter carries on, as an acid line's */
    }
    v->env = v->pen = v->pen2 = 1.0f;
    v->fb = 0.0f;
    v->age = 0;
    v->released = 0;
    v->held = (uint8_t)held;
    v->on = 1;
    sung[v - voice] = (uint8_t)(note < 1 ? 1 : note > 127 ? 127 : note);
    hits[v - voice]++;                   /* (each track's by one core alone) */
}
static void voice_off(voice_t *v)
{
    v->released = 1;
    v->hold = 0;
    v->held = 0;
}

/* ----------------------------------------------------------------- drums --- */
static void kick(voice_t *v, float *l, float *r, uint32_t n)
{
    float f0 = 32.0f * fm_exp2f(v->p[0] * 1.8f) / SRATE * (v->inc * (SRATE / 261.6256f));
    float k = v->hold > 0 ? 1.0f : fall_k(v->p[1], 0.12f, 4.6f), k1 = ms_k(5.0f), k2 = ms_k(16.0f + 60.0f * v->p[5]);
    float fast = 11.0f * v->p[2], slow = 0.4f + 2.6f * v->p[2] * (0.4f + v->p[5]);
    float d = 1.0f + 9.0f * v->p[3] * v->p[3], back = 0.92f / fm_tanhf(d * 0.95f), ck = v->p[4] * 0.55f;
    uint32_t i;
    for (i = 0; i < n; i++) {
        float x, w = white(v), a = fm_minf(v->env * 1.7f, 1.0f);     /* full for a moment, then it falls */
        v->ph[0] = wrap(v->ph[0] + fm_minf(f0 * (1.0f + fast * v->pen + slow * v->pen2), 0.4f));
        x = fm_sin_turns(v->ph[0]) * a;
        x += (w - v->fb) * v->pen * v->pen * ck;                      /* the beater */
        v->fb = w;
        x = fm_tanhf(x * d + v->p[3] * 0.12f * a) * back;
        v->env *= k;
        v->pen *= k1;
        v->pen2 *= k2;
        l[i] = r[i] = x;
    }
}

static void snare(voice_t *v, float *l, float *r, uint32_t n)
{
    float f = 185.0f * fm_exp2f((v->p[0] - 0.5f) * 2.0f) / SRATE * (v->inc * (SRATE / 261.6256f));
    float kb = fall_k(v->p[1], 0.06f, 3.2f), kn = v->hold > 0 ? 1.0f : fall_k(v->p[1], 0.07f, 4.2f), k1 = ms_k(7.0f);
    float body = 0.95f * (1.0f - 0.65f * v->p[2]), hiss = 0.25f + 1.5f * v->p[2], d = 1.0f + 5.0f * v->p[4];
    float back = 0.95f / fm_tanhf(d * 0.9f), crack = v->p[5] * 0.9f;
    coef_t hp = coef(500.0f * fm_exp2f(v->p[3] * 2.6f), 0.15f), bp = coef(2600.0f * fm_exp2f(v->p[3] * 1.5f), 0.45f);
    uint32_t i;
    for (i = 0; i < n; i++) {
        float w = white(v), w2 = white(v), a, b, h, q, x, s = 1.0f + 1.4f * v->pen;
        v->ph[0] = wrap(v->ph[0] + f * s);
        v->ph[1] = wrap(v->ph[1] + f * 1.78f * s);
        x = (fm_sin_turns(v->ph[0]) + 0.55f * fm_sin_turns(v->ph[1])) * v->fen * body;
        w = v->ph[6] += (w - v->ph[6]) * 0.72f;                       /* darker at the very top: less hiss */
        w2 = v->ph[7] += (w2 - v->ph[7]) * 0.72f;
        svf(&v->f[0], &hp, w, &a, &b, &h);
        svf(&v->f[1], &bp, w, &a, &q, &b);
        x += (h * 0.6f + q * 0.8f) * v->env * hiss * 0.75f;
        x += h * v->pen * crack;
        x = fm_tanhf(x * d) * back;
        svf(&v->f[2], &hp, w2, &a, &b, &h);
        h *= v->env * hiss * 0.10f;      /* a little air on either side */
        l[i] = x + h;
        r[i] = x - h;
        v->env *= kn;
        v->fen *= kb;
        v->pen *= k1;
    }
}

static void clap(voice_t *v, float *l, float *r, uint32_t n)
{
    float f = 750.0f * fm_exp2f(v->p[0] * 2.0f) * (v->inc * (SRATE / 261.6256f)), wd = v->p[3];
    float k = v->hold > 0 ? 1.0f : fall_k(v->p[1], 0.09f, 4.0f), k1 = ms_k(4.5f), d = 4.5f + 12.0f * v->p[4];
    uint32_t gap = (uint32_t)((0.005f + 0.011f * v->p[2]) * SRATE), i;
    coef_t bp = coef(f, 0.55f), hp = coef(f * 0.55f, 0.0f);
    for (i = 0; i < n; i++) {
        float w = white(v), w2 = mixf(w, white(v), wd), a, b, c, e;
        if (v->age < 3u * gap) {         /* three hands, then the crowd's tail */
            if (v->age % gap == 0u)
                v->pen = 1.0f;
            e = v->pen;
        } else {
            if (v->age == 3u * gap)
                v->pen = v->env = 1.0f;
            v->env *= k;
            e = 0.5f * v->pen + 0.5f * v->env;
        }
        v->pen *= k1;
        v->age++;
        svf(&v->f[0], &bp, w, &a, &b, &c);
        svf(&v->f[1], &hp, b, &a, &b, &c);
        l[i] = fm_tanhf((b + c) * e * d) * 0.8f;
        svf(&v->f[2], &bp, w2, &a, &b, &c);
        svf(&v->f[3], &hp, b, &a, &b, &c);
        r[i] = fm_tanhf((b + c) * e * d) * 0.8f;
    }
}

static void hat(voice_t *v, float *l, float *r, uint32_t n)
{
    static const float F[6] = {263.0f, 400.0f, 421.0f, 474.0f, 587.0f, 845.0f};
    float tune = 1.25f * fm_exp2f((v->p[0] - 0.5f) * 2.0f) * v->inc / 261.6256f, m = v->p[2];
    float k = v->hold > 0 ? 1.0f : fall_k(v->p[1], 0.035f, 5.8f), k1 = ms_k(2.5f), d = 1.7f + 6.0f * v->p[5], wd = v->p[4];
    coef_t hp = coef(2600.0f * fm_exp2f(v->p[3] * 1.7f), 0.5f);
    uint32_t i, j;
    for (i = 0; i < n; i++) {
        float x = 0.0f, y = 0.0f, a, b, h, w = white(v), w2 = white(v), e = v->env * (0.75f + 0.6f * v->pen);
        for (j = 0; j < 6u; j++) {       /* six squares out of tune, three a side */
            float s;
            v->ph[j] = wrap(v->ph[j] + fm_minf(F[j] * tune * 4.0f, 0.45f));
            s = v->ph[j] < 0.5f ? 0.34f : -0.34f;
            if (j & 1u) y += s; else x += s;
        }
        a = x * y * 3.0f;                /* ringing against each other: the metal */
        b = mixf(w, w2, wd);
        x = mixf(w * 0.8f, a + 0.45f * x + 0.25f * w, m);
        y = mixf(b * 0.8f, a + 0.45f * y + 0.25f * b, m);
        svf(&v->f[0], &hp, x, &a, &b, &h);
        svf(&v->f[1], &hp, h, &a, &b, &h);
        h = v->ph[6] += (h + 0.5f * b - v->ph[6]) * 0.55f;            /* a peak at the edge, and less air */
        l[i] = fm_tanhf(h * e * d) * 0.9f;
        svf(&v->f[2], &hp, mixf(x, y, wd), &a, &b, &h);
        svf(&v->f[3], &hp, h, &a, &b, &h);
        h = v->ph[7] += (h + 0.5f * b - v->ph[7]) * 0.55f;
        r[i] = fm_tanhf(h * e * d) * 0.9f;
        v->env *= k;
        v->pen *= k1;
    }
}

static void perc(voice_t *v, float *l, float *r, uint32_t n)
{
    float f = fm_minf(55.0f * fm_exp2f(v->p[0] * 4.6f) * v->inc / 261.6256f, 0.2f), q = RATIO[(uint32_t)v->p[3]];
    float k = v->hold > 0 ? 1.0f : fall_k(v->p[1], 0.04f, 5.6f), k1 = ms_k(9.0f + 30.0f * v->p[4]), k2 = fall_k(v->p[1], 0.03f, 4.2f);
    float ix = v->p[2] * v->p[2] * 1.6f, sw = 5.0f * v->p[4] * v->p[4] + 0.6f * v->p[4], nz = v->p[5];
    uint32_t i;
    for (i = 0; i < n; i++) {
        float s = f * (1.0f + sw * v->pen), m, x;
        v->ph[1] = wrap(v->ph[1] + fm_minf(s * q, 0.49f));
        m = fm_sin_turns(v->ph[1]) * ix * v->pen2;
        v->ph[0] = wrap(v->ph[0] + fm_minf(s, 0.49f));
        x = fm_sin_turns(v->ph[0] + m) * v->env + white(v) * nz * v->pen2 * 0.5f;
        l[i] = r[i] = fm_tanhf(x * 1.15f) * 0.9f;
        v->env *= k;
        v->pen *= k1;
        v->pen2 *= k2;
    }
}

/* ---------------------------------------------------------------- synths --- */
typedef struct { float inc, cut, ka, kd, kf; } synth_t;

static void synth_chunk(voice_t *v, synth_t *s, float freq, float env, float decay, float attack)
{
    v->inc += (v->inc_to - v->inc) * v->slide;
    s->inc = v->inc;
    s->cut = 45.0f * fm_exp2f(fm_minf(freq * 8.4f + (env + 0.25f * v->acc) * 6.0f * v->fen * v->fen, 8.6f));
    s->ka = 1.0f - fm_expf(-1.0f / ((0.0012f + 0.6f * attack * attack) * SRATE));
    s->kd = v->released ? ms_k(45.0f) : fall_k(decay, 0.11f, 6.4f);
    if (v->hold > 0 || (v->held && decay > 0.93f))
        s->kd = 1.0f;                    /* a long step; or DECAY at the top: a held key holds */
    s->kf = fall_k(decay, 0.10f, 4.8f);
}
INL float synth_amp(voice_t *v, const synth_t *s)
{
    v->env *= s->kd;
    v->fen *= s->kf;
    v->amp += (v->env - v->amp) * s->ka;
    return v->amp;
}

static void bass(voice_t *v, float *l, float *r, uint32_t n)
{
    uint32_t i, j, m;
    float sq = v->p[4], sub = v->p[5] * 0.95f, d = 1.0f + 6.0f * v->p[6] * v->p[6], back = 0.95f / fm_tanhf(d * 0.75f);
    for (i = 0; i < n; i += m) {
        synth_t s;
        coef_t c, c2;
        m = n - i < CHUNK ? n - i : CHUNK;
        synth_chunk(v, &s, v->p[0], v->p[2], v->p[3], v->p[7]);
        c = coef(s.cut, 0.15f);
        c2 = coef(s.cut, v->p[1]);
        for (j = 0; j < m; j++) {
            float a = synth_amp(v, &s), x, b, h, q, d2 = s.inc * 1.0065f;
            v->ph[0] = wrap(v->ph[0] + s.inc);
            v->ph[1] = wrap(v->ph[1] + s.inc * 0.5f);
            v->ph[2] = wrap(v->ph[2] + d2);
            x = saw_at(v->ph[0], s.inc);
            q = x - saw_at(wrap(v->ph[0] + 0.5f), s.inc);              /* a square: two saws */
            x = mixf(x, 0.6f * q + 0.55f * saw_at(v->ph[2], d2), sq) * 0.6f;
            svf(&v->f[0], &c, fm_tanhf(x * d) * back, &x, &b, &h);     /* four poles */
            svf(&v->f[1], &c2, x, &x, &b, &h);
            x = x + fm_sin_turns(v->ph[1]) * sub;                      /* the sub goes around the filter */
            l[i + j] = r[i + j] = fm_tanhf(x * 1.1f) * a;
        }
    }
}

static void saws(voice_t *v, float *l, float *r, uint32_t n, int chord)
{
    static const float SPREAD[7] = {0.0f, -0.0195f, 0.0199f, -0.0627f, 0.0620f, -0.1100f, 0.1075f};
    static const float PAN[8] = {0.0f, -0.5f, 0.5f, 0.8f, -0.8f, -1.0f, 1.0f, 0.0f};
    float det = chord ? v->p[4] : v->p[1], wd = chord ? v->p[6] : v->p[5], up[8], gl[8], gr[8], sub = chord ? 0.0f : v->p[6] * 0.6f;
    uint32_t i, j, k, m, nv = chord ? 8u : 7u;
    float up1 = 1.3f + 1.6f * (1.0f - (chord ? v->p[1] : v->p[0]));    /* a closed filter takes level away */
    det = det * det * 0.9f + 0.03f * det;
    for (k = 0; k < nv; k++) {
        float pan = PAN[k] * wd;
        if (chord)
            pan = (k & 1u ? 0.9f : -0.9f) * wd * (k & 2u ? 1.0f : 0.5f);
        up[k] = chord ? fm_exp2f((float)CHORD[(uint32_t)v->p[0]][k >> 1] / 12.0f) * (1.0f + (k & 1u ? 0.016f : -0.016f) * det)
                      : 1.0f + SPREAD[k] * det;
        gl[k] = 0.27f * (1.0f - 0.75f * fm_maxf(pan, 0.0f));
        gr[k] = 0.27f * (1.0f + 0.75f * fm_minf(pan, 0.0f));
    }
    for (i = 0; i < n; i += m) {
        synth_t s;
        coef_t c;
        m = n - i < CHUNK ? n - i : CHUNK;
        if (chord)
            synth_chunk(v, &s, v->p[1], v->p[2], v->p[3], v->p[7]);
        else
            synth_chunk(v, &s, v->p[0], v->p[2], v->p[3], v->p[7]);
        c = coef(s.cut, chord ? v->p[5] : v->p[4]);
        for (j = 0; j < m; j++) {
            float a = synth_amp(v, &s), x = 0.0f, y = 0.0f, b, h;
            for (k = 0; k < nv; k++) {
                float d = s.inc * up[k], w;
                v->ph[k] = wrap(v->ph[k] + d);
                w = saw_at(v->ph[k], d);
                x += w * gl[k];
                y += w * gr[k];
            }
            if (!chord) {
                v->ph[7] = wrap(v->ph[7] + s.inc * 0.5f);
                b = fm_sin_turns(v->ph[7]) * sub;
                x += b;
                y += b;
            }
            svf(&v->f[0], &c, x, &x, &b, &h);
            svf(&v->f[1], &c, y, &y, &b, &h);
            l[i + j] = fm_tanhf(x * up1) * a;
            r[i + j] = fm_tanhf(y * up1) * a;
        }
    }
}

static void fm(voice_t *v, float *l, float *r, uint32_t n)
{
    float q = RATIO[(uint32_t)v->p[0]], fb = v->p[4] * v->p[4] * 0.32f, dt = 1.0f + 0.008f * v->p[5], sub = v->p[6] * 0.7f;
    uint32_t i, j, m;
    for (i = 0; i < n; i += m) {
        synth_t s;
        float ix, dm;
        m = n - i < CHUNK ? n - i : CHUNK;
        synth_chunk(v, &s, 0.0f, 0.0f, v->p[3], v->p[7]);
        ix = v->p[1] * v->p[1] * 1.5f * mixf(1.0f, v->fen, v->p[2]) * (1.0f + 0.4f * v->acc);
        dm = fm_minf(s.inc * q, 0.45f);
        ix *= fm_clampf(1.6f - 4.0f * dm, 0.15f, 1.0f);                /* high notes: less, or it folds over */
        for (j = 0; j < m; j++) {
            float a = synth_amp(v, &s), w, x, y, b;
            v->ph[2] = wrap(v->ph[2] + dm);
            v->ph[3] = wrap(v->ph[3] + dm * dt);
            w = fm_sin_turns(v->ph[2] + v->fb * fb);
            v->fb = 0.5f * (v->fb + w);
            v->ph[0] = wrap(v->ph[0] + s.inc);
            v->ph[1] = wrap(v->ph[1] + s.inc * dt);
            v->ph[4] = wrap(v->ph[4] + s.inc * 0.5f);
            x = fm_sin_turns(v->ph[0] + w * ix);
            y = fm_sin_turns(v->ph[1] + fm_sin_turns(v->ph[3]) * ix);
            b = fm_sin_turns(v->ph[4]) * sub;
            l[i + j] = fm_tanhf(0.7f * x + 0.3f * y + b) * a;
            r[i + j] = fm_tanhf(0.3f * x + 0.7f * y + b) * a;
        }
    }
}

INL float wave_at(float p, float d, float shape, float drive)          /* sine .. saw, then folded back on itself */
{
    float x = mixf(fm_sin_turns(p), saw_at(p, d) * 0.9f, shape);
    return fm_sin_turns(x * drive);
}
static void wave(voice_t *v, float *l, float *r, uint32_t n)
{
    float dt = 1.0f + 0.011f * v->p[4], sub = v->p[5] * 0.7f;
    uint32_t i, j, m;
    for (i = 0; i < n; i += m) {
        synth_t s;
        coef_t c;
        float dr, h;
        m = n - i < CHUNK ? n - i : CHUNK;
        synth_chunk(v, &s, v->p[6], 0.35f * v->p[2], v->p[3], v->p[7]);
        dr = 0.25f + 1.35f * v->p[1] * mixf(1.0f, v->fen, v->p[2]);
        c = coef(s.cut * 1.6f, 0.2f);
        h = s.inc * 0.5f;
        for (j = 0; j < m; j++) {
            float a = synth_amp(v, &s), x, y, b, q;
            v->ph[0] = wrap(v->ph[0] + h);                             /* twice the rate: folding makes highs */
            x = wave_at(v->ph[0], h, v->p[0], dr);
            v->ph[0] = wrap(v->ph[0] + h);
            x = 0.5f * (x + wave_at(v->ph[0], h, v->p[0], dr));
            v->ph[1] = wrap(v->ph[1] + h * dt);
            y = wave_at(v->ph[1], h, v->p[0], dr);
            v->ph[1] = wrap(v->ph[1] + h * dt);
            y = 0.5f * (y + wave_at(v->ph[1], h, v->p[0], dr));
            v->ph[2] = wrap(v->ph[2] + h);
            svf(&v->f[0], &c, 0.7f * x + 0.35f * y, &x, &b, &q);
            svf(&v->f[1], &c, 0.35f * x + 0.7f * y, &y, &b, &q);
            b = fm_sin_turns(v->ph[2]) * sub;
            l[i + j] = fm_tanhf(x + b) * a;
            r[i + j] = fm_tanhf(y + b) * a;
        }
    }
}

/* A 303 as its circuit goes: one oscillator, a four-pole low-pass whose feedback loses its lows, a gate instead of an
 * envelope on the level, and one falling envelope on the filter. An accent makes that envelope short, adds it to the
 * level, and pushes the cutoff through a slow capacitor (ph[1]), so accents in a row climb. */
static void acid(voice_t *v, float *l, float *r, uint32_t n)
{
    float tune = fm_exp2f((v->p[7] - 12.0f) / 12.0f), acc = v->acc * v->p[4], res = v->p[1], q = 3.85f * res * (1.35f - 0.35f * res);
    float kf = v->acc > 0.0f ? ms_k(90.0f) : ms_k(90.0f * fm_exp2f(v->p[3] * 3.6f)), kv = ms_k(2200.0f);
    float d = 1.0f + 14.0f * v->p[6] * v->p[6], back = 1.0f / fm_tanhf(0.8f * d), ka = 1.0f - ms_k(1.2f), kr = 1.0f - ms_k(4.0f);
    float lp = 1.0f - fm_expf(-6.2832f * 140.0f / SRATE);
    float s1 = v->f[0].a, s2 = v->f[0].b, s3 = v->f[1].a, s4 = v->f[1].b, sq = v->p[5];
    uint32_t i, j, m;
    for (i = 0; i < n; i += m) {
        int gate = v->held || v->hold > (int32_t)i;
        float inc, g, G, a1, want = acc * v->fen;
        m = n - i < CHUNK ? n - i : CHUNK;
        v->inc += (v->inc_to - v->inc) * v->slide;
        inc = fm_minf(v->inc * tune, 0.3f);
        v->ph[1] += (want - v->ph[1]) * (1.0f - fm_expf(-(float)m / ((want > v->ph[1] ? 0.012f : 0.110f) * SRATE)));
        g = 170.0f * fm_exp2f(fm_minf(v->p[0] * 4.0f + (0.35f + 3.9f * v->p[2]) * v->fen + v->ph[1] * (0.8f + 1.4f * res), 6.2f));
        g = fm_tanf(3.1415927f * fm_minf(g, 13000.0f) / SRATE);
        a1 = 1.0f / (1.0f + g);
        G = g * a1;
        if (!gate)
            v->env = 0.0f;
        for (j = 0; j < m; j++) {
            float x, u, y1, y2, y3, y4, S;
            v->ph[0] = wrap(v->ph[0] + inc);
            x = saw_at(v->ph[0], inc);
            if (sq > 0.5f)
                x = 0.6f * (x - saw_at(wrap(v->ph[0] + 0.5f), inc));
            v->env *= kv;
            v->fen *= kf;
            v->amp += (v->env - v->amp) * (v->env > v->amp ? ka : kr);
            S = ((((s1 * G + s2) * G + s3) * G) + s4) * a1;
            u = fm_tanhf((x - q * (S - v->ph[2])) / (1.0f + q * G * G * G * G));
            y1 = G * u + s1 * a1;  s1 = 2.0f * y1 - s1;
            y2 = G * y1 + s2 * a1; s2 = 2.0f * y2 - s2;
            y3 = G * y2 + s3 * a1; s3 = 2.0f * y3 - s3;
            y4 = G * y3 + s4 * a1; s4 = 2.0f * y4 - s4;
            v->ph[2] += (y4 - v->ph[2]) * lp;                          /* the lows the feedback does not get */
            x = (0.7f * y4 + 0.3f * y3) * (1.0f + 1.2f * res);
            x = fm_tanhf(x * d) * back * v->amp * (0.8f + 0.9f * acc * v->fen);
            l[i + j] = r[i + j] = x;
        }
    }
    v->f[0].a = s1;
    v->f[0].b = s2;
    v->f[1].a = s3;
    v->f[1].b = s4;
}

/* each engine's level, so that a fresh track sits with the others (tests/levels.py) */
static const float TRIM[NENG] = {0.72f, 0.68f, 0.66f, 0.60f, 0.66f, 0.62f, 0.66f, 0.66f, 0.62f, 0.60f, 0.74f};

static void voice_render(voice_t *v, const track_t *t, float *l, float *r, uint32_t n)
{
    uint32_t i;
    float g;
    if (!n)
        return;
    if (v->on && v->engine != t->engine) {      /* the engine changed under a sounding note: let go of it */
        v->on = 0;
        v->dl += v->lastl;
        v->dr += v->lastr;
        v->lastl = v->lastr = 0.0f;
    }
    if (!v->on) {
        for (i = 0; i < n; i++) {
            l[i] = v->dl;
            r[i] = v->dr;
            v->dl *= 0.985f;
            v->dr *= 0.985f;
        }
        v->lastl = v->lastr = v->amp = 0.0f;
        v->dl = fm_flush(v->dl);
        v->dr = fm_flush(v->dr);
        return;
    }
    voice_params(v, t);
    if (v->engine < ENG_SYNTH && v->slide > 0.0f)
        v->inc += (v->inc_to - v->inc) * fm_minf(1.0f, v->slide * (float)n / (float)CHUNK);
    switch (v->engine) {
    case ENG_KICK: kick(v, l, r, n); break;
    case ENG_SNARE: snare(v, l, r, n); break;
    case ENG_CLAP: clap(v, l, r, n); break;
    case ENG_HAT: hat(v, l, r, n); break;
    case ENG_PERC: perc(v, l, r, n); break;
    case ENG_BASS: bass(v, l, r, n); break;
    case ENG_SUPER: saws(v, l, r, n, 0); break;
    case ENG_CHORD: saws(v, l, r, n, 1); break;
    case ENG_FM: fm(v, l, r, n); break;
    case ENG_ACID: acid(v, l, r, n); break;
    default: wave(v, l, r, n); break;
    }
    if (v->hold > 0)
        v->hold -= (int32_t)n;
    g = v->vel * TRIM[v->engine];
    for (i = 0; i < n; i++) {
        float x = l[i] * g, y = r[i] * g;
        v->dl *= 0.985f;
        v->dr *= 0.985f;
        l[i] = v->lastl = x + v->dl;
        r[i] = v->lastr = y + v->dr;
    }
    for (i = 0; i < 4u; i++) {
        v->f[i].a = fm_flush(v->f[i].a);
        v->f[i].b = fm_flush(v->f[i].b);
    }
    if (v->env < 0.0004f && v->amp < 0.0004f)
        v->on = 0;
}
