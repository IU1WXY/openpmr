/* SPDX-License-Identifier: GPL-3.0-or-later
 * tunefit: what the antenna is, worked out from a few readings of a tuner's sets, and the set that matches it (tuner-fit).
 * No hardware, no keying, no relays: tuner.c (TUN_SEARCH_FIT) reads the sets and asks here which one is next.
 *
 * Every set with the network in is the antenna behind known coils and capacitors, so a load that explains the size of what
 * comes back with one set foretells it for all the others (65536 a side here). The bypass gives the size of the load's own
 * reflection and leaves its angle open; two or three sets more settle that, and from then on each reading is of the set that
 * should be the best.
 *
 * The sum: the likeliest loads are looked for round the whole circle (tfit_solve), then each is made to fit by least squares
 * together with what isn't known of the parts: every coil's and capacitor's own value, what all coils and all capacitors are
 * off by together, the relays' and tracks' own inductance and capacitance, and the coils' loss, each held near the layout's
 * figure by how far it may be off. So a reading corrects the parts it was read through, and the last steps live with values
 * that are 10 to 20 % off.
 *
 * A reading is one of three things: a size; "at most", where no reflected power shows; "at least", where all of it came
 * back. All of it back can also be a coil whose relay is open: such a reading counts for little while one of its coils has
 * not read well in another set, and tfit_t.avoid and .open name the coils. */
#ifndef TUNEFIT_H
#define TUNEFIT_H
#include <stdint.h>

#define TFIT_BANK      8u       /* relays per bank, at most (TUN_BANK_MAX) */
#define TFIT_SIDES     3u       /* TUN_SIDES_MAX */
#define TFIT_READS     24u      /* readings kept: past them nothing is added */
#define TFIT_LOADS     5u       /* loads that explain the readings, kept side by side */
#define TFIT_PARTS     (2u * TFIT_BANK + 5u)   /* each relay's part, all coils, all capacitors, the stray two, the loss */
#define TFIT_UNKNOWNS  (TFIT_PARTS + 2u)       /* and the load */
#define TFIT_BYPASS    0xFFu    /* a reading's side: no network */
#define TFIT_ALL_BACK  0.95f    /* from this reflection up a reading says only "at least this" */

/* where a side's capacitors are */
enum { TFIT_SWR = 0, TFIT_UNDER, TFIT_BACK, TFIT_NONE };   /* tfit_read_t.kind: a size, "at most", "at least", not read */
enum { TFIT_C_UNKNOWN = 0, TFIT_C_RADIO, TFIT_C_ANTENNA };

/* a model's network, from its layout row */
typedef struct {
    uint8_t  c_at[TFIT_SIDES];
    uint8_t  stray_nh, stray_pf;    /* the relays' and tracks' own, with the network in */
    uint8_t  q;                     /* the coils' */
} tfit_net_t;

typedef struct {
    const tfit_net_t *net;
    const uint16_t   *l_nh, *c_pf;
    uint8_t  n_l, n_c, first, n_sides;
    const uint8_t    *l_sort, *c_sort;   /* the sets of each bank by value; no set with a coil that is left out */
    uint16_t n_ls, n_cs;
} tfit_bank_t;

typedef struct { uint8_t side, lm, cm, kind, fin; uint16_t swr_x100; float g, sd; } tfit_read_t;
typedef struct { float u, v, part[TFIT_PARTS], cost; } tfit_load_t;   /* the load's reflection, and how far each part is from its figure */

typedef struct {
    float       w;                       /* 2 pi f */
    uint8_t     n, n_load;
    uint8_t     well;                    /* a set with the network in read well: not every one comes all back */
    uint8_t     good, avoid, open;       /* coils: in a set that read well; in one that all came back where the likely loads say it
                                          * can't have; and of those the one that must be it, the set's others being good */
    tfit_read_t r[TFIT_READS];
    tfit_load_t load[TFIT_LOADS];        /* the likeliest first */
} tfit_t;

typedef struct { uint8_t side, lm, cm; float g; } tfit_set_t;   /* g: the reflection foreseen */

void     tfit_start(tfit_t *f, uint32_t hz);
/* swr_x100: the reading's SWR, or with under the most it can be; fwd_w: how well the meter reads there; fin: read at the
 * finishing power. A set read again takes the place of its reading before. */
void     tfit_add(tfit_t *f, uint8_t side, uint8_t lm, uint8_t cm, uint16_t swr_x100, _Bool under, float fwd_w, _Bool fin);
/* a set that gave no reading: it says nothing, and isn't asked for again */
void     tfit_none(tfit_t *f, uint8_t side, uint8_t lm, uint8_t cm);
void     tfit_drop(tfit_t *f, uint8_t coils);          /* a coil is left out: its readings go */
void     tfit_solve(tfit_t *f, const tfit_bank_t *b);  /* the loads, from every reading so far */
_Bool    tfit_fits(const tfit_t *f);                   /* the likeliest load explains the readings */
/* the best set read so far (-1 none): by its reading, or where that is only "at most" by what is foreseen of it. *g: that */
int      tfit_pick(const tfit_t *f, const tfit_bank_t *b, float *g);
float    tfit_foresee(const tfit_t *f, const tfit_bank_t *b, uint8_t side, uint8_t lm, uint8_t cm);
/* the best set for the likeliest load, not one read before; 0: there is none */
_Bool    tfit_best(const tfit_t *f, const tfit_bank_t *b, tfit_set_t *s);
/* the set to read next: that one, or while several loads are likely the one that tells them apart best (*sure 0) */
_Bool    tfit_next(const tfit_t *f, const tfit_bank_t *b, tfit_set_t *s, _Bool *sure);
/* the set that tells most when no better one is foreseen: the less likely loads count too, and a coil that may be open is asked
 * after alone. 0: nothing would tell more */
_Bool    tfit_tell(const tfit_t *f, const tfit_bank_t *b, tfit_set_t *s);
/* the set whose reading would move most with a small change of the likeliest load, and shows: for a match the meter can't judge */
_Bool    tfit_hone(const tfit_t *f, const tfit_bank_t *b, tfit_set_t *s);
#endif
