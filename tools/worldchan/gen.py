#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Checks the world's channel lists and builds the three files made from them.

Usage: python3 -I tools/worldchan/gen.py [OUT]   (OUT: a folder to write all three into; default: their own places)
Inputs, edited by hand: lists.tsv (one line a list, in the order shown), channels.tsv (one line a channel) and
sources.tsv (the pages read). Outputs: firmware/worldchan/wc_table.c, web/world-channels.js, docs/world-channels.md.
`make check` makes them again and fails when one differs.

To leave a list out, put # in front of its line in lists.tsv: its channels stay in channels.tsv, unused.
lists.tsv: regions are the radio's regions the list is a plan of (1, 2, 3, CA, US), '-' for a worldwide one; the last
four columns are the raster its channels must sit on, empty for none.
channels.tsv: second_hz is the other frequency of a channel that has two, empty for one; mode FM is a 25 kHz channel
and NFM a 12.5 kHz one; tone in Hz or '-'; data yes: nothing to hear by ear; sure no: one source, not a regulator's."""
import csv, os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
CATEGORIES = ['CB radio', 'Walkie-talkies', 'Marine', 'Weather and time', 'Ham radio', 'Aviation']
REGIONS = {'1': 1, '2': 2, '3': 3, 'CA': 4, 'US': 5}            # TXP_REGION_* in firmware/txpolicy/txpolicy.h
MODES = ['NFM', 'FM', 'AM', 'USB', 'LSB', 'CW']                 # wc_mode_t
JS_MODE = {'NFM': 5, 'FM': 8, 'AM': 4, 'USB': 1, 'LSB': 0, 'CW': 2}   # CHAN_MODES in web/oproto.js
TONES = ['-', '67.0', '74.4', '88.5', '141.3']
NAME_MAX, TITLE_MAX, LISTS_MAX, ROWS_MAX = 12, 35, 126, 256     # 35: a list's line on the radio, beside its count


def read(name):
    with open(os.path.join(HERE, name), encoding='utf-8', newline='') as f:
        return list(csv.DictReader(f, delimiter='\t', quoting=csv.QUOTE_NONE))


def load(lists, rows):
    """The lists kept, in order, each with its rows; the ones left out with # are gone."""
    by = {}
    for r in rows:
        by.setdefault(r['list'], []).append(r)
    return [dict(s, rows=by.get(s['list'], [])) for s in lists if not s['list'].startswith('#')]


def faults(lists, rows, sources):
    """Every fault in the lists, as text; an empty list when they are right."""
    bad, seen, last, grid = [], {}, 0, {}
    src, ids = {s['number'] for s in sources}, [s['list'].lstrip('# ') for s in lists]
    bad += [f'{i}: two lines in lists.tsv' for i in sorted({i for i in ids if ids.count(i) > 1})]
    kept = load(lists, rows)
    if len(kept) > LISTS_MAX:
        bad.append(f'{len(kept)} lists, {LISTS_MAX} at most')
    for s in kept:
        t, g = s['list'], s['regions'].split(',')
        if not (0 < len(s['name']) <= TITLE_MAX and s['name'].isascii() and s['name'].isprintable()):
            bad.append(f'{t}: the name')
        if s['category'] not in CATEGORIES:
            bad.append(f'{t}: category {s["category"]}')
            continue
        if CATEGORIES.index(s['category']) < last:
            bad.append(f'{t}: out of the categories\' order')
        last = CATEGORIES.index(s['category'])
        if not 0 < len(s['rows']) <= ROWS_MAX:
            bad.append(f'{t}: {len(s["rows"])} channels, 1 to {ROWS_MAX} fit')
        if s['regions'] != '-' and (set(g) - set(REGIONS) or g != sorted(set(g), key=lambda x: REGIONS.get(x, 9))):
            bad.append(f'{t}: regions {s["regions"]}')
        if s['first_hz']:
            grid[t] = [int(s[k]) for k in ('first_hz', 'step_hz', 'lowest_hz', 'highest_hz')]
    for i, r in enumerate(rows, 2):
        e = lambda what: bad.append(f"line {i} {r['list']} {r['number']}: {what}")
        n = r['name']
        if r['list'] not in ids:
            e('no such list')
        if not (0 < len(n) <= NAME_MAX and n.isascii() and n.isprintable() and n == n.strip()):
            e('name ' + n)
        if not re.fullmatch(r'[0-9A-Z]{1,5}', r['number']):
            e('number')
        for k in ('number', 'name'):
            if (r['list'], k, r[k]) in seen:
                e(f'{k} {r[k]} twice')
            seen[(r['list'], k, r[k])] = 1
        if r['mode'] not in MODES:
            e('mode')
        if r['tone'] not in TONES:
            e('tone')
        if r['data'] not in ('', 'yes') or r['sure'] not in ('yes', 'no'):
            e('data or sure')
        if not r['source'] or set(r['source'].split(',')) - src:
            e('source')
        if r['second_hz'] == r['rx_hz']:
            e('the second frequency is the first')
        for f in [r['rx_hz']] + ([r['second_hz']] if r['second_hz'] else []):
            if not re.fullmatch(r'\d+', f) or not 100000 <= int(f) <= 2000000000:
                e(f + ' outside 0.1-2000 MHz')
            elif r['list'] in grid:
                a, step, lo, hi = grid[r['list']]
                if (int(f) - a) % step or not lo <= int(f) <= hi:
                    e(f + ' off the grid')
    return bad


def mask_of(s):
    return 0 if s['regions'] == '-' else sum(1 << REGIONS[x] for x in s['regions'].split(','))


# --- the firmware's table: runs of evenly spaced channels -----------------------------------------------------------
def fill(pattern, n):
    return re.sub('[\x01-\x04]', lambda m: f'{n:0{ord(m.group())}d}', pattern)


def patterns(text, n):
    """The ways text can say the number n: itself, or with n in it as \\1 (plain) to \\4 (padded with zeros to 4)."""
    return [text] + [text[:m.start()] + chr(w) + text[m.end():] for w in (4, 3, 2, 1) for m in re.finditer(r'\d+', text) if m.group() == f'{n:0{w}d}']


def runs_of(rows):
    """[(rx, split, step, count, first number, number pattern, name pattern, bits)], the longest run at each row."""
    v = []
    for r in rows:
        rx, d = int(r['rx_hz']), re.search(r'\d+', r['number'])
        v.append((rx, int(r['second_hz']) - rx if r['second_hz'] else 0, int(d.group()) if d else 0, r['number'], r['name'],
                  MODES.index(r['mode']) | (8 if r['data'] else 0) | (0 if r['sure'] == 'yes' else 16) | TONES.index(r['tone']) << 5))
    out, i = [], 0
    while i < len(v):
        rx, split, first, number, name, bits = v[i]
        step = v[i + 1][0] - rx if i + 1 < len(v) else 0
        best = (1, number, name)
        for a in patterns(number, first):
            for b in patterns(name, first):
                n = 1
                while (0 < step < 65536 and i + n < len(v) and n < 255 and v[i + n][:2] == (rx + n * step, split) and v[i + n][5] == bits
                       and v[i + n][3:5] == (fill(a, first + n), fill(b, first + n))):
                    n += 1
                if n > best[0] or (n == best[0] and len(a) + len(b) < len(best[1]) + len(best[2])):
                    best = (n, a, b)
        out.append((rx, split, step if best[0] > 1 else 0, best[0], first, best[1], best[2], bits))
        i += best[0]
    return out


def c_str(t):
    return '"' + ''.join(c if ' ' <= c <= '~' and c not in '"\\?' else f'\\{ord(c):03o}' for c in t) + '\\0"'


def c_table(sets):
    at, runs, heads, size = {}, [], [], 0

    def put(t):
        nonlocal size
        if t not in at:
            at[t] = size
            size += len(t) + 1
        return at[t]
    for s in sets:
        first = len(runs)
        for rx, split, step, count, n, a, b, bits in runs_of(s['rows']):
            runs.append((rx, split, step, put(a + '\0' + b), n, count, bits))
        heads.append((put(s['name']), first, len(runs) - first, len(s['rows']), CATEGORIES.index(s['category']), mask_of(s)))
    assert size < 65536
    o = ['/* SPDX-License-Identifier: GPL-3.0-or-later */',
         '/* The world\'s channel lists, made by tools/worldchan/gen.py from the lists there: never edited by hand.',
         f' * {len(sets)} lists, {sum(len(s["rows"]) for s in sets)} channels, {len(runs)} runs: {len(runs) * 16 + len(sets) * 10 + size + 1 + 2 * len(TONES) + 2} bytes. */',
         '#include "worldchan.h"', '',
         '_Static_assert(sizeof(wc_run_t) == 16 && sizeof(wc_set_t) == 10, "worldchan: the table\'s size");', '',
         f'const uint16_t wc_nsets = {len(sets)};', '',
         f'const uint16_t wc_tones[{len(TONES)}] = {{ {", ".join("0" if t == "-" else str(round(float(t) * 10)) for t in TONES)} }};', '',
         '/* name, first run, runs, channels, category, regions */', f'const wc_set_t wc_sets[{len(sets)}] = {{']
    o += [f'    {{ {a}, {b}, {c}, {d}, {e}, 0x{m:02X} }},   /* {s["name"]} */' for (a, b, c, d, e, m), s in zip(heads, sets)]
    o += ['};', '', '/* first frequency, split, step, text, first number, count, bits */', f'const wc_run_t wc_runs[{len(runs)}] = {{']
    o += [f'    {{ {rx}u, {sp}, {st}, {t}, {n}, {c}, 0x{b:02X} }},' for rx, sp, st, t, n, c, b in runs]
    o += ['};', '', f'const char wc_text[{size + 1}] =']
    o += ['    ' + ' '.join(c_str(x) for x in p.split('\0')) for p in at]
    o[-1] += ';'
    return '\n'.join(o) + '\n'


# --- the app's table and the page ------------------------------------------------------------------------------------
def js_table(sets):
    q = lambda t: "'" + t.replace('\\', '\\\\').replace("'", "\\'") + "'"
    o = ["/* The world's channel lists, made by tools/worldchan/gen.py from the lists there: never edited by hand.",
         ' * A row: number, name, frequency in Hz, the second frequency (0 for one), mode as CHAN_MODES, tone in 0.1 Hz,',
         ' * flags (1 data, 2 not confirmed by a second source), a note. What a row leaves off its end is 0 or empty.',
         ' * regions: a bit for each value of the radio\'s Region setting the list is a plan of, 0 for a worldwide one. */',
         '(function (root) {', "  'use strict';", '  const categories = [' + ', '.join(q(s) for s in CATEGORIES) + '];', '  const lists = [']
    for s in sets:
        o.append(f"    {{ id: {q(s['list'])}, category: {CATEGORIES.index(s['category'])}, name: {q(s['name'])}, about: {q(s['about'])}, regions: {mask_of(s)}, rows: [")
        for r in s['rows']:
            v = [q(r['number']), q(r['name']), r['rx_hz'], r['second_hz'] or '0', str(JS_MODE[r['mode']]),
                 '0' if r['tone'] == '-' else str(round(float(r['tone']) * 10)), str((1 if r['data'] else 0) | (0 if r['sure'] == 'yes' else 2)),
                 q(r['note']) if r['note'] else '0']
            while v[-1] == '0' and len(v) > 5:
                v.pop()
            o.append('      [' + ','.join(v) + '],')
        o.append('    ] },')
    o += ['  ];', '  const api = { categories, lists };', "  if (typeof module !== 'undefined' && module.exports) module.exports = api;",
          '  else root.WorldChannels = api;', "})(typeof self !== 'undefined' ? self : this);"]
    return '\n'.join(o) + '\n'


def page(sets, sources):
    unsure = sum(r['sure'] == 'no' for s in sets for r in s['rows'])
    o = ['# The world\'s channel lists', '',
         '<!-- Made by tools/worldchan/gen.py from the lists in tools/worldchan/: never edited by hand. -->', '',
         f'Every known channel plan, ready to tune: {sum(len(s["rows"]) for s in sets):,} channels in {len(sets)} lists. The plans come from the public pages '
         'named at the end; only frequencies, numbers and tones were taken from them.', '',
         f'A list marked "?" has channels not confirmed by a second source ({unsure} channels in all): each rests on one page that isn\'t a regulator\'s own. '
         'To correct or add a channel, edit `tools/worldchan/channels.tsv`, name its source in `sources.tsv` and run `python3 -I tools/worldchan/gen.py`.', '',
         'Left out on purpose: the whole airband, broadcast bands, repeaters, and trunked, police and company channels.']
    for c in CATEGORIES:
        o += ['', f'## {c}', '', '| List | What it is | Channels | Sources |', '|---|---|---:|---|']
        for s in (s for s in sets if s['category'] == c):
            src = sorted({x for r in s['rows'] for x in r['source'].split(',')}, key=int)
            k = sum(r['sure'] == 'no' for r in s['rows'])
            mark = '' if not k else ' ?' if k == len(s['rows']) else f' ? ({k} of them)'
            o.append(f"| {s['name']}{mark} | {s['about']} | {len(s['rows'])} | {', '.join(src)} |")
    o += ['', '## Sources', '', '| No. | Page | Read |', '|---:|---|---|']
    o += [f"| {s['number']} | [{s['title']}](<{s['address']}>) | {s['read']} |" for s in sources]
    return '\n'.join(o) + '\n'


def made(lists, rows, sources):
    sets = load(lists, rows)
    return {'firmware/worldchan/wc_table.c': c_table(sets), 'web/world-channels.js': js_table(sets), 'docs/world-channels.md': page(sets, sources)}


def main(argv):
    lists, rows, sources = read('lists.tsv'), read('channels.tsv'), read('sources.tsv')
    bad = faults(lists, rows, sources)
    if bad:
        print('\n'.join(bad[:40]), f'\nworld channels: {len(bad)} faults, nothing written', file=sys.stderr)
        return 1
    for path, text in made(lists, rows, sources).items():
        path = os.path.join(argv[1], os.path.basename(path)) if len(argv) > 1 else os.path.join(ROOT, path)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'w', encoding='utf-8', newline='\n') as f:
            f.write(text)
    sets = load(lists, rows)
    print(f'world channels: {sum(len(s["rows"]) for s in sets)} channels, {len(sets)} lists, {len(lists) - len(sets)} left out')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
