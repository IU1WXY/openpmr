# The weak-signal modes against WSJT-X and JS8Call

`weak.py` makes seeded audio, gives the same files to the radio's FT8, FT4 and WSPR decoders and to WSJT-X's, and counts what each found. Results: `docs/reports/decoder-compare-weak.md`.

- `weak_gen.c`: the audio. The tones come from our encoders; the waveform, noise and fading are made there.
- `weak_ours.c`: the radio's decoders as its main loop runs them (12 kHz, the level stage, the 256 KiB arena, one slice a pass, a time for each slice).
- WSJT-X's own programs run in the container image `localhost/decoder-refs` (Debian 13: wsjtx 2.7.0+repack-1), with no network.

## One table

    git submodule update --init firmware/third_party/ft8_lib
    python3 tools/decoder-compare/weak.py --work ~/.cache/tmp/weak ft8 --quick      # a fifth of the slots, the middle SNR of each condition
    python3 tools/decoder-compare/weak.py --work ~/.cache/tmp/weak ft8 --cond steady
    python3 tools/decoder-compare/weak.py --work ~/.cache/tmp/weak --show

Modes: `ft8`, `ft4`, `wspr`. `--with` picks the columns (the list is `VARIANTS` in `weak.py`). Cells already in `results.jsonl` are not run again: a stopped table carries on where it was, and after a change to our decoder the `ours` lines come out of that file first. Two cells at a time at most, at low priority; none starts while a merge check runs, and one under way is held still.

A cell with 0 wanted frames is noise alone, 30 minutes of it: only false decodes count there.

## The switched columns

WSJT-X has no option for some of its steps, so `wx-*noap*` and `wx-1pass*` need a `jt9` built from the same source with these environment variables read in it: `WX_NOAP` (a priori decoding off, FT8's as WSJT-X ships it), `WX_PASSES` (passes over the band), `WX_NOSUB` (no subtraction), `WX_NOOSD` (belief propagation only), `WX_NPASS=1` (soft bits from one symbol at a time). Put that binary in an image of its own and name it with `--image`. WSPR's need nothing: `wsprd` has options for them.

## JS8

`tools/js8/rx_truth.py --synth`, against JS8Call's own decoder built from the submodule.
