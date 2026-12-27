/* The computer's side channel, read only: the clip in RAM and the two flash copies of the saved one, page by page
 * (tools: app/tests/clip_dump.py). F0 7D 4F 43 01 SRC PAGE F7 is answered with the same bytes and the page's 256
 * bytes as 512 nibbles, high first. SRC 0..2: the sectors from 0xFC000; 3: the clip as it plays.
 * F0 7D 4F 43 02 CLIP KIND PAGE F7: any clip. KIND 0 as it is in RAM, 1 and 2 its two saved copies.
 * F0 7D 4F 43 03 KIND PAGE F7: the song, likewise. (Both saved copies: from before there were projects.)
 * F0 7D 4F 43 04 SECTOR PAGE F7: the sectors of the projects, in the order of PJ_AT (project.c).
 * F0 7D 4F 43 05 PAGE F7: page 0: which project is open (0: one never saved), is there anything to save, how many sectors. */
static void link_page(const uint8_t *p, uint32_t n, const uint8_t *src, uint32_t len)    /* p: the n bytes asked */
{
    static uint8_t f[16 + 512];
    uint32_t i, k = 0, at = p[n - 1u] * 256u;
    f[k++] = 0xF0;
    for (i = 0; i < n; i++)
        f[k++] = p[i];
    for (i = at; i < at + 256u; i++) {
        uint8_t b = i < len ? src[i] : 0xFFu;
        f[k++] = b >> 4;
        f[k++] = b & 15u;
    }
    f[k++] = 0xF7;
    (void)plat_sysex_send(f, k);
}
int app_sysex(const uint8_t *p, uint32_t n)
{
    static uint8_t now[4];
    const uint8_t *src;
    if (n < 5u || p[0] != 0x7Du || p[1] != 0x4Fu || p[2] != 0x43u || p[n - 1u] > 15u)
        return 0;
    if (n == 6u && p[3] == 1u && p[4] <= 3u)
        src = p[4] == 3u ? (const uint8_t *)&clip : plat_data(0xFC000u + p[4] * 4096u);
    else if (n == 7u && p[3] == 2u && p[4] < NCLIPS && p[5] <= 2u)
        src = p[5] ? plat_data(((uint32_t)OLD_AT[p[4]] + p[5] - 1u) << 12) : (const uint8_t *)&clips[p[4]];
    else if (n == 6u && p[3] == 3u && p[4] <= 2u)
        src = p[4] ? plat_data(((uint32_t)OLD_AT[NCLIPS] + p[4] - 1u) << 12) : (const uint8_t *)&song;
    else if (n == 6u && p[3] == 4u && p[4] < PJ_N)
        src = plat_data(PJ_OFF(p[4]));
    else if (n == 5u && p[3] == 5u)
        now[0] = pj.id, now[1] = (uint8_t)pj_unsaved(), now[2] = PJ_N, src = now;
    else
        return 0;
    if (src)
        link_page(p, n, src, p[3] == 4u ? 4096u : p[3] == 5u ? sizeof now : p[3] == 3u ? (p[4] ? 4096u : sizeof song) :
                  (n == 6u ? p[4] == 3u : !p[5]) ? sizeof(clip_t) : 4096u);
    return 1;
}
