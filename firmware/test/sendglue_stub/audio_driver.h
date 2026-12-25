/* SPDX-License-Identifier: GPL-3.0-or-later
 * Host stub: the TX path's rate and the FT8 glue's TX audio entry. The sample type and its scale are the radio's own. */
#ifndef SENDGLUE_STUB_AUDIO_H
#define SENDGLUE_STUB_AUDIO_H
#include "uhsdr_board.h"
#define AUDIO_SAMPLE_RATE (48000)
#include "build/audio_bits.h"
void Pmr171Ft8_TxAudio(AudioSample_t *a, uint16_t n);
#endif
