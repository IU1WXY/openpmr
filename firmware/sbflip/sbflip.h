/* SPDX-License-Identifier: GPL-3.0-or-later
 * sbflip: the sideband rule for the audio digital modes (sideband-free). FT8, FT4, JS8, WSPR and
 * Olivia keep their mode on either sideband: on USB the passband sits above the dial, on LSB below
 * it, and LSB's audio is the RF spectrum turned over (tones in reverse order). The decoders and
 * encoders work in USB's orientation, so on LSB their audio is mirrored about SBF_SPAN_HZ / 2:
 * an audio frequency f becomes SBF_SPAN_HZ - f. LSB at dial D then decodes as USB at D - 3000 Hz:
 * the same text, the offsets of USB at that dial. This file is the one place the rule lives.
 * Portable C11, no allocation. */
#ifndef SBFLIP_H
#define SBFLIP_H
#include <stdbool.h>
#include <stdint.h>

#define SBF_SPAN_HZ   3000u   /* the mirror: f -> 3000 - f; the 0-3000 Hz span maps onto itself */
#define SBF_MAX_TAPS  241u    /* the low-pass at 24 kHz (rate / 100 + 1 taps) */

/* An audio frequency in the codecs' (USB) orientation for the sideband heard: itself on USB. */
static inline float sbflip_hz(bool lsb, float hz) { return lsb ? (float)SBF_SPAN_HZ - hz : hz; }
/* the same rule for a tone in bins of rate / points Hz (Olivia's): whole when SBF_SPAN_HZ * points / rate is */
static inline int sbflip_bin(bool lsb, int bin, uint32_t points, uint32_t rate)
{
    return lsb ? (int)(SBF_SPAN_HZ * points / rate) - bin : bin;
}

/* The mirror on sampled audio: a low-pass at 3 kHz, a mix with 3 kHz, the low-pass again. A tone at f
 * (0-3000 Hz) comes out at 3000 - f, same level; what lies above 3 kHz is dropped. Delay: n - 1 samples. */
struct sbflip {
    float    h[SBF_MAX_TAPS];
    float    d1[2u * SBF_MAX_TAPS], d2[2u * SBF_MAX_TAPS];   /* each line twice over: no wrap on the read */
    float    mix[8];                                          /* 2 cos(2 pi 3000 k / rate) */
    uint32_t rate;
    uint16_t n, pos, per, ph;
};
/* false for a rate other than 12000 or 24000 Hz (the decoders' tap): nothing is set up */
bool sbflip_init(struct sbflip *s, uint32_t rate);
void sbflip_reset(struct sbflip *s);              /* the delay lines cleared: after a gap or a sideband change */
void sbflip_run(struct sbflip *s, float *x, uint32_t n);   /* in place */
#endif
