# subspace-study: what supporting JS8Call Subspace Edition would take (the owner, 15 Dec 2026: "Also look at supporting js8call subspace edition as well")

Agent: general-purpose, Opus xhigh (protocol design against the radio's limits). Call budget 40, hard: 25 for reading (web and our code), 15 for the doc and push. Never guess (a hard rule since 8 Dec 2026): every claim with its source (file and line, or URL and section); what you can't settle is "not known" with what would settle it. No device, no code. Send outside services nothing but searches for the projects' names. Never post, star, fork or sign in anywhere. Written 15 Dec 2026 by the coordinator.

## Start
Worktree `/home/user/Work/pmr171-wt/subspace-study` (branch `subspace-study`). Read `docs/js8-tools.md` § Subspace on air and § Jobs (job 7 is this one), then Subspace Edition's own repository and site as that doc cites them: the whitepaper, `docs/protocol-comparison-jimp-vs-subspace.md`, `docs/jtty-reference`, `JS8_Mode/ft2_modem.h`, `JS8Submode.cpp` (and what `Ultra` is), `FT2OnsetDetector.cpp`, and the HAIL, typing, ARQ and route code. Ours: `firmware/ft2/` and `docs/reports/ft2-core.md` on branch `ft2-core` (`git show origin/ft2-core:docs/reports/ft2-core.md`), `firmware/js8/`, and `docs/app-sizes.md` for the room on the radio.

## What to do
1. The on-air layer exactly: each submode's symbols, tones, spacing, period and sync; how a Subspace station finds another (HAIL); the frame layouts of typing, ARQ and routes; what the 72-bit payload carries. Whether Subspace's mode and POTACAT's FT2 (what `ft2-core` built) are the same waveform or differ, and how.
2. What we already have that it can reuse (ft8_lib's LDPC(174,91), our FT2 engine, our JS8) and what is new.
3. Where each part should run: the radio (CPU and RAM against FT2's measured arena of 63,820 B and bank 1's room) or the phone and laptop app from the radio's USB audio; the clock-free onset detector's cost.
4. A design for supporting it, in jobs (each with model and call budget), interoperating with stock Subspace Edition stations, and what plain JS8 users still get. The licence (GPLv3) and the credit line.
5. Questions only the owner can answer, one line each with your recommendation.

## Leave alone
Everything but `docs/subspace-study.md` and this brief. `STATUS.md`, `README.md`, `docs/public/`, `vendor/`, `swd/`. Never run a script of the main checkout.

## Report
`docs/subspace-study.md`, at most 90 lines. Commit identity trashphyer <trashphyer@pm.me> (`git config` first); plain one-line commit messages with no trailer lines of any kind; commit and push (`git push -u origin subspace-study`). Hand back at most 3 lines.
