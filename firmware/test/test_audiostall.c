/* audio-comes-back: with the audio clock stopped in receive the receiver comes back by itself (tune-cat-stop's review,
 * finding 1): UiDriver_AudioStall as it is built, cut out of ui_driver.c (STALL), over audiostall.h and uitime.h, and
 * UhsdrHwI2s_Codec_RestartDMA cut out of uhsdr_hw_i2s.c (DMA). Each start of the radio is the function included again,
 * so its own state is new; the fault path's side of the restart is test_fault's. The save before it (SAVE) is cut out
 * too, over a stub of UiDriver_SaveForReset: that save itself is test_restart_save's, a cut in it test_flash_store's. */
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
static struct { uint8_t txrx_mode, low_power_config, tx_disable; bool powering_down; volatile uint32_t sysclock; } ts;
static struct { uint32_t voltage; } pwmt = { 1200u };
#define PMR171_CAT 1
#define LOW_POWER_ENABLE 0x80            /* uhsdr_board.h */
#define LOW_POWER_ENABLE_MASK 0x80
#define LOW_POWER_THRESHOLD_OFFSET 30
#define LOW_POWER_THRESHOLD_MASK 0x7f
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
static uint32_t dma_gives, stop_at;      /* a start of the DMA brings the clock back for this long only */
static void UhsdrHwI2s_Codec_StartDMA(void)
{
    did('S'); dmas++; dma_at = ms;
    if (dma_helps || dma_gives) stopped = false;
    if (dma_gives) stop_at = ms + dma_gives;
}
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
static char ends[8];                     /* T the tune ended, V the save, R the restart */
static void end(char c) { const size_t n = strlen(ends); if (n < sizeof ends - 1u) { ends[n] = c; ends[n + 1u] = 0; } }
static _Noreturn void Pmr171Fault_AudioRestart(void) { restarts++; restart_at = ms; end('R'); longjmp(jb, 1); }
static bool save_works = true;
static uint8_t kept_lock;
static void Pmr171Tuner_PowerOff(void) { end('T'); }
static bool UiDriver_SaveForReset(void) { end('V'); if (save_works) kept_lock = ts.tx_disable; return save_works; }
#include SAVE

#define UiDriver_AudioStall start_1
#include STALL
#undef UiDriver_AudioStall
#define UiDriver_AudioStall start_2
#include STALL
#undef UiDriver_AudioStall
#define UiDriver_AudioStall start_3
#include STALL
#undef UiDriver_AudioStall
#define UiDriver_AudioStall start_4
#include STALL
#undef UiDriver_AudioStall
#define UiDriver_AudioStall start_5
#include STALL
#undef UiDriver_AudioStall
#define UiDriver_AudioStall start_6
#include STALL
#undef UiDriver_AudioStall
#define UiDriver_AudioStall start_7
#include STALL
#undef UiDriver_AudioStall

/* the main loop's 10 ms block for n ms; the audio interrupt, while it runs, moves the clock */
static void pass(void (*f)(void), uint32_t by)
{
    ms += by;
    clock_ms += by;
    if (stop_at && (int32_t)(ms - stop_at) >= 0) { stopped = true; stop_at = 0; }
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
/* the main loop held up for 3 s, n times, the interrupts with it: a tick after every so many */
static bool holds(void (*f)(void), int n, int every)
{
    if (setjmp(jb)) return false;
    for (int i = 1; i <= n; i++)
    {
        ms += 3000u;
        f();
        if (i % every == 0) { ts.sysclock++; f(); }
    }
    return true;
}
static void counts(void) { dmas = restarts = codecs = says = 0; said[0] = seq[0] = ends[0] = 0; }
static void fresh(void) { counts(); memset(&audio_stall, 0, sizeof audio_stall); dma_helps = stopped = audio_end = false; dma_gives = stop_at = 0; may = true; }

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
    CHECK(holds(start_1, 10, 1) && !dmas && !restarts, "ten passes of 3 s: nothing (%d, %d)", dmas, restarts);
    /* a row of flash erases, each past half a second with the interrupts off: the clock moves once in 15 passes */
    CHECK(holds(start_1, 40, 15) && !dmas && !restarts && !says, "forty passes of 3 s, a tick in every 15: nothing (%d, %d)", dmas, restarts);
    ts.sysclock++; start_1();

    /* keyed: nothing here, however long; the second counts from receive */
    counts(); dma_helps = false; stopped = true; ts.txrx_mode = TRX_MODE_TX;
    CHECK(run(start_1, 30000u) && !dmas && !restarts && !says, "keyed: left to the protection");
    ts.txrx_mode = TRX_MODE_RX;
    t0 = ms;
    ts.tx_disable = 1;                   /* TX lock turned on just before */
    CHECK(!run(start_1, 60000u) && dmas == 1 && restarts == 1, "then in receive, the stream's restart doesn't help: the radio restarts (%d, %d)", dmas, restarts);
    CHECK(!strcmp(ends, "TVR") && kept_lock == 1u, "a tune ended, one save with the TX lock just turned on, then the restart: %s, lock %u", ends, kept_lock);
    CHECK(dma_at - t0 >= 990u && restart_at - dma_at >= 1000u && restart_at - t0 <= 2050u, "at 1 s and 2 s (%u, %u)", dma_at - t0, restart_at - t0);

    /* the start after it: said, and with the clock still stopped no second restart, for hours */
    counts(); audio_end = true; may = false;
    memset(&audio_stall, 0, sizeof audio_stall);
    pass(start_2, 10u);
    CHECK(says == 1 && !strcmp(said, "Restarted: the audio had stopped") && strlen(said) <= 37u, "said after the start: %s", said);
    CHECK(run(start_2, 7200000u) && dmas == 1 && !restarts && says == 2 && !strcmp(said, "No audio: turn the radio off and on") && strlen(said) <= 37u,
          "still stopped: the stream once more, no restart, said once: %d, %d, %d, %s", dmas, restarts, says, said);
    /* the start has finished, but the clock ran for a second only: no second restart */
    stopped = false; may = true;
    CHECK(run(start_2, 1000u), "runs again");
    counts(); stopped = true;
    CHECK(run(start_2, 60000u) && !restarts && dmas == 1 && says == 1, "stopped after a second: the stream, then said (%d, %d, %d)", restarts, dmas, says);
    /* it runs 10 minutes with no stop, and stops: one more restart is allowed */
    stopped = false;
    CHECK(run(start_2, 601000u), "runs 10 minutes");
    counts(); stopped = true;
    CHECK(!run(start_2, 5000u) && restarts == 1 && dmas == 1, "stopped after 10 good minutes: once more");

    /* a start whose clock never ran, after no such restart: left alone, as before; and the power going off */
    counts(); audio_end = false; stopped = true;
    memset(&audio_stall, 0, sizeof audio_stall);
    CHECK(run(start_3, 60000u) && !dmas && !restarts && !says, "never started: nothing");
    stopped = false;
    CHECK(run(start_3, 1000u), "runs");
    ts.powering_down = true; stopped = true;
    CHECK(run(start_3, 60000u) && !dmas && !restarts && !says, "powering down: nothing");

    /* a clock that comes back for 20 ms after each start of the stream: 3 of them, one restart of the radio */
    ts.powering_down = false; fresh();
    CHECK(run(start_4, 5000u) && !dmas, "runs");
    dma_gives = 20u; stopped = true; t0 = ms;
    CHECK(!run(start_4, 3600000u) && dmas == 3 && restarts == 1 && restart_at - t0 <= 4200u, "20 ms each time: %d starts of the stream, %d restarts, after %u ms", dmas, restarts, restart_at - t0);
    /* the start after it, the clock no better, the first 10 minutes over in it: 3 more, the message, nothing for hours */
    fresh(); audio_end = true; may = false; dma_gives = 20u; stopped = true;
    CHECK(run(start_5, 700000u) && dmas == 3 && !restarts && says == 2 && !strcmp(said, "No audio: turn the radio off and on"), "the next start: %d, %d, %d, %s", dmas, restarts, says, said);
    may = true;
    CHECK(run(start_5, 7200000u) && dmas == 3 && !restarts && says == 2, "two hours more: nothing (%d, %d, %d)", dmas, restarts, says);
    for (int i = 0; i < 360; i++)        /* the clock by itself, 20 ms in each 10 s */
    {
        stopped = false; (void)run(start_5, 20u);
        stopped = true; (void)run(start_5, 9980u);
    }
    CHECK(dmas == 3 && !restarts && says == 2, "an hour of moments: nothing (%d, %d, %d)", dmas, restarts, says);
    /* each start of the stream good for 5 minutes: not 10, so counted */
    fresh();
    CHECK(run(start_6, 5000u), "runs");
    dma_gives = 300000u; stopped = true;
    CHECK(!run(start_6, 7200000u) && dmas == 3 && restarts == 1, "5 minutes each time: %d, %d", dmas, restarts);
    /* good for 11 minutes: the count starts over each time */
    fresh();
    CHECK(run(start_7, 5000u), "runs");
    dma_gives = 660000u; stopped = true;
    CHECK(run(start_7, 7200000u) && dmas >= 10 && !restarts && !says, "11 minutes each time: the stream only (%d, %d)", dmas, restarts);

    /* the save: none with the supply under its limit; a failed one doesn't hold the restart */
    static const struct { uint16_t v10mv; uint8_t cfg; bool saves; } sup[] = {
        { 1200, 60, true }, { 0, 60, true }, { 551, 60, true }, { 550, 60, false }, { 300, 60, false },
        { 899, 60, true }, { 899, 0x80 | 60, false }, { 900, 0x80 | 60, true } };
    for (unsigned i = 0; i < sizeof sup / sizeof sup[0]; i++)
    {
        counts(); pwmt.voltage = sup[i].v10mv; ts.low_power_config = sup[i].cfg;
        UiDriver_AudioSave();
        CHECK(!strcmp(ends, sup[i].saves ? "TV" : ""), "%u.%02u V, shutdown %s 9.0 V: %s", sup[i].v10mv / 100u, sup[i].v10mv % 100u, sup[i].cfg & 0x80 ? "at" : "off,", ends);
    }
    pwmt.voltage = 1200u; save_works = false; dma_gives = 0; counts(); stopped = true; stop_at = 0;
    CHECK(!run(start_7, 60000u) && restarts == 1 && !strcmp(ends, "TVR"), "a save that fails: one, then the restart: %s", ends);

    printf("audiostall: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
