/* SPDX-License-Identifier: GPL-3.0-or-later
 * The key click's life (keyclick.h). */
#include "keyclick.h"

void kclk_ask(kclk_t *k, uint32_t cs, int sending, unsigned level)
{
    if (sending || level == 0u)
        return;
    k->at = cs;
    k->asked++;
}

kclk_run_t kclk_block(kclk_t *k, uint32_t cs, int sending, unsigned level)
{
    const uint8_t asked = k->asked;
    const int fresh = asked != k->seen;
    k->seen = asked;
    if (sending || cs - k->last > KCLK_GAP_CS)
        k->left = 0u;
    k->last = cs;
    if (k->left != 0u)
        return KCLK_ON;         /* a level just set to 0 lets it fall to its end: cut here it would pop */
    if (!fresh || sending || level == 0u || cs - k->at > KCLK_LATE_CS)
        return KCLK_OFF;
    k->left = KCLK_LEN;
    return KCLK_START;
}

float kclk_env(kclk_t *k)
{
    if (k->left == 0u)
        return 0.0f;
    const unsigned to_end = k->left--, from_start = KCLK_LEN - to_end;   /* 0 on the first sample, 1 left on the last */
    const unsigned edge = from_start < to_end - 1u ? from_start : to_end - 1u;
    if (edge >= KCLK_RAMP)
        return 1.0f;
    const float x = (float)edge / (float)KCLK_RAMP;
    return x * x * (3.0f - 2.0f * x);
}
