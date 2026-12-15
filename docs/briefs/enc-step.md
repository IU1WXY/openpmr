# enc-step: the tuning step's default and the encoder press that misses (the owner at the radio, 15 Dec 2026)

Agent: pmr171-dev, Opus high (key input and the knob path). Call budget 45, hard: 12 for reading and tracing, 18 for the fixes and tests, 11 for checks and the radio row, 4 for the report. Never guess (a hard rule since 8 Dec 2026): every claim with its source; what you can't settle is "not known" with what would settle it. Written 15 Dec 2026 by the coordinator.

## Why
The owner, testing merge 30 (main ff385bf9, fork 69d256ed, on the radio since 02:41 UTC): "one note from the 80m test the step defaulted to 500hz. It should be 100hz. It changed back to 100hz. And pressing in the encoder to change the step sometimes misses and has to be pressed multiple times." The knob itself is "Very smooth" (`dial-own`: 195 detents, longest 42 ms to the LO write). Merge 28's screen read at 3.503 MHz LSB also showed "step 500 Hz".

## Start
Worktrees `/home/user/Work/pmr171-wt/enc-step` and its `uhsdr/` (branch `enc-step` in both, from local master ff385bf9 and fork 69d256ed: batch 30, its merge check running). Read by search: where the tuning step is chosen, stored and restored (per mode, per band, per VFO, at start-up, on a band or mode change, by the app's or CAT's set), every value it can take and its default; the encoder's push switch (which pin or expander bit, `docs/hardware-reference.md`), how it is polled or interrupted, its debounce and the time between polls, what a press does (step cycle) and what can swallow one (a long-press timer, a redraw holding the loop, the knob's own handling from `dial-own`, the key lock).

## What to do
1. **The default step**: the cause of 500 Hz on 80 m LSB with file:line, and why it then showed 100 Hz. Fix so SSB and CW on HF start at 100 Hz by default and a user's own pick is kept the way the code keeps it today; host tests for start-up, band change and mode change.
2. **The missed press**: counters where `run.py diag` reads them (raw press edges seen, presses acted on, presses dropped and why), with `diag` lines and their host tests; the cause from the code, and the fix with a host test that fails with it taken out (e.g. a press shorter than the debounce, or a press during a long redraw).
3. **The radio row with the owner** (the coordinator runs it): install, `diag`, the owner presses the encoder 20 times at about one a second, `diag` again: edges 20, acted on 20, dropped 0; then the step shown after each press, in the cycle order the code gives.
4. Checks: the host tests you change, then one `tools/build-uhsdr.sh firmware-pmr171` (rc 0, warnings at most 36, layout ok, bank 1 free). The coordinator's merge check runs the full set. Never run a script of the main checkout.

## Leave alone
The band path, TX and its protections, calibration and the serial EEPROM, `STATUS.md`, `README.md`, `CHANGELOG.md`, `docs/public/`, `vendor/`, `swd/`. No device: the coordinator runs row 3. A new fork call the panel can reach gets a stub in `tools/panelsim/main/stubs.c`. Scratch under `$CLAUDE_JOB_DIR/tmp/es-*`.

## Report
`docs/reports/enc-step.md`, at most 25 lines: each cause, fix and test, the checks, and row 3 exactly. Commit identity trashphyer <trashphyer@pm.me>; plain one-line commit messages, no trailers; commit and push after each item in both repositories (`git push -u origin enc-step` the first time in each). No process of yours left running. Hand back at most 3 lines, naming every check not run.

## Part 2 (15 Dec 2026, the coordinator, after row 3 with the owner; a fresh agent)
Row 3 on the radio (`build/flash/enc-step-d566cd8d.elf` from main 6df9d196 and fork d566cd8dd, installed 03:24 UTC): the owner, "Starts at 10khz", and of 20 presses about one a second, "It changed twice in 20 presses. I was hearing the encoder click. Then started pressing faster and harder and got more step changes." The underline at VHF/UHF: "Fixed". `diag` at 03:29 UTC: `knob: 45 presses at the pin, 45 events from the scan (0 held for it), 45 acted on`, `knob dropped:` all 0. So every press reaches the action, and the step on the screen still doesn't follow. Call budget 35, hard: 10 for tracing, 15 for the fix and tests, 7 for checks, 3 for a `## Part 2` (at most 8 lines).
1. Where "acted on" goes and why the shown step changes only now and then: every place that writes the step (UHSDR's index and ours, the panel's list, the strip, the per-band or per-mode memory, the follower or a timer that writes it back, a step bar that opens on the first press and only steps on the next), with file:line. Faster presses changing it more often points at something time-based that undoes or swallows a press.
2. Why it starts at 10 kHz on this radio after part 1 (a stored step from before, the load order, a per-band memory): fix so a fresh start shows 100 Hz on HF SSB and CW, and say what the owner's stored setting did.
3. A host test that drives a press through the same path the main loop takes (scan, action, any per-pass code that touches the step, the redraw's source) and checks the step shown after each of 20 presses one second apart, then 20 quick ones; it fails on today's code.
4. Checks: your tests, one `tools/build-uhsdr.sh firmware-pmr171`. Commit and push in both repositories. The coordinator reruns row 3 with the owner.
