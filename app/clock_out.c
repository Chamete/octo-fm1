/* SYNC OUT: tempo, PLAY and STOP to the computer by USB: 24 ticks a quarter note, stopped too, Start with the first step and Stop.
 * The render knows a block ahead which frame each one falls on; the 10 kHz tick sends it when that frame is heard. Swing
 * does not bend them. Part of seq.c */
#define OUT_Q 32u
#define OUT_TENTH 256u                   /* the times here: 256ths of a tenth of a millisecond */
#define OUT_FRAME (10000.0f * (float)OUT_TENTH / SRATE)
#define OUT_BLOCK ((uint32_t)((float)APP_BLOCK * OUT_FRAME + 0.5f))
static struct { uint32_t t; uint8_t st; } out_q[OUT_Q];
static volatile uint32_t out_r, out_w, out_now;
static struct {
    uint32_t base;                       /* when this block began */
    int32_t k;                           /* the next tick since PLAY */
    float wait;                          /* stopped: frames to the next one */
    uint8_t playing, on;
} out;
#ifdef PLAT_HOST
uint32_t out_sent, out_last, out_min = 9999, out_max;
#endif
void app_tick_fast(void)
{
    static uint32_t held;
    out_now++;
    /* never in the middle of a SysEx on its way out (a backup, an update's answers): the Mac then throws all of it away. The ticks
     * wait those milliseconds; 50 at most, if the computer has stopped reading */
    if (plat_sysex_queued() && held < 500u) {
        held++;
        return;
    }
    held = 0;
    while (out_r != out_w && (int32_t)(out_now * OUT_TENTH - out_q[out_r % OUT_Q].t) >= 0) {
        uint32_t st = out_q[out_r % OUT_Q].st;
#ifdef PLAT_HOST
        if (st == 0xFAu)
            out_sent = 0, out_min = 9999, out_max = 0;
        if (st == 0xF8u) {
            if (out_sent++) {
                out_min = out_now - out_last < out_min ? out_now - out_last : out_min;
                out_max = out_now - out_last > out_max ? out_now - out_last : out_max;
            }
            out_last = out_now;
        }
#endif
        (void)plat_midi_rt(0x0Fu | st << 8);
        out_r++;
    }
}
static void out_put(uint32_t st, float frame, uint32_t before)
{
    if (out_w - out_r >= OUT_Q)
        return;
    out_q[out_w % OUT_Q].t = out.base + OUT_BLOCK + (uint32_t)(frame * OUT_FRAME) - before;
    out_q[out_w % OUT_Q].st = (uint8_t)st;
    __asm__ volatile("" ::: "memory");
    out_w++;
}
static void out_block(uint32_t n)        /* once the sequencer is through its block */
{
    float gap = step_frames() / 6.0f, f;
    int32_t off;
    out.base += OUT_BLOCK;               /* the blocks come evenly, however late the render began */
    off = (int32_t)(out_now * OUT_TENTH - out.base);
    if (!out.on || off > 40 * (int32_t)OUT_TENTH || off < -40 * (int32_t)OUT_TENTH)
        out.base += (uint32_t)off;
    else
        out.base += (uint32_t)(off / 32);
    if (set_v[SET_SYNC] != 2u) {
        if (out.playing)
            out_put(0xFCu, 0.0f, 0);
        out.playing = out.on = 0;
        return;
    }
    out.on = 1;
    if (seq_on) {
        if (!out.playing) {
            out_put(0xFAu, 0.0f, 10u * OUT_TENTH);       /* a millisecond before its first tick */
            out.k = 0;
        }
        out.playing = 1;
        for (;; out.k++) {               /* the sequencer's next step begins at n + seq_next; swing holds back the odd ones */
            f = (float)n + seq_next + ((float)(out.k - 6 * sync.step) - (sync.step & 1 ? 0.12f * (float)clip.swing : 0.0f)) * gap;
            if (f >= (float)n - 0.01f)
                break;
            out_put(0xF8u, f < 0.0f ? 0.0f : f, 0);
        }
        return;
    }
    if (out.playing) {
        out_put(0xFCu, 0.0f, 0);
        out.wait = gap;
    }
    out.playing = 0;
    for (; out.wait < (float)n; out.wait += gap)
        out_put(0xF8u, out.wait, 0);
    out.wait -= (float)n;
}
