#!/usr/bin/env bash
# tools/pr-merge.sh <number>: the coordinator's merge of one pull request (docs/working.md, Pull requests and merges).
# It refuses unless the pull request is open, not a draft and based on master; its head contains origin/master;
# GitHub's review decision allows it, and one that changes a CODEOWNERS path (the base's .github/CODEOWNERS) is
# approved; and a passing check record (tools/check-record.sh) is there for the head's tree: tools/merge-check.sh's,
# or for a pull request that changes only docs-only paths (docs_only in tools/check-record.sh) the public-tree
# check, which this script runs and records itself. Then `gh pr merge <n> --merge --match-head-commit <head>`; then
# it checks the merge commit's tree is the checked tree and prints the authors. GitHub makes the merge commit, so its
# author is the merging account's GitHub noreply address: that is expected, not a wrong identity.
# Exit 0 merged, 1 refused or failed, 2 usage. It changes no file of the checkout it runs in.
set -uo pipefail
die() { echo "pr-merge: $*" >&2; exit 1; }
n=${1:-}
[ $# -eq 1 ] && [[ $n =~ ^[1-9][0-9]*$ ]] || { echo "usage: tools/pr-merge.sh <number>" >&2; exit 2; }
ROOT=$(cd "$(dirname "$0")/.." && pwd -P) && cd "$ROOT" || exit 2
. tools/check-record.sh

# codeowned PATH BASE: 0 when a pattern of BASE's .github/CODEOWNERS covers PATH (a * may cross a /: stricter)
codeowned() {
  local pat
  while read -r pat _; do
    case $pat in '' | '#'*) continue ;; esac
    if [[ $pat == /* ]]; then pat=${pat#/}; else [[ $pat == */* ]] || { [[ ${1##*/} == $pat ]] && return 0; continue; }; fi
    if [[ $pat == */ ]]; then [[ $1 == "$pat"* ]] && return 0; else [[ $1 == $pat || $1 == "$pat"/* ]] && return 0; fi
  done < <(git show "$2:.github/CODEOWNERS" 2>/dev/null)
  return 1
}

info=$(gh pr view "$n" --json state,isDraft,baseRefName,headRefOid,reviewDecision,url \
  --jq '[.state, (.isDraft | tostring), .baseRefName, .headRefOid, (if (.reviewDecision // "") == "" then "NONE" else .reviewDecision end), .url] | @tsv') ||
  die "gh pr view $n failed"
IFS=$'\t' read -r state draft base sha review url <<<"$info"
[ "$state" = OPEN ] || die "#$n is $state, not open"
[ "$draft" = false ] || die "#$n is a draft: mark it ready first (gh pr ready $n)"
[ "$base" = master ] || die "#$n is based on $base, not master"
[[ $sha =~ ^[0-9a-f]{40}$ ]] || die "#$n: no head commit in gh's answer"
git fetch -q origin master "+refs/pull/$n/head:refs/remotes/origin/pr/$n" || die "fetch of master and #$n failed"
[ "$(git rev-parse "refs/remotes/origin/pr/$n")" = "$sha" ] || die "#$n's head moved while it was read: run it again"
master=$(git rev-parse refs/remotes/origin/master)
git merge-base --is-ancestor "$master" "$sha" ||
  die "#$n's head ${sha:0:8} doesn't contain origin/master ${master:0:8}: merge master into the branch, push, and run the checks on that result"
tree=$(git rev-parse "$sha^{tree}")

docs=1 owned=0 count=0
while IFS= read -r p; do
  count=$((count + 1))
  mode=$(git ls-tree "$sha" -- "$p" | awk '{ print $1 }')
  { docs_only "$p" && { [ -z "$mode" ] || [ "$mode" = 100644 ]; }; } || docs=0
  codeowned "$p" "$master" && owned=$((owned + 1))
done < <(git diff --name-only --no-renames "$master" "$sha")
[ $count -gt 0 ] || die "#$n changes nothing against master"
case $review in
  APPROVED) ;;
  NONE) [ $owned -eq 0 ] || die "#$n changes $owned CODEOWNERS path(s) and has no approval" ;;
  *) die "#$n: GitHub's review decision is $review" ;;
esac

kind=merge-check
if [ $docs = 1 ] && ! rec_pass merge-check "$tree"; then
  kind=docs-check
  if ! rec_pass docs-check "$tree"; then
    tmp=$(mktemp -d "${TMPDIR:-/tmp}/pr-merge.XXXXXX") || die "no temporary folder"
    trap 'rm -rf "${tmp:?}"' EXIT
    if tools/source-archive.sh "$sha" "$tmp/src" >"$tmp/log" 2>&1 && mkdir "$tmp/pub" &&
      tar -xzf "$tmp"/src/*.tar.gz -C "$tmp/pub" --strip-components=1 && tools/public-tree-check.sh "$sha" "$tmp/pub" >>"$tmp/log" 2>&1; then
      r=pass
    else
      r="FAIL: $(tail -1 "$tmp/log" | cut -c1-160)"
    fi
    rec_write docs-check "$sha" "$tree" "$r" || die "can't write the record"
    echo "public-tree check on ${sha:0:8}: $r"
  fi
fi
rec_pass "$kind" "$tree" ||
  die "no passing $kind record for #$n's head tree ${tree:0:8} (commit ${sha:0:8}): run tools/merge-check.sh in a worktree at that commit"

git fetch -q origin master || die "fetch of master failed"
[ "$(git rev-parse refs/remotes/origin/master)" = "$master" ] || die "master moved while #$n was checked: run it again"
gh pr merge "$n" --merge --match-head-commit "$sha" || die "gh pr merge $n failed: see gh pr view $n"
m=$(gh pr view "$n" --json mergeCommit --jq '.mergeCommit.oid') && [[ $m =~ ^[0-9a-f]{40}$ ]] || die "#$n: gh reports no merge commit"
git fetch -q origin master || die "fetch of master after the merge failed"
git merge-base --is-ancestor "$m" refs/remotes/origin/master || die "merge commit ${m:0:8} is not on origin/master"
[ "$(git rev-parse "$m^2")" = "$sha" ] || die "merge commit ${m:0:8}'s second parent is not #$n's head ${sha:0:8}"
[ "$(git rev-parse "$m^{tree}")" = "$tree" ] ||
  die "merge commit ${m:0:8}'s tree is not the checked tree ${tree:0:8}: master moved before the merge; check origin/master now"
echo "merged #$n as ${m:0:8}, tree ${tree:0:8} as checked ($kind)"
git log -1 --format="  %h %an <%ae>: GitHub's merge commit (the merging account's noreply address)" "$m"
echo "  the branch's commits, by author:"
git log --format='%an <%ae>' "$m^1..$m^2" | sort | uniq -c | sed 's/^ */    /'
