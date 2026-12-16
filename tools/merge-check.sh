#!/bin/bash
# The full checks on a pull request's head, after master is merged into it; summary only (docs/working.md).
# Start it in the top folder of any worktree of this repository, with that worktree's own copy:
#   setsid -w nohup tools/merge-check.sh >/dev/null 2>&1 & echo $!  then wait on that pid (tail --pid).
# It checks that worktree's own files into its own build/, writes build/merge-check.txt, and records the commit
# and tree it checked (tools/check-record.sh), which tools/pr-merge.sh and the pre-push guard read. One runs at a
# time per clone: a second run while one is going stops at once. Job agents never run it.
root=$(cd "$(dirname "$0")/.." && pwd -P)
[ "$(pwd -P)" = "$root" ] && [ "$(git rev-parse --show-toplevel 2>/dev/null)" = "$root" ] || { echo "merge check: start it in $root's top folder with its own tools/merge-check.sh, not from $(pwd -P)" >&2; exit 2; }
. tools/check-record.sh
py=${OPENPMR_VENV:-$HOME/Work/.venv}/bin/python
lock=${MERGE_CHECK_LOCK:-$(git rev-parse --path-format=absolute --git-common-dir)/merge-check.lock}
mkdir -p build
exec 9>"$lock"
flock -n 9 || { echo "merge check already running: $(date -u +%H:%MZ)" >&2; exit 1; }
# Its builds wait up to 3 h for the build lock (tools/build-uhsdr.sh gives up after 25 min by default).
export PMR171_BUILD_WAIT=${PMR171_BUILD_WAIT:-10800}
exec >build/merge-check.txt 2>&1
c0=$(git rev-parse HEAD); t0=$(git rev-parse 'HEAD^{tree}')
echo "start $(date -u +%H:%MZ) $(git log --oneline -1 | cut -c1-50)"
echo "checked commit $c0 tree $t0"
echo "files changed or untracked at start rc=$(git status --porcelain | wc -l) (want 0: the record is for the commit's tree)"
git submodule update --init -q --depth 1 >/dev/null 2>&1; echo "submodules rc=$?"
for t in both firmware-pmr171 firmware-pmr171-boot firmware-pmr171-negtest firmware-pmr171-rx; do
  out=$(tools/build-uhsdr.sh $t 2>&1); rc=$?; w=$(echo "$out" | grep -o 'warnings=[0-9]*' | tail -1 | cut -d= -f2); wb=$(awk -v t=$t '$1==t{print $2}' tools/warnings-baseline); [ -n "$w" ] && [ -n "$wb" ] && [ "$w" -gt "$wb" ] && rc=9; echo "build $t rc=$rc $(echo "$out" | grep -o 'warnings=[0-9]* errors=[0-9]*' | tail -1) (want $(awk -v t=$t '$1==t{print $2}' tools/warnings-baseline)): $(echo "$out" | tail -2 | tr '\n' ' ' | cut -c1-160)"
done
elf=$(ls build/uhsdr/*pmr171-boot*.elf 2>/dev/null | head -1)
$py -I tools/check-pmr171-pins.py "$elf" >/dev/null 2>&1; echo "pin check on $elf rc=$? (want 0)"
$py -I tools/check-pmr171-pins.py --full --rx build/uhsdr/fw-i40h7-pmr171-rx.elf >/dev/null 2>&1; echo "pin check on fw-i40h7-pmr171-rx.elf rc=$? (want 0)"
$py -I tools/check-pmr171-pins.py build/uhsdr/fw-i40h7.elf >/dev/null 2>&1; echo "pin check on fw-i40h7.elf rc=$? (want non-zero)"
echo "flash free (B): $(for e in fw-i40h7-pmr171 fw-i40h7-pmr171-rx; do tools/check-pmr171-layout.sh build/uhsdr/$e.elf 2>/dev/null | awk -v e=$e '/^layout: bank 1/ { b2 = 262144 - $12; printf "%s bank 1 %d, sectors 8-9 %d, total %d; ", e, $7, b2, $7 + b2 }'; done)"
b=$(ls -t build/flash/merge*.elf 2>/dev/null | head -1); out=$(timeout 300 $py -I tools/app-sizes.py --top 10 ${b:+--base "$b"} build/uhsdr/fw-i40h7-pmr171.elf 2>&1) && { echo "app sizes, top 10 (B), fw-i40h7-pmr171.elf against ${b:-no merge ELF}:"; echo "$out" | sed 's/^/  /'; } || echo "app sizes: failed: $(echo "$out" | tail -1 | cut -c1-160)"
out=$($py -I tools/txtick/check.py 2>&1); echo "txtick check rc=$?: $(echo "$out" | tail -1 | cut -c1-200)"
for c in tools/panelsim/check.py tools/rfswitch/check.py tools/boardio/check.py tools/boardchips/check.py tools/pinmap/check.py; do l=build/mc-$(basename $(dirname $c)).log; tools/capped.sh $py -I $c >$l 2>&1; r=$?; echo "$c rc=$r"; [ $r -eq 0 ] || grep -i -m3 -E "fail|error|cover" $l | cut -c1-200 | sed "s/^/  /"; done
tools/capped.sh python3 -I -m pytest -q -o tmp_path_retention_policy=failed tools/swd >/dev/null 2>&1; echo "swd tests rc=$?"
tools/capped.sh $py -I -m pytest -q -p no:cacheprovider tools/txtick >/dev/null 2>&1; echo "txtick tests rc=$?"
tools/capped.sh make -s -C firmware check test >/dev/null 2>&1; echo "firmware check test rc=$?"
tools/capped.sh timeout 600 make -s -C firmware hamlib >/dev/null 2>&1; echo "firmware hamlib rc=$?"
(cd pmr171 && ../tools/capped.sh $py -m pytest -q -o tmp_path_retention_policy=failed >/dev/null 2>&1); echo "pmr171 tests rc=$?"
tools/capped.sh timeout 300 node --test web/test/ >/dev/null 2>&1; echo "web tests rc=$?"
out=$(tools/capped.sh timeout 120 node tools/page-load.js 2>&1); r=$?; echo "web page load rc=$r: $(echo "$out" | tail -1 | cut -c1-200)"
out=$(tools/capped.sh timeout 240 node tools/layout-check.js 2>&1); r=$?; echo "web layout rc=$r: $(echo "$out" | tail -1 | cut -c1-200)"
(cd app && ../tools/capped.sh 8G timeout 2400 cargo test -q >/dev/null 2>&1); echo "app cargo tests rc=$?"
tools/capped.sh timeout 200 node tools/mockup-shot.js build/mockup-shot >/dev/null 2>&1; echo "mockup render rc=$? (every scene drawn, no script error)"
echo "fx_tx symbols in the rx image: $(arm-none-eabi-nm build/uhsdr/fw-i40h7-pmr171-rx.elf 2>/dev/null | grep -c fx_tx_) (want 0)"
echo "uhsdr dirty after: $(git status --short -- uhsdr | wc -l)"
echo "head moved rc=$([ "$(git rev-parse HEAD)" = "$c0" ] && echo 0 || echo 1) (want 0)"
echo "tracked files changed at end rc=$(git status --porcelain --untracked-files=no | wc -l) (want 0)"
# the verdict the pre-push guard reads: every rc as wanted, no fx_tx symbols, uhsdr/ clean
fails=$(awk '/\(want non-zero\)/ { if ($0 ~ / rc=0 /) { split($0, a, " rc="); print a[1] } next }
  / rc=[0-9]+/ { match($0, / rc=[0-9]+/); if (substr($0, RSTART + 4, RLENGTH - 4) != "0") { split($0, a, " rc="); print a[1] } next }
  /^fx_tx symbols/ { if ($7 != "0") print "fx_tx symbols"; next }
  /^uhsdr dirty after:/ { if ($NF != "0") print "uhsdr dirty"; next }' build/merge-check.txt | paste -sd ';')
if [ -z "$fails" ]; then r=pass; else r="FAIL: $fails"; fi
echo "result $r"
rec_write merge-check "$c0" "$t0" "$r" && echo "record $(rec_dir)/$t0.merge-check" || echo "record not written"
echo "DONE $(date -u +%H:%MZ)"
