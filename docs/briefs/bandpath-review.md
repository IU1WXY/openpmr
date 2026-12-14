# bandpath-review: an independent review of bandpath-fix before it merges (it changes which TX filters key)

Agent: pmr171-dev, Opus xhigh (review of code that picks the RX and TX filters and refuses key-ups). Call budget 40, hard: 32 for reading and tracing, 8 for the report. Read only: no code change, no build, no device. Past about 150k tokens of context with work left: write what you have, commit, push, stop. Never guess (a hard rule since 8 Dec 2026): every finding with file:line and the input that shows it; what you can't settle is "not known". Written 14 Dec 2026 by the coordinator.

## Why
Branch `bandpath-fix` (master 34abe7f5, fork 087f0d23; bases master 0539ed24, fork 08566dd3) makes the band path follow the signal's frequency (the dial plus RIT in receive, the TX dial in transmit) on every main-loop pass, adds key-up refusal reason 61 ("TX off: band filter not set"), and changes the receive band bits, the keyed relay rule and Hop's stop to use the signal's frequency, not the LO (12 kHz below the dial). Part 1's fork code had never compiled until part 2. A fault here keys the wrong low-pass filter, blocks TX wrongly, or fights the TX sequence.

## Start
Worktree `/home/user/Work/pmr171-wt/bandpath-review` and its `uhsdr/` (branch `bandpath-review`, main only for your report). The diffs: `git diff 0539ed24 origin/bandpath-fix` here and `git -C uhsdr diff 08566dd3 origin/bandpath-fix` in the fork (fetch first). Read `docs/reports/bandpath-fix.md` and its brief (both parts), then the code each change touches.

## What to check
1. **The frequency used**: in receive the dial plus RIT; in TX the frequency actually transmitted, with split, XIT, CW's offset, the digital modes and the tuner's carrier; anywhere the LO is still used where the signal is meant, or the reverse (the LO's own set-up must stay on the LO).
2. **TX**: the follower never runs while keyed or during the key-up and unkey sequence; reason 61 can't refuse a key-up whose filters are right (a filter edge, a failed expander write retried, the tuner, CW break-in, VOX, CAT PTT, the app's Hold), and can't let one through whose filters are wrong; the relay and band bits switch in the order the sequence needs (relays settled before drive); no protection, TX range or lock changed.
3. **The follower**: what it costs each pass; its 250 ms retry on a failed write; Hop and satellite Doppler; start-up before the expander is up.
4. **Tests**: do `test_bandfollow` (412 edges, RX and TX) and the diag tests catch each change taken out; what only the radio can show.
5. **The merge**: conflicts or interplay with branches `scope-blank`, `screen-diffs`, `mode-row-push`, `osc-own` (same files touched?).

## Report
`docs/reports/bandpath-review.md`, at most 40 lines: findings ranked (must fix before merge, should fix, notes), each with evidence and a one-line fix; then the radio rows the coordinator must run. Commit and push branch `bandpath-review` (`git push -u origin bandpath-review`). Hand back at most 4 lines, must-fix first.

## Part 2 (14 Dec 2026, the coordinator: a re-review of the fixes; a fresh agent)
`bandpath-fix` part 3 (master 15cc3a16, code dce79cea; fork 23062411) answers this review's findings (`docs/reports/bandpath-review.md` on this branch, e5d387ad). Diffs: `git diff 34abe7f5 origin/bandpath-fix` here and `git -C uhsdr diff 087f0d23 origin/bandpath-fix` in the fork (fetch first). Call budget 22, hard: 18 for reading, 4 for the report. Check: each must-fix and should-fix finding is closed (with the input that showed it, traced again); nothing new opened in the key-up and unkey sequence (the apply now runs at key-up outside the 60 ms guard: relays settled before drive, the PA and drive order, the SWR and other trips untouched, a refused key-up leaving everything as it was); the host tests catch each change taken out as claimed. Read only. A `## Part 2` in `docs/reports/bandpath-review.md` (at most 15 lines): closed, still open, new, each with evidence. Commit and push. Hand back at most 3 lines, anything that blocks the merge first.
