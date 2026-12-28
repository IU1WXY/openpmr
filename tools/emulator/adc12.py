# SPDX-License-Identifier: GPL-3.0-or-later
# ADC1/ADC2/common at 0x40022000 (+0x400): register memory with the bits HAL waits on.
if request.IsInit:
    mem = {}
elif request.IsRead:
    off = request.Offset; inst = off & 0x300; r = off & 0xFF
    v = mem.get(off, 0)
    if inst != 0x300 and r == 0x00:          # ISR: LDORDY always; ADRDY if enabled; EOC/EOS after a start
        v |= 1 << 12
        if mem.get(inst + 0x08, 0) & 1: v |= 1
        v |= mem.get(inst + 0x1000, 0)
    if inst != 0x300 and r == 0x40: v = 1077  # DR: 420.0 V shown at 0x8000, so this is 13.8 V
    request.Value = v
else:
    off = request.Offset; inst = off & 0x300; r = off & 0xFF; v = request.Value
    if inst != 0x300 and r == 0x00:          # ISR is write-1-to-clear
        mem[off] = mem.get(off, 0) & ~v; mem[inst + 0x1000] = mem.get(inst + 0x1000, 0) & ~v
    elif inst != 0x300 and r == 0x08:        # CR
        v &= ~(1 << 31)                      # ADCAL done at once
        if v & 2: v &= ~3                    # ADDIS: disabled at once
        if v & 4: v &= ~4; mem[inst + 0x1000] = mem.get(inst + 0x1000, 0) | 0xC   # ADSTART -> EOC|EOS
        if v & 0x10: v &= ~0x10              # ADSTP
        mem[off] = v
    else:
        mem[off] = v
