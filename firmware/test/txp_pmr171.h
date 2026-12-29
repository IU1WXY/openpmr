/* SPDX-License-Identifier: GPL-3.0-or-later
 * The default TX settings on a PMR-171 (model id 6, variant A 2), whose hardware bound the
 * tests check: txp_settings_default alone names no board, and is refused. */
#ifndef TXP_PMR171_H
#define TXP_PMR171_H
#include "txpolicy.h"
static inline void txp_pmr171_default(txp_settings_t *s)
{
    txp_settings_default(s);
    s->model = 6u;
    s->a = 2u;
}
#endif
