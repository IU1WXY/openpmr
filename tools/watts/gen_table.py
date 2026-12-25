#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Builds firmware/wattstab/wattstab_data.h, the built-in power table, from tools/watts/readings.txt.

Usage: python3 -I tools/watts/gen_table.py [OUT] [-v]   (default firmware/wattstab/wattstab_data.h; -v prints it)
Rerun after changing readings.txt or this file; make test checks that a rebuild matches.

A position is the drive as a CW step with a decimal, 25 the most: another mode's step times its level (LEVEL).
Every line between two readings is straight in dB of watts against dB of position.
 Range 1, 12.0 V: set A's readings of 0.01 W up; each band's first is under 0.1 W.
 Range 1, 13.8 V: set B; under its first step, set A's watts times B / A at that step.
 Range 0: set C moved to CW by FM's level (80 m also by the cap it didn't have), from its first reading of 0.5 W up;
   under that, set A's curve moved by the drive that puts it on C's reading nearest 5 W. At each figure the lowest
   position of that, all of set C's readings, and set A's. A band that set C lacks takes set A's.
 60 m has two slots (the ALL band plan's edge between them is 5.3515 MHz). The 60 m slot has no drive cap, and its own
   pre-PA setting from the radio's calibration, so one drive gives other watts there than in the 80 m slot.
   Its row is set D's, read in it. Under D's first reading and over its last: set A's 60 m and 40 m, each moved by the
   drive that puts it on that reading, the lower position of the two; no watts over set A's most on 60 m.
   13.8 V: set D's and set A's watts times 80 m's B / A at the same drive; it ends where the 12.0 V row does.
   Range 0 has no 60 m reading: at each figure the lower drive of its 80 m, its 40 m and range 1's 60 m slot.
 80 m: set A read 60 m at 5.3320 MHz, in this slot: no drive is over the one those readings give for the figure either.
A row ends at the band's top: its last reading that is over the one before, and that reading's position.
Positions are rounded down to 1/10 step, then lowered where the straight line between two of them would be over a
   reading's own position (hold): the watts asked at a reading are never more than that by the readings.
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
BANDS = [160, 80, 60, 40, 30, 20, 17, 15, 12, 10]         # the drive's band index 0-9 (eepromcal_band_index)
SET_W = [.1, .2, .5, 1, 2, 3, 5, 8, 10, 12, 15, 17, 20]
FLOOR_W, OWN_FROM_W, SHIFT_W = .01, .5, 5
FM_LEVEL = .875                                          # docs/reports/tx-power-b.md; wattstab.c has every mode's
CAP_80M = .7262                                          # EEPROMCAL_CAP_80M
UNIT = 10                                                # a stored position is in 1/10 step


def read(path):
    """The sets, (set, band) to [(step, watts)], and the drives read with them, (set, band) to {step: drive}."""
    steps, sets, drives = {}, {}, {}
    for line in open(path):
        f = line.split("#")[0].split()
        if not f:
            continue
        if f[0] == "steps":
            steps[f[1]] = [int(x) for x in f[2:]]
            continue
        drive = f[0] == "drive"
        name, bands, *values = f[drive:]
        got = [None if x == "-" else float(x) for x in values]
        assert len(got) == len(steps[name]), line
        for b in bands.split(","):
            to = (drives if drive else sets).setdefault((name, int(b)), {})
            assert not set(to) & set(steps[name]), line
            to.update(zip(steps[name], got))
    return {k: sorted(v.items()) for k, v in sets.items()}, drives


def between(xs, ys, x):
    for a, b, c, d in zip(xs, xs[1:], ys, ys[1:]):
        if a <= x <= b:
            return c * (d / c) ** (math.log(x / a) / math.log(b / a))
    raise ValueError(x)


def rising(points):
    out = []
    for p, w in points:
        if p <= 25 and (not out or w > out[-1][1]):
            out.append((p, w))
    return out


def watts_at(curve, p):
    return between(*zip(*curve), p)


def position(curve, w):
    """The position for w; None over the curve's top. A pair is a curve to use under the other's first watts."""
    if isinstance(curve, tuple):
        curve = curve[0] if w < curve[1][0][1] else curve[1]
    if w > curve[-1][1]:
        return None
    return between([y for _, y in curve], [x for x, _ in curve], max(w, curve[0][1]))


def scaled(curve, k):
    if isinstance(curve, tuple):
        return tuple(scaled(c, k) for c in curve)
    return [(p * k, w) for p, w in curve]


def lower(curves):
    """The lower position of the curves at each figure, and the end: the highest top, at its lowest position."""
    def at(w):
        return min((p for p in (position(c, w) for c in curves) if p is not None), default=None)
    top = max((c[1] if isinstance(c, tuple) else c)[-1][1] for c in curves)
    return at, (at(top), top)


def hold(row, marks, at, digit):
    """Lowers the row's figures, [position in units, watts], till no line between two is over at() at the marks. Of the
    two figures beside a mark, the one that then falls the fewest dB short of its watts moves. digit: set C's watts have
    one digit under 10 W and none after it over, so half of the last one is let by."""
    def short(i):
        p, lo, hi = (row[i][0] - 1) / UNIT, SET_W[0] / 10, row[i][1]
        if i == len(row) - 1 or (i and row[i][0] - 1 <= row[i - 1][0]):
            return math.inf
        for _ in range(40):
            mid = math.sqrt(lo * hi)
            lo, hi = (mid, hi) if at(mid) <= p else (lo, mid)
        return row[i][1] / lo
    for w in sorted(marks):
        most = at(min(row[-1][1], w + (0 if not digit else .05 if w < 10 else .5))) * UNIT + 1e-6
        i = next(i for i in range(1, len(row)) if row[i][1] >= w)
        while between([y for _, y in row], [p for p, _ in row], w) > most:
            row[min(i - 1, i, key=short)][0] -= 1


def slot60(step, d60, d80):
    """The position in the 60 m slot that gives the drive read on 60 m at this step of the 80 m slot."""
    return step * d60[step] / d80[step] * CAP_80M


def cut(curve, w):
    """The curve up to w."""
    end = position(curve, w)
    return curve if end is None else [r for r in curve if r[1] < w] + [(end, w)]


def extended(own, near, k):
    """own, a band's readings, with near's shape beyond both ends: moved by k[0] under them and by k[1] over them."""
    (p0, w0), (p1, w1) = own[0], own[-1]
    return ([(p, w) for p, w in scaled(near, k[0]) if p < p0 and w < w0] + own
            + [(p, w) for p, w in scaled(near, k[1]) if p1 < p <= 25 and w > w1])


def curves(sets, drives):
    """Per row of the table, per band: a list of curves, the lower of which holds."""
    a = {b: rising(r for r in sets["A", b] if r[1] and r[1] >= FLOOR_W) for b in BANDS}
    assert all(c[0][1] < SET_W[0] for c in a.values())
    d60, d80, a80 = drives["A", 60], drives["A", 80], dict(sets["A", 80])
    up80 = {s: w / a80[s] for s, w in sets["B", 80]}

    def up(curve):
        """12.0 V's watts at 13.8 V: 80 m's gain at the same drive."""
        ss, ks = sorted(up80), [up80[s] for s in sorted(up80)]
        return [(p, w * between(ss, ks, min(max(p / CAP_80M, ss[0]), ss[-1]))) for p, w in curve]
    a60 = [(slot60(s, d60, d80), w) for s, w in a.pop(60)]
    b138 = {}
    for b in a:
        own = sets["B", b]
        ratio = own[0][1] / dict(sets["A", b])[own[0][0]]
        b138[b] = [(s, w * ratio) for s, w in a[b] if s < own[0][0]] + own
    d60_own = rising(r for r in sets["D", 60] if r[1] and r[1] >= FLOOR_W)

    def slot_row(near60, near40, ours):
        most = max(near60[-1][1], ours[-1][1])
        rows = []
        for near, base in ((near60, a60), (near40, a[40])):
            k = [p / (position(base, w) or math.inf) for p, w in (d60_own[0], d60_own[-1])]     # 12.0 V's, for both
            rows.append(cut(extended(ours, near, k), most))
        return rows
    c = {}
    for b in a:
        if ("C", b) not in sets:
            c[b] = [a[b]]
            continue
        raw = [(s * FM_LEVEL / (CAP_80M if b == 80 else 1), w) for s, w in sets["C", b] if w]
        near = min(raw, key=lambda r: abs(math.log(r[1] / SHIFT_W)))
        shift = near[0] / position(a[b], near[1])
        own = rising(r for r in raw if r[1] >= OWN_FROM_W)
        c[b] = [(scaled(a[b], shift), own), rising(raw), a[b]]
    out = []
    c[60] = [scaled(x, CAP_80M) for x in c[80]] + c[40]
    d12, d138 = slot_row(a60, a[40], d60_own), slot_row(up(a60), b138[40], up(d60_own))
    for row, r60, slot in (({b: [v] for b, v in a.items()}, a60, d12), ({b: [v] for b, v in b138.items()}, up(a60), d138),
                           (c, a60, c.pop(60))):
        out.append(({60: slot, **row}, {80: [scaled(r60, 1 / CAP_80M)]}))
    return out


def table(sets, drives):
    rows = []
    for row, also in curves(sets, drives):
        r = []
        for b in BANDS:
            _, (tp, tw) = lower(row[b])
            all_ = row[b] + also.get(b, [])
            at, _ = lower(all_)
            if len(rows) == 1 and tp > (end := rows[0][len(r)][1] / UNIT):      # both supplies' rows end at one position
                lo, tp = SET_W[0], end
                for _ in range(60):
                    mid = (lo + tw) / 2
                    lo, tw = (mid, tw) if at(mid) <= tp else (lo, mid)
                tw = math.floor(lo * 100) / 100
            used = [[math.floor(at(w) * UNIT + 1e-6), w] for w in SET_W if w < tw] + [[math.floor(tp * UNIT + 1e-6), tw]]
            if len(rows) == 2:              # range 0 never takes more drive than range 1 at 12.0 V
                used = [[min(p, q or p), w] for (p, w), q in zip(used, rows[0][len(r)][0] + [0])]
            hold(used, {w for c in all_ for part in (c if isinstance(c, tuple) else (c,)) for _, w in part
                        if SET_W[0] < w < tw}, at, len(rows) == 2)
            assert all(x[0] < y[0] for x, y in zip(used, used[1:])) and used[-1][0] <= 25 * UNIT, (b, used)
            pos = [p for p, _ in used[:-1]]
            r.append((pos + [0] * (len(SET_W) - len(pos)), used[-1][0], round(tw * 100)))
        rows.append(r)
    return rows


NAMES = ["range 1 at 12.0 V", "range 1 at 13.8 V", "range 0"]


def text(rows):
    o = ["/* Made by tools/watts/gen_table.py from tools/watts/readings.txt: don't edit. Positions in 1/%d step at the" % UNIT,
         " * figures of wattstab_set_cw (0: over the band's top), then the band's top: position, 0.01 W. */",
         "#define WATTSTAB_UNIT %d" % UNIT,
         "static const uint16_t wattstab_set_cw[WATTSTAB_POINTS] = { %s };   /* 0.01 W */"
         % ", ".join(str(round(w * 100)) for w in SET_W),
         "WATTSTAB_BANK2 static const wattstab_band_t wattstab_rows[%d][WATTSTAB_BANDS] = {" % len(rows)]
    for name, r in zip(NAMES, rows):
        o.append("  { /* %s */" % name)
        for b, (pos, tp, tw) in zip(BANDS, r):
            o.append("    { { %s }, %d, %d },   /* %d m */" % (", ".join("%d" % p for p in pos), tp, tw, b))
        o.append("  },")
    return "\n".join(o + ["};", ""])


def main(args):
    rows = table(*read(os.path.join(HERE, "readings.txt")))
    if "-v" in args:
        for name, r in zip(NAMES, rows):
            print(name, *SET_W)
            for b, (pos, tp, tw) in zip(BANDS, r):
                print("%4d m " % b, " ".join("%.1f" % (p / UNIT) if p else "T" for p in pos),
                      "| top %.1f W at %.1f" % (tw / 100, tp / UNIT))
        args = [x for x in args if x != "-v"]
        if not args:
            return
    out = args[0] if args else os.path.join(ROOT, "firmware/wattstab/wattstab_data.h")
    with open(out, "w") as f:
        f.write(text(rows))


if __name__ == "__main__":
    main(sys.argv[1:])
