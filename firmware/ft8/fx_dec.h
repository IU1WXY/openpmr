/* SPDX-License-Identifier: GPL-3.0-or-later
 * The FT8 and FT4 decoder: the slot's audio is kept (complex, 3000 a second, 8 bits a part with a scale every 40 ms) and
 * each signal is read from it at its own time and frequency, then taken out of it so the ones under it show.
 *
 * The method is WSJT-X's (GPLv3, K1JT, K9AN, G4WJS and others): the search by the Costas tones, a fine search of each
 * candidate, ordered statistics after belief propagation, and subtraction with more passes. Where WSJT-X reads two and
 * three symbols together, this one does as follows: when the code finds which tones are likely, they show the carrier's
 * phase, so the frame is placed again and its bits read again against that carrier, a few times over. The code is ours,
 * laid out for the radio: a fixed working set in the mode arena and a bounded piece of work a call.
 * docs/reports/ft8-better.md has what each step gives and costs. */
#ifndef FX_DEC_H
#define FX_DEC_H
#include <stdbool.h>
#include <stdint.h>
#include "arena.h"

#define FXD_RATE  3000               /* the kept audio's rate: 0 to 3000 Hz, 1500 Hz in the middle */
#define FXD_BLOCK 120                /* samples a scale */

struct fxd_cfg {
    bool     ft4;
    uint16_t f_min, f_max;           /* Hz: the lowest and the highest tone */
    uint16_t cands;                  /* candidates kept a pass */
    float    min_score;              /* the Costas tones' power over the others' */
    uint8_t  iters, osd, passes;
};

struct fxd_hit {
    uint8_t payload[10];             /* the 77 bits, FT4's scrambling off */
    float hz, t;                     /* the lowest tone; seconds from the slot's start to the frame's */
    float snr;                       /* dB in 2500 Hz */
    uint8_t osd;                     /* found by the ordered statistics */
};

struct fxd;
struct fxd *fxd_open(struct arena *a, uint8_t owner, const struct fxd_cfg *c);

/* the audio: one sample at 12 kHz; and n samples at FXD_RATE that never came: silence */
void fxd_put(struct fxd *d, float x);
void fxd_gap(struct fxd *d, int n);

/* a decode of the slot that started ago kept samples back, in steps of a few ms each */
enum fxd_rc { FXD_MORE, FXD_HIT, FXD_PASS, FXD_DONE };
void fxd_start(struct fxd *d, int ago);
/* FXD_HIT: d's hit is a decode; fxd_take says whether to take it out of the audio. FXD_PASS: a pass over the band ended
 * and another follows. FXD_DONE: nothing left, or the audio is about to be written over */
enum fxd_rc fxd_step(struct fxd *d);
const struct fxd_hit *fxd_hit(const struct fxd *d);
void fxd_take(struct fxd *d, bool subtract);

/* a low pass of n taps (Hamming), its edge at cut of the sample rate, unity gain */
void fxd_lowpass(float *h, int n, float cut);

struct fxd_count { uint32_t cands, synced, bp, osd, subtracted; };
void fxd_counts(const struct fxd *d, struct fxd_count *c);
#endif
