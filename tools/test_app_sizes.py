"""Host tests for tools/app-sizes.py on a made-up image: python3 -I -m pytest -q tools/test_app_sizes.py"""
import importlib.util
import os
import time

_spec = importlib.util.spec_from_file_location("app_sizes", os.path.join(os.path.dirname(__file__), "app-sizes.py"))
A = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(A)

OBJDUMP = """
Idx Name          Size      VMA       LMA       File off  Algn
  0 .text         00000100  08020000  08020000  00010000  2**2
                  CONTENTS, ALLOC, LOAD, READONLY, CODE
  1 .bank2_ro     00000040  08100000  08100000  00020000  2**2
                  CONTENTS, ALLOC, LOAD, READONLY, DATA
  2 .data         00000010  24000000  08020100  00030000  2**2
                  CONTENTS, ALLOC, LOAD, DATA
  3 .bss          00000020  24000010  08020110  00030010  2**2
                  ALLOC
  4 .fxarena      00000100  30008000  30008000  00040000  2**5
                  ALLOC
  5 .debug_info   00001000  00000000  00000000  00050000  2**0
                  CONTENTS, READONLY, DEBUGGING
"""
R = "/w/uhsdr/mchf-eclipse/"
NM = "\n".join([
    f"08020000 00000040 T ft8_decode\t{R}../../firmware/ft8/ft8.c:12",
    f"08020040 00000020 t Pmr171Ft8_Run\t{R}drivers/pmr171/pmr171_ft8_glue.c:40",
    "08020060 00000020 t tbl.lto_priv.0",
    "08020080 00000010 t lost",
    "08020080 00000010 T _lost_alias",
    "08100000 00000030 r p171_font_x_data.lto_priv.0",
    f"24000000 00000010 d state\t{R}../../firmware/js8/js8.c:3",
    "24000010 ffffff00 B buf",
    "30008000 00000100 b pmr171_fx_arena",
    "00001234 00000800 W text.c.1234abcd",
])
INDEX = {"tbl": {"/firmware/js8/js8_tab.c"}, "p171_font_x_data": {R + "drivers/pmr171/pmr171_font_tables.c"},
         "buf": {"/firmware/ft8/a.c", "/firmware/js8/b.c"}}


def run(nm=NM):
    return A.attribute(A.parse_sections(OBJDUMP), A.parse_nm(nm), INDEX)


def test_totals_match_layout_check():
    _rows, tot = run()
    # bank 1 to the end of .data's image (0x08020110), sectors 8-9 .bank2_ro, RAM .data .bss .fxarena
    assert tot == {"bank1": 0x110, "b2": 0x40, "ram": 0x10 + 0x20 + 0x100}


def test_attribution():
    rows, tot = run()
    assert rows["ft8"] == {"bank1": 0x40 + 0x20, "b2": 0, "ram": 0}  # glue joined to firmware/ft8
    assert rows["js8"] == {"bank1": 0x20 + 0x10, "b2": 0, "ram": 0x10}  # by name, and .data in both
    assert rows["fonts"]["b2"] == 0x30
    assert rows[A.NA_SYM]["bank1"] == 0x10  # alias at one address counted once
    assert rows["shared app arena (.fxarena)"]["ram"] == 0x100
    assert rows[A.NA_SEVERAL]["ram"] == 0x20  # huge size clamped to .bss; small name in 2 parts folded
    assert rows[A.NA_GAP] == {"bank1": 0x110 - 0x60 - 0x20 - 0x10 - 0x10, "b2": 0x10, "ram": 0}
    for c in A.COLS:  # every byte counted once
        assert sum(r[c] for r in rows.values()) == tot[c]


def test_big_name_in_several_parts_keeps_its_row():
    big = OBJDUMP.replace("00000100  08020000", "00000600  08020000").replace("08020100  00030000", "08020600  00030000")
    for size, kept in ((0x400, True), (0x70, False)):
        nm = NM.replace("24000010 ffffff00 B buf", f"08020090 {size:08x} t buf")
        rows, _ = A.attribute(A.parse_sections(big), A.parse_nm(nm), INDEX)
        assert ("ft8 or js8" in rows) == kept
        assert (rows["ft8 or js8"] if kept else rows[A.NA_SEVERAL])["bank1"] == size


def test_base_change():
    rows, tot = run()
    base = run(NM.replace("08020000 00000040 T ft8_decode", "08020000 00000030 T ft8_decode").replace(
        "08100000 00000030 r p171_font_x_data", "08100000 00000030 r gone_tbl"))
    out = A.table(rows, tot, base)
    ft8 = next(x for x in out.splitlines() if x.startswith("ft8 "))
    assert ft8.split()[-3:] == ["+16", "0", "0"]
    assert any(x.startswith("fonts ") and x.split()[-3:] == ["0", "+48", "0"] for x in out.splitlines())
    top = A.table(rows, tot, base, top=2).splitlines()
    assert len(top) == 4 and top[-1].startswith("total")


def test_index_sources(tmp_path):
    d = tmp_path / "firmware" / "js8"
    d.mkdir(parents=True)
    (d / "js8.c").write_text("static const uint8_t tbl[4] BANK2_RO = {1,2};\nextern int x;\nint f(void);\n"
                             "void g(void)\n{\n    static int h[3];\n    y = 2;\n}\n"
                             "static const char big[] __attribute__((section(\".bank2_ro\"))) = \"a\";\n")
    (tmp_path / "firmware" / "build").mkdir()
    (tmp_path / "firmware" / "build" / "js8_tables.c").write_text("const unsigned char js8_blob[3] = {0};\n")
    idx = A.index_sources(str(tmp_path))
    assert {"tbl", "g", "h", "big", "js8_blob"} <= set(idx) and not {"x", "f", "y"} & set(idx)
    assert A.part_of("/firmware/build/js8_tables.c", {"js8"}) == "js8"
    assert A.part_of("/firmware/build/sub/ft8g_src.c", {"ft8"}) == "ft8"


def test_no_slow_regex():
    t = time.time()
    A.DEF_RE.match("A" * 60 + " " + "BCD_EF " * 40 + "x")
    assert time.time() - t < 0.5
