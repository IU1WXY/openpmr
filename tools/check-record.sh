#!/usr/bin/env bash
# Check records, one file per checked tree and kind, sourced by tools/merge-check.sh, tools/pr-merge.sh and
# tools/merge-push-guard.sh. A record is <dir>/<tree>.<kind> (kind merge-check or docs-check) holding the lines
# "kind K", "commit C", "tree T", "result pass" (or "result FAIL: ..."), "time ..." and "where <checkout>".
# <dir> is $OPENPMR_CHECKS, or openpmr-checks/ in the repository's common git dir, so every worktree of a clone
# shares it. A later run on the same tree replaces the record: the last verdict counts.
rec_dir() {
  if [ -n "${OPENPMR_CHECKS:-}" ]; then echo "$OPENPMR_CHECKS"; return 0; fi
  local g; g=$(git rev-parse --path-format=absolute --git-common-dir) || return 1
  echo "$g/openpmr-checks"
}
rec_write() { # kind commit tree result...
  local d k=$1 c=$2 t=$3; shift 3
  d=$(rec_dir) && mkdir -p "$d" || return 1
  printf 'kind %s\ncommit %s\ntree %s\nresult %s\ntime %s\nwhere %s\n' "$k" "$c" "$t" "$*" "$(date -u +%Y-%m-%dT%H:%M:%SZ)" "$(pwd -P)" >"$d/$t.$k.tmp" &&
    mv -f "$d/$t.$k.tmp" "$d/$t.$k"
}
rec_pass() { # kind tree: 0 when a passing record of that kind is there for that tree
  local f; f="$(rec_dir)/$2.$1"
  [ -f "$f" ] && grep -qx "result pass" "$f" && grep -qx "tree $2" "$f" && grep -qx "kind $1" "$f"
}
rec_pass_commits() { # kind: the commit of each passing record of that kind
  local d f; d=$(rec_dir) || return 1
  for f in "$d"/*."$1"; do
    [ -f "$f" ] && grep -qx 'result pass' "$f" && awk '$1 == "commit" { print $2 }' "$f"
  done
  return 0
}
# docs_only PATH: 0 when PATH is on the docs-only list: files people and agents read, that no build, test or tool
# reads (docs/working.md, Pull requests and merges, says how that was checked), so a change to them can't change
# an image or a check's verdict. Rules files are on it too: CODEOWNERS review still applies to them.
docs_only() {
  case $1 in
    STATUS.md | README.md | CLAUDE.md | CONTRIBUTING.md | docs/status-archive.md | docs/working.md | docs/project-rules.md) return 0 ;;
    docs/hardware-unknowns.md | docs/stock-firmware.md | docs/work-plan.md) return 0 ;;
    docs/briefs/*.md | docs/reports/*.md | docs/maintainers/*.md | .claude/agents/*.md) return 0 ;;
    .github/pull_request_template.md | .github/ISSUE_TEMPLATE/*) return 0 ;;
  esac
  return 1
}
