#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Flash written by older builds' own code, opened by this tree's: every setting, key and channel compared one by one.
# The older builds are built from their commits, so this needs the repository's history (a tag's fetch); not part of `make test`.
#   run.sh build            both older builds and this tree, as host programs in firmware/build/oldstore
#   run.sh TAG STATES [STEP [FROM]]   TAG t12 or b7; STEP cuts the move at every STEP-th write (0 none)
# STATES: blank few all full chanfull setcuts chancuts settwice chantwice marks (flashside.c, run)
# On 23 Dec 2026: all states pass but two kinds. chancuts and chantwice: a copy of test.12's or batch 7's channel store cut in the
# middle of its header, with no start of that build after it, stops at STORE DAMAGED (whole after Reset store). marks, t12: two
# receiving pages, which test.12 wipes and batch 7 and this tree keep.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
fw=$(cd "$here/../.." && pwd)
root=$(cd "$fw/.." && pwd)
out=$fw/build/oldstore
declare -A ref=([t12]=v1.0-beta1-test.12 [b7]=b18ad57ae)
if [ "${1:-}" = build ]; then
    for t in t12 b7; do
        mkdir -p "$out/$t/src"
        git -C "$root" archive "${ref[$t]}" firmware uhsdr/mchf-eclipse/misc uhsdr/mchf-eclipse/drivers/pmr171 | tar -x -C "$out/$t/src"
        make -s -C "$out/$t/src/firmware" -f "$here/oldstore.mk" oldstore HERE="$here" OUT="$out/$t" TAG="$t"
    done
    make -s -C "$fw" -f "$here/oldstore.mk" oldstore HERE="$here" OUT="$out/new" TAG=new NEW=-DOS_NEW EXTRA=settings/settings.c
    exit 0
fi
[ $# -ge 2 ] || { sed -n '3,12p' "$0"; exit 2; }
"$out/$1/oldstore" "$2" | "$out/new/oldstore" "${3:-0}" "${4:-0}"
