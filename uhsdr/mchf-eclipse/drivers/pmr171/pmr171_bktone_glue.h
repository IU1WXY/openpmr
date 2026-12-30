/* SPDX-License-Identifier: GPL-3.0-or-later
 * vu-chip-sound: a packet's tones made by the BK4819 on 2 m and 70 cm (pmr171_bktone_glue.c). Nothing of it is in an
 * image with PMR171_VU_CHIP_TONES 0.
 */
#ifndef PMR171_BKTONE_GLUE_H
#define PMR171_BKTONE_GLUE_H

#include <stddef.h>
#include <stdint.h>
#include "vu_open.h"      /* PMR171_VU_CHIP_TONES */

/* Main loop only. Keyed, with the tone on by the key-up's list: the packet's levels go out, one a bit. SPI2 is its own
 * until the stop: the screen's draws are dropped meanwhile and made again after. 0, or 1 with nothing started */
int  Pmr171BkTone_Start(const uint8_t *lv, size_t nbits);
int  Pmr171BkTone_Done(void);       /* the last bit has gone out */
int  Pmr171BkTone_Failed(void);     /* a write didn't go out: the packet is spoiled */
void Pmr171BkTone_Stop(void);       /* silence, and SPI2 given back; nothing to do when none runs */

/* For pmr171_bk4819_glue.c: 1 inside the bit timer's interrupt; the main loop's own writes hold it off */
int  Pmr171BkTone_InIrq(void);
int  Pmr171BkTone_Hold(void);       /* returns what Pmr171BkTone_Release takes */
void Pmr171BkTone_Release(int was);
/* For the NOR glue: SPI2 is taken */
int  Pmr171BkTone_Owns(void);

#endif
