/* SPDX-License-Identifier: GPL-3.0-or-later
 * vu-chip-sound: 1200 baud packets on 2 m and 70 cm by the BK4819's own tones: firmware/bktone's bits on TIM7, one
 * interrupt a bit, each writing 0x71 when the tone changes.
 *
 * SPI2 is shared with the screen, the touch and the NOR flash, all of the main loop. From start to stop it is this
 * file's: the screen's transfers are dropped as in a screen hold, the NOR glue says busy, and the main loop's own
 * writes to the BK4819 (the power loop's 0x36, the unkey) hold the timer's interrupt off for their few microseconds.
 * The interrupt is under the audio's and SysTick's (both 0), so a bit's edge is late by what is left of an audio block.
 */
#include "uhsdr_board.h"
#include "pmr171_bktone_glue.h"

#if defined(PMR171) && PMR171_VU_CHIP_TONES
#include "pmr171_bk4819_glue.h"
#include "bk4819.h"
#include "bktone.h"

#define BKTONE_PSC 10u

void UiLcdHy28_Pmr171_TonesHold(int on);   /* ui_lcd_hy28.c */

static bktone_t bkt;
static volatile uint8_t bkt_own, bkt_irq, bkt_bad;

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
    TIM7->SR = 0;
    bkt_irq = 1;
    const int32_t w = bktone_bit(&bkt);
    if (w >= 0 && Pmr171Bk_WriteKeyed(0x71, (uint16_t)w, 1) != 0)
    {
        bkt_bad = 1;
    }
    if (w == BKTONE_END)
    {
        TIM7->CR1 = 0;
        if (bkt_silence() != 0)
        {
            bkt_bad = 1;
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
    UiLcdHy28_Pmr171_TonesHold(1);
    bkt_own = 1;
    TIM7->CR1 = 0;
    TIM7->PSC = BKTONE_PSC - 1u;
    TIM7->ARR = ticks - 1u;
    TIM7->EGR = TIM_EGR_UG;
    TIM7->SR = 0;
    TIM7->DIER = TIM_DIER_UIE;
    HAL_NVIC_SetPriority(TIM7_IRQn, 1, 0);
    HAL_NVIC_ClearPendingIRQ(TIM7_IRQn);
    HAL_NVIC_EnableIRQ(TIM7_IRQn);
    TIM7->CR1 = TIM_CR1_CEN;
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
    if (bkt.st == BKTONE_RUN)
    {
        (void)bkt_silence();        /* cut short: no steady tone up to the unkey */
        bktone_stop(&bkt);
    }
    bkt_own = 0;
    UiLcdHy28_Pmr171_TonesHold(0);
}
#endif
