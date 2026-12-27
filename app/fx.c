/* The effects. Each track: DRIVE, a two-sided FILTER, and how much it sends to the DELAY and the REVERB that all share.
 * The mix: COMP, DRIVE, FILTER. With every one at its neutral value the sound is the dry one, bit by bit.
 * The delay and the reverb run at half the sample rate: half the memory and work, and a quarter note fits at 40 BPM. */
#define HALF_N (APP_BLOCK / 2u)
#define HRATE (SRATE * 0.5f)

#define NDIV 6u
static const char *const DIV_NAME[NDIV] = {"1/16", "1/8T", "1/8", "1/4T", "1/8D", "1/4"};
static const float DIV_STEPS[NDIV] = {1.0f, 1.333333f, 2.0f, 2.666667f, 3.0f, 4.0f};

/* the panel's three pages of four; n 0: two-sided, a signed byte, 0 in the middle */
#define FXK(name) {name, 0, 128}
const param_t FX_PAR[3][4] = {
    {{"FILTER", 0, 0}, FXK("DRIVE"), FXK("DELAY"), FXK("VERB")},
    {{"TIME", DIV_NAME, NDIV}, FXK("FEEDB"), FXK("SIZE"), FXK("TONE")},
    {{"FILTER", 0, 0}, FXK("DRIVE"), FXK("COMP"), {0, 0, 0}},
};
#undef FXK
static const uint8_t SPACE_NEW[4] = {4, 60, 60, 80};     /* 1/8D, and a middling room */

/* ------------------------------------------------------ drive and filter --- */
INL float soft(float x)                  /* close to tanh, and one division */
{
    x = fm_clampf(x, -3.0f, 3.0f);
    return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}
typedef struct { svf_t l, r; float f, d, dw, dg, dm, fw; uint32_t quick; } shape_t;     /* quick: chunks left to get there in 1 ms. fw, dw: how much of each is heard */
static shape_t shape_tr[NTRACKS], shape_key[NTRACKS], shape_mix;      /* key: as the compressor hears the track (seq.c) */

static float toward(float now, float want, float k)      /* and there in the end */
{
    now += (want - now) * k;
    return fm_fabsf(want - now) < 0.0005f ? want : now;
}
float filter_hz(float f) { return f < 0.0f ? 17000.0f * fm_exp2f(7.4f * f) : 25.0f * fm_exp2f(8.0f * f); }

static void shape(shape_t *s, int32_t filter, uint32_t drive, float ref, float *l, float *r, uint32_t n)     /* DRIVE keeps
                                                                                                  * a sound of peak ref as loud */
{
    float f = (float)filter * (1.0f / 63.0f), d = (float)drive * (1.0f / 127.0f);
    uint32_t i, m;
    for (; n; n -= m, l += m, r += m) {
        float per, k = s->quick ? 0.5f : 0.06f;
        m = n < CHUNK ? n : CHUNK;
        per = 1.0f / (float)m;
        s->quick -= s->quick != 0u;
        s->f = toward(s->f, f, k);
        s->d = toward(s->d, d, k);
        if (s->d > 0.0f) {
            float g = 1.0f + 30.0f * s->d * s->d, make = ref / soft(ref * g), wet = fm_minf(1.0f, s->d * 10.0f);
            float g1 = (g - s->dg) * per, m1 = (make - s->dm) * per, w1 = (wet - s->dw) * per;
            if (s->dw <= 0.0f)
                s->dg = g, s->dm = make, g1 = m1 = 0.0f;
            for (i = 0; i < m; i++) {
                g = s->dg += g1;
                make = s->dm += m1;
                wet = s->dw += w1;
                l[i] = mixf(l[i], soft(l[i] * g) * make, wet);
                r[i] = mixf(r[i], soft(r[i] * g) * make, wet);
            }
        } else {
            s->dw = 0.0f;
        }
        if (s->f != 0.0f) {
            float q = fm_clampf(3.3f * fm_fabsf(s->f) - 0.17f, 0.0f, 1.0f), make = 1.0f - 0.2f * q - fm_maxf(0.0f, -0.7f - s->f);      /* (closed on a kick it would roar) */
            coef_t c = coef(filter_hz(s->f), 0.35f + 0.58f * q);         /* it sings: +13 dB at the cutoff, from a third of the way on */
            float wet = fm_minf(1.0f, fm_fabsf(s->f) * 12.0f), w1 = (wet - s->fw) * per, lp, bp, hp;
            int high = s->f > 0.0f;
            for (i = 0; i < m; i++) {
                wet = s->fw += w1;
                svf(&s->l, &c, l[i], &lp, &bp, &hp);
                l[i] = mixf(l[i], (high ? hp : lp) * make, wet);
                svf(&s->r, &c, r[i], &lp, &bp, &hp);
                r[i] = mixf(r[i], (high ? hp : lp) * make, wet);
            }
            s->l.a = fm_flush(s->l.a), s->l.b = fm_flush(s->l.b);
            s->r.a = fm_flush(s->r.a), s->r.b = fm_flush(s->r.b);
        } else {
            s->l.a = s->l.b = s->r.a = s->r.b = s->fw = 0.0f;
        }
    }
}

/* ------------------------------------------------------ delay and reverb --- */
static float send[2][2][APP_BLOCK];      /* by half of the tracks: to the delay, to the reverb */
static float wet[2][2][HALF_N];          /* from the delay, from the reverb: each written by one core */

static void halve(svf_t *s, uint32_t k, float *out)      /* the tracks' sends at half the rate */
{
    const float *a = send[0][k], *b = send[1][k];
    coef_t c = coef(8500.0f, 0.27f);
    float lp, bp, hp;
    uint32_t i;
    for (i = 0; i < HALF_N; i++) {
        svf(s, &c, a[2 * i] + b[2 * i], &lp, &bp, &hp);
        svf(s, &c, a[2 * i + 1] + b[2 * i + 1], &lp, &bp, &hp);
        out[i] = lp;
    }
    s->a = fm_flush(s->a);
    s->b = fm_flush(s->b);
}
static float pole(float hz) { return 1.0f - fm_expf(-6.2831853f * hz / HRATE); }

#define DLINE 33280u                     /* a quarter note at 40 BPM: 33075 */
static int16_t dline[2][DLINE] PLAT_POOL;
static struct { svf_t in; float lp[2], hp[2], fade; uint32_t w, from, to; } dly;

static void fx_delay(void)               /* echoes from side to side */
{
    float *out_l = wet[0][0], *out_r = wet[0][1], in[HALF_N];
    float fb = 0.95f * (float)clip.space[1] / 127.0f, k = pole(700.0f * fm_exp2f(3.6f * (float)clip.space[3] / 127.0f));
    float hk = pole(60.0f);
    uint32_t i, c, want = (uint32_t)(DIV_STEPS[clip.space[0] < NDIV ? clip.space[0] : 0u] * SRATE * 7.5f / tempo_now());
    if (want > DLINE - 1u)
        want = DLINE - 1u;
    halve(&dly.in, 0, in);
    if (!dly.to)
        dly.from = dly.to = want;
    if (tempo_now() != (float)clip.bpm && want < dly.to + dly.to / 200u && want + dly.to / 200u > dly.to)
        want = dly.to;                   /* MIDI's clock breathes: the echoes do not follow that */
    for (i = 0; i < HALF_N; i++) {
        float x[2];
        if (dly.fade <= 0.0f && dly.to != want) {        /* a new time: from one tap to the other in 46 ms */
            dly.from = dly.to;
            dly.to = want;
            dly.fade = 1.0f;
        }
        for (c = 0; c < 2u; c++) {
            uint32_t a = dly.w >= dly.to ? dly.w - dly.to : dly.w + DLINE - dly.to;
            float v = (float)dline[c][a];
            if (dly.fade > 0.0f) {
                a = dly.w >= dly.from ? dly.w - dly.from : dly.w + DLINE - dly.from;
                v = mixf(v, (float)dline[c][a], dly.fade);
            }
            dly.lp[c] += (v * (1.0f / 32767.0f) - dly.lp[c]) * k;
            dly.hp[c] += (dly.lp[c] - dly.hp[c]) * hk;
            x[c] = dly.lp[c] - dly.hp[c];
        }
        dly.fade -= 1.0f / 1024.0f;
        dline[0][dly.w] = (int16_t)(soft(in[i] + fb * x[1]) * 32767.0f);
        dline[1][dly.w] = (int16_t)(soft(fb * x[0]) * 32767.0f);
        if (++dly.w >= DLINE)
            dly.w = 0;
        out_l[i] = 0.9f * x[0] + 0.35f * x[1];
        out_r[i] = 0.35f * x[0] + 0.9f * x[1];
    }
    if (dly.fade < 0.0f)
        dly.fade = 0.0f;
    for (c = 0; c < 2u; c++) {
        dly.lp[c] = fm_fabsf(dly.lp[c]) < 1e-9f ? 0.0f : dly.lp[c];
        dly.hp[c] = fm_fabsf(dly.hp[c]) < 1e-9f ? 0.0f : dly.hp[c];
    }
}

#define RLINES 8u
#define RMAX 1300u
static const uint16_t RLEN[RLINES] = {601, 683, 773, 853, 947, 1049, 1151, 1277};
#define RAPS 4u
static const uint16_t ALEN[RAPS] = {113, 163, 241, 347};
static float rline[RLINES][RMAX] PLAT_POOL, aline[RAPS][360] PLAT_POOL;
static struct { svf_t in; float lp[RLINES], hp, lfo; uint32_t w[RLINES], aw[RAPS]; } rvb;

static void fx_reverb(uint32_t arg)      /* four diffusers, then eight lines that feed each other */
{
    static float in[HALF_N];             /* (the second core's stack is small) */
    float *out_l = wet[1][0], *out_r = wet[1][1], g[RLINES], hk = pole(140.0f);
    float rt = 0.4f * fm_exp2f(4.5f * (float)clip.space[2] / 127.0f), k = pole(1300.0f * fm_exp2f(2.8f * (float)clip.space[3] / 127.0f));
    float level = 0.6f * fm_exp2f(0.46f - 1.6f * (float)clip.space[2] / 127.0f);     /* a long one piles up */
    uint32_t i, j;
    (void)arg;
    halve(&rvb.in, 1, in);
    for (j = 0; j < RLINES; j++)
        g[j] = 0.35355339f * fm_exp2f(-9.97f * (float)RLEN[j] / (rt * HRATE));
    for (i = 0; i < HALF_N; i++) {
        float x = in[i], y[RLINES], m, frac;
        uint32_t whole;
        rvb.hp += (x - rvb.hp) * hk;
        x -= rvb.hp;
        for (j = 0; j < RAPS; j++) {
            float *p = &aline[j][rvb.aw[j]], v = x + 0.62f * *p;
            x = *p - 0.62f * v;
            *p = fm_flush(v);
            if (++rvb.aw[j] >= ALEN[j])
                rvb.aw[j] = 0;
        }
        rvb.lfo = wrap(rvb.lfo + 0.7f / HRATE);
        m = 1.0f + 10.0f * (rvb.lfo < 0.5f ? 2.0f * rvb.lfo : 2.0f - 2.0f * rvb.lfo);     /* two lines breathe */
        whole = (uint32_t)m;
        frac = m - (float)whole;
        for (j = 0; j < RLINES; j++) {
            float v;
            uint32_t a = rvb.w[j];       /* the oldest frame */
            if (j == 2u || j == 5u) {
                uint32_t b = a + whole, e;
                b = b >= RLEN[j] ? b - RLEN[j] : b;
                e = b + 1u >= RLEN[j] ? 0u : b + 1u;
                v = mixf(rline[j][b], rline[j][e], frac);
            } else {
                v = rline[j][a];
            }
            rvb.lp[j] += (v - rvb.lp[j]) * k;
            y[j] = rvb.lp[j];
        }
        out_l[i] = (y[0] - y[2] + y[4] - y[6]) * level;
        out_r[i] = (y[1] - y[3] + y[5] - y[7]) * level;
        for (j = 0; j < RLINES; j++)
            y[j] *= g[j];
        for (whole = 4; whole; whole >>= 1)      /* each line into every line, evenly */
            for (j = 0; j < RLINES; j++)
                if (!(j & whole)) {
                    float a = y[j], b = y[j | whole];
                    y[j] = a + b;
                    y[j | whole] = a - b;
                }
        for (j = 0; j < RLINES; j++) {
            float v = y[j] + (j & 1u ? -x : x);
            rline[j][rvb.w[j]] = fm_fabsf(v) < 1e-9f ? 0.0f : v;
            if (++rvb.w[j] >= RLEN[j])
                rvb.w[j] = 0;
        }
    }
    rvb.hp = fm_flush(rvb.hp);
    for (j = 0; j < RLINES; j++)
        rvb.lp[j] = fm_fabsf(rvb.lp[j]) < 1e-9f ? 0.0f : rvb.lp[j];
}

static void fx_return(float *l, float *r)        /* both back at the full rate, onto the mix */
{
    static float last[2];
    uint32_t i;
    for (i = 0; i < HALF_N; i++) {
        float x = wet[0][0][i] + wet[1][0][i], y = wet[0][1][i] + wet[1][1][i];
        l[2 * i] += 0.5f * (last[0] + x);
        r[2 * i] += 0.5f * (last[1] + y);
        l[2 * i + 1] += x;
        r[2 * i + 1] += y;
        last[0] = x;
        last[1] = y;
    }
}

/* --------------------------------------------------------------- the mix --- */
static struct { float amt, env, g; } cmp = {0.0f, 0.0f, 1.0f};
/* 4:1, and louder as it presses. It hears l + kl, r + kr: what LFO and ENV took from the tracks put back, so that they move
 * their own track and not the others (0: nothing did) */
static void fx_comp(uint32_t amount, float *l, float *r, const float *kl, const float *kr)
{
    float want = (float)amount / 127.0f;
    uint32_t i, k;
    for (k = 0; k < APP_BLOCK; k += CHUNK, l += CHUNK, r += CHUNK) {
        float pk = 0.0f, over, to, step;
        cmp.amt = toward(cmp.amt, want, 0.06f);
        if (cmp.amt <= 0.0f && cmp.g == 1.0f)
            continue;
        for (i = 0; i < CHUNK; i++)
            pk = fm_maxf(pk, kl ? fm_maxf(fm_fabsf(l[i] + kl[k + i]), fm_fabsf(r[i] + kr[k + i])) : fm_maxf(fm_fabsf(l[i]), fm_fabsf(r[i])));
        cmp.env += (pk - cmp.env) * (pk > cmp.env ? 0.12f : 0.003f);
        over = fm_log2f(cmp.env + 1e-6f) + 4.0f * cmp.amt;       /* octaves over the threshold: down to -24 dB */
        to = cmp.amt <= 0.0f ? 1.0f : fm_exp2f((over > 0.0f ? -0.75f * over : 0.0f) + 2.4f * cmp.amt);
        step = (to - cmp.g) / (float)CHUNK;
        for (i = 0; i < CHUNK; i++) {
            float g = cmp.g + step * (float)(i + 1u);
            l[i] *= g;
            r[i] *= g;
        }
        cmp.g = to;
    }
}

static volatile uint8_t fx_empty;        /* the tails thrown away before the next block */
static void fx_clear(void)
{
    memset(dline, 0, sizeof dline);
    memset(rline, 0, sizeof rline);
    memset(aline, 0, sizeof aline);
    memset(wet, 0, sizeof wet);
    memset(rvb.lp, 0, sizeof rvb.lp);
    memset(dly.lp, 0, sizeof dly.lp);
    memset(dly.hp, 0, sizeof dly.hp);
    fx_empty = 0;
}
