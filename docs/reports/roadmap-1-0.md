# roadmap-1-0: the 1.0 stable meaning in the roadmaps (16 Dec 2026)

Brief `docs/briefs/roadmap-1-0.md`. Docs only: no build, radio or SWD. Sources: `docs/reports/stable-plan.md` (#49) and the owner's answers to its §5 (16 Dec 2026, about 05:10 UTC), quoted in `docs/release-1-roadmap.md` § 1.0 stable.

## Changes
- `docs/release-1-roadmap.md`: new section "1.0 stable" (the answers, what each settles, the meaning, the must-finish list by area, what waits for 1.x); intro no longer says 1.0 is the whole of `docs/coverage.md`; § Where we stand rewritten from stable-plan, README and `power-run-16dec.md` (the 3 Dec text said no key-up, stick install or kept settings had been tried); § After release: the 2-week gate dropped (answer 4, "No"); phase F's length marked as not required.
- `docs/roadmap.md`: header note; 0.6 row (phone app and Bluetooth after 1.0), 1.0 row renamed "1.0 stable" with the core, no tester gate; items 45 and 54 marked after 1.0; § 1.0 public points to the new section.
- `docs/install.md`: "Not yet tried on a radio" replaced by the 7 Dec stick install both ways (README), with Group A on the candidate's file still owed.
- `docs/coverage.md`: summary counts to 16 Dec (stable-plan's: 75 rows with a state, 0 / 31 / 7 / 30 / 7), the radio facts of 15 and 16 Dec, and what 1.0 takes from the list.

## How the answers were used
Q1 core list; Q2 phone and Bluetooth after 1.0 (web and Linux and Windows apps in); Q3 VHF/UHF TX in 1.0; Q4 no tester gate; Q5 duty-cycle limit and derating in 1.0, with today's limit stated as the TX timer, 40 to 60 s or off, 60 s default (setting 437); Q6 rewrite UHSDR parts only where a fault was seen on the radio; Q7 match memory per part of a band and storage review (job `tuner-memory`). Changes above: our tuner search may be the default once reliable; SWR trip seen (60 m, SWR 4); 80 m limit stays, watts setting to decide the output per band.

## Not checked or not known
- The coverage counts are stable-plan's of 16 Dec; the table's rows were not recounted (a quick count of the table's status column did not match its categories reliably).
- "Where we stand" repeats stable-plan's and README's states; none was re-read on the radio. Not known: a Windows build, test.11's web app, the TX range's three choices on the radio.
- No dates or durations added beyond those in the sources.

## Job
Commit: see the branch's last commit. Draft PR: see the hand-back. Next: the coordinator reads the questions to the owner.
