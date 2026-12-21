# Merge-check web and panelsim failures, 16-21 Dec 2026

Branch `web-flakes`, from master 68c7a0ff (after #221, `fix-stockbackup-flake`). Brief: `web-flakes`.

## The failures (from `~/.local/state/openpmr/mcq.log`)
`build/mc-<step>.log` is written anew each run, so a failed run's log survives only when no later run used that
worktree. The run heads were compared with `git diff --stat` and `git log` between the failing and the next head.

| Run (UTC) | Step | Head | Next run | Flake? |
|---|---|---|---|---|
| 16 Dec 20:41 pwr-table | panelsim | 60e1246e | b8dafe29 passed | no: stubs added (c1f559e2, b8dafe29) |
| 17 Dec 04:11 txprotect-trips | panelsim | 8cf834bf | e8454073 passed | no: stub added |
| 17 Dec 19:22 swr-trip | panelsim | 258935f2 | f3cdf5a3 passed | no: stub's arguments fixed |
| 18 Dec 07:40 feat-ft2-radio | web tests | d72f139a | 4cd709b4 passed | no: codec and vector fixes (76355bfc, d56cb94d) |
| 18 Dec 08:06, 09:00 cw-fix | panelsim | 33031c5e, c53e5990 | 0f2787e7 passed | no: stubs, then menu-walk row counts |
| 20 Dec 05:41 check-191 | panelsim | bc63ba8d | ac7fc635 passed | no: stub added (d7c10596) |
| 20 Dec 19:01 check-133 | web tests | 2509811f | eb9d42f9 passed | no: vector count fixed (f980ce5f) |
| 21 Dec 04:30 check-203 | panelsim | 31be391c | bf0988a3 passed | no: build glue fixed (a80d4723) |
| 21 Dec 06:01 check-206 | web tests | 3bb9dbfd | 50df783b passed | yes: same tree; stockbackup channel 38 asked twice (`stockbackup-flake.md`) |
| 21 Dec 10:35 check-163 | panelsim | 830219a2 | none yet | no: log survives, "link: 1 undefined: Pmr171Meters_PwrRestart" |
| 21 Dec 15:17 check-218 | web tests | aa0bd144 | aa0bd144 passed | yes: same head; which test is not known (log overwritten) |

Every panelsim failure was a real link or count error, fixed by the next head: no panelsim flake was found, so
panelsim was not changed or load-run. Two web failures are flakes. aa0bd144 holds neither #221 commit (12515f68,
fc1a1967), so check-218's flake may be one #221 fixed; not shown either way.

## Load runs
Pending.

## Next
Load runs on master and on the pre-#221 copy of the three test files #221 changed.
