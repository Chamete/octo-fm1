/* The sound: the engines, the effects, the sequencer and the mix. Built at -O2 (fm1.toml o2). */
#include <stddef.h>
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
#include "audio.h"
#include "engine.c"
#include "seq.c"
#ifdef PLAT_HOST
int voices_on(void)
{
    int n = 0;
    uint32_t t;
    for (t = 0; t < NTRACKS; t++)
        n += voice[t].on;
    return n;
}
#endif
