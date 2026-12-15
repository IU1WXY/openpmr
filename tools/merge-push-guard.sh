#!/usr/bin/env bash
# pre-push guard: refuse pushing master (main) when the push carries a merge
# commit that the last finished merge check did not include.
# Installed as .git/hooks/pre-push (docs/working.md). Since uhsdr/ is part of this
# repository (issue #2) the check covers no fork: the old fork clone's hook
# (`fork`) refuses every push of pmr171 that carries a merge.
# It needs the check to have run to DONE on the merge and passed ("result pass",
# written by tools/merge-check.sh): a check that ran but failed refuses the push.
side=${1:?main or fork}; shift
# The hooks live in each repository's common git dir, so worktrees share them:
# paths come from this script's own place in the main tree, never the worktree.
log=$(cd "$(dirname "$0")/.." && pwd)/build/merge-check.txt
if [ "$side" = main ]; then branch=refs/heads/master; else branch=refs/heads/pmr171; fi
zero=0000000000000000000000000000000000000000
while read -r lref lsha rref rsha; do
  [ "$rref" = "$branch" ] || continue
  [ "$lsha" = "$zero" ] && continue
  if [ "$rsha" = "$zero" ]; then range=$lsha; else range=$rsha..$lsha; fi
  merges=$(git rev-list --merges "$range")
  [ -z "$merges" ] && continue
  if [ "$side" != main ]; then
    echo "merge-push-guard: pmr171-uhsdr is folded into this repository as uhsdr/ (issue #2); merge into master instead" >&2; exit 1; fi
  if [ ! -f "$log" ] || ! tail -1 "$log" | grep -q '^DONE'; then
    echo "merge-push-guard: no finished merge check ($log); push the merge after it" >&2; exit 1; fi
  if ! grep -q '^result pass' "$log"; then
    echo "merge-push-guard: the last merge check did not pass ($(grep -m1 '^result' "$log" | cut -c1-120)); fix it and run tools/merge-check.sh again" >&2; exit 1; fi
  start=$(grep -m1 '^start ' "$log")
  checked=$(echo "$start" | awk '{print $3}')
  for m in $merges; do
    if ! git merge-base --is-ancestor "$m" "$checked" 2>/dev/null; then
      echo "merge-push-guard: merge $(git rev-parse --short "$m") is newer than the last check ($checked); run tools/merge-check.sh first" >&2; exit 1; fi
  done
done
exit 0
