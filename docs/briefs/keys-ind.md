# keys-ind: the PA and AF keys the owner asked for, with indicators that stay (15 Dec 2026, the owner at the radio)

Agent: pmr171-dev, Opus high (TX settings and the TX lock). Call budget 50, hard: 12 for reading, 24 for the changes and tests, 10 for checks, 4 for the report. Never guess (a hard rule since 8 Dec 2026): every claim with its source; what you can't settle is "not known". No device: the coordinator runs the rows with the owner. Written 15 Dec 2026 by the coordinator.

## Why
The owner, 15 Dec 2026 about 03:16 UTC: "I'd like the tx power limits and tx power settings in pa as well. On short press. Long press should turn off tx. And show an indicator to long press pa to turn tx on". About 03:31 UTC: "when volume is at zero it needs to be treated as muted and show up on the screen saying to hold AF to unmute. And not disappear." Today (`firmware/uikeys/uikeys.c:26,31`): PA press opens the power panel with the power step only (the owner, 10 Dec: "I just want the pa setting", no H/L range: that stays); PA hold does nothing; AF press opens Audio, AF hold toggles mute. CLAUDE.md: TX lock is a setting, off by default, each user's own choice; the TX range has three choices; the SWR trip and every protection hold in all of them.

## Start
Worktrees `/home/user/Work/pmr171-wt/keys-ind` and its `uhsdr/` (branch `keys-ind` in both, from local master ff385bf9 and fork 69d256ed). Read by search: `uikeys.c`'s table and panels (`UK_P_PA`, the Audio panel), the TX lock setting and its refusal reason, the watt limit settings (on/off, HF, VHF/UHF), the TX range setting, the mute and volume code, and how the main screen draws a lasting notice (the strip, the status line, `docs/screen-plan.md`).

## What to do
1. **PA press**: the power panel gains the TX power limits and TX power settings beside the power step: the watt limit on/off and its HF and VHF/UHF values, the TX range, and any other TX power setting the settings table holds (list them; don't add new ones). Same panel style as now.
2. **PA hold**: turns TX off (the TX lock setting on), and on again when held again, with a short confirm on the screen each way. While TX is off, a notice on the main screen that stays until TX is on again, saying to hold PA to turn TX on (wording in the screen's style, at most the width it has; say which). The TX lock's own setting row and the app show the same state; the key-up refuses as it does today with the lock on.
3. **Volume 0 is mute**: volume at zero counts as muted (the mute flag and the link's state say muted); a notice on the main screen stays while muted, saying to hold AF to unmute; AF hold unmutes to the volume before the mute or the zero (say what it uses when there is none, with your reason); turning the volume up from zero unmutes too.
4. Host tests for each (press, hold, the notice drawn and kept across redraws and panels closing, the TX lock refusing, volume 0 to muted and back), each failing with its line taken out; a panelsim scene for each notice if panelsim has a place for it, with its stub.
5. Checks: your tests, then one `tools/build-uhsdr.sh firmware-pmr171` (rc 0, warnings at most 36, layout ok, bank 1 free). The coordinator's merge check runs the full set. Never run a script of the main checkout.

## Leave alone
The forward power reading and the watt limit's working (`tx-meter`, running: use the settings as they are), the step and encoder (`enc-step`), the BW key (`bw-cycle`), the band path, calibration and the serial EEPROM, `STATUS.md`, `README.md`, `CHANGELOG.md`, `docs/public/`, `vendor/`, `swd/`. A new fork call the panel can reach gets a stub in `tools/panelsim/main/stubs.c`. Scratch under `$CLAUDE_JOB_DIR/tmp/ki-*`.

## Report
`docs/reports/keys-ind.md`, at most 25 lines, with the radio rows for the owner. Commit identity trashphyer <trashphyer@pm.me>; plain one-line commit messages, no trailers; commit and push after each item in both repositories (`git push -u origin keys-ind` the first time in each). No process of yours left running. Hand back at most 3 lines, naming every check not run.
