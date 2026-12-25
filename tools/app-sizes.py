#!/usr/bin/env python3
"""What each app and part takes of the radio's flash and RAM, from a firmware ELF.

  tools/app-sizes.py ELF [--base ELF] [--top N] [--src DIR] [--markdown]

Bank 1 is sectors 1-7 (0x08020000-0x080fffff), sectors 8-11 are 0x08100000-0x0817ffff; the totals
are the layout check's (tools/check-pmr171-layout.sh check 5): bank 1 from 0x08020000 to the end of
the last loadable section below 0x08100000, sectors 8-11 the sum of the loadable sections there.
RAM is every allocated section outside flash (.data counts in bank 1 for its image and in RAM).

Attribution, per symbol of `arm-none-eabi-nm -S -l` (the build writes no map file):
1. the source file nm gives (from the debug info) names the part: firmware/<dir>, the fork's
   drivers/pmr171/pmr171_<x>_glue.c (joined to firmware/<x> when that part is in the image),
   UHSDR's drivers/<dir>, ST's HAL, CMSIS and USB library, newlib, libgcc, fonts;
2. a symbol with no file (mostly static tables) is looked up by name in the sources under --src
   (definitions at the start of a line in firmware/ and uhsdr/mchf-eclipse/); found in one part,
   it goes there; in several, to a row naming them all;
3. the rest is "not attributed": symbols found nowhere, and bytes no symbol covers (padding,
   alignment, literal pools, linker fill).
LTO: a function inlined into another counts in the caller's part; a symbol LTO renamed
(.lto_priv.N, .constprop.N, .isra.N, .part.N, .cold) keeps its file, and is looked up by its
base name. Bytes are never counted twice: overlapping symbols (aliases) count once.
"""
import argparse
import os
import re
import subprocess
import sys

APP_LO, B2_LO, B2_HI = 0x08020000, 0x08100000, 0x08180000
FLASH_LO, FLASH_HI = 0x08000000, 0x08200000
COLS = ("bank1", "b2", "ram")
NA_SEVERAL = "not attributed: name defined in several parts"
FOLD = 1024  # a row "a or b" under this many bytes in all goes into NA_SEVERAL
NA_SYM, NA_GAP = "not attributed: symbol with no source", "not attributed: no symbol (padding, fill)"


def parse_sections(text):
    """objdump -h text -> [(name, size, vma, lma, load)] for allocated sections of non-zero size."""
    out, cur = [], None
    for line in text.splitlines():
        m = re.match(r"\s*\d+\s+(\S+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s", line)
        if m:
            cur = (m.group(1), int(m.group(2), 16), int(m.group(3), 16), int(m.group(4), 16))
            continue
        if cur and "ALLOC" in line:
            if cur[1]:
                out.append(cur + ("LOAD" in line,))
        cur = None
    return out


def parse_nm(text):
    """nm -S -l text -> [(addr, size, type, name, file or None)]."""
    out = []
    for line in text.splitlines():
        p = line.split(None, 4)
        if len(p) < 4 or not re.fullmatch(r"[0-9a-f]+", p[0]) or not re.fullmatch(r"[0-9a-f]+", p[1]):
            continue
        name, rest = p[3], p[4] if len(p) > 4 else ""
        f = re.sub(r":\d+$", "", rest.strip()) or None
        out.append((int(p[0], 16), int(p[1], 16), p[2], name, f))
    return out


def totals(sections):
    """The layout check's bank 1 and sectors 8-11 figures, and RAM."""
    end1, b2, ram = APP_LO, 0, 0
    for name, size, vma, lma, load in sections:
        if load and APP_LO <= lma < B2_LO:
            end1 = max(end1, lma + size)
        elif load and B2_LO <= lma < B2_HI:
            b2 += size
        if not FLASH_LO <= vma < FLASH_HI:
            ram += size
    return {"bank1": end1 - APP_LO, "b2": b2, "ram": ram}


def section_cols(sec):
    name, size, vma, lma, load = sec
    cols = []
    if load and APP_LO <= lma < B2_LO:
        cols.append("bank1")
    elif load and B2_LO <= lma < B2_HI:
        cols.append("b2")
    if not FLASH_LO <= vma < FLASH_HI:
        cols.append("ram")
    return cols


def base_name(name):
    return re.sub(r"\.\d+$", "", re.split(r"\.(?:lto_priv|constprop|isra|part|cold|localalias)\b", name)[0])


def part_of(path, apps):
    """A source path -> its part's name; apps is the set of firmware/<dir> parts in the image."""
    p = os.path.normpath(path)
    b = os.path.basename(p)
    if "/firmware/build/" in p:  # a generated file: the app its name starts with (js8_tables.c, ft8g_src.c)
        t = re.match(r"[A-Za-z0-9]*", b).group(0)
        return t if t in apps else t[:-1] if t.endswith("g") and t[:-1] in apps else "generated: " + b
    m = re.search(r"/firmware/third_party/([^/]+)/", p)
    if m:
        return m.group(1) + " (third party)"
    m = re.search(r"/firmware/([^/]+)/", p)
    if m:
        return m.group(1)
    if "font" in b.lower() or "/fonts/" in p:
        return "fonts"
    m = re.search(r"/drivers/pmr171/pmr171_(\w+?)_glue\.[ch]$", p)
    if m:
        return m.group(1) if m.group(1) in apps else m.group(1) + " glue"
    if "/drivers/pmr171/" in p:
        return "pmr171 drivers (fork)"
    if "STM32H7xx_HAL_Driver" in p:
        return "ST HAL"
    if "/CMSIS/" in p:
        return "CMSIS (DSP, core)"
    if "/Middlewares/" in p:
        return "ST USB library"
    m = re.search(r"/mchf-eclipse/drivers/([^/]+)/", p)
    if m:
        return "UHSDR " + m.group(1)
    m = re.search(r"/mchf-eclipse/(basesw|hardware|misc|src)/", p)
    if m:
        return "UHSDR " + m.group(1)
    if "/mchf-eclipse/" in p:
        return "UHSDR other"
    if "newlib" in p:
        return "C library (newlib)"
    if "libgcc" in p or "/gcc-" in p:
        return "libgcc"
    return "other: " + (os.path.basename(os.path.dirname(p)) or b)


DEF_RE = re.compile(r"^(?:(?!extern\b|typedef\b|return\b|else\b)[A-Za-z_][^;{}()=]*?[\s*])?\**([A-Za-z_]\w*)"
                    r"\s*(?:\[[^\]]*\]\s*)*(?:(?:[A-Z_][A-Z0-9_]*\b(?:\([^()]*\))?|__attribute__\s*\(\([^;]*?\)\))\s*)*"
                    r"(=|;|\(|\{)")
# symbols whose source the build generates, named where a checked file says what they are
KNOWN = {"pmr171_fwprog_blob": "fwupdate writer (fwprog blob)"}  # tools/check-pmr171-layout.sh check 7
MAX_PARTS = 3  # a name defined in more parts than this is too common to place


def index_sources(src):
    """name -> set of files defining it at the start of a line, in firmware/ and uhsdr/mchf-eclipse/."""
    idx = {}
    gen = {}
    for top in ("firmware", "uhsdr/mchf-eclipse", "firmware/build"):
        into = gen if top == "firmware/build" else idx
        for d, dirs, files in os.walk(os.path.join(src, top)):
            dirs[:] = [x for x in dirs if not x.startswith(".") and x not in ("test", "tests", "build")]
            for f in files:
                if not f.endswith((".c", ".h")):
                    continue
                path = os.path.join(d, f)
                try:
                    lines = open(path, errors="replace").read().splitlines()
                except OSError:
                    continue
                for line in lines:
                    if line[:1].isspace():  # indented: only a static or const definition in a function
                        if not re.match(r"\s+(?:static|const)\b", line):
                            continue
                        line = line.lstrip()
                    m = DEF_RE.match(line[:300])  # the head of a definition; long table lines cost time
                    if not m or (m.group(2) == "(" and line.rstrip().endswith(";")):
                        continue
                    into.setdefault(m.group(1), set()).add("/" + os.path.relpath(path, src))
    for k, v in gen.items():  # generated files (firmware/build) only for names found nowhere else
        idx.setdefault(k, v)
    return idx


def attribute(sections, symbols, index):
    """-> ({part: {col: bytes}}, totals). Each byte of a section counts once, to the first symbol over it."""
    apps = set()
    for s in symbols:
        if s[4]:
            m = re.search(r"/firmware/([^/]+)/", os.path.normpath(s[4]))
            if m and m.group(1) != "third_party":
                apps.add(m.group(1))
    rows, unplaced = {}, []

    def add(part, cols, n):
        r = rows.setdefault(part, dict.fromkeys(COLS, 0))
        for c in cols:
            r[c] += n

    for sec in sections:
        name, size, vma, lma, load = sec
        cols = section_cols(sec)
        if not cols:
            continue
        if name == ".fxarena":  # one buffer the apps share (linker script)
            add("shared app arena (.fxarena)", cols, size)
            continue
        inside = [s for s in symbols if s[1] and vma <= s[0] < vma + size]
        # biggest first at one address; then one with a file, then a name not starting with '_'
        inside.sort(key=lambda s: (s[0], -s[1], s[4] is None, s[3].startswith("_")))
        covered = vma
        for addr, n, _t, sym, f in inside:
            end = min(addr + n, vma + size)
            start = max(addr, covered)
            if end <= start:
                continue
            if base_name(sym) in KNOWN:
                part = KNOWN[base_name(sym)]
            elif f:
                part = part_of(f, apps)
            else:
                files = index.get(base_name(sym), set())
                parts = sorted({part_of(x, apps) for x in files})
                part = " or ".join(parts) if 0 < len(parts) <= MAX_PARTS else NA_SYM
                if part == NA_SYM:
                    unplaced.append((end - start, sym))
            add(part, cols, end - start)
            covered = end
    for p in [p for p in rows if " or " in p and sum(rows[p].values()) < FOLD]:
        add(NA_SEVERAL, COLS, 0)
        for c in COLS:
            rows[NA_SEVERAL][c] += rows[p][c]
        del rows[p]
    tot = totals(sections)
    counted = {c: sum(r[c] for r in rows.values()) for c in COLS}
    gap = {c: tot[c] - counted[c] for c in COLS}
    if any(gap.values()):
        rows[NA_GAP] = gap
    attribute.unplaced = sorted(unplaced, reverse=True)
    return rows, tot


def order(rows):
    return sorted(rows, key=lambda p: (-(rows[p]["bank1"] + rows[p]["b2"]), -rows[p]["ram"], p))


def fmt(n, sign=False):
    return (f"{n:+,}" if sign else f"{n:,}") if n or not sign else "0"


def table(rows, tot, base=None, top=None, markdown=False):
    head = ["Part", "Bank 1", "Sectors 8-11", "RAM"]
    if base is not None:
        brows, btot = base
        head += ["Bank 1 change", "8-11 change", "RAM change"]
    keys = order(rows)
    if base is not None:
        keys += [p for p in order(brows) if p not in rows]
    if top:
        keys = keys[:top]
    lines = []
    zero = dict.fromkeys(COLS, 0)

    def row(label, r, b):
        cells = [label] + [fmt(r[c]) for c in COLS]
        if b is not None:
            cells += [fmt(r[c] - b[c], True) for c in COLS]
        return cells

    body = [row(p, rows.get(p, zero), None if base is None else brows.get(p, zero)) for p in keys]
    body.append(row("total", tot, None if base is None else btot))
    if markdown:
        lines.append("| " + " | ".join(head) + " |")
        lines.append("|---|" + "---:|" * (len(head) - 1))
        lines += ["| " + " | ".join(c) + " |" for c in body]
    else:
        w = [max(len(x[i]) for x in [head] + body) for i in range(len(head))]
        for c in [head] + body:
            lines.append("  ".join(c[0].ljust(w[0]) if i == 0 else c[i].rjust(w[i]) for i in range(len(c))))
    return "\n".join(lines)


def load(elf, index):
    sec = parse_sections(subprocess.run(["arm-none-eabi-objdump", "-h", elf], check=True,
                                        capture_output=True, text=True).stdout)
    syms = parse_nm(subprocess.run(["arm-none-eabi-nm", "-S", "-l", "--size-sort", elf], check=True,
                                   capture_output=True, text=True).stdout)
    return attribute(sec, syms, index)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("elf")
    ap.add_argument("--base", help="an older ELF: show the change per row")
    ap.add_argument("--top", type=int, help="only the N biggest rows (and the total)")
    ap.add_argument("--src", default=os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
                    help="source tree for symbols with no file (default: this repository)")
    ap.add_argument("--markdown", action="store_true")
    ap.add_argument("--unplaced", type=int, default=0, help="list the N biggest symbols not attributed")
    a = ap.parse_args(argv)
    index = index_sources(a.src)
    rows, tot = load(a.elf, index)
    unplaced = attribute.unplaced
    base = load(a.base, index) if a.base else None
    print(table(rows, tot, base, a.top, a.markdown))
    na = sum(rows.get(k, {}).get(c, 0) for k in (NA_SYM, NA_SEVERAL, NA_GAP) for c in ("bank1", "b2"))
    fl = tot["bank1"] + tot["b2"]
    print(f"not attributed: {na:,} B of {fl:,} B of flash ({100 * na / fl:.1f}%)" if fl else "no flash sections")
    if a.unplaced:
        print("biggest symbols not attributed: " + ", ".join(f"{s} {n:,}" for n, s in unplaced[:a.unplaced]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
