/* SPDX-License-Identifier: GPL-3.0-or-later
 * The speaker's squelch outside FM (firmware/rxsql) on the receive audio interrupt. A decoder, the app and the computer
 * hear all the time: only what goes to the codec is quieted. */
#ifndef PMR171_RXSQL_GLUE_H
#define PMR171_RXSQL_GLUE_H
#include <stdbool.h>
#include <stdint.h>
#define PMR171_RXSQL_MAX 20
extern uint8_t pmr171_rxsql;   /* EEPROM_PMR171_RXSQL: 0 off (the default), 1-20 */
void Pmr171RxSql_Feed(const float *i, const float *q, uint32_t n, uint32_t fs);   /* the filter's output, ahead of the AGC */
bool Pmr171RxSql_Cut(const float *l, const float *r, float *cut_l, float *cut_r, uint32_t n);   /* false: nothing to take off */
#endif
