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
 * RIT in receive only (rit_hz: UHSDR's rit_value x 20). */
static inline uint32_t bpf_signal_hz(uint32_t dial, int rx, int32_t rit_hz)
{
    return rx ? (uint32_t)((int32_t)dial + rit_hz) : dial;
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
#endif
