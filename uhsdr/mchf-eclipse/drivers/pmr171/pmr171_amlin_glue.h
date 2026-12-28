/* SPDX-License-Identifier: GPL-3.0-or-later
 * pmr171_amlin_glue: AM's envelope through the PA's measured curve (firmware/amlin). */
#ifndef PMR171_AMLIN_GLUE_H
#define PMR171_AMLIN_GLUE_H

/* Main loop, after each change of ts.tx_power_factor: the map for the band, the drive and the supply. AM only. */
void Pmr171AmLin_Power(void);
/* The audio interrupt: at each key-up, then a block of audio (1 is 100 % modulation) to the drive (1 the step's). */
void Pmr171AmLin_Start(void);
void Pmr171AmLin_Block(float *a, unsigned n);

#endif
