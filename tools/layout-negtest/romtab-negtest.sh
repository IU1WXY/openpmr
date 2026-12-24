#!/usr/bin/env bash
# Negative tests of check 8 of tools/check-pmr171-layout.sh (tools/check-romtab.py): small ELFs from romtab.c
# (arm-none-eabi-gcc only, no firmware build), each with its FAIL line, the positive case with none.
# Usage: tools/layout-negtest/romtab-negtest.sh
set -u
here=$(cd "$(dirname "$0")" && pwd) chk="$here/../check-pmr171-layout.sh"
tmp=$(mktemp -d) || exit 2
trap 'rm -rf "${tmp:?}"' EXIT
command -v arm-none-eabi-gcc >/dev/null || { echo "romtab negtest: arm-none-eabi-gcc not found"; exit 2; }
cat >"$tmp/t.ld" <<'LD'
MEMORY { rom (rx) : ORIGIN = 0x08020000, LENGTH = 896k
         ram (rwx) : ORIGIN = 0x24000000, LENGTH = 512k
         romtab (rw) : ORIGIN = 0x00004000, LENGTH = 48k }
SECTIONS
{
  .text : { *(.text*) *(.rodata*) } > rom
  .data : { *(.data*) } > ram AT> rom
  .bss : { *(.bss*) *(COMMON) } > ram
  .romtab (NOLOAD) : { _sromtab = .; *(.romtab) . = ALIGN(8); _eromtab = .; } > romtab
}
LD
n=0 fails=0
one() { # one <define or -> <optimization> <the only FAIL text of check 8, or ->
  local d=${1#-} e="$tmp/t.elf" got
  n=$((n + 1))
  arm-none-eabi-gcc -mcpu=cortex-m7 -mthumb "$2" -nostdlib -nostartfiles ${d:+-D$d} "$here/romtab.c" -o "$e" \
    -Wl,-e,Reset_Handler -Wl,-T,"$tmp/t.ld" 2>"$tmp/cc.txt" || { echo "FAIL ${d:-positive} $2: no ELF: $(head -2 "$tmp/cc.txt")"; fails=$((fails + 1)); return; }
  got=$("$chk" "$e" 2>&1 | grep -E "layout FAIL: .*(the tables|Pmr171RomTab_Start|check-romtab)")
  if [ "$3" = - ] && [ -z "$got" ]; then echo "ok ${d:-positive} $2 (no check 8 FAIL)"
  elif [ "$3" != - ] && [ "$(wc -l <<<"$got")" -eq 1 ] && grep -qF -- "$3" <<<"$got"; then echo "ok $d $2 ($3)"
  else echo "FAIL ${d:-positive} $2: wanted \"$3\", got: $got"; fails=$((fails + 1)); fi
}
for o in -O2 -Os; do   # the addresses as movw and movt pairs, and as literals
  one - $o -
  one NEVER $o "the tables in RAM are never built: nothing calls Pmr171RomTab_Start"
  one SOMETIMES $o -
  one EARLY $o "Pmr171RomTab_Start can run before Pmr171Fault_StartCount"
  one READ_BEFORE $o "main can run before the tables are built and reads table"
  one STRUCT_BEFORE $o "main can run before the tables are built and reads fft, which points to table"
  one RESCUE_READ $o "Reader can run before the tables are built and reads table"
  one POINTER $o "main calls through a pointer before the tables are built"
  one NARROW $o "Pmr171RomTab_Start has no 64-bit store"
done
one CONSTRUCTOR -O2 "is called from Reset_Handler, not from main"
[ $fails -eq 0 ] && echo "romtab negtest: $n of $n ok" || echo "romtab negtest: $fails of $n FAILED"
exit $((fails > 0))
