/* Projects: the sixteen clips and the song under a name. SAVE tapped keeps the one that is open; held, LOAD, SAVE and NEW.
 *
 * In the flash: 34 sectors of 4 KiB that no earlier firmware of this FM-1 had used (0x97, 0x9F, 0xAB..0xC7, 0xD7..0xD9
 * and 0xDF hold its samples and projects: left alone), 32 of which held OCTO's clips and song before there were projects.
 * A project is packed (most of it is empty or repeated) into as few sectors as it takes. A save writes other sectors
 * than the ones it replaces: what it packed is read back and compared with the clips, and only then come the headers,
 * the last part's last. So a save cut short leaves the one before. Nothing is written at boot. */
#define PJ_MAGIC 0x4A52504Fu             /* "OPRJ" */
#define PJ_FORM 1u
#define PJ_ROOM 3584u                    /* a sector's part: pages 1..14. The last page is left blank */
#define PJ_NAME 8u
#define PJ_MAX 34u                       /* projects: never more than sectors */
static const uint8_t PJ_AT[] = {0xD6, 0xDE, 0xD5, 0xD4, 0xD3, 0xD2, 0xD1, 0xD0, 0xCF, 0xCE, 0xCD, 0xCC, 0xCB, 0xCA, 0xC9, 0xC8, 0xA9,
                                0xA8, 0xA7, 0xA6, 0xA5, 0xA4, 0xA3, 0xA2, 0xA1, 0xA0, 0x9D, 0x9C, 0x9B, 0x9A, 0x99, 0x98, 0xDB, 0xDA};
#define PJ_N ((uint32_t)sizeof PJ_AT)
#define PJ_OFF(i) ((uint32_t)PJ_AT[i] << 12)
_Static_assert(sizeof PJ_AT == 34u, "the sectors of the projects");
typedef struct {
    uint32_t magic, seq;                 /* seq: one more every save, of any of them */
    uint8_t id, part, parts, form;
    uint16_t len, rsv0;                  /* of this part, packed */
    char name[12];
    uint32_t crc, rsv[7], hcrc;
} pj_head_t;
_Static_assert(sizeof(pj_head_t) == 64u, "a project's header");

enum { PS_KEEP, PS_BLANK, PS_OLD, PS_PART, PS_CLIP };      /* a sector: something else's; free; ours, not in use; a part; clips from before */
static struct { uint8_t kind, id, part, parts; uint32_t seq; } ps[PJ_MAX];
typedef struct { uint8_t id, parts; uint32_t seq; char name[PJ_NAME + 1u]; } project_t;
static project_t pj_list[PJ_MAX];
static uint32_t pj_n, pj_seq;

static int pj_strcmp(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return (int)(uint8_t)*a - (int)(uint8_t)*b;
}
static uint32_t pj_strlen(const char *s)
{
    uint32_t n = 0;
    while (s[n])
        n++;
    return n;
}
static uint32_t crc_add(uint32_t c, const uint8_t *b, uint32_t n)      /* zlib's, from 0xFFFFFFFF, not inverted */
{
    static const uint32_t T[16] = {
        0x00000000u, 0x1DB71064u, 0x3B6E20C8u, 0x26D930ACu, 0x76DC4190u, 0x6B6B51F4u, 0x4DB26158u, 0x5005713Cu,
        0xEDB88320u, 0xF00F9344u, 0xD6D6A3E8u, 0xCB61B38Cu, 0x9B64C2B0u, 0x86D3D2D4u, 0xA00AE278u, 0xBDBDF21Cu};
    while (n--) {
        c ^= *b++;
        c = (c >> 4) ^ T[c & 15u];
        c = (c >> 4) ^ T[c & 15u];
    }
    return c;
}
static uint32_t crc32_of(const void *p, uint32_t n) { return ~crc_add(0xFFFFFFFFu, p, n); }
static int all_ff(const uint8_t *p, uint32_t n)
{
    while (n && *p == 0xFFu)
        p++, n--;
    return !n;
}

/* ------------------------------------------------------- the sectors --- */
static int pj_whole(uint32_t id, uint32_t seq, uint32_t parts)          /* all its parts are there */
{
    uint32_t i, p, n = 0;
    for (p = 0; p < parts; p++)
        for (i = 0; i < PJ_N; i++)
            if (ps[i].kind == PS_PART && ps[i].id == id && ps[i].seq == seq && ps[i].part == p && ps[i].parts == parts) {
                n++;
                break;
            }
    return parts && n == parts;
}
static void pj_scan(void)                /* what each sector holds, and the projects by name */
{
    uint32_t i, k;
    pj_head_t h;
    pj_n = pj_seq = 0;
    for (i = 0; i < PJ_N; i++) {
        const uint8_t *p = plat_data(PJ_OFF(i));
        ps[i].kind = PS_KEEP;
        if (!p)
            continue;
        memcpy(&h, p, sizeof h);
        if (all_ff(p, 256u)) {           /* no header: free, or a save cut short */
            ps[i].kind = all_ff(p, 4096u) ? PS_BLANK : PS_OLD;
        } else if (h.magic == 0x30583058u) {     /* every firmware on fm1-base keeps its own like this: ours by what is inside */
            uint32_t in;
            memcpy(&in, p + 256, 4);
            if (in == CLIP_MAGIC || in == SONG_MAGIC)
                ps[i].kind = PS_CLIP;
        } else if (h.magic == PJ_MAGIC) {
            ps[i].kind = PS_OLD;
            if (h.hcrc != crc32_of(&h, sizeof h - 4u) || h.form != PJ_FORM || !h.id || h.len > PJ_ROOM || h.crc != crc32_of(p + 256, h.len))
                continue;
            ps[i].kind = PS_PART;
            ps[i].id = h.id, ps[i].part = h.part, ps[i].parts = h.parts, ps[i].seq = h.seq;
            pj_seq = h.seq > pj_seq ? h.seq : pj_seq;
        }
    }
    for (i = 0; i < PJ_N; i++) {         /* the newest whole save of each */
        if (ps[i].kind != PS_PART || ps[i].part || !pj_whole(ps[i].id, ps[i].seq, ps[i].parts))
            continue;
        for (k = 0; k < pj_n && pj_list[k].id != ps[i].id; k++)
            ;
        if (k < pj_n && pj_list[k].seq >= ps[i].seq)
            continue;
        memcpy(&h, plat_data(PJ_OFF(i)), sizeof h);
        pj_list[k].id = h.id;
        pj_list[k].parts = h.parts;
        pj_list[k].seq = h.seq;
        memcpy(pj_list[k].name, h.name, PJ_NAME);
        pj_list[k].name[PJ_NAME] = 0;
        pj_n += k == pj_n;
    }
    for (i = 0; i < PJ_N; i++) {         /* the parts of older ones, or of none */
        if (ps[i].kind != PS_PART)
            continue;
        for (k = 0; k < pj_n && (pj_list[k].id != ps[i].id || pj_list[k].seq != ps[i].seq); k++)
            ;
        if (k == pj_n)
            ps[i].kind = PS_OLD;
    }
    for (i = 1; i < pj_n; i++)           /* by name */
        for (k = i; k && pj_strcmp(pj_list[k].name, pj_list[k - 1u].name) < 0; k--) {
            project_t t = pj_list[k];
            pj_list[k] = pj_list[k - 1u];
            pj_list[k - 1u] = t;
        }
}
static int32_t pj_find(uint32_t id)      /* in the list; -1: not there */
{
    uint32_t i;
    for (i = 0; i < pj_n; i++)
        if (pj_list[i].id == id)
            return (int32_t)i;
    return -1;
}
/* a sector a save may write: a blank one, then our own older ones, and last the clips from before there were projects,
 * once there has been a project (sets.proj) */
static uint32_t pj_free(uint32_t i)
{
    uint32_t k = ps[i].kind;
    return k == PS_BLANK ? 1u : k == PS_OLD ? 2u : k == PS_CLIP && (pj_n || sets.proj != 255u) ? 3u : 0u;
}
static uint32_t pj_room(void)            /* with the clips from before: free once this save is done */
{
    uint32_t i, n = 0;
    for (i = 0; i < PJ_N; i++)
        n += pj_free(i) != 0 || ps[i].kind == PS_CLIP;
    return n;
}

/* ------------------------------------------------------------ packing --- */
/* A byte under 128: that many and one more follow as they are. 128 and up: the low seven bits and 4 (127: and the bytes
 * after it, as long as they are 255) copied from as far back as the two bytes after say. The clips, then the song */
static struct { uint8_t page[256]; uint8_t sec[PJ_MAX], n; uint16_t len[PJ_MAX]; uint32_t crc[PJ_MAX]; int8_t err; } pw;      /* err: 1 no room, 2 the flash */
static uint16_t pj_hash[2048];
static void pw_flush(void)               /* the page begun */
{
    uint32_t len = pw.n ? pw.len[pw.n - 1u] : 0u, used = len & 255u;
    if (!len || pw.err)
        return;
    used = used ? used : 256u;
    memset(pw.page + used, 0xFF, 256u - used);
    if (plat_data_write(PJ_OFF(pw.sec[pw.n - 1u]) + 256u + len - used, pw.page, 256u) != 0)
        pw.err = 2;
    pw.crc[pw.n - 1u] = crc_add(pw.crc[pw.n - 1u], pw.page, used);
}
static void pw_put(uint8_t b)
{
    if (pw.err)
        return;
    if (!pw.n || pw.len[pw.n - 1u] == PJ_ROOM) {
        uint32_t i, best = 0, at = 0;
        pw_flush();
        for (i = 0; i < PJ_N; i++) {
            uint32_t f = pj_free(i), k;
            for (k = 0; k < pw.n; k++)
                f = pw.sec[k] == i ? 0u : f;
            if (f && (!best || f < best))
                best = f, at = i;
        }
        if (pw.err)
            return;
        if (!best) {
            pw.err = 1;
            return;
        }
        if (best > 1u && plat_data_erase(PJ_OFF(at)) != 0) {
            pw.err = 2;
            return;
        }
        ps[at].kind = PS_OLD;            /* (should this save fail: to be erased) */
        pw.sec[pw.n] = (uint8_t)at;
        pw.len[pw.n] = 0;
        pw.crc[pw.n++] = 0xFFFFFFFFu;
    } else if (!(pw.len[pw.n - 1u] & 255u)) {
        pw_flush();
    }
    pw.page[pw.len[pw.n - 1u]++ & 255u] = b;
}
static void pj_pack(const uint8_t *s, uint32_t n)
{
    uint32_t i = 0, from = 0, k;
    memset(pj_hash, 0, sizeof pj_hash);
    while (i < n && !pw.err) {
        uint32_t m = 0, at = 0;
        if (i + 4u <= n) {
            uint32_t v = s[i] | (uint32_t)s[i + 1u] << 8 | (uint32_t)s[i + 2u] << 16 | (uint32_t)s[i + 3u] << 24;
            uint16_t *q = &pj_hash[v * 2654435761u >> 21];
            at = *q;                     /* + 1 */
            *q = (uint16_t)(i + 1u);
            while (at && i + m < n && s[at - 1u + m] == s[i + m])
                m++;
        }
        if (m < 4u) {
            i++;
            if (i < n && i - from < 128u)
                continue;
            m = 0;
        }
        if (i > from) {
            pw_put((uint8_t)(i - from - 1u));
            for (; from < i; from++)
                pw_put(s[from]);
        }
        if (m) {
            k = m - 4u;
            pw_put((uint8_t)(128u | (k < 127u ? k : 127u)));
            if (k >= 127u) {
                for (k -= 127u; k >= 255u; k -= 255u)
                    pw_put(255);
                pw_put((uint8_t)k);
            }
            k = i - (at - 1u);
            pw_put((uint8_t)k);
            pw_put((uint8_t)(k >> 8));
            i += m;
            from = i;
        }
    }
}
static struct { const uint8_t *p; uint32_t left, k, n; const uint8_t *sec; const uint16_t *len; int bad; } pr;
static uint32_t pr_get(void)
{
    while (!pr.left) {
        if (pr.k >= pr.n) {
            pr.bad = 1;
            return 0;
        }
        pr.p = plat_data(PJ_OFF(pr.sec[pr.k])) + 256;
        pr.left = pr.len[pr.k++];
    }
    pr.left--;
    return *pr.p++;
}
/* n bytes into d. compare: d stays, and each has to be the same as there already: if so, what is packed is d */
static void pj_unpack(uint8_t *d, uint32_t n, int compare)
{
    uint32_t i = 0;
    while (i < n && !pr.bad) {
        uint32_t c = pr_get(), m, x, at = 0;
        if (c < 128u) {
            m = c + 1u;
        } else {
            m = (c & 127u) + 4u;
            if (m == 131u)
                do
                    m += x = pr_get();
                while (x == 255u && !pr.bad);
            at = pr_get();
            at |= pr_get() << 8;
            if (!at || at > i)
                pr.bad = 1;
        }
        if (m > n - i)
            pr.bad = 1;
        for (; m && !pr.bad; m--, i++) {
            x = at ? d[i - at] : pr_get();
            if (!compare)
                d[i] = (uint8_t)x;
            else if (d[i] != x)
                pr.bad = 1;
        }
    }
}
static int pj_unpack_all(const uint8_t *sec, const uint16_t *len, uint32_t n, int compare)       /* 0 = done */
{
    pr.sec = sec, pr.len = len, pr.n = n;
    pr.k = pr.left = 0;
    pr.bad = 0;
    pj_unpack((uint8_t *)clips, sizeof clips, compare);
    pj_unpack((uint8_t *)&song, sizeof song, compare);
    return pr.bad;
}

/* the clips and the song as they are now, into project id: 0 done, 1 no room, 2 the flash. pj_scan first */
static int pj_write(uint32_t id, const char *name)
{
    int32_t was = pj_find(id);
    uint32_t i, most = 0, tries;
    pj_head_t h;
    for (tries = 0; tries < 4u; tries++) {       /* a note recorded meanwhile: once more */
        pw.n = 0;
        pw.err = 0;
        pj_pack((const uint8_t *)clips, sizeof clips);
        pj_pack((const uint8_t *)&song, sizeof song);
        pw_flush();
        if (pw.err)
            return pw.err;
        if (pj_unpack_all(pw.sec, pw.len, pw.n, 1) == 0)
            break;
    }
    if (tries == 4u)
        return 2;
    for (i = 0; i < pj_n; i++)           /* a new one has to leave room to save the longest again */
        most = pj_list[i].parts > most ? pj_list[i].parts : most;
    most = pw.n > most ? pw.n : most;
    if (was < 0 && pj_room() < pw.n + most)
        return 1;
    memset(&h, 0xFF, sizeof h);
    h.magic = PJ_MAGIC;
    h.seq = pj_seq + 1u;
    h.id = (uint8_t)id;
    h.parts = pw.n;
    h.form = PJ_FORM;
    memset(h.name, 0, sizeof h.name);
    for (i = 0; i < PJ_NAME && name[i]; i++)
        h.name[i] = name[i];
    for (i = 0; i < pw.n; i++) {
        h.part = (uint8_t)i;
        h.len = pw.len[i];
        h.crc = ~pw.crc[i];
        h.hcrc = crc32_of(&h, sizeof h - 4u);
        memset(pw.page, 0xFF, sizeof pw.page);
        memcpy(pw.page, &h, sizeof h);
        if (plat_data_write(PJ_OFF(pw.sec[i]), pw.page, 256u) != 0)
            return 2;
    }
    pj_scan();
    was = pj_find(id);
    return was >= 0 && pj_list[was].seq == h.seq ? 0 : 2;
}
static int pj_read(uint32_t id)          /* into the clips and the song: 0 done; -1 none, and nothing has changed */
{
    static uint8_t sec[PJ_MAX];
    static uint16_t len[PJ_MAX];
    int32_t at = pj_find(id);
    uint32_t i;
    pj_head_t h;
    if (at < 0)
        return -1;
    for (i = 0; i < PJ_N; i++)
        if (ps[i].kind == PS_PART && ps[i].id == id) {
            memcpy(&h, plat_data(PJ_OFF(i)), sizeof h);
            sec[h.part] = (uint8_t)i;
            len[h.part] = h.len;
        }
    return pj_unpack_all(sec, len, pj_list[at].parts, 0) ? 1 : 0;
}
static int pj_erase(uint32_t id)         /* its older saves first: cut short, none of them comes back */
{
    uint32_t i, now;
    pj_head_t h;
    for (now = 0; now < 2u; now++)
        for (i = 0; i < PJ_N; i++) {
            if (ps[i].kind != (now ? PS_PART : PS_OLD))
                continue;
            memcpy(&h, plat_data(PJ_OFF(i)), sizeof h);
            if (h.magic == PJ_MAGIC && h.id == id && plat_data_erase(PJ_OFF(i)) != 0)
                return -1;
        }
    return 0;
}

/* ------------------------------------------- the clips from before --- */
/* one store object each (device/storage.c), in two sectors: read here, never written again */
static const uint8_t OLD_AT[NCLIPS + 1u] = {0xFC, 0xC8, 0xCA, 0xCC, 0xCE, 0xD0, 0xD2, 0xD4, 0xA0, 0xA2, 0xA4, 0xA6, 0xA8, 0x98, 0x9A, 0x9C, 0xDA};
static int old_read(uint32_t k, void *dst, uint32_t n)   /* clip k, or 16: the song. 1: there. dst 0: only looked at */
{
    uint32_t c, best = 0, got = 0, h[8];
    for (c = 0; c < 2u; c++) {
        const uint8_t *p = plat_data(((uint32_t)OLD_AT[k] + c) << 12);
        if (!p)
            continue;
        memcpy(h, p, sizeof h);
        if (h[0] != 0x30583058u || (h[1] & 0xFFFFu) != (k ? k + 1u : 0u) || h[3] != n || h[7] != crc32_of(h, 28) || h[4] != crc32_of(p + 256, n) ||
            (got && h[2] <= best))
            continue;
        best = h[2];
        got = 1;
        if (dst)
            memcpy(dst, p + 256, n);
    }
    return (int)got;
}

static uint32_t old_open(void)           /* into the clips and the song: a bit a clip read */
{
    uint32_t i, got = 0;
    memset(&song, 0, sizeof song);
    for (i = 0; i < NCLIPS; i++)
        got |= (uint32_t)old_read(i, &clips[i], sizeof clips[i]) << i;
    (void)old_read(NCLIPS, &song, sizeof song);
    return got;
}
#define OLD_ID 255u                      /* in LOAD they come last, as OLD SET, until their sectors are needed or it is deleted */
#define OLD_NAME "OLD SET"
static uint8_t pj_old;                   /* they are there (clip 1 alone does not count: its sectors cannot be erased) */
static void old_look(void)
{
    uint32_t i;
    pj_old = 0;
    for (i = 1; sets.proj != 255u && !pj_old && i < NCLIPS; i++)
        pj_old = (uint8_t)old_read(i, 0, sizeof(clip_t));
}
static int old_erase(void)
{
    uint32_t i;
    for (i = 0; i < PJ_N; i++)
        if (ps[i].kind == PS_CLIP && plat_data_erase(PJ_OFF(i)) != 0)
            return -1;
    return 0;
}

/* ---------------------------------------------------------- the panel --- */
#define SAVE_MS 500u
enum { PV_MENU, PV_LIST, PV_NAME, PV_ASK, PV_DEL, PV_ROOM };     /* DEL: sure to delete it? ROOM: another firmware's data */
enum { PD_NONE, PD_LOAD, PD_NEW };
static struct {
    uint8_t id;                          /* the project open, 0: one never saved */
    uint8_t view, sel, from;             /* from: the screen SAVE was held on */
    uint8_t btn;                         /* SAVE down: 1 a tap so far */
    uint8_t then, load, busy;            /* what comes after its changes are saved or let go; what is being done */
    uint8_t want;                        /* the project whose save waits for ROOM's answer, its name in text */
    uint8_t clear, gone;                 /* how far K4 is turned; the place in the list to be deleted */
    uint32_t t;
    char name[PJ_NAME + 1u], text[PJ_NAME + 1u];
} pj;
static int pj_unsaved(void)              /* there is something to lose */
{
    uint32_t i;
    if (ui.unsaved || ui.fx_live || ui.song_unsaved)
        return 1;
    for (i = 0; !pj.id && i < NCLIPS; i++)
        if (!clips[i].empty)
            return 1;
    return !pj.id && song.n;
}
static void pj_opened(int32_t at)        /* the list's, or -1 */
{
    pj.id = at < 0 ? 0u : pj_list[at].id;
    memcpy(pj.name, at < 0 ? "" : pj_list[at].name, at < 0 ? 1u : sizeof pj.name);
    if (at >= 0 && sets.proj != pj.id) { /* the one that comes back at power-on */
        sets.proj = pj.id;
        (void)settings_save();
    }
}
uint32_t project_boot(void)              /* app_init: a bit a clip read. The project open last, or the clips from before */
{
    uint32_t i;
    int32_t at;
    settings_load();
    pj_scan();
    at = pj_find(sets.proj);
    for (i = 0; at < 0 && i < pj_n; i++) /* it is not there: the newest */
        if (pj_list[i].seq == pj_seq)
            at = (int32_t)i;
    at = at < 0 && pj_n ? 0 : at;
    pj.id = 0;
    pj.name[0] = 0;
    if (at >= 0 && pj_read(pj_list[at].id) == 0) {
        pj.id = pj_list[at].id;
        memcpy(pj.name, pj_list[at].name, sizeof pj.name);
        return 0xFFFFu;
    }
    if (sets.proj != 255u)
        return 0;
    return old_open();
}

static void pj_view(uint32_t v)
{
    pj.view = (uint8_t)v;
    pj.sel = pj.clear = 0;
    overlay_off();
}
static void pj_open(void)                /* SAVE held */
{
    pj.from = ui.scr;
    pj.then = PD_NONE;
    screen_set(SCR_PROJ);
    pj_scan();
    old_look();
    pj_view(PV_MENU);
}
static void pj_ask_name(void)
{
    uint32_t n, i;
    char t[12];
    pj_view(PV_NAME);
    memcpy(pj.text, pj.name, sizeof pj.text);
    for (n = 1; !pj.id && n < 100u; n++) {       /* the first that is free */
        pj.text[0] = 0;
        str_cat(pj.text, sizeof pj.text, "PROJ ");
        int_str((int32_t)n, t);
        str_cat(pj.text, sizeof pj.text, t);
        for (i = 0; i < pj_n && pj_strcmp(pj_list[i].name, pj.text); i++)
            ;
        if (i == pj_n)
            break;
    }
}
static void pj_do(uint32_t what)         /* the sound stops first: pj_tick */
{
    want_play = recording = 0;
    pj.busy = (uint8_t)what;
    hush = 1;
}
static uint32_t pj_others(void)          /* sectors with what is not OCTO's */
{
    uint32_t i, n = 0;
    for (i = 0; i < PJ_N; i++)
        n += ps[i].kind == PS_KEEP && plat_data(PJ_OFF(i)) != 0;
    return n;
}
static int pj_save(uint32_t id, const char *name)        /* 0 = done, and said if not */
{
    uint32_t i;
    int rc;
    pj_scan();
    for (i = 1; !id && i < 255u; i++)
        if (pj_find(i) < 0)
            id = i;
    rc = pj_write(id, name);
    if (rc == 1 && pj_others()) {        /* there would be room but for what another firmware left: never without asking */
        pj.want = (uint8_t)id;
        for (i = 0; i < PJ_NAME && name[i]; i++)
            pj.text[i] = name[i];
        pj.text[i] = 0;
        if (ui.scr != SCR_PROJ) {
            pj.from = ui.scr;
            screen_set(SCR_PROJ);
        }
        pj_view(PV_ROOM);
        return rc;
    }
    if (rc) {
        overlay(rc == 1 ? "MEMORY" : "SAVE", rc == 1 ? "FULL" : "FAILED", -1);
        return rc;
    }
    pj_opened(pj_find(id));
    ui.unsaved = 0;
    ui.song_unsaved = 0;
    for (i = 0; i < NCLIPS; i++)
        if (clips[i].empty)
            fx_forget(i);
        else
            fx_keep(i);
    return 0;
}
static void pj_saved(void)               /* and on with what it was for */
{
    if (pj.then) {
        pj_do(pj.then);
        return;
    }
    if (ui.scr == SCR_PROJ)
        screen_set(pj.from);
    overlay(pj.name, "SAVED", -1);
}
static void pj_make_room(int sure)       /* ROOM's answer: only the projects' own sectors, and then the save that waited */
{
    uint32_t i;
    int rc = 0;
    if (!sure) {
        pj.then = PD_NONE;
        screen_set(pj.from);
        overlay("PROJECT", "NOT SAVED", -1);
        return;
    }
    pj_scan();
    for (i = 0; i < PJ_N && !rc; i++)
        if (ps[i].kind == PS_KEEP && plat_data(PJ_OFF(i)))
            rc = plat_data_erase(PJ_OFF(i));
    if (rc)
        overlay("SAVE", "FAILED", -1);
    else if (pj_save(pj.want, pj.text) == 0)
        pj_saved();
}
static void pj_tap(void)                 /* SAVE tapped, away from its pages */
{
    pj.then = PD_NONE;
    if (pj.id) {
        if (pj_save(pj.id, pj.name) == 0)
            pj_saved();
        return;
    }
    pj_open();
    pj_ask_name();
}
static void pj_leave(uint32_t what)      /* to another project: not without asking */
{
    pj.then = (uint8_t)what;
    if (pj_unsaved())
        pj_view(PV_ASK);
    else
        pj_do(what);
}
static uint32_t pj_rows(void)
{
    return pj.view == PV_MENU ? 3u : pj.view == PV_ASK || pj.view == PV_DEL || pj.view == PV_ROOM ? 2u : pj.view == PV_LIST ? pj_n + pj_old : 0u;
}
static void pj_delete(int sure)          /* the one at pj.gone, and back to the list */
{
    char name[PJ_NAME + 1u] = OLD_NAME;
    uint32_t id = OLD_ID, at = pj.gone;
    int rc = 0;
    if (sure) {
        if (at < pj_n) {
            id = pj_list[at].id;
            memcpy(name, pj_list[at].name, sizeof name);
        }
        rc = id == OLD_ID ? old_erase() : pj_erase(id);
        pj_scan();
        old_look();
        if (id == pj.id && pj_find(id) < 0)      /* the open one: it is here still, never saved */
            pj_opened(-1);
    }
    pj_view(pj_n + pj_old ? PV_LIST : PV_MENU);
    if (at && at >= pj_rows())
        at = pj_rows() - 1u;
    pj.sel = pj.view == PV_LIST ? (uint8_t)at : 0u;
    if (sure)
        overlay(name, rc ? "FAILED" : "DELETED", -1);
}
static void pj_ok(void)                  /* SAVE pressed on its pages */
{
    uint32_t i, n;
    if (pj.busy)
        return;
    if (pj.view == PV_MENU) {
        if (pj.sel == 1u) {
            pj_ask_name();
        } else if (pj.sel == 2u) {
            pj_leave(PD_NEW);
        } else if (!pj_n && !pj_old) {
            overlay("PROJECTS", "NONE", -1);
        } else {
            int32_t at = pj_find(pj.id);
            pj_view(PV_LIST);
            pj.sel = at < 0 ? 0u : (uint8_t)at;
        }
    } else if (pj.view == PV_LIST) {
        pj.load = pj.sel < pj_n ? pj_list[pj.sel].id : OLD_ID;
        pj_leave(PD_LOAD);
    } else if (pj.view == PV_DEL) {
        pj_delete(pj.sel != 0);
    } else if (pj.view == PV_ROOM) {
        pj_make_room(pj.sel != 0);
    } else if (pj.view == PV_ASK) {
        if (pj.sel)
            pj_do(pj.then);
        else if (!pj.id)
            pj_ask_name();
        else if (pj_save(pj.id, pj.name) == 0)
            pj_saved();
    } else {
        for (n = pj_strlen(pj.text); n && pj.text[n - 1u] == ' '; n--)
            pj.text[n - 1u] = 0;
        ui.dirty_all = 1;
        if (!n) {
            overlay("NAME", "EMPTY", -1);
            return;
        }
        for (i = 0; i < pj_n; i++)       /* never over another one */
            if (pj_list[i].id != pj.id && !pj_strcmp(pj_list[i].name, pj.text)) {
                overlay(pj.text, "IN USE", -1);
                return;
            }
        if (pj_save(pj.id && !pj_strcmp(pj.name, pj.text) ? pj.id : 0u, pj.text) == 0)
            pj_saved();
    }
}
static void pj_move(int32_t d)
{
    if (pj_rows())
        pj.sel = (uint8_t)clamp(pj.sel + d, 0, (int32_t)pj_rows() - 1);
    pj.clear = 0;
    ui.dirty_all = 1;
}
/* the name: K1 turns its last letter; K2 to the right begins another, a space until K1 turns it, to the left erases */
static const char LETTER[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-";
#define NLETTER ((int32_t)sizeof LETTER - 1)
static int32_t pj_letter(void)           /* the last one's place in LETTER */
{
    uint32_t n = pj_strlen(pj.text);
    int32_t i;
    for (i = NLETTER - 1; n && i > 0 && LETTER[i] != pj.text[n - 1u]; i--)
        ;
    return n ? i : 0;
}
static void pj_name_knob(uint32_t e, int32_t d)
{
    uint32_t n = pj_strlen(pj.text);
    if (e == EN_K1) {
        n += !n;                         /* nothing there: the first one */
        pj.text[n - 1u] = LETTER[(pj_letter() + clamp(d, -3, 3) + NLETTER) % NLETTER];
        pj.text[n] = 0;
        if (n == 1u && pj.text[0] == ' ')        /* a name does not begin with a space */
            pj.text[0] = d > 0 ? 'A' : '-';
    } else if (e == EN_K2 && d < 0 && n) {
        pj.text[n - 1u] = 0;
    } else if (e == EN_K2 && d > 0 && n && n < PJ_NAME && (n < 2u || pj.text[n - 1u] != ' ' || pj.text[n - 2u] != ' ')) {      /* (a space
                                          * and the place after it, however far it turns) */
        pj.text[n] = ' ';
        pj.text[n + 1u] = 0;
    }
    overlay_off();
}
static void pj_knob(uint32_t e, int32_t d)
{
    if (pj.busy)
        return;
    if (pj.view == PV_NAME) {
        pj_name_knob(e, d);
        return;
    }
    if (pj.view != PV_LIST || e != EN_K4) {
        if (e != EN_ALGO && e != EN_PRESET && !(pj.view == PV_DEL && e == EN_K4))      /* (K4 may be turning still) */
            pj_move(d > 0 ? 1 : -1);
        return;
    }
    pj.clear = (uint8_t)clamp(pj.clear + clamp(d, -4, 4), 0, CLEAR_N);
    ui.dirty_all = 1;
    if (pj.clear < CLEAR_N)
        return;
    pj.gone = pj.sel;                    /* a whole project: only once it is said twice */
    pj_view(PV_DEL);
}
static void pj_oct(int up)
{
    if (pj.view != PV_NAME)
        pj_move(up ? 1 : -1);
}
static void pj_took(void)                /* other clips are here: nothing of the panel's belongs to the ones before */
{
    uint32_t i;
    clips_read = 0;
    ui.unsaved = clip_old;
    ui.fx_kept = ui.fx_live = 0;
    ui.song_unsaved = ui.part = ui.track = ui.bar = 0;
    solo.on = 0;
    midi_track = 0;
    for (i = 0; i < NCLIPS; i++)
        if (!clips[i].empty)
            fx_keep(i);
    color_now();
}
static void pj_tick(void)                /* every frame */
{
    uint32_t what = pj.busy;
    int rc = 0;
    if (pj.btn == 1u && plat_ms() - pj.t >= SAVE_MS) {
        pj.btn = 2;
        pj_open();
    }
    if (!what || hush != 3u)
        return;
    app_panic();
    if (what == PD_LOAD && pj.load == OLD_ID) {
        clips_open(old_open());
        pj_opened(-1);
    } else if (what == PD_LOAD) {
        pj_scan();
        rc = pj_read(pj.load);
        if (!rc) {
            clips_open(0xFFFFu);
            pj_opened(pj_find(pj.load));
        }
    }
    if (what == PD_NEW || rc > 0) {      /* (rc > 0: whole, and yet not to be read. It cannot be; but nothing half read plays) */
        memset(&song, 0, sizeof song);
        clips_open(0);
        pj_opened(-1);
    }
    pj.busy = pj.then = PD_NONE;
    if (rc >= 0)
        pj_took();
    hush = 0;
    screen_set(SCR_PLAY);
    if (rc)
        overlay("LOAD", "FAILED", -1);
    else
        overlay(what == PD_NEW ? "PROJECT" : pj.load == OLD_ID ? OLD_NAME : pj.name, what == PD_NEW ? "NEW" : "LOADED", -1);
}

static void draw_project(void)
{
    static const char *const MENU[3] = {"LOAD", "SAVE", "NEW"}, *const ASK[2] = {"SAVE IT", "LOSE IT"}, *const DEL[2] = {"KEEP IT", "DELETE IT"}, *const ROOM[2] = {"KEEP IT", "ERASE IT"};
    char t[16], n[12];
    int32_t i, top;
    if (pj.view == PV_MENU || pj.view == PV_ASK || pj.view == PV_DEL || pj.view == PV_ROOM) {
        int ask = pj.view == PV_ASK, del = pj.view == PV_DEL, room = pj.view == PV_ROOM;
        const char *a = room ? "NO ROOM" : del ? (pj.gone < pj_n ? pj_list[pj.gone].name : OLD_NAME) : ask ? "CHANGES" : pj.id ? pj.name : "NO NAME";
        draw_top(0, a, C_WHITE, !del && !room && (ask || pj_unsaved()) ? "NOT SAVED" : 0, 0, 0);
        for (i = 0; i < (int32_t)pj_rows(); i++) {
            int on = i == pj.sel;
            box(8, 47 + 55 * i, 224, 49, on ? C_ACC : C_DEEP);
            text_l(20, 56 + 55 * i, &FONT_OL, room ? ROOM[i] : del ? DEL[i] : ask ? ASK[i] : MENU[i], on ? C_ONACC : C_WHITE);
        }
        if (room) {
            text_l(8, 166, &FONT_OS, "ANOTHER FIRMWARE'S DATA", C_WHITE);
            text_l(8, 190, &FONT_OS, "IS IN THE MEMORY", C_WHITE);
        }
        draw_help("TURN TO CHOOSE. SAVE: OK");
        return;
    }
    cards = 1;
    if (pj.view == PV_LIST) {
        int_str(pj.sel + 1, t);
        str_cat(t, sizeof t, "/");
        int_str((int32_t)pj_rows(), n);
        str_cat(t, sizeof t, n);
        draw_top(0, "LOAD", C_WHITE, t, 0, 0);
        draw_help("SAVE: LOAD IT. SEQ: LEAVE");
        top = clamp(pj.sel - 1, 0, pj_rows() > 3u ? (int32_t)pj_rows() - 3 : 0);
        for (i = top; i < (int32_t)pj_rows() && i < top + 3; i++) {
            int32_t y = 45 + 35 * (i - top);
            int on = i == pj.sel;
            box(8, y, 224, 33, on ? C_ACC : C_DEEP);
            text_l(20, y + 5, &FONT_OM, i < (int32_t)pj_n ? pj_list[i].name : OLD_NAME, on ? C_ONACC : C_WHITE);
            if (i < (int32_t)pj_n && pj_list[i].id == pj.id)
                text_r(222, y + 9, &FONT_OS, "OPEN", on ? C_ONACC : C_HOT);
        }
        draw_knob(3, "DELETE", "", pj.clear * 127 / CLEAR_N, C_LAB);
        return;
    }
    draw_top(0, "NAME", C_WHITE, 0, 0, 0);
    draw_help("SAVE: OK. SEQ: LEAVE");
    {
        const felucca_font_t *f = text_w(&FONT_OX, pj.text) < 222 ? &FONT_OX : &FONT_OL;
        uint32_t len = pj_strlen(pj.text);
        int32_t x = 8, w = 20;
        text_l(8, f == &FONT_OX ? 46 : 55, f, pj.text, C_WHITE);
        if (len) {                       /* the letter K1 turns: underlined */
            x += text_w(f, pj.text);
            t[0] = pj.text[len - 1u];
            t[1] = 0;
            w = text_w(f, t);
            x -= w;
        }
        cv_rect(x, 94, w, 4, C_HOT);
    }
    top = pj_letter();
    for (i = -2; i < 3; i++) {           /* and the ones round it, as K1 turns */
        int32_t x = 120 + 46 * i;
        t[0] = LETTER[(top + i + NLETTER) % NLETTER];
        t[1] = 0;
        box(x - 21, 106, 42, 41, i ? C_DEEP : C_ACC);
        if (t[0] == ' ')
            cv_rect(x - 9, 135, 18, 4, i ? C_LAB : C_ONACC);
        else
            text_c(x, 111, &FONT_OL, t, i ? C_LAB : C_ONACC);
    }
    t[0] = LETTER[top];
    t[1] = 0;
    draw_pick(0, "LETTER", t, top, NLETTER, C_LAB);
    text_c(120, 170, &FONT_OS, "KNOB 2", hot(1) ? C_HOT : C_LAB);
    box(62, 190, 116, 27, C_DEEP);
    text_c(120, 195, &FONT_OS, "ERASE / SPACE", C_WHITE);
}
