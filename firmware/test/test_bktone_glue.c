/* SPDX-License-Identifier: GPL-3.0-or-later
 * Host test for pmr171_bktone_glue.c, included whole: the bit timer's interrupt run bit by bit on a counter of the test's own, on time,
 * late, not at all, or with a write lost; the interrupt levels for the length of a packet; what is left behind at each kind of end.
 */
#include <stdio.h>
#include <string.h>
#include GLUE_SRC

TIM_TypeDef tim7;
DWT_TypeDef dwt;
CoreDebug_TypeDef coredebug;
uint32_t SystemCoreClock = 400000000u, irqs_off;
static uint32_t level[80], enabled[80];
static unsigned checks, bad;
#define CHECK(c, ...) do { checks++; if (!(c)) { bad++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
#define AT(irq) ((irq) + 8)

void NVIC_SetPriority(IRQn_Type irq, uint32_t p) { level[AT(irq)] = p; }
uint32_t NVIC_GetPriority(IRQn_Type irq) { return level[AT(irq)]; }
uint32_t NVIC_GetEnableIRQ(IRQn_Type irq) { return enabled[AT(irq)]; }
void HAL_NVIC_SetPriority(IRQn_Type irq, uint32_t p, uint32_t sub) { (void)sub; level[AT(irq)] = p; }
void HAL_NVIC_EnableIRQ(IRQn_Type irq) { enabled[AT(irq)] = 1u; }
void HAL_NVIC_DisableIRQ(IRQn_Type irq) { enabled[AT(irq)] = 0u; }
void HAL_NVIC_ClearPendingIRQ(IRQn_Type irq) { (void)irq; }
uint32_t HAL_RCC_GetPCLK1Freq(void) { return 100000000u; }
uint32_t HAL_RCC_GetHCLKFreq(void) { return 200000000u; }

static int held, holds, lose_at, again;              /* the panel; the write that doesn't go out, counted from 1; the timer runs over once more meanwhile */
static unsigned nw;
static uint32_t w[4096];
void UiLcdHy28_Pmr171_TonesHold(int on) { held = on; holds++; }
int Pmr171Bk_WriteKeyed(uint8_t reg, uint16_t value, int keyed)
{
    CHECK(keyed == 1 && held, "a write of %02x with the bus not its own", reg);
    if (nw < 4096u) w[nw] = (uint32_t)reg << 16 | value;
    nw++;
    const int lost = lose_at != 0 && nw == (unsigned)lose_at;
    if (lost && again) tim7.SR = TIM_SR_UIF;
    return lost;
}

static const IRQn_Type all[] = { SysTick_IRQn, DMA2_Stream2_IRQn, DMA2_Stream6_IRQn, OTG_FS_IRQn, EXTI2_IRQn, PendSV_IRQn };
static const uint32_t home[] = { 0u, 0u, 0u, 1u, 14u, 15u };
#define N_ALL (sizeof all / sizeof all[0])
static void levels_home(const char *when)
{
    for (unsigned i = 0; i < N_ALL; i++) CHECK(level[AT(all[i])] == home[i], "%s: interrupt %d at %u", when, (int)all[i], (unsigned)level[AT(all[i])]);
}
static void levels_packet(void)
{
    for (unsigned i = 0; i < N_ALL; i++) {
        CHECK(level[AT(TIM7_IRQn)] < level[AT(all[i])], "interrupt %d holds a bit up", (int)all[i]);
        for (unsigned k = 0; k < N_ALL; k++)
            CHECK((home[i] < home[k]) == (level[AT(all[i])] < level[AT(all[k])]), "%d and %d: who may interrupt whom has changed", (int)all[i], (int)all[k]);
    }
}

#define BIT 333340u         /* 16667 x 10 of the timer's 200 MHz, in the core's cycles */
static uint32_t start_at;
static void bit(unsigned i, uint32_t late)          /* bit i's interrupt, late cycles after its time */
{
    if (!(tim7.CR1 & TIM_CR1_CEN) || !enabled[AT(TIM7_IRQn)]) return;
    dwt.CYCCNT = start_at + (i + 1u) * BIT + late;
    tim7.SR = TIM_SR_UIF;
    TIM7_IRQHandler();
    CHECK(!Pmr171BkTone_InIrq() && tim7.SR == 0u, "bit %u: left as it was entered", i);
    const unsigned n = nw;
    TIM7_IRQHandler();                              /* entered again for the same bit: the flag's clear came through late */
    CHECK(nw == n, "bit %u: a second entry wrote", i);
}

static uint8_t lv[64];
#define NB 400u
static void go(uint32_t from)
{
    nw = 0; lose_at = 0;
    start_at = dwt.CYCCNT = from;
    CHECK(Pmr171BkTone_Start(lv, NB) == 0 && Pmr171BkTone_Owns() && held && irqs_off == 0u, "started");
    CHECK(tim7.ARR == 16666u && tim7.PSC == 9u && (dwt.CTRL & 1u) && nw == 0u, "the bit's length: %u", (unsigned)tim7.ARR);
    levels_packet();
}
static void over(unsigned end, const char *what)
{
    Pmr171BkTone_Stop();
    CHECK(pmr171_pktlast.end == end, "%s: ended as %u, want %u", what, (unsigned)pmr171_pktlast.end, end);
    CHECK(!Pmr171BkTone_Owns() && !held && tim7.CR1 == 0u && tim7.DIER == 0u && !enabled[AT(TIM7_IRQn)], "%s: the timer or the bus kept", what);
    CHECK(nw >= 2u && w[nw - 2u] == 0x50BB20u && w[nw - 1u] == 0x700000u, "%s: the last two writes are the sound shut, then the tone off", what);
    levels_home(what);
    const unsigned n = nw;
    const int h = holds;
    Pmr171BkTone_Stop();
    CHECK(nw == n && holds == h, "%s: a second stop does nothing", what);
}

int main(void)
{
    for (unsigned i = 0; i < N_ALL; i++) level[AT(all[i])] = home[i];
    for (unsigned i = 0; i < sizeof lv; i++) lv[i] = (uint8_t)(i * 73u + 5u);
    Pmr171BkTone_Stop();
    CHECK(nw == 0u && holds == 0 && pmr171_pktlast.magic == 0u, "a stop with no packet touches nothing");
    CHECK(Pmr171BkTone_Start(lv, 0) != 0 && !Pmr171BkTone_Owns() && holds == 0, "nothing to send: nothing taken");
    levels_home("nothing to send");

    /* on time, over the counter's wrap too: each change of level one word, then silence */
    static const uint32_t from[] = { 1000u, 0xFFFFFFFFu - 100u * BIT };
    for (unsigned a = 0; a < 2u; a++) {
        go(from[a]);
        for (unsigned i = 0; i <= NB; i++) bit(i, 400u + (i == 77u ? 2600u : 0u));
        unsigned n = 0, last = 1u;
        for (unsigned i = 0; i < NB; i++) {
            const unsigned v = lv[i >> 3] >> (i & 7u) & 1u;
            if (v != last) { CHECK(w[n] == (0x710000u | (v ? 12389u : 22714u)), "bit %u: %06x", i, (unsigned)w[n]); n++; last = v; }
        }
        CHECK(nw == n + 2u && Pmr171BkTone_Done() && !Pmr171BkTone_Failed(), "whole: %u writes for %u changes", nw, n);
        bit(NB + 1u, 0u);
        CHECK(nw == n + 2u, "nothing after the end");
        over(PKTLAST_WHOLE, "whole");
        CHECK(pmr171_pktlast.magic == PKTLAST_MAGIC && pmr171_pktlast.n == a + 1u && pmr171_pktlast.bits == (NB << 16 | NB) && pmr171_pktlast.late_ns == 7500u
              && pmr171_pktlast.late_n == 0u && pmr171_pktlast.us == (NB + 1u) * BIT / 400u + 1u, "the bench's words: %u ns, %u us, bits %x",
              (unsigned)pmr171_pktlast.late_ns, (unsigned)pmr171_pktlast.us, (unsigned)pmr171_pktlast.bits);
    }
    /* late by up to half a bit: goes on; one bit over it: goes on; the second: ends there, silent, not done */
    go(1000u);
    for (unsigned i = 0; i < 200u; i++) bit(i, i == 50u ? BIT / 2u + 1u : BIT / 2u);
    CHECK(!Pmr171BkTone_Failed(), "one bit over half a bit late");
    bit(200u, BIT / 2u + 1u);
    CHECK(Pmr171BkTone_Failed() && !Pmr171BkTone_Done() && w[nw - 1u] == 0x700000u && tim7.CR1 == 0u, "the second one ends the packet in the interrupt itself");
    over(PKTLAST_LATE, "late");
    CHECK(pmr171_pktlast.late_n == 2u && (pmr171_pktlast.bits & 0xFFFFu) == 200u, "two late, at bit %u", (unsigned)(pmr171_pktlast.bits & 0xFFFFu));
    /* an interrupt that never came: every bit after it is a whole one late */
    go(1000u);
    for (unsigned i = 0; i < 100u; i++) bit(i, 0u);
    bit(101u, 0u);
    CHECK(!Pmr171BkTone_Failed(), "one bit missed: the first after it");
    bit(102u, 0u);
    CHECK(Pmr171BkTone_Failed(), "one bit missed: the packet is noise from there");
    over(PKTLAST_LATE, "missed");
    /* a write that didn't go out: the end at once */
    go(1000u);
    lose_at = 5;
    unsigned i = 0;
    while (i < NB && !Pmr171BkTone_Failed()) bit(i++, 0u);
    CHECK(nw == 7u && tim7.CR1 == 0u && !Pmr171BkTone_Done(), "a write lost: %u writes", nw);
    over(PKTLAST_LOST, "lost");
    /* the wait for the lost write was longer than a bit: the timer has run over once more, and its interrupt comes back once, not for ever */
    go(1000u);
    lose_at = 5; again = 1;
    for (i = 0; i < NB && !Pmr171BkTone_Failed(); i++) {
        dwt.CYCCNT = start_at + (i + 1u) * BIT;
        tim7.SR = TIM_SR_UIF;
        for (unsigned k = 0; k < 8u && (tim7.SR & TIM_SR_UIF); k++) TIM7_IRQHandler();     /* as the core does while the flag stands */
        CHECK(tim7.SR == 0u, "bit %u: the interrupt comes back for ever", i);
    }
    again = 0;
    over(PKTLAST_LOST, "lost, and the timer over once more");
    /* cut short from outside, then the next one whole */
    go(1000u);
    for (i = 0; i < 30u; i++) bit(i, 0u);
    over(PKTLAST_CUT, "cut");
    go(1000u);
    CHECK(pmr171_pktlast.end == PKTLAST_RUNS && !Pmr171BkTone_Failed(), "the next one starts clean");
    for (i = 0; i <= NB; i++) bit(i, 0u);
    over(PKTLAST_WHOLE, "after them");
    /* the main loop's own writes hold the interrupt off, and give it back only when it was on */
    CHECK(Pmr171BkTone_Hold() == 0, "nothing to hold");
    go(1000u);
    const int was = Pmr171BkTone_Hold();
    CHECK(was && !enabled[AT(TIM7_IRQn)], "held");
    Pmr171BkTone_Release(was);
    CHECK(enabled[AT(TIM7_IRQn)], "let go");
    over(PKTLAST_CUT, "held");
    printf("bktone glue: %u checks, %u failed\n", checks, bad);
    return bad != 0;
}
