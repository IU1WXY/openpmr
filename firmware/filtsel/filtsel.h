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
/* bw-cycle: the BW key. UHSDR's PATH_USE_RULES offered only the paths in the mode's path memory (slots 1-4,
 * empty but for FM's) and Custom, so SSB and CW went to Custom and stayed there, and AM never moved. Now each
 * press takes the next width the mode allows, narrow to wide (width ids rise with the width, FilterInfo),
 * then the custom path (0: none) when the mode allows it, then round to the narrowest, as the stock's BW
 * steps its paths in table order and wraps (docs/stock-firmware.md). A width with several paths (centres,
 * LPF and BPF) takes the one named as the mode's default when it has one, else its first. */
static inline uint16_t filtsel_width_path(filtsel_get_t get, uint16_t n, unsigned fmode, uint8_t id,
                                          filtsel_dflt_t want, uint16_t custom)
{
    uint16_t first = 0;
    for (uint16_t p = 1; p < n; p++) {
        filtsel_path_t d;
        get(p, &d);
        if (p == custom || (d.modes & (1u << fmode)) == 0 || d.id != id)
            continue;
        if (want.name == NULL || (d.name != NULL && strcmp(d.name, want.name) == 0))
            return p;
        if (first == 0)
            first = p;
    }
    return first;
}
/* the path one width from cur, wider (dir >= 0) or narrower; the order wraps: narrowest .. widest, custom,
 * narrowest. From a path the mode doesn't allow, one from the mode's default; 0 when none (part 2: the knob) */
static inline uint16_t filtsel_bw_step(filtsel_get_t get, uint16_t n, unsigned fmode, uint16_t cur,
                                       filtsel_dflt_t want, uint16_t custom, int dir)
{
    if (!filtsel_allows(get, n, fmode, cur))
        cur = filtsel_default(get, n, fmode, want);
    if (cur == 0)
        return 0;
    filtsel_path_t c;
    get(cur, &c);
    const _Bool on_custom = custom != 0 && cur == custom;
    _Bool nx = 0, end = 0;
    uint8_t nx_id = 0, end_id = 0;   /* the next width that way, and the far end to wrap to */
    for (uint16_t p = 1; p < n; p++) {
        filtsel_path_t d;
        get(p, &d);
        if (p == custom || (d.modes & (1u << fmode)) == 0)
            continue;
        if (dir >= 0) {
            if (!end || d.id < end_id) { end = 1; end_id = d.id; }
            if (!on_custom && d.id > c.id && (!nx || d.id < nx_id)) { nx = 1; nx_id = d.id; }
        } else {
            if (!end || d.id > end_id) { end = 1; end_id = d.id; }
            if (!on_custom && d.id < c.id && (!nx || d.id > nx_id)) { nx = 1; nx_id = d.id; }
        }
    }
    if (nx)
        return filtsel_width_path(get, n, fmode, nx_id, want, custom);
    if (!on_custom && filtsel_allows(get, n, fmode, custom))
        return custom;
    return end ? filtsel_width_path(get, n, fmode, end_id, want, custom) : cur;
}
/* the next wider width, as part 1's press */
static inline uint16_t filtsel_bw_next(filtsel_get_t get, uint16_t n, unsigned fmode, uint16_t cur,
                                       filtsel_dflt_t want, uint16_t custom)
{
    return filtsel_bw_step(get, n, fmode, cur, want, custom, 1);
}
#endif
