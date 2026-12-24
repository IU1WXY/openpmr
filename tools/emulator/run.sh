#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Usage: tools/emulator/run.sh [SCRIPT.resc]   (Linux or WSL; emu.py calls it)
# Starts Renode on pmr171.resc, or on the script given. The firmware is build/emulator/fw.elf.
# Renode is $RENODE, else renode on the PATH, else ~/renode/renode.
set -eu
cd "$(dirname "$0")"
out=../../build/emulator
renode=${RENODE:-$(command -v renode || echo "$HOME/renode/renode")}
[ -x "$renode" ] || { echo "Renode not found: put it on the PATH or set RENODE (tools/emulator/README.md)"; exit 1; }
root=
for d in "$(dirname "$(readlink -f "$renode")")" /opt/renode; do
  if [ -f "$d/platforms/cpus/stm32h7.repl" ]; then root=$d; break; fi
done
[ -n "$root" ] || { echo "no platforms/cpus/stm32h7.repl next to $renode"; exit 1; }
mkdir -p "$out"
# Renode's own H7, with our SPI, DMA and cycle counter in place of its models, ADC1/2 left to adc12.py, and
# the board's 16 MHz crystal (Renode assumes 8, which halves every clock)
sed -e 's/DMA\.STM32DMA @/DMA.H7Dma @/' -e 's/SPI\.STM32H7_SPI @/SPI.H7Spi @/' \
    -e 's/Miscellaneous\.DWT @/Miscellaneous.FastDwt @/' -e '/^dwt:/,/^$/{/frequency:/d}' \
    -e '/DMARecieve -> /d' -e '/^adcM1S2:/,/^$/d' \
    -e 's/^rcc: .*/&\n    hseFrequency: 16000000/' "$root/platforms/cpus/stm32h7.repl" > "$out/stm32h7.repl"
for m in H7Dma H7Spi FastDwt hseFrequency; do
  grep -q "$m" "$out/stm32h7.repl" || { echo "$m did not go into stm32h7.repl: another Renode version?"; exit 1; }
done
exec "$renode" --disable-gui --console --plain -e "include @${1:-pmr171.resc}"
