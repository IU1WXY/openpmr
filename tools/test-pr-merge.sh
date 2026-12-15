#!/usr/bin/env bash
# Tests of tools/pr-merge.sh, tools/doc-pr.sh, tools/merge-push-guard.sh and tools/check-record.sh, with gh faked:
# a bare clone of this repository stands in for GitHub, and a fake gh answers from files and merges there as
# GitHub would (a merge commit by a noreply author). Never touches the real remote. Two cases run the public-tree
# check on the whole tree (about a minute together). Folder: $PR_TEST_DIR, default $CLAUDE_JOB_DIR/tmp/chg-pr-merge.
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd -P)
T="${PR_TEST_DIR:-${CLAUDE_JOB_DIR:-${TMPDIR:-/tmp}}/tmp/chg-pr-merge}"
rm -rf "${T:?}"; mkdir -p "$T/bin" "$T/gh" "$T/rec"
pass=0; fail=0
ck() { if [ "$1" = ok ]; then pass=$((pass + 1)); else fail=$((fail + 1)); echo "FAIL: $2"; fi; }
O=$T/o.git M=$T/m
git clone -q --bare --local "$ROOT" "$O" || exit 9
git -C "$O" update-ref refs/heads/master "$(git -C "$ROOT" rev-parse HEAD)" && git -C "$O" symbolic-ref HEAD refs/heads/master
git clone -q --no-checkout "$O" "$M" && git -C "$M" checkout -q master -- tools .github STATUS.md || exit 9
cp "$ROOT"/tools/{pr-merge,doc-pr,check-record,merge-push-guard,source-archive,public-tree-check}.sh "$M/tools/"
git -C "$M" config user.name t; git -C "$M" config user.email t@t
mkdir -p "$T/tmpd"; export OPENPMR_CHECKS=$T/rec PATH="$T/bin:$PATH" FAKE=$T/gh O TMPDIR=$T/tmpd
cat >"$T/bin/gh" <<'GH'
#!/usr/bin/env bash
# fake gh: pr view, pr merge, pr create; state in $FAKE (pr-N: the tsv pr-merge.sh asks for; merge-N; calls)
echo "$*" >>"$FAKE/calls"
case "$1 $2" in
  "pr view")
    if [[ $* == *mergeCommit* ]]; then cat "$FAKE/merge-$3"; else cat "$FAKE/pr-$3"; fi ;;
  "pr merge")
    n=$3; sha=$(cut -f4 "$FAKE/pr-$n")
    [[ " $* " == *" --merge "* && " $* " == *" --match-head-commit $sha "* ]] || { echo "fake: bad merge args" >&2; exit 1; }
    [ "$(git -C "$O" rev-parse "refs/pull/$n/head")" = "$sha" ] || { echo "fake: head moved" >&2; exit 1; }
    if [ -f "$FAKE/move-master" ]; then   # another pull request merged first
      x=$(git -C "$O" commit-tree "$(git -C "$O" rev-parse 'master^{tree}')" -p master -m other) && git -C "$O" update-ref refs/heads/master "$x"
      b=$(echo other | git -C "$O" hash-object -w --stdin); idx=$(mktemp); GIT_INDEX_FILE=$idx git -C "$O" read-tree master
      GIT_INDEX_FILE=$idx git -C "$O" update-index --add --cacheinfo "100644,$b,other.txt"; t=$(GIT_INDEX_FILE=$idx git -C "$O" write-tree); rm -f "$idx"
      x=$(git -C "$O" commit-tree "$t" -p master -m other) && git -C "$O" update-ref refs/heads/master "$x"
    fi
    t=$(git -C "$O" merge-tree --write-tree master "$sha") || exit 1
    m=$(GIT_AUTHOR_NAME=gh GIT_AUTHOR_EMAIL=1+gh@users.noreply.github.com GIT_COMMITTER_NAME=GitHub GIT_COMMITTER_EMAIL=noreply@github.com \
      git -C "$O" commit-tree "$t" -p master -p "$sha" -m "Merge pull request #$n") && git -C "$O" update-ref refs/heads/master "$m" && echo "$m" >"$FAKE/merge-$n" ;;
  "pr create")
    head=""; while [ $# -gt 0 ]; do [ "$1" = --head ] && head=$2; shift; done
    n=$(( $(ls "$FAKE" | grep -c '^pr-') + 100 )); sha=$(git -C "$O" rev-parse "refs/heads/$head")
    git -C "$O" update-ref "refs/pull/$n/head" "$sha"
    printf 'OPEN\tfalse\tmaster\t%s\tNONE\thttps://github.com/x/y/pull/%s\n' "$sha" "$n" >"$FAKE/pr-$n"
    echo "https://github.com/x/y/pull/$n" ;;
  *) echo "fake gh: $*" >&2; exit 1 ;;
esac
GH
chmod +x "$T/bin/gh"
. "$M/tools/check-record.sh"
# mk BASE PATH TEXT: a commit on BASE with PATH set to TEXT, made in $M with a temporary index
mk() {
  local idx=$T/idx b t; rm -f "$idx"
  GIT_INDEX_FILE=$idx git -C "$M" read-tree "$1" && b=$(printf '%s\n' "$3" | git -C "$M" hash-object -w --stdin) &&
    GIT_INDEX_FILE=$idx git -C "$M" update-index --add --cacheinfo "100644,$b,$2" && t=$(GIT_INDEX_FILE=$idx git -C "$M" write-tree) &&
    git -C "$M" commit-tree "$t" -p "$1" -m "t $2"
}
# pr N SHA [STATE DRAFT BASE REVIEW]: the pull request as gh would show it, its head pushed to refs/pull/N/head
pr() {
  git -C "$M" push -q origin "$2:refs/pull/$1/head" || exit 9
  printf '%s\t%s\t%s\t%s\t%s\thttps://github.com/x/y/pull/%s\n' "${3:-OPEN}" "${4:-false}" "${5:-master}" "$2" "${6:-APPROVED}" "$1" >"$T/gh/pr-$1"
}
P="$M/tools/pr-merge.sh"
run() { (cd "$M" && "$P" "$@") >"$T/out" 2>&1; }
master() { git -C "$O" rev-parse master; }
merged() { git -C "$O" merge-base --is-ancestor "$1" master; }

run; [ $? = 2 ] && ck ok || ck no "no argument not usage"
run 12x; [ $? = 2 ] && ck ok || ck no "bad number not usage"
B=$(master)
c=$(mk "$B" tools/zz-code.sh "echo 1")
pr 1 "$c"; run 1 && ck no "code without a record merged" || { ! merged "$c" && grep -q 'no passing merge-check' "$T/out" && ck ok || ck no "code without a record: $(tail -1 "$T/out")"; }
rec_write merge-check "$c" "$(git -C "$M" rev-parse "$c^{tree}")" "FAIL: x"
run 1 && ck no "failing record merged" || ck ok
for s in "CLOSED false master APPROVED" "OPEN true master APPROVED" "OPEN false main APPROVED" "OPEN false master REVIEW_REQUIRED" "OPEN false master CHANGES_REQUESTED"; do
  set -- $s; pr 1 "$c" "$1" "$2" "$3" "$4"
  rec_write merge-check "$c" "$(git -C "$M" rev-parse "$c^{tree}")" pass
  run 1 && ck no "merged with $s" || { ! merged "$c" && ck ok || ck no "merged with $s"; }
done
grep -c . "$T/gh/calls" >/dev/null; ! grep -q '^pr merge' "$T/gh/calls" && ck ok || ck no "gh pr merge called on a refusal"
pr 1 "$c"; run 1 && merged "$c" && [ "$(git -C "$O" rev-parse master^2)" = "$c" ] && ck ok || ck no "code with a record not merged: $(tail -1 "$T/out")"
grep -q "GitHub's merge commit" "$T/out" && grep -q '1 t <t@t>' "$T/out" && ck ok || ck no "authors not printed"
[ "$(git -C "$O" rev-parse 'master^{tree}')" = "$(git -C "$M" rev-parse "$c^{tree}")" ] && ck ok || ck no "merge tree differs"
B=$(master)
old=$(mk "$B^1" tools/zz-old.sh "echo 2"); pr 2 "$old"
rec_write merge-check "$old" "$(git -C "$M" rev-parse "$old^{tree}")" pass
run 2 && ck no "head without master merged" || { grep -q "doesn't contain origin/master" "$T/out" && ck ok || ck no "stale head: $(tail -1 "$T/out")"; }
o=$(mk "$B" tools/merge-check.sh "# changed"); pr 3 "$o" OPEN false master NONE
rec_write merge-check "$o" "$(git -C "$M" rev-parse "$o^{tree}")" pass
run 3 && ck no "CODEOWNERS path without approval merged" || { grep -q 'CODEOWNERS' "$T/out" && ck ok || ck no "owned: $(tail -1 "$T/out")"; }
o2=$(mk "$B" uhsdr/mchf-eclipse/drivers/pmr171/pmr171_txswitch_glue.c "x"); pr 4 "$o2" OPEN false master NONE
rec_write merge-check "$o2" "$(git -C "$M" rev-parse "$o2^{tree}")" pass
run 4 && ck no "glob CODEOWNERS path without approval merged" || ck ok
h=$(mk "$B" tools/zz-h.sh "echo h"); pr 5 "$h"; rec_write merge-check "$h" "$(git -C "$M" rev-parse "$h^{tree}")" pass
printf 'OPEN\tfalse\tmaster\t%s\tAPPROVED\turl\n' "$c" >"$T/gh/pr-5"
run 5 && ck no "moved head merged" || { grep -q 'head moved' "$T/out" && ck ok || ck no "moved head: $(tail -1 "$T/out")"; }
pr 5 "$h"; touch "$T/gh/move-master"
run 5 && ck no "tree change after master moved passed" || { grep -q 'not the checked tree' "$T/out" && ck ok || ck no "moved master: $(tail -1 "$T/out")"; }
rm -f "$T/gh/move-master"
B=$(master)
mix=$(mk "$(mk "$B" docs/reports/zz.md "r")" tools/zz-mix.sh "m"); pr 6 "$mix" OPEN false master NONE
run 6 && ck no "docs plus code merged without a merge check" || { grep -q 'no passing merge-check' "$T/out" && ck ok || ck no "mixed: $(tail -1 "$T/out")"; }
d=$(mk "$B" docs/reports/zz-report.md "a report"); pr 7 "$d" OPEN false master NONE
timeout 300 bash -c 'cd "$1" && "$2" 7' _ "$M" "$P" >"$T/out" 2>&1 && merged "$d" && grep -q 'public-tree check on .*: pass' "$T/out" && rec_pass docs-check "$(git -C "$M" rev-parse "$d^{tree}")" && ck ok || ck no "docs-only not merged: $(tail -2 "$T/out" | tr '\n' ' ')"
# doc-pr.sh
D="$M/tools/doc-pr.sh"
(cd "$M" && "$D" "Bad" tools/pr-merge.sh) >"$T/out" 2>&1 && ck no "doc-pr took a tool" || { grep -q 'not on the docs-only list' "$T/out" && ck ok || ck no "doc-pr tool: $(tail -1 "$T/out")"; }
(cd "$M" && "$D" "Nothing" STATUS.md) >"$T/out" 2>&1 && ck no "doc-pr with no change passed" || { grep -q 'no change' "$T/out" && ck ok || ck no "doc-pr no change: $(tail -1 "$T/out")"; }
git -C "$M" fetch -q origin master; git -C "$M" show origin/master:STATUS.md >"$M/STATUS.md"; echo "status line from the test" >>"$M/STATUS.md"
(cd "$M" && timeout 300 "$D" "Status: test line" STATUS.md) >"$T/out" 2>&1 && [ "$(git -C "$O" show master:STATUS.md | tail -1)" = "status line from the test" ] &&
  [ "$(git -C "$O" log -1 --format=%s master^2)" = "Status: test line" ] && git -C "$O" rev-parse -q --verify "refs/heads/$(grep -o 'docs-status-test-line-[0-9-]*' "$T/out" | head -1)" >/dev/null &&
  ck ok || ck no "doc-pr not merged: $(tail -2 "$T/out" | tr '\n' ' ')"
# merge-push-guard.sh (the pre-push hook): a push of master carrying a merge
G="$M/tools/merge-push-guard.sh"
B=$(master); a=$(mk "$B" tools/zz-a.sh a); mg=$(git -C "$M" commit-tree "$(git -C "$M" rev-parse "$a^{tree}")" -p "$B" -p "$a" -m merge)
top=$(mk "$mg" STATUS.md "after the merge")
hook() { (cd "$M" && echo "refs/heads/master $1 refs/heads/master $2" | OPENPMR_CHECKS=$3 "$G" "${4:-main}" origin url) >"$T/out" 2>&1; }
mkdir -p "$T/rec2"
hook "$top" "$B" "$T/rec2" && ck no "guard passed a merge with no record" || ck ok
OPENPMR_CHECKS=$T/rec2 rec_write merge-check "$mg" "$(git -C "$M" rev-parse "$mg^{tree}")" "FAIL: x"
hook "$top" "$B" "$T/rec2" && ck no "guard passed on a failing record" || ck ok
OPENPMR_CHECKS=$T/rec2 rec_write merge-check "$mg" "$(git -C "$M" rev-parse "$mg^{tree}")" pass
hook "$top" "$B" "$T/rec2" && ck ok || ck no "guard refused a checked merge: $(tail -1 "$T/out")"
hook "$a" "$B" "$T/rec2" && ck ok || ck no "guard refused a push with no merge"
hook "$top" "$B" "$T/rec2" fork && ck no "fork side passed a merge" || ck ok
mg2=$(git -C "$M" commit-tree "$(git -C "$M" rev-parse "$top^{tree}")" -p "$top" -p "$a" -m merge2)
hook "$mg2" "$B" "$T/rec2" && ck no "guard passed a merge newer than the check" || ck ok
echo "pr-merge tests: $pass passed, $fail failed"
[ "$fail" = 0 ]
