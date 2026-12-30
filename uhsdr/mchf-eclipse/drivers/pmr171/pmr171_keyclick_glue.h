/* SPDX-License-Identifier: GPL-3.0-or-later
 * PMR-171: the key click's sound (firmware/keys/keyclick.h). */
#ifndef PMR171_KEYCLICK_GLUE_H
#define PMR171_KEYCLICK_GLUE_H

#include "drivers/audio/audio_driver.h"

void Pmr171KeyClick_Ask(void);                               /* AudioManagement_KeyBeep: main loop only */
void Pmr171KeyClick_Mix(AudioSample_t *dst, uint32_t n);     /* the receive sound interrupt, on the codec's block */

#endif
