/* SPDX-License-Identifier: GPL-3.0-or-later
 * Host stub of the fork's uhsdr_board.h for test_tuner_glue: what the tuner glue uses, nothing else. */
#ifndef TUNG_STUB_UHSDR_BOARD_H
#define TUNG_STUB_UHSDR_BOARD_H
#include <stdint.h>
#include <stdbool.h>
#define TRX_MODE_RX 0
#define TRX_MODE_TX 1
struct stub_ts { uint8_t txrx_mode, tune, tune_power_level, power_level, vswr_protection_threshold, ptt_req, dmod_mode,
                 tx_audio_source; };
/* tune-arms-auto's auto_source_held: test values */
#define DEMOD_DIGI     7
#define TX_AUDIO_MIC   0
#define TX_AUDIO_DIG   3
#define TX_AUDIO_DIGIQ 4
/* pmr171_txswitch_glue.h's inline pin write (relay-rest-hf): never reached here */
typedef struct { uint32_t odr; } GPIO_TypeDef;
extern GPIO_TypeDef stub_gpioa, stub_gpiob, stub_gpioc;
#define GPIOA (&stub_gpioa)
#define GPIOB (&stub_gpiob)
#define GPIOC (&stub_gpioc)
#define GPIO_PIN_1  0x0002u
#define GPIO_PIN_2  0x0004u
#define GPIO_PIN_8  0x0100u
#define GPIO_PIN_9  0x0200u
#define GPIO_PIN_10 0x0400u
#define GPIO_PIN_RESET 0
#define GPIO_PIN_SET   1
void HAL_GPIO_WritePin(GPIO_TypeDef *port, uint32_t pin, int level);
extern struct stub_ts ts;
bool Board_PttDahLinePressed(void);
bool Board_DitLinePressed(void);
#endif
