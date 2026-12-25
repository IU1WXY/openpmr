/* SPDX-License-Identifier: GPL-3.0-or-later
 * test_fmdec: what an FM decoder (packet, DSC channel 70) hears while the FM squelch or the tone squelch is closed.
 * The FM demodulator with its squelch and tone squelch, the way its sound goes to the decoder and the speaker's
 * mute are cut out of the fork's audio_driver.c by the Makefile, the tap out of pmr171_dec_glue.c and the packet
 * send's channel check out of pmr171_aprs_glue.c, with the radio's own FM filters and the real decoders. A carrier
 * with packets on it in noise goes in as I and Q at 48 kHz.
 *   test_fmdec                    the tests
 *   test_fmdec --hour [seconds]   an hour of noise through both decoders: what they give and the time they take
 *   test_fmdec --iq FILE THRESHOLD FILTER [OUT]   I and Q (float, 48 kHz) to frames, one a line; FILTER 3 or 6 (kHz);
 *                                 OUT: the speaker's sound, 16 bits (for a PC program: THRESHOLD 0, the squelch open) */
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "decrx.h"

/* --- the fork's names, as its headers give them --- */
typedef float float32_t;
typedef unsigned long ulong_t;
#define ulong ulong_t
#define PI 3.14159265358979f
#define AUDIO_BLOCK_SIZE 32
#define AUDIO_SAMPLE_RATE 48000
#define FM_SUBAUDIBLE_GOERTZEL_WINDOW 400
#define FREQ_IQ_CONV_MODE_OFF 0
#define IQ_RX_NUM_TAPS 89
enum { FM_HIGH, FM_LOW, FM_CTR };
enum { DEMOD_FM = 1 };
#define FM_SQUELCH_DEFAULT 12
enum { PMR171_DEC_FM_OFF, PMR171_DEC_FM_DEEMPH, PMR171_DEC_FM_FLAT };       /* pmr171_dec_glue.h */
typedef struct { int a; float32_t b, sin, cos, r, buf[3]; } Goertzel;
typedef struct { uint16_t numStages; float32_t *pState, *pkCoeffs, *pvCoeffs; } arm_iir_lattice_instance_f32;
static struct { uint8_t iq_freq_mode, fm_sql_threshold; } ts;
static struct {
    struct { float sql_avg; bool squelched, carrier; float subaudible_tone_det_freq; bool subaudible_tone_detected; Goertzel goertzel[3]; } fm_conf;
} ads;
static struct { struct { float32_t i_buffer[AUDIO_BLOCK_SIZE], q_buffer[AUDIO_BLOCK_SIZE]; } iq_buf; float32_t a_buffer[2][AUDIO_BLOCK_SIZE]; } adb;
static arm_iir_lattice_instance_f32 IIR_Squelch_HPF;
static bool RadioManagement_FmDevIs5khz(void) { return true; }

/* CMSIS-DSP's lattice filter and scale, in plain C */
static void arm_iir_lattice_f32(const arm_iir_lattice_instance_f32 *S, const float32_t *in, float32_t *out, uint32_t n)
{
    float32_t *g = S->pState;
    for (uint32_t i = 0; i < n; i++) {
        float32_t f = in[i], acc = 0.0f;
        for (uint32_t k = 0; k < S->numStages; k++) {
            const float32_t gc = g[k + 1u];
            f -= S->pkCoeffs[k] * gc;
            g[k] = f * S->pkCoeffs[k] + gc;
            acc += g[k] * S->pvCoeffs[k];
        }
        g[S->numStages] = f;
        out[i] = acc + f * S->pvCoeffs[S->numStages];
    }
}
__attribute__((unused)) static void arm_copy_f32(const float32_t *in, float32_t *out, uint32_t n) { memcpy(out, in, n * sizeof *in); }
static void arm_scale_f32(const float32_t *in, float32_t k, float32_t *out, uint32_t n) { for (uint32_t i = 0; i < n; i++) out[i] = in[i] * k; }

#include GOERTZEL          /* audio_filter.c: the tone detector */
#include COEFFS            /* the squelch's high pass, the FM filters */

static struct decrx_ring R;
static struct decrx D;
static volatile bool tap_on, tap_fm;
static volatile uint32_t tap_rate, seen_ssb, seen_fm;
static uint8_t open_mode;
static uint32_t air_blocks;                             /* since the start: the clock */
static uint32_t HAL_GetTick(void) { return (uint32_t)((uint64_t)air_blocks * AUDIO_BLOCK_SIZE * 1000u / AUDIO_SAMPLE_RATE); }
#include TAP               /* pmr171_dec_glue.c: the tap, the packet decoder's lock */
#include BUSY              /* pmr171_aprs_glue.c: env_busy */
#include DEMOD             /* audio_driver.c: the FM demodulator */

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* --- the receive chain, one block --- */
static const float *rx_filter = iq_rx_am_3k6_coeffs;    /* the radio's default FM filter */
static float fir_i[IQ_RX_NUM_TAPS - 1 + AUDIO_BLOCK_SIZE], fir_q[IQ_RX_NUM_TAPS - 1 + AUDIO_BLOCK_SIZE];
static void fir(float *z, float *x)
{
    memcpy(z + IQ_RX_NUM_TAPS - 1, x, AUDIO_BLOCK_SIZE * sizeof *x);
    memset(x, 0, AUDIO_BLOCK_SIZE * sizeof *x);
    for (int k = 0; k < IQ_RX_NUM_TAPS; k++)
        for (int i = 0; i < AUDIO_BLOCK_SIZE; i++) x[i] += rx_filter[k] * z[i + k];
    memmove(z, z + AUDIO_BLOCK_SIZE, (IQ_RX_NUM_TAPS - 1) * sizeof *z);
}
static float32_t sql_state[16];
static bool ref_shut;                       /* the squelch as its rule has it */
static void rx_init(uint8_t threshold, float tone)
{
    memset(&ads, 0, sizeof ads);
    memset(&fm_data, 0, sizeof fm_data);
    memset(sql_state, 0, sizeof sql_state);
    memset(fir_i, 0, sizeof fir_i);
    memset(fir_q, 0, sizeof fir_q);
    ts.iq_freq_mode = 1;
    ts.fm_sql_threshold = threshold;
    ads.fm_conf.squelched = ref_shut = true;
    IIR_Squelch_HPF = IIR_15k_hpf;
    IIR_Squelch_HPF.pState = sql_state;
    ads.fm_conf.subaudible_tone_det_freq = tone;
    const float off[3] = { 1.04f, 0.95f, 1.0f };        /* audio_management.c, FM_GOERTZEL_HIGH and _LOW */
    for (int k = 0; tone > 0.0f && k < 3; k++)
        AudioFilter_CalcGoertzel(&ads.fm_conf.goertzel[k], tone, FM_SUBAUDIBLE_GOERTZEL_WINDOW * AUDIO_BLOCK_SIZE, off[k], 48000.0f);
}
/* adb.iq_buf in, the speaker's sound out (before the volume), the decoder's into the tap */
static void rx_block(float *spk)
{
    const int blockSize = AUDIO_BLOCK_SIZE;
    const bool external_mute = false;
    bool signal_active = true;
    float32_t *fm_dec = NULL;
    bool fm_dec_flat = false;
    fir(fir_i, adb.iq_buf.i_buffer);
    fir(fir_q, adb.iq_buf.q_buffer);
    switch (DEMOD_FM) {
#include CASEFM            /* audio_driver.c: the FM case of the receive's switch, with its break */
    }
#include FMTAP             /* audio_driver.c: the scale and the tap */
#include MUTE              /* audio_driver.c: do_mute_output */
    (void)fm_dec;
    (void)fm_dec_flat;
    for (int i = 0; i < blockSize; i++) spk[i] = do_mute_output ? 0.0f : adb.a_buffer[1][i];
}

/* --- the main loop: as Pmr171Dec_Tick, a pass every 8 blocks (5 ms) --- */
static double feed_s;
static double cpu(void) { return (double)clock() / CLOCKS_PER_SEC; }
static double dec_sq;           /* the decoder's sound: its squares summed */
static void tick(void)
{
    static float blk[256];
    const double t0 = cpu();
    for (uint32_t total = 0, got; total < 1024u && (got = decrx_ring_pop(&R, blk, 256u)) > 0; total += got) {
        for (uint32_t i = 0; i < got; i++) dec_sq += (double)(blk[i] * blk[i]);
        decrx_feed(&D, blk, got);
    }
    feed_s += cpu() - t0;
    dec_lock(HAL_GetTick());
}
static void dec_set(uint8_t mode)       /* 0: no decoder on */
{
    tap_on = false;
    open_mode = mode;
    if (!mode) return;
    if (!decrx_open(&D, mode, AUDIO_SAMPLE_RATE, NULL, NULL)) { CHECK(false, "decoder %u doesn't open", mode); return; }
    decrx_ring_init(&R);
    tap_fm = mode == DECRX_DSC_VHF || mode == DECRX_APRS;
    tap_rate = AUDIO_SAMPLE_RATE;
    dec_sq = 0.0;
    tap_on = true;
}

/* --- the air: noise all the time, a carrier with packets on it --- */
static uint64_t rng;
static float unif(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return ((float)(uint32_t)(rng >> 40) + 0.5f) * (1.0f / 16777216.0f); }
static float phase, tone_ph;
/* one block: audio x (NULL: none) at dev Hz, the carrier cnr dB over the noise in 10 kHz (cnr -99: no carrier) */
static void air(const float *x, float dev, float cnr, float tone)
{
    const float amp = cnr <= -99.0f ? 0.0f : sqrtf(2.0f * 10000.0f / 48000.0f * powf(10.0f, cnr / 10.0f));
    for (int i = 0; i < AUDIO_BLOCK_SIZE; i++) {
        float f = x ? dev * x[i] : 0.0f;
        if (tone > 0.0f) { tone_ph = fmodf(tone_ph + 6.2831853f * tone / 48000.0f, 6.2831853f); f += 600.0f * sinf(tone_ph); }
        phase = fmodf(phase + 6.2831853f * f / 48000.0f, 6.2831853f);
        const float r = sqrtf(-2.0f * logf(unif())), a = 6.2831853f * unif();
        adb.iq_buf.i_buffer[i] = amp * cosf(phase) + r * cosf(a);
        adb.iq_buf.q_buffer[i] = amp * sinf(phase) + r * sinf(a);
    }
}

struct got {
    int right, other;           /* frames as sent (once each), all else a decoder gave */
    uint64_t spk;               /* the speaker's sound, hashed to the bit */
    uint64_t gate;              /* the squelch and the tone detector, block by block, hashed */
    double spk_sq;              /* the speaker's sound: its squares summed */
    unsigned leaks;             /* blocks with sound at the speaker while the squelch or the tone squelch is closed */
    unsigned open, blocks, busy;    /* blocks with the squelch open, all, env_busy on */
    unsigned sql_wrong, missed; /* blocks with the squelch not as its rule has it; with it on and open, and env_busy off */
    unsigned on_air, on_busy;   /* blocks from 150 ms after a carrier's start to its end; env_busy on in them */
    unsigned run, busy_run;     /* env_busy on without a break, in blocks: now, the longest */
    double open_ms;             /* the carrier's start to the squelch opening, the longest; 0: never opened */
    float dec_rms;              /* the decoder's sound */
};
static void hash(uint64_t *h, const void *p, size_t n) { for (const uint8_t *b = p; n--; b++) *h = (*h ^ *b) * 0x100000001B3ull; }
static struct got G;
static float carrier_ms;        /* since the carrier came up, below 0: none */
static void step(float *spk)
{
    const bool was_shut = ads.fm_conf.squelched, tone_shut = ads.fm_conf.subaudible_tone_det_freq > 0.0f && !ads.fm_conf.subaudible_tone_detected;
    rx_block(spk);
    const bool shut = ads.fm_conf.squelched, busy = env_busy();
    G.blocks++;
    G.open += !shut;
    G.busy += busy;
    G.missed += ts.fm_sql_threshold != 0u && !shut && !busy;
    G.run = busy ? G.run + 1u : 0u;
    if (G.run > G.busy_run) G.busy_run = G.run;
    if (carrier_ms >= 150.0f) { G.on_air++; G.on_busy += busy; }
    if (fm_data.count == 0u) {              /* the squelch looked: 1 to 18 as UHSDR has them, 19 and 20 open where 18 does */
        const float level = 22.0f - fminf(fminf(ads.fm_conf.sql_avg, 0.175f) * 172.0f, 24.0f);
        const int t = ts.fm_sql_threshold;
        if (t == 0) ref_shut = false;
        else if (ref_shut) ref_shut = level < (float)(t > 18 ? 21 : t + 3);
        else ref_shut = level < (float)(t > 3 ? t - 3 : t);
    }
    G.sql_wrong += shut != ref_shut;
    if (was_shut && !shut && carrier_ms >= 0.0f && (double)carrier_ms > G.open_ms) G.open_ms = (double)carrier_ms;
    double sq = 0.0;
    for (int i = 0; i < AUDIO_BLOCK_SIZE; i++) sq += (double)(spk[i] * spk[i]);
    G.spk_sq += sq;
    if (ts.fm_sql_threshold && (shut || tone_shut) && sq > 0.0) G.leaks++;
    hash(&G.spk, spk, AUDIO_BLOCK_SIZE * sizeof *spk);
    const uint8_t gate[2] = { shut, ads.fm_conf.subaudible_tone_detected };
    hash(&G.gate, gate, sizeof gate);
    if (carrier_ms >= 0.0f) carrier_ms += 1000.0f * AUDIO_BLOCK_SIZE / 48000.0f;
    air_blocks++;
    if (tap_on && G.blocks % 8u == 0u) tick();
}
static void quiet(int blocks) { float spk[AUDIO_BLOCK_SIZE]; carrier_ms = -1.0f; while (blocks--) { air(NULL, 0.0f, -99.0f, 0.0f); step(spk); } }

static bool sent_flat;          /* packets() sends both tones alike, as a radio's data jack does; else with pre-emphasis */
/* n packets, each after a second with no carrier; flags: the preamble (15: 100 ms); tone: a CTCSS tone sent with them */
static struct got packets(uint8_t mode, int n, float cnr, unsigned flags, uint8_t threshold, float want_tone, float tone, uint64_t seed)
{
    static struct ax25_frame f;
    static struct afsk_mod m;
    static uint8_t lv[(HDLC_TX_BITS(AX25_FRAME_MAX, 40, 4) + 7u) / 8u];
    struct afsk_cfg c;
    float x[AUDIO_BLOCK_SIZE], spk[AUDIO_BLOCK_SIZE];
    memset(&G, 0, sizeof G);
    G.spk = G.gate = 0xCBF29CE484222325ull;
    rng = seed;
    phase = tone_ph = 0.0f;
    rx_init(threshold, want_tone);
    air_blocks += 75u;                                  /* 50 ms: a lock held since the last run is let go */
    dec_set(mode);
    afsk_cfg_bell202(&c, 48000.0f);
    afsk_mod_init(&m, &c, 1.0f);
    if (!sent_flat) afsk_mod_twist(&m, 1200.0f / 2200.0f, 1.0f);    /* pre-emphasis, as an FM radio sends it */
    quiet(1500);
    for (int i = 0; i < n; i++) {
        char info[48];
        uint8_t fb[AX25_FRAME_MAX];
        snprintf(info, sizeof info, "!4903.50N/07201.75W-Test %06d", i);
        CHECK(ax25_ui(&f, "APZ171", "N0CALL-9", "WIDE1-1,WIDE2-1", (const uint8_t *)info, strlen(info)), "ui");
        const size_t len = ax25_encode(&f, fb, sizeof fb);
        afsk_mod_start(&m, lv, hdlc_tx_build(fb, len, flags, 2, lv, sizeof lv * 8u));
        carrier_ms = 0.0f;
        for (size_t k; (k = afsk_mod_render(&m, x, AUDIO_BLOCK_SIZE)) > 0;) {
            while (k < AUDIO_BLOCK_SIZE) x[k++] = 0.0f;
            air(x, 3000.0f, cnr, tone);
            step(spk);
        }
        quiet(1500);
        bool right = false;
        for (const struct decrx_rec *r; mode && (r = decrx_peek(&D)) != NULL; decrx_pop(&D)) {
            if (r->decoder == DECRX_DEC_PACKET && r->len == 2u + len && memcmp(r->b + 2, fb, len) == 0 && !right) right = true;
            else G.other++;
        }
        G.right += right;
    }
    G.dec_rms = G.blocks && mode ? (float)sqrt(dec_sq / ((double)G.blocks * AUDIO_BLOCK_SIZE)) : 0.0f;
    if (mode) CHECK(R.overruns == 0u, "the ring overran: %u", (unsigned)R.overruns);
    dec_set(0);
    return G;
}

/* n DSC all-ships safety calls (channel 16), each after a second with no carrier, sent with pre-emphasis: how many a decoder gives */
static struct got dsc_calls(int n, float cnr, uint8_t threshold, uint64_t seed)
{
    static uint8_t bits[2048];
    float x[AUDIO_BLOCK_SIZE], spk[AUDIO_BLOCK_SIZE];
    memset(&G, 0, sizeof G);
    rng = seed;
    phase = tone_ph = 0.0f;
    rx_init(threshold, 0.0f);
    dec_set(DECRX_DSC_VHF);
    for (int id = 0; id < n; id++) {
        uint8_t c[17] = { DSC_ALL_SHIPS, DSC_ALL_SHIPS, DSC_CAT_SAFETY, 31, 60, 12, (uint8_t)(id % 100), 50, 100, 126, 90, 0, 16, DSC_EOS, 0, DSC_EOS, DSC_EOS };
        int nb = 0;
        c[14] = c[0];                       /* the check character: the format once, then all to the end */
        for (int i = 2; i < 14; i++) c[14] ^= c[i];
        for (; nb < 20; nb++) bits[nb] = !(nb & 1);     /* the dots */
        for (int s = 0; s < 17 + 2 * 17; s++) {         /* each character twice, five apart, after the phasing */
            const int k = (s - 12) / 2;
            const uint16_t w = dsc_word(s & 1 ? (s <= 15 ? (uint8_t)(111 - (s - 1) / 2) : c[(s - 17) / 2]) : s <= 10 ? 125u : k < 17 ? c[k] : 127u);
            for (int b = 9; b >= 0; b--) bits[nb++] = w >> b & 1;
        }
        const int total = nb * 40;                      /* 1200 baud */
        double ph = 0.0;
        carrier_ms = 0.0f;
        for (int at = 0; at < total;) {
            for (int i = 0; i < AUDIO_BLOCK_SIZE; i++, at++) {
                const bool one = at < total && bits[at / 40];
                ph += 6.283185307179586 * (one ? 1300.0 : 2100.0) / 48000.0;
                x[i] = (float)sin(ph) * (one ? 1300.0f / 2100.0f : 1.0f);
            }
            air(x, 3000.0f, cnr, 0.0f);
            step(spk);
        }
        quiet(1500);
        bool right = false;
        for (const struct decrx_rec *r; (r = decrx_peek(&D)) != NULL; decrx_pop(&D)) {
            char want[11], line[DECRX_DSC_TEXT + 1];
            snprintf(want, sizeof want, "316012%02d", id % 100);
            memcpy(line, r->b + 1, r->b[0]);
            line[r->b[0]] = 0;
            if (r->kind == DECRX_K_DSC_CALL && strstr(line, want) && !right) right = true;
            else G.other++;
        }
        G.right += right;
    }
    CHECK(R.overruns == 0u, "the ring overran: %u", (unsigned)R.overruns);
    dec_set(0);
    return G;
}

/* no decoder on: noise, a bare carrier for 3 s, noise */
static void carrier(uint8_t threshold, float cnr, uint64_t seed, struct got *before, struct got *on, struct got *after)
{
    float spk[AUDIO_BLOCK_SIZE];
    dec_set(0);
    rng = seed;
    phase = tone_ph = 0.0f;
    rx_init(threshold, 0.0f);
    memset(&G, 0, sizeof G);
    quiet(3000);                            /* the average starts at no noise at all: a low squelch opens on it for a moment */
    G.open = G.busy = 0u;
    quiet(1500);
    *before = G;
    memset(&G, 0, sizeof G);
    carrier_ms = 0.0f;
    for (int b = 0; b < 4500; b++) { air(NULL, 0.0f, cnr, 0.0f); step(spk); }
    *on = G;
    quiet(1500);
    memset(&G, 0, sizeof G);
    quiet(1500);
    *after = G;
}

/* noise with no carrier, the squelch at its default: what the decoder gives */
static int hiss(uint8_t mode, unsigned seconds, uint64_t seed, double *ns)
{
    memset(&G, 0, sizeof G);
    rng = seed;
    rx_init(12, 0.0f);
    dec_set(mode);
    feed_s = 0.0;
    int out = 0;
    for (unsigned s = 0; s < seconds; s++) {
        quiet(1500);
        for (; decrx_peek(&D); decrx_pop(&D)) out++;
    }
    CHECK(R.overruns == 0u, "the ring overran: %u", (unsigned)R.overruns);
    CHECK(G.leaks == 0u && G.spk_sq == 0.0, "noise at the speaker with the squelch closed: %u blocks", G.leaks);
    /* the packet decoder locks onto noise for moments: a beacon waits them out (it gives up its turn after 10 s) */
    CHECK(mode == DECRX_APRS ? G.busy < G.blocks / 8u && G.busy_run < 300u : G.busy == 0u, "env_busy in noise: %u of %u blocks, %u in a row", G.busy, G.blocks, G.busy_run);
    if (mode == DECRX_APRS) printf("  env_busy in noise, packet decoder on: %.1f %% of the time, %.0f ms at the longest\n", 100.0 * G.busy / G.blocks, G.busy_run / 1.5);
    if (ns) *ns = 1e9 * feed_s / (48000.0 * seconds);
    dec_set(0);
    return out;
}
/* the decoder on silence (what it got from a closed squelch before): its time a sample */
static double silence_ns(uint8_t mode, unsigned seconds)
{
    static const float z[AUDIO_BLOCK_SIZE];
    dec_set(mode);
    feed_s = 0.0;
    for (unsigned b = 0; b < seconds * 1500u; b++) { Pmr171Dec_AudioTap(z, AUDIO_BLOCK_SIZE, AUDIO_SAMPLE_RATE, 1u); if (b % 8u == 7u) tick(); }
    dec_set(0);
    return 1e9 * feed_s / (48000.0 * seconds);
}
static int hour(unsigned seconds)
{
    static const struct { const char *name; uint8_t mode; } M[] = { { "packet", DECRX_APRS }, { "DSC channel 70", DECRX_DSC_VHF } };
    for (int i = 0; i < 2; i++) {
        double ns;
        const double quiet_ns = silence_ns(M[i].mode, 60);
        const int out = hiss(M[i].mode, seconds, 0x9E3779B97F4A7C15ull + (uint64_t)i, &ns);
        printf("%s: %u s of noise with the squelch closed: %d given; %.1f ns a sample on this computer, %.1f on silence\n", M[i].name, seconds, out, ns, quiet_ns);
        CHECK(out == 0, "%s: %d from noise", M[i].name, out);
    }
    return fails != 0;
}

static int iq_file(const char *path, uint8_t threshold, int khz, const char *out)
{
    FILE *f = fopen(path, "rb"), *o = out ? fopen(out, "wb") : NULL;
    if (!f || (out && !o)) { perror(path); return 2; }
    rx_filter = khz == 6 ? iq_rx_am_6k_coeffs : iq_rx_am_3k6_coeffs;
    memset(&G, 0, sizeof G);
    rx_init(threshold, 0.0f);
    dec_set(DECRX_APRS);
    float x[2 * AUDIO_BLOCK_SIZE], spk[AUDIO_BLOCK_SIZE];
    carrier_ms = -1.0f;
    while (fread(x, sizeof x, 1, f) == 1) {
        for (int i = 0; i < AUDIO_BLOCK_SIZE; i++) { adb.iq_buf.i_buffer[i] = x[2 * i]; adb.iq_buf.q_buffer[i] = x[2 * i + 1]; }
        step(spk);
        for (int i = 0; o && i < AUDIO_BLOCK_SIZE; i++) {
            const float v = spk[i] * 4.0f;
            const int16_t s = v > 32767.0f ? 32767 : v < -32768.0f ? -32768 : (int16_t)v;
            fwrite(&s, 2, 1, o);
        }
        for (const struct decrx_rec *r; (r = decrx_peek(&D)) != NULL; decrx_pop(&D)) {
            static struct ax25_frame a;
            char line[600];
            if (r->decoder == DECRX_DEC_PACKET && ax25_decode(r->b + 2, r->len - 2u, &a)) { decrx_aprs_line(&a, line, sizeof line); puts(line); }
        }
    }
    fprintf(stderr, "squelch open %.1f %% of the time\n", 100.0 * G.open / (G.blocks ? G.blocks : 1u));
    fclose(f);
    if (o) fclose(o);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "--hour")) return hour(argc > 2 ? (unsigned)atoi(argv[2]) : 3600u);
    if (argc > 4 && !strcmp(argv[1], "--iq")) return iq_file(argv[2], (uint8_t)atoi(argv[3]), atoi(argv[4]), argc > 5 ? argv[5] : NULL);
    const uint64_t S = 0x9E3779B97F4A7C15ull;
    enum { N = 20 };

    /* packets too weak to open the squelch: at its default, 12, with the 6 kHz filter; at 20 with the default filter */
    static const struct { const char *name; const float *filter; float cnr; uint8_t thr; int least; } U[] = {
        { "6 kHz filter, squelch 12, 9 dB", iq_rx_am_6k_coeffs, 9.0f, 12, 13 },
        { "3.6 kHz filter, squelch 20, 12 dB", iq_rx_am_3k6_coeffs, 12.0f, 20, 17 },
        { "6 kHz filter, squelch 12, 6 dB", iq_rx_am_6k_coeffs, 6.0f, 12, 0 } };    /* too weak to decode, but on the air */
    struct got g;
    for (size_t i = 0; i < sizeof U / sizeof U[0]; i++) {
        rx_filter = U[i].filter;
        g = packets(DECRX_APRS, N, U[i].cnr, 24, U[i].thr, 0.0f, 0.0f, S);
        printf("  under the squelch, %s: %d of %d\n", U[i].name, g.right, N);
        CHECK(g.open == 0u && g.sql_wrong == 0u, "%s: the squelch opened: %u blocks", U[i].name, g.open);
        CHECK(g.on_air > 0u && g.on_busy == g.on_air, "%s: env_busy on for %u of the packets' %u blocks", U[i].name, g.on_busy, g.on_air);
        CHECK(g.right >= U[i].least && g.other == 0, "%s: %d of %d, %d wrong or twice", U[i].name, g.right, N, g.other);
        CHECK(g.spk_sq == 0.0, "%s: the speaker isn't silent with the squelch closed", U[i].name);
    }
    rx_filter = iq_rx_am_3k6_coeffs;

    /* one that opens it (its noise averaged and looked at every 200 blocks, 133 ms), with a 100 ms preamble */
    g = packets(DECRX_APRS, N, 30.0f, 15, 12, 0.0f, 0.0f, S);
    printf("  opens the squelch, 100 ms preamble: %d of %d, it opens up to %.0f ms after the carrier\n", g.right, N, g.open_ms);
    CHECK(g.open > 0u && g.missed == 0u && g.on_busy == g.on_air, "the squelch never opened, or env_busy missed it: %u, %u, %u of %u", g.open, g.missed, g.on_busy, g.on_air);
    CHECK(g.right == N && g.other == 0, "a 100 ms preamble: %d of %d, %d wrong or twice", g.right, N, g.other);
    CHECK(g.spk_sq > 0.0 && g.leaks == 0u, "the speaker: sound %g, %u blocks through a closed squelch", g.spk_sq, g.leaks);

    /* the tone squelch, 100 Hz: a packet with no tone is heard by the decoder only, one with it by the speaker too */
    g = packets(DECRX_APRS, N, 30.0f, 15, 12, 100.0f, 0.0f, S);
    printf("  tone squelch, no tone sent: %d of %d\n", g.right, N);
    CHECK(g.right == N && g.other == 0, "tone squelch, no tone: %d of %d, %d wrong or twice", g.right, N, g.other);
    CHECK(g.leaks == 0u, "the speaker isn't silent with the tone squelch closed: %u blocks", g.leaks);
    g = packets(DECRX_APRS, N, 30.0f, 60, 12, 100.0f, 100.0f, S);
    printf("  tone squelch, its tone sent: %d of %d\n", g.right, N);
    CHECK(g.right == N && g.spk_sq > 0.0, "tone squelch, its tone: %d of %d, sound %g", g.right, N, g.spk_sq);

    /* aprs-flat: packets near the decoder's limit, from before the de-emphasis (after it: 23 and 55 of these 100) */
    static const struct { const char *name; bool flat; float cnr; int least; } W[] = { { "sent flat, 8 dB", true, 8.0f, 60 }, { "sent with pre-emphasis, 9 dB", false, 9.0f, 70 } };
    for (size_t i = 0; i < sizeof W / sizeof W[0]; i++) {
        sent_flat = W[i].flat;
        g = packets(DECRX_APRS, 100, W[i].cnr, 45, 12, 0.0f, 0.0f, S + 77u);
        printf("  %s: %d of 100\n", W[i].name, g.right);
        CHECK(g.right >= W[i].least && g.other == 0, "%s: %d of 100, %d wrong or twice", W[i].name, g.right, g.other);
        CHECK(g.missed == 0u && g.on_busy == g.on_air, "%s: env_busy on for %u of the packets' %u blocks", W[i].name, g.on_busy, g.on_air);
    }
    sent_flat = false;
    dec_set(DECRX_DSC_VHF);                 /* DSC gains nothing from it: the sound it had */
    CHECK(Pmr171Dec_FmOn() == PMR171_DEC_FM_DEEMPH, "DSC's sound: %u", Pmr171Dec_FmOn());
    dec_set(0);
    CHECK(Pmr171Dec_FmOn() == PMR171_DEC_FM_OFF, "no decoder on, and a sound for one: %u", Pmr171Dec_FmOn());

    /* the packet decoder's lock: held 43 ms past its last pass, none with another decoder or none on */
    rx_init(12, 0.0f);
    dec_set(DECRX_APRS);
    D.u.pkt.m.s[0].dcd = 1.0f;
    dec_lock(HAL_GetTick());
    CHECK(env_busy(), "locked, and env_busy off");
    D.u.pkt.m.s[0].dcd = 0.0f;
    air_blocks += 60u;                      /* 40 ms */
    dec_lock(HAL_GetTick());
    CHECK(env_busy(), "the lock isn't held 40 ms");
    air_blocks += 30u;
    CHECK(!env_busy(), "the lock is held 60 ms");
    dec_lock(HAL_GetTick());
    CHECK(!lock_held, "the hold isn't let go");
    D.u.pkt.m.s[0].dcd = 1.0f;
    tap_on = false;
    CHECK(!env_busy(), "locked with the decoder's sound off");
    dec_set(0);
    CHECK(!env_busy(), "locked with no decoder on");

    /* DSC calls under the squelch (before aprs-squelch: none at any level) */
    static const struct { float cnr; int least; uint64_t seed; } Q[] = { { 8.0f, 75, 0xABCDEF987ull }, { 10.0f, 99, 0xABCDEF989ull } };
    for (size_t i = 0; i < sizeof Q / sizeof Q[0]; i++) {
        g = dsc_calls(100, Q[i].cnr, 12, Q[i].seed);
        printf("  DSC, squelch 12, %.0f dB: %d of 100\n", (double)Q[i].cnr, g.right);
        CHECK(g.right >= Q[i].least && g.other == 0, "DSC, %.0f dB: %d of 100, %d wrong or twice", (double)Q[i].cnr, g.right, g.other);
        CHECK(g.missed == 0u && g.sql_wrong == 0u, "DSC, %.0f dB: env_busy or the squelch", (double)Q[i].cnr);
    }

    /* squelch-top: every setting opens on a full-quieting carrier and shuts after it, by its rule; the check before a
     * send sees the carrier at every setting, off too, and says the channel is clear without one */
    for (uint8_t thr = 0; thr <= 20; thr++) for (int f = 0; f < 2; f++) {
        struct got b, on, z;
        rx_filter = f ? iq_rx_am_6k_coeffs : iq_rx_am_3k6_coeffs;
        carrier(thr, 30.0f, S + thr, &b, &on, &z);
        CHECK(on.open > 3000u && (thr == 0u || (b.open == 0u && z.open == 0u)), "squelch %u: open for %u blocks of noise, %u of 4500 of the carrier, %u after it", thr, b.open, on.open, z.open);
        CHECK(b.sql_wrong + on.sql_wrong + z.sql_wrong == 0u, "squelch %u: not by its rule", thr);
        CHECK(on.busy > 3000u && on.run == on.busy, "squelch %u: env_busy on for %u of 4500 blocks of a carrier, %u at its end", thr, on.busy, on.run);
        CHECK(b.missed + on.missed + z.missed == 0u, "squelch %u: open, and env_busy off", thr);
        CHECK(b.busy == 0u && z.busy == 0u, "squelch %u: env_busy on in noise: %u, %u", thr, b.busy, z.busy);
    }
    rx_filter = iq_rx_am_3k6_coeffs;

    /* a decoder on changes nothing else: the speaker's sound, the squelch and the tone detector, to the bit. env_busy
     * asks the packet decoder: never less than without it */
    static const struct { const char *name; float cnr, want, tone; uint8_t thr; } C[] = {
        { "weak", 11.0f, 0.0f, 0.0f, 12 }, { "strong", 30.0f, 0.0f, 0.0f, 12 }, { "near the threshold", 15.0f, 0.0f, 0.0f, 12 },
        { "tone wanted, none", 30.0f, 100.0f, 0.0f, 12 }, { "tone wanted, sent", 30.0f, 100.0f, 100.0f, 12 }, { "squelch off", 11.0f, 0.0f, 0.0f, 0 } };
    for (size_t i = 0; i < sizeof C / sizeof C[0]; i++) {
        const struct got off = packets(0, 6, C[i].cnr, 40, C[i].thr, C[i].want, C[i].tone, S + i);
        const struct got on = packets(DECRX_APRS, 6, C[i].cnr, 40, C[i].thr, C[i].want, C[i].tone, S + i);
        const struct got dsc = packets(DECRX_DSC_VHF, 6, C[i].cnr, 40, C[i].thr, C[i].want, C[i].tone, S + i);
        CHECK(off.spk == on.spk && off.spk == dsc.spk, "%s: the speaker's sound isn't the same with a decoder on", C[i].name);
        CHECK(off.gate == on.gate && off.gate == dsc.gate, "%s: the squelch or the tone detector isn't the same with a decoder on", C[i].name);
        CHECK(!off.missed && !on.missed && !dsc.missed, "%s: the squelch open, and env_busy off", C[i].name);
        CHECK(dsc.busy == off.busy && on.busy >= off.busy && on.on_busy == on.on_air, "%s: env_busy on for %u blocks with no decoder, %u DSC, %u packet; %u of %u on the air",
              C[i].name, off.busy, dsc.busy, on.busy, on.on_busy, on.on_air);
        CHECK(on.dec_rms > 1.0f && dsc.dec_rms > 1.0f, "%s: a decoder got silence: %g %g", C[i].name, (double)on.dec_rms, (double)dsc.dec_rms);
        CHECK(dsc.other == 0, "%s: %d DSC calls from packets", C[i].name, dsc.other);
    }

    /* with none on, or one on another mode's sound, nothing is copied */
    dec_set(0);
    decrx_ring_init(&R);
    rx_init(12, 0.0f);
    quiet(100);
    CHECK(R.head == 0u, "no decoder on, and %u samples copied", (unsigned)R.head);

    /* noise all the time gives nothing (an hour of it: --hour) */
    const int a = hiss(DECRX_APRS, 240, S, NULL), d = hiss(DECRX_DSC_VHF, 240, S + 1u, NULL);
    printf("  4 minutes of noise each: %d packets, %d DSC calls\n", a, d);
    CHECK(a == 0 && d == 0, "from noise: %d packets, %d DSC calls", a, d);

    printf("fmdec: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
