/* The effects that are played: FX held, a black key says which and a white one how much. Over the whole mix, only while
 * a key is held. REPEAT turns the sequencer back, PITCH moves the voices, ECHO and VERB open every track's send; the
 * others work on the mix, past its own effects. Or over one track alone, before its volume and its sends. There is one of
 * each effect: at any moment it is at one place. Off, nothing here touches the sound */
const float PUNCH_LEN[NAMOUNT] = {0.25f, 1.0f / 3.0f, 0.5f, 2.0f / 3.0f, 0.75f, 1.0f, 4.0f / 3.0f, 1.5f,
                                  2.0f, 8.0f / 3.0f, 3.0f, 4.0f, 6.0f, 8.0f, 12.0f, 16.0f};
const int8_t PUNCH_SEMI[NAMOUNT] = {-12, -9, -7, -5, -4, -3, -2, -1, 1, 2, 3, 4, 5, 7, 9, 12};
volatile uint32_t punch_on, punch_now;
volatile uint8_t punch_amt[NPUNCH] = {5, 11, 10, 11, 15, 10, 10, 10, 10, 10, 10};
volatile uint8_t punch_arm, punch_tgt;

static struct {
    uint32_t on;                         /* as this block began: the same for both cores */
    uint32_t has;                        /* the ones the clip keeps, on any step (lane_block sets these) */
    uint8_t t[NPUNCH];                   /* over what: 0 all, 1..8 a track */
    uint8_t tape_at, cut_at, crush_at, gate_at;  /* where these are: they move only once they are silent */
    uint8_t a[NPUNCH], arm;              /* how much of each now: as played, or as kept */
    float amt[NPUNCH];                   /* 0..1, smoothed */
    float semi, ratio, echo, verb;
} pun = {.ratio = 1.0f};
static void punch_places(void);
static float punch_ratio(uint32_t t) { return !pun.t[PU_PITCH] || pun.t[PU_PITCH] == t + 1u ? pun.ratio : 1.0f; }
static float punch_send(uint32_t t, uint32_t fx) { return !pun.t[fx] || pun.t[fx] == t + 1u ? fx == PU_ECHO ? pun.echo : pun.verb : 0.0f; }
static void punch_block(void)            /* before anything sounds */
{
    uint32_t i;
    float to;
    punch_places();
    for (i = 0; i < NPUNCH; i++)
        pun.amt[i] = toward(pun.amt[i], (float)pun.a[i] / 15.0f, 0.3f);
    to = pun.on >> PU_PITCH & 1u ? (float)PUNCH_SEMI[pun.a[PU_PITCH] & 15u] : 0.0f;
    if (pun.semi != to) {
        pun.semi = fm_fabsf(to - pun.semi) < 0.02f ? to : pun.semi + (to - pun.semi) * 0.5f;
        pun.ratio = pun.semi != 0.0f ? fm_exp2f(pun.semi / 12.0f) : 1.0f;
    }
    to = 0.15f + 0.85f * pun.amt[PU_ECHO];
    pun.echo = pun.on >> PU_ECHO & 1u ? 0.7f * to * to : 0.0f;
    to = 0.15f + 0.85f * pun.amt[PU_VERB];
    pun.verb = pun.on >> PU_VERB & 1u ? 0.8f * to * to : 0.0f;
}

/* ------------------------------------------------------------- REPEAT --- */
/* the steps from src on, over and over. Its clock is the sequencer's own, which goes on unheard: let go, the music is
 * where it would have been */
static struct {
    float len, t;                        /* steps: how long, and how far since src first came */
    float wait;                          /* and to the next note */
    int32_t src, k, heard;               /* the next step to sound, from src; the one that sounds now */
    uint8_t on, at;                      /* at: over what, as pun.t */
    uint8_t back;                        /* a bit a track: the first step after it slides from nothing */
} rep;
static uint32_t rep_tracks(void) { return !rep.on ? 0u : rep.at ? 1u << (rep.at - 1u) : 0xFFu; }
static int step_hits(int32_t s)          /* does anything play on it? */
{
    uint32_t t;
    for (t = 0; t < NTRACKS; t++)
        if ((!rep.at || rep.at == t + 1u) && !clip.tr[t].mute && step_flags(t, (uint32_t)s) & ST_TRIG)
            return 1;
    return 0;
}
static void repeat_next(void)
{
    float n = fm_floorf((rep.t + 0.002f) / rep.len), pos = rep.t - n * rep.len;
    int32_t k = (int32_t)(pos + 0.002f) + 1;
    pos = pos < 0.0f ? 0.0f : pos;
    if ((float)k > rep.len - 0.01f) {
        rep.k = 0;
        rep.wait = rep.len - pos;
    } else {
        rep.k = k;
        rep.wait = (float)k - pos;
    }
}
static void repeat_from(int32_t now, float since)        /* now: the sequencer's step, since: how much of it is gone */
{
    int32_t whole = (int32_t)rep.len, back, i;
    rep.heard = rep.on ? rep.heard : now;
    back = rep.len >= 1.9f && (float)whole == rep.len && !(whole & (whole - 1)) ? now % whole : rep.len >= 6.0f ? now % 4 : 0;
    rep.src = rep.heard - back;
    rep.src = rep.src < 0 ? 0 : rep.src;
    if (rep.len < 1.9f)                  /* one step: the last with something in it */
        for (i = 0; i < 4 && i <= rep.heard; i++)
            if (step_hits(rep.heard - i)) {
                rep.src = rep.heard - i;
                break;
            }
    rep.t = (float)back + since;
    rep.on = 1;
    repeat_next();
}

/* ------------------------------------------- REVERSE, SCRATCH, STOP --- */
#define PLINE 5632u                      /* a quarter of a second, at half the rate */
#define PSCALE 8000.0f
static int16_t pline_l[PLINE] PLAT_POOL, pline_r[PLINE];         /* (a half in each memory: both keep room) */
static int16_t *const pline[2] = {pline_l, pline_r};
static struct {
    uint32_t w, have;                    /* where it writes, and how much is good */
    uint32_t mode;                       /* 1 + the effect, 0 none */
    float wet;
    float d, speed, ph, amp;             /* the reader: how far behind; STOP's speed; SCRATCH's turn and reach */
    int32_t p, dir, left, len;           /* REVERSE: each stretch is read backwards and written over in the same place */
    float out[2];
} tape;
static void tape_begin(uint32_t mode)
{
    uint32_t i = (uint32_t)pun.a[PU_REVERSE] / 2u;
    tape.mode = mode;
    tape.d = tape.ph = tape.amp = 0.0f;
    tape.speed = 1.0f;
    if (mode == 1u + PU_REVERSE) {
        static const float LEN[8] = {0.25f, 1.0f / 3.0f, 0.5f, 2.0f / 3.0f, 1.0f, 4.0f / 3.0f, 1.5f, 2.0f};
        while (i && LEN[i] * step_frames() * 0.5f > (float)(PLINE - 2u))
            i--;
        tape.len = (int32_t)(LEN[i] * step_frames() * 0.5f);
        tape.left = tape.len;
        tape.dir = -1;
        tape.p = (int32_t)((tape.w + PLINE - 1u) % PLINE);
    }
}
static void punch_tape(float *l, float *r)
{
    uint32_t want = pun.on & (1u << PU_REVERSE | 1u << PU_SCRATCH | 1u << PU_STOP), i, c;
    uint32_t mode = want >> PU_REVERSE & 1u ? 1u + PU_REVERSE : want >> PU_SCRATCH & 1u ? 1u + PU_SCRATCH : want ? 1u + PU_STOP : 0u;
    float fall, turn, reach;
    if (!mode && !tape.mode && !pun.arm) {
        tape.have = 0;
        return;
    }
    fall = 1.0f / ((0.06f + 0.44f * pun.amt[PU_STOP]) * HRATE);
    turn = 1.0f / step_frames();         /* a push and a pull: an eighth note */
    reach = fm_minf((0.5f + 2.7f * pun.amt[PU_SCRATCH]) * 0.31831f * step_frames(), (float)(PLINE - 8u));
    for (i = 0; i < HALF_N; i++) {
        float x[2], y[2];
        for (c = 0; c < 2u; c++) {
            const float *b = c ? r : l;
            x[c] = 0.5f * (b[2 * i] + b[2 * i + 1]);
        }
        if (tape.mode != mode && tape.wet <= 0.0f) {
            if (tape.mode == 1u + PU_REVERSE)
                tape.w = tape.have = 0;  /* it left it in pieces */
            tape_begin(mode);
            tape.out[0] = x[0], tape.out[1] = x[1];
        }
        if (tape.mode == mode && mode)
            tape.wet = fm_minf(1.0f, tape.wet + 1.0f / 100.0f);
        else
            tape.wet = fm_maxf(0.0f, tape.wet - 1.0f / 100.0f);
        if (tape.mode == 1u + PU_REVERSE) {
            int32_t edge = tape.len - tape.left < tape.left ? tape.len - tape.left : tape.left;
            float e = fm_minf(1.0f, (float)(edge < (int32_t)tape.have ? edge : (int32_t)tape.have) * (1.0f / 48.0f)) / PSCALE;
            for (c = 0; c < 2u; c++) {
                y[c] = tape.have ? (float)pline[c][tape.p] * e : 0.0f;
                pline[c][tape.p] = (int16_t)(fm_clampf(x[c], -4.0f, 4.0f) * PSCALE);
            }
            tape.p += tape.dir;
            if (--tape.left <= 0) {
                tape.dir = -tape.dir;
                tape.p += tape.dir;
                tape.left = tape.len;
                tape.have = PLINE;
            } else if (tape.have && tape.have < PLINE) {
                tape.have--;             /* the first stretch: only what was kept */
            }
            tape.p = tape.p < 0 ? tape.p + (int32_t)PLINE : tape.p >= (int32_t)PLINE ? tape.p - (int32_t)PLINE : tape.p;
        } else {
            uint32_t a, b;
            float f, g = 1.0f;
            for (c = 0; c < 2u; c++)
                pline[c][tape.w] = (int16_t)(fm_clampf(x[c], -4.0f, 4.0f) * PSCALE);
            tape.w = tape.w + 1u >= PLINE ? 0u : tape.w + 1u;
            tape.have += tape.have < PLINE;
            if (!tape.mode)
                continue;
            if (tape.mode == 1u + PU_STOP) {
                tape.speed = fm_maxf(0.0f, tape.speed - fall);
                tape.d += 1.0f - tape.speed;
                g = fm_minf(1.0f, tape.speed * 6.0f);
            } else {
                tape.amp += (reach - tape.amp) * 0.002f;
                tape.ph = wrap(tape.ph + turn);
                tape.d = tape.amp * (0.5f - 0.5f * fm_sin_turns(wrap(tape.ph + 0.25f)));
            }
            f = fm_clampf(tape.d, 0.0f, tape.have > 3u ? (float)(tape.have - 3u) : 0.0f);
            a = (uint32_t)f;
            f -= (float)a;
            a = (tape.w + 2u * PLINE - 1u - a) % PLINE;
            b = a ? a - 1u : PLINE - 1u;
            for (c = 0; c < 2u; c++)
                y[c] = mixf((float)pline[c][a], (float)pline[c][b], f) * g / PSCALE;
        }
        for (c = 0; c < 2u; c++) {       /* back at the full rate */
            float *b = c ? r : l;
            b[2 * i] = mixf(b[2 * i], 0.5f * (tape.out[c] + y[c]), tape.wet);
            b[2 * i + 1] = mixf(b[2 * i + 1], y[c], tape.wet);
            tape.out[c] = y[c];
        }
    }
}

/* ------------------------------------------------- the rest of the mix --- */
static shape_t shape_pun;
static struct { float wet, hold, l, r, gate; } crush = {.gate = 1.0f};
static void punch_places(void)           /* an effect asked for elsewhere: off here first, for a block or so */
{
    uint32_t want = pun.on & (1u << PU_REVERSE | 1u << PU_SCRATCH | 1u << PU_STOP), i;
    i = want >> PU_REVERSE & 1u ? PU_REVERSE : want >> PU_SCRATCH & 1u ? PU_SCRATCH : PU_STOP;
    if (want ? pun.t[i] != pun.tape_at : punch_arm && punch_tgt != pun.tape_at) {
        if (tape.mode) {
            pun.on &= ~want;
        } else {
            pun.tape_at = want ? pun.t[i] : punch_tgt;
            tape.have = 0;               /* what it kept was another sound */
        }
    }
    want = pun.on & (1u << PU_LOW | 1u << PU_HIGH);
    i = want >> PU_LOW & 1u ? PU_LOW : PU_HIGH;
    if (want && pun.t[i] != pun.cut_at) {
        if (shape_pun.f != 0.0f) {
            pun.on &= ~want;
            shape_pun.quick = 12u;
        } else {
            pun.cut_at = pun.t[i];
        }
    }
    if (pun.on >> PU_CRUSH & 1u && pun.t[PU_CRUSH] != pun.crush_at) {
        if (crush.wet > 0.0f)
            pun.on &= ~(1u << PU_CRUSH);
        else
            pun.crush_at = pun.t[PU_CRUSH];
    }
    if (pun.on >> PU_GATE & 1u && pun.t[PU_GATE] != pun.gate_at) {
        if (crush.gate < 1.0f)
            pun.on &= ~(1u << PU_GATE);
        else
            pun.gate_at = pun.t[PU_GATE];
    }
    if (pun.on >> PU_REPEAT & 1u && pun.t[PU_REPEAT] != rep.at) {
        if (rep.on)
            pun.on &= ~(1u << PU_REPEAT);
        else
            rep.at = pun.t[PU_REPEAT];
    }
}
static void punch_mix(uint32_t at, float *l, float *r)   /* 0: the mix. 1..8: a track's sound; each effect is at one of them, so the cores do not meet */
{
    float a;
    uint32_t i;
    int32_t f = 0;
    if (pun.tape_at == at)
        punch_tape(l, r);
    if (pun.cut_at != at)
        ;
    else if (pun.on >> PU_LOW & 1u)
        f = -12 - (int32_t)(48.0f * pun.amt[PU_LOW]);
    else if (pun.on >> PU_HIGH & 1u)
        f = 14 + (int32_t)(40.0f * pun.amt[PU_HIGH]);
    if (pun.cut_at == at && (f || shape_pun.f != 0.0f))
        shape(&shape_pun, f, 0, 0.45f, l, r, APP_BLOCK);
    if (pun.crush_at == at && (pun.on >> PU_CRUSH & 1u || crush.wet > 0.0f)) {
        float to = pun.on >> PU_CRUSH & 1u ? 1.0f : 0.0f, rate, q, iq;
        a = pun.amt[PU_CRUSH];
        rate = fm_exp2f(-0.7f - 4.0f * a);       /* 27 kHz down to 1.7 */
        q = 0.005f * fm_exp2f(3.4f * a);         /* and steps of 1/200 up to 1/19: coarser, a soft sound would vanish */
        iq = 1.0f / q;
        for (i = 0; i < APP_BLOCK; i++) {
            crush.hold += rate;
            if (crush.hold >= 1.0f) {
                crush.hold -= 1.0f;
                crush.l = q * fm_floorf(l[i] * iq + 0.5f);
                crush.r = q * fm_floorf(r[i] * iq + 0.5f);
            }
            crush.wet += fm_clampf(to - crush.wet, -0.005f, 0.005f);
            l[i] = mixf(l[i], crush.l, crush.wet);
            r[i] = mixf(r[i], crush.r, crush.wet);
        }
    }
    if (pun.gate_at == at && (pun.on >> PU_GATE & 1u || crush.gate < 1.0f)) {      /* open for a part of every sixteenth */
        float at = lfo_clock, per = 1.0f / step_frames(), low, open;
        a = pun.amt[PU_GATE];
        low = fm_maxf(0.0f, 0.65f - 1.3f * a);
        open = 0.6f - 0.35f * a;
        for (i = 0; i < APP_BLOCK; i++) {
            float to = pun.on >> PU_GATE & 1u && at - fm_floorf(at) >= open ? low : 1.0f;
            at += per;
            crush.gate += (to - crush.gate) * 0.015f;
            crush.gate = to == 1.0f && crush.gate > 0.9995f ? 1.0f : crush.gate;
            l[i] *= crush.gate;
            r[i] *= crush.gate;
        }
    }
}
