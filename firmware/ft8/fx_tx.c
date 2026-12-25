/* SPDX-License-Identifier: GPL-3.0-or-later
 * The send: ft8_lib's encoder gives the tones, this makes GFSK samples at
 * the TX path's rate as they're pulled, so no slot-long buffer is held.
 * The frequency pulse is a rectangle of one symbol smoothed by a Gaussian of
 * bandwidth-time product BT (2 for FT8, 1 for FT4), tabled over three
 * symbols; the first and last eighth of a symbol ramp the amplitude. */
#include "sbflip.h"
#include "fx.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "ft8/constants.h"
#include "ft8/encode.h"
#include "ft8/message.h"
#include "fx_msg.h"

#define PI_F 3.14159265358979f

int fx_tx_prepare(struct fx_tx *t, enum fx_mode m, const char *text, float hz, uint32_t rate, uint32_t lead_ms)
{
    memset(t, 0, sizeof *t);
    ftx_message_t msg;
    ftx_message_init(&msg);
    if (fx_msg_encode(&msg, NULL, text) != FTX_MESSAGE_RC_OK) return -1;
    float T = m == FX_FT4 ? FT4_SYMBOL_PERIOD : FT8_SYMBOL_PERIOD;
    float bt = m == FX_FT4 ? 1.0f : 2.0f;
    if (m == FX_FT4) { ft4_encode(msg.payload, t->tones); t->nn = FT4_NN; }
    else             { ft8_encode(msg.payload, t->tones); t->nn = FT8_NN; }
    t->rate = rate;
    t->spb = T * (float)rate;
    t->lead = (uint32_t)((uint64_t)lead_ms * rate / 1000u);
    t->total = t->lead + (uint32_t)(t->spb * t->nn + 0.5f);
    t->f0 = hz;
    t->spacing = 1.0f / T;
    t->ramp = t->spb / 8.0f;
    const float k = PI_F * sqrtf(2.0f / logf(2.0f)) * bt;
    for (int i = 0; i <= 3 * FX_PULSE_PTS; i++) {
        float u = (float)i / FX_PULSE_PTS - 1.5f;            /* symbols from the pulse's centre */
        t->pulse[i] = 0.5f * (erff(k * (u + 0.5f)) - erff(k * (u - 0.5f)));
    }
    return 0;
}

void fx_tx_sideband(struct fx_tx *t, bool lsb)
{
    t->f0 = sbflip_hz(lsb, t->f0);
    if (lsb) t->spacing = -t->spacing;
}

static float pulse_at(const struct fx_tx *t, float u)    /* u in symbols from the centre */
{
    float x = (u + 1.5f) * FX_PULSE_PTS;
    if (x <= 0.0f || x >= 3.0f * FX_PULSE_PTS) return 0.0f;
    int i = (int)x;
    float f = x - (float)i;
    return t->pulse[i] + f * (t->pulse[i + 1] - t->pulse[i]);
}

uint32_t fx_tx_fill(struct fx_tx *t, float *out, uint32_t n)
{
    uint32_t w = 0;
    const float dphi = 2.0f * PI_F / (float)t->rate;
    while (w < n && t->pos < t->total) {
        if (t->pos < t->lead) { out[w++] = 0.0f; t->pos++; continue; }
        float s = (float)(t->pos - t->lead) + 0.5f;          /* samples into the signal */
        float u = s / t->spb;                                /* symbols */
        int j = (int)u;
        float dev = 0.0f;
        for (int q = j - 1; q <= j + 1; q++) {
            int qi = q < 0 ? 0 : (q >= t->nn ? t->nn - 1 : q);   /* the edge tones extend */
            dev += (float)t->tones[qi] * pulse_at(t, u - (float)q - 0.5f);
        }
        t->phase += dphi * (t->f0 + t->spacing * dev);
        if (t->phase > 2.0f * PI_F) t->phase -= 2.0f * PI_F;
        float env = 1.0f, end = t->spb * t->nn - s;
        if (s < t->ramp) env = 0.5f - 0.5f * cosf(PI_F * s / t->ramp);
        else if (end < t->ramp) env = 0.5f - 0.5f * cosf(PI_F * (end > 0 ? end : 0) / t->ramp);
        out[w++] = env * sinf(t->phase);
        t->pos++;
    }
    return w;
}

/* ---- the message text to its 77 bits ----
 * ft8_lib (9fec6ca) packs free text, CQ nnn and CQ abcd, but still hashes any
 * 3 to 11 character word as a call in a standard message ("TNX BOB 73" went
 * out as two hashes), and its type 4 packer can't hash the second call.
 * So the type is picked here as WSJT-X's pack77 does (lib/77bit/packjt77.f90,
 * GPLv3, read as the reference): a standard message (i3 1 or 2) takes only
 * standard calls with /P or /R at most, or a call in <> sent as its 22-bit
 * hash; type 4 (a nonstandard call, the other one in <> or CQ) is packed here
 * after pack77_4; anything else goes as free text, 13 characters at most. */

static const char C38[] = " 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ/";

static bool is_dig(char c) { return c >= '0' && c <= '9'; }
static bool is_let(char c) { return c >= 'A' && c <= 'Z'; }

/* up to 4 words of up to 13 characters; 5 when there are more */
static int words(const char *s, char w[4][14])
{
    int n = 0;
    while (*s) {
        while (*s == ' ') s++;
        if (!*s) break;
        if (n == 4) return 5;
        int k = 0;
        while (*s && *s != ' ') { if (k == 13) return 5; w[n][k++] = *s++; }
        w[n++][k] = 0;
    }
    return n;
}

static bool bracketed(const char *c) { size_t n = strlen(c); return n > 2 && c[0] == '<' && c[n - 1] == '>'; }
static void unbracket(char *d, const char *c) { size_t n = strlen(c) - 2; memcpy(d, c + 1, n); d[n] = 0; }

/* a call of 3 to 11 of the 38 characters, with a letter and a digit */
static bool any_call(const char *c)
{
    size_t n = strlen(c);
    bool d = false, l = false;
    if (n < 3 || n > 11) return false;
    for (size_t i = 0; i < n; i++) {
        if (c[i] == ' ' || !strchr(C38, c[i])) return false;
        d |= is_dig(c[i]); l |= is_let(c[i]);
    }
    return d && l;
}

/* a standard call, /P or /R at most */
static bool std_call(const char *c)
{
    int n = (int)strlen(c);
    if (n > 2 && c[n - 2] == '/' && (c[n - 1] == 'P' || c[n - 1] == 'R')) n -= 2;
    return pack_basecall(c, n) >= 0;
}

bool fx_msg_std_call(const char *c) { return std_call(c); }

/* CQ's modifier: 3 digits or 1 to 4 letters */
static bool cq_mod(const char *w)
{
    size_t n = strlen(w), d = 0, l = 0;
    for (size_t i = 0; i < n; i++) { d += is_dig(w[i]); l += is_let(w[i]); }
    return (n == 3 && d == 3) || (n >= 1 && n <= 4 && l == n);
}

/* a standard message's third field: none, a grid, a report, RRR, RR73 or 73 */
static bool std_extra(const char *x)
{
    if (!x[0] || !strcmp(x, "RRR") || !strcmp(x, "RR73") || !strcmp(x, "73")) return true;
    if (strlen(x) == 4 && x[0] >= 'A' && x[0] <= 'R' && x[1] >= 'A' && x[1] <= 'R' && is_dig(x[2]) && is_dig(x[3])) return true;
    if (x[0] == 'R') x++;
    if ((x[0] != '+' && x[0] != '-') || !is_dig(x[1]) || !is_dig(x[2]) || x[3]) return false;
    int dd = (x[1] - '0') * 10 + (x[2] - '0');
    return x[0] == '+' || dd <= 30;           /* -30 to +99: 35 + dd above the 4 tokens */
}

static bool std_word(const char *c, char *out, bool first)
{
    if (first && (!strcmp(c, "DE") || !strcmp(c, "QRZ") || !strcmp(c, "CQ") || !strncmp(c, "CQ ", 3))) { strcpy(out, c); return true; }
    if (bracketed(c)) { unbracket(out, c); return any_call(out); }
    strcpy(out, c);
    return std_call(c);
}

/* the 22-bit hash as ft8_lib's save_callsign makes it, saved when h is given */
static uint32_t hash22(const char *c, ftx_callsign_hash_interface_t *h)
{
    uint64_t n58 = 0;
    size_t i = 0;
    for (; c[i] && i < 11; i++) n58 = 38 * n58 + (uint64_t)(strchr(C38, c[i]) - C38);
    for (; i < 11; i++) n58 *= 38;
    uint32_t n22 = (uint32_t)((47055833459ull * n58) >> (64 - 22)) & 0x3FFFFFu;
    if (h) h->save_hash(c, n22);
    return n22;
}

uint32_t fx_msg_hash22(const char *c) { return hash22(c, NULL); }

/* type 4: 12-bit hash, 58-bit call, iflip, nrpt, icq, i3 = 4 (pack77_4) */
static bool type4(ftx_message_t *m, ftx_callsign_hash_interface_t *h, const char *to, const char *de, const char *x)
{
    char c12[14] = "", c58[14];
    int icq = !strcmp(to, "CQ"), iflip = 0, nrpt = 0;
    if (icq) {
        if (x[0] || strlen(de) <= 4 || bracketed(de)) return false;
        strcpy(c58, de);
    } else if (bracketed(to) && !bracketed(de)) { unbracket(c12, to); strcpy(c58, de); }
    else if (bracketed(de) && !bracketed(to)) { unbracket(c12, de); strcpy(c58, to); iflip = 1; }
    else return false;
    if (!any_call(c58) || (!icq && !any_call(c12))) return false;
    if (!icq) {
        if (!strcmp(x, "RRR")) nrpt = 1;
        else if (!strcmp(x, "RR73")) nrpt = 2;
        else if (!strcmp(x, "73")) nrpt = 3;
        else if (x[0]) return false;
    }
    uint64_t n58 = 0;
    for (size_t i = 0; c58[i]; i++) n58 = 38 * n58 + (uint64_t)(strchr(C38, c58[i]) - C38);
    hash22(c58, h);
    uint16_t n12 = icq ? 0 : (uint16_t)(hash22(c12, h) >> 10);
    uint8_t *p = m->payload;
    p[0] = (uint8_t)(n12 >> 4);
    p[1] = (uint8_t)(n12 << 4) | (uint8_t)(n58 >> 54);
    p[2] = (uint8_t)(n58 >> 46); p[3] = (uint8_t)(n58 >> 38); p[4] = (uint8_t)(n58 >> 30);
    p[5] = (uint8_t)(n58 >> 22); p[6] = (uint8_t)(n58 >> 14); p[7] = (uint8_t)(n58 >> 6);
    p[8] = (uint8_t)(n58 << 2) | (uint8_t)(iflip << 1) | (uint8_t)(nrpt >> 1);
    p[9] = (uint8_t)(nrpt << 7) | (uint8_t)(icq << 6) | (uint8_t)(4 << 3);
    return true;
}

ftx_message_rc_t fx_msg_encode(ftx_message_t *m, ftx_callsign_hash_interface_t *h, const char *text)
{
    char w[4][14], to[14], de[14], x[14] = "", a[14], b[14];
    ftx_message_init(m);
    int n = words(text, w), i;
    if (n >= 2 && n <= 4) {
        if (!strcmp(w[0], "CQ") && n >= 3 && cq_mod(w[1])) { snprintf(to, sizeof to, "CQ %s", w[1]); i = 2; }
        else { strcpy(to, w[0]); i = 1; }
        if (n - i == 1 || n - i == 2) {
            strcpy(de, w[i]);
            if (n - i == 2) strcpy(x, w[i + 1]);
            if (std_word(to, a, true) && std_word(de, b, false) && std_extra(x)
                && ftx_message_encode_std(m, h, a, b, x) == FTX_MESSAGE_RC_OK) return FTX_MESSAGE_RC_OK;
            ftx_message_init(m);
            if (i == 1 && type4(m, h, to, de, x)) return FTX_MESSAGE_RC_OK;
            ftx_message_init(m);
        }
    }
    return ftx_message_encode_free(m, text);
}
