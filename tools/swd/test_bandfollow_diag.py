# SPDX-License-Identifier: GPL-3.0-or-later
"""bandpath-fix: diag reads the band path's last applied frequency and the receive LO's, and flags them apart."""
import importlib.util
from pathlib import Path

HERE = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("swd_run_bf", HERE / "run.py")
run = importlib.util.module_from_spec(spec)
spec.loader.exec_module(run)


def rw(applied, lo):
    return [14, 0, 0, applied, 0x01000101, applied, lo]


def test_the_14_dec_reading_is_flagged():
    lines = run.band_lines(None, rw(6991000, 3491000))
    assert lines[-1] == ("band path for the LO: applied 6991000 Hz, LO 3491000 Hz, "
                         "apart (expected only while keyed or Hop runs)")
    found = run.problems_of(lines)
    assert "band path not the LO's" in found
    assert "applied 6991000 Hz, LO 3491000 Hz" in found["band path not the LO's"][1]


def test_none_applied_since_start_up_is_flagged():
    assert "band path not the LO's" in run.problems_of(run.band_lines(None, rw(0, 3491000)))


def test_matching_and_no_lo_are_not_flagged():
    for a, lo, state in ((3491000, 3491000, "matches"), (0, 0, "LO not set yet")):
        lines = run.band_lines(None, rw(a, lo))
        assert lines[-1].endswith(state)
        assert "band path not the LO's" not in run.problems_of(lines)


def test_older_images_have_no_band_follow_line():
    for n in (run.RFPD_WORDS_VARIANT, run.RFPD_WORDS_OLD):
        assert not any(ln.startswith("band path for the LO") for ln in run.band_lines(None, rw(1, 2)[:n]))
    assert run.RFPD_WORDS == 7
