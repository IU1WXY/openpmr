#!/usr/bin/env bash
# tools/doc-pr.sh "<message>" FILE...: the coordinator's status, brief and report commits, through a pull request.
# Each FILE is a path from the repository's top on the docs-only list (docs_only in tools/check-record.sh), taken as
# it is in this checkout's working tree. It commits them on origin/master with a temporary index (no checkout, no
# worktree), pushes that to a new branch docs-<slug>-<UTC time>, opens a pull request and merges it with
# tools/pr-merge.sh, whose docs path runs the public-tree check. This checkout's branch and files stay as they are:
# afterwards `git checkout -- FILE...` (the merge holds them) and `git merge --ff-only origin/master`.
set -uo pipefail
die() { echo "doc-pr: $*" >&2; exit 1; }
[ $# -ge 2 ] && [ -n "$1" ] || { echo 'usage: tools/doc-pr.sh "<message>" FILE...' >&2; exit 2; }
msg=$1; shift
ROOT=$(cd "$(dirname "$0")/.." && pwd -P) && cd "$ROOT" || exit 2
. tools/check-record.sh
for f in "$@"; do
  docs_only "$f" || die "$f is not on the docs-only list: it goes through a job branch"
  [ -f "$f" ] && [ ! -L "$f" ] || die "$f is not a regular file in $ROOT"
done
git fetch -q origin master || die "fetch of master failed"
base=$(git rev-parse refs/remotes/origin/master) || die "no origin/master"
slug=$(printf '%s' "$msg" | tr 'A-Z' 'a-z' | tr -c 'a-z0-9' '-' | tr -s '-' | sed 's/^-//; s/-$//' | cut -c1-30 | sed 's/-$//')
br="docs-${slug:-update}-$(date -u +%Y%m%d-%H%M%S)"
idx=$(mktemp) || die "no temporary file"
trap 'rm -f "$idx"' EXIT
GIT_INDEX_FILE=$idx git read-tree "$base" || die "read-tree failed"
for f in "$@"; do
  b=$(git hash-object -w -- "$f") && GIT_INDEX_FILE=$idx git update-index --add --cacheinfo "100644,$b,$f" || die "can't stage $f"
done
tree=$(GIT_INDEX_FILE=$idx git write-tree) || die "write-tree failed"
[ "$tree" != "$(git rev-parse "$base^{tree}")" ] || die "no change against origin/master"
c=$(git commit-tree "$tree" -p "$base" -m "$msg") || die "commit failed"
git push -q origin "$c:refs/heads/$br" || die "push of $br failed"
url=$(gh pr create --base master --head "$br" --title "$msg" --body "Docs only, made by tools/doc-pr.sh: $*") ||
  die "gh pr create failed; $br is pushed"
n=${url##*/}
[[ $n =~ ^[1-9][0-9]*$ ]] || die "gh pr create gave no pull request number: $url"
echo "opened #$n ($br)"
tools/pr-merge.sh "$n"
