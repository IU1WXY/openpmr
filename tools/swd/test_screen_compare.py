import importlib.util
import os
import struct
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("pmr171_screen_compare", os.path.join(HERE, "screen_compare.py"))
cmp_ = importlib.util.module_from_spec(spec)
spec.loader.exec_module(cmp_)


def png(w, h, rows, alpha=False, filters=(0,)):
    """A PNG with each row filtered by the next of `filters` in turn (0-4), for the decoder."""
    bpp = 4 if alpha else 3
    raw, prev = b"", bytearray(w * bpp)
    for y, row in enumerate(rows):
        line = bytearray(c for px in row for c in (px + ((255,) if alpha else ())))
        ft, enc = filters[y % len(filters)], bytearray()
        for x in range(len(line)):
            a = line[x - bpp] if x >= bpp else 0
            b, c = prev[x], (prev[x - bpp] if x >= bpp else 0)
            enc.append((line[x] - (0, a, b, (a + b) >> 1, cmp_.paeth(a, b, c))[ft]) & 0xFF)
        raw += bytes([ft]) + bytes(enc)
        prev = line

    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6 if alpha else 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))


def image(w, h, marks=()):
    rows = [[((x * 7) & 0xFF, (y * 5) & 0xFF, 40) for x in range(w)] for y in range(h)]
    for x, y, c in marks:
        rows[y][x] = c
    return rows


def write(tmp_path, name, data):
    p = str(tmp_path / name)
    with open(p, "wb") as f:
        f.write(data)
    return p


def test_decoder_reads_every_filter_and_rgba(tmp_path):
    rows = image(23, 9)
    for alpha in (False, True):
        p = write(tmp_path, "a.png", png(23, 9, rows, alpha, filters=(0, 1, 2, 3, 4)))
        assert cmp_.read_png(p) == (23, 9, rows)


def test_same_images_have_no_regions(tmp_path, capsys):
    a = write(tmp_path, "a.png", png(40, 30, image(40, 30)))
    b = write(tmp_path, "b.png", png(40, 30, image(40, 30), filters=(4,)))
    assert cmp_.main([a, b]) == 0
    assert "0 of 1200 pixels differ (tolerance 8), in 0 region(s)" in capsys.readouterr().out


def test_two_changed_areas_are_two_regions(tmp_path, capsys):
    marks = [(x, y, (255, 255, 255)) for x in range(2, 6) for y in range(3, 5)] + [(35, 27, (0, 0, 0))]
    a = write(tmp_path, "a.png", png(40, 30, image(40, 30)))
    b = write(tmp_path, "b.png", png(40, 30, image(40, 30, marks)))
    assert cmp_.main([a, b]) == 1
    out = capsys.readouterr().out
    assert "9 of 1200 pixels differ" in out and "2,3,4,2: 8 pixels" in out and "35,27,1,1: 1 pixels" in out
    assert cmp_.main([a, b, "--ignore", "30,20,10,10"]) == 1
    assert "8 of 1200" in capsys.readouterr().out


def test_tolerance_and_tiles(tmp_path):
    base = image(40, 30)
    near = [[(r + 6, g, b) if r < 250 else (r, g, b) for r, g, b in row] for row in base]
    assert cmp_.diff_pixels(base, near, tol=8) == []
    assert len(cmp_.diff_pixels(base, near, tol=4)) > 0
    pts = [(0, 0), (9, 0), (30, 29)]                      # tiles (0,0) and (1,0) touch
    assert cmp_.regions(pts, 8) == [(0, 0, 10, 1, 2), (30, 29, 1, 1, 1)]


def test_size_mismatch_and_bad_file(tmp_path, capsys):
    a = write(tmp_path, "a.png", png(4, 4, image(4, 4)))
    b = write(tmp_path, "b.png", png(5, 4, image(5, 4)))
    assert cmp_.main([a, b]) == 2
    assert cmp_.main([a, write(tmp_path, "c.png", b"nope")]) == 2
    assert "sizes differ" in capsys.readouterr().out
