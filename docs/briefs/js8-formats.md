# js8-formats: every on-air format our JS8 app will speak, exactly, from the source (JS8 tools job 1)

Agent: general-purpose, Sonnet, with web fetch. Call budget 30, hard: 24 for research, 6 for the write-up. Read only apart from the doc below: no code, no device, no account, nothing posted, starred or forked. Send outside services nothing but the names you search for. Never guess (a hard rule since 8 Dec 2026): every format with the file and line or page it came from. Commit identity trashphyer <trashphyer@pm.me>; plain one-line commit messages, no trailers. Written 15 Dec 2026 by the coordinator.

## Why
`docs/js8-tools.md` (master) job 1. The owner, 15 Dec 2026: "I'd like us to build them ourselves if possible. Commsat is low priority but js8spotter features are of a high priority to us." So JS8Spotter's formats first, then JS8-Tactical's and JS8Call's own commands, CommStat's last.

## Write `docs/js8-formats.md` (at most 150 lines), in this order
1. JS8Spotter (sitrepnet.com/js8spotter, kf7mix.com, its source): how keyword searches match (RX.ACTIVITY, RX.DIRECTED, RX.SPOT: which text, case, word bounds), profiles and background scan, the expect window and auto-responders (what triggers, what is sent, timing), micro forms (MCForms: every `forms/MCF1xx.txt` field layout and the datecode such as `#KXDP`: how it is built and read), its APRS commands, auto TX timing.
2. JS8Call's own store-and-forward commands (`MSG TO:`, `QUERY MSGS`, `QUERY MSG n`) and the replies, from JS8Call's source.
3. JS8-Tactical's reports (SITREP, SALUTE, SPOT, check-in, POSREP), #tags, #JAM, resend requests, digest.
4. CommStat: StatRep 5.1 (the twelve scores, `+` all green, `{&%}` and `{F%}` marks), alerts by colour, check-ins.
For each: sample lines as sent on air, how a receiver parses them, and the licence of the source you read. Worktree `/home/user/Work/pmr171-wt/js8-formats` (branch `js8-formats`). Commit and push (`git push -u origin js8-formats`). Hand back at most 3 lines.
