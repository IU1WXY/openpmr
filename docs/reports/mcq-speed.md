# Merge check speed-up (mcq-speed, 17 Dec 2026)

Branch `mcq-speed`. Script change in 80f9a134 (`tools/merge-check.sh`).

## Phase times before

From the meter-users check of 16 Dec (dc5539cb, start 22:28:12Z, end 23:25:51Z, 57 min 39 s): the timing file
`~/.local/state/openpmr/mcq-timing-meter-users.txt` for the phases after 23:12, and the times the files of
`~/Work/pmr171-wt/meter-users/build/` and its source folders were last written for the ones before. No new full run.

| Phase | Ended (UTC) | Wall time | Evidence |
|---|---|---|---|
| submodules and the five firmware builds | 22:39:37 | about 11 min 25 s | `build/uhsdr` last written; the ELFs at 22:29:51, 22:31:44, 22:33:21, 22:35:56, 22:38:10 |
| pin checks, flash free, app sizes, txtick check | 22:39:56 | about 19 s | panelsim's first file |
| `tools/panelsim/check.py` | 22:52:36 | 12 min 40 s | `build/mc-panelsim.log` |
| rfswitch, boardio, boardchips, pinmap checks | 22:54:11 | 15, 19, 15, 46 s | their `build/mc-*.log` |
| swd tests | about 23:00:32 | about 6 min 21 s | txtick test cache written |
| txtick tests | about 23:00:42 | about 10 s | firmware check's first file |
| firmware check test | 23:12:40 | about 12 min | timing file |
| firmware hamlib | 23:13:44 | 64 s | timing file |
| pmr171 tests | 23:14:07 | 23 s | timing file |
| web tests, page load, layout | 23:16:45 | 25 s, 8 s, 2 min 5 s | timing file |
| app cargo tests | 23:24:09 | 7 min 24 s | timing file |
| mockup render, closing checks | 23:25:51 | 1 min 41 s, 1 s | timing file |

Not known: the submodule step and each build on its own (the ELF times are link times; each build's own checks run after).

## Change

The phases that share no files or build outputs now run side by side, in six lanes. Each lane writes its own
file under `build/mc-lanes/`; when all are done they go into `build/merge-check.txt` in a fixed order.

| Lane | Phases | Time before, in series |
|---|---|---|
| builds | the five `tools/build-uhsdr.sh` builds (build lock, niced) | about 11 min 25 s |
| elf, after builds | pin checks, flash free, app sizes, rfswitch, boardio, boardchips, pinmap | about 1 min 55 s |
| panelsim | `tools/panelsim/check.py` (its own build in `build/panelsim`, no ELF of the builds) | 12 min 40 s |
| host | txtick check, swd, txtick, pmr171, web tests, page load, layout, mockup | about 11 min 15 s |
| fw | firmware check test, then hamlib (`firmware/build` only) | about 13 min 5 s |
| cargo, after builds | app cargo tests (`app/target` only) | 7 min 24 s |

What was checked for "share no files": `firmware/Makefile` builds nothing next to its sources and reads only the
fork's sources; the fork build leaves only `.o`/`.d` files and `build-ftl/` in `uhsdr/`, and its `.o` files in
`firmware/` are its own (removed by its `clean-firmware`); panelsim builds into `build/panelsim`; txtick reads sources.
The cargo tests start when the builds end, so the two biggest compiles don't overlap (memory: 15 GB on this machine).

Every result line is kept. Added: `lanes rc=` (each lane's exit, so a killed lane fails the check) and
`phase lines missing (...) rc=` (each of the 26 phase lines must be there; the result names the missing ones).
`fx_tx`, `uhsdr dirty`, head moved and tracked files changed stay last, in that order.
New file: `build/merge-check-times.txt`, the time each phase ended.

## Time expected after

At least about 19 min: the longest lane is builds then cargo, 11 min 25 s plus 7 min 24 s. The others run about
11 to 13 min. How much four lanes beside a `-j8` niced build stretch each other is not known; the coordinator's
queued check of this branch gives the real time, phase by phase, in `build/merge-check-times.txt`.

## Tests

A copy of the new script with stub tools (builds, `capped.sh` and Python that sleep 2 to 3 s), in my job folder:
- all pass: 26 phase lines, `lanes rc=0`, `phase lines missing rc=0`; 24 s against 55 s of stub time in series.
- panelsim stub fails: result `FAIL: tools/panelsim/check.py`.
- host lane killed at swd: `lanes rc=137`, result names `lanes` and the eight missing phase lines.
That copy kept the name `tools/merge-check.sh`, so from about 01:10 to 01:11Z the queue saw it and waited: it held up
#67's check (by how long is not known). Nothing of it runs now. A later test copy goes under another name.

## Not done, and why

- `make -j` in `firmware/Makefile`: its lane (about 13 min) is shorter than builds then cargo, so it wouldn't shorten the
  check. Not shown safe either: many recipes write helper files that aren't their target; one scan found no path two recipes write.
- Panelsim's scenes in parallel: same reason (12 min 40 s, under 19 min).
- Nothing found built twice: the five builds use different flags; panelsim, cargo and `firmware/` build their own.

## Risks and findings

- The record's line order changes a little (panelsim after the four ELF checks, the firmware lines after the web ones).
- Under load, layout (2 min 5 s of its 240 s limit) and mockup (1 min 41 s of 200 s) have less headroom.
- A lane killed by a signal adds a bash "Killed" line to the record; the check fails as it should.
- Found, unchanged: a failed `app sizes` line has no `rc=`, so it doesn't fail the check.
- Whatever wrote the timing file by watching the record now sees the lines only at the end; read `merge-check-times.txt`.

## Next

The coordinator queues this branch's merge check; if it passes and memory holds, moving the cargo tests to the
start could bring the check to about 13 min (the fw and elf lanes).
