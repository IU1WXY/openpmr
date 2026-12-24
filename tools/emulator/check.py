#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Starts the firmware in the emulator and checks the picture, the knob and a key, in about a minute.

    python3 tools/emulator/check.py [firmware.elf]
"""
import time, urllib.request
import emu


def get(path, timeout=15):
    return urllib.request.urlopen("http://127.0.0.1:1710" + path, timeout=timeout).read()


def part(f, y0, y1, x0, x1):
    return b"".join(f[640 * y + 2 * x0:640 * y + 2 * x1] for y in range(y0, y1))


freq = lambda f: part(f, 24, 52, 0, 175)      # the big frequency digits
title = lambda f: part(f, 57, 70, 24, 200)    # where a menu's title bar comes up


def tap(key):
    get(f"/key?{key}=1"); time.sleep(.15); get(f"/key?{key}=0"); time.sleep(1.2)


def settled():
    """The picture once the frequency has stood still for a second: turns queue up."""
    a = get("/frame")
    for _ in range(20):
        time.sleep(1)
        a, b = get("/frame"), a
        if freq(a) == freq(b):
            return a
    raise SystemExit("the frequency never came to rest")


def check():
    get("/stat", 90)                              # answers once Renode has compiled the models and started
    t = time.time()
    for _ in range(30):
        a = get("/frame")
    print("frame: %.0f ms" % ((time.time() - t) / 30 * 1000))
    assert len(a) == 153600, "no picture"
    end = time.time() + 45                        # the start-up screen ignores the knob, so try until it works
    while time.time() < end:
        a = settled()
        get("/turn?5"); b = settled()
        get("/turn?-5"); c = settled()
        if freq(a) != freq(b) and freq(a) == freq(c):
            break
    else:
        raise SystemExit("turning the knob forth and back did not change and restore the frequency")
    tap("MODE")
    c = get("/frame")
    changed = sum(x != y for x, y in zip(title(a), title(c))) / len(title(a))
    assert changed > .6, "MODE opened no menu (%.2f)" % changed
    tap("MODE")
    assert title(get("/frame")) != title(c), "MODE did not close the menu"
    print("ok: picture, knob both ways, MODE menu opens and closes")


emu.main(check)
