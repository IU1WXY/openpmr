#!/usr/bin/env python3
"""Can an interrupt reach flash bank 2 through a pointer? Part of check 5 of tools/check-pmr171-layout.sh.

Bank 2 (sectors 8-15) stalls while the store in sectors 12-13 erases or programs, so nothing an interrupt, the fault
path or a key-up needs may be there. Check 5 finds a handler that names a bank-2 address itself. This finds one that
names an object which holds such an address: a table in sectors 8-11 read through a pointer in RAM or in bank 1 (the
codec's codebooks, had they moved to sector 8, are read by PendSV that way). It follows the direct calls from every
handler and DMA callback, takes each address those functions load, and looks in the object each one is in, as the
image first sets it, and in every object that one points to. A bank-1 function whose address such an object holds
counts as called, and may then not read bank 2, be in it, or write the store.

Misses: a pointer the running program writes later (into an object that starts without it), an object with no symbol,
an address made by arithmetic from another object's, a word not on a 4-byte boundary.

Usage: python3 -I tools/check-bank2ptr.py <elf> [-v]   (-v: how much was followed)
Ends 0 when no handler gets there, 3 when one does (a line each).
"""
import bisect
import importlib.util
import os
import re
import sys

LO, HI = 0x08100000, 0x08180000                      # the image's part of bank 2, sectors 8-11
HANDLER = re.compile(r"(_(IRQ)?Handler|_DMA[A-Za-z]*(Cplt|Error))(\.|$)")
WRITERS = re.compile(r"(Flash_Erase|Flash_Program|HAL_FLASHEx_Erase|HAL_FLASH_Program|FLASH_Erase_Sector)(\.|$)")
# objects with numbers that only look like such an address: name, and what they are
NOT_POINTERS = {"step_tab": "pairs of 16-bit numbers"}


def romtab():
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "check-romtab.py")
    spec = importlib.util.spec_from_file_location("check_romtab", path)
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


def main():
    rt = romtab()
    im = rt.Image(sys.argv[1])
    objects = sorted(set(im.objects))
    starts = [o[0] for o in objects]

    def object_at(a):
        i = bisect.bisect_right(starts, a) - 1
        while i >= 0 and a - starts[i] < 0x80000:
            if a < starts[i] + objects[i][1]:
                return objects[i]
            i -= 1
            if i < 0 or starts[i] != starts[i + 1]:
                break
        return None

    names = dict(zip(im.starts, im.names))
    code = {}
    for at in im.code:
        code.setdefault(im.function(at)[0], []).append(at)
    via, todo = {}, []
    for a, n in names.items():
        if HANDLER.search(n) and not n.startswith("Reset_Handler"):
            via[a] = n
            todo.append(("f", a))
    seen_objects, fails = {}, set()
    while todo:
        kind, a = todo.pop()
        if kind == "f":
            path = via[a]
            if "(" in path and (LO <= a < HI or WRITERS.match(names[a])):
                fails.add(path + (": code in bank 2" if LO <= a < HI else ": a store write"))
                continue
            for at in code.get(a, ()):
                op, args, _ = im.code[at]
                t = rt.TARGET.search(args)
                if t and re.match(r"b[a-z.]*$|cbn?z$", op):
                    to = im.function(int(t[1], 16))[0]
                    if to not in via and to in names:
                        via[to] = path + " > " + names[to]
                        todo.append(("f", to))
            for _, v in rt.values(im, code.get(a, ())):
                o = object_at(v)
                if "(" in path and LO <= v < HI:         # check 5 follows the direct calls only
                    fails.add("%s, which reads %s" % (path, o[2] if o else "0x%08x" % v))
                if o and o not in seen_objects:
                    seen_objects[o] = path
                    todo.append(("o", o))
            continue
        at, n, name = a
        path = seen_objects[a]
        if name.split(".")[0] in NOT_POINTERS or LO <= at < HI:
            continue                                 # an object in bank 2 itself: check 5's own reads say so
        for w in range((at + 3) & ~3, at + n - 3, 4):
            v = im.word(w)
            if not v:
                continue
            if LO <= v < HI:
                to = object_at(v) or (v, 0, names.get(v & ~1, "0x%08x" % v))
                fails.add("%s, by %s, which holds the address of %s" % (path, name, to[2]))
                continue
            f = v & ~1
            if v & 1 and f in names:
                if f not in via:
                    via[f] = "%s > (%s) %s" % (path, name, names[f])
                    todo.append(("f", f))
                continue
            o = object_at(v)
            if o and o[0] == v and o not in seen_objects:
                seen_objects[o] = "%s, by %s" % (path, name)
                todo.append(("o", o))
    for f in sorted(fails):
        print(f)
    if "-v" in sys.argv[2:]:
        print("followed %d functions and %d objects from the handlers" % (len(via), len(seen_objects)))
    return 3 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
