/* The played effects a clip keeps (PLAY and REC on, punch.c's effects held): a lane of steps of its own, with any of them on
 * each step and how much. They live among the parameter locks, with the parameters no track has: b[0] = 0x80 | (effect & 7)
 * << 4 | 12 + (effect >> 3), b[1] the step, b[2] how much | over what << 4 (0 all, 1..8 a track). The lane is clip.lane bars long, over and over in a longer clip.
 * A step takes what is held at its middle; one let go before any middle came goes to the nearest step. The render notes
 * them down, the panel writes them (lane_take): nobody else writes there. Part of seq.c */
#define LANE_TAPE (1u << PU_REVERSE | 1u << PU_SCRATCH | 1u << PU_STOP)
#define LANE_CUT (1u << PU_LOW | 1u << PU_HIGH)
static uint32_t lane_rivals(uint32_t on)         /* one of these at a time */
{
    return (on & LANE_TAPE ? LANE_TAPE & ~on : 0u) | (on & LANE_CUT ? LANE_CUT & ~on : 0u);
}
static int32_t lane_fx(const lock_t *l) { return l->b[0] >= 0x80u && (l->b[0] & 15u) >= NLOCKPAR ? (l->b[0] >> 4 & 7) | ((l->b[0] & 15) - (int)NLOCKPAR) << 3 : -1; }
static uint32_t lane_step(const clip_t *c, int32_t pos)  /* the lane's step under the sequencer's */
{
    return c->lane && pos >= 0 ? (uint32_t)pos % (clip_bars(c) * 16u) % (c->lane * 16u) : 255u;
}
uint32_t lane_bar(void) { uint32_t s = lane_step(&clip, seq_step); return s == 255u ? 0u : s / 16u; }
static int lane_of(const lock_t *l, uint32_t tgt) { return lane_fx(l) >= 0 && (tgt == LANE_ANY || l->b[2] >> 4 == tgt); }
uint32_t lane_mask(uint32_t fx, uint32_t bar, uint32_t tgt)      /* a bit a step of that bar. tgt: over what, or LANE_ANY */
{
    uint32_t i, m = 0;
    for (i = 0; i < NLOCKS; i++)
        if (lane_of(&clip.lock[i], tgt) && lane_fx(&clip.lock[i]) == (int32_t)fx && clip.lock[i].b[1] >> 4 == bar)
            m |= 1u << (clip.lock[i].b[1] & 15u);
    return m;
}
uint32_t lane_has(uint32_t tgt)                          /* a bit an effect the clip keeps */
{
    uint32_t i, m = 0;
    for (i = 0; i < NLOCKS; i++)
        if (lane_of(&clip.lock[i], tgt))
            m |= 1u << lane_fx(&clip.lock[i]);
    return m;
}
void lane_clear(uint32_t fx, uint32_t tgt)                     /* a bit each: gone from every step */
{
    uint32_t i;
    for (i = 0; i < NLOCKS; i++)
        if (lane_of(&clip.lock[i], tgt) && fx >> lane_fx(&clip.lock[i]) & 1u)
            clip.lock[i].b[0] = 0;
    if (!lane_has(LANE_ANY))
        clip.lane = 0;
}
static int lane_put(clip_t *c, uint32_t s, uint32_t fx, uint32_t amt)    /* amt: b[2]. -1: no room */
{
    uint32_t i, spare = NLOCKS;
    for (i = 0; i < NLOCKS; i++) {
        if (lane_fx(&c->lock[i]) == (int32_t)fx && c->lock[i].b[1] == s) {
            c->lock[i].b[2] = (uint8_t)amt;
            return 0;
        }
        if (!c->lock[i].b[0] && spare == NLOCKS)
            spare = i;
    }
    if (spare == NLOCKS)
        return -1;
    c->lock[spare].b[1] = (uint8_t)s;
    c->lock[spare].b[2] = (uint8_t)amt;
    __asm__ volatile("" ::: "memory");
    c->lock[spare].b[0] = (uint8_t)(0x80u | (fx & 7u) << 4 | (NLOCKPAR + (fx >> 3)));
    return 0;
}

/* what the render notes down for the panel */
#define LANE_Q 16u
static struct { uint16_t on; uint8_t clip_n, step, amt[NPUNCH]; }     /* amt: as b[2] */  lane_q[LANE_Q];
static volatile uint32_t lane_r, lane_w;
#define LANE_AGE 4u                      /* blocks, 23 ms: a white key a little before its black one plays the effect chosen before for
                                          * less than that, and it is not kept */
static struct { uint32_t was, due; int32_t last; uint8_t age[NPUNCH]; } lane_rec = {.last = -1};      /* due: begun, and on no step yet */
static void lane_note(uint32_t on, int32_t pos)
{
    uint32_t i;
    if (!on || lane_w - lane_r >= LANE_Q)
        return;
    lane_q[lane_w % LANE_Q].on = (uint16_t)on;
    lane_q[lane_w % LANE_Q].clip_n = clip_at;
    lane_q[lane_w % LANE_Q].step = (uint8_t)((uint32_t)pos % (clip_bars(&clip) * 16u));
    for (i = 0; i < NPUNCH; i++)
        lane_q[lane_w % LANE_Q].amt[i] = (uint8_t)(punch_amt[i] | punch_tgt << 4);
    __asm__ volatile("" ::: "memory");
    lane_w++;
}
int lane_take(uint32_t *changed)                 /* the panel's: a bit a clip written. -1: no room for all of it */
{
    int bad = 0;
    for (; lane_r != lane_w; lane_r++) {
        uint32_t n = lane_q[lane_r % LANE_Q].clip_n, on = lane_q[lane_r % LANE_Q].on, s = lane_q[lane_r % LANE_Q].step, i, k;
        clip_t *c = &clips[n];
        uint32_t bars = clip_bars(c), gone = lane_rivals(on);
        if (c->lane && c->lane < bars)           /* the clip has grown: its new bars begin as the ones before, like the notes */
            for (i = 0; i < NLOCKS; i++)
                if (lane_fx(&c->lock[i]) >= 0 && c->lock[i].b[1] < c->lane * 16u)
                    for (k = c->lock[i].b[1] + c->lane * 16u; k < bars * 16u; k += c->lane * 16u)
                        bad |= lane_put(c, k, (uint32_t)lane_fx(&c->lock[i]), c->lock[i].b[2]);
        c->lane = (uint8_t)(c->lane > bars ? c->lane : bars);
        for (i = 0; i < NLOCKS; i++)
            if (lane_fx(&c->lock[i]) >= 0 && c->lock[i].b[1] == s && gone >> lane_fx(&c->lock[i]) & 1u)
                c->lock[i].b[0] = 0;
        for (i = 0; i < NPUNCH; i++)
            if (on >> i & 1u)
                bad |= lane_put(c, s, i, lane_q[lane_r % LANE_Q].amt[i]);
        *changed |= 1u << n;
    }
    return bad;
}

static int32_t lane_next(uint32_t n)             /* the step that sounds in this block: one about to begin counts already. -1: not known yet */
{
    if (!seq_on)
        return want_play && !song_on && clip_next < 0 && !sync.run ? 0 : -1;
    if (seq_next >= (float)n)
        return seq_step;
    if (seq_pos % 16 == 0 && (clip_next >= 0 || song_skip ||
                              (song_on && song_sub + 1u >= clip_bars(&clip) && (song_part >= song.n || song_time + 1u >= song.part[song_part].times))))
        return -1;                       /* another clip, or this one from its start: from the next block on */
    return seq_pos;
}
static void lane_block(uint32_t n)       /* before punch_block: what is held, with what the clip keeps under it */
{
    uint32_t live = punch_on, i, old = 0, ahead = lane_step(&clip, lane_next(n)), now = lane_step(&clip, seq_step), on = 0, on_now = 0;
    pun.has = 0;
    for (i = 0; clip.lane && i < NLOCKS; i++) {
        int32_t fx = lane_fx(&clip.lock[i]);
        if (fx < 0)
            continue;
        pun.has |= 1u << fx;
        on_now |= (uint32_t)(clip.lock[i].b[1] == now) << fx;
        if (clip.lock[i].b[1] == ahead) {
            on |= 1u << fx;
            if (!(live >> fx & 1u))
                pun.a[fx] = clip.lock[i].b[2] & 15u, pun.t[fx] = clip.lock[i].b[2] >> 4;
        }
    }
    if (!(on_now >> PU_REPEAT & 1u) && !rep.on)
        on &= ~(1u << PU_REPEAT);        /* it repeats the step it is on: once that one has begun */
    on &= ~lane_rivals(live);
    for (i = 0; i < NPUNCH; i++)
        if (live >> i & 1u || !(pun.has >> i & 1u))
            pun.a[i] = punch_amt[i];
    for (i = 0; i < NPUNCH; i++)
        if (live >> i & 1u)
            pun.t[i] = punch_tgt;
    pun.on = live | on;
    pun.arm = punch_arm || pun.has & LANE_TAPE;
    punch_now = pun.on;

    if (!recording || !seq_on || seq_step < 0) {
        lane_rec.was = lane_rec.due = 0;
        lane_rec.last = -1;
        return;
    }
    lane_rec.due |= live & ~lane_rec.was;
    for (i = 0; i < NPUNCH; i++) {
        if (live & ~lane_rec.was & 1u << i)
            lane_rec.age[i] = 0;
        lane_rec.age[i] += live >> i & 1u && lane_rec.age[i] < 255u;
        old |= (uint32_t)(lane_rec.age[i] >= LANE_AGE) << i;
    }
    if (lane_rec.due & ~live) {          /* a short one */
        lane_note(lane_rec.due & ~live & old, seq_step + (lane_rec.last == seq_step));
        lane_rec.due &= live;
    }
    if (lane_rec.last != seq_step && seq_next <= 0.5f * seq_len - fm_minf((float)(LANE_AGE * n), 0.4f * seq_len)) {
        lane_rec.last = seq_step;        /* LANE_AGE past the middle of a step: on since then */
        lane_note(live & old, seq_step);
        lane_rec.due &= ~(live & old);
    }
    lane_rec.was = live;
}
