/* SPDX-License-Identifier: GPL-3.0-or-later
 * PMR-171 open firmware: the packet modem. Two-tone AFSK, demodulated and
 * modulated at a sample rate set at init: Bell 202 (1200 baud, 1200 and 2200 Hz)
 * for VHF/UHF FM and 300 baud with a 200 Hz shift (1600 and 1800 Hz, the HF
 * packet pair) for SSB. Written from the public descriptions of Bell 202 and
 * AX.25 HDLC; no code from any other modem.
 *
 * Receive: two tone detectors, each a mixer to 0 Hz and a 2nd order
 * Butterworth low pass at 0.4 x the baud rate, give each tone's amplitude;
 * their difference over their sum is the slicer's input (the mark and space
 * amplitude detectors of WB2OSZ's "A Better APRS Packet Demodulator, Part 1",
 * normalised by the sum instead of an AGC: measured better here). The ratio
 * is level-free, and twist from de-emphasis only moves its centre, which the
 * slicer's tracked levels follow. The slicer tracks the two tone levels (an
 * offset tone pair moves both) and a bit clock (a phase accumulator nudged at
 * each transition) samples mid-bit. Output: NRZI-decoded data bits for the HDLC deframer.
 *
 * The packet receiver at 1200 baud (afsk_demod_packet) puts a band-pass ahead of
 * the mixers and takes a root-raised-cosine filter for the low pass, as the note's
 * author does in Dire Wolf; the band-pass has Dire Wolf's length and width, the
 * rest was tuned here and no code was copied. Behind them the slicer's threshold is
 * the two tones equal after its weight, with no levels tracked, and it reads the bit
 * at mid-bit between two samples.
 *
 * Several slicers can share the one pair of tone detectors, each with its own
 * weight on the lower tone (9 with the filters, -6 to +6 dB in steps of 1.5 dB;
 * 3 without, level and +-3 dB), its own tracked
 * levels and its own bit clock; each feeds its own deframer, and the
 * deframers' copies of one frame are dropped (hdlc_multi in ax25.h). The
 * slicer whose weight undoes the audio's twist sees the tones level.
 *
 * Float32 throughout: the H743's FPU does single precision in one cycle and
 * UHSDR's FM path already hands float32 samples on, so fixed point would save
 * nothing and cost the scaling. sinf, cosf and tanf run at init only.
 * Portable C11, no allocation, no hardware.
 */
#ifndef PK_AFSK_H
#define PK_AFSK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct afsk_cfg {
    float fs;           /* sample rate, Hz */
    float baud;
    float mark_hz;      /* line level 1 */
    float space_hz;     /* line level 0; NRZI makes the polarity irrelevant */
};

void afsk_cfg_bell202(struct afsk_cfg *c, float fs);   /* 1200 baud, 1200/2200 Hz */
void afsk_cfg_hf300(struct afsk_cfg *c, float fs);     /* 300 baud, 1600/1800 Hz */

#define AFSK_SLICERS_MAX 9                  /* what the packet receiver runs with the filters below */
#define AFSK_SLICERS_PLAIN 3                /* and without them */

struct afsk_slicer {
    float g;                                /* weight on the lower tone */
    float hi, lo, prev;                     /* tracked levels, last value */
    float phase, dcd;                       /* bit clock; its lock quality, 0..1 */
    uint8_t level, bit_level, sampled;
};

/* the packet receiver's filters: a band-pass over both tones before the mixers,
 * and a root-raised-cosine low pass on each mixer's I and Q in place of the
 * Butterworth section. Up to 10 samples a bit (1200 baud at 12 kHz); the caller's
 * RAM. The histories run forward and move back every AFSK_FIR_RUN samples. */
#define AFSK_BP_MAX  81
#define AFSK_RRC_MAX 25
#define AFSK_FIR_RUN 16
struct afsk_fir {
    float bp[AFSK_BP_MAX], rrc[AFSK_RRC_MAX];                /* both symmetric */
    float x[AFSK_BP_MAX + AFSK_FIR_RUN - 1];
    float iq[AFSK_RRC_MAX + AFSK_FIR_RUN - 1][4];            /* lower tone I, Q, higher tone I, Q */
    uint8_t nbp, nrrc, at;
};

struct afsk_demod {
    float rot_re[2], rot_im[2];             /* tone mixers: [0] the lower tone, [1] the higher */
    float osc_re[2], osc_im[2];
    float lp[5], z[2][2][2];                /* tone low pass; z[tone][I/Q] */
    float step, gain;                       /* bit clock */
    struct afsk_fir *fir;                   /* NULL: the Butterworth low pass */
    uint8_t n;                              /* slicers in use, 1 after init */
    struct afsk_slicer s[AFSK_SLICERS_MAX];
};

bool afsk_demod_init(struct afsk_demod *d, const struct afsk_cfg *c);
/* use n slicers (1 to AFSK_SLICERS_MAX) */
bool afsk_demod_slicers(struct afsk_demod *d, unsigned n);
/* init for the packet receiver: the filters in f and AFSK_SLICERS_MAX slicers, or
 * AFSK_SLICERS_PLAIN and no filters where a bit is longer than they hold (or f is
 * NULL). f stays the demodulator's. The slicers in use, or 0 on a bad cfg */
unsigned afsk_demod_packet(struct afsk_demod *d, struct afsk_fir *f, const struct afsk_cfg *c);
/* one audio sample in; -1, or slicer 0's data bit (0 or 1) after NRZI */
int  afsk_demod_feed(struct afsk_demod *d, float x);
/* one audio sample in; bits[k] is -1 or slicer k's data bit; returns n */
unsigned afsk_demod_feed_n(struct afsk_demod *d, float x, int *bits);
/* a signal with a steady bit clock is there (for the channel access) */
bool afsk_demod_dcd(const struct afsk_demod *d);

struct afsk_mod {
    float re, im, wm_re, wm_im, ws_re, ws_im;
    float gm, gs, amp;                      /* per-tone gain (twist), level */
    float phase, step;
    const uint8_t *lv;                      /* line levels, packed LSB first */
    size_t n, pos;
};

bool   afsk_mod_init(struct afsk_mod *m, const struct afsk_cfg *c, float amplitude);
void   afsk_mod_twist(struct afsk_mod *m, float mark_gain, float space_gain);
void   afsk_mod_start(struct afsk_mod *m, const uint8_t *levels, size_t nbits);
/* fills up to max samples; returns how many, 0 once the bits are sent */
size_t afsk_mod_render(struct afsk_mod *m, float *out, size_t max);

#endif
