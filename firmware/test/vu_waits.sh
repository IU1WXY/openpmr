#!/bin/sh
# vu-open: what stops the build with a step of PMR171_VU_OPEN open. $1: the compiler and its flags; $2: test_vu_open's sources.
# Each number below is set back to what it holds unread, the rest made up (vu_made.inc): that step must stop and name it, the others build. So must a
# number out of reason, and a stray signal unread or over the stock's. The names and steps are here a second time, so that one dropped from vu_open.h's
# lists, or put at another step, fails. Then each step on the file's own numbers: what it still waits on, or its key-ups once it builds.
set -eu
cc=$1 src=$2
dir=$(mktemp -d) && trap 'rm -rf "${dir:?}"' EXIT
no() { echo "vu waits: $*"; exit 1; }
build() { o=$1; shift; $cc -include test/vu_made.inc -DPMR171_VU_OPEN="$o" -DPMR171_VU_TRY_AT_START=1 "$@" -c txcarrier/txcarrier.c -o "$dir/o" 2>"$dir/err"; }
# stops OPEN WORDS -D...: that build must fail, and say the words
stops() { o=$1 w=$2; shift 2; if build "$o" "$@"; then no "step $o with $*: builds"; fi; grep -qF -- "$w" "$dir/err" || { head -5 "$dir/err"; no "step $o with $*: stopped by something else than \"$w\""; }; }
builds() { build "$@" || { head -5 "$dir/err"; no "step $*: doesn't build"; }; }

numbers='8:VU2M_CHIP_REV_LINE:0.0f 8:VU2M_CHIP_LEAST_W:0.0f 8:VU2M_CHIP_W:0.0f 8:VU2M_LOW_READ:0u 1:VU70_CHIP_REV_LINE:0.0f 1:VU70_CHIP_LEAST_W:3.0f 1:VU70_HZ_CHIP:432000000u 1:VU70_HOLD:0u 1:VU70_EDGE_W:0.0f 1:VU70_EDGE_HZ:0u 2:VU2M_REV_LINE:0.0f 2:VU2M_LEAST_W:2.0f 2:VU2M_TONES_READ:0u
4:VU70_REV_LINE:0.0f 4:VU70_LEAST_W:3.0f 4:VU70_LOW_READ:0u 4:VU70_MID_READ:0u 4:VU70_SUPPLY_READ:0u 4:VU70_SETTLE:250u 4:VU70_TONES_READ:0u'
strays='8:VU2M_FM_146_DBM:VU2M_FM_STOCK_DBM 1:VU70_FM_430_DBM:VU70_FM_STOCK_DBM 1:VU70_FM_EDGE_DBM:VU70_FM_STOCK_DBM 1:VU70_FM_LOW_DBM:VU70_FM_STOCK_DBM 1:VU70_FM_446_DBM:VU70_FM_STOCK_DBM 1:VU70_FM_449_DBM:VU70_FM_STOCK_DBM 2:VU2M_SB_WEAK_DBM:VU2M_SB_STOCK_DBM 2:VU2M_SB_1W_DBM:VU2M_SB_STOCK_DBM
2:VU2M_SB_3W_DBM:VU2M_SB_STOCK_DBM 2:VU2M_SB_5W_DBM:VU2M_SB_STOCK_DBM 2:VU2M_SB_LO_1W_DBM:VU2M_SB_STOCK_DBM 2:VU2M_SB_LO_3W_DBM:VU2M_SB_STOCK_DBM 2:VU2M_SB_TONES_DBM:VU2M_SB_STOCK_DBM
2:VU2M_SB_HI_1W_DBM:VU2M_SB_STOCK_DBM 2:VU2M_SB_HI_3W_DBM:VU2M_SB_STOCK_DBM 4:VU70_SB_430_DBM:VU70_SB_STOCK_DBM 4:VU70_SB_446_DBM:VU70_SB_STOCK_DBM
4:VU70_SB_449_DBM:VU70_SB_STOCK_DBM 4:VU70_SB_430_4W_DBM:VU70_SB_STOCK_DBM 4:VU70_SB_446_4W_DBM:VU70_SB_STOCK_DBM'

for o in 0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15; do builds $o; done
n=0
for e in $numbers; do
    bit=${e%%:*} was=${e##*:} name=${e#*:} name=${name%:*} n=$((n + 1))
    # as the step's row has it: X(bit, name, was, "row", 1 once confirmed as it stands)
    row=$(sed -n "s/^ *X(\(VU_[A-Z0-9_]*\), $name, \([^,]*\), \".*\", \([01]\|VU_TRUST\)).*/\1 \2 \3/p" meters/vu_open.h)
    case "$bit $row" in "1 VU_70_FM $was "[01] | "2 VU_2M_SB $was "[01] | "4 VU_70_SB $was "[01] | "8 VU_2M_FM $was "[01] | "1 VU_70_FM $was VU_TRUST" | "2 VU_2M_SB $was VU_TRUST" | "4 VU_70_SB $was VU_TRUST" | "8 VU_2M_FM $was VU_TRUST") ;; *) no "$name isn't in vu_open.h's list at step $bit with $was: \"$row\"";; esac
    grep -q "\`$name\`" ../docs/reports/vu-open.md || no "$name isn't in docs/reports/vu-open.md"
    # the edge confirmed as it stands: with its watts read there
    if [ "$name ${row##* }" = "VU70_HZ_CHIP 1" ]; then builds "$bit" "-D$name=$was" "-DVU70_EDGE_HZ=$was"; continue; fi
    # vu-try: on trust: only as forward's own line, and only while the list says so by this name
    if [ "${row##* }" = VU_TRUST ]; then
        trust="${trust:-}$name "
        case $bit in 1 | 4) fwd=VU70_FWD_LINE;; *) fwd=VU2M_FWD_LINE;; esac
        case $name in *_REV_LINE) ;; *)     # vu-19: nobody has read it, and the step opens without it, only while the list says so
            builds "$bit" "-D$name=$was"
            rm -rf "${dir:?}/t" && mkdir "$dir/t" && cp meters/*.h "$dir/t/" && sed "s/\(X([A-Z0-9_]*, $name, .*\)VU_TRUST)/\10)/" meters/vu_open.h > "$dir/t/vu_open.h"
            if ${cc%% *} -I"$dir/t" ${cc#* } -include test/vu_made.inc -DPMR171_VU_OPEN="$bit" "-D$name=$was" -c txcarrier/txcarrier.c -o "$dir/o" 2>"$dir/err"; then no "$name: not read, and no word that it is on trust: builds"; fi
            grep -q "$name still waits on the bench" "$dir/err" || { head -5 "$dir/err"; no "$name on trust: stopped by something else"; }
            continue;;
        esac
        stops "$bit" "$name is out of reason" "-D$name=$was"
        builds "$bit" "-D$name=$fwd"
        rm -rf "${dir:?}/t" && mkdir "$dir/t" && cp meters/*.h "$dir/t/" && sed "s/\(X([A-Z0-9_]*, $name, .*\)VU_TRUST)/\10)/" meters/vu_open.h > "$dir/t/vu_open.h"
        if ${cc%% *} -I"$dir/t" ${cc#* } -include test/vu_made.inc -DPMR171_VU_OPEN="$bit" "-D$name=$fwd" -c txcarrier/txcarrier.c -o "$dir/o" 2>"$dir/err"; then no "$name: forward's number, and no word that it is on trust: builds"; fi
        grep -q "$name is $fwd typed in, not read" "$dir/err" || { head -5 "$dir/err"; no "$name on trust: stopped by something else"; }
        continue
    fi
    if [ "${row##* }" = 1 ]; then builds "$bit" "-D$name=$was"; continue; fi
    stops "$bit" "$name still waits on the bench" "-D$name=$was"
    stops 15 "$name still waits on the bench" "-D$name=$was"
    builds $((15 - bit)) "-D$name=$was"
done
[ "$(grep -c '^ *X(VU_[A-Z0-9_]*, [A-Z0-9_]*, [^,]*, ".*", \([01]\|VU_TRUST\))' meters/vu_open.h)" = "$n" ] || no "vu_open.h lists another number: put it here too"
# every number of vu_bench.h that a build can set is on one of the two lists
for name in $(sed -n 's/^#ifndef \(VU[A-Z0-9_]*\)$/\1/p' meters/vu_bench.h); do
    case "$name" in VU_BENCH_H | VU2M_GAIN | VU70_ON_W | *_DBM) continue;; esac
    case "$numbers" in *":$name:"*) ;; *) no "$name of vu_bench.h is on no list";; esac
done

[ "$trust" = "VU2M_CHIP_REV_LINE VU2M_LOW_READ VU70_CHIP_REV_LINE VU2M_REV_LINE VU70_REV_LINE VU70_LOW_READ VU70_MID_READ VU70_SUPPLY_READ VU70_SETTLE " ] || no "on trust: $trust"      # what stands so, by name: a row read takes its own out

wrong=0
out() { wrong=$((wrong + 1)); stops "$@"; }
out 2 "VU2M_REV_LINE is out of reason" -DVU2M_REV_LINE=4700.0f
out 2 "VU2M_REV_LINE is out of reason" -DVU2M_REV_LINE=35.0f
out 2 "VU2M_REV_LINE is out of reason" -DVU2M_REV_LINE=72.0f
out 1 "VU70_CHIP_REV_LINE is out of reason" -DVU70_CHIP_REV_LINE=47.0f     # 2 m's in 70 cm's place
out 1 "VU70_CHIP_REV_LINE is out of reason" -DVU70_CHIP_REV_LINE=20.0f
out 4 "VU70_REV_LINE is out of reason" -DVU70_REV_LINE=47.0f
out 4 "VU70_REV_LINE is out of reason" -DVU70_REV_LINE=20.0f
out 2 "VU2M_REV_LINE is out of reason" -DVU2M_REV_LINE=71.0f     # an SWR of 2.3 would read 2
out 2 "VU2M_LEAST_W is too low to show SWR 2" -DVU2M_LEAST_W=1.1f
out 2 "VU2M_LEAST_W is too low to show SWR 2" -DVU2M_LEAST_W=1.2f     # 6.3 counts, and the meter reads 6 as none
out 1 "VU70_CHIP_LEAST_W is too low to show SWR 2" -DVU70_CHIP_LEAST_W=1.9f
out 4 "VU70_LEAST_W is too low to show SWR 2" -DVU70_LEAST_W=1.6f
out 8 "VU2M_CHIP_REV_LINE is out of reason" -DVU2M_CHIP_REV_LINE=35.0f
out 8 "VU2M_CHIP_REV_LINE is out of reason" -DVU2M_CHIP_REV_LINE=72.0f
out 8 "VU2M_CHIP_LEAST_W is too low to show SWR 2" -DVU2M_CHIP_LEAST_W=1.3f
out 8 "VU2M_CHIP_W is too high" -DVU2M_CHIP_W=8.56f     # one level over
out 8 "VU2M_FM_146_DBM was read under the least watts" -DVU2M_CHIP_W=1.4f
out 2 "VU2M_LEAST_W: no room" -DVU2M_LEAST_W=21.0f
out 1 "VU70_CHIP_LEAST_W: no room" -DVU70_CHIP_LEAST_W=4.0f
out 4 "VU70_LEAST_W: no room" -DVU70_LEAST_W=26.0f
for hz in 429990000u 446000000u 43300000u 4330000000u; do out 1 "VU70_HZ_CHIP is out of reason" -DVU70_HZ_CHIP=$hz; done
out 1 "VU70_EDGE_W was read at another frequency" -DVU70_HZ_CHIP=430100000u     # the edge moved alone
out 1 "VU70_EDGE_W was read at another frequency" -DVU70_EDGE_HZ=433010001u     # over 10 kHz off
out 1 "VU70_EDGE_W was read at another frequency" -DVU70_EDGE_HZ=432999999u     # under the edge
builds 1 -DVU70_EDGE_HZ=433010000u
builds 1 -DVU70_HZ_CHIP=435000000u -DVU70_EDGE_HZ=435000000u
out 1 "VU70_EDGE_W is too high" -DVU70_EDGE_W=8.10f
builds 1 -DVU70_EDGE_W=8.09f
out 1 "VU70_FM_430_DBM was read under the least watts of narrow FM" -DVU70_EDGE_W=2.8f
for ms in 0u 25u 25000u; do out 4 "VU70_SETTLE is out of reason" -DVU70_SETTLE=$ms; done
# the stock's three figures already read, held here a second time: with one typed wrong, ours beside it would pass
for e in 'VU70_FM_STOCK_DBM (-11.0f)' 'VU2M_SB_STOCK_DBM 4.8f' 'VU70_SB_STOCK_DBM 13.4f'; do grep -qF "#define $e " meters/vu_bench.h || no "vu_bench.h doesn't have $e"; done
# the review's wrong ones: the 40 dB left out, dBc, and the stock's point lost
out 2 "VU2M_SB_LO_1W_DBM is over 20 dB under" -DVU2M_SB_LO_1W_DBM='(-34.0f)'
out 2 "VU2M_SB_LO_1W_DBM is over 20 dB under" -DVU2M_SB_LO_1W_DBM='(-36.0f)'
out 2 "VU2M_SB_1W_DBM is over 20 dB under" -DVU2M_SB_STOCK_DBM=48.0f
# the watts of the list: each set to 0.01, and the one row at the most a key-up aims at left out
for e in 's/^\( *X(VU_[A-Z0-9_]*, [A-Z0-9_]*_DBM, \)[0-9.]*f/\10.01f/' 's/5\.03f/3.4f/;s/3\.66f/3.4f/' 's/4\.1[16]f/3.4f/'; do
    mkdir -p "$dir/w" && cp meters/*.h "$dir/w/" && sed "$e" meters/vu_open.h > "$dir/w/vu_open.h"
    if cmp -s meters/vu_open.h "$dir/w/vu_open.h"; then no "the list's watts: $e changes nothing"; fi
    if ${cc%% *} -I"$dir/w" ${cc#* } -DPMR171_VU_OPEN=0 -c txcarrier/txcarrier.c -o "$dir/o" 2>"$dir/err"; then no "the list's watts: $e builds"; fi
    grep -q 'in sideband has no stray signal at the watts it aims at' "$dir/err" || { head -5 "$dir/err"; no "the list's watts: stopped by something else"; }
    wrong=$((wrong + 1))
done
builds 7 -DVU2M_REV_LINE=36.0f -DVU70_REV_LINE=40.4f -DVU70_CHIP_REV_LINE=21.8f

s=0
for e in $strays; do
    bit=${e%%:*} stock=${e##*:} name=${e#*:} name=${name%:*} s=$((s + 1))
    row=$(sed -n "s/^ *X(\(VU_[A-Z0-9_]*\), $name, [A-Z0-9_.]*f*, \([A-Z0-9_]*\), \".*/\1 \2/p" meters/vu_open.h)
    case "$bit $row" in "1 VU_70_FM $stock" | "2 VU_2M_SB $stock" | "4 VU_70_SB $stock" | "8 VU_2M_FM $stock") ;; *) no "$name isn't in vu_open.h's list at step $bit beside $stock: \"$row\"";; esac
    grep -q "\`$name\`" ../docs/reports/vu-open.md || no "$name isn't in docs/reports/vu-open.md"
    # vu-modes: on trust, by name: only while nothing is typed in, and only while the list says so
    over=0.0f
    case $name in
        VU2M_SB_WEAK_DBM | VU70_FM_430_DBM)
            builds "$bit" "-D$name=VU_NOT_READ"
            stops "$bit" "$name is read now, and VU_STRAYS still has it on trust" "-D$name=3.0f"
            stops "$bit" "$name is over $stock" "-D$name=($stock+0.1f)"
            rm -rf "${dir:?}/t" && mkdir "$dir/t" && cp meters/*.h "$dir/t/" && sed "s/\(X([A-Z0-9_]*, $name, .*\)VU_TRUST)/\10)/" meters/vu_open.h > "$dir/t/vu_open.h"
            if ${cc%% *} -I"$dir/t" ${cc#* } -include test/vu_made.inc -DPMR171_VU_OPEN="$bit" -c txcarrier/txcarrier.c -o "$dir/o" 2>"$dir/err"; then no "$name: not read, and no word that it is on trust: builds"; fi
            grep -q "$name beside $stock is not read" "$dir/err" || { head -5 "$dir/err"; no "$name on trust: stopped by something else"; }
            unread="${unread:-}$name "
            continue;;
        VU2M_SB_LO_1W_DBM | VU2M_SB_TONES_DBM) over=1.8f more="${more:-}$name ";;     # the owner's yes, these two figures alone
    esac
    builds "$bit" "-D$name=($stock+$over)"
    stops "$bit" "$name beside $stock is not read" "-D$name=VU_NOT_READ"
    stops "$bit" "$name is over $stock" "-D$name=($stock+$over+0.1f)"
    stops "$bit" "$name is over 20 dB under $stock" "-D$name=($stock-20.1f)"
    builds "$bit" "-D$name=($stock-19.9f)"
    stops "$bit" "$name beside $stock is not read" "-D$stock=VU_NOT_READ"
    builds $((15 - bit)) "-D$name=VU_NOT_READ"
done
[ "$(grep -c '^ *X(VU_[A-Z0-9_]*, [A-Z0-9_]*_DBM, ' meters/vu_open.h)" = "$s" ] || no "vu_open.h lists another stray signal: put it here too"
# vu-17: the owner's yes is for those two figures, at their watts, and for 1.8 dB: the same word on another row, other watts, or more dB, stops the build
yes() { w=$1 e=$2
    rm -rf "${dir:?}/t" && mkdir "$dir/t" && cp meters/*.h "$dir/t/" && sed "$e" meters/vu_open.h > "$dir/t/vu_open.h"
    if cmp -s meters/vu_open.h "$dir/t/vu_open.h"; then no "the owner's yes: $e changes nothing"; fi
    if ${cc%% *} -I"$dir/t" ${cc#* } -c txcarrier/txcarrier.c -o "$dir/o" 2>"$dir/err"; then no "the owner's yes: $e builds"; fi
    grep -qF -- "$w" "$dir/err" || { head -5 "$dir/err"; no "the owner's yes, $e: stopped by something else"; }
    wrong=$((wrong + 1)); }
for name in $(sed -n 's/^ *X(VU_[A-Z0-9_]*, \([A-Z0-9_]*_DBM\), .*, 0\.0f, .*/\1/p' meters/vu_open.h); do
    yes "$name over " "s/\(X([A-Z0-9_]*, $name, .*, \)0\.0f, /\1VU2M_SB_OVER_DB, /"
done
yes "VU2M_SB_LO_1W_DBM over " 's/VU2M_SB_LO_1W_DBM, 1\.33f/VU2M_SB_LO_1W_DBM, 1.40f/'
yes "VU2M_SB_TONES_DBM over " 's/VU2M_SB_TONES_DBM, 2\.20f/VU2M_SB_TONES_DBM, 0.47f/'
yes "VU2M_SB_OVER_DB is over the 1.8 dB" 's/^#define VU2M_SB_OVER_DB 1\.8f/#define VU2M_SB_OVER_DB 1.9f/'
[ "$(grep -c '^#define VU_OVER_YES_' meters/vu_open.h)" = 2 ] || no "the owner's yes covers two figures"
[ "$(grep -c "_DBM, .*, VU_TRUST) " meters/vu_open.h) $(grep -c "_DBM, .*, VU2M_SB_OVER_DB, 0) " meters/vu_open.h)" = "2 2" ] || no "vu_open.h trusts or allows another stray signal"
echo "vu waits: $n numbers and $s stray signals each stop their step alone, and so do $wrong wrong numbers"

# bit 1 as the file stands: refused, for row 13's two alone (and the stray signal at 449.990, read at 2.92 W, as long as the least stands at 3).  With them
# made up, and nothing else, it builds, and keys on what the bench has read; a least over 2.92 W stops at that stray signal again
own1() { $cc -DPMR171_VU_OPEN=1 "$@" -c txcarrier/txcarrier.c -o "$dir/o" 2>"$dir/err"; }
waits1() { sed -n 's/.*static assertion failed: "\([A-Z0-9_]*\).*/\1/p' "$dir/err" | sort -u | tr '\n' ' '; }
if grep -q '^#define VU70_CHIP_REV_LINE 0\.0f$' meters/vu_bench.h; then
    if own1; then no "bit 1 builds without row 13"; fi
    [ "$(waits1)" = "VU70_CHIP_LEAST_W VU70_CHIP_REV_LINE VU70_FM_449_DBM " ] || no "bit 1 on the file's own numbers waits for $(waits1)"
    if own1 -DVU70_CHIP_REV_LINE=30.0f; then no "bit 1 builds without the least watts"; fi
    [ "$(waits1)" = "VU70_CHIP_LEAST_W VU70_FM_449_DBM " ] || no "bit 1 with row 13's counts alone waits for $(waits1)"
fi
for e in 40.4f:2.1f 30.0f:2.31f 23.8f:2.92f; do
    # shellcheck disable=SC2046,SC2086
    $cc -DPMR171_VU_OPEN=1 -DVU70_CHIP_REV_LINE=${e%:*} -DVU70_CHIP_LEAST_W=${e#*:} $(printf '%s\n' $src | sort -u) -o "$dir/own" -lm || no "bit 1 with a made-up row 13, $e: doesn't build"
    timeout 300 "$dir/own" || no "bit 1 with a made-up row 13, $e"
done
if own1 -DVU70_CHIP_REV_LINE=23.0f -DVU70_CHIP_LEAST_W=3.01f; then no "bit 1 with a least over 449.990's watts builds"; fi
[ "$(waits1)" = "VU70_FM_449_DBM " ] || no "bit 1 with a least over 449.990's watts: stopped by $(waits1)"

for o in 1 2 4; do
    if $cc -DPMR171_VU_OPEN=$o -c txcarrier/txcarrier.c -o "$dir/o" 2>"$dir/err"; then
        # shellcheck disable=SC2046,SC2086
        $cc -DPMR171_VU_OPEN=$o $(printf '%s\n' $src | sort -u) -o "$dir/own" -lm
        timeout 300 "$dir/own" || no "step $o on the file's own numbers"
    else
        grep -q 'static assertion failed' "$dir/err" || { head -5 "$dir/err"; no "step $o on the file's own numbers: stopped by something else"; }
        echo "vu waits: step $o on the file's own numbers waits for$(sed -n 's/.*static assertion failed: "\([A-Z0-9_]*\).*/ \1/p' "$dir/err" | sort -u | tr -d '\n')"
    fi
done
