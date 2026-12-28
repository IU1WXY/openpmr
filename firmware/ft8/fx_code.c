/* SPDX-License-Identifier: GPL-3.0-or-later
 * The (174,91) code of FT8 and FT4: see fx_code.h. */
#include "fx_code.h"
#include <math.h>
#include <string.h>
#include "ft8/constants.h"
#include "ft8/crc.h"

/* tanh(x/2) and its inverse, the edges kept off 1 */
static inline float th(float x)
{
    const float y = 0.5f * x;
    if (y > 3.5f) return 0.9993f;
    if (y < -3.5f) return -0.9993f;
    const float q = y * y;
    return y * (945.0f + q * (105.0f + q)) / (945.0f + q * (420.0f + q * 15.0f));
}
static inline float ath(float t)             /* 2 atanh(t) = ln((1+t)/(1-t)) */
{
    if (t > 0.9993f) t = 0.9993f;
    if (t < -0.9993f) t = -0.9993f;
    union { float f; uint32_t u; } a = { .f = (1.0f + t) / (1.0f - t) };
    const int e = (int)(a.u >> 23) - 127;
    a.u = (a.u & 0x007FFFFFu) | 0x3F800000u;
    const float m = a.f;                     /* ln of the fraction, a cubic good to 0.001 */
    return (float)e * 0.69314718f + (-1.49278f + (2.11263f + (-0.729104f + 0.10969f * m) * m) * m);
}

bool fx_code_bp(struct fx_code *c, const float llr[FXC_N], int passes, uint8_t cw[FXC_N], bool on)
{
    memcpy(c->l, llr, sizeof c->l);
    if (!on) memset(c->r, 0, sizeof c->r);
    else for (int m = 0; m < FXC_M; m++) for (int j = 0; j < kFTX_LDPC_Num_rows[m]; j++) c->l[kFTX_LDPC_Nm[m][j] - 1] += c->r[m][j];
    memset(c->sum, 0, sizeof c->sum);
    int best = FXC_M, stuck = 0;
    for (int it = 0; it < passes; it++) {
        for (int m = 0; m < FXC_M; m++) {
            const int n = kFTX_LDPC_Num_rows[m];
            float t[7], q[7], fw[8];
            fw[0] = 1.0f;
            for (int j = 0; j < n; j++) {
                q[j] = c->l[kFTX_LDPC_Nm[m][j] - 1] - c->r[m][j];
                t[j] = -th(q[j]);            /* a positive one: the parity of ones is the sign turned */
                fw[j + 1] = fw[j] * t[j];
            }
            float bw = 1.0f;
            for (int j = n - 1; j >= 0; j--) {
                const float r = -ath(fw[j] * bw);
                bw *= t[j];
                c->r[m][j] = r;
                c->l[kFTX_LDPC_Nm[m][j] - 1] = q[j] + r;
            }
        }
        if (it < 3) for (int i = 0; i < FXC_N; i++) c->sum[i] += c->l[i];
        int bad = 0;
        for (int m = 0; m < FXC_M; m++) {
            unsigned x = 0;
            for (int j = 0; j < kFTX_LDPC_Num_rows[m]; j++) x ^= c->l[kFTX_LDPC_Nm[m][j] - 1] > 0.0f;
            bad += (int)x;
        }
        if (!bad) {
            for (int i = 0; i < FXC_N; i++) cw[i] = c->l[i] > 0.0f;
            return true;
        }
        c->bad = bad;
        if (bad < best) { best = bad; stuck = 0; }
        else if (++stuck >= 4 && it >= 7 && bad > 12) break;
    }
    return false;
}

static float weigh(const struct fx_code *c, const uint32_t e[6], float most)
{
    float d = 0.0f;
    for (int w = 0; w < 6; w++)
        for (uint32_t x = e[w], k = (uint32_t)w * 8u; x; x >>= 4, k++) {
            if (x & 15u) d += c->nib[k][x & 15u];
            if (d >= most) return d;
        }
    return d;
}

/* the word with one or two of the sure places turned over, kept if it's nearer: a flip costs its own weight */
static int flip(struct fx_code *c, const uint32_t e[6], int a, int b, float *best, uint32_t be[6])
{
    if (c->own[a] + c->own[b] >= *best) return 0;
    uint32_t f[6];
    for (int z = 0; z < 6; z++) f[z] = e[z] ^ c->g[a][z] ^ c->g[b][z];
    const float d = weigh(c, f, *best);
    if (d < *best) { *best = d; memcpy(be, f, sizeof f); }
    return 1;
}

__attribute__((cold)) bool fx_code_osd(struct fx_code *c, const float llr[FXC_N], int most, uint8_t cw[FXC_N], int *hard, float *dist)
{
    uint8_t *const ord = c->ord;
    /* best first: a shell sort, no recursion and no room */
    for (int i = 0; i < FXC_N; i++) ord[i] = (uint8_t)i;
    static const uint8_t gaps[] = { 57, 23, 10, 4, 1 };
    for (unsigned g = 0; g < sizeof gaps; g++)
        for (int i = gaps[g]; i < FXC_N; i++) {
            const uint8_t v = ord[i];
            const float a = fabsf(llr[v]);
            int j = i;
            for (; j >= gaps[g] && fabsf(llr[ord[j - gaps[g]]]) < a; j -= gaps[g]) ord[j] = ord[j - gaps[g]];
            ord[j] = v;
        }
    memset(c->g, 0, sizeof c->g);
    uint32_t want[6] = { 0 };
    float all = 0.0f;
    for (int j = 0; j < FXC_N; j++) {
        const int i = ord[j], w = j >> 5;
        const uint32_t b = 1u << (j & 31);
        if (i < FXC_K) c->g[i][w] |= b;
        else for (int k = 0; k < FXC_K; k++) if (kFTX_LDPC_generator[i - FXC_K][k >> 3] >> (7 - (k & 7)) & 1) c->g[k][w] |= b;
        if (llr[i] > 0.0f) want[w] |= b;
        all += fabsf(llr[i]);
    }
    for (int q = 0; q < 44; q++) {
        c->nib[q][0] = 0.0f;
        for (int x = 1; x < 16; x++) {
            const int low = x & -x, bit = low == 1 ? 0 : low == 2 ? 1 : low == 4 ? 2 : 3, j = 4 * q + bit;
            c->nib[q][x] = c->nib[q][x ^ low] + (j < FXC_N ? fabsf(llr[ord[j]]) : 0.0f);
        }
    }
    int np = 0;
    for (int j = 0; j < FXC_N && np < FXC_K; j++) {
        const int w = j >> 5;
        const uint32_t b = 1u << (j & 31);
        int r = np;
        while (r < FXC_K && !(c->g[r][w] & b)) r++;
        if (r == FXC_K) continue;
        if (r != np) for (int z = 0; z < 6; z++) { const uint32_t t = c->g[r][z]; c->g[r][z] = c->g[np][z]; c->g[np][z] = t; }
        for (int k = 0; k < FXC_K; k++)
            if (k != np && (c->g[k][w] & b)) for (int z = w; z < 6; z++) c->g[k][z] ^= c->g[np][z];
        c->own[np] = fabsf(llr[ord[j]]);
        c->piv[np++] = (uint8_t)j;
    }
    if (np < FXC_K) return false;
    c->own[FXC_K] = 0.0f;
    /* e: where the codeword and the signs differ. Each step on is a row of the generator */
    uint32_t e[6], be[6];
    memcpy(e, want, sizeof e);
    for (int k = 0; k < FXC_K; k++)
        if (want[c->piv[k] >> 5] >> (c->piv[k] & 31) & 1u) for (int z = 0; z < 6; z++) e[z] ^= c->g[k][z];
    memcpy(be, e, sizeof be);
    float best = weigh(c, e, 1e30f);
    memset(c->g[FXC_K], 0, sizeof c->g[0]);                       /* no flip */
    for (int a = FXC_K - 1; a >= 0; a--) flip(c, e, a, FXC_K, &best, be);   /* the least sure first */
    for (int s = 2 * FXC_K - 3; s >= 1; s--)                               /* pairs, both near the unsure end first */
        for (int b = s < FXC_K ? s : FXC_K - 1, a = s - b; a < b && most > 0; a++, b--) most -= flip(c, e, a, b, &best, be);
    int h = 0;
    for (int j = 0; j < FXC_N; j++) {
        const unsigned x = be[j >> 5] >> (j & 31) & 1u, s = want[j >> 5] >> (j & 31) & 1u;
        h += (int)x;
        cw[ord[j]] = (uint8_t)(x ^ s);
    }
    *hard = h;
    *dist = all > 0.0f ? best / all : 1.0f;
    return true;
}

bool fx_code_payload(const uint8_t cw[FXC_N], uint8_t payload[10])
{
    uint8_t a[12] = { 0 };
    for (int i = 0; i < FXC_K; i++) if (cw[i]) a[i >> 3] |= (uint8_t)(0x80u >> (i & 7));
    const uint16_t want = ftx_extract_crc(a);
    a[9] &= 0xF8u;
    a[10] = 0;
    if (want != ftx_compute_crc(a, 96 - 14)) return false;
    unsigned any = 0;
    for (int i = 0; i < 10; i++) any |= a[i];
    if (!any) return false;
    memcpy(payload, a, 10);
    return true;
}
