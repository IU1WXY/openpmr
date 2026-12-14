#!/bin/sh
# osc-own: the legacy guard (tools/check-legacy-symbols.sh) refuses an image that links
# UHSDR's Si5351 entry points (H5 in tools/legacy-symbols.txt), as global, local or
# GCC-suffixed symbols, and passes one with our glue's in their place.
# Usage: test/test_osc_guard.sh CHECK LIST WORKDIR
set -u
check=$1; list=$2; dir=$3
mkdir -p "$dir" || exit 1
printf '#!/bin/sh\ncat "%s/syms"\n' "$dir" > "$dir/nm"; chmod +x "$dir/nm"
fails=0
run() { # want(0 pass, 1 fail) what symbol-lines...
    want=$1; what=$2; shift 2
    printf '%s\n' "$@" > "$dir/syms"
    PMR171_CHECK_NM="$dir/nm" sh "$check" "$list" "$list" > "$dir/out" 2>&1; rc=$?
    if { [ "$want" = 0 ] && [ $rc -ne 0 ]; } || { [ "$want" = 1 ] && [ $rc -eq 0 ]; }; then
        fails=$((fails + 1)); echo "FAIL guard: $what (rc $rc)"; head -3 "$dir/out"
    fi
}
run 1 "Si5351a_Init global"            "08001000 T Si5351a_Init" "08002000 T main"
run 1 "Si5351a_SetPPM local"           "08001000 t Si5351a_SetPPM" "08002000 T main"
run 1 "Si5351a_PrepareNextFrequency"   "08001000 t Si5351a_PrepareNextFrequency" "08002000 T main"
run 1 "a .constprop.0 suffix"          "08001000 t Si5351a_PrepareNextFrequency.constprop.0" "08002000 T main"
run 1 "a .isra.0 suffix"               "08001000 t Si5351a_SetPPM.isra.0" "08002000 T main"
run 0 "our glue only"                  "08001000 T Pmr171Osc_Init" "08001100 t Pmr171Osc_SetPPM" \
                                       "08001200 t Pmr171Osc_Prepare" "24000000 R osc_pmr171" "08002000 T main"
echo "osc guard: $([ $fails -eq 0 ] && echo ok || echo FAIL) ($fails failures)"
[ $fails -eq 0 ]
