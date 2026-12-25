/* SPDX-License-Identifier: GPL-3.0-or-later
 * freedv-first-frame: FreeDV's coder and decoder only ever get samples somebody put there.
 *  1. FreeDv_HandleFreeDv and its caller (cut out of freedv_uhsdr.c and ui_driver.c) on the radio's own ring buffer:
 *     an over's frames are the speech since the key-up, in order, none left out; the frames received after a mode
 *     change are what was received since. The stack is painted before each pass, so a frame left unfilled shows.
 *  2. the codec itself, 1600 and 700D: the same signal gives the same sound whatever its memory held as it opened.
 */
#define _GNU_SOURCE
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include "uhsdr_board.h"
#include "rb.h"
#include "freedv_api.h"
#include "pmr171_fdv_cb.h"

static int fails, checks;
#define CHECK(x, ...) do { checks++; if (!(x)) { printf("FAIL %s:%d  %s: ", __FILE__, __LINE__, #x); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

#define PAINT 0xA5
#define PAINTED ((int16_t)0xA5A5)
static __attribute__((noinline)) void paint(int c)
{
    volatile uint8_t b[96 * 1024];
    for (size_t i = 0; i < sizeof b; i++) b[i] = (uint8_t)c;
}

/* ---- 1: the main loop's side ---------------------------------------------- */
struct stub_ts ts;
struct stub_dwt stub_dwt;
static struct { int af_disabled; } ads;
struct freedv *f_FREEDV;
static int Pmr171Fdv_Ready(void) { return 1; }
enum { FDV_TAIL_OFF, FDV_TAIL_CODE, FDV_TAIL_SEND };          /* the over's end: test_fdvtail */
static volatile uint8_t fdv_tail;

typedef struct { int16_t real, imag; } COMP_int16_t;            /* as freedv_uhsdr.h */
typedef COMP_int16_t fdv_iq_rb_item_t;
typedef int16_t fdv_audio_rb_item_t, fdv_demod_rb_item_t;
#define FRAME 1280
static union { fdv_demod_rb_item_t demod[FRAME * 3 + 32]; fdv_iq_rb_item_t iq[FRAME * 2 + 32]; float nr[4 * 256 * 2]; } mmb;
static fdv_audio_rb_item_t audio_mem[FRAME * 2 + 32];
static RingBuffer_DefineExtMem(fdv_demod_rb, FRAME * 3 + 32, mmb.demod)
static RingBuffer_DefineExtMem(fdv_iq_rb, FRAME * 2 + 32, mmb.iq)
static RingBuffer_DefineExtMem(fdv_audio_rb, FRAME * 2 + 32, audio_mem)

static int ns, nin;                                             /* speech and signal a frame: the same in both modes */
#define LOG 40000
static int16_t coded[LOG], heard[LOG];
static int n_coded, n_heard;
static void shim_tx(COMP *o, const int16_t *in)
{
    if (n_coded + ns <= LOG) { memcpy(coded + n_coded, in, (size_t)ns * 2); n_coded += ns; }
    for (int i = 0; i < ns; i++) o[i] = (COMP){ 1, 1 };
}
static int shim_rx(int16_t *o, const int16_t *in)
{
    if (n_heard + nin <= LOG) { memcpy(heard + n_heard, in, (size_t)nin * 2); n_heard += nin; }
    memset(o, 0, (size_t)nin * 2);
    return nin;
}
#define freedv_get_n_speech_samples(f) (ns)
#define freedv_get_n_nom_modem_samples(f) (ns)
#define freedv_get_n_max_modem_samples(f) (nin + 20)
#define freedv_nin(f) (nin)
#define freedv_comptx(f, o, i) shim_tx(o, i)
#define freedv_rx(f, o, i) shim_rx(o, i)
#define freedv_get_sync(f) (1)
#define freedv_set_total_bit_errors(f, v) ((void)0)
#define freedv_set_total_bits(f, v) ((void)0)
#define profileTimedEventStart(n) ((void)0)
#define profileTimedEventStop(n) ((void)0)
void FreeDv_HandleFreeDv(void);
void UiDriver_TaskHandler_HighPrioTasks(void);
#include HANDLE_FN
#include SITE_FN
#undef freedv_get_n_speech_samples
#undef freedv_get_n_nom_modem_samples
#undef freedv_get_n_max_modem_samples
#undef freedv_nin
#undef freedv_comptx
#undef freedv_rx
#undef freedv_get_sync
#undef freedv_set_total_bit_errors
#undef freedv_set_total_bits

static void pass(void) { paint(PAINT); UiDriver_TaskHandler_HighPrioTasks(); }      /* after every audio block */

/* the audio interrupt's side: 32 samples at 48 kHz are 5 or 6 at 8 kHz (TxProcessor_FreeDV, AudioDriver_RxProcessorFreeDV) */
static int phase, said, got, on_air;
static bool filled;
static int per_block(void) { int n = 0; for (int k = 0; k < 32; k++) { n += phase == 0; phase = (phase + 1) % 6; } return n; }
static void key_up(void)                                        /* TxProcessor_SoundClear's lines */
{
    filled = false; said = on_air = 0;
    RingBuffer_ClearGetTail(&fdv_iq_rb);
    RingBuffer_ClearPutHead(&fdv_audio_rb);
}
static void tx_block(void)
{
    const int n = per_block();
    for (int i = 0; i < n; i++) { int16_t s = (int16_t)(++said); RingBuffer_PutSamples(&fdv_audio_rb, &s, 1); }
    if (!filled && RingBuffer_GetData(&fdv_iq_rb) > ns) filled = true;
    if (filled && RingBuffer_GetData(&fdv_iq_rb) >= 6)
        for (int i = 0; i < n; i++) { fdv_iq_rb_item_t s; RingBuffer_GetSamples(&fdv_iq_rb, &s, 1); on_air++; }
    else filled = false;
}
static void rx_block(void)
{
    const int n = per_block();
    for (int i = 0; i < n; i++) { int16_t s = (int16_t)(++got); RingBuffer_PutSamples(&fdv_demod_rb, &s, 1); }
}
static void fdv_on(bool on) { ts.dmod_mode = on ? DEMOD_DIGI : DEMOD_USB; ts.digital_mode = DigitalMode_FreeDV; }   /* the codec's name may stay */

static void over(const char *mode, int frames, int stale)
{
    ts.txrx_mode = TRX_MODE_TX;
    key_up();
    for (int i = 0; i < stale; i++) { int16_t s = -7; RingBuffer_PutSamples(&fdv_audio_rb, &s, 1); }   /* a frame the decoder had in hand at the key-up */
    n_coded = 0;
    int start = -1, blocks = 0;
    for (; said < frames * ns + 12; blocks++) { tx_block(); if (start < 0 && on_air) start = blocks; pass(); }
    int junk = 0, rx = 0, gaps = 0;
    for (int i = 0; i < ns && i < n_coded; i++) { junk += coded[i] == PAINTED; rx += coded[i] == -7; }
    for (int i = 1; i < n_coded; i++) gaps += coded[i] != coded[i - 1] + 1;
    printf("fdvframe: %s, %d frames said: %d coded, the first from sample %d, %d of it unfilled, %d received; on the air after %.1f ms; %d samples coded and not sent as the key opens\n",
           mode, frames, n_coded / ns, coded[0], junk, rx, start / 1.5, n_coded - on_air);
    CHECK(n_coded > 0 && junk == 0, "%s: %d of the first frame's %d samples were never filled in", mode, junk, ns);
    CHECK(rx == 0, "%s: %d received samples are sent", mode, rx);
    CHECK(gaps == 0 && coded[0] >= 0 && coded[0] <= 12, "%s: the over starts at sample %d, %d gaps", mode, coded[0], gaps);
    CHECK(n_coded == frames * ns, "%s: %d frames said, %d coded", mode, frames, n_coded / ns);
    CHECK(start >= 0 && start <= 2 * ns * 6 / 32 + 2, "%s: on the air after %d blocks, two frames are %d", mode, start, 2 * ns * 6 / 32);
}
static void receive(int blocks) { ts.txrx_mode = TRX_MODE_RX; for (int i = 0; i < blocks; i++) { rx_block(); pass(); } }

static void test_loop(const char *mode, int speech, int signal)
{
    ns = speech; nin = signal;
    fdv_on(true); receive(3);
    over(mode, 5, 0); receive(100);
    over(mode, 4, ns);

    /* an over shorter than a frame: what was said isn't played from the speaker */
    receive(3); ts.txrx_mode = TRX_MODE_TX; key_up();
    while (said < ns - 20) { tx_block(); pass(); }
    ts.txrx_mode = TRX_MODE_RX; pass();
    CHECK(RingBuffer_GetData(&fdv_audio_rb) == 0, "%s: %d samples said wait for the speaker", mode, (int)RingBuffer_GetData(&fdv_audio_rb));

    /* to USB with a part of a frame waiting, noise reduction there (the same memory), and back */
    receive(200);
    while (RingBuffer_GetData(&fdv_demod_rb) < signal / 2) { rx_block(); pass(); }
    fdv_on(false);
    for (int i = 0; i < 50; i++) { memset(&mmb, 0x3C, sizeof mmb); pass(); }
    fdv_on(true);
    n_heard = 0;
    const int from = got;
    CHECK(RingBuffer_GetData(&fdv_audio_rb) == 0, "%s: %d samples from before the mode change wait for the speaker", mode, (int)RingBuffer_GetData(&fdv_audio_rb));
    receive(3 * signal / 5 + 5);
    int nr = 0, gaps = 0;
    for (int i = 0; i < signal; i++) nr += heard[i] == 0x3C3C;
    for (int i = 1; i < n_heard; i++) gaps += heard[i] != heard[i - 1] + 1;
    printf("fdvframe: %s, back from USB: the first frame decoded has %d of %d samples of the noise reduction's\n", mode, nr, signal);
    CHECK(n_heard >= 2 * signal && nr == 0, "%s: %d of the first frame's samples were never received", mode, nr);
    CHECK(gaps == 0 && heard[0] > from && heard[0] <= from + 12, "%s: receive starts at sample %d after %d, %d gaps", mode, heard[0], from, gaps);
}

/* ---- 2: the codec's own memory --------------------------------------------- */
static int poison;
void *__real_malloc(size_t n);
void *__wrap_malloc(size_t n);
void *__wrap_malloc(size_t n) { void *const p = __real_malloc(n); if (p) memset(p, poison, n); return p; }

#define FRAMES 30
static char next_char(void *st) { static int i; (void)st; return " CQ CQ CQ "[i++ % 10]; }
static void put_char(void *st, char c) { (void)st; (void)c; }
struct out { int ntx, nrx, done; COMP tx[FRAMES * FRAME]; int16_t rx[FRAMES * 1500]; };
static void codec_run(struct out *const p, int mode, int skip)
{
    static float books[FDV_CB_VALUES];
    if (!Pmr171FdvCb_Unpack(books)) return;
    Pmr171FdvCb_Set(books);
    struct freedv *const f = freedv_open(mode);
    if (!f) return;
    freedv_set_callback_txt(f, put_char, next_char, NULL);      /* as FreeDV_SetMode */
    freedv_set_squelch_en(f, 0);
    freedv_set_tx_bpf(f, 0);
    const int s = freedv_get_n_speech_samples(f), m = freedv_get_n_nom_modem_samples(f), x = freedv_get_n_max_modem_samples(f);
    int16_t in[x > s ? x : s], out[x > s ? x : s];
    for (int t = 0; p->ntx + m <= FRAMES * FRAME; p->ntx += m) {
        for (int i = 0; i < s; i++, t++) in[i] = (int16_t)(3000 * sin(t * 0.09) * sin(t * 0.0021) + 1500 * sin(t * 0.61));
        paint(poison);
        freedv_comptx(f, p->tx + p->ntx, in);
    }
    for (int at = skip; at + freedv_nin(f) <= p->ntx; ) {
        const int n = freedv_nin(f);
        for (int i = 0; i < n; i++) in[i] = (int16_t)p->tx[at + i].real;
        at += n;
        paint(poison);
        const int c = freedv_rx(f, out, in);
        if (freedv_get_sync(f) && p->nrx + c <= FRAMES * 1500) { memcpy(p->rx + p->nrx, out, (size_t)c * 2); p->nrx += c; }
    }
    p->done = 1;
}
static struct out *codec(int mode, int skip, int with)          /* a process each: the codec's random numbers start alike */
{
    struct out *const p = mmap(NULL, sizeof *p, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) { perror("mmap"); exit(2); }
    fflush(stdout);
    const pid_t c = fork();
    if (c == 0) { poison = with; codec_run(p, mode, skip); _exit(0); }
    int st = -1;
    CHECK(c > 0 && waitpid(c, &st, 0) == c && st == 0 && p->done, "the codec's run ended with %d", st);
    return p;
}
static void test_codec(const char *name, int mode)
{
    static const int with[] = { 0x55, 0x01, 0xFF };
    for (int skip = 0; skip <= 640; skip += 80) {
        struct out *const a = codec(mode, skip, 0);
        CHECK(a->nrx > FRAMES * FRAME / 2, "%s: %d samples received", name, a->nrx);
        for (unsigned w = 0; w < sizeof with / sizeof with[0]; w++) {
            struct out *const b = codec(mode, skip, with[w]);
            int first = -1, last = -1;
            for (int i = 0; i < a->nrx && i < b->nrx; i++) if (a->rx[i] != b->rx[i]) { if (first < 0) first = i; last = i; }
            CHECK(a->ntx == b->ntx && memcmp(a->tx, b->tx, sizeof a->tx) == 0, "%s sends what its memory held (%02X)", name, (unsigned)with[w]);
            CHECK(a->nrx == b->nrx && first < 0, "%s, signal cut at %d: received samples %d to %d are from what its memory held (%02X)", name, skip, first, last, (unsigned)with[w]);
            munmap(b, sizeof *b);
        }
        munmap(a, sizeof *a);
    }
}

int main(void)
{
    test_loop("1600", 320, 160);
    test_loop("700D", 1280, 1280);
    test_codec("1600", FREEDV_MODE_1600);
    test_codec("700D", FREEDV_MODE_700D);
    printf("fdvframe: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
