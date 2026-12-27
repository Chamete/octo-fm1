/* The clip being played, the sequencer and the mix. seq_* state belongs to the audio interrupt; the UI talks to it
 * through the volatile requests and the note queue. */
clip_t clips[NCLIPS] PLAT_POOL, *clip_p = clips;
volatile uint8_t clip_at;
volatile int8_t clip_next = -1;
song_t song;
volatile uint8_t song_on, song_part, song_time, song_skip;
static uint8_t song_sub;                 /* bars of this time already played */
#include "fx.c"

volatile uint8_t want_play, recording, midi_track;
volatile uint8_t set_v[NSET] = {[SET_MIN] = 1, [SET_CLVOL] = 80};      /* (till settings.c reads them) */
volatile int32_t seq_step = -1;   /* the step sounding, -1 stopped */
uint8_t seq_on;
static float seq_next;                   /* frames to the next step */
static int32_t seq_pos;
static float lfo_clock;                  /* steps since PLAY, 0..64: every LFO rate comes round in it. Swing does not bend it */

typedef struct { int32_t at; uint8_t step, first, arp, note, vel; int32_t gate; } event_t;     /* first: since PLAY, nothing to slide from */
static event_t ev[NTRACKS];              /* one step per track and block at most: a step is longer than a block */
const uint8_t CHANCE[NCHANCE] = {100, 90, 75, 60, 50, 40, 25, 10};
static uint32_t dice = 0x2545F491u;      /* thrown every block, so what comes depends on when PLAY was pressed */
static uint8_t missed[NTRACKS];          /* its last note did not sound: nothing to slide from */
static int8_t skip[NTRACKS];             /* a step just recorded ahead of time: already heard */

/* notes from the keys: written by the main loop, read by the render */
#define QN 32u
static struct { uint8_t track, note, vel; } q[QN];
static volatile uint32_t q_w, q_r;
static uint8_t held_note[NTRACKS];
#define Q_STEP 0x80u                     /* in track: note is a step, to be heard as the sequencer plays it */

void live_note(uint32_t track, uint32_t note, uint32_t vel)      /* vel 0: off */
{
    if (q_w - q_r >= QN)
        return;
    q[q_w % QN].track = (uint8_t)track;
    q[q_w % QN].note = (uint8_t)note;
    q[q_w % QN].vel = (uint8_t)vel;
    __asm__ volatile("" ::: "memory");
    q_w++;
}

void step_preview(uint32_t track, uint32_t step) { live_note(track | Q_STEP, step, 1); }

/* ------------------------------------------------------ parameter locks --- */
static int lock_is(uint32_t i, uint32_t t, uint32_t s, uint32_t p)
{
    return clip.lock[i].b[0] == (0x80u | t << 4 | p) && clip.lock[i].b[1] == s;
}
int lock_get(uint32_t t, uint32_t s, uint32_t p)
{
    uint32_t i;
    for (i = 0; i < NLOCKS; i++)
        if (lock_is(i, t, s, p))
            return clip.lock[i].b[2];
    return -1;
}
int lock_set(uint32_t t, uint32_t s, uint32_t p, int32_t v)
{
    uint32_t i, spare = NLOCKS;
    for (i = 0; i < NLOCKS; i++) {
        if (lock_is(i, t, s, p)) {
            if (v < 0)
                clip.lock[i].b[0] = 0;
            else
                clip.lock[i].b[2] = (uint8_t)v;
            return 0;
        }
        if (!clip.lock[i].b[0] && spare == NLOCKS)
            spare = i;
    }
    if (v < 0)
        return 0;
    if (spare == NLOCKS)
        return -1;
    clip.lock[spare].b[1] = (uint8_t)s;
    clip.lock[spare].b[2] = (uint8_t)v;
    __asm__ volatile("" ::: "memory");   /* the render may look between: whole, or not there */
    clip.lock[spare].b[0] = (uint8_t)(0x80u | t << 4 | p);
    return 0;
}
void lock_clear(uint32_t t, uint32_t s)
{
    uint32_t i;
    for (i = 0; i < NLOCKS; i++)
        if (LOCK_OF(clip.lock[i], t) && clip.lock[i].b[1] == s)
            clip.lock[i].b[0] = 0;
}
void lock_engine(uint32_t t, uint32_t was, uint32_t now)     /* a new engine: DECAY stays, the rest means nothing */
{
    uint32_t i;
    for (i = 0; i < NLOCKS; i++)
        if (clip.lock[i].b[0] >> 4 == (8u | t) && (clip.lock[i].b[0] & 15u) < NPAR)
            clip.lock[i].b[0] = (clip.lock[i].b[0] & 15u) == ENGINE[was].decay
                                    ? (uint8_t)(0x80u | t << 4 | ENGINE[now].decay) : 0u;
}

/* a track's length, 1..64 steps. Steps it never had come as the ones a bar before them; those it had are as they were */
int track_len(uint32_t t, uint32_t len)
{
    track_t *k = &clip.tr[t];
    uint32_t s, i, top = k->top < 16u ? 16u : k->top;
    int bad = 0;
    for (s = top; s < len; s++) {
        clip.st[t][s] = clip.st[t][s - 16u];
        lock_clear(t, s);
        for (i = 0; i < NLOCKS; i++)
            if (LOCK_OF(clip.lock[i], t) && clip.lock[i].b[1] == s - 16u)
                bad |= lock_set(t, s, clip.lock[i].b[0] & 15u, clip.lock[i].b[2]);
    }
    if (len > top)
        k->top = (uint8_t)len;
    __asm__ volatile("" ::: "memory");
    k->len = (uint8_t)len;
    return bad;
}

#include "sync.c"
static struct { int32_t at; float f, ph, env; } click = {-1, 0.0f, 0.0f, 0.0f};     /* the metronome: higher on the bar */
static float swing_at(uint32_t pos) { return (pos & 1u ? -0.02f : 0.02f) * (float)clip.swing; }     /* longer, shorter: in steps */

static uint32_t step_flags(uint32_t t, uint32_t s) { return clip.st[t][s % clip.tr[t].len].flags; }
#include "punch.c"
static int step_slid(uint32_t t, uint32_t s)    /* does the note before, or a tie of it, slide into this step? */
{
    uint32_t len = clip.tr[t].len, i, f, sl = 0;
    for (i = 1; i < len; i++) {
        f = step_flags(t, s + len - i);
        sl |= f & ST_SLIDE;
        if (f & ST_TRIG)
            return sl != 0;
        if (!(f & ST_TIE))
            return 0;
    }
    return 0;
}

static void step_on(uint32_t t, uint32_t s, int glide)     /* plays a step: only on the core that renders the track */
{
    const step_t *st = &clip.st[t][s];
    voice_t *v = &voice[t];
    uint32_t i, ties = 0, sl = st->flags & ST_SLIDE, at = seq_step >= 0 ? (uint32_t)seq_step : s;
    float hold, last;
    v->lock_on = 0;
    for (i = 0; i < NLOCKS; i++) {
        const uint8_t *b = clip.lock[i].b;
        if (b[0] >> 4 == (8u | t) && b[1] == s && (b[0] & 15u) < NLOCKPAR) {
            v->lock_v[b[0] & 15u] = b[2];
            v->lock_on |= (uint16_t)(1u << (b[0] & 15u));
        }
    }
    while (ties + 1u < clip.tr[t].len && (step_flags(t, s + ties + 1u) & (ST_TIE | ST_TRIG)) == ST_TIE) {
        ties++;
        sl |= step_flags(t, s + ties) & ST_SLIDE;
    }
    sl = sl && (step_flags(t, s + ties + 1u) & ST_TRIG);
    if (clip.tr[t].engine == ENG_ACID)   /* a 303's gate: 7 of a step's 12 ticks; a slide keeps it open into the next */
        last = sl ? 1.1f : 7.0f / 12.0f;
    else                                 /* the others hold over ties and slides, and end by their DECAY */
        last = sl ? 1.0f : 0.0f;
    hold = (float)ties + last + last * swing_at(at + ties);
    for (i = 0; i < ties; i++)
        hold += swing_at(at + i);
    voice_on(v, &clip.tr[t], st->note, st->vel, glide && step_slid(t, s), st->flags & ST_ACCENT,
             (int32_t)(hold * step_frames()), 0);
}

/* ----------------------------------------------------------------- ARP --- */
static const char *const ARATE_NAME[NARATE] = {"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32"};
static const float ARATE_STEPS[NARATE] = {4.0f, 2.0f, 4.0f / 3.0f, 1.0f, 2.0f / 3.0f, 0.5f};
static const char *const AMODE_NAME[NAMODE] = {"OFF", "UP", "DOWN", "UP+DN", "RAND"};
static const char *const AOCT_NAME[4] = {"1", "2", "3", "4"};
const param_t ARP_PAR[4] = {{"RATE", ARATE_NAME, NARATE}, {"MODE", AMODE_NAME, NAMODE}, {"OCT", AOCT_NAME, 4}, {"GATE", 0, 128}};
#define NHELD 8u
static struct {
    uint8_t note[NHELD], vel[NHELD], n;  /* the notes held, from the lowest: also with ARP off, so it can come in */
    uint8_t on, rate;
    int32_t last;                        /* the tick played last, -1 none */
    float from;                          /* where in lfo_clock its first tick is: 0 while playing */
    uint32_t i;
    int32_t left;                        /* frames to the end of the note sounding, 0 none: only its render's */
} arp[NTRACKS];

uint32_t arp_pick(uint32_t mode, uint32_t i, uint32_t n)
{
    uint32_t k;
    if (n < 2u)
        return 0;
    switch (mode) {
    case 2: return n - 1u - i % n;
    case 3: k = i % (2u * n - 2u); return k < n ? k : 2u * n - 2u - k;
    case 4:
        i = (i + 1u) * 2654435761u;
        i = (i ^ i >> 15) * 2246822519u;
        return (i >> 16) % n;
    default: return i % n;
    }
}
static void arp_hold(uint32_t t, uint32_t note, uint32_t vel)    /* vel 0: let go */
{
    uint32_t i, k;
    for (i = 0; i < arp[t].n && arp[t].note[i] < note; i++)
        ;
    if (i < arp[t].n && arp[t].note[i] == note) {
        if (vel) {
            arp[t].vel[i] = (uint8_t)vel;
            return;
        }
        for (arp[t].n--; i < arp[t].n; i++)
            arp[t].note[i] = arp[t].note[i + 1u], arp[t].vel[i] = arp[t].vel[i + 1u];
    } else if (vel && arp[t].n < NHELD) {
        for (k = arp[t].n++; k > i; k--)
            arp[t].note[k] = arp[t].note[k - 1u], arp[t].vel[k] = arp[t].vel[k - 1u];
        arp[t].note[i] = (uint8_t)note;
        arp[t].vel[i] = (uint8_t)vel;
    }
}
/* swing bends each pair of steps: from the even grid to where it is heard, and back */
static float swing_to(float u)
{
    float w = (float)clip.swing * 0.02f, p = 2.0f * fm_floorf(u * 0.5f), x = u - p;
    return p + (x < 1.0f ? x * (1.0f + w) : 1.0f + w + (x - 1.0f) * (1.0f - w));
}
static float swing_from(float u)
{
    float w = (float)clip.swing * 0.02f, p = 2.0f * fm_floorf(u * 0.5f), x = u - p;
    return p + (x < 1.0f + w ? x / (1.0f + w) : 1.0f + (x - 1.0f - w) / (1.0f - w));
}
static void step_write(uint32_t t, uint32_t s, uint32_t note, uint32_t vel)
{
    step_t *st = &clip.st[t][s];
    st->note = (uint8_t)note;
    st->vel = (uint8_t)vel;
    st->len = 1;
    st->flags = ST_TRIG;                 /* a new note: nothing of the old one stays */
    lock_clear(t, s);
}
static void arp_block(uint32_t n)        /* after seq_block: at most one note a track, in ev like a step's */
{
    uint32_t t;
    for (t = 0; t < NTRACKS; t++) {
        const track_t *k = &clip.tr[t];
        uint32_t rate = k->arp[0] && k->arp[0] <= NARATE ? k->arp[0] - 1u : 3u, gate = k->arp[3] ? k->arp[3] - 1u : 64u, total, w;
        int32_t tick, ticks, at, note;
        float u, step = step_frames(), len = ARATE_STEPS[rate];
        if (!k->arp[1] || !arp[t].n) {
            if (arp[t].on && !arp[t].left)
                voice_off(&voice[t]);    /* (else its note ends by itself) */
            arp[t].on = 0;
            continue;
        }
        if (!arp[t].on) {
            arp[t].on = 1;
            arp[t].i = 0;
            arp[t].last = -1;
            arp[t].from = seq_on ? 0.0f : lfo_clock;     /* stopped: at once */
        }
        if (arp[t].rate != rate)
            arp[t].last = -1;
        arp[t].rate = (uint8_t)rate;
        u = lfo_clock - arp[t].from;
        u += u < 0.0f ? 64.0f : 0.0f;
        ticks = (int32_t)(64.0f / len + 0.5f);
        tick = (int32_t)fm_floorf(swing_from(u) / len + 0.998f);
        at = (int32_t)((swing_to((float)tick * len) - u) * step);
        at = at < 0 ? 0 : at;
        tick %= ticks;
        if (at >= (int32_t)n || tick == arp[t].last)
            continue;
        arp[t].last = tick;
        total = arp[t].n * (1u + (k->arp[2] & 3u));
        w = arp_pick(k->arp[1], arp[t].i++, total);
        note = arp[t].note[w % arp[t].n] + 12 * (int32_t)(w / arp[t].n);
        while (note > 127)
            note -= 12;
        ev[t].at = at;
        ev[t].arp = 1;
        ev[t].note = (uint8_t)note;
        ev[t].vel = arp[t].vel[w % arp[t].n];
        ev[t].gate = gate >= 127u ? 0 : (int32_t)((float)(gate + 1u) / 128.0f * len * step) + 1;
        if (recording && seq_on && seq_step >= 0) {      /* onto the nearest step; its own steps are silent meanwhile */
            uint32_t s = (uint32_t)seq_step;
            if (seq_next + (float)((int32_t)n - at) < 0.5f * step * (1.0f + swing_at(s)))
                s++;
            step_write(t, s % clip.tr[t].len, (uint32_t)note, ev[t].vel);
        }
    }
}
static void arp_on(uint32_t t)           /* only on the core that renders the track */
{
    voice_t *v = &voice[t];
    v->lock_on = 0;
    voice_on(v, &clip.tr[t], ev[t].note, ev[t].vel, 0, 0, 0, 1);
    arp[t].left = ev[t].gate ? ev[t].at + ev[t].gate : 0;
}

static uint8_t side_hit;                 /* SOURCE was played by hand: for the sidechain, below */
static void play_live(uint32_t t, uint32_t note, uint32_t vel)
{
    if (vel && (t & 7u) + 1u == clip.side[0] && ((t & (Q_STEP | Q_HIT)) || !clip.tr[t & 7u].arp[1]))
        side_hit = 1;
    if (t & Q_STEP) {
        step_on(t & 7u, note, 0);
        return;
    }
    if (t & Q_HIT) {
        t &= 7u;
    } else {
        arp_hold(t, note, vel);
        if (clip.tr[t].arp[1] && vel)
            return;                      /* ARP plays it */
    }
    if (!vel) {
        if (held_note[t] == note && !arp[t].on)
            voice_off(&voice[t]);
        return;
    }
    held_note[t] = (uint8_t)note;
    voice[t].lock_on = 0;
    voice_on(&voice[t], &clip.tr[t], (int32_t)note, vel, 0, 0, 0, 1);
    if (recording && seq_on && seq_step >= 0) {     /* onto the nearest step */
        uint32_t len = clip.tr[t].len, s = (uint32_t)seq_step % len;
        if (seq_next < 0.5f * step_frames() * (1.0f + swing_at((uint32_t)seq_step))) {
            s = (s + 1u) % len;
            skip[t] = (int8_t)s;
        }
        step_write(t, s, note, vel);
    }
}

static void midi_in(void)                /* TRACKS: CHAN and the seven after it play tracks 1-8; SELECT: all of them the chosen one */
{
    static uint8_t on[16][128];          /* track + 1 each note went to: its end goes there too, whatever has changed since */
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0x7Fu, vel = (pkt >> 24) & 0x7Fu, ch = st & 15u, t;
        if (st >= 0xF0u) {
            sync_midi(st, d1, vel, port);
            continue;
        }
        if ((st & 0xF0u) == 0x80u)
            vel = 0;
        else if ((st & 0xF0u) != 0x90u)
            continue;
        t = set_v[SET_MIN] == 2u ? midi_track : set_v[SET_MIN] == 1u ? ch - set_v[SET_MCH] : NTRACKS;
        if (on[ch][d1] && (!vel || on[ch][d1] != t + 1u)) {
            play_live(on[ch][d1] - 1u, d1, 0);
            on[ch][d1] = 0;
        }
        if (vel && t < NTRACKS) {
            on[ch][d1] = (uint8_t)(t + 1u);
            play_live(t, d1, vel);
        }
    }
}

static int clip_switch(void)             /* the clip asked for, if any */
{
    int32_t to = clip_next;
    uint32_t t;
    if (to < 0)
        return 0;
    clip_next = -1;
    clip_p = &clips[(uint32_t)to % NCLIPS];
    clip_at = (uint8_t)((uint32_t)to % NCLIPS);
    seq_pos = 0;
    for (t = 0; t < NTRACKS; t++)
        skip[t] = -1;
    return 1;
}

uint32_t clip_bars(const clip_t *c)
{
    uint32_t t, n = 1;
    for (t = 0; t < NTRACKS; t++)
        n = c->tr[t].len > n ? c->tr[t].len : n;
    return (n + 15u) / 16u;
}

static int song_bar(int start)           /* a bar begins: the song's next clip. 0: it is over */
{
    uint32_t p = song_part, x = song_time;
    if (start || song_skip) {
        x = song_sub = 0;
    } else if (++song_sub >= clip_bars(&clip)) {
        song_sub = 0;
        x++;
    }
    if (song_skip)
        seq_pos = 0;
    song_skip = 0;
    if (p < song.n && x >= song.part[p].times) {
        p++;
        x = 0;
        seq_pos = 0;                     /* a part begins at its clip's first step, also after one of the same clip */
    }
    if (p >= song.n) {
        song_part = song_time = 0;
        song_on = 0;
        want_play = 0;
        return 0;
    }
    song_part = (uint8_t)p;
    song_time = (uint8_t)x;
    clip_next = song.part[p].which == clip_at ? -1 : (int8_t)song.part[p].which;
    return 1;
}

#ifdef PLAT_HOST
int fired[NTRACKS];                      /* steps played: for the tests */
#endif
static void seq_fire(int32_t at, uint32_t pos, uint32_t which, uint32_t first, int again)        /* what the tracks of which play on it (first: nothing
                                          * before it to slide from; a bit a track each). again: REPEAT does */
{
    uint32_t t;
    for (t = 0; t < NTRACKS; t++) {
        uint32_t s = pos % clip.tr[t].len;
        const step_t *st = &clip.st[t][s];
        int done = !again && skip[t] == (int8_t)s;
        if (!(which >> t & 1u))
            continue;
        skip[t] = -1;
        if (!(st->flags & ST_TRIG) || clip.tr[t].mute || done || (clip.tr[t].arp[1] && arp[t].n))
            continue;
        if (st->flags & ST_CHANCE) {     /* each track its own throw */
            uint32_t r = (dice + t) * 2654435761u;
            r = (r ^ r >> 15) * 2246822519u;
            if ((r >> 16) * 100u >> 16 >= CHANCE[st->flags >> ST_CHANCE_AT]) {
                missed[t] = 1;
                continue;
            }
        }
        ev[t].at = at;
        ev[t].step = (uint8_t)s;
        ev[t].first = (uint8_t)((first >> t & 1u) || missed[t]);
        missed[t] = 0;
#ifdef PLAT_HOST
        fired[t]++;
#endif
    }
}
static float seq_len;                    /* the step sounding, in frames: longer or shorter with SWING */
#include "lane.c"
static void repeat_block(uint32_t n)     /* before the sequencer's own step, which it silences */
{
    float want = PUNCH_LEN[pun.a[PU_REPEAT] & 15u], step = step_frames();
    if (!(pun.on >> PU_REPEAT & 1u)) {
        rep.back |= (uint8_t)rep_tracks();
        rep.on = 0;
        return;
    }
    if (seq_step < 0)
        return;                          /* from the first step on */
    if (!rep.on || rep.len != want) {
        rep.len = want;
        repeat_from(seq_step, fm_clampf((seq_len - seq_next) / seq_len, 0.0f, 0.999f));
    }
    if (rep.wait * step < (float)n) {    /* (the shortest is 689 frames: one a block) */
        int32_t at = (int32_t)(rep.wait * step);
        rep.heard = rep.src + rep.k;
        seq_fire(at < 0 ? 0 : at, (uint32_t)rep.heard, rep_tracks(), 0xFFu, 1);
        rep.t += rep.wait;
        repeat_next();
        rep.t -= (float)at / step;
        rep.wait += (float)at / step;
    }
    rep.t += (float)n / step;
    rep.wait -= (float)n / step;
    if (rep.t >= 48.0f)                  /* every length comes round in it */
        rep.t -= 48.0f;
}
static void seq_block(uint32_t n)
{
    uint32_t t;
    for (t = 0; t < NTRACKS; t++) {
        ev[t].at = -1;
        ev[t].arp = 0;
    }
    dice ^= dice << 13;
    dice ^= dice >> 17;
    dice ^= dice << 5;
    if (want_play != seq_on || (sync.again && want_play)) {
        int32_t from;
        seq_on = want_play;
        if (seq_on && sync.again) {      /* begun from outside */
            song_on = song_want;
            song_part = song_from;
            song_skip = 0;
        }
        from = seq_on ? sync_begin() : 0;
        sync.again = 0;
        seq_next = 0.0f;
        seq_pos = song_on ? from % 16 : from;
        lfo_clock = (float)(from % 64);
        seq_step = -1;
        if (!seq_on)
            song_on = 0;
        for (t = 0; t < NTRACKS; t++) {
            skip[t] = -1;
            missed[t] = 0;
            arp[t].on = 0;               /* from the first beat, or from now */
            arp[t].left = 0;
            voice_off(&voice[t]);        /* synths let go; a drum rings out */
        }
    }
    if (!seq_on) {
        (void)clip_switch();
        rep.on = 0;
        return;
    }
    if (sync_next(&seq_next) && seq_next < -2.0f * step_frames()) {      /* far behind: over what is lost, within its bar */
        int32_t over = (int32_t)(-seq_next / step_frames());
        over = over < 15 - seq_pos % 16 ? over : 15 - seq_pos % 16;
        seq_pos += over;
        sync.step += over;
        (void)sync_next(&seq_next);
    }
    seq_next = seq_next < 0.0f ? 0.0f : seq_next;
    repeat_block(n);
    if (seq_next < (float)n) {
        int32_t at = (int32_t)seq_next, from = seq_pos;
        int first;
        if (song_on && (seq_pos % 16 == 0 || seq_step < 0) && !song_bar(seq_step < 0))
            return;                      /* the next block stops */
        first = (seq_pos % 16 == 0 || seq_step < 0) && clip_switch();
        if (seq_step < 0)
            seq_pos = from;              /* (from outside it may begin anywhere) */
        first |= seq_step < 0;           /* nothing before it to slide from */
        if (!(seq_pos & 1)) {            /* on the beat's grid: no drift from the steps */
            lfo_clock = 2.0f * fm_floorf(lfo_clock * 0.5f + 0.5f) - (float)at / step_frames();
            lfo_clock += lfo_clock < 0.0f ? 64.0f : 0.0f;
        }
        if (rep_tracks() != 0xFFu) {
            seq_fire(at, (uint32_t)seq_pos, ~rep_tracks() & 0xFFu, first ? 0xFFu : rep.back, 0);
            rep.back = 0;
        }
        if (seq_pos % 4 == 0 && (set_v[SET_CLICK] == 2u || (set_v[SET_CLICK] == 1u && recording))) {
            click.at = at;
            click.f = seq_pos % 16 ? 1000.0f / SRATE : 1500.0f / SRATE;
        }
        seq_step = seq_pos;
        seq_len = step_frames() * (1.0f + swing_at((uint32_t)seq_pos));
        seq_next += seq_len;
        seq_pos++;                       /* (years to its end) */
        sync.step++;
    }
    seq_next -= (float)n;
}

#include "clock_out.c"
#ifdef PLAT_HOST
int heard[NTRACKS];                /* blocks in which a track made sound: for the tests */
#endif
static float bus[2][2][APP_BLOCK], tmp[2][2][APP_BLOCK], gain_now[NTRACKS], send_now[NTRACKS][2];

/* ----------------------------------------------------------- LFO and ENV --- */
static const char *const RATE_NAME[NRATE] = {"4 BAR", "2 BAR", "1 BAR", "1/2", "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32"};
static const float RATE_STEPS[NRATE] = {64.0f, 32.0f, 16.0f, 8.0f, 4.0f, 8.0f / 3.0f, 2.0f, 4.0f / 3.0f, 1.0f, 2.0f / 3.0f, 0.5f};
static const char *const SHAPE_NAME[NSHAPE] = {"TRI", "SAW", "RAMP", "SQR", "RAND"};
const param_t MOD_PAR[2][3] = {
    {{"RATE", RATE_NAME, NRATE}, {"SHAPE", SHAPE_NAME, NSHAPE}, {"DEPTH", 0, 0}},
    {{"ATK", 0, 128}, {"DECAY", 0, 128}, {"DEPTH", 0, 0}},
};
uint32_t mod_dest(const track_t *k, uint32_t saved)      /* never chosen, or a parameter this engine lacks: FILTER */
{
    uint32_t d = saved - 1u;
    if (!saved || d >= NMOD || d == 9u || (d < NPAR && (!ENGINE[k->engine].k[d].name || ENGINE[k->engine].k[d].list)))
        return M_FILTER;
    return d;
}
float lfo_at(uint32_t shape, float p, uint32_t turn)
{
    switch (shape) {
    case 0: return p < 0.25f ? 4.0f * p : p < 0.75f ? 2.0f - 4.0f * p : 4.0f * p - 4.0f;
    case 1: return 1.0f - 2.0f * p;
    case 2: return 2.0f * p - 1.0f;
    case 3: return p < 0.5f ? 1.0f : -1.0f;
    default:
        turn = (turn + 1u) * 2654435761u;
        turn = (turn ^ turn >> 15) * 2246822519u;
        return (float)((turn ^ turn >> 13) & 0xFFFFu) / 32767.5f - 1.0f;
    }
}
static void mod_add(voice_t *v, uint32_t dest, float d, float x, float up)       /* up: x as 0..1 */
{
    if (dest == M_VOL)                   /* only ever down: DEPTH + from silence, - towards it */
        v->m[M_VOL] *= 1.0f - fm_fabsf(d) * (d > 0.0f ? 1.0f - up : up);
    else if (dest == M_PITCH)            /* two octaves at the most, and fine near 0 */
        v->m[M_PITCH] += 24.0f * d * fm_fabsf(d) * x;
    else
        v->m[dest] += d * x;
}
static void mod_run(voice_t *v, const track_t *k, uint32_t t, uint32_t from, uint32_t n)
{
    float d = (float)(int8_t)k->lfo[2] / 63.0f, e = (float)(int8_t)k->env[2] / 63.0f, a = (float)k->env[0] / 127.0f;
    uint32_t i, r = k->lfo[0] ? k->lfo[0] - 1u : 4u;
    v->modded = 1;
    for (i = 0; i < NMOD; i++)
        v->m[i] = 0.0f;
    v->m[M_VOL] = 1.0f;
    if (d != 0.0f) {
        float at = (lfo_clock + (float)from / step_frames()) / RATE_STEPS[r < NRATE ? r : 4u];
        uint32_t turn = (uint32_t)at;
        v->lfo += (lfo_at(k->lfo[1], at - (float)turn, turn + 97u * t) - v->lfo) * 0.4f;        /* its jumps: 3 ms */
        mod_add(v, mod_dest(k, k->lfo[3]), d, v->lfo, 0.5f + 0.5f * v->lfo);
    }
    if (v->rising) {                     /* 2 ms .. 2 s up */
        v->men += (float)n / ((0.002f + 2.0f * a * a) * SRATE);
        if (v->men >= 1.0f) {
            v->men = 1.0f;
            v->rising = 0;
        }
    } else {                             /* 50 ms .. 6.4 s down, to -60 dB */
        v->men *= fm_exp2f(-9.97f * (float)n / (0.05f * fm_exp2f(7.0f * (float)(k->env[1] ? k->env[1] - 1u : 64u) / 127.0f) * SRATE));
        v->men = fm_flush(v->men);
    }
    if (e != 0.0f)
        mod_add(v, mod_dest(k, k->env[3]), e, v->men, v->men);
}

static void shape_track(uint32_t t, shape_t *s, float moved, float *x, float *y, uint32_t n)     /* the step's own values
                                                                     * hold till the next note. moved: by LFO and ENV */
{
    const track_t *k = &clip.tr[t];
    const voice_t *v = &voice[t];
    int32_t f = v->lock_on >> 8 & 1u ? (int32_t)v->lock_v[8] - 64 : (int8_t)k->fx[0];
    if (moved != 0.0f)
        f = (int32_t)fm_clampf((float)f + 63.0f * moved, -63.0f, 63.0f);
    shape(s, f, v->lock_on >> 9 & 1u ? v->lock_v[9] : k->fx[1], 0.22f, x, y, n);
}

/* what LFO and ENV took from each track (VOL, PAN, FILTER), for the compressor: one track's, and each half's sum */
static float took[2][2][APP_BLOCK], key[2][2][APP_BLOCK];
static uint8_t keyed[2];                 /* there is something in key */
static uint8_t key_filter[NTRACKS];      /* shape_key runs: FILTER is one of the moved */

static void track_part(uint32_t t, float *x, float *y, uint32_t from, uint32_t n, int mod, int heard_by_comp)      /* n frames, from into the block */
{
    voice_t *v = &voice[t];
    const track_t *k = &clip.tr[t];
    uint32_t i, m;
    float *kx = took[t & 1u][0] + from, *ky = took[t & 1u][1] + from;
    int fil = (k->lfo[2] && mod_dest(k, k->lfo[3]) == M_FILTER) || (k->env[2] && mod_dest(k, k->env[3]) == M_FILTER);
    x += from;
    y += from;
    if (heard_by_comp && fil && !key_filter[t])
        shape_key[t] = shape_tr[t];
    key_filter[t] = (uint8_t)(heard_by_comp && fil);
    if (!mod) {
        v->modded = 0;
        voice_render(v, k, x, y, n);
        shape_track(t, &shape_tr[t], 0.0f, x, y, n);
        return;
    }
    for (; n; n -= m, from += m, x += m, y += m, kx += m, ky += m) {
        float to = v->inc_to, f, wl, wr;
        m = n < 64u ? n : 64u;           /* 1.5 ms */
        mod_run(v, k, t, from, m);
        f = v->m[M_PITCH] != 0.0f ? fm_exp2f(v->m[M_PITCH] / 12.0f) : 1.0f;
        f *= punch_ratio(t);
        f = f > 1.0f && v->inc * f > 0.18f ? fm_maxf(1.0f, 0.18f / v->inc) : f;
        v->inc *= f;
        v->inc_to *= f;
        voice_render(v, k, x, y, m);
        v->inc = v->slide > 0.0f ? v->inc / f : to;
        v->inc_to = to;
        if (heard_by_comp)
            for (i = 0; i < m; i++)
                kx[i] = x[i], ky[i] = y[i];
        if (key_filter[t])
            shape_track(t, &shape_key[t], 0.0f, kx, ky, m);
        shape_track(t, &shape_tr[t], v->m[M_FILTER], x, y, m);
        if (heard_by_comp && !key_filter[t])
            for (i = 0; i < m; i++)
                kx[i] = x[i], ky[i] = y[i];
        wl = v->m[M_VOL] * fm_minf(1.0f, 1.0f - v->m[M_PAN]) - 1.0f;
        wr = v->m[M_VOL] * fm_minf(1.0f, 1.0f + v->m[M_PAN]) - 1.0f;
        for (i = 0; i < m; i++) {
            v->vl += (wl - v->vl) * 0.012f;
            v->vr += (wr - v->vr) * 0.012f;
            x[i] += x[i] * v->vl;
            y[i] += y[i] * v->vr;
        }
        if (heard_by_comp)
            for (i = 0; i < m; i++)
                kx[i] -= x[i], ky[i] -= y[i];
        v->vl = fm_fabsf(wl - v->vl) < 0.0005f ? wl : v->vl;
        v->vr = fm_fabsf(wr - v->vr) < 0.0005f ? wr : v->vr;
    }
}

/* sidechain: a compressor on each track that gives way, all of them listening to SOURCE: its sound with its effects, before
 * its volume (at 0 it still pushes; muted it does not). A note pushes for 120 ms at most and then lets go: under a kick that
 * rings till the next one the others would never come back. SOURCE is rendered first, whichever core's it is, so nobody is late */
const uint8_t SIDE_MAX[NSIDE] = {60, NSRATIO - 1u, 127, 127};
static const uint8_t SIDE_NEW[NSIDE] = {15, NSRATIO - 1u, 19, 64};     /* -15 dB, INF, 2 ms, 230 ms */
const char *const SRATIO_NAME[NSRATIO] = {"1.5:1", "2:1", "3:1", "4:1", "6:1", "8:1", "12:1", "20:1", "INF"};
static const float SRATIO[NSRATIO] = {1.0f / 3.0f, 0.5f, 2.0f / 3.0f, 0.75f, 5.0f / 6.0f, 0.875f, 11.0f / 12.0f, 0.95f, 1.0f};
#define SIDE_BYTE(i) ((i) == SIDE_REL ? &clip.side[1] : &clip.press[i])
uint32_t side_get(uint32_t i) { return *SIDE_BYTE(i) ? *SIDE_BYTE(i) - 1u : SIDE_NEW[i]; }
void side_set(uint32_t i, uint32_t v) { *SIDE_BYTE(i) = (uint8_t)(v + 1u); }
float side_ms(uint32_t i, uint32_t v) { return i == SIDE_ATK ? fm_exp2f((float)v * (6.643856f / 127.0f)) : 50.0f * fm_exp2f((float)v * (4.321928f / 127.0f)); }

#define SIDE_N (APP_BLOCK / CHUNK)
#define SIDE_FULL 0.5f                   /* the peak that reads 0 dB: a kick's */
volatile float side_in = -99.0f, side_cut;
static float side_buf[4][APP_BLOCK];     /* SOURCE: left, right, and what LFO and ENV took from it */
static float side_oct[SIDE_N + 1u], side_env, side_now[NTRACKS];       /* the cut in octaves (6 dB), every CHUNK */
#define SIDE_LONG 331u                   /* 120 ms, in chunks */
static uint32_t side_hold, side_age = SIDE_LONG;
static int side_src = -1, side_put;      /* the track in side_buf, -1 none; and if there is something in its last two */
static uint8_t side_on;
static float side_want(uint32_t t) { return clip.side[0] && clip.side[0] != t + 1u ? (float)clip.duck[t] / 63.5f : 0.0f; }     /* 64: the compressor's cut; 127: twice that */

static int track_voice(uint32_t t, float *x, float *y, int comp);
static void side_block(void)             /* on the first core, before the tracks */
{
    uint32_t c, i, thr = side_get(SIDE_THR);
    float ka = 1.0f - fm_exp2f(-3.32f * (float)CHUNK / (44.1f * side_ms(SIDE_ATK, side_get(SIDE_ATK))));       /* nine tenths */
    float kr = 1.0f - fm_exp2f(-3.32f * (float)CHUNK / (44.1f * side_ms(SIDE_REL, side_get(SIDE_REL))));
    int hears;
    side_src = clip.side[0] ? (int)clip.side[0] - 1 : -1;
    if (side_src >= 0) {
        side_put = track_voice((uint32_t)side_src, side_buf[0], side_buf[1], clip.mix[2] != 0u || cmp.amt > 0.0f);
        if (side_put) {
            memcpy(side_buf[2], took[side_src & 1][0], sizeof side_buf[2]);
            memcpy(side_buf[3], took[side_src & 1][1], sizeof side_buf[3]);
        }
    }
    if (side_hit)
        side_age = 0;
    side_hit = 0;
    hears = side_src >= 0 && !clip.tr[side_src].mute;
    side_on = side_oct[SIDE_N] > 0.0f;
    side_oct[0] = side_oct[SIDE_N];
    for (c = 0; c < SIDE_N; c++) {
        float pk = 0.0f, over = 0.0f, r = side_oct[c];
        if (side_src >= 0 && ev[side_src].at >= 0 && (uint32_t)ev[side_src].at / CHUNK == c)
            side_age = 0;
        for (i = c * CHUNK; hears && i < (c + 1u) * CHUNK; i++)
            pk = fm_maxf(pk, fm_maxf(fm_fabsf(side_buf[0][i]), fm_fabsf(side_buf[1][i])));
        if (pk >= side_env) {            /* its peaks, held for 12 ms: a low note is one push and not a hundred */
            side_env = pk;
            side_hold = 33u;
        } else if (side_hold) {
            side_hold--;
        } else {
            side_env = fm_maxf(pk, side_env * 0.985f);
        }
        if (side_age < SIDE_LONG && side_env > 1e-5f)
            over = fm_log2f(side_env * (1.0f / SIDE_FULL)) + (float)thr * (1.0f / 6.0206f);
        over = over > 0.0f ? over * SRATIO[side_get(SIDE_RATIO)] : 0.0f;
        side_age += side_age < SIDE_LONG;
        r += (over - r) * (over > r ? ka : kr);
        side_oct[c + 1u] = r < 0.002f ? 0.0f : r;
        side_on |= side_oct[c + 1u] > 0.0f;
    }
    side_env = side_env < 1e-6f ? 0.0f : side_env;
    side_in = side_env > 1e-5f ? 6.0206f * fm_log2f(side_env * (1.0f / SIDE_FULL)) : -99.0f;
    side_cut = 12.0412f * side_oct[SIDE_N];
}
static void side_push(uint32_t t, float *x, float *y, float *a, float *b)       /* a, b: what the compressor hears besides, or 0 */
{
    float want = side_want(t), k = side_now[t], up = (want - k) / (float)SIDE_N, g;
    uint32_t c, i;
    side_now[t] = want;
    if (!side_on || (k == 0.0f && want == 0.0f))
        return;
    g = fm_exp2f(-k * side_oct[0]);
    for (c = 0; c < SIDE_N; c++) {
        float to = fm_exp2f(-(k += up) * side_oct[c + 1u]), step = (to - g) / (float)CHUNK;
        for (i = c * CHUNK; i < (c + 1u) * CHUNK; i++) {
            g += step;
            x[i] *= g;
            y[i] *= g;
            if (a) {
                a[i] *= g;
                b[i] *= g;
            }
        }
        g = to;
    }
}

static int track_voice(uint32_t t, float *x, float *y, int comp)       /* its block, with its effects. 1: took holds something */
{
    const track_t *tr = &clip.tr[t];
    voice_t *v = &voice[t];
    uint32_t cut = ev[t].at >= 0 ? (uint32_t)ev[t].at : 0u;
    int mod = tr->lfo[2] || tr->env[2] || v->vl != 0.0f || v->vr != 0.0f || punch_ratio(t) != 1.0f, put = mod && comp;
    if (cut)
        track_part(t, x, y, 0, cut, mod, put);
    if (ev[t].at >= 0) {
        uint32_t own = v->lock_on;
        if (ev[t].arp)
            arp_on(t);
        else
            step_on(t, ev[t].step, !ev[t].first);
        if ((own | v->lock_on) >> 8 & 3u)
            shape_tr[t].quick = 12u;     /* a FILTER or DRIVE of its own begins and ends with its note */
    }
    track_part(t, x, y, cut, APP_BLOCK - cut, mod, put);
    return put;
}

volatile int16_t scope[NSCOPE];
volatile uint8_t scope_full;
static void scope_take(const float *x, const float *y)   /* one frame in four: 20 ms */
{
    static uint32_t at;
    static float was;
    uint32_t i, k = at;
    for (i = 0; i < APP_BLOCK && !scope_full; i += 4u) {
        float v = 0.5f * (x[i] + y[i]);
        if (k || (was <= 0.0f && v > 0.0f)) {
            scope[k % NSCOPE] = (int16_t)(8192.0f * fm_clampf(v, -3.9f, 3.9f));
            if (++k >= NSCOPE) {
                k = 0;
                scope_full = 1;
            }
        }
        was = v;
    }
    at = k;
}
float lfo_where(uint32_t t)
{
    uint32_t r = clip.tr[t].lfo[0] ? clip.tr[t].lfo[0] - 1u : 4u;
    return lfo_clock / RATE_STEPS[r < NRATE ? r : 4u];
}
float env_where(uint32_t t, int *rising)
{
    *rising = voice[t].rising;
    return voice[t].men;
}
int32_t arp_where(uint32_t t, uint32_t *held)
{
    *held = arp[t].n;
    return arp[t].n ? (int32_t)arp[t].i - 1 : -1;
}
volatile float loud[NTRACKS];            /* its peak, falling to a third in 75 ms: for the lights */
static void render_half(uint32_t half)   /* tracks 1 3 5 7 or 2 4 6 8: drums and synths shared out evenly */
{
    float *bl = bus[half][0], *br = bus[half][1], *x, *y;
    float *sd = send[half][0], *sr = send[half][1];
    uint32_t t, i;
    float *tl, *tw, *kl = key[half][0], *kr = key[half][1];
    int comp = clip.mix[2] != 0u || cmp.amt > 0.0f;
    for (i = 0; i < APP_BLOCK; i++)
        bl[i] = br[i] = sd[i] = sr[i] = 0.0f;
    keyed[half] = 0;
    for (t = half; t < NTRACKS; t += 2u) {
        const track_t *tr = &clip.tr[t];
        voice_t *v = &voice[t];
        float lv = (float)tr->level / 127.0f, want = tr->mute ? 0.0f : lv * lv * 1.5f, g = gain_now[t];
        float d, e;
        int put;
        x = tmp[half][0], y = tmp[half][1], tl = took[half][0], tw = took[half][1];
        if ((int)t == side_src)
            x = side_buf[0], y = side_buf[1], tl = side_buf[2], tw = side_buf[3], put = side_put;
        else
            put = track_voice(t, x, y, comp);
        if (put && !keyed[half]) {
            for (i = 0; i < APP_BLOCK; i++)
                kl[i] = kr[i] = 0.0f;
            keyed[half] = 1;
        }
        side_push(t, x, y, put ? tl : 0, tw);
        punch_mix(t + 1u, x, y);
        d = (float)(v->lock_on >> 10 & 1u ? v->lock_v[10] : tr->fx[2]) / 127.0f;
        e = (float)(v->lock_on >> 11 & 1u ? v->lock_v[11] : tr->fx[3]) / 127.0f;
        if (v->modded) {
            d = fm_clampf(d + v->m[M_DELAY], 0.0f, 1.0f);
            e = fm_clampf(e + v->m[M_VERB], 0.0f, 1.0f);
        }
        d *= d;
        e *= e;
        d = fm_maxf(d, punch_send(t, PU_ECHO));
        e = fm_maxf(e, punch_send(t, PU_VERB));
        for (i = 0; i < APP_BLOCK; i++) {
            float mono;
            g += (want - g) * 0.004f;
            bl[i] += x[i] * g;
            br[i] += y[i] * g;
            if (put) {
                kl[i] += tl[i] * g;
                kr[i] += tw[i] * g;
            }
            mono = (x[i] + y[i]) * g * 0.5f;
            send_now[t][0] += (d - send_now[t][0]) * 0.004f;
            send_now[t][1] += (e - send_now[t][1]) * 0.004f;
            sd[i] += mono * send_now[t][0];
            sr[i] += mono * send_now[t][1];
        }
        gain_now[t] = g;
        if (t == midi_track)
            scope_take(x, y);
        d = 0.0f;
        for (i = 0; i < APP_BLOCK; i += 4u) {
            e = fm_fabsf(x[i]) + fm_fabsf(y[i]);
            d = e > d ? e : d;
        }
        d *= g * 0.5f;
        e = loud[t] * 0.93f;
        loud[t] = d > e ? d : e < 0.0001f ? 0.0f : e;
        if (arp[t].left > 0 && (arp[t].left -= (int32_t)APP_BLOCK) <= 0) {
            arp[t].left = 0;
            voice_off(v);
        }
#ifdef PLAT_HOST
        for (i = 0; i < APP_BLOCK; i++)
            if (fm_fabsf(x[i] * g) > 0.02f) {
                heard[t]++;
                break;
            }
#endif
    }
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    static float master_now;
    float master = (float)master_q12 * (8300000.0f / 4096.0f);
    uint32_t i;
    float *l = bus[0][0], *r = bus[0][1];
    int two;
    if (hush > 1u) {
        memset(lr, 0, 2u * n * sizeof *lr);
        q_r = q_w;
        sync_reset();
        hush = 3;
        return;
    }
    if (fx_empty)
        fx_clear();
    sync_block();
    midi_in();
    while (q_r != q_w) {
        play_live(q[q_r % QN].track, q[q_r % QN].note, q[q_r % QN].vel);
        q_r++;
    }
    lfo_clock += (float)APP_BLOCK / step_frames();
    lfo_clock -= lfo_clock >= 64.0f ? 64.0f : 0.0f;
    lane_block(APP_BLOCK);
    punch_block();
    seq_block(APP_BLOCK);
    out_block(APP_BLOCK);
    arp_block(APP_BLOCK);
    side_block();
    two = plat_cpu2_on() && plat_cpu2_run(render_half, 1u);
    render_half(0);
    if (!two || plat_cpu2_wait() != 0)
        render_half(1);
    two = plat_cpu2_on() && plat_cpu2_run(fx_reverb, 0u);
    fx_delay();
    if (!two || plat_cpu2_wait() != 0)
        fx_reverb(0);
    for (i = 0; i < APP_BLOCK; i++) {
        l[i] += bus[1][0][i];
        r[i] += bus[1][1][i];
    }
    fx_return(l, r);
    if (keyed[0] && keyed[1])
        for (i = 0; i < APP_BLOCK; i++) {
            key[0][0][i] += key[1][0][i];
            key[0][1][i] += key[1][1][i];
        }
    fx_comp(clip.mix[2], l, r, keyed[0] ? key[0][0] : keyed[1] ? key[1][0] : 0, keyed[0] ? key[0][1] : keyed[1] ? key[1][1] : 0);
    shape(&shape_mix, (int8_t)clip.mix[0], clip.mix[1], 0.45f, l, r, APP_BLOCK);
    punch_mix(0, l, r);
    if (click.at >= 0 || click.env > 0.0f) {     /* past every effect */
        float v = 0.6f * (float)set_v[SET_CLVOL] / 127.0f;
        for (i = 0; i < APP_BLOCK; i++) {
            if ((int32_t)i == click.at)
                click.env = 1.0f, click.ph = 0.0f;
            click.ph = wrap(click.ph + click.f);
            click.env *= 0.9975f;
            l[i] += v * click.env * fm_sin_turns(click.ph);
            r[i] += v * click.env * fm_sin_turns(click.ph);
        }
        click.at = -1;
        click.env = click.env < 0.001f ? 0.0f : click.env;
    }
    for (i = 0; i < n; i++) {
        master_now += (master - master_now) * 0.004f;
        lr[2 * i] = (int32_t)(fm_tanhf(l[i]) * master_now);
        lr[2 * i + 1] = (int32_t)(fm_tanhf(r[i]) * master_now);
    }
    if (hush) {
        for (i = 0; i < n; i++) {
            float f = (float)(n - 1u - i) / (float)n;
            lr[2 * i] = (int32_t)((float)lr[2 * i] * f);
            lr[2 * i + 1] = (int32_t)((float)lr[2 * i + 1] * f);
        }
        hush = 2;
    }
}

void app_panic(void)
{
    uint32_t t;
    want_play = 0;
    fx_empty = 1;
    for (t = 0; t < NTRACKS; t++) {
        voice[t].on = 0;
        arp[t].n = arp[t].on = 0;
        voice[t].dl = voice[t].dr = voice[t].lastl = voice[t].lastr = 0.0f;
    }
}

void preset_load(track_t *t)
{
    uint32_t i;
    for (i = 0; i < NPAR; i++)
        t->p[i] = ENGINE[t->engine].preset[t->preset].p[i];
}

static void clip_new(void)
{
    static const uint8_t ENG[NTRACKS] = {ENG_KICK, ENG_SNARE, ENG_HAT, ENG_CLAP, ENG_BASS, ENG_CHORD, ENG_FM, ENG_SUPER};
    static const uint8_t LEVEL[NTRACKS] = {110, 96, 84, 92, 96, 84, 84, 80};
    static const uint8_t NOTE[NTRACKS] = {60, 60, 60, 60, 36, 48, 60, 60};
    static const int8_t OCT[NTRACKS] = {0, 0, 0, 0, -2, -1, 0, 0};
    uint32_t t, s;
    memset(&clip, 0, sizeof clip);
    clip.magic = CLIP_MAGIC;
    clip.version = CLIP_VERSION;
    clip.bpm = 120;
    memcpy(clip.space, SPACE_NEW, sizeof clip.space);
    for (t = 0; t < NTRACKS; t++) {
        track_t *k = &clip.tr[t];
        k->engine = ENG[t];
        k->level = LEVEL[t];
        k->len = 16;
        k->oct = OCT[t];
        k->note = NOTE[t];
        preset_load(k);
        for (s = 0; s < MAXSTEPS; s++) {
            clip.st[t][s].note = NOTE[t];
            clip.st[t][s].vel = 100;
            clip.st[t][s].len = 1;
        }
    }
}

static void clip_v1(void)                /* a clip of the first OCTO: its notes, levels and tempo, in the new sounds */
{
    static const uint8_t DRUM[7][2] = {{ENG_KICK, 0}, {ENG_SNARE, 0}, {ENG_HAT, 0}, {ENG_HAT, 1}, {ENG_PERC, 0},
                                       {ENG_SNARE, 4}, {ENG_PERC, 4}};
    static const uint8_t SAW[4][2] = {{ENG_BASS, 0}, {ENG_BASS, 1}, {ENG_SUPER, 0}, {ENG_SUPER, 1}};
    uint32_t t, s;
    for (t = 0; t < NTRACKS; t++) {
        track_t *k = &clip.tr[t];
        const uint8_t *to = k->engine ? SAW[k->preset & 3u] : DRUM[k->preset % 7u];
        k->engine = to[0];
        k->preset = to[1];
        preset_load(k);
        for (s = 0; s < MAXSTEPS; s++)
            clip.st[t][s].flags &= ST_TRIG;
    }
    memset(clip.lock, 0, sizeof clip.lock);
    clip.version = 2u;
}

static void clip_v2(void)                /* a clip from before the effects: all of them off, it sounds as it did */
{
    uint32_t t;
    for (t = 0; t < NTRACKS; t++)
        memset(clip.tr[t].fx, 0, sizeof clip.tr[t].fx);
    memset(clip.mix, 0, sizeof clip.mix);
    memcpy(clip.space, SPACE_NEW, sizeof clip.space);
    clip.version = CLIP_VERSION;
}
void clip_blank(clip_t *c, const clip_t *from)   /* a free place with from's sounds and tempo (from may be c) */
{
    uint32_t t, s;
    if (c != from)
        memcpy(c, from, sizeof *c);
    for (t = 0; t < NLOCKS; t++)
        c->lock[t].b[0] = 0;
    for (t = 0; t < NTRACKS; t++)
        for (c->tr[t].top = c->tr[t].len, s = 0; s < MAXSTEPS; s++) {
            c->st[t][s].flags = 0;
            c->st[t][s].note = c->tr[t].note;
            c->st[t][s].vel = 100;
            c->st[t][s].len = 1;
        }
    c->lane = 0;
    c->empty = 1;
}
static int filter_ok(uint8_t f) { return (int8_t)f >= -63 && (int8_t)f <= 63; }

static void clip_steps(void)             /* steps as older versions kept them: a length, and the slide on its target */
{
    uint32_t t, s, i;
    for (t = 0; t < NTRACKS; t++) {
        uint32_t len = clip.tr[t].len;
        for (s = 0; s < len; s++) {
            step_t *st = &clip.st[t][s];
            if ((st->flags & ST_TRIG) && (st->flags & ST_GLIDE))
                for (i = 1; i < len; i++)
                    if (clip.st[t][(s + len - i) % len].flags & ST_TRIG) {
                        clip.st[t][(s + len - i) % len].flags |= ST_SLIDE;
                        break;
                    }
            for (i = 1; (st->flags & ST_TRIG) && i < st->len && i < len && !(clip.st[t][(s + i) % len].flags & ST_TRIG); i++)
                clip.st[t][(s + i) % len].flags |= ST_TIE;
        }
        for (s = 0; s < MAXSTEPS; s++) {
            clip.st[t][s].len = 1;
            clip.st[t][s].flags &= ST_TRIG | ST_ACCENT | ST_SLIDE | ST_TIE | ST_CHANCE;
        }
    }
}

uint8_t clips_read;
volatile uint8_t hush;
uint16_t clip_old;                /* a bit a clip read from an older format: worth a SAVE */
static int clip_ok(void)                 /* nothing out of range may reach the render */
{
    uint32_t t, i;
    if (clip.magic != CLIP_MAGIC || clip.version != CLIP_VERSION || clip.bpm < 40u || clip.bpm > 240u || clip.empty > 1u || clip.swing > 25u)
        return 0;
    if (clip.space[0] >= NDIV || clip.space[1] > 127u || clip.space[2] > 127u || clip.space[3] > 127u ||
        !filter_ok(clip.mix[0]) || clip.lane > MAXSTEPS / 16u || clip.mix[1] > 127u || clip.mix[2] > 127u)
        return 0;
    for (t = 0; t < NTRACKS; t++) {
        const track_t *k = &clip.tr[t];
        if (k->engine >= NENG || k->preset >= ENGINE[k->engine].npreset || k->level > 127u || k->mute > 1u ||
            !k->len || k->len > MAXSTEPS || k->top > MAXSTEPS || k->oct < -3 || k->oct > 3 || k->note > 127u ||
            k->arp[0] > NARATE || k->arp[1] >= NAMODE || k->arp[2] > 3u || k->arp[3] > 128u || k->lfo[0] > NRATE || k->lfo[1] >= NSHAPE || !filter_ok(k->lfo[2]) || k->lfo[3] > NMOD || k->env[0] > 127u ||
            k->env[1] > 128u || !filter_ok(k->env[2]) || k->env[3] > NMOD || !filter_ok(k->fx[0]) || k->fx[1] > 127u || k->fx[2] > 127u || k->fx[3] > 127u)
            return 0;
        for (i = 0; i < 16u; i++)
            if (k->p[i] > 127u || (i < NPAR && ENGINE[k->engine].k[i].list && k->p[i] >= ENGINE[k->engine].k[i].n))
                return 0;
        for (i = 0; i < MAXSTEPS; i++)
            if (clip.st[t][i].note > 127u || clip.st[t][i].vel > 127u || !clip.st[t][i].len || clip.st[t][i].len > 64u)
                return 0;
    }
    for (i = 0; i < NLOCKS; i++) {
        const uint8_t *b = clip.lock[i].b;
        int32_t fx = lane_fx(&clip.lock[i]);
        if (b[0] && (b[0] < 0x80u || b[1] >= MAXSTEPS || (fx < 0 && b[2] > 127u) || fx >= (int32_t)NPUNCH || (fx >= 0 && b[2] >> 4 > NTRACKS)))
            return 0;
    }
    return 1;
}

static int song_ok(void)
{
    uint32_t i;
    if (song.magic != SONG_MAGIC || song.version != 1u || song.n > NPARTS)
        return 0;
    for (i = 0; i < song.n; i++)
        if (song.part[i].which >= NCLIPS || !song.part[i].times || song.part[i].times > MAXTIMES)
            return 0;
    return 1;
}

void tempo_set(uint32_t bpm)
{
    uint32_t i;
    for (i = 0; i < NCLIPS; i++)
        clips[i].bpm = (uint16_t)bpm;
}
void clips_open(uint32_t read)
{
    uint32_t t;
    clip_old = 0;
    for (t = 0; t < NCLIPS; t++) {
        int got;
        clip_p = &clips[t];
        got = (read >> t & 1u) && clip.magic == CLIP_MAGIC;
        if (got && clip.version == 1u)
            clip_v1();
        if (got && clip.version == 2u) {
            clip_v2();
            clip_old |= (uint16_t)(1u << t);
        }
        if (got && clip_ok()) {
            uint32_t i, bad = clip.side[0] > NTRACKS;
            for (i = 0; i < NTRACKS; i++)
                bad |= clip.duck[i] > 127u;
            for (i = 0; i < NSIDE; i++)
                bad |= *SIDE_BYTE(i) > SIDE_MAX[i] + 1u;
            if (bad)                     /* nothing older wrote there; if it did, no sidechain, but the clip stays */
                memset(clip.side, 0, sizeof clip.side + sizeof clip.duck + sizeof clip.press);
            clip_steps();
        } else {
            clip_new();
            clip.empty = 1;
        }
    }
    for (t = 0; t < NCLIPS - 1u && clips[t].empty; t++)
        ;
    tempo_set(clips[t].bpm);             /* before there were projects each had its own: the first one's */
    clip_p = clips;
    clip_at = 0;
    clip_next = -1;
    song_on = song_part = song_time = song_skip = 0;
    seq_pos = 0;
    for (t = 0; t < NTRACKS; t++)
        skip[t] = -1;
    lane_r = lane_w;                     /* (played on what was here before) */
    clips_read = 1;
    if (!song_ok()) {
        memset(&song, 0, sizeof song);
        song.magic = SONG_MAGIC;
        song.version = 1u;
    }
}
void app_init(void)
{
    uint32_t t;
    for (t = 0; t < NTRACKS; t++)
        voice[t].rnd = 0x9E3779B9u * (t + 1u);
    clips_open(project_boot());
    plat_cpu2_set(1);
}
