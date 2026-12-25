/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The world's channel lists, read only: the shape of wc_table.c, which tools/worldchan/gen.py makes. Not linked into any
 * image yet. A set is one list, held as runs: channel i of a run is rx_hz + i * step_hz, number first_no + i. A run's
 * text is two strings, the number's then the name's; a byte 1 to 4 in either stands for the channel's number, padded
 * with zeros to that many digits. */
#ifndef WORLDCHAN_H
#define WORLDCHAN_H

#include <stdint.h>

typedef enum { WC_NFM = 0, WC_FM, WC_AM, WC_USB, WC_LSB, WC_CW } wc_mode_t;   /* FM: 25 kHz channels, NFM: 12.5 */

#define WC_MODE(bits)   ((wc_mode_t)((bits) & 7u))
#define WC_DATA         0x08u               /* data only: nothing to hear by ear */
#define WC_UNSURE       0x10u               /* not confirmed by a second source */
#define WC_TONE(bits)   ((bits) >> 5)       /* into wc_tones[], 0 for none */

typedef struct {
    uint32_t rx_hz;
    int32_t  split_hz;                      /* the second frequency less the first, 0 for a one-frequency channel */
    uint16_t step_hz;
    uint16_t text;                          /* into wc_text[] */
    uint16_t first_no;
    uint8_t  count;
    uint8_t  bits;
} wc_run_t;

typedef struct {
    uint16_t name;                          /* into wc_text[] */
    uint16_t first_run, runs, channels;
    uint8_t  category;                      /* the order of gen.py's CATEGORIES */
    uint8_t  regions;                       /* a bit for each TXP_REGION_* it is a plan of, 0 for a worldwide list */
} wc_set_t;

extern const uint16_t wc_nsets;
extern const uint16_t wc_tones[];           /* 0.1 Hz */
extern const wc_set_t wc_sets[];
extern const wc_run_t wc_runs[];
extern const char     wc_text[];

#endif
