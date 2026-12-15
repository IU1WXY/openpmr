# js8-tools: report

Brief `docs/briefs/js8-tools.md`, branch `js8-tools`, 15 Dec 2026 (UTC). Design and sources: `docs/js8-tools.md`. Research only: no code, no device, nothing posted.

- "CommSat" was not found; CommStat (Manuel Ochoa N0DDK, GPLv3, v5.9.2 of 27 Nov 2026) is the JS8Call status-board tool, taken as meant.
- "s2" is the GitHub account `s2underground`, author "S2 Underground"; no person is named. JS8-Tactical (GPLv3, v1.2.0-alpha.8, 11 Dec 2026) is a full Android JS8 station on JS8Core, its code written by Claude.
- JS8Spotter is MIT (KF7MIX), CommStat and Subspace Edition GPLv3: all four may come into our GPLv3 app, code or ideas, with credit.
- CommStat and JS8Spotter only drive JS8Call over its TCP API (2442); their value is on-air formats and workflows, which our app can carry natively, and a laptop API bridge would let them run against our radio as they are.
- Subspace mode is a new on-air mode (4-GFSK, ~150 Hz, LDPC(174,91), clock-free); plain JS8Call can't decode it, but Subspace stations still speak plain JS8. HAIL, ARQ and route frame layouts: not found yet (job 7).

Questions for the owner:
1. Mirror JS8-Tactical as a public fork, or pin it and check for new releases by script? Recommend the pin and check (`docs/js8-tools.md`); a fork is public and adds nothing we use. Said nothing: pin.
2. CommStat's internet backbone sends traffic to a server we don't run: leave it out? Recommend out. Said nothing: out.
3. Auto-responders and scheduled sends transmit with nobody at the radio: allow as settings, off by default? Recommend yes, off by default. Said nothing: off and hidden.
4. A JS8Call API bridge (TCP 2442) in the laptop app so CommStat and JS8Spotter run unchanged: build it? Recommend yes (job 5). Said nothing: it waits after jobs 1 to 4.
