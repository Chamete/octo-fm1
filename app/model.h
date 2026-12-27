/* The clip as it is saved. One clip = one store object, so its size is fixed: see PLAN.md section 5. */
#pragma once
#define NCLIPS 16u
#define NTRACKS 8u
#define MAXSTEPS 64u
#define NLOCKS 448u
#define NPAR 8u                          /* a sound's parameters: two pages of four */
#define CLIP_MAGIC 0x4F43544Fu
#define CLIP_VERSION 3u                  /* 2: the engines of phase 3, parameter locks; 3: effects */

/* saved by number: add at the end */
enum { ENG_KICK, ENG_SNARE, ENG_CLAP, ENG_HAT, ENG_PERC, ENG_BASS, ENG_SUPER, ENG_CHORD, ENG_FM, ENG_WAVE,
       ENG_ACID, NENG };
#define ENG_SYNTH ENG_BASS               /* from here on: played by note */

#define ST_TRIG 1u
#define ST_GLIDE 2u                      /* older clips only: slid here from the note before (clip_steps) */
#define ST_ACCENT 4u
#define ST_SLIDE 8u                      /* as a 303's: this note runs into the next one and slides to its pitch */
#define ST_TIE 16u                       /* no new note: the one before goes on. Neither TRIG nor TIE: a rest */
#define ST_CHANCE 0xE0u                  /* three bits: how often the note sounds, CHANCE[] in seq.c. 0: always */
#define ST_CHANCE_AT 5u
#define NCHANCE 8u
typedef struct {
    uint8_t note, vel;
    uint8_t len;                         /* always 1 since ties (ST_TIE); more in older clips: clip_steps */
    uint8_t flags;                       /* ST_* */
} step_t;

typedef struct {
    uint8_t engine, preset, level, mute;
    uint8_t len;                         /* steps in the track */
    int8_t oct;                          /* the keys' octave */
    uint8_t note;                        /* the note a new step gets: the last one played */
    uint8_t top;                         /* the longest it has been (0: 16): beyond it the steps were never seen */
    uint8_t p[16];                       /* 0..127; the first NPAR are the engine's */
    uint8_t fx[4];                       /* FILTER (signed, 0 off), DRIVE, to DELAY, to REVERB */
    uint8_t lfo[4];                      /* RATE + 1, SHAPE, DEPTH (signed), DEST + 1. Zeros: never touched, does nothing */
    uint8_t env[4];                      /* ATK, DECAY + 1, DEPTH (signed), DEST + 1 */
    uint8_t arp[4];                      /* RATE + 1, MODE (0 off), octaves - 1, GATE + 1 */
} track_t;

/* a parameter lock: one step's own value of one parameter. b[0] = 0x80 | track << 4 | parameter (0: free), b[1] the
 * step, b[2] the value. Parameters: 0..7 the engine's, 8..11 the track's effects (FILTER + 64). b[0] is written last and cleared first: the render reads the table while the UI edits it */
typedef struct { uint8_t b[3]; } lock_t;
#define NLOCKPAR (NPAR + 4u)              /* from here to 15: a played effect's, of no track (lane.c) */
#define LOCK_OF(l, t) ((l).b[0] >> 4 == (8u | (t)) && ((l).b[0] & 15u) < NLOCKPAR)

typedef struct {
    uint32_t magic;
    uint16_t version, bpm;
    uint8_t space[4];                    /* delay TIME, FEEDB; reverb SIZE; TONE of both */
    uint8_t mix[4];                      /* FILTER (signed, 0 off), DRIVE, COMP, - */
    uint8_t empty;                       /* 1: a free place. Its sounds are the ones it was last given */
    uint8_t swing;                       /* 0..25: every second step comes at 50..75 % of the pair */
    uint8_t side[2];                     /* sidechain: SOURCE (0 off, 1..8 the track that pushes), RELEASE + 1 */
    uint8_t duck[NTRACKS];               /* and how far each track gives way, 0..127: all of the cut */
    uint8_t press[3];                    /* the sidechain's THRESHOLD (dB under 0) + 1, RATIO + 1, ATTACK + 1. 0: never set */
    uint8_t lane;                        /* the played effects it keeps (lane.c): bars, 0 none */
    uint8_t rsv[32];
    track_t tr[NTRACKS];
    step_t st[NTRACKS][MAXSTEPS];
    lock_t lock[NLOCKS];
} clip_t;
_Static_assert(sizeof(clip_t) == 3776u && sizeof(clip_t) <= PLAT_STORE_MAX, "a clip must fit one store object");

/* the song: clips one after another, each a number of bars. Saved as its own object */
#define NPARTS 64u
#define MAXTIMES 32u
#define SONG_MAGIC 0x474E534Fu
typedef struct { uint8_t which, times; } part_t;
typedef struct {
    uint32_t magic;
    uint16_t version;
    uint8_t n, rsv;
    part_t part[NPARTS];
} song_t;
_Static_assert(sizeof(song_t) == 136u, "the song as it is saved");
