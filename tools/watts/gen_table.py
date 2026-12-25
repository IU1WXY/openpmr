#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Builds firmware/wattstab/wattstab_data.h, the built-in power table, from tools/watts/readings.txt.

Usage: python3 -I tools/watts/gen_table.py [OUT] [-v]   (default firmware/wattstab/wattstab_data.h; -v prints it)
Rerun after changing readings.txt or this file; make test checks that a rebuild matches.

A position is the drive as a CW step with a decimal, 25 the most: another mode's step times its level (LEVEL).
Every line between two readings is straight in dB of watts against dB of position.
 Range 1, 12.0 V: set A's readings of 0.01 W up. Where the first of those is over 0.1 W (17 and 10 m: 0.11 and 0.17 W),
   the reading under it too, so 0.1 W is between two readings.
 Range 1, 13.8 V: set B; under its first step, set A's watts times B / A at that step.
 Range 0: set C moved to CW by FM's level (80 m also by the cap it didn't have), from its first reading of 0.5 W up;
   under that, set A's curve moved by the drive that puts it on C's reading nearest 5 W. At each figure the lowest
   position of that, all of set C's readings, and set A's. A band that set C lacks takes set A's.
 60 m, which nobody has measured: at each figure the lower drive of 80 m and 40 m, on every range. The radio caps the
   drive in the 80 m slot only, so 80 m's positions come here times that cap.
A row ends at the band's top: its last reading that is over the one before, and that reading's position.
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
BANDS = [160, 80, 60, 40, 30, 20, 17, 15, 12, 10]         # the drive's band index 0-9 (eepromcal_band_index)
SET_W = [.1, .2, .5, 1, 2, 3, 5, 8, 10, 12, 15, 20]
FLOOR_W, OWN_FROM_W, SHIFT_W = .01, .5, 5
FM_LEVEL = .875                                          # docs/reports/tx-power-b.md; wattstab.c has every mode's
CAP_80M = .7262                                          # EEPROMCAL_CAP_80M
UNIT = 10                                                # a stored position is in 1/10 step


def read(path):
    steps, sets = {}, {}
    for line in open(path):
        f = line.split("#")[0].split()
        if not f:
            continue
        if f[0] == "steps":
            steps[f[1]] = [int(x) for x in f[2:]]
            continue
        watts = [None if x == "-" else float(x) for x in f[2:]]
        assert len(watts) == len(steps[f[0]]), line
        sets[f[0], int(f[1])] = list(zip(steps[f[0]], watts))
    return sets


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


def curves(sets):
    """Per row of the table, per band: a list of curves, the lower of which holds."""
    a = {}
    for b in BANDS:
        if b != 60:
            read_ = [(s, w) for s, w in sets["A", b] if w]
            a[b] = rising(r for r in read_ if r[1] >= FLOOR_W)
            if a[b][0][1] > SET_W[0]:
                a[b].insert(0, [r for r in read_ if r[0] < a[b][0][0]][-1])
    b138 = {}
    for b in a:
        own = sets["B", b]
        ratio = own[0][1] / dict(sets["A", b])[own[0][0]]
        b138[b] = [(s, w * ratio) for s, w in a[b] if s < own[0][0]] + own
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
    for row in ({b: [v] for b, v in a.items()}, {b: [v] for b, v in b138.items()}, c):
        row = dict(row)
        row[60] = [scaled(x, CAP_80M) for x in row[80]] + row[40]
        out.append(row)
    return out


def table(sets):
    rows = []
    for row in curves(sets):
        r = []
        for b in BANDS:
            at, (tp, tw) = lower(row[b])
            pos = [round(at(w) * UNIT) if w < tw else 0 for w in SET_W]
            used = [p for p in pos if p] + [round(tp * UNIT)]
            assert all(x < y for x, y in zip(used, used[1:])) and used[-1] <= 25 * UNIT, (b, used)
            r.append((pos, round(tp * UNIT), round(tw * 100)))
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
    rows = table(read(os.path.join(HERE, "readings.txt")))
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
