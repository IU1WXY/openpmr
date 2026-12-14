/* SPDX-License-Identifier: GPL-3.0-or-later
 * bandfollow (bandpath-fix): the band path follows the signal's frequency, whatever moved it.
 * Part 2: the filters are chosen by the signal (the dial in receive, RIT included; the TX dial in
 * transmit, split and XIT included), never by the LO, which is the dial less the 12 kHz shift: near
 * a filter edge the LO picks the wrong filter (docs/reports/bandpath-fix.md).
 * Every way into a frequency (start-up, the knob, keys, the app, CAT, memories, scan, hop's end)
 * ends in RadioManagement_ChangeFrequency, which applies the band path and the LO together; these
 * checks run after it, each main-loop pass and at key-up, so a way in that skipped the band path,
 * or an apply that failed, is caught at one place. Pure functions: host-tested (test_bandfollow). */
#ifndef BANDFOLLOW_H
#define BANDFOLLOW_H
#include <stdint.h>

/* The signal's frequency for the band path: dial (the TX dial in transmit, XIT already in it), plus
 * RIT in receive only (rit_hz: UHSDR's rit_value x 20), plus the TX carrier's offset from the dial in
 * transmit only (tx_off_hz: CW's shift modes key on the dial plus or minus the sidetone, 750 Hz in
 * tune, txc_cw_offset; part 3, bandpath-review finding 4). */
static inline uint32_t bpf_signal_hz(uint32_t dial, int rx, int32_t rit_hz, int32_t tx_off_hz)
{
    return (uint32_t)((int32_t)dial + (rx ? rit_hz : tx_off_hz));
}

/* The dial the receive band path is set for in a frequency change: the new dial when the LO change
 * executed (lo_done) or none was ever set (tune_old 0), else the dial the LO still has (tune_old). */
static inline uint32_t bpf_rx_path_dial(uint32_t dial, uint32_t tune_old, int lo_done)
{
    return lo_done || tune_old == 0u ? dial : tune_old;
}

/* The band path's frequency after an apply at hz: hz when it applied OK, else 0 (none): a failed coil
 * pulse can leave the low-pass half switched, so no key-up check passes on it (bandpath-review 2). */
static inline uint32_t bpf_applied_hz(uint32_t hz, int apply_ok)
{
    return apply_ok ? hz : 0u;
}

#define BPF_RETRY_MS 250u   /* a failed apply (an expander write, the variant read) is tried again this often */

/* 1 when the band path must be applied again for the signal's frequency (lo_hz: the signal's, named
 * for part 1): in receive, hop not holding the LO on a cell, a frequency set (lo_hz != 0), and the path last applied at another frequency (path_hz,
 * 0 for none since start-up). tried: an apply for this mismatch was tried at last_try_ms (a millisecond
 * clock); it is tried again only BPF_RETRY_MS later. */
static inline int bpf_follow_due(int rx, int hop_running, uint32_t lo_hz, uint32_t path_hz,
                                 int tried, uint32_t now_ms, uint32_t last_try_ms)
{
    if (!rx || hop_running || lo_hz == 0u || lo_hz == path_hz)
    {
        return 0;
    }
    return !tried || (uint32_t)(now_ms - last_try_ms) >= BPF_RETRY_MS;
}

/* 1 when the key-up must be refused: the band path is not the one applied for the TX tune frequency
 * (tx_hz, the TX signal's frequency, bpf_signal_hz) or none was applied (path_hz 0). */
static inline int bpf_tx_mismatch(uint32_t tx_hz, uint32_t path_hz)
{
    return path_hz == 0u || path_hz != tx_hz;
}

/* The key-up's check (part 3, bandpath-review finding 1): the band path is applied for the TX signal
 * (tx_hz) right there when it isn't that frequency's, outside UHSDR's 60 ms LO retune guard, then
 * checked. apply sets the path for hz and returns its frequency after (bpf_applied_hz). 1: refused.
 * Keyed already (keyed, a key-up asked again while keyed: tune on during PTT), checked only, never
 * applied: no relay is switched with drive on (bandpath-review part 2); a mismatch refuses, as a 61. */
typedef uint32_t (*bpf_apply_fn)(uint32_t hz);
static inline int bpf_keyup_refused(uint32_t tx_hz, uint32_t path_hz, int keyed, bpf_apply_fn apply)
{
    if (!keyed && (path_hz == 0u || path_hz != tx_hz))
    {
        path_hz = apply(tx_hz);
    }
    return bpf_tx_mismatch(tx_hz, path_hz);
}

/* The receive dial after a refused key-up, so the dial stays as it was: rx_dial is the dial when the
 * key-up began (in split, the RX VFO's). Keyed before (a key-up asked again while keyed), the dial then
 * held XIT (xit_on_air), taken off as the unkey does, split aside; from receive, the dial as it was,
 * XIT never left added (bandpath-review finding 1). */
static inline uint32_t bpf_refused_dial(uint32_t rx_dial, int keyed_before, int split, int32_t xit_on_air)
{
    return keyed_before && !split ? (uint32_t)((int32_t)rx_dial - xit_on_air) : rx_dial;
}
#endif
