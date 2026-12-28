#!/bin/bash
# Everything once, on radios that don't exist. Needs python3, Hamlib's rigctl and rigctld, cc and node; about 20 minutes, or 8 with
# the word quick, which leaves out the copies with mistakes.
# A simulated PMR-171, from OpenPMR's repository (it needs cc and make, no radio and no cable):
#   make -C firmware build/catsim
#   RADIO_SIM="$PWD/firmware/build/catsim 280" RADIO_SIM_MODEL=40001 bash tools/radio-connector/tests/all.sh quick
# 280 is how many seconds it lives. What it is told about sending it writes to its standard error, and it turns a key-up on 162.550 MHz down.
# RADIO_SANDBOX: a command that each run goes through. RADIO_SIM, RADIO_SIM_MODEL: a simulated radio of your own (with_radio.py).
set -u
cd "$(dirname "$0")/.." || exit 1
box() { ${RADIO_SANDBOX:-} timeout 280 "$@"; }
page=(--page-hold '{"what": "talk", "on": true}' --page-once '{"what": "message"}')
echo "== $(date -u '+%d %b %Y %H:%M UTC'), $(rigctl --version | head -1 | cut -d' ' -f1-3), $(python3 --version)"
sha256sum check.py example/connector.py hamlib/connector.py | cut -c1-12,65-
echo "== made-up radio"
box python3 -B check.py example --send "${page[@]}"
for kind in dummy kept shared ${RADIO_SIM:+sim sim-shared}; do
    echo "== Hamlib connector, $kind"
    box python3 -B tests/with_radio.py "$kind" hamlib --send --hz 14200000
done
echo "== only listening"
box python3 -B tests/listen.py kept
[ -z "${RADIO_SIM:-}" ] || box python3 -B tests/listen.py sim
echo "== somebody else beside the Hamlib connector"
box python3 -B tests/others.py
echo "== the computer's clock is set while it sends"
box python3 -B tests/clock.py
echo "== the example's page"
node tests/page.js
[ "${1:-}" = quick ] && exit
echo "== copies with one mistake each"
python3 -B tests/broken.py
echo "== end"
