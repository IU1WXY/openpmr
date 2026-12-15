# changeover: our side moves to the pull-request workflow (issue #3)

Brief `docs/briefs/changeover.md`; branch `chore-3-changeover`, from master 5615580f with `origin/docs-3-tx-paths` and `origin/docs-contributing` merged in (54518c3e).

## Needs the coordinator
- The brief asks for every project rule to stay in `CLAUDE.md` and for `CLAUDE.md` under 600 words: with every rule word for word that came to 904 words. The task-only ones (the purpose quotes, "stock", stock features, unknown hardware, the README at each version) moved word for word to `docs/project-rules.md`, which `CLAUDE.md` points to (not imported): 570 words. Importing it instead costs about 420 words on every call.

## 1. CLAUDE.md split (commit below)
Attributions "the user" and "in my words" in the shared files now read "@picocryptfan"; quotes and dates unchanged.

| Old line | Now |
|---|---|
| Follow `CORE.md` ... GUIDE.md §7 | picocryptfan.md, How I work |
| This file rides on every call ... | CLAUDE.md |
| What it's for / Done / Control (purpose quotes) | project-rules.md, Purpose |
| TX lock and TX range | CLAUDE.md |
| Sideband | CLAUDE.md |
| Other models | CLAUDE.md |
| Name: OpenPMR | CLAUDE.md |
| Status file | picocryptfan.md, How I work |
| Commit identity | picocryptfan.md, Identity, plus a new sentence on GitHub's merge commits |
| My time zone | picocryptfan.md, Identity |
| Two repositories, public, release or tag, GPLv3 | CLAUDE.md as "One repository" (the fold, #2), public and GPLv3 word for word; "A release or a tag needs my word" to picocryptfan.md, Releases |
| Never commit `vendor/` or `swd/` | CLAUDE.md; "The stock flash backup is ..." to picocryptfan.md, Setup |
| Every new version on GitHub: README, facebook post | project-rules.md |
| Daily updates after the first release | picocryptfan.md, Releases |
| Push each commit; force-push hand-offs; junk | picocryptfan.md, Pushes |
| "Stock" means Guohetec's; the tuner copies the stock | project-rules.md |
| Stock features (encryption, hopping) | project-rules.md |
| Unknown hardware | project-rules.md |
| Docs list | CLAUDE.md |
| Agents: lean type, rank 1 | picocryptfan.md, How I work ("in the fork too" dropped: no fork since #2) |
| Builds: one heavy build at a time | picocryptfan.md, Setup |
| Device: probe, battery, pinout power rule | picocryptfan.md, Setup |
| Device: sectors 0, 14, 15 and the EEPROM | CLAUDE.md |
| Device: radio tests, device hours, settings loss | picocryptfan.md, What my agents may do |
| Device: TX key-ups, the coordinator's lowest-power key-ups | picocryptfan.md, What my agents may do |
| Device: no dummy load | picocryptfan.md, Setup |
| (new) imports, fail-safe, `CONTRIBUTING.md` and `project-rules.md` pointers | CLAUDE.md |
| (new) Merging: the coordinator through `pr-merge.sh`, job agents stop at a draft | picocryptfan.md |

## Next
Item 2, `docs/working.md`.
