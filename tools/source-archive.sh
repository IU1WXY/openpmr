#!/usr/bin/env bash
# Usage: tools/source-archive.sh REF OUTDIR
# The source archive for a release (GPLv3): `git archive` of this repository at REF, the UHSDR fork's
# code inside it as uhsdr/ (issue #2), as OUTDIR/pmr171-open-source-<short>.tar.gz,
# and OUTDIR/SHA256SUMS. OUTDIR must be new or empty and outside every repository (checked after
# symlinks and .. are resolved); on any failure the script removes what it wrote. `git archive` leaves out
# everything gitignored, and the main archive leaves out the internal paths in PRIVATE (a default for the
# owner to confirm: gap D of docs/release-checklist.md). The script still fails if an archive holds a
# top-level vendor/ or swd/ path (tools/swd/ is our own committed tooling and is not that), a PRIVATE
# path, a flash dump, a key or a build output, or lacks uhsdr/.
set -euo pipefail
unset GIT_DIR GIT_WORK_TREE GIT_CEILING_DIRECTORIES
PRIVATE=(CLAUDE.md STATUS.md OPEN-FIRMWARE-HANDOFF.md .claude docs/briefs docs/reports docs/status-archive.md)
die() { echo "$1" >&2; exit "${2:-2}"; }
[ $# -eq 2 ] || die "usage: $0 REF OUTDIR (one repository since issue #2: no fork ref)"
ref_main=$1
ROOT=$(cd "$(dirname "$0")/.." && pwd -P)
git -C "$ROOT" rev-parse --git-dir >/dev/null 2>&1 || die "not a repository: $ROOT"
# The ref first, so a bad one leaves nothing behind; the archive is made from the full hash.
c_main=$(git -C "$ROOT" rev-parse --verify --quiet --end-of-options "$ref_main^{commit}") \
  || die "no such commit in this repository: $ref_main"
h_main=$(git -C "$ROOT" rev-parse --short=10 "$c_main")
a_main="pmr171-open-source-$h_main"
# OUTDIR: absolute, symlinks and .. resolved, then checked at its nearest existing folder.
git -C "$ROOT" cat-file -e "$c_main:uhsdr/mchf-eclipse" 2>/dev/null || die "refused: $ref_main has no uhsdr/ (older than the fold, issue #2)"
out=$(realpath -m -- "$2")
up=$out; while [ ! -d "$up" ]; do up=$(dirname -- "$up"); done
if git -C "$up" rev-parse --git-dir >/dev/null 2>&1; then die "refused: $out is inside a repository"; fi
made=0; ok=0
if [ -e "$out" ]; then
  [ -d "$out" ] || die "refused: $out is not a folder"
  [ -z "$(ls -A -- "$out")" ] || die "refused: $out is not empty"
fi
cleanup() {
  [ "$ok" = 1 ] && return
  rm -f -- "$out/$a_main.tar.gz" "$out/SHA256SUMS"
  [ "$made" = 0 ] || rmdir -- "$out" 2>/dev/null || true
}
trap cleanup EXIT
[ -d "$out" ] || { mkdir -p -- "$out"; made=1; }
excl=(); for p in "${PRIVATE[@]}"; do excl+=(":(exclude)$p"); done
(cd "$ROOT" && git archive --format=tar.gz --prefix="$a_main/" -o "$out/$a_main.tar.gz" "$c_main" -- . "${excl[@]}")
bad_any='^[^/]+/(vendor|swd)/|(^|/)(flash_2M\.bin|FW-NEW\.bin|[^/]+\.(elf|hex|dfu|pem|key|p12|pfx))$|(^|/)dump-[^/]*/'
bad_main="^[^/]+/($(printf '%s|' "${PRIVATE[@]}" | sed 's/\./\\./g; s/|$//'))(/|$)"
list=$(tar -tzf "$out/$a_main.tar.gz")
re="$bad_any|$bad_main"
n=$(grep -Ec -- "$re" <<<"$list" || true)
if [ "$n" -ne 0 ]; then
  grep -Em5 -- "$re" <<<"$list" >&2 || true
  die "FAIL: $a_main.tar.gz holds $n path(s) that must not be given out; archive removed" 1
fi
grep -q -- "^$a_main/uhsdr/mchf-eclipse/" <<<"$list" || die "FAIL: $a_main.tar.gz holds no uhsdr/; archive removed" 1
(cd "$out" && sha256sum -- "$a_main.tar.gz" > SHA256SUMS)
ok=1
echo "$ref_main = $h_main"
stat -c '%s %n' -- "$out/$a_main.tar.gz"
cat -- "$out/SHA256SUMS"
