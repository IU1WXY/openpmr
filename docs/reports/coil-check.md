# coil-check: the tuner's two smallest coils read as nothing connected (30 Dec 2026)

Branch `coil-check`, onto `own-tuner` (cut at 7703c853a). No radio, no probe, no firmware build.
Marks: **R** read in the stock's code, **F** read in ours or in a record, **S** an inference of mine, **?** not known.

## 1. Is it our driving?
**Nothing found in our driving that could do this. One difference from the stock is left, and only a run on the radio rules it out: the stock still drives the coil while it measures, ours has let go.**

What the records show (F, four searches of 30 Dec: 40, 20 and 80 m twice; no failed relay write):
- Relay 4 or 5 in: all of it comes back, every reading, with 0x8 and with 0xC. Relay 6 in, by the same steps: 0.05 to 0.20 comes back, as with the bypass or less.
- After each of them the next set reads well again. So both relays do move, both ways, every time: a pulse too short, or one that went to another relay, would leave the path through (S).
- That leaves the "in" side of the two relays: the contact that should close, or the coil behind it (S). Which: ?.

The write order, step by step (R: `0x0805cd58`, `0x0805cbb4`, `0x0805cc00`, `0x0805cc70`; F: `expander_relay_pulse`; the image on the radio, 9fef6d851, has the same pulse, codes and planner steps):

| Step, relays 4 to 11 | Stock | Ours |
|---|---|---|
| Before a batch | 5 ms | none; one relay a 10 ms tick |
| Group select, exp 6 bit 13 | high | the same |
| Code, exp 6 bits 4-7 | relay 4: 0 in, 1 out; relay 5: 2 in, 3 out | the same |
| Strobe, exp 5 bit 10 | low | the same |
| Exp 6 bit 13 | low at once | the same |
| Wait | 10 ms (10 ticks) | 10 ms |
| Strobe back high | **not until a capacitor relay's pulse ends** | **at once** |
| Half a bus bit | 4 us | 5 us: if bit 13 low ends the pulse, ours is the longer |

- **The difference that is left**: the stock's search moves only coils while it compares coils (`0x0805d620` to `0x0805d650`), so the strobe is low through both its readings. If the strobe drives the coil, a weak contact is held closed there and not in ours. It lets go too once a capacitor is pulsed, so it would not make a bad contact good for a match (S).
- Relays 4 and 5 share everything with 6 to 11 but the code's value (F).
- **Another relay moved by the same pulse: no** (F). Group 0 (the configuration and the TX/RX codes 4 to 7) has its own strobe, exp 5 bit 14, high during the pulse; the low-pass relays are on expander 3, not written. Group 2 shares bit 10, and its last code is still there: that capacitor relay is pulsed again to where it already is. The stock does the same.
- In CW on HF, bit 14 is held low with code 5 from the key-up (R, F); the search's first configuration pulse puts it high, before any coil relay.
- **Left behind**: the last code, bit 13 low, both strobes high. A later capacitor pulse repeats the last coil relay's pulse to the side it is on. The stock the same.

**Could we have damaged them?** ?. The first reading of these two relays in any record was already all reflected (F), so there is no "before" to compare with. Whether the stock ever used them well on this radio: ?.

## Next
Step 2, the check without transmitting.
