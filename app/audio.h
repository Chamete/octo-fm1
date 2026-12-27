/* What the panel (ui.c, link.c: in the platform's build) sees of the sound (audio.c: a unit of its own, built for speed). */
#pragma once
#include "app.h"
#include "fastmath.h"
#include "model.h"

typedef struct {
    const char *name;                    /* at most 52 px wide in FONT_OS (tests/labels.py) */
    const char *const *list;             /* its values' names, or 0: 0..127 */
    uint8_t n;
} param_t;
typedef struct {
    const char *name;
    uint8_t p[NPAR];
} preset_t;
typedef struct {
    const char *name;
    param_t k[NPAR];
    uint8_t decay;                       /* which of them is DECAY: a step can have its own */
    const preset_t *preset;
    uint8_t npreset;
} engine_t;

extern const engine_t ENGINE[NENG];
enum { SIDE_THR, SIDE_RATIO, SIDE_ATK, SIDE_REL, NSIDE };
#define NSRATIO 9u
extern const uint8_t SIDE_MAX[NSIDE];
extern const char *const SRATIO_NAME[NSRATIO];
uint32_t side_get(uint32_t i);           /* 0..SIDE_MAX. THR: dB under a full hit; ATK and REL: side_ms */
void side_set(uint32_t i, uint32_t v);
float side_ms(uint32_t i, uint32_t v);   /* ATTACK 1..100, RELEASE 50..1000 */
extern volatile float side_in, side_cut; /* now, in dB: SOURCE's level (0 a full hit), and what AMT 127 takes away */
extern const param_t FX_PAR[3][4];
extern clip_t clips[NCLIPS], *clip_p;
#define clip (*clip_p)                   /* the one playing: only the render changes which */
extern volatile uint8_t clip_at;         /* its number, from 0 */
extern volatile int8_t clip_next;        /* asked for: it comes at the next bar, or at once when stopped. -1 none */
extern song_t song;
extern volatile uint8_t song_on;         /* the song plays: the panel sets it before want_play; it ends by itself */
extern volatile uint8_t song_part, song_time;    /* where it is; song_part before want_play: where it starts */
extern volatile uint8_t song_skip;       /* at the next bar song_part begins, whatever was playing */
uint32_t clip_bars(const clip_t *c);     /* its longest track, in bars: one time of it in the song */
int track_len(uint32_t t, uint32_t len);  /* -1: no room for all the locks of the steps it copied */
void clip_blank(clip_t *c, const clip_t *from);
extern uint16_t clip_old;
uint32_t project_boot(void);             /* project.c: fills the clips and the song at power-on. A bit a clip read */
float tempo_now(void);                   /* what plays: MIDI's while it is followed (sync.c), or the project's */
int sync_state(void);                    /* 0 SYNC OFF, 1 waiting for a clock, 2 following */
extern volatile uint8_t song_from, song_want;
void tempo_set(uint32_t bpm);            /* the project's: every clip's, kept in each */
void clips_open(uint32_t got);           /* the ones read are checked, the others made new; clip 1 it is. In silence */
extern volatile uint8_t hush;            /* 1: the sound fades and stops; 3: it has, and nothing reads the clips. 0: on */
extern uint8_t clips_read;               /* the clips have just come from the flash: the panel takes note, and clears it */
extern uint8_t seq_on;
extern volatile uint8_t want_play, recording;
/* the FM-1's own settings (settings.c), by page of four; saved by number: add at the end of a page's gap */
enum { SET_COLOR, SET_POPUP, SET_LIGHTS, SET_LOOK, SET_CLICK, SET_CLVOL, SET_TOUCH, SET_HOLD, SET_MIN, SET_MCH, SET_SYNC, NSET };
extern volatile uint8_t set_v[NSET];
extern volatile uint8_t midi_track;      /* the track chosen on the panel */
extern const uint8_t CHANCE[NCHANCE];    /* in a hundred, from always down */
extern volatile int32_t seq_step;        /* the step sounding, -1 stopped */
void live_note(uint32_t track, uint32_t note, uint32_t vel);
#define Q_HIT 0x40u                      /* with live_note's track: a hit on the track itself, past its arpeggiator */
void step_preview(uint32_t track, uint32_t step);
int lock_get(uint32_t t, uint32_t s, uint32_t p);                /* -1: none */
int lock_set(uint32_t t, uint32_t s, uint32_t p, int32_t v);     /* v -1: taken away. 0 = done, -1 = no room */
void lock_clear(uint32_t t, uint32_t s);
void lock_engine(uint32_t t, uint32_t was, uint32_t now);
void preset_load(track_t *t);
float filter_hz(float f);
/* what LFO and ENV move: 0..7 the engine's parameters, and these */
enum { M_FILTER = 8, M_DELAY = 10, M_VERB, M_PITCH, M_VOL, M_PAN, NMOD };
#define NRATE 11u
#define NSHAPE 5u
extern const param_t MOD_PAR[2][3];      /* LFO, ENV: their first two knobs, and DEPTH */
uint32_t mod_dest(const track_t *k, uint32_t saved);     /* DEST as saved: which it is with this engine */
float lfo_at(uint32_t shape, float phase, uint32_t turn);        /* -1..1 */
#define NARATE 6u
#define NAMODE 5u
extern const param_t ARP_PAR[4];
uint32_t arp_pick(uint32_t mode, uint32_t i, uint32_t n);        /* the i-th note played: which of n, from the lowest */
/* for the pictures: they only look */
#define NSCOPE 224u
extern volatile int16_t scope[NSCOPE];   /* the chosen track's wave before its volume, 1 = 8192, from where it crosses zero upwards */
extern volatile uint8_t scope_full;      /* it is whole: the panel takes it and clears this, and another begins */
float lfo_where(uint32_t t);             /* turns since the clock's start */
float env_where(uint32_t t, int *rising);        /* 0..1 */
int32_t arp_where(uint32_t t, uint32_t *held);   /* the last one played, from 0; -1 nothing held */
extern volatile float loud[NTRACKS];      /* how strong each track sounds now, its volume and mute in it: 1 is full scale */
/* the effects played with FX held (punch.c), in the order of the black keys. A clip keeps the ones
 * played with PLAY and REC on (lane.c) */
enum { PU_REPEAT, PU_REVERSE, PU_SCRATCH, PU_STOP, PU_PITCH, PU_LOW, PU_HIGH, PU_CRUSH, PU_ECHO, PU_VERB, PU_GATE, NPUNCH };
#define NAMOUNT 16u
extern volatile uint32_t punch_on;       /* a bit each */
extern volatile uint32_t punch_now;      /* the ones that sound: these, and the ones the clip keeps */
uint32_t lane_bar(void);
#define LANE_ANY 255u
uint32_t lane_mask(uint32_t fx, uint32_t bar, uint32_t tgt);
uint32_t lane_has(uint32_t tgt);
void lane_clear(uint32_t fx, uint32_t tgt);
extern volatile uint8_t punch_tgt;       /* what they are played over: 0 all, 1..8 a track */
int lane_take(uint32_t *changed);
extern volatile uint8_t punch_amt[NPUNCH];       /* 0..15, as the white keys lie */
extern volatile uint8_t punch_arm;       /* FX is held: the last quarter of a second is kept, for REVERSE and SCRATCH */
extern const float PUNCH_LEN[NAMOUNT];   /* REPEAT's length, in steps */
extern const int8_t PUNCH_SEMI[NAMOUNT];
extern volatile uint8_t sung[NTRACKS];      /* the last note begun on each track; the panel clears it once all is quiet */
extern volatile uint8_t hits[NTRACKS];     /* notes begun on each track, round and round: for the screen */
#ifdef PLAT_HOST
extern uint32_t out_sent, out_min, out_max;
extern int heard[NTRACKS], fired[NTRACKS];
int voices_on(void);
#endif
