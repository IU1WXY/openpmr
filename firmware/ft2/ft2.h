/* SPDX-License-Identifier: GPL-3.0-or-later
 * FT2 on ft8_lib: FT4's frame (105 symbols of 4-GFSK, four Costas groups,
 * the same 77-bit message, scrambling, CRC14 and LDPC (174,91)) sent at twice
 * the rate: 288 samples a symbol at 12 kHz, 41.67 baud, tones 41.67 Hz apart.
 * Sources: POTACAT lib/ft2/ft2_constants.h and ft2_encode.c, Decodium 3.0
 * lib/ft2/ft2_params.f90 and genft2.f90 (docs/reports/ft2-core.md).
 * The shape of firmware/ft8 (fx.h): a slot engine fed audio, a decode list of
 * struct fx_decode, send samples from struct fx_tx. No allocation: the
 * working set is laid out in the mode arena by ft2_open. Never keys anything. */
#ifndef FT2_H
#define FT2_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "arena.h"
#include "fx.h"

#define FT2_RATE        12000u
#define FT2_NSPS        288                       /* samples a symbol at 12 kHz */
#define FT2_SYMBOL_T    (288.0f / 12000.0f)       /* 0.024 s */
#define FT2_PERIOD_MS   3800u                     /* POTACAT's cycle, slots counted from the epoch */
#define FT2_LATE_MS     500                       /* a slot whose audio starts later isn't decoded */

struct ft2_cfg {
    uint32_t in_rate;        /* 12000, 24000 or 48000 */
    int64_t  offset_ms;      /* UTC minus the local clock */
    uint32_t period_ms;      /* FT2_PERIOD_MS */
    uint16_t f_min, f_max;   /* audio range searched, Hz */
    uint16_t max_candidates;
    uint8_t  ldpc_iters;
    uint8_t  min_score;
};
void ft2_cfg_default(struct ft2_cfg *c, uint32_t in_rate);
int64_t ft2_slot_of(uint32_t period_ms, int64_t utc_ms);
int32_t ft2_ms_into(uint32_t period_ms, int64_t utc_ms);

/* the send: 0, or -1 when the text doesn't encode; fill with fx_tx_fill */
int ft2_tx_prepare(struct fx_tx *t, const char *text, float hz, uint32_t rate, uint32_t lead_ms);

struct ft2;
struct ft2 *ft2_open(struct arena *a, const struct ft2_cfg *c, enum arena_rc *rc);
enum arena_rc ft2_close(struct ft2 *e);
/* n samples at in_rate, the first taken at local time t_ms */
void ft2_feed(struct ft2 *e, const float *x, uint32_t n, int64_t t_ms);
/* FX_EV_SLOT when a new slot began, FX_EV_DECODE when a slot waits for its decode */
int ft2_poll(struct ft2 *e, int64_t t_ms, int64_t *slot);
/* TX on at t_ms: that slot isn't decoded */
void ft2_cut(struct ft2 *e, int64_t t_ms);
/* decodes the waiting slot: the count, or -1 with nothing waiting.
 * dt_cs in the list is from the slot's start (FT2 has no 0.5 s nominal) */
int ft2_decode(struct ft2 *e);
const struct fx_decode *ft2_list(const struct ft2 *e, int *n);
struct fx_tx *ft2_txbuf(struct ft2 *e);
size_t ft2_arena_used(const struct ft2 *e);
#endif
