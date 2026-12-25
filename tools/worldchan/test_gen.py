# SPDX-License-Identifier: GPL-3.0-or-later
"""The checks in gen.py: the lists pass, and each rule broken once is caught by its own words."""
import copy, importlib.util, os, re
import pytest

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location('worldchan_gen', os.path.join(HERE, 'gen.py'))
G = importlib.util.module_from_spec(spec)
spec.loader.exec_module(G)
LISTS, ROWS, SOURCES = G.read('lists.tsv'), G.read('channels.tsv'), G.read('sources.tsv')
CANADA = 'marine-vhf-canada'


def of(name, number=None):
    return [r for r in ROWS if r['list'] == name and number in (None, r['number'])]


def test_the_lists_pass():
    assert G.faults(LISTS, ROWS, SOURCES) == []


@pytest.mark.parametrize('path', ['firmware/worldchan/wc_table.c', 'web/world-channels.js', 'docs/world-channels.md'])
def test_the_files_are_made_from_the_lists(path):
    with open(os.path.join(G.ROOT, path), encoding='utf-8') as f:
        same = f.read() == G.made(LISTS, ROWS, SOURCES)[path]
    assert same, 'run tools/worldchan/gen.py'


@pytest.mark.parametrize('field, value, words', [
    ('name', 'THIRTEEN CHAR', 'name THIRTEEN'), ('name', 'CAF\u00c9', 'name CAF'), ('name', 'CB 02', 'name CB 02 twice'), ('number', '2', 'number 2 twice'),
    ('number', 'one', ' one: number'), ('mode', 'WFM', ': mode'), ('tone', '100.0', ': tone'), ('data', 'no', 'data or sure'), ('sure', '', 'data or sure'),
    ('source', '', ': source'), ('source', '1,999', ': source'), ('second_hz', '26965000', 'the second frequency is the first'),
    ('rx_hz', '99999', 'outside 0.1-2000 MHz'), ('rx_hz', '26966000', 'off the grid'), ('rx_hz', '27415000', 'off the grid'),
    ('second_hz', '26966000', 'off the grid'), ('list', 'cb-wrld', 'no such list')])
def test_a_wrong_channel_is_caught(field, value, words):
    rows = copy.deepcopy(ROWS)
    assert rows[0]['name'] == 'CB 01'
    rows[0][field] = value
    assert any(words in x for x in G.faults(LISTS, rows, SOURCES))


@pytest.mark.parametrize('field, value, words', [
    ('name', 'x' * 36, 'the name'), ('category', 'Taxi', 'category Taxi'), ('regions', 'US,CA', 'regions US,CA'), ('regions', '4', 'regions 4'),
    ('category', 'Aviation', "out of the categories' order"), ('list', 'cb-uk-40', 'two lines in lists.tsv')])
def test_a_wrong_list_is_caught(field, value, words):
    lists = copy.deepcopy(LISTS)
    lists[0][field] = value
    assert any(words in x for x in G.faults(lists, ROWS, SOURCES))


def test_too_many_and_empty_are_caught():
    one = dict(ROWS[0])
    assert any('257 channels' in x for x in G.faults(LISTS[:1], [one] * 257, SOURCES))
    assert any('0 channels' in x for x in G.faults(LISTS[:1], [], SOURCES))
    assert any('126 at most' in x for x in G.faults([dict(LISTS[0], list=f's{n}') for n in range(127)], [], SOURCES))


def test_a_list_is_left_out_by_one_mark():
    lists = copy.deepcopy(LISTS)
    lists[1]['list'] = '#' + lists[1]['list']
    assert G.faults(lists, ROWS, SOURCES) == []
    files = G.made(lists, ROWS, SOURCES)
    assert len(G.load(lists, ROWS)) == len(LISTS) - 1
    assert not [p for p, text in files.items() if LISTS[1]['name'] in text]


def test_canada_as_the_coast_guard_lists_it():
    two = {r['number'] for r in of(CANADA) if r['second_hz']}
    assert {'01', '02', '03', '23', '60', '64'} <= two and not {'04A', '61A', '62A', '64A', '24A', '2006'} & two
    assert len(of(CANADA)) == 67
    assert of(CANADA, '24A')[0]['rx_hz'] == '157200000'
    ais = of(CANADA, '2006')[0]
    assert (ais['rx_hz'], ais['data']) == ('160900000', 'yes')


def test_itu_27_and_28_have_one_frequency():
    for n, hz in (('1027', '157350000'), ('1028', '157400000')):
        assert [(r['rx_hz'], r['second_hz']) for r in of('marine-vhf-international-itu-app-18', n)] == [(hz, '')]


def test_the_categories_and_the_region_lists():
    assert G.CATEGORIES == ['CB radio', 'Walkie-talkies', 'Marine', 'Weather and time', 'Ham radio', 'Aviation']
    first = lambda region: [s['name'] for s in LISTS if region in s['regions'].split(',')]
    assert first('CA') == ['The world 40', 'FRS and GMRS 1 to 22', 'Canada, VHF', 'Weather radio WX1 to WX7', 'Calling channels, North America',
                           'Emergency, the Americas', '60 m, United States and Canada']
    assert 'MURS' in first('US') and 'United States, VHF' in first('US') and 'Canada, VHF' not in first('US')
    assert 'PMR446' in first('1') and 'UHF CB' in first('3')


def test_the_public_files_say_nothing_about_transmitting():
    for path, text in G.made(LISTS, ROWS, SOURCES).items():
        assert not re.findall(r'(?i)transmi|\btx|uplink|legal|permitted', text), path
