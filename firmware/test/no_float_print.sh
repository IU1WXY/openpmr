#!/bin/sh
# The firmware is linked with newlib's small printf, which has no %f, %e or %g: it leaves the number out ("W, most W" on ABOUT's
# "Last V/UHF transmission" page in test.17).  The computer's own printf has them, so a host test can't see it.  This looks in the sources
cd "$(dirname "$0")/../.." || exit 2
grep -q -- '--specs=nano.specs' uhsdr/mchf-eclipse/Makefile || { echo "no float print: the firmware isn't linked with nano.specs any more: look again"; exit 1; }
if grep -rn 'u _printf_float' uhsdr/mchf-eclipse/Makefile; then echo "no float print: float printing is linked now: look again"; exit 1; fi
n=$(find firmware uhsdr/mchf-eclipse -name '*.[ch]' -not -path '*/test/*' -not -name 'test_*' -not -path '*/third_party/*' -not -path '*/build/*' | wc -l)
[ "$n" -gt 200 ] || { echo "no float print: only $n files found"; exit 1; }
hits=$(find firmware uhsdr/mchf-eclipse -name '*.[ch]' -not -path '*/test/*' -not -name 'test_*' -not -path '*/third_party/*' -not -path '*/build/*' \
    -exec grep -nE '"[^"]*%[-+ #0-9.*]*[lL]?[fFeEgGaA]([^a-zA-Z][^"]*)?"' {} +)
[ -z "$hits" ] || { echo "$hits" | cut -c1-200; echo "no float print: these print nothing on the radio: use whole numbers"; exit 1; }
echo "no float print: $n files, none"
