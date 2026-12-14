# SPDX-License-Identifier: GPL-3.0-or-later
"""bandpath-fix: diag reads the band path's last applied frequency and the signal's (part 2: the filters
follow the signal, the dial, not the LO), and flags them apart."""
import importlib.util
from pathlib import Path

HERE = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("swd_run_bf", HERE / "run.py")
run = importlib.util.module_from_spec(spec)
spec.loader.exec_module(run)
NAME = "band path not the signal's"


def rw(applied, lo, signal):
    return [14, 0, 0, applied, 0x01000101, applied, lo, signal]


def test_the_14_dec_reading_is_flagged():
    lines = run.band_lines(None, rw(6991000, 3491000, 3503000))
    assert lines[-1] == ("band path for the signal: applied 6991000 Hz, signal 3503000 Hz, LO 3491000 Hz, "
                         "apart (expected only while Hop runs)")
    found = run.problems_of(lines)
    assert "applied 6991000 Hz, signal 3503000 Hz" in found[NAME][1]


def test_a_path_chosen_by_the_lo_is_flagged():
    assert NAME in run.problems_of(run.band_lines(None, rw(3491000, 3491000, 3503000)))


def test_none_applied_since_start_up_is_flagged():
    assert NAME in run.problems_of(run.band_lines(None, rw(0, 3491000, 3503000)))


def test_matching_and_no_signal_are_not_flagged():
    for a, sig, state in ((3503000, 3503000, "matches"), (0, 0, "signal not set yet")):
        lines = run.band_lines(None, rw(a, 3491000, sig))
        assert lines[-1].endswith(state)
        assert NAME not in run.problems_of(lines)


def test_older_images_have_no_band_follow_line():
    for n in (run.RFPD_WORDS_LO, run.RFPD_WORDS_VARIANT, run.RFPD_WORDS_OLD):
        assert not any(ln.startswith("band path for") for ln in run.band_lines(None, rw(1, 2, 3)[:n]))
    assert run.RFPD_WORDS == 8
