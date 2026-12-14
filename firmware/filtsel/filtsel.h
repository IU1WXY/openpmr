/* filtsel: the filter path a filter mode starts on (screen-diffs part 2).
 * UHSDR gave a mode with no remembered path the next path after the one in use that the mode allows,
 * so CW at 300 Hz then LSB stayed at 300 Hz (the owner's 14 Dec photo). Now: the remembered path when
 * the mode allows it, else the mode's own default, never a width carried from the mode before.
 * Path 0 is "none" in the path memory (as UHSDR's), so a default is looked for from path 1. */
#ifndef FILTSEL_H
#define FILTSEL_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>

typedef struct { uint8_t id; uint16_t modes; const char *name; } filtsel_path_t;   /* width id, mode mask (1 << filter mode), name */
typedef struct { uint8_t id; const char *name; } filtsel_dflt_t;                    /* a mode's default: width id, and name (NULL: any) */
typedef void (*filtsel_get_t)(uint16_t p, filtsel_path_t *out);

static inline _Bool filtsel_allows(filtsel_get_t get, uint16_t n, unsigned fmode, uint16_t p)
{
    if (p == 0 || p >= n)
        return 0;
    filtsel_path_t d;
    get(p, &d);
    return (d.modes & (1u << fmode)) != 0;
}

/* the mode's default: the first path it allows with the default's width id (and name); else the first
 * path it allows; 0 when it allows none */
static inline uint16_t filtsel_default(filtsel_get_t get, uint16_t n, unsigned fmode, filtsel_dflt_t want)
{
    uint16_t first = 0;
    for (uint16_t p = 1; p < n; p++) {
        filtsel_path_t d;
        get(p, &d);
        if ((d.modes & (1u << fmode)) == 0)
            continue;
        if (first == 0)
            first = p;
        if (d.id == want.id && (want.name == NULL || (d.name != NULL && strcmp(d.name, want.name) == 0)))
            return p;
    }
    return first;
}

/* the path the mode starts on: its remembered path when it allows it, else its default */
static inline uint16_t filtsel_start(filtsel_get_t get, uint16_t n, unsigned fmode, uint16_t remembered, filtsel_dflt_t want)
{
    return filtsel_allows(get, n, fmode, remembered) ? remembered : filtsel_default(get, n, fmode, want);
}
#endif
