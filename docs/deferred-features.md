# Features left out for now

Every feature left out for now, one line each: what it is, where it was decided, and what brings it back. Nothing here is dropped; read this whenever a phase, roadmap or release is planned (the owner, 15 Dec 2026: "do not forget any of the features we left out for now. Do not lose them !!!!!").

## JS8 and the tactical tools

- **ATAK output** (sending what JS8 hears to ATAK). Left out 15 Dec 2026 02:40 UTC, `docs/design/js8-tactical.md` § 6 question 7. Back: after our own JS8Spotter set (§ 4's jobs) is built, or on the owner's word.
- **Mesh dashboard** (a view across mesh-linked stations, as JS8-Tactical's roadmap has it). Left out with ATAK output, same place. Back: as above.
- **AI summaries** of the traffic heard. Left out with ATAK output, same place. Back: as above.
- **JS8Call API bridge** (other JS8 programs driving our radio through JS8Call's API). After our own JS8Spotter set, 15 Dec 2026 02:40 UTC, `docs/design/js8-tactical.md` § 6 question 8 (the owner, 01:36 UTC: "build them ourselves if possible"). Back: when that set is done.
- **CommStat's features** (StatRep board, alerts, its own screens past what the tactical set covers). Lowest priority, 15 Dec 2026 01:36 UTC (the owner: "Commsat is low priority but js8spotter features are of a high priority"), `docs/js8-tools.md`. Back: after the JS8Spotter set.
- **A public mirror of JS8-Tactical** under the owner's GitHub account. `docs/js8-tools.md` (Mirror). Back: the owner's word only; it would be public.

## Subspace and JTTY

- **Subspace decoded on the radio itself**: app first, the radio only if it fits. 15 Dec 2026 02:40 UTC, `docs/subspace-study.md` § 5 question 1. Back: the `subspace-radio-time` job's timing of the M7 decode.
- **Visible Hail bolt pictures**. Later, after Subspace works with stock stations, same place, question 3. Back: `subspace-onair` passing.
- **JTTY**. After Subspace, same place, question 4. Back: Subspace done; then job 7 (`jtty`).
- **Subspace TX on air**: receive-only first, TX only with the owner there. Same place, question 5. Back: receive-only decodes matching stock Subspace stations, and the owner at the radio.

## Firmware

- **Our own bootloader**: the owner wants one some day; until then sector 0 stays untouched (CLAUDE.md, device rules). Back: the owner's word.
