# Handoff: hardware validation of `--probe-type jlink` (temporary)

Temporary working notes for the agent and maintainer who run the hardware checks for this branch on the bench machine. Delete this file in the last commit before the pull request is marked ready. It is not part of the change.

## State of the branch

- Branch `feat-swd-jlink`, cut from `origin/master` at `ba4269ac`.
- Three commits: `1cd1c76e` (run.py and the stand-in openocd, with tests), `c7e93b92` (hw_dump.py, with tests), `a856aa77` (docs). This handoff file is the fourth.
- What it does: `tools/swd/run.py` and `development/hw-dump/hw_dump.py` take `--probe-type stlink|jlink` (default `stlink`). jlink runs openocd's J-Link driver over SWD (`-f interface/jlink.cfg -c "transport select swd"`), and the guards read its `VTarget` line against the same 3.0 to 3.4 V window. run.py also takes `--probe-serial N` (`adapter serial N`). A call without the new options sends exactly what it sent before.
- Checked offline only, against the stand-in openocd, no probe and no radio: `python3 -m pytest -q tools/swd/ development/hw-dump/` gave 378 passed, 24 skipped, 4 failed on this branch, against 365 passed, 24 skipped, 4 failed on `origin/master` at `ba4269ac` on the same machine. The same 4 fail on both (3 cases of `test_reset_rows_refusals` and `test_watch_encoder_reversals_and_short_detents`, Python 3.12 argparse behavior), and the 24 skips are the same (no `jimsh`). `tools/job-checks.sh` was not run.
- The J-Link init lines the guards expect (`VTarget = X.XXX V`, `No J-Link device found`, the firmware line) were taken from openocd 0.12.0's `src/jtag/drivers/jlink.c`, not from a log on a radio. The first real probe run confirms or corrects them.

## Bench setup

- SEGGER J-Link EDU Mini on the radio's `P6` (SWD only). VTref goes to `P6`'s 3V3 as the sense wire; the J-Link does not power the radio. Without VTref the guard reads about 0 V and refuses.
- Linux with openocd 0.12 and its J-Link driver (libjaylink), and udev rules for SEGGER's USB vendor ID `1366`.
- The radio on its own battery, in receive, stock firmware V3.7.2, with VOX, beacons and every timed transmit off. Receive only: nothing in this session transmits.
- `hw_dump.py` prints that checklist and stops until `--radio-on-receive` is added. `--plan` prints every openocd command without touching a probe; run it first.
- The `.bin` files stay local and are never committed or posted.

## Validation steps, in order

Stop at the first step that fails, and record what happened before changing anything.

1. Probe detect: `python3 -I tools/swd/run.py probe --probe-type jlink`. Expected: the guards pass, the record shows openocd's J-Link firmware line and `VTarget` at 3.19 to 3.21 V, and the guard line shows Cortex-M7, device `0x450` and RDP level 0. If the init lines differ from what the guard expects, fix the patterns in `PROBE_LINES` (run.py) and the hw_dump guard, and the stand-in openocd, from the real log.
2. Full flash read-back: `python3 development/hw-dump/hw_dump.py --model PMR-171 --board "<board text>" --probe-type jlink --radio-on-receive --out <folder A>`. Expected: exit 0 and a 2 MiB `flash.bin`.
3. Stable checksum: the same command into `<folder B>`. The SHA-256 of `A/flash.bin` and `B/flash.bin` must match (each `manifest.json`, or `sha256sum`). If they differ, stop and find out why. `A/flash.bin` is the full flash backup of this radio.
4. Read verifies: `python3 -I tools/swd/run.py verify-app --probe-type jlink --backup <A/flash.bin>`, then `verify-protected` and `verify-store` the same way. Expected: all pass, and `verify-app` records the backup's hash.
5. Optional, and only after the maintainer answers the open question below: one write row and its verify through the J-Link (for example `restore-app --write --probe-type jlink` with the backup from step 2), then `verify-app` again.
6. Turn the radio off and on after the session (openocd's debug settings stay until a power cycle).

Also worth a look on the bench: `--swd-khz 1000` with the J-Link, and a refusal with VTref unplugged (expected: about 0 V, refused, exit 2).

## Open question for the owner

With a J-Link, which is a full debug adapter rather than ST's HLA one, openocd 0.12's `target/stm32h7x.cfg` also creates the `stm32h7x.ap2` target and sets `cortex_m reset_config sysresetreq`. It ends with `targets stm32h7x.cpu0`, so the read and flash commands still go to the core. The reset and write rows are not blocked on a J-Link today, but none has run through one. Should run.py refuse the reset and write rows with `--probe-type jlink` until they have been checked on a radio? Ask on the issue before running step 5.

## Opening the issue and the pull request

The issue and pull request are not open yet. When the steps above pass:

1. Open the issue from the draft below, and note its number.
2. Fill in "Tried on a radio" in the pull request draft: tick "Receive only" and paste the summary lines from steps 1 to 4.
3. Delete this file in a final commit, then open the pull request as a draft from `feat-swd-jlink`, with `Closes #<n>`.
4. Before merging, merge `master` in (never rebase this pushed branch), run `tools/job-checks.sh` once on that result, and paste its summary. Merge as a merge commit.

### Issue draft

Title: SWD tools: support a J-Link as well as the ST-Link (`--probe-type jlink`)

Template: Feature request. Where: Docs, plus `tools/swd/run.py` and `development/hw-dump/hw_dump.py`.

What I want to do: run the SWD tools on my own radio with the probe I have, a SEGGER J-Link EDU Mini on `P6` (`docs/maintainers/aramder.md`). The first job is a full flash backup of my radio, read back and checked, before anything is written to it.

The problem: `tools/swd/run.py` and `development/hw-dump/hw_dump.py` only work with an ST-Link. Both hard-code `-f interface/stlink.cfg` in `OPENOCD_CFG`. Both guards look for the ST-Link's init lines (`STLINK` and `Target voltage: X`); openocd's J-Link driver prints `VTarget = X.XXX V` and a firmware line instead, so the guard refuses with "probe not answering" before any read. The J-Link driver also offers JTAG first, and `P6` has only SWD, so it needs `transport select swd`.

How I'd like it to work: `--probe-type stlink|jlink` on both tools (default `stlink`, so nothing changes for anyone else; the name avoids run.py's existing `--probe` flag of the `screen` row). jlink uses `-f interface/jlink.cfg -c "transport select swd"` in place of the ST-Link's interface file, and the guards read the J-Link's `VTarget` against the same 3.0 to 3.4 V window. `--probe-serial N` on run.py for more than one probe. The stand-in openocd answers as the J-Link driver does, so the tool tests cover both probes. The docs get the J-Link wiring, setup and a first-session order that puts the backup before any write. The target stays the STM32H743 through `target/stm32h7x.cfg`.

Acceptance criteria, offline: a call without `--probe-type`, or with `stlink`, sends exactly what it sent before, and the existing tests pass unchanged; `--probe-type jlink --dry-run` shows the J-Link interface and SWD transport ahead of `set DUAL_BANK 1` and the target file; the J-Link guards pass on the stand-in's lines and refuse on no probe, 0 V, out-of-window voltage and no target; `hw_dump.py --probe-type jlink` reads the whole 2 MiB flash on the stand-in; `test_shared_constants` still holds. On the radio: steps 1 to 4 above, and optionally step 5.

Out of scope: other probes and SEGGER's own tools, JTAG, RTT/SWO/semihosting, running the tools on Windows or macOS (issue #9), and any change to what the rows send to the radio, the guard bounds or the sectors a write row may touch.

### Pull request notes

Title: SWD tools: `--probe-type jlink` for a J-Link, ST-Link stays the default. Open as a draft.

Safety box: ticked. `tools/swd/run.py` is a CODEOWNERS path, so it needs another maintainer's approval. Nothing changes in what gets written to the radio: the same rows, command allowlists, sector bounds and guard window (3.0 to 3.4 V, Cortex-M7, `0x450`, RDP, `IWDG1_SW`, `SWAP_BANK`). Only the openocd interface arguments and the probe's init-line patterns change, and only with `--probe-type jlink`. Nothing about TX.

Review notes to carry over: the J-Link init lines come from openocd's driver source until step 1 confirms them; the `stm32h7x.ap2` and `sysresetreq` point from the open question above; and the option is `--probe-type` because `--probe` is taken.
