/* SYNC IN: the tempo, PLAY and STOP come from MIDI (USB or the jack): 24 ticks a quarter note, Start, Continue, Stop, and the
 * song position that comes before Continue. Each tick has the time it landed, not the block's; a line through the last ones
 * is the clock, so one late tick moves nothing. Everything sounds one block after its tick (5.8 ms), always the same.
 * Pressed by hand while the other one plays, PLAY comes in where it is. Without ticks for half a second there is no clock: what
 * plays goes on at the last tempo, and stopped the project's own is back. Part of seq.c; all of it in the render, but
 * sync_state and tempo_now */
#define SYNC_LATE ((float)APP_BLOCK)
#define SYNC_LOST (SRATE * 0.5f)
volatile uint8_t song_from, song_want;   /* the panel is on SONG: a Start plays the song, from this part */
static struct {
    float per, age;                      /* a tick, in frames; how long before this block the last one was, on the line */
    float real;                          /* and when it did come */
    uint32_t k;                          /* ticks on the line, up to 24; 0 no clock */
    int32_t n;                           /* the last tick's number since the other one's beginning */
    int32_t spp;                         /* where a Continue starts, in steps */
    uint8_t port, armed, run, again, off;        /* armed: at the next tick it begins. again: from there, also if it played already. off: far from the line, in a row */
    int32_t step;                        /* the sequencer's next step in the other one's count */
} sync;
static volatile float sync_bpm;          /* 0: the project's own */

float tempo_now(void) { float b = sync_bpm; return b > 0.0f ? b : (float)clip.bpm; }
int sync_state(void) { return set_v[SET_SYNC] != 1u ? 0 : sync_bpm > 0.0f ? 2 : 1; }     /* 1: waiting for a clock, 2: following */
static float step_frames(void) { return SRATE * 15.0f / tempo_now(); }

static void sync_reset(void)
{
    sync.k = 0;
    sync.armed = sync.run = sync.again = sync.off = 0;
    sync.n = sync.spp = 0;
    sync_bpm = 0.0f;
}
static void sync_tick(float a)           /* a: frames since it landed */
{
    float e, g, h, gap = sync.real - a;
    sync.real = a;
    if (sync.armed) {
        sync.armed = 0;
        sync.run = sync.again = 1;
        sync.n = 6 * sync.spp;
        want_play = 1;
        if (!sync.k)
            sync.per = SRATE * 2.5f / (float)clip.bpm;
        sync.k = sync.k > 3u ? 4u : 1u;  /* it may not be in time with the ones before, but the tempo is most likely theirs */
        sync.off = 0;
        sync.age = a;
        return;
    }
    sync.n++;
    if (!sync.k) {
        sync.k = 1;
        sync.per = SRATE * 2.5f / (float)clip.bpm;
        sync.age = a;
        return;
    }
    e = sync.age - sync.per - a;         /* after where the line has it: + */
    if (sync.k > 1u && fm_fabsf(e) > 0.3f * sync.per && ++sync.off < 3u) {
        sync.age -= sync.per;            /* one or two: held up on the way */
        return;
    }
    if (sync.off >= 3u)
        sync.k = 1;                      /* it is another tempo */
    sync.off = 0;
    if (sync.k == 1u) {                  /* the first gap says all there is to know */
        sync.per = fm_clampf(gap, SRATE * 2.5f / 300.0f, SRATE * 2.5f / 20.0f);
        sync.age = a;
        sync.k = 2;
    } else {                             /* the best line through the first 24, and from then on as heavy as those */
        float k = (float)sync.k + 1.0f;
        g = 2.0f * (2.0f * k - 1.0f) / (k * (k + 1.0f));
        h = 6.0f / (k * (k + 1.0f));
        sync.age -= sync.per + g * e;
        sync.per = fm_clampf(sync.per + h * e, SRATE * 2.5f / 300.0f, SRATE * 2.5f / 20.0f);
        sync.k += sync.k < 24u;
    }
    if (sync.k > 3u)
        sync_bpm = SRATE * 2.5f / sync.per;
}
static void sync_midi(uint32_t st, uint32_t d1, uint32_t d2, int port)
{
    if (set_v[SET_SYNC] != 1u || (st != 0xF2u && st != 0xF8u && st != 0xFAu && st != 0xFBu && st != 0xFCu))
        return;
    if (sync.k && port != sync.port)     /* one at a time: the first, while it lasts */
        return;
    sync.port = (uint8_t)port;
    if (st == 0xF8u) {
        float a = (float)(int32_t)(plat_ticks24() - plat_midi_in_t24()) * (SRATE / 24e6f);
        sync_tick(fm_clampf(a, -64.0f, SRATE * 0.1f));
    } else if (st == 0xF2u) {
        if (!sync.run)
            sync.spp = (int32_t)(d1 | d2 << 7);
    } else if (st == 0xFCu) {
        if (sync.run)
            sync.spp = sync.n / 6 + 1;   /* a Continue with no position goes on from here */
        sync.run = sync.armed = 0;
        want_play = 0;
    } else {
        if (st == 0xFAu)
            sync.spp = 0;
        sync.armed = 1;
    }
}
static void sync_block(void)             /* as a block begins, before its MIDI */
{
    if (set_v[SET_SYNC] != 1u) {
        if (sync.k || sync.armed || sync.run || sync_bpm > 0.0f)
            sync_reset();
        return;
    }
    if (!sync.k) {
        if (!seq_on && !want_play)
            sync_bpm = 0.0f;
        return;
    }
    sync.age += (float)APP_BLOCK;
    sync.real += (float)APP_BLOCK;
    if (sync.real > SYNC_LOST) {
        sync.k = 0;
        sync.run = 0;
    }
}
static float sync_pos(void) { return ((float)(sync.n % 6) + (sync.age - SYNC_LATE) / sync.per) / 6.0f; }      /* this block's first frame, in steps after n / 6 */
static int sync_next(float *next)        /* frames to the sequencer's next step. 0: it is on its own */
{
    if (!sync.run || !sync.k)
        return 0;
    *next = ((float)(sync.step - sync.n / 6) + (sync.step & 1 ? 0.02f * (float)clip.swing : 0.0f) - sync_pos()) * 6.0f * sync.per;
    return 1;
}
static int32_t sync_begin(void)          /* the step it starts on: the other one's next */
{
    sync.step = 0;
    if (!sync.run || !sync.k)
        return 0;
    sync.step = sync.n / 6 + (sync.again ? 0 : (int32_t)fm_floorf(sync_pos()) + 1);
    sync.step = sync.step < 0 ? 0 : sync.step;
    return sync.step;
}
