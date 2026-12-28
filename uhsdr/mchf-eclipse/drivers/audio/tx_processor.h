/*  -*-  mode: c; tab-width: 4; indent-tabs-mode: t; c-basic-offset: 4; coding: utf-8  -*-  */
/************************************************************************************
 **                                                                                 **
 **                                        UHSDR                                    **
 **               a powerful firmware for STM32 based SDR transceivers              **
 **                                                                                 **
 **---------------------------------------------------------------------------------**
 **                                                                                 **
 **  File name:                                                                     **
 **  Description:                                                                   **
 **  Last Modified:                                                                 **
 **  Licence:		GNU GPLv3                                                      **
 ************************************************************************************/

#ifndef __TX_PROCESSOR_H
#define __TX_PROCESSOR_H

#include "uhsdr_board_config.h"
#include "uhsdr_types.h"
#include "audio_driver.h" // for types

// the most a voice's peak may be in SSB, FreeDV and AM, 1 the step's drive: any time, from the main loop. Outside
// 0.1 to 1.6, or NaN, it is TX_CEILING_VOICE; 1.6 is as before the limiter. A new figure takes 2 ms to act: the sound
// already waiting keeps the old one. So when the drive goes up as the ceiling comes down, set the ceiling, wait over
// 2 ms, then the drive; when the drive comes down as the ceiling goes up, the drive first
#define TX_CEILING_VOICE    1.037f
extern volatile float32_t tx_voice_ceiling;

void TxProcessor_Init(void);
void TxProcessor_Set(uint8_t dmod_mode);
void TxProcessor_PrepareRun(void);
void TxProcessor_Run(AudioSample_t * const srcCodec, IqSample_t * const dst, AudioSample_t * const audioDst, uint16_t blockSize, bool external_mute);
#endif
