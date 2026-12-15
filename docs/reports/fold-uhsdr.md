# fold-uhsdr: pmr171-uhsdr folded in as uhsdr/ (issue #2)

Brief `docs/briefs/fold-uhsdr.md`; branch `chore-2-fold-uhsdr`, from master 9e480fd0.

## Import
- 56c20eee: the tree of fork eaf48bce43926a8ae2d14fdae07d221dca25be12 (`git archive`), 2,629 files, 138,790,605 B (`du -sb`); `.gitignore` no longer ignores `/uhsdr/`. The `uhsdr/` tree hash is ccf0d604, the fork commit's own tree hash. No `.bin`, `.elf`, `.hex`, `.o`, `.a`, `vendor/` or `swd/` path. `uhsdr/mchf-eclipse/.settings/.gitignore` ignores itself (`**`) and was added with `-f`, as the fork tracks it.

## Tools (one commit each, with its test)
- 7b05717c `wt-new.sh <job> [base]`: one worktree; a third argument is refused. Tried in a throwaway clone with HOME moved: rc 0, 2,629 tracked uhsdr files, identity set, submodules, 2 ELFs; 3 arguments rc 2.
- 8ca5334c `merge-check.sh`: start line `start HH:MMZ <hash> <subject>` (no fork hash); "uhsdr dirty after" is `git status --short -- uhsdr`. Still refuses outside the main checkout (run from this worktree: rc 2).
- fd484c38 `merge-push-guard.sh`: master checked as before (start line field 3); `fork` side now refuses any push of pmr171 that carries a merge. The hook line `exec <main>/tools/merge-push-guard.sh main "$@"` needs no change. Tried with made-up check logs: 8 of 8 cases as wanted.
- 1fa1892f `build-uhsdr.sh`: SOURCE_DATE_EPOCH from this repository's last commit (was the fork's); the missing-`uhsdr/` message no longer says to clone UHSDR.
- 177308da `build-twice.sh`: the record names one commit (`main <hash>`).
- d807efe6 `source-archive.sh REF OUTDIR`: one `pmr171-open-source-<hash>.tar.gz` with `uhsdr/` inside and its SHA256SUMS; refuses a REF without `uhsdr/`, and an archive without it.
- 90201fd9 `release-version.sh`: one merge list. 1b4980b0 `release-files.sh`: FW-NEW.bin and one archive (a `pmr171-uhsdr-*` file is refused as extra). 656d285d `release-tag-check.sh`: one repository. f489dc26 `tester-zip.sh`: one archive (no test exists). 7fe05ba2 `daily-release.sh`: one repository, one hash in the notes (`- main`), one archive.
- No change: job-checks.sh, check-pmr171-eeprom.sh, check-pmr171-nor.sh, check-pmr171-pins.py, app-sizes.py, settings-rows-check.py, crypt_vectors.py, rx-trial.py (the word "fork" in comments only).

## Docs
- cc2f9a7a: `docs/working.md` (worktree steps) and `docs/release-checklist.md` (1.3, 5.1, 7.3, D1, D4).

## Tests and checks
- test-release-files 10/0, test-release-check 14/0, test-daily-release 14/0 (on 7fe05ba2).
- test-release-version 13 passed, 5 failed, the same 5 on master 9e480fd0 (its test run with a stand-in fork repository): the test expects no CHANGELOG.md, a release name without "beta1" and merges since the last tag, none true since test.11. The test is stale, not this change; left for the coordinator.

## Left for the changeover (#3)
- `docs/working.md`: Repositories (line 10), wt-clean on both repositories, Merges and the paired bases. Checklist gap B still says SOURCE_DATE_EPOCH is the fork's last commit (a record of 3 Dec).
- `wt-new.sh` prints "submodules in N/2" though there are 4 submodules (not changed: not in this job).

## Next
- job-checks and the firmware-pmr171 build, then the draft pull request.
