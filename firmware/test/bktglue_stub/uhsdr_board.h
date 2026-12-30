/* SPDX-License-Identifier: GPL-3.0-or-later
 * test_bktone_glue: the registers and the NVIC calls pmr171_bktone_glue.c uses, stood in for. */
#ifndef BKTGLUE_BOARD_H
#define BKTGLUE_BOARD_H
#include <stdint.h>
typedef struct { volatile uint32_t CR1, SR, PSC, ARR, EGR, DIER; } TIM_TypeDef;
typedef struct { volatile uint32_t CTRL, CYCCNT; } DWT_TypeDef;
typedef struct { volatile uint32_t DEMCR; } CoreDebug_TypeDef;
extern TIM_TypeDef tim7;
extern DWT_TypeDef dwt;
extern CoreDebug_TypeDef coredebug;
#define TIM7 (&tim7)
#define DWT (&dwt)
#define CoreDebug (&coredebug)
#define TIM_SR_UIF 1u
#define TIM_EGR_UG 1u
#define TIM_DIER_UIE 1u
#define TIM_CR1_CEN 1u
#define CoreDebug_DEMCR_TRCENA_Msk (1u << 24)
#define DWT_CTRL_CYCCNTENA_Msk 1u
typedef enum { SysTick_IRQn = -1, DMA2_Stream2_IRQn = 58, OTG_FS_IRQn = 67, DMA2_Stream6_IRQn = 69, TIM7_IRQn = 55, EXTI2_IRQn = 8, PendSV_IRQn = -2 } IRQn_Type;
extern uint32_t SystemCoreClock;
void NVIC_SetPriority(IRQn_Type irq, uint32_t p);
uint32_t NVIC_GetPriority(IRQn_Type irq);
uint32_t NVIC_GetEnableIRQ(IRQn_Type irq);
void HAL_NVIC_SetPriority(IRQn_Type irq, uint32_t p, uint32_t sub);
void HAL_NVIC_EnableIRQ(IRQn_Type irq);
void HAL_NVIC_DisableIRQ(IRQn_Type irq);
void HAL_NVIC_ClearPendingIRQ(IRQn_Type irq);
uint32_t HAL_RCC_GetPCLK1Freq(void);
uint32_t HAL_RCC_GetHCLKFreq(void);
extern uint32_t irqs_off;
#define __get_PRIMASK() irqs_off
#define __set_PRIMASK(v) (irqs_off = (v))
#define __disable_irq() (irqs_off = 1u)
#define __DSB() ((void)0)
#define __ISB() ((void)0)
#define __HAL_RCC_TIM7_CLK_ENABLE() ((void)0)
#endif
