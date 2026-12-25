#!/usr/bin/env bash
# Every tool that makes, checks or sends an update refuses the bench-only V/UHF image (built from the branch vu-bench only)
# by its own words, and takes the same file without the bench image's text past that check. The release scripts also refuse
# an image that doesn't hold the release's name. Writes only in a temporary folder of its own.
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd -P)
PY=${PY:-${OPENPMR_VENV:-$HOME/Work/.venv}/bin/python}
T=$(mktemp -d "${CLAUDE_JOB_DIR:-${TMPDIR:-/var/tmp}}/vubench-refused.XXXXXX") || exit 2
trap 'rm -rf -- "${T:?}"' EXIT
MARK='PMR171 VUHF BENCH TEST IMAGE' SAY='V/UHF bench image'
pass=0 fail=0
ck() { if [ "$1" = 0 ]; then pass=$((pass+1)); else fail=$((fail+1)); echo "FAIL: $2"; fi; }

rel=$(sed -n 's/^#define PMR171_RELEASE_NAME "\(.*\)"$/\1/p' "$ROOT/uhsdr/mchf-eclipse/drivers/pmr171/pmr171_release.h")
# a made-up image that holds the release name, as a release's does, and the bench image's text
"$PY" -I -c 'import struct,sys; sys.stdout.buffer.write(struct.pack("<II",0x24080000,0x080202E9)+bytes(range(256))*16+sys.argv[1].encode()+b"\0"+sys.argv[2].encode()+b"\0")' "$rel" "$MARK" > "$T/bench.bin"
LC_ALL=C grep -qaF "$MARK" "$T/bench.bin"; ck $? "the made-up image does not hold the text"
# the control: the same bytes with the text broken
"$PY" -I -c 'import sys; m=sys.argv[3].encode(); b=open(sys.argv[1],"rb").read(); open(sys.argv[2],"wb").write(b.replace(m, b"x"*len(m)))' "$T/bench.bin" "$T/plain.bin" "$MARK"

# refuses WHAT COMMAND: the command, run with $1 = bench, says it is the bench image and fails; with $1 = plain it never says so
refuses() {
  local what=$1 fn=$2 o rc
  o=$($fn bench 2>&1 < /dev/null); rc=$?
  [ $rc -ne 0 ] && grep -qF "$SAY" <<<"$o"; ck $? "$what takes it: rc $rc, $(tail -1 <<<"$o" | cut -c1-120)"
  o=$($fn plain 2>&1 < /dev/null)
  ! grep -qF "$SAY" <<<"$o"; ck $? "$what names a file without the text"
}
mu() { rm -f "$T/mu.bin"; "$PY" -I "$ROOT/tools/make-update.py" --past-9 "$T/$1.bin" "$T/mu.bin"; }
rf() { rm -rf "${T:?}/r"; mkdir "$T/r"; cp "$T/$1.bin" "$T/r/FW-NEW.bin"; "$ROOT/tools/release-files.sh" --past-9 "$T/r"; }
pf() { rm -rf "${T:?}/r"; mkdir -p "$T/r/out"; cp "$T/$1.bin" "$T/r/out/FW-NEW.bin"; echo '{}' > "$T/r/out/manifest.json"; GH=false "$ROOT/tools/publish-firmware.sh" "$T/r" testing --dry-run; }
tz() { rm -rf "${T:?}/r"; mkdir -p "$T/r/out"; cp "$T/$1.bin" "$T/r/out/FW-NEW.bin"; : > "$T/r/out/SHA256SUMS"; "$ROOT/tools/tester-zip.sh" "$T/r"; }
cli() { "$PY" -I -c 'import sys; sys.path.insert(0, sys.argv[1]); from pmr171 import fwupdate as f
ok, _, errs, _ = f.check_image(open(sys.argv[2], "rb").read()); print("\n".join(errs)); sys.exit(0 if ok else 1)' "$ROOT/pmr171" "$T/$1.bin"; }
js() { node -e 'const D=require(process.argv[1]); const r=(D.checkImage||D.default.checkImage)(new Uint8Array(require("fs").readFileSync(process.argv[2]))); console.log(r.errs.join("\n")); process.exit(r.ok?0:1)' "$ROOT/web/fwimage.js" "$T/$1.bin"; }
refuses make-update.py mu; [ ! -e "$T/mu.bin" ] || mu bench >/dev/null 2>&1; [ ! -e "$T/mu.bin" ]; ck $? "make-update.py writes a file"
refuses release-files.sh rf
refuses publish-firmware.sh pf
refuses tester-zip.sh tz
refuses "the computer program's update" cli
if command -v node >/dev/null; then refuses "the browser app's update" js; else echo "the browser app's update: skipped, no node"; fi

# an image with neither the bench text nor the release's name: the release scripts refuse it by the name
"$PY" -I -c 'import sys; n=sys.argv[3].encode(); b=open(sys.argv[1],"rb").read(); open(sys.argv[2],"wb").write(b.replace(n, b"V/UHF bench 0123456789"[:len(n)]))' "$T/plain.bin" "$T/noname.bin" "$rel"
NO="doesn't hold the release name $rel"
pfm() { rm -rf "${T:?}/r"; mkdir -p "$T/r/out"; cp "$T/$1.bin" "$T/r/out/FW-NEW.bin"
  printf '{"version":"%s","size":%s,"sha256":"%s","model":"PMR-171","variant":"2"}' "$rel" "$(stat -c %s "$T/$1.bin")" "$(sha256sum "$T/$1.bin" | cut -c1-64)" > "$T/r/out/manifest.json"
  GH=false "$ROOT/tools/publish-firmware.sh" "$T/r" testing --dry-run; }
for f in rf pfm tz; do
  o=$($f noname 2>&1 < /dev/null); rc=$?; [ $rc -ne 0 ] && grep -qF "$NO" <<<"$o"; ck $? "$f takes an image without the release name: rc $rc, $(tail -1 <<<"$o" | cut -c1-120)"
  o=$($f plain 2>&1 < /dev/null); ! grep -qF "$NO" <<<"$o"; ck $? "$f refuses an image that has it"
done
echo "vubench refusals: $pass passed, $fail failed"
[ "$fail" = 0 ]
