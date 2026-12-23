#!/usr/bin/env python3
"""Which words of JS8Call's list the radio should keep: the "?" a kept set shows on firmware/test/data/js8_corpus.txt,
and the flash it takes in three packings. It reads the frames JS8Call's full list sends (js8_corpus_full.txt), so it
compiles nothing. Report: docs/reports/js8-words-2.md.
Usage (from the repository root): js8_pick.py [--freq count_1w.txt] [--names FILE,FILE] [--sizes 10800,12000,...]
                                            [--fit BYTES,BYTES,...]
  --freq   words and counts, one pair a line: ranks the pieces JS8Call's encoder cuts them into
  --names  first names, "NAME percent ..." a line (US Census dist.male.first and dist.female.first)
  --fit    also the most words of the ranking that fit in that many bytes of flash
Neither list is in the repository. Without --freq only JS8Call's own order is measured. Weights: MIX below."""
import os
import re
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gen_tables  # noqa: E402
import js8_words  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(HERE))
JS8 = ROOT + '/firmware/third_party/js8call'
DATA = ROOT + '/firmware/test/data'
FULL = 262144
S, C = 7, 9                    # JSC's stop and continue digits (js8_msg.c)
A64 = '0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz-+'

# ---- grids: 17,868 of the 17,869 are one run in index order, 100 squares to a field, the fields in A to Z order.
# 32 accented characters sit inside the run, in the places of BO60 to BO91
G0 = 10144                     # AO00
GFIELDS = ('AO AP BB BK BL BO BP BQ CB CM CN CO CP CQ DB DK DL DM DN DO DP DQ EB EJ EK EL EM EN EO EP EQ FB FC FD FE FF FG '
           'FH FI FJ FK FL FM FN FO FP FQ GF GG GH GI GJ GN GO GP GQ HB HD HH HI HP HQ IB IJ IK IL IM IN IO IP JB JF JG JH '
           'JI JJ JK JL JM JN JO JP JQ KB KC KF KG KH KI KJ KK KL KM KN KO KP KQ LB LC LG LH LI LJ LK LL LM LN LO LP LQ MB '
           'MC ME MJ MK ML MM MN MO MP MQ NB NC NJ NK NL NM NN NO NP NQ OB OC OF OG OI OJ OK OL OM ON OO OP OQ PB PC PF PG '
           'PH PI PJ PK PL PM PN PO PP PQ QB QC QE QF QG QH QI QM QN QO QP QQ RB RE RF RG RH RJ RK RO RP').split()
G1 = G0 + 100 * len(GFIELDS)   # one past RP99
GHOLE = range(10704, 10736)
GRID = re.compile(r'^[A-R]{2}[0-9]{2}$')


def grid_word(i):
    """the grid at index i, or None"""
    if not G0 <= i < G1 or i in GHOLE:
        return None
    return '%s%02d' % (GFIELDS[(i - G0) // 100], (i - G0) % 100)


def grid_index(w):
    """the index of grid w, or None: w isn't one word of the list by this rule"""
    if not GRID.match(w) or w[:2] not in GFIELDS:
        return None
    i = G0 + 100 * GFIELDS.index(w[:2]) + int(w[2:])
    return None if i in GHOLE else i


# ---- the list and JS8Call's encoder and decoder ----
def load():
    jm = open(JS8 + '/jsc_map.cpp', encoding='utf-8').read()
    w = [gen_tables.unesc(s) for s in re.findall(gen_tables.STR + r'\s*(?:/\*.*?\*/)?\s*,\s*\d+\s*,\s*\d+\s*\}', jm[jm.index('map['):])]
    assert len(w) == FULL, len(w)
    return w


def huffman():
    var = open(JS8 + '/varicode.cpp', encoding='utf-8').read()
    return {v: gen_tables.unesc(k) for k, v in re.findall(r'\{\s*' + gen_tables.STR + r'\s*,\s*"([01]+)"\s*\}', gen_tables.block(var, 'hufftable = {'))}


def cut(word, index, longest=26):
    """the indices JS8Call's encoder sends one word as: the longest entry each time"""
    out, p = [], 0
    while p < len(word):
        for n in range(min(longest, len(word) - p), 0, -1):
            i = index.get(word[p:p + n])
            if i is not None:
                break
        else:
            return None
        out.append(i)
        p += n
    return out


def frame_pieces(text, words, huff):
    """a Normal data frame's pieces, (index or -1, separator, text), from its 12 characters"""
    b = ''.join(format(A64.index(c), '06b') for c in text)
    assert b[0] == '1', 'not a data frame'
    jsc, b = b[1] == '1', b[2:b.rindex('0')]
    out, p = [], 0
    if not jsc:
        t = ''
        while p < len(b):
            for n in range(1, len(b) - p + 1):
                if b[p:p + n] in huff:
                    t += huff[b[p:p + n]]
                    p += n
                    break
            else:
                break
        return [(-1, 0, t)]
    base = [0]
    for k in range(7):
        base.append(base[-1] + S * C ** k)
    j = k = 0
    while p + 4 <= len(b):
        v = int(b[p:p + 4], 2)
        p += 4
        if v >= S:
            j, k = j * C + v - S, k + 1
            continue
        sep = p < len(b) and b[p] == '1'
        p += 1
        i = j * S + v + base[k]
        out.append((i, int(sep), words[i]))
        j = k = 0
    return out


def corpus(words):
    lines = [x.rstrip('\n') for x in open(DATA + '/js8_corpus.txt', encoding='latin-1') if x.strip()]
    huff = huffman()
    sent = []
    for x in open(DATA + '/js8_corpus_full.txt', encoding='latin-1'):
        sent.append([p for f in x.rstrip('\n').split('\t')[2:] for p in frame_pieces(f.split(':', 1)[1], words, huff)])
    assert len(lines) == len(sent)
    return lines, sent


def lost_words(pcs, keep):
    """a sent line's words, each with its pieces the set doesn't hold"""
    out, cur, q = [], '', 0
    for i, sep, t in pcs:
        q += i >= 0 and i not in keep
        for c in t + (' ' if sep else ''):
            if c != ' ':
                cur += c
            elif cur:
                out.append((cur, q))
                cur, q = '', 0
    return out + ([(cur, q)] if cur else [])


ORDER = ['callsign', 'grid', 'number', 'mixed', 'abbreviation', 'name', 'word', 'unlisted']


def score(lines, sent, kind_of, keep):
    ql = qw = marks = n = 0
    bad, tot = {}, {}
    for ln, pcs in zip(lines, sent):
        got = lost_words(pcs, keep)
        own = ln.split()
        assert len(own) == len(got), (ln, got)
        marks += sum(q for _, q in got)
        ql += any(q for _, q in got)
        for k, (o, (_, q)) in enumerate(zip(own, got)):
            kd = kind_of(o, k)
            tot[kd] = tot.get(kd, 0) + 1
            n += 1
            if q:
                qw += 1
                bad[kd] = bad.get(kd, 0) + 1
    return ql, qw, n, marks, bad, tot


# ---- the flash a kept set takes ----
def code_bits(ch):
    return 5 if 'A' <= ch <= 'Z' else 13


def size_prefix(kept):
    """#352's packing: words in index order, 8 to a group from a byte's start, and a sorted array of their ranks"""
    pos, groups = 0, []
    for k in range(0, len(kept), 8):
        groups.append(pos)
        pos += (sum(sum(map(code_bits, w)) + 5 for w in kept[k:k + 8]) + 7) // 8
    return pos + 3 + 2 * len(groups) + 4 * (groups[-1] >> 16) + (len(kept) * (len(kept) - 1).bit_length() + 7) // 8 + 3


def size_sorted(items, step=16, huff=False):
    """words in byte order, step to a group; all but a group's first drop the letters shared with the word before (a
    4-bit count). Beside each word its own index in the full list, so any set of words can be kept and there's no index
    map: a received index is found by reading that array through. items: (index, word)"""
    items = sorted(items, key=lambda x: x[1].encode('latin-1'))
    parts = []
    for k, (_, w) in enumerate(items):
        n = 0
        if k % step:
            p = items[k - 1][1]
            while n < min(15, len(p), len(w)) and p[n] == w[n]:
                n += 1
        parts.append((k % step != 0, w[n:]))
    width = {}
    if huff:
        width = huff_widths(parts)
    pos = groups = 0
    for k in range(0, len(parts), step):
        bits = 0
        for shared, t in parts[k:k + step]:
            bits += 4 * shared
            for ch in t:
                bits += width[ch] if ch in width else (width['esc'] + 8 if huff else code_bits(ch))
            bits += width['end'] if huff else 5
        pos += (bits + 7) // 8
        groups += 1
    ib = max(i for i, _ in items).bit_length()
    return pos + 3 + 2 * groups + 4 * (pos >> 16) + (len(items) * ib + 7) // 8 + 3 + (2 * 28 if huff else 0)


def huff_widths(parts):
    import heapq
    n = {'end': len(parts), 'esc': 1}
    for _, t in parts:
        for ch in t:
            k = ch if 'A' <= ch <= 'Z' else 'esc'
            n[k] = n.get(k, 0) + 1
    h = [(v, i, [k]) for i, (k, v) in enumerate(sorted(n.items()))]
    heapq.heapify(h)
    out = dict.fromkeys(n, 0)
    tie = len(h)
    while len(h) > 1:
        a, b = heapq.heappop(h), heapq.heappop(h)
        for k in a[2] + b[2]:
            out[k] += 1
        h = h if not heapq.heappush(h, (a[0] + b[0], tie, a[2] + b[2])) else h
        tie += 1
    return out


def size_mapped(kept):
    """#352's packing of a set that isn't a run of indices: with the smallest index map worked out here, Elias-Fano's 2 +
    log2(range / words) bits a word, its search table not counted. kept: (index, word) in index order"""
    n = len(kept)
    return size_prefix([w for _, w in kept]) + (n * (2 + max(0, (kept[-1][0] // n).bit_length() - 1)) + 7) // 8


# ---- ranking ----
CALLS = ['K', 'N', 'W', 'KB', 'KC', 'KD', 'KE', 'KF', 'KG', 'KI', 'KJ', 'KK', 'KM', 'KN', 'KO', 'AA', 'AB', 'AC', 'AD', 'AE', 'AF', 'AI',
         'VE', 'VA', 'G', 'M', 'DL', 'F', 'I', 'EA', 'SP', 'OK', 'PA', 'ON', 'JA', 'VK', 'ZL', 'PY', 'LU']
# words, first names, callsigns: a round mix near the corpus's; the last tenth goes to JS8Call's own order (1 / (place
# + 50)), which holds the ham abbreviations general English lacks
MIX = (0.80, 0.06, 0.04, 0.10)


def call_words():
    az = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ'
    suf = [a + b + c for a in az for b in az for c in az]
    return [(CALLS[k % len(CALLS)] + str(k * 7 % 10) + s, 1.0) for k, s in enumerate(suf)]


def read_pairs(path):
    out = []
    for x in open(path, encoding='latin-1'):
        f = x.split()
        if len(f) >= 2:
            out.append((f[0].upper(), float(f[1])))
    return out


def cuts(pairs, index):
    """(word, weight) pairs as (the indices JS8Call sends the word as, its share of them all)"""
    tot = sum(v for _, v in pairs)
    return [(frozenset(cut(w, index) or ()), v / tot) for w, v in pairs]


def weigh(groups):
    """each index's weight, the share of all words that need it, over (share, cuts)"""
    w = {}
    for share, cs in groups:
        for c, v in cs:
            for i in c:
                w[i] = w.get(i, 0.0) + share * v
    return w


def own_order(plain):
    v = [1 / (k + 50) for k in range(len(plain))]
    tot = sum(v)
    return [(frozenset([i]), x / tot) for i, x in zip(plain, v)]


def lost_share(cs, keep):
    return sum(v for c, v in cs if not c <= keep)


def digits(i):
    """the bits index i goes on the air as (js8_msg.c, jsc_word): 5, and 4 for each digit before"""
    n, x = 5, i // S
    while x:
        x = (x - 1) // C
        n += 4
    return n


def send_bits(lines, index, keep):
    """bits the corpus's words take when the sender holds only this set"""
    own = {w: i for w, i in index.items() if i in keep}
    return sum(digits(i) for ln in lines for w in ln.upper().split() for i in cut(w, own))


def fit(order, words, room, huff):
    """the most entries of a ranking the sorted packing holds in room bytes"""
    lo, hi = 1000, len(order)
    while hi - lo > 20:
        mid = (lo + hi) // 2
        if size_sorted([(i, words[i]) for i in order[:mid]], huff=huff) <= room:
            lo = mid
        else:
            hi = mid
    return lo // 100 * 100


def always(words):
    """kept whatever the ranking: the first 256 (letters, digits, signs, JS8's own words), and every entry of today's
    10,800 that isn't plain letters, the 32 accented characters among the grids too, so no text the radio can send today
    is refused"""
    return [i for i, w in enumerate(words) if i < 256 or (i < G0 or i in GHOLE) and not re.match(r'^[A-Z]+$', w)]


def ranked(words, weight):
    """indices, best first: weight for each bit it takes"""
    al = always(words)
    s = set(al)
    rest = [i for i in weight if i not in s and grid_word(i) is None]
    rest.sort(key=lambda i: (-weight[i] / (18 + 5 * len(words[i])), i))
    return al + rest


def pct(a, b):
    return '%.1f%%' % (100.0 * a / b) if b else '-'


def main():
    def arg(name):
        return sys.argv[sys.argv.index(name) + 1] if name in sys.argv else None
    words = load()
    index = {w: i for i, w in enumerate(words)}
    sizes = [int(x) for x in (arg('--sizes') or '10800,12000,15000,20000,30000,40000').split(',')]
    lines, sent = corpus(words)
    kind_of = js8_words.kinds(lines, set(words))
    grids = {i for i in range(G0, G1) if grid_word(i)}
    bad = [i for i, w in enumerate(words) if GRID.match(w) and w != 'RR73' and (grid_word(i) != w or grid_index(w) != i)]
    print('grids: %d in the list, %d by the rule, %d wrong, and RR73 at %d' % (sum(1 for w in words if GRID.match(w)), len(grids), len(bad), index['RR73']))
    every = cuts([(a + b + '%02d' % n, 1) for a in 'ABCDEFGHIJKLMNOPQR' for b in 'ABCDEFGHIJKLMNOPQR' for n in range(100)], index)
    names = cuts([p for f in (arg('--names') or '').split(',') if f for p in read_pairs(f)], index)
    freq = cuts(read_pairs(arg('--freq')), index) if arg('--freq') else []
    calls = cuts(call_words(), index)
    plain = [i for i in range(FULL) if grid_word(i) is None]
    rows = [('list order', n, set(range(n)), False) for n in sizes]
    rows += [('list order + grid rule', n, set(plain[:n]) | grids, False) for n in sizes]
    if freq:
        rk = ranked(words, weigh(list(zip(MIX, (freq, names, calls, own_order(plain))))))
        print('ranked: %d entries carry weight' % len(rk))
        more = []
        for room in (int(x) for x in (arg('--fit') or '').split(',') if x):
            more += [(room, h, fit(rk, words, room, h)) for h in (False, True)]
        for room, h, n in more:
            print('fits in %d bytes, %s: %d words' % (room, 'Huffman' if h else '5-bit', n))
        rows += [('ranked + grid rule', n, set(rk[:n]) | grids, True) for n in sorted(set(sizes + [m[2] for m in more]))]
    rows.append(('all', FULL, set(range(FULL)), True))
    print('corpus: %d lines' % len(lines))
    print('| set | words | #352 packing (ranked: and a map) | sorted | sorted, Huffman | lines ? | words ? | marks | most in a line | %s | all grids ? | English | first names | calls | send bits |' % ' | '.join(ORDER))
    for name, n, keep, any_set in rows:
        held = sorted(keep if name == 'list order' else keep - grids)
        it = [(i, words[i]) for i in held]
        # in list order the index is a place in a few runs, so a rank does; the sorted packing then takes ranks too
        ranks = it if any_set else [(k, w) for k, (_, w) in enumerate(it)]
        ql, qw, nw, marks, b, t = score(lines, sent, kind_of, keep)
        most = max(sum(q for _, q in lost_words(p, keep)) for p in sent)
        print('| %s | %d | %s | %d | %d | %s | %s | %d | %d | %s | %s | %s | %s | %s | %d |' % (
            name, n, size_mapped(it) if any_set else size_prefix([w for _, w in it]), size_sorted(ranks), size_sorted(ranks, huff=True), pct(ql, len(lines)), pct(qw, nw), marks, most,
            ' | '.join(pct(b.get(k, 0), t.get(k, 0)) for k in ORDER), pct(lost_share(every, keep), 1),
            pct(lost_share(freq, keep), 1) if freq else '-', pct(lost_share(names, keep), 1) if names else '-', pct(lost_share(calls, keep), 1),
            send_bits(lines, index, keep)), flush=True)
    text = [w for i, w in enumerate(words) if i not in grids]
    raw = '\n'.join(text).encode('latin-1')
    z = zlib.compressobj(9, zlib.DEFLATED, 31)
    print('app: every word but the grids, one a line in list order: %d bytes, gzip %d' % (len(raw), len(z.compress(raw) + z.flush())))
    print('stick: %d records of 32 bytes, %d bytes; as text and 3-byte offsets, %d bytes; %d words of 4 letters' % (
        FULL, 32 * FULL, sum(map(len, words)) + 3 * FULL, sum(len(w) == 4 for w in text)))


if __name__ == '__main__':
    main()
