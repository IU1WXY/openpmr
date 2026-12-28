#!/usr/bin/env python3
"""Are the tables the image keeps in RAM built, and only read after that? Check 8 of tools/check-pmr171-layout.sh.

drivers/pmr171/pmr171_romtab.c holds constant tables once and builds them in ITCM at start (.romtab in the linker
script); nothing else fills them. In an image that has any, this fails unless:
 - main calls Pmr171RomTab_Start,
 - every way from the reset to that call goes through Pmr171Fault_StartCount, so a fault while the tables are built
   counts as a start that didn't finish, and the third in a row opens the update writer (docs/serial-update.md),
 - no code that can run before the call holds the address of a table, or of a constant that points to one: the
   rescue screen and the start of the update writer included, which run instead of it,
 - Pmr171RomTab_Start stores 64 bits at a time (ITCM's error-correcting bits are unset after power-on, so its first
   write must be of its own width).

It follows the linked code one instruction at a time from Reset_Handler and the .init_array functions: both ways at a
condition, into each call and on after it, and stops at a call of Pmr171RomTab_Start. A function with a jump table is
taken whole. A call through a pointer can't be followed: it fails, but for POINTER_CALLS below.
Misses: a table reached from the address of another object beside it, and an interrupt (none is on this early).

Usage: python3 -I tools/check-romtab.py <elf> [-v]   (-v: the functions that can run before the tables are built)
Ends 0 when all of it holds or the image has no such table, 3 when not.
"""
import bisect
import re
import struct
import subprocess
import sys

BUILDER, COUNTER = "Pmr171RomTab_Start", "Pmr171Fault_StartCount"
# __libc_init_array runs .init_array, followed here from its list; go (pmr171_fwprog.c) jumps into the update writer,
# a program linked on its own that knows no table of ours (layout check 7) and doesn't come back
POINTER_CALLS = {"__libc_init_array", "go"}
COND = "(?:eq|ne|cs|hs|cc|lo|mi|pl|vs|vc|hi|ls|ge|lt|gt|le)"
LINE = re.compile(r"^\s*([0-9a-f]+):\t(\S+)(?:\t(.*))?$")
TARGET = re.compile(r"\b([0-9a-f]+) <")
LITERAL = re.compile(r"@ \(([0-9a-f]+) ?<?")


def run(*command):
    return subprocess.run(command, capture_output=True, text=True, check=True).stdout


def base(name):
    return name.split(".")[0]


class Image:
    def __init__(self, path):
        with open(path, "rb") as f:
            data = f.read()
        off = struct.unpack_from("<I", data, 32)[0]
        size, count = struct.unpack_from("<HH", data, 46)
        self.parts = []                                  # (address, bytes) of what the image loads
        for i in range(count):
            s = struct.unpack_from("<10I", data, off + i * size)
            if s[1] != 8 and s[2] & 2 and s[5]:          # not NOBITS, allocated
                self.parts.append((s[3], data[s[4]:s[4] + s[5]]))
        self.symbol, self.objects = {}, []
        for line in run("arm-none-eabi-readelf", "-sW", path).splitlines():
            p = line.split()
            if len(p) < 8 or not re.fullmatch(r"[0-9a-f]{8}", p[1]) or p[6] == "UND":
                continue
            at, n = int(p[1], 16), int(p[2], 0)
            self.symbol[p[7]] = at
            if p[3] == "OBJECT" and n:
                self.objects.append((at, n, p[7]))
        self.code, self.starts, self.names = {}, [], []
        last = None
        for line in run("arm-none-eabi-objdump", "-d", "--no-show-raw-insn", path).splitlines():
            head = re.match(r"^([0-9a-f]+) <(.+)>:$", line)
            if head:
                self.starts.append(int(head[1], 16))
                self.names.append(head[2])
                continue
            m = LINE.match(line)
            if not m:
                last = None if line.startswith("Disassembly") else last
                continue
            at = int(m[1], 16)
            self.code[at] = [m[2], m[3] or "", None]
            if last is not None:
                self.code[last][2] = at
            last = at

    def word(self, at):
        for start, data in self.parts:
            if start <= at and at + 4 <= start + len(data):
                return struct.unpack_from("<I", data, at - start)[0]
        return None

    def function(self, at):
        i = bisect.bisect_right(self.starts, at) - 1
        return (self.starts[i], self.starts[i + 1] if i + 1 < len(self.starts) else 1 << 32, self.names[i])


def walk(im, roots, stop):
    """(addresses run, calls of a stop function as (from, name), pointer calls), from the roots by direct code."""
    seen, stopped, pointers, todo, whole = set(), set(), set(), list(roots), set()
    while todo:
        at = todo.pop()
        if at in seen or at not in im.code:
            continue
        seen.add(at)
        op, args, after = im.code[at]
        name = op.split(".")[0]
        go_on = True
        t = TARGET.search(args)
        if re.fullmatch("(b|bl|blx)%s?" % COND, name) or name in ("cbz", "cbnz"):
            if t:
                to = int(t[1], 16)
                start, _, target = im.function(to)
                if to == start and base(target) in stop:
                    stopped.add((im.function(at)[2], base(target)))
                    go_on = name not in ("b", "bl")      # after its call the tables are there
                else:
                    todo.append(to)
                    go_on = go_on and name != "b"
            else:
                pointers.add(im.function(at)[2])         # blx rN
        elif re.fullmatch("bx%s?" % COND, name):
            if args.strip() != "lr":
                pointers.add(im.function(at)[2])
            go_on = name != "bx"
        elif name in ("tbb", "tbh") or re.match(r"(mov|add|ldr)[a-z]*$", name) and args.startswith("pc,") and "[sp]" not in args:
            start, end, target = im.function(at)
            if start not in whole:
                whole.add(start)
                if base(target) == "main":
                    pointers.add("main (a jump table)")
                a = start
                while a is not None and a < end:
                    if not im.code[a][0].startswith("."):
                        todo.append(a)
                    a = im.code[a][2]
            go_on = False
        elif name == "udf" or (name in ("pop", "ldmia", "ldr") and re.search(r"\bpc\b", args.split("[")[0]) and "@ (" not in args):
            go_on = False
        if go_on and after is not None:
            todo.append(after)
    return seen, stopped, pointers


def values(im, seen):
    """(function, value) of every address the code that ran can have loaded: a literal, or a movw and movt pair."""
    for at in seen:
        op, args, _ = im.code[at]
        m = LITERAL.search(args)
        if m and op.startswith("ldr"):
            for k in range(2 if op.startswith("ldrd") else 1):
                v = im.word(int(m[1], 16) + 4 * k)
                if v is not None:
                    yield im.function(at)[2], v
        m = re.match(r"(\w+), #(\d+)", args)
        if m and op.startswith("movt"):
            start, _, name = im.function(at)
            for a in range(at - 2, start - 1, -2):
                low = im.code.get(a)
                if low and low[0].startswith("movw") and low[1].startswith(m[1] + ", #"):
                    yield name, int(m[2]) << 16 | int(re.match(r"\w+, #(\d+)", low[1])[1])
                    break


def main():
    path, verbose = sys.argv[1], "-v" in sys.argv[2:]
    im = Image(path)
    lo, hi = im.symbol.get("_sromtab"), im.symbol.get("_eromtab")
    if lo is None or hi is None or lo == hi:
        return 0                                         # no such tables in this image
    fails = []
    roots = [im.symbol["Reset_Handler"] & ~1]
    for first, end in (("__preinit_array_start", "__preinit_array_end"), ("__init_array_start", "__init_array_end")):
        for at in range(im.symbol.get(first, 0), im.symbol.get(end, 0), 4):
            v = im.word(at)
            if v:
                roots.append(v & ~1)
    seen, calls, pointers = walk(im, roots, {BUILDER})
    if not calls:
        fails.append("the tables in RAM are never built: nothing calls %s after the reset" % BUILDER)
    else:
        for name in sorted({c for c, _ in calls if base(c) != "main"}):
            fails.append("%s is called from %s, not from main" % (BUILDER, name))
        if not fails and walk(im, roots, {BUILDER, COUNTER})[1] & {(c, BUILDER) for c, _ in calls}:
            fails.append("%s can run before %s: a fault in it would never open the update writer" % (BUILDER, COUNTER))
    names = {base(im.function(a)[2]) for a in seen}
    for name in sorted(p for p in pointers if base(p) not in POINTER_CALLS):
        fails.append("%s calls through a pointer before the tables are built: can't be followed" % name)
    tables = {at: name for at, _, name in im.objects if lo <= at < hi}
    held = []                                            # constants that hold a table's address
    for at, n, name in im.objects:
        if not lo <= at < hi:
            for a in range((at + 3) & ~3, at + n - 3, 4):
                if im.word(a) in tables:
                    held.append((at, n, "%s, which points to %s" % (name, tables[im.word(a)])))
                    break
    reads = set()
    for name, v in values(im, seen):
        if lo <= v < hi:
            reads.add((name, next((t for at, n, t in im.objects if at <= v < at + n), "a table in RAM")))
        for at, n, what in held:
            if at <= v < at + n:
                reads.add((name, what))
    for name, what in sorted(reads) if calls else ():
        fails.append("%s can run before the tables are built and reads %s" % (name, what))
    if BUILDER in im.symbol:
        start, end, _ = im.function(im.symbol[BUILDER] & ~1)
        if not any(start <= a < end and im.code[a][0].startswith("strd") for a in im.code):
            fails.append("%s has no 64-bit store: ITCM must be cleared in its own width first" % BUILDER)
    for f in fails:
        print(f)
    if verbose:
        print("before the tables: %d functions: %s" % (len(names), " ".join(sorted(names))))
    return 3 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
