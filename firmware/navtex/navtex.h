/* SPDX-License-Identifier: GPL-3.0-or-later
 * PMR-171 open firmware: the NavTex receiver. SITOR-B (collective FEC) at 100
 * baud, 170 Hz shift, written from our reading of the public ITU-R M.476/M.625
 * and M.540 descriptions; no code from any other decoder.
 *
 * Audio: the SSB path's 12 kHz audio. The default centre is 1000 Hz: 518 kHz
 * received in USB with the dial at 517.000 kHz. B (binary 1) is the higher
 * tone (centre + 85 Hz, M.476 Table 1), Y (0) the lower; "invert" swaps them (LSB).
 *
 * Each character is a 7-bit word with four B and three Y elements (35 words),
 * sent first bit = most significant. Every character goes out twice: the DX
 * copy, and the RX copy five character slots later, DX and RX slots
 * alternating. The receiver keeps each bit's strength, not only its sign: it
 * adds the two copies and takes the four strongest of the seven as the B's (each
 * of the 35 such words is a character), or prints '*' when the choice is close to
 * even. It locks to the place in the 14-bit cycle where the copies agree and
 * make good words, or the phasing signals stand. Messages are framed by "ZCZC B1B2B3B4" and "NNNN"; one with
 * no NNNN is closed, marked incomplete, after a set time with no characters.
 *
 * Each tone is summed over exactly one bit (the matched filter); a slow bit
 * clock follows where those sums are largest. Portable C11, no allocation.
 */
#ifndef NAVTEX_H
#define NAVTEX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* the 35 symbols, in table order */
enum { NTX_CR = 26, NTX_LF, NTX_LTRS, NTX_FIGS, NTX_SP, NTX_BLANK, NTX_ALPHA, NTX_BETA, NTX_RQ, NTX_NSYM };
extern const uint8_t navtex_code[NTX_NSYM];   /* symbol -> 7-bit word */
int navtex_symbol(uint8_t word);              /* 7-bit word -> symbol, or -1 */
/* one ASCII character as words (a shift first when needed): how many, 0 if
 * the character has no code. *figs holds the shift state between calls. */
int navtex_text_words(char c, bool *figs, uint8_t out[2]);

struct navtex_cfg {
    float fs;            /* sample rate, Hz */
    float centre_hz;     /* midway between the tones */
    bool invert;         /* B is the upper tone */
    float timeout_s;     /* a message with no characters for this long ends */
};
void navtex_cfg_default(struct navtex_cfg *c, float fs);   /* 1000 Hz, B low, 10 s */

struct navtex_msg {
    char station, subject;   /* B1, B2 ('*' when lost) */
    int number;              /* B3B4, 0..99, or -1 when lost */
    bool complete;           /* ended by NNNN; false: timed out or cut by a new ZCZC */
    uint16_t chars, errors;  /* text characters, and of those, '*' */
};
enum navtex_ev { NAVTEX_CHAR, NAVTEX_MSG_START, NAVTEX_MSG_END };
/* NAVTEX_CHAR: every character decoded, in or out of a message; the others
 * carry the message header (and at the end, its counts) */
typedef void (*navtex_cb)(void *user, enum navtex_ev ev, char c, const struct navtex_msg *m);

#define NAVTEX_BOX 24u        /* samples a bit after the first sums, at most: 15 from 12 kHz */
struct navtex_rx {
    float osc[2], rot[2], tosc[2], trot[2];   /* mixers: to the centre, and the half shift at the lower rate */
    float ai, aq;            /* sums of samples to one at about 1500 Hz */
    float box[NAVTEX_BOX][4], sum[4], fresh[4];   /* the B and Y tones, complex, summed over the last bit */
    float phase_b, step, zi, zq;   /* the bit clock, and where in a bit the sums are largest */
    float soft[64];          /* the last bits, B (+) or Y (-), as heard */
    float right[14];         /* how well each place in the 14-bit cycle does as the end of an RX slot */
    float now; uint8_t gap;  /* the last characters' fit; how many in a row were too poor to print */
    uint32_t nb;             /* bits so far */
    uint8_t k, dec, bp, nbox;
    bool invert;
    navtex_cb cb;
    void *user;
    uint32_t idle, timeout;
    int8_t phase;            /* the place that ends the RX slots, -1 when not locked */
    uint8_t figs, state, hdr_n;
    char win[4], hdr[4];
    struct navtex_msg msg;
};

bool navtex_init(struct navtex_rx *r, const struct navtex_cfg *c, navtex_cb cb, void *user);
void navtex_feed(struct navtex_rx *r, const float *x, size_t n);
void navtex_feed_s16(struct navtex_rx *r, const int16_t *x, size_t n);   /* full scale = 1.0 */
bool navtex_locked(const struct navtex_rx *r);

#endif
