#!/bin/sh
# vu-open: each number on vu_open.h's list, left alone as nobody has read it while the rest are made up: the build with the switch at that
# number's step must stop and name it, the one a step before must not; and docs/reports/vu-open.md names it. $1: the compiler and its flags.
set -eu
cc=$1 list=$(sed -n 's/^ *X(\([123]\), \([A-Z0-9_]*\),.*/\1:\2/p' meters/vu_open.h) n=0
dir=$(mktemp -d) && trap 'rm -rf "${dir:?}"' EXIT
build() { $cc -include test/vu_made.inc "$@" -c txcarrier/txcarrier.c -o "$dir/o" 2>"$dir/err"; }
build -DPMR171_VU_OPEN=3 || { cat "$dir/err"; echo "vu waits: the switch open on made-up numbers doesn't build"; exit 1; }
for e in $list; do
    step=${e%%:*} name=${e#*:} n=$((n + 1))
    build -DPMR171_VU_OPEN="$step" -DLEAVE_"$name" && { echo "vu waits: $name unread, and step $step builds"; exit 1; }
    grep -q "$name still waits on the bench" "$dir/err" || { head -5 "$dir/err"; echo "vu waits: $name: stopped by something else"; exit 1; }
    build -DPMR171_VU_OPEN=$((step - 1)) -DLEAVE_"$name" || { head -5 "$dir/err"; echo "vu waits: $name stops step $((step - 1)) too"; exit 1; }
    grep -q "\`$name\`" ../docs/reports/vu-open.md || { echo "vu waits: $name isn't in docs/reports/vu-open.md"; exit 1; }
done
[ "$n" -ge 1 ] || [ "$(grep -c '^ *X(' meters/vu_open.h)" = 0 ] || { echo "vu waits: the list wasn't read"; exit 1; }
echo "vu waits: $n numbers, each stops its step"
