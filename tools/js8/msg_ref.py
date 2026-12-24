#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""msg_ref.py WORK [--write]: JS8Call's own message code (msg_ref.cpp) against ours, for the check characters it puts at
the end of MSG, MSG TO:, QUERY, QUERY CALL, QUERY MSGS and CMD.

Builds msg_ref in the folder WORK, makes the frames of the texts below with it, and reads them back with it. --write puts
them in firmware/test/data/js8_checked.txt, which test_js8 holds js8_build and the joiner to. Without it the file must be
what JS8Call makes today. Needs Qt 6 Core and g++ on a PC; the test itself needs neither."""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
FW = os.path.join(HERE, '..', '..', 'firmware')
CALL = os.path.join(FW, 'third_party', 'js8call')
DATA = os.path.join(FW, 'test', 'data', 'js8_checked.txt')
# submode numbers as JS8Call has them: 0 Normal, 1 Fast, 4 Slow
ROWS = [(0, 'K1ABC', t) for t in (
    'VE1ABC MSG MEET AT THE CLUB AT NINE TONIGHT', 'VE1ABC MSG HI', 'VE1ABC MSG 7134 6051', 'VE1ABC MSG',
    'VE1ABC MSG WHAT IS YOUR ANTENNA?', 'VE1ABC MSG TO: K2DEF CALL ME AT NOON', 'VE1ABC QUERY CALL W1AW?', 'VE1ABC QUERY MSGS',
    'VE1ABC QUERY MSG 12', 'VE1ABC CMD LIGHTS ON', 'VE1ABC GRID FN74', 'VE1ABC INFO 10 W AND A DIPOLE', 'VE1ABC STATUS HOME ALL DAY',
    'VE1ABC HEARING W1AW K2DEF', 'VE1ABC HELLO DAVE', 'VE1ABC SNR -12', 'VE1ABC MSG CAF\u00c9 AT NINE',
    'VE3/K2DEF MSG THE ROAD IS CLOSED', '@ALLCALL MSG NET AT 1900',
    'VE1ABC MSG THE BRIDGE IS OUT, GO BY THE NORTH ROAD AND CALL WHEN YOU ARE AT THE LAKE. BRING WATER')]
ROWS += [(0, 'VE3/K1ABC', 'VE1ABC MSG THE ROAD IS CLOSED'), (1, 'K1ABC', 'VE1ABC MSG MEET AT THE CLUB AT NINE TONIGHT'),
         (1, 'K1ABC', 'VE1ABC CMD LIGHTS ON'), (1, 'K1ABC', 'VE1ABC INFO 10 W AND A DIPOLE'), (4, 'K1ABC', 'VE1ABC MSG WATER IS LOW 28')]


def build(work):
    os.makedirs(work, exist_ok=True)
    out = os.path.join(work, 'msg_ref')
    if os.path.exists(out) and os.path.getmtime(out) > os.path.getmtime(os.path.join(HERE, 'msg_ref.cpp')):
        return out
    qt = subprocess.run(['pkg-config', '--cflags', '--libs', 'Qt6Core'], check=True, capture_output=True, text=True).stdout.split()
    moc = os.path.join(work, 'moc_varicode.cpp')
    subprocess.run(['/usr/lib/qt6/moc', '-I' + CALL, os.path.join(CALL, 'varicode.h'), '-o', moc], check=True, timeout=60)
    src = [os.path.join(CALL, f) for f in ('varicode.cpp', 'decodedtext.cpp', 'jsc.cpp', 'jsc_list.cpp', 'jsc_map.cpp')]
    subprocess.run(['g++', '-std=c++20', '-O1', '-fPIC', '-w', '-DQT_NO_DEBUG_OUTPUT', '-I' + CALL, os.path.join(HERE, 'msg_ref.cpp'), moc, *src,
                    '-o', out, *qt], check=True, timeout=900)
    return out


def run(ref, args, text):
    env = dict(os.environ, LC_ALL='C.UTF-8')
    return subprocess.run([ref, *args], input=text, check=True, capture_output=True, text=True, encoding='utf-8', timeout=120, env=env).stdout


def main():
    ref = build(sys.argv[1])
    lines = ''.join(run(ref, ['build', str(s), call, 'FN20'], t + '\n') for s, call, t in ROWS)
    said = run(ref, ['read'], lines).splitlines()
    for row, got in zip(ROWS, said):
        print(row[0], row[1], row[2], '->', got)
    dropped = [g for g in said if not g.startswith('kept')]
    lines = ''.join('%s|%s\n' % (a, b.split('|', 1)[1]) for a, b in zip(lines.splitlines(), said))   # and what it reads: the command, the text
    if '--write' in sys.argv:
        with open(DATA, 'w', encoding='utf-8') as f:
            f.write(lines)
    else:
        with open(DATA, encoding='utf-8') as f:
            if f.read() != lines:
                sys.exit('js8_checked.txt is not what JS8Call makes')
    if dropped:
        sys.exit('JS8Call dropped %d of its own' % len(dropped))
    print(len(said), 'texts, all kept by JS8Call')


if __name__ == '__main__':
    main()
