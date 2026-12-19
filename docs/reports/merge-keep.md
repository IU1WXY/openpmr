# merge-keep: approvals survive master moving (check the merge, not the branch)

Brief: `~/.local/state/openpmr/briefs/merge-keep.md`; design: `~/.cache/openpmr-jobs/merge-keep-design/report.md`. Branch `merge-keep` from origin/master 4ba3bc82.

## Done
- Code: `tools/pr-check-prep.sh` (new), `tools/pr-merge.sh`, `tools/check-record.sh` (`rec_write` base/head lines via `REC_BASE`/`REC_HEAD`, `rec_by_head`), `tools/merge-check.sh` (records base and head for a two-parent HEAD). Commit: see below.

## Next
- Host tests in `tools/test-pr-merge.sh` and `tools/test-merge-check.sh`, then `docs/working.md` (Merges), then the draft pull request.
