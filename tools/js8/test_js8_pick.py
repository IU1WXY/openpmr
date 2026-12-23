"""js8_pick.py against the list itself and against what test_js8_words.c pins for the radio's own code."""
import os
import re
import sys

import pytest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_tables  # noqa: E402
import js8_pick as P  # noqa: E402
import js8_words  # noqa: E402


@pytest.fixture(scope='module')
def words():
    return P.load()


@pytest.fixture(scope='module')
def corpus(words):
    return P.corpus(words)


def test_grid_rule_every_index(words):
    """both ways over all 262,144 entries: every grid but RR73, and nothing that isn't a grid"""
    grids = 0
    for i, w in enumerate(words):
        if P.GRID.match(w) and w != 'RR73':
            assert P.grid_word(i) == w and P.grid_index(w) == i
            grids += 1
        else:
            assert P.grid_word(i) is None and P.grid_index(w) is None
    assert grids == 17868 and words.index('RR73') == 217


def test_grid_rule_every_grid(words):
    """over all 32,400 grids: an index only where the list has that grid"""
    have = set(words)
    for a in 'ABCDEFGHIJKLMNOPQR':
        for b in 'ABCDEFGHIJKLMNOPQR':
            for n in range(100):
                g = '%s%s%02d' % (a, b, n)
                assert (P.grid_index(g) is not None) == (g in have and g != 'RR73'), g


def test_frames_read_back_whole(corpus):
    """the full list reads every corpus line back from JS8Call's frames, as the app would"""
    for ln, pcs in zip(*corpus):
        assert ''.join(t + ' ' * s for _, s, t in pcs).rstrip() == ln.upper().rstrip()


def test_today_matches_the_c_pins(words, corpus):
    c = open(P.ROOT + '/firmware/test/test_js8_words.c', encoding='utf-8').read()
    cap, lines, marks = (int(re.search(r'#define %s (\d+)' % n, c).group(1)) for n in ('PIN_CAP', 'PIN_Q_LINES', 'PIN_Q_WORDS'))
    ls, sent = corpus
    keep = gen_tables.read_keep(js8_words.KEEP)
    assert len(keep) == cap and not any(P.grid_word(i) for i in keep)
    r = P.score(ls, sent, js8_words.kinds(ls, set(words)), js8_words.held('radio'))
    assert (r[0], r[3]) == (lines, marks)


def test_radio_words_keep_every_character_and_sign(words):
    """what the radio could send with the first 10,800 words it still can: js8_pick.py always()"""
    assert set(P.always(words)) <= gen_tables.read_keep(js8_words.KEEP)


def test_measured_size_is_the_built_size(words):
    items = [(i, words[i]) for i in gen_tables.read_keep(js8_words.KEEP)]
    assert gen_tables.packed_size(gen_tables.pack(items)) == P.size_sorted(items, huff=True)


def test_keep_file_round_trip(tmp_path):
    P.write_keep(str(tmp_path / 'k'), {0, 5, 262143})
    assert gen_tables.read_keep(str(tmp_path / 'k')) == {0, 5, 262143}


def test_cut_is_the_longest_entry(words):
    index = {w: i for i, w in enumerate(words)}
    assert [words[i] for i in P.cut('FN42,', index)] == ['FN42', ',']
    assert P.cut('\x01', index) is None


def test_packed_sizes():
    """by hand: AB, ABC, B in one group"""
    assert P.size_prefix(['AB', 'ABC', 'B']) == (15 + 20 + 10 + 7) // 8 + 3 + 2 + 1 + 3
    # sorted: AB whole (15 bits), ABC shares 2 (4 + 10), B shares none (4 + 10); indices 9, 4, 7 in 4 bits
    assert P.size_sorted([(9, 'AB'), (4, 'ABC'), (7, 'B')]) == (43 + 7) // 8 + 3 + 2 + 2 + 3


def test_send_bits_match_the_c_encoder():
    """jsc_word in js8_msg.c: the first 7 indices one digit, the next 63 two, then 567 three"""
    assert [P.digits(i) for i in (0, 6, 7, 69, 70, 636, 637)] == [5, 5, 9, 9, 13, 13, 17]


def test_fit_stays_in_its_room(words):
    order = list(range(P.G0))
    n = P.fit(order, words, 20000, True)
    size = [P.size_sorted([(i, words[i]) for i in order[:k]], huff=True) for k in (n, n + 200)]
    assert size[0] <= 20000 < size[1]


def test_ranked_keeps_what_the_radio_sends_today(words):
    """whatever the weights: every single character and every entry that isn't plain letters among today's 10,800"""
    rk = set(P.ranked(words, {20000: 1.0}))
    assert all(i in rk or P.grid_word(i) for i in range(10800) if len(words[i]) == 1 or not words[i].isalpha())
