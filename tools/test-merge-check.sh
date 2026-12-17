#!/bin/bash
# Tests tools/merge-check.sh's verdict with stub tools, from a copy under another name (tools/mc-under-test.sh) in a
# temp git repository: never the real script, no build, no build lock, a few seconds a case. Also tests
# tools/build-uhsdr.sh's busy() with stub CPU and memory readings. Usage: tools/test-merge-check.sh [REV]: the scripts
# from commit REV, or from the working tree. One line per case, then "N of M ok"; exit 1 when any case fails.
root=$(cd "$(dirname "$0")/.." && pwd -P); rev=${1:-}
src() { if [ -n "$rev" ]; then git -C "$root" show "$rev:$1"; else cat "$root/$1"; fi; }
T=$(mktemp -d "${TMPDIR:-/tmp}/test-mc.XXXXXX") || exit 2; trap 'rm -rf "${T:?}"' EXIT
R=$T/repo; mkdir -p "$R/tools" "$R/pmr171" "$R/app" "$R/firmware" "$T/venv/bin" "$T/bin" "$T/checks"
src tools/merge-check.sh >"$R/tools/mc-under-test.sh" && src tools/check-record.sh >"$R/tools/check-record.sh" || exit 2
REALCAT=$(command -v cat) REALAWK=$(command -v awk) REALGIT=$(command -v git); export REALCAT REALAWK REALGIT
# one stub for every tool: STUB_FAIL, STUB_KILL (kills the lane that runs it) and STUB_TRUNC (empties the fw lane's
# file, so that lane still exits 0) match against "tool args @folder"; the negative pin check exits 1, as it should
stub='#!/bin/bash
a="$(basename "$0") $* @$(basename "$PWD")"
case "$a" in *" build/uhsdr/fw-i40h7.elf"*) exit 1 ;; esac
[ -n "$STUB_KILL" ] && [[ $a == *"$STUB_KILL"* ]] && kill -9 $PPID
[ -n "$STUB_TRUNC" ] && [[ $a == *"$STUB_TRUNC"* ]] && : >build/mc-lanes/5-fw.txt
[ -n "$STUB_FAIL" ] && [[ $a == *"$STUB_FAIL"* ]] && { echo "1 failed"; exit 1; }
echo "warnings=0 errors=0"
case "$a" in check-pmr171-layout.sh*) echo "layout: bank 1 x x x 1000 x x x x 2000" ;; esac
exit 0'
for f in "$T/venv/bin/python" "$T"/bin/{python3,make,node,cargo,arm-none-eabi-nm} "$R"/tools/{build-uhsdr.sh,check-pmr171-layout.sh}; do echo "$stub" >"$f"; done
# a join that loses the lines matching STUB_JOIN_DROP from lane STUB_JOIN and fails, as a full disk would
printf '%s\n' '#!/bin/bash' 'if [ -n "$STUB_JOIN" ] && [ $# -eq 1 ] && [ "$1" = "build/mc-lanes/$STUB_JOIN.txt" ]; then "$REALCAT" "$1" | grep -vF "$STUB_JOIN_DROP"; exit 1; fi' 'exec "$REALCAT" "$@"' >"$T/bin/cat"
# the verdict's awk (the one whose program names "want non-zero") fails with STUB_AWK set
printf '%s\n' '#!/bin/bash' '[ -n "$STUB_AWK" ] && [[ "$*" == *"want non-zero"* ]] && exit 2' 'exec "$REALAWK" "$@"' >"$T/bin/awk"
# git status on uhsdr/ fails with STUB_GIT set
printf '%s\n' '#!/bin/bash' '[ -n "$STUB_GIT" ] && [ "$*" = "status --short -- uhsdr" ] && exit 128' 'exec "$REALGIT" "$@"' >"$T/bin/git"
printf '%s\n' '#!/bin/bash' 'case "$1" in [0-9]*[GM]) shift ;; esac' 'exec "$@"' >"$R/tools/capped.sh"
printf '%s 0\n' both firmware-pmr171 firmware-pmr171-boot firmware-pmr171-negtest firmware-pmr171-rx >"$R/tools/warnings-baseline"
chmod +x "$T"/venv/bin/* "$T"/bin/* "$R"/tools/*; echo build/ >"$R/.gitignore"
git -C "$R" init -q && git -C "$R" add -A && git -C "$R" -c user.name=t -c user.email=t@example.invalid commit -qm t || exit 2
n=0; ok=0
ck() { n=$((n + 1)); if [ "$1" = ok ]; then ok=$((ok + 1)); echo "ok   $2"; else echo "FAIL $2${3:+: $3}"; fi; }
# case NAME RESULT-PATTERN LOG-PATTERN [VAR=VALUE...]: the record's result must match RESULT-PATTERN (a glob) and
# build/merge-check.txt must have a line matching LOG-PATTERN (grep -E; "" for none)
case_() {
  local name=$1 want=$2 log=$3 got; shift 3
  rm -rf "${R:?}/build" "$T/lock"; rm -f "$T"/checks/*
  mkdir -p "$R/build/uhsdr" && : >"$R/build/uhsdr/fw-i40h7-pmr171-boot.elf"  # the pin check finds the boot ELF by name
  (cd "$R" && env "$@" PATH="$T/bin:$PATH" OPENPMR_VENV="$T/venv" OPENPMR_CHECKS="$T/checks" MERGE_CHECK_LOCK="$T/lock" \
    timeout 120 bash tools/mc-under-test.sh </dev/null >/dev/null 2>&1)
  got=$(sed -n 's/^result //p' "$T"/checks/*.merge-check 2>/dev/null)
  if [[ $got != $want ]]; then ck no "$name" "result \"$got\", want \"$want\""
  elif [ -n "$log" ] && ! grep -qaE -- "$log" "$R/build/merge-check.txt"; then ck no "$name" "no line matching $log"
  else ck ok "$name"; fi
}
case_ "all pass" "pass" ""
# only the verdict starts with "result": the queue runner reads ^result (pass|FAIL)
c=$(grep -c '^result' "$R/build/merge-check.txt"); m=$(grep -c '^missing result lines rc=0 (want 0)$' "$R/build/merge-check.txt")
[ "$c $m" = "1 1" ] && ck ok "only the verdict line starts with result" || ck no "only the verdict line starts with result" "$c lines start with result, $m missing-lines lines"
case_ "a failing phase" "FAIL: *swd tests*" "^swd tests rc=1" STUB_FAIL=tools/swd
case_ "a killed lane" "FAIL: *lanes*" "^lanes rc=[1-9]" STUB_KILL=tools/swd
case_ "a lane that exits 0 with a phase missing" "FAIL: *missing*" "fw 0, cargo" STUB_TRUNC=hamlib
case_ "a failed join that loses a failing line" "FAIL: *" "" STUB_FAIL=tools/swd STUB_JOIN=4-host STUB_JOIN_DROP="swd tests"
case_ "a failed verdict awk" "FAIL: *" "" STUB_AWK=1
case_ "a failed layout check under flash free" "FAIL: *flash free*" "" STUB_FAIL=check-pmr171-layout
case_ "a failed git status under uhsdr dirty" "FAIL: *uhsdr dirty*" "" STUB_GIT=1
# busy(): at 99 % CPU a build waits, unless PMR171_BUILD_CPU_WAIT=0 (the merge check's builds); low memory still waits
b=$(src tools/build-uhsdr.sh | sed -n '/^busy() {/,/^}/p')
bz() { ( eval "$b"; cpu_ticks() { local t; t=$(( $(cat "$T/ticks") + 100 )); echo $t >"$T/ticks"; echo "$t 0"; }
  sleep() { :; }; pgrep() { return 1; }; awk() { echo "$mem"; }; echo 0 >"$T/ticks"; busy && echo busy || echo free ); }
r=$(mem=16 bz) r0=$(mem=16 PMR171_BUILD_CPU_WAIT=0 bz) rm=$(mem=2 PMR171_BUILD_CPU_WAIT=0 bz)
[ "$r $r0 $rm" = "busy free busy" ] && ck ok "busy(): CPU wait only for builds outside the merge check" || ck no "busy(): CPU wait only for builds outside the merge check" "default $r, merge check $r0, low memory $rm (want busy free busy)"
echo "$ok of $n ok"; [ "$ok" = "$n" ]
