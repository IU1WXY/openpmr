/* SPDX-License-Identifier: GPL-3.0-or-later
 * vu-chip-sound: 1200 baud packets on 2 m and 70 cm by the BK4819's own tones: firmware/bktone's bits on TIM7, one
 * interrupt a bit, each writing 0x71 when the tone changes.
 *
 * SPI2 is shared with the screen and the NOR flash, both of the main loop. From start to stop it is this file's: the screen's transfers are
 * dropped as in a screen hold, the NOR glue says busy, and the main loop's own writes to the BK4819 (the power loop's 0x36, the unkey) hold
 * the timer's interrupt off for their few microseconds.
 * vu-aprs: how late a bit may be. The audio's interrupts, SysTick and faults run at level 0, USB at 1, all else at 14 and 15 (priority group
 * 4: every bit preempts). For the length of a packet, and no longer, the audio, SysTick and USB go one level down together, so what each may
 * interrupt of the others stays as it was, and the bit timer alone has 0. Nothing it touches is theirs: SPI2 is refused to interrupts
 * (Pmr171Bk_BusFree), the chip's select goes by BSRR, TIM7 is its own. What still holds it: the stretches with interrupts off, and the main
 * loop's writes to the chip. SysTick can't run under it, so its own writes wait by a count, never by HAL_GetTick (Pmr171Bk_Send).
 * Each bit's lateness is read on DWT's counter; two over half a bit late, or one write lost, and the packet ends there, silent.
 */
#include "uhsdr_board.h"
#include "pmr171_bktone_glue.h"

#if PMR171_VU_CHIP_TONES
#include "pmr171_bk4819_glue.h"
#include "bk4819.h"
#include "bktone.h"

#define BKTONE_PSC 10u

void UiLcdHy28_Pmr171_TonesHold(int on);   /* ui_lcd_hy28.c */

/* what a packet's bits wait on no more, down a level while one runs: together, so nothing changes among them */
static const IRQn_Type bkt_under[] = { OTG_FS_IRQn, SysTick_IRQn, DMA2_Stream2_IRQn, DMA2_Stream6_IRQn };
#define BKT_UNDER (sizeof bkt_under / sizeof bkt_under[0])

static bktone_t bkt;
static volatile uint8_t bkt_own, bkt_irq, bkt_bad;
static uint8_t bkt_was[BKT_UNDER], bkt_lowered;
static uint32_t bkt_t0;
static volatile uint32_t bkt_t1;
volatile pmr171_pktlast_t pmr171_pktlast;

static void bkt_levels(int down)
{
    if ((down != 0) == (bkt_lowered != 0u))
    {
        return;
    }
    const uint32_t primask = __get_PRIMASK();
    __disable_irq();
    for (unsigned i = 0; i < BKT_UNDER; i++)
    {
        if (down)
        {
            bkt_was[i] = (uint8_t)NVIC_GetPriority(bkt_under[i]);
        }
        NVIC_SetPriority(bkt_under[i], bkt_was[i] + (down ? 1u : 0u));
    }
    bkt_lowered = down != 0;
    __DSB();
    __ISB();
    __set_PRIMASK(primask);
}

int Pmr171BkTone_InIrq(void) { return bkt_irq; }
int Pmr171BkTone_Owns(void) { return bkt_own; }
int Pmr171BkTone_Done(void) { return bkt.st == BKTONE_DONE; }
int Pmr171BkTone_Failed(void) { return bkt_bad; }

int Pmr171BkTone_Hold(void)
{
    const int was = bkt_own && !bkt_irq && NVIC_GetEnableIRQ(TIM7_IRQn) != 0u;
    if (was)
    {
        HAL_NVIC_DisableIRQ(TIM7_IRQn);     /* its flag stays: the bit goes out right after */
    }
    return was;
}

void Pmr171BkTone_Release(int was)
{
    if (was)
    {
        HAL_NVIC_EnableIRQ(TIM7_IRQn);
    }
}

/* the sound path shut first, so that the tone's end can't open the microphone */
static int bkt_silence(void)
{
    const int a = Pmr171Bk_WriteKeyed(0x50, 0xBB20, 1);
    return Pmr171Bk_WriteKeyed(0x70, 0x0000, 1) | a;
}

void TIM7_IRQHandler(void)
{
    const uint32_t now = DWT->CYCCNT;
    if ((TIM7->SR & TIM_SR_UIF) == 0u)
    {
        return;                 /* entered twice for one bit (the flag's clear not through yet) */
    }
    TIM7->SR = 0;
    (void)TIM7->SR;
    __DSB();
    if (bkt_bad)
    {
        return;                 /* given up: no bit more; the flag cleared first, or this interrupt would come back for ever */
    }
    bkt_irq = 1;
    int32_t w = BKTONE_END;
    if (bktone_late(&bkt, now))
    {
        bkt_bad = PKTLAST_LATE;
    }
    else
    {
        w = bktone_bit(&bkt);
        if (w >= 0 && Pmr171Bk_WriteKeyed(0x71, (uint16_t)w, 1) != 0)
        {
            bkt_bad = PKTLAST_LOST;
            w = BKTONE_END;
        }
    }
    if (w == BKTONE_END)
    {
        TIM7->CR1 = 0;
        bkt_t1 = now;
        if (bkt_silence() != 0)
        {
            bkt_bad = PKTLAST_LOST;
        }
    }
    bkt_irq = 0;
}

int Pmr171BkTone_Start(const uint8_t *lv, size_t nbits)
{
    Pmr171BkTone_Stop();
    bkt_bad = 0;
    __HAL_RCC_TIM7_CLK_ENABLE();
    /* an APB1 timer's clock is twice PCLK1 while APB1 is divided, as it is here (HCLK 200, PCLK1 100 MHz) */
    const uint32_t clk = HAL_RCC_GetPCLK1Freq() * (HAL_RCC_GetPCLK1Freq() == HAL_RCC_GetHCLKFreq() ? 1u : 2u);
    const uint32_t ticks = bktone_ticks(clk / BKTONE_PSC);
    if (ticks == 0u || bktone_start(&bkt, lv, nbits) != 0)
    {
        return 1;
    }
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    UiLcdHy28_Pmr171_TonesHold(1);
    bkt_own = 1;
    pmr171_pktlast.magic = PKTLAST_MAGIC;
    pmr171_pktlast.n++;
    pmr171_pktlast.bits = (uint32_t)nbits << 16;
    pmr171_pktlast.end = PKTLAST_RUNS;
    TIM7->CR1 = 0;
    TIM7->PSC = BKTONE_PSC - 1u;
    TIM7->ARR = ticks - 1u;
    TIM7->EGR = TIM_EGR_UG;
    TIM7->SR = 0;
    TIM7->DIER = TIM_DIER_UIE;
    bkt_levels(1);
    HAL_NVIC_SetPriority(TIM7_IRQn, 0, 0);
    HAL_NVIC_ClearPendingIRQ(TIM7_IRQn);
    HAL_NVIC_EnableIRQ(TIM7_IRQn);
    const uint32_t primask = __get_PRIMASK();
    __disable_irq();            /* the counter read and the timer's start as one */
    bkt_t0 = bkt_t1 = DWT->CYCCNT;
    bktone_clock(&bkt, bkt_t0, (uint32_t)((uint64_t)ticks * BKTONE_PSC * SystemCoreClock / clk));
    TIM7->CR1 = TIM_CR1_CEN;
    __set_PRIMASK(primask);
    return 0;
}

void Pmr171BkTone_Stop(void)
{
    if (!bkt_own)
    {
        return;
    }
    HAL_NVIC_DisableIRQ(TIM7_IRQn);
    TIM7->CR1 = 0;
    TIM7->DIER = 0;
    TIM7->SR = 0;
    HAL_NVIC_ClearPendingIRQ(TIM7_IRQn);
    bkt_levels(0);
    const uint32_t mhz = SystemCoreClock / 1000000u;
    const int cut = bkt.st == BKTONE_RUN && !bkt_bad;
    pmr171_pktlast.bits |= (uint32_t)bkt.pos;
    pmr171_pktlast.late_ns = bkt.late_max / mhz * 1000u + bkt.late_max % mhz * 1000u / mhz;
    pmr171_pktlast.late_n = bkt.late_n;
    pmr171_pktlast.us = ((cut ? DWT->CYCCNT : bkt_t1) - bkt_t0) / mhz;
    pmr171_pktlast.end = bkt_bad ? bkt_bad : cut ? PKTLAST_CUT : PKTLAST_WHOLE;
    if (bkt.st == BKTONE_RUN || bkt_bad)
    {
        (void)bkt_silence();        /* cut short: no steady tone up to the unkey */
        bktone_stop(&bkt);
    }
    bkt_own = 0;
    UiLcdHy28_Pmr171_TonesHold(0);
}
#endif
