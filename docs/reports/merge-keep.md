# merge-keep: approvals survive master moving (check the merge, not the branch)

Brief `~/.local/state/openpmr/briefs/merge-keep.md`, design `~/.cache/openpmr-jobs/merge-keep-design/report.md`. Branch `merge-keep` from origin/master 4ba3bc82 (nothing newer on master at the start, so no merge was needed). 19 Dec 2026, about 01:50 UTC.

## Done
- 0cfb130b, code:
  - `tools/pr-check-prep.sh N` (new): fetches master and pull/N/head, makes M = `git merge-tree --write-tree` of origin/master and the head (a conflict refuses), keeps M under `refs/openpmr/check/N`, puts a detached worktree `~/Work/pmr171-wt/check-N` at M (or moves the one there when clean and nothing runs in it), runs the submodule update, and queues `check-N` once. `OPENPMR_WT` and `OPENPMR_MCQ_QUEUE` override the folders (the tests use them).
  - `tools/merge-check.sh`: for a two-parent HEAD the record gets `base` and `head` lines (HEAD^1, HEAD^2). What it runs and refuses is unchanged.
  - `tools/check-record.sh`: `rec_write` writes those lines when `REC_BASE` and `REC_HEAD` are set (both, 40-hex, or it fails); `rec_by_head KIND COMMIT...` lists records whose head line names one of the commits.
  - `tools/pr-merge.sh`: the "head contains origin/master" refusal is gone. The checked tree is M's tree, worked out from the current master. It reads `mergeable` (CONFLICTING refuses), and a failed local merge refuses. GitHub's `refs/pull/N/merge` is fetched as a cross-check: when its parents are exactly (master, head) its tree must equal M's, otherwise it is noted as stale. Changed paths for CODEOWNERS are the union of master..M and merge-base..head; modes come from M. The public-tree check runs on a local commit of M (the head itself when the trees match). Earlier records: the old first-parent tree walk, plus records whose `head` line is the head or a first-parent ancestor, each against M with `docs_delta`; the newest counts and a FAIL wins a tie. After the merge it also says whether the first parent is the master it checked.
  - Every refusal that was there before is still there: open, not a draft, based on master, review decision, the code owner's approval of the head commit, the record or public-tree check, a FAIL on the tree itself, the head moving, master moving before the merge, the tree check after the merge. `gh pr merge --match-head-commit` was already used.
- 3f780ce4, tests:
  - `tools/test-pr-merge.sh`: 15 new checks. The prep script: makes the worktree, ref and queue entry; run twice queues once; refuses a worktree with changes; refuses a conflict. pr-merge: refuses a local conflict and gh's CONFLICTING; refuses a fresh test merge whose tree differs; notes a stale one and merges; keeps a check of master merged with the head over a docs-only move of master (head-line record, public-tree check, merged tree equals M); refuses an owned path on the head side with no approval, then merges once the head is approved although it lacks master; needs no approval for an owned path that only master changed; refuses after a code move of master; lets a newer FAIL through a head line win; refuses a FAIL of M itself. The fake gh serves `mergeable`, a helper writes `refs/pull/N/merge`, and the submodules are set to `update = none` in the test clone so the prep doesn't fetch them from GitHub.
  - One existing case changed: "head without master merged" used to expect the old refusal ("doesn't contain origin/master"). It now expects "no passing merge-check" for a record of the head's own tree only (design case b). This changes what the case expects, as the brief asks; it removes no check.
  - `tools/test-merge-check.sh`: a one-parent HEAD writes no base/head line; a two-parent HEAD writes `base`/`head` between tree and result.
- 635b8f4c, docs: `docs/working.md`, Pull requests and merges (steps 1 to 3 and the check-records bullet; the two cases still open are named).

## Tests (on 3f780ce4; later commits are docs only)
- `tools/test-pr-merge.sh`: 76 passed, 0 failed. The first run had 75 passed and 1 failed. The failing case was a mistake in the test's set-up: the check worktree was older than a code merge made in between, so pr-merge was right to refuse. The fix re-runs prep before the record is written.
- `tools/test-merge-check.sh`: 18 of 18 ok. Run with the scripts of 4ba3bc82, the new "two-parent HEAD records base and head" case fails (17 of 18), as expected.
- The new pr-merge cases were not run against the old `pr-merge.sh`. The refusal it had for a head without master is removed in 0cfb130b's diff.
- A merge check by someone else was running when the pr-merge test started. That test isn't on the brief's list of heavy runs. No full host suite was run, and no build.

## Not done or not known
- Not run for real: no `pr-check-prep.sh` on a real pull request, no queued check, no `pr-merge.sh`. The coordinator's first real use is also the first test that the queue runner takes a detached `check-N` worktree and that `merge-check.sh` passes there. Its "files changed or untracked at start" and "head moved" lines read HEAD, which is detached: that should be fine, but it hasn't been checked.
- Whether GitHub's reviewDecision changes when master moves is not known (design, Aram's side).
- Still open, as before: master moving between the last fetch and GitHub's merge is caught only after the merge, and merges made outside `pr-merge.sh` aren't caught at all.

## Docs made out of date (not changed: the brief names only working.md)
- `CONTRIBUTING.md` l.8 and l.22, and `.github/pull_request_template.md` ("Up to date with master by merging it in"): merging master in is still allowed, just no longer needed.
- `docs/working.md` l.38 ("GitHub enforces nothing yet") was already out of date; #141 updates it.

## Next
- Coordinator: an Opus xhigh review, then one merge check of this branch through the queue, then a first real use on one of #119, #118, #134 or #107.

## Fix round: Aram's review and review-156 (fix-156)

- Review M2, the path diff fails closed: ca36727b. Each `git diff` list goes to a file with `|| die`, and an empty list refuses. Test: a git wrapper that fails `diff -z --name-only`.
- Aram's point 2, a code-owned path changed on both sides: 1f1176c0. Refuses unless the head contains master when a CODEOWNERS path is in both diff(merge-base, master) and diff(merge-base, head). Test: master and the head change different lines of one owned file; refused with the head approved, merged once the head contains master.

Next: review M1 (stale test merge), L4 (base and head lines only on a check-N merge), L5 (tests), then the test runs.
