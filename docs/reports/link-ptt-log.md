# link-ptt-log: the TX sitting's link scripts in the repository, every PTT reply kept

Brief `~/.local/state/openpmr/briefs/link-ptt-log.md` (17 Dec 2026); Opus high, budget about 30 calls. No radio, no port opened, no key-ups, no firmware build. Running record.

## Items
1. Names: neither `tools/swd/link.py` nor `tools/swd/steptable.py` exists on `master` (d0d49621), `origin/txrows-followup` or `origin/tx-rows`, so both names are kept. Commit 472d3caa.
2. `tools/swd/link.py` (from the coordinator's copy, 125 lines). Same commands (`step`, `ptt`, `state`, `menu`, `get`, `setstep`, `set`) and the same messages to the radio. Changes:
   - Every PTT_STATE is printed when it is decoded, from the first frame on, in any command: on or off, reason with its name (`docs/protocol.md` §5), txcheck, seconds since the PTT request and the UTC time to the millisecond.
   - Any PTT_STATE off during the hold ends it at once with the reason, exit 3 ("no key-up" added when no on came first). The old 0.5 s window, which ignored an off, is gone.
   - The hang: the old `recv` returned at the first wanted frame of a read and dropped every frame after it in that read. A PTT_STATE on and off arriving in one read lost the off, and the radio sends a state only on a change, so the hold ran to its end. Now decoded frames wait in a queue for the next `recv`. That this is what hung on 16 Dec is not known: that run's output was not kept.
   - No PTT_STATE at all for the whole hold prints "no PTT_STATE answered the PTT request" and exits 4. A closed port exits 5.
   - The closing 0.2 s wait after PTT off and BYE now reads and prints the radio's answer, where it used to sleep.
3. `tools/swd/steptable.py` (from the coordinator's copy, 77 lines). Same command line, checks and stop rules. Each key-up's record in the log holds link.py's exit code and its whole output, one `  | ` line each. When the output has no "PTT_STATE on", the log says "the PTT request got NO key-up (...)" with link.py's reason line. A link.py that has to be stopped at the 60 s timeout no longer crashes steptable: its partial output is logged with "did not end within 60 s".
4. Tests: `tools/swd/test_link.py`, 10 tests, a fake radio on a pseudo-terminal (HELLO_ACK, PTT_STATE answers, timed frames). Link: a keyed hold, a refusal answering the first PTT on, an off 0.3 s after the on, on and off in one read (the hang), a trip at 1.5 s, no reply. Steptable: a refusal's whole output logged, a keyed record, a link.py timeout, and steptable's `link()` running the real link.py against the fake radio.
   - Before the fix: the six link tests run against the old link.py (its port and import path set from the environment, nothing else changed) all fail. Timed on the fake radio: on and off in one read, old 6.9 s for a 6 s hold, 25 PTT on sent, no reason printed; new 0.9 s, exit 3, 1 PTT on, reason printed. A fake that answers every PTT on with off: old sent 498 PTT on in its 0.5 s window, since `recv` returned at once on each answer and it sent again; new sends 1.
   - On 472d3caa: `test_link.py` 10 passed (`python3 -m pytest -q tools/swd/test_link.py`, about 10 s).
5. Checked every line of the three files for personal details, serial numbers, machine ports and paths, and calibration values. None are left: the old hard-coded port, the worktree paths and the import path are gone.

## Defaults chosen
- The port comes from `LINK_PORT`, with no default: a machine's port name doesn't go in the repository. Without it, link.py prints its usage and exits.
- steptable: `ELF` defaults to `build/uhsdr/fw-i40h7-pmr171.elf` in this repository (the old one named a worktree), and `STEPTABLE_LOG` to `steptable.log` in the current folder (it was beside the script). `KEY_S` and `GAP_S` are unchanged.
- PTT on repeats every 250 ms (`PTT_REPEAT_MS`) whatever the radio answers. The old loop sent the next repeat as soon as any PTT_STATE came in. The radio answers only the first PTT on and each change (`docs/protocol.md` §5), so with the radio this differs at most once per change.
- New exit codes 3, 4 and 5 (above). steptable keeps its own exit codes and still stops on "no new key-up read".

## Not changed
- steptable's docstring talked about waiting for the PA to cool to within 2 C of its first reading. The code only waits `GAP_S`, and still does. The docstring now says what the code does.

## Dependencies, permissions, docs
No dependencies or permission changes. Out of date: #92's `docs/reports/txprotect-stall.md` (on its branch) says `tools/swd/link.py` does not exist and that the fix is the coordinator's to make. The coordinator's old copies in `~/.local/state/openpmr/tools/` are unchanged, and their `steptable.log` stays there.

## Device steps
None: no radio, no port, no key-up.

## Next
Draft pull request against `master`. Next step: the next TX sitting the owner OKs runs `LINK_PORT=... tools/swd/steptable.py` from this repository, so a missed key-up's reason is in the log.
