# fold-uhsdr: pmr171-uhsdr folded in as uhsdr/ (issue #2)

Brief `docs/briefs/fold-uhsdr.md`; branch `chore-2-fold-uhsdr`, from master 9e480fd0.

## Import
- 56c20eee: the tree of fork eaf48bce43926a8ae2d14fdae07d221dca25be12 (`git archive`), 2,629 files, 138,790,605 B (`du -sb`); `.gitignore` no longer ignores `/uhsdr/`. The `uhsdr/` tree hash, ccf0d604, is the fork commit's own. No `.bin`, `.elf`, `.hex`, `.o`, `.a`, `vendor/` or `swd/` path. `uhsdr/mchf-eclipse/.settings/.gitignore` ignores itself (`**`) and was added with `-f`, as the fork tracks it.

## Tools (one commit each, with its test)
- 7b05717c `wt-new.sh <job> [base]`: one worktree; a third argument is refused. Run in a throwaway clone with HOME moved: rc 0, 2,629 uhsdr files tracked, identity, submodules, 2 ELFs; 3 arguments rc 2.
- 8ca5334c `merge-check.sh`: start line `start HH:MMZ <hash> <subject>`, no fork hash; "uhsdr dirty after" is `git status --short -- uhsdr`. Still refuses outside the main checkout (from this worktree: rc 2).
- fd484c38 `merge-push-guard.sh`: master as before (start line field 3); the `fork` side refuses any push of pmr171 carrying a merge. The hook line `exec <main>/tools/merge-push-guard.sh main "$@"` needs no change. Made-up check logs: 8 of 8 cases as wanted.
- 1fa1892f `build-uhsdr.sh`: SOURCE_DATE_EPOCH from this repository's last commit (was the fork's); the missing-`uhsdr/` message no longer says to clone UHSDR. 177308da `build-twice.sh`: one commit in the record.
- d807efe6 `source-archive.sh REF OUTDIR`: one `pmr171-open-source-<hash>.tar.gz`, `uhsdr/` inside, and SHA256SUMS; refuses a REF or an archive without `uhsdr/`.
- 90201fd9 `release-version.sh`: one merge list. 1b4980b0 `release-files.sh`: FW-NEW.bin and one archive (`pmr171-uhsdr-*` refused as extra). 656d285d `release-tag-check.sh`: one repository. f489dc26 `tester-zip.sh`: one archive (no test exists). 7fe05ba2 `daily-release.sh`: one repository, `- main <hash>` in the notes, one archive.
- No change: job-checks.sh, check-pmr171-eeprom.sh, check-pmr171-nor.sh, check-pmr171-pins.py, app-sizes.py, settings-rows-check.py, crypt_vectors.py, rx-trial.py (the word "fork" in comments only).
- Docs cc2f9a7a: `docs/working.md` (worktree steps), `docs/release-checklist.md` (1.3, 5.1, 7.3, D1, D4).

## Tests and checks
- On 7fe05ba2: test-release-files 10/0, test-release-check 14/0, test-daily-release 14/0. test-release-version 13/5, the same 5 failures on master 9e480fd0 (its own test, a stand-in fork repository): it expects no CHANGELOG.md, a release name without "beta1" and merges since the last tag, none true since test.11. The test is stale, not this change; left for the coordinator.
- `tools/job-checks.sh . firmware-pmr171 firmware-pmr171-rx` on 2da7bbdb: firmware check test rc 0, panelsim rc 0, swd 345 passed; firmware-pmr171 rc 0, 36 warnings (baseline 37), layout ok, bank 1 66,088 B free; eeprom and pin negative tests ok; firmware-pmr171-rx rc 0, 36 warnings. That build is the brief's one build.
- FW-NEW.bin from it: 1,176,864 B, test.11's published size (its SHA256SUMS checked). 407,649 bytes differ, single bytes from offset 0x328 on. `strings` differ only in the build time (06:26:37 against 13:33:27) and the stamps: test.11 holds "6e0d073b" and "eaf48bce", this build one "2da7bbdb" for both. Whether the other bytes are only the layout moved by one string less is not known; comparing symbols with test.11's ELF (not published) would settle it.
- Not run: the merge check (the coordinator's), tester-zip.sh (no test).

## Left for the changeover (#3)
- Start-up and About screens show one hash for both stamps (both read HEAD); `uhsdr/` left alone. `docs/working.md` Repositories, wt-clean on both repositories, Merges, paired bases; checklist gap B's SOURCE_DATE_EPOCH note. `wt-new.sh` prints "submodules in N/2" with 4 submodules.
- No pull request template exists in master (`.github/` has only ISSUE_TEMPLATE): the draft has a plain summary.

## Next
- The coordinator's review of the draft pull request; nothing else left in this job.
