/* audio-comes-back: with the audio clock stopped in receive the receiver comes back by itself (tune-cat-stop's review,
 * finding 1): UiDriver_AudioStall as it is built, cut out of ui_driver.c (STALL), over audiostall.h and uitime.h, and
 * UhsdrHwI2s_Codec_RestartDMA cut out of uhsdr_hw_i2s.c (DMA). Each start of the radio is the function included again,
 * so its own state is new; the fault path's side of the restart is test_fault's. */
#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "audiostall.h"
#include "uitime.h"

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

enum { TRX_MODE_RX = 0, TRX_MODE_TX = 1 };
static struct { uint8_t txrx_mode; bool powering_down; volatile uint32_t sysclock; } ts;
static uint32_t ms, clock_ms;
static uint32_t HAL_GetTick(void) { return ms; }

/* ---- the DMA's restart: its own order */
typedef struct { char name; } SAI_HandleTypeDef;
static SAI_HandleTypeDef hsai_BlockA2 = { 'A' }, hsai_BlockB2 = { 'B' };
static char seq[16];
static void did(char c) { const size_t n = strlen(seq); if (n < sizeof seq - 1u) { seq[n] = c; seq[n + 1u] = 0; } }
static int HAL_SAI_DMAStop(SAI_HandleTypeDef *h) { did(h->name); return 0; }
#define __HAL_RCC_SAI2_FORCE_RESET() did('r')
#define __HAL_RCC_SAI2_RELEASE_RESET() did('u')
static bool stopped, dma_helps;
static int dmas, restarts, codecs;
static uint32_t dma_at, restart_at;
static void UhsdrHwI2s_Codec_StartDMA(void) { did('S'); dmas++; dma_at = ms; if (dma_helps) stopped = false; }
#include DMA

/* ---- the rest of the radio */
static uitime_stall_t audio_stall;
static uint32_t pmr171_audio_stall_restarts, pmr171_audio_dma_restarts;
static void Codec_RestartI2S(void) { codecs++; }
static char said[64];
static int says;
static void UiDriver_ShowTrip(const char *t) { says++; snprintf(said, sizeof said, "%s", t); }
static bool audio_end, may;
static int Pmr171Fault_AudioEnd(void) { return audio_end; }
static int Pmr171Fault_AudioMayRestart(void) { return may; }
static jmp_buf jb;
static _Noreturn void Pmr171Fault_AudioRestart(void) { restarts++; restart_at = ms; longjmp(jb, 1); }

#define UiDriver_AudioStall start_1
#include STALL
#undef UiDriver_AudioStall
#define UiDriver_AudioStall start_2
#include STALL
#undef UiDriver_AudioStall
#define UiDriver_AudioStall start_3
#include STALL
#undef UiDriver_AudioStall

/* the main loop's 10 ms block for n ms; the audio interrupt, while it runs, moves the clock */
static void pass(void (*f)(void), uint32_t by)
{
    ms += by;
    clock_ms += by;
    if (!stopped) ts.sysclock += clock_ms / 10u;
    clock_ms %= 10u;
    f();
}
static bool run(void (*f)(void), uint32_t n)   /* false: the radio restarted */
{
    if (setjmp(jb)) return false;
    for (const uint32_t end = ms + n; ms != end;) pass(f, 10u);
    return true;
}
static void counts(void) { dmas = restarts = codecs = says = 0; said[0] = seq[0] = 0; }

int main(void)
{
    /* the first start: the clock runs, stops in receive, the DMA's restart brings it back */
    may = true;
    CHECK(run(start_1, 5000u) && !dmas && !says && !codecs, "a running clock: nothing done");
    dma_helps = true; stopped = true;
    uint32_t t0 = ms;
    CHECK(run(start_1, 3000u) && dmas == 1 && !restarts && !says, "stopped: the stream started again once (%d), no restart", dmas);
    CHECK(dma_at - t0 >= 1000u && dma_at - t0 <= 1030u, "after 1 s (%u ms)", dma_at - t0);
    CHECK(!strcmp(seq, "BAruS"), "the receiver stopped first, then the clock's master, the reset, the start: %s", seq);
    CHECK(codecs >= 1 && pmr171_audio_dma_restarts == 1u && pmr171_audio_stall_restarts >= 1u, "the codec's own restart at 100 ms as before");
    counts(); stopped = true;
    CHECK(run(start_1, 3000u) && dmas == 1 && !restarts, "stopped again later: again");

    /* a main loop held up for seconds, the interrupts with it: no stopped clock */
    counts();
    for (int i = 0; i < 10; i++) { ms += 3000u; start_1(); ts.sysclock++; start_1(); }
    CHECK(!dmas && !restarts, "ten passes of 3 s: nothing (%d, %d)", dmas, restarts);

    /* keyed: nothing here, however long; the second counts from receive */
    counts(); dma_helps = false; stopped = true; ts.txrx_mode = TRX_MODE_TX;
    CHECK(run(start_1, 30000u) && !dmas && !restarts && !says, "keyed: left to the protection");
    ts.txrx_mode = TRX_MODE_RX;
    t0 = ms;
    CHECK(!run(start_1, 60000u) && dmas == 1 && restarts == 1, "then in receive, the stream's restart doesn't help: the radio restarts (%d, %d)", dmas, restarts);
    CHECK(dma_at - t0 >= 990u && restart_at - dma_at >= 1000u && restart_at - t0 <= 2050u, "at 1 s and 2 s (%u, %u)", dma_at - t0, restart_at - t0);

    /* the start after it: said, and with the clock still stopped no second restart, for hours */
    counts(); audio_end = true; may = false;
    memset(&audio_stall, 0, sizeof audio_stall);
    pass(start_2, 10u);
    CHECK(says == 1 && !strcmp(said, "Restarted: the audio had stopped") && strlen(said) <= 37u, "said after the start: %s", said);
    CHECK(run(start_2, 7200000u) && dmas == 1 && !restarts && says == 2 && !strcmp(said, "No audio: turn the radio off and on") && strlen(said) <= 37u,
          "still stopped: the stream once more, no restart, said once: %d, %d, %d, %s", dmas, restarts, says, said);
    /* it comes back, and stops once the start has finished: one more restart is allowed */
    stopped = false; may = true;
    CHECK(run(start_2, 1000u), "runs again");
    counts(); stopped = true;
    CHECK(!run(start_2, 5000u) && restarts == 1 && dmas == 1, "stopped after a finished start: once more");

    /* a start whose clock never ran, after no such restart: left alone, as before; and the power going off */
    counts(); audio_end = false; stopped = true;
    memset(&audio_stall, 0, sizeof audio_stall);
    CHECK(run(start_3, 60000u) && !dmas && !restarts && !says, "never started: nothing");
    stopped = false;
    CHECK(run(start_3, 1000u), "runs");
    ts.powering_down = true; stopped = true;
    CHECK(run(start_3, 60000u) && !dmas && !restarts && !says, "powering down: nothing");

    printf("audiostall: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
