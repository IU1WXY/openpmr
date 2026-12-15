#!/usr/bin/env python3
"""Regions that differ between two PNGs of the screen: A/B between builds, or a read-back
(run.py screen) against panelsim's render. Exit 0 when none differ, 1 when some do, 2 on error.

  screen_compare.py A.png B.png [--tol 8] [--tile 8] [--ignore x,y,w,h ...]

--tol is per channel: the read-back has 6 bits a channel and panelsim's RGB565 5 or 6, so the
same colour can differ by a few counts. Differing pixels are grouped by tiles; tiles that touch
(8 neighbours) make one region, given as its bounding box and its count of differing pixels."""
import argparse
import struct
import sys
import zlib


def paeth(a, b, c):
    p = a + b - c
    pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
    return a if pa <= pb and pa <= pc else (b if pb <= pc else c)


def read_png(path):
    """(w, h, rows of (r, g, b)) for an 8-bit RGB or RGBA PNG, not interlaced."""
    with open(path, "rb") as f:
        d = f.read()
    if d[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("%s: not a PNG" % path)
    i, idat, hdr = 8, b"", None
    while i < len(d):
        n, t = struct.unpack(">I4s", d[i:i + 8])
        body = d[i + 8:i + 8 + n]
        if t == b"IHDR":
            hdr = struct.unpack(">IIBBBBB", body)
        elif t == b"IDAT":
            idat += body
        i += 12 + n
    if hdr is None:
        raise ValueError("%s: no IHDR" % path)
    w, h, depth, ctype, _, _, inter = hdr
    if depth != 8 or ctype not in (2, 6) or inter:
        raise ValueError("%s: only 8-bit RGB or RGBA, not interlaced (depth %d, type %d)"
                         % (path, depth, ctype))
    bpp, raw = (3 if ctype == 2 else 4), zlib.decompress(idat)
    stride, prev, rows, p = w * bpp, bytearray(w * bpp), [], 0
    for _ in range(h):
        ft, line = raw[p], bytearray(raw[p + 1:p + 1 + stride])
        p += 1 + stride
        for x in range(stride):
            a = line[x - bpp] if x >= bpp else 0
            b, c = prev[x], (prev[x - bpp] if x >= bpp else 0)
            line[x] = (line[x] + (0, a, b, (a + b) >> 1, paeth(a, b, c))[ft]) & 0xFF
        rows.append([tuple(line[x * bpp:x * bpp + 3]) for x in range(w)])
        prev = line
    return w, h, rows


def parse_box(s):
    x, y, w, h = (int(v, 0) for v in s.split(","))
    return x, y, w, h


def diff_pixels(a, b, tol=8, ignore=()):
    out = []
    for y, (ra, rb) in enumerate(zip(a, b)):
        for x, (pa, pb) in enumerate(zip(ra, rb)):
            if any(abs(u - v) > tol for u, v in zip(pa, pb)) and not any(
                    bx <= x < bx + bw and by <= y < by + bh for bx, by, bw, bh in ignore):
                out.append((x, y))
    return out


def regions(points, tile=8):
    """[(x, y, w, h, count)], the groups of touching tiles, top to bottom, left to right."""
    tiles = {}
    for x, y in points:
        tiles.setdefault((x // tile, y // tile), []).append((x, y))
    seen, out = set(), []
    for t in sorted(tiles, key=lambda t: (t[1], t[0])):
        if t in seen:
            continue
        seen.add(t)
        todo, pts = [t], []
        while todo:
            tx, ty = todo.pop()
            pts += tiles[(tx, ty)]
            for dx in (-1, 0, 1):
                for dy in (-1, 0, 1):
                    nb = (tx + dx, ty + dy)
                    if nb in tiles and nb not in seen:
                        seen.add(nb)
                        todo.append(nb)
        xs, ys = [p[0] for p in pts], [p[1] for p in pts]
        out.append((min(xs), min(ys), max(xs) - min(xs) + 1, max(ys) - min(ys) + 1, len(pts)))
    return sorted(out, key=lambda r: (r[1], r[0]))


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("a")
    ap.add_argument("b")
    ap.add_argument("--tol", type=int, default=8, help="per-channel difference allowed (default 8)")
    ap.add_argument("--tile", type=int, default=8, help="grouping tile in pixels (default 8)")
    ap.add_argument("--ignore", action="append", default=[], type=parse_box,
                    help="x,y,w,h left out of the comparison (the scope, say); repeatable")
    args = ap.parse_args(argv)
    try:
        wa, ha, a = read_png(args.a)
        wb, hb, b = read_png(args.b)
    except (OSError, ValueError, zlib.error) as e:
        print("screen_compare: %s" % e)
        return 2
    if (wa, ha) != (wb, hb):
        print("screen_compare: sizes differ: %dx%d and %dx%d" % (wa, ha, wb, hb))
        return 2
    pts = diff_pixels(a, b, args.tol, args.ignore)
    rs = regions(pts, args.tile)
    print("%d of %d pixels differ (tolerance %d), in %d region(s)" % (len(pts), wa * ha, args.tol, len(rs)))
    for x, y, w, h, n in rs:
        print("  %d,%d,%d,%d: %d pixels" % (x, y, w, h, n))
    return 1 if rs else 0


if __name__ == "__main__":
    sys.exit(main())
