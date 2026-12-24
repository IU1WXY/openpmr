/* SPDX-License-Identifier: GPL-3.0-or-later
 * The (174,91) code of FT8 and FT4: belief propagation (layered, single precision), then ordered statistics over the
 * most reliable independent bits. The code's tables are ft8_lib's (MIT). Running ordered statistics after belief
 * propagation is what WSJT-X does (GPLv3, K1JT, K9AN and others; docs/reports/ft8-better.md); the code here is ours. */
#ifndef FX_CODE_H
#define FX_CODE_H
#include <stdbool.h>
#include <stdint.h>

#define FXC_N 174
#define FXC_K 91
#define FXC_M 83

struct fx_code {                     /* working room, about 5.6 KB, no state kept between calls */
    float   r[FXC_M][7];             /* check to bit messages */
    float   l[FXC_N];                /* the bits as they stand; positive is a one */
    float   sum[FXC_N];              /* the bits over the first passes, for the ordered statistics */
    uint32_t g[FXC_K + 1][6];        /* the generator, columns best first; an empty row */
    float own[FXC_K + 1];            /* what turning each sure place over costs */
    float   nib[44][16];             /* what a wrong set of four bits costs */
    uint8_t ord[FXC_N], piv[FXC_K];
    int     bad;                     /* checks the last pass of belief propagation left wrong */
};

/* llr: positive is a one. cw gets the bits. True when every check holds. passes is a limit: noise stops early.
 * on: the checks' messages of the last call are kept, for the same frame's bits read again with what they said */
bool fx_code_bp(struct fx_code *c, const float llr[FXC_N], int passes, uint8_t cw[FXC_N], bool on);

/* the nearest codeword found when up to two of the best bits are wrong; most tries with two.
 * *hard: the bits that differ from llr's signs; *dist: their weight as a share of all the weight */
bool fx_code_osd(struct fx_code *c, const float llr[FXC_N], int most, uint8_t cw[FXC_N], int *hard, float *dist);

/* the 77 message bits, left aligned in 10 bytes; false when the CRC doesn't hold or nothing is sent */
bool fx_code_payload(const uint8_t cw[FXC_N], uint8_t payload[10]);
#endif
