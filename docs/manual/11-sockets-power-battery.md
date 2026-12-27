# 11. Sockets, power and battery

[Manual contents](README.md)

This chapter covers the radio itself, so you can set it up without Guohetec's manual. The plug wiring is Guohetec's, and so are the figures marked that way: we haven't measured those.

## Two power sockets, one plug size

The radio takes power in two places, and both take a 5.5 x 2.5 mm plug. A cord made for one fits the other.

| | DC input | Charging jack |
|---|---|---|
| Where | on the back of the radio | on the side of the battery pack |
| What it does | runs the radio | charges the battery |
| What to connect | a regulated supply or a battery, 9 to 18 V | the original charger only, 16.8 V at 3 A |
| Runs the radio with no battery fitted | yes | no |

- The centre of the plug is positive on both.
- For full power Guohetec asks for 13.8 to 15 V at 6 A, and recommends 13.8 V. On HF, one radio gave 17 to 25 % more power at 13.8 V than at 12.0 V, at the highest setting. <!-- TX -->
- The charger isn't a power supply for the radio. Its 3 A is less than the radio can draw in transmit. Whether the radio runs normally while the battery charges isn't known yet. <!-- TX -->
- USB doesn't power the radio.

## Battery

The pack clips on the back of the radio and holds 5 Ah, by Guohetec's figure. Fully charged it is 16.8 V.

The voltage on the main screen turns yellow under 14.0 V and red under 13.2 V. Those colours are set for the battery, so a 13.8 V supply shows yellow and a 12 V supply red. Nothing is wrong when they do.

To look after it, Guohetec says:

- keep the pack out of the sun and don't use it in high heat;
- charge it only with the original charger;
- if it sits unused, charge it fully once a month, or it can be damaged;
- don't throw it in a fire or out with the household waste. Take a worn pack to a battery recycling point.

OpenPMR can switch the radio off when the supply falls below a level you set (Settings › Radio, Low voltage cutoff). It is off to start. The level that is safe for this pack is not known.

## On the front

| Socket | Use |
|---|---|
| Lower antenna socket, marked 0.1-74 MHz | HF, 6 m and 4 m |
| Upper antenna socket, marked for 74 MHz and up | VHF and UHF, to 520 MHz by Guohetec's figure |
| GPS | an active GPS antenna, on a radio with the GPS module |
| Headset | a tactical headset. On its plug: tip PTT, first ring speaker, second ring microphone, sleeve ground |
| Mic | the hand microphone |

Each antenna socket has its own frequencies. The radio picks the socket by the frequency, so connect the antenna for the band you're on before you transmit. <!-- TX -->

## On the back

| Socket | Use |
|---|---|
| Battery connector | the battery pack, nothing else |
| DC input | see above |
| USB-A | the USB stick for updates, a keyboard, an encoder wheel. It doesn't charge other devices |
| USB-C | your computer: the app, CAT and sound. Guohetec's limit on the USB ports is 5 V |
| Headphones | receive audio |
| ACC | on the stock firmware, a PTT output for an amplifier. OpenPMR doesn't drive it yet, so it won't key one |
| RS232 | serial CAT, 9600 baud unless you change it in Settings › Links. Built, not yet seen on a radio |
| CW key, 3.5 mm | straight key: tip key, sleeve ground. Paddle: tip dot, ring dash, sleeve ground |
| Network | nothing in OpenPMR. The stock V3.7.7 uses it to connect the radio to Guohetec's remote service |

If your paddle sends dashes for dots, turn on "paddles reversed" in Settings › Modes. <!-- TX -->

## The hand microphone's keys

| Key | Same as |
|---|---|
| A, B, C, D | BAND, MODE, AF, RF |
| P1, P2, P3, P4 | BW, MENU, left, right |
| UP, DWN | up, down |
| `*`, `#` | TUNE, NR |
| 0 to 9 | the digits |
| PTT | transmit <!-- TX --> |

A long press does what a long press of the radio's own key does ([chapter 3](03-keys-and-screens.md)). The table follows the stock firmware's key map. If a key on your microphone does something else, tell us ([chapter 9](09-troubleshooting.md)).

<!-- source: docs/hardware-reference.md, docs/stock-firmware.md, docs/reports/battery-colour.md, tools/watts/readings.txt -->
