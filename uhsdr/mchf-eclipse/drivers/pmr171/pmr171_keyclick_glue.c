/* SPDX-License-Identifier: GPL-3.0-or-later
 * PMR-171: the key click on the radio. It is added to the codec's own copy of a received block, after every other
 * reader has had the sound: the decoders, the recorder, the app and USB never hold it. As the stock, only the
 * speaker's side (left) has it, and a closed squelch or a mute in the samples doesn't take it away; the codec's own
 * volume does, so at volume 0 it is silent. Only the receive processor calls Mix, so nothing plays while sending. */
#include "uhsdr_board.h"
#include "drivers/audio/softdds/softdds.h"
#include "pmr171_keyclick_glue.h"
#include "keyclick.h"
#include "bank2.h"

static struct { kclk_t k; soft_dds_t dds; float32_t gain; } kc;   /* dds, gain: taken as a click begins, so a new pitch or level never cuts into one */

static unsigned level(void) { return (ts.flags2 & FLAGS2_KEY_BEEP_ENABLE) ? ts.beep_loudness : 0u; }

BANK2_CODE void Pmr171KeyClick_Ask(void) { kclk_ask(&kc.k, ts.sysclock, ts.txrx_mode != TRX_MODE_RX, level()); }

void Pmr171KeyClick_Mix(AudioSample_t *dst, uint32_t n)
{
    const kclk_run_t run = kclk_block(&kc.k, ts.sysclock, ts.txrx_mode != TRX_MODE_RX, level());
    if (run == KCLK_OFF)
        return;
    if (run == KCLK_START)
    {
        kc.dds.acc = 0u;
        kc.dds.step = ads.beep.step;
        kc.gain = ads.beep_loudness_factor;
    }
    for (uint32_t i = 0; i < n; i++)
    {
        const float32_t t = (float32_t)softdds_nextSample(&kc.dds) * kc.gain * kclk_env(&kc.k);
        int32_t v = (int32_t)(dst[i].l >> AUDIO_BIT_SHIFT) + (int32_t)t;
        v = v > 32767 ? 32767 : v < -32768 ? -32768 : v;
        dst[i].l = (audio_data_t)((uint32_t)v << AUDIO_BIT_SHIFT);
    }
}
