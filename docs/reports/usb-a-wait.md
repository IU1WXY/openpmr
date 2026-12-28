# usb-a-wait: nothing plugged into USB-A holds the radio up

Brief `usb-a-wait`, 28 Dec 2026, branch `usb-a-wait` from `2cf7d6199`. Job 1 of the USB stick (`usb-files-design.md` on branch `usb-files`), its waits only: no stick driver. Tested on a computer. No radio, no firmware build yet.

**Result.** No main-loop pass of the USB-A host waits any more. The 200, 100, 100 and 2 ms a new device needs are counted by the clock over many passes. Before, one pass stood still for 300 ms and another for 100 ms. Three kinds of faulty or unusual device did worse on the computer: a pass that never came back, or a crash.

## Every wait in that code (ovi40-h7), from reading

| Where | Longest before | Now |
|---|---|---|
| `usbh_core.c` a plug: `USBH_Delay(200)`, then the HAL's port reset, `HAL_Delay(100)` | 300 ms, main loop | none: `USBH_WAIT_PLUG`, `USBH_WAIT_RESET` |
| `usbh_core.c` after the reset: `USBH_Delay(100)` | 100 ms, main loop | none: `USBH_WAIT_PORT` |
| `usbh_core.c` after the address: `USBH_Delay(2)` | 2 ms, main loop | none: `USBH_WAIT_ADDR` |
| `usbh_ctlreq.c` the search through a device's description | for good, when a part gives its length as 0 | ends there |
| `usbh_ctlreq.c` copying a name whose length is 0 or 1 | 65,534 bytes copied over other memory | not copied |
| `USB_StopHost` two flushes: at a pull (interrupt), after a failed request (main loop) | 200,000 looks each, no limit in time | 0.5 ms each; the manual gives eight clocks after the packet under way |
| `USB_StopHost` halting the 16 channels | 1,000 looks and 16 more | the same |
| `USB_HC_Halt`, only when the port's queue is full | 1,000 looks | the same |
| `USBH_ReEnumerate`: 600 ms | nothing calls it | the same; the test fails if another wait appears |
| Start of the radio, before the main loop: 50 + 200 + 200 ms, and four flag loops of 200,000 looks | 450 ms and the looks | the same |

What one look costs on the radio is not known. Each 100 processor cycles would make 1,016 looks 0.25 ms.

## Measured on the computer, made-up clock (`test_usbhost_wait`)

The old host code was given four dummy classes: its class search reads five entries and only one is registered.

| Case | Longest wait in a pass, before | Now |
|---|---|---|
| Keyboard, stick, hub, game pad, mouse | 300 ms | 0 |
| Answers nothing; always busy; refuses its name; name of 0 bytes | 300 ms | 0 |
| A part 0 bytes long; 2,000 bytes of description (room for 256) | the pass never came back | 0 |
| Keyboard with a 60,000-byte report list (room for 512) | crashed | 0 |
| Pulled out, or keyed, at each of its first 600 ms; TAB while keyed, then its pull | 300 ms | 0 |
| 4,000 plugs and pulls at random, keyed at random | crashed: a game pad pulled after a keyboard frees the same memory twice | 0 |

A keyboard is ready 400 to 600 ms after it goes in. The made-up clock shows waits, not the processor time of a pass.

## What changed

- `4a5b69e3e` the waits, and the gate in `ui_driver.c`. While keyed, or with an unkey not done, no step runs except three: a keyboard in use, a pull, and (new) the end of a port reset begun in receive, one register write. The class search stops at the last class.
- `407213901` the description's loops and room; the keyboard class's memory is cleared, and freed once.
- `d2e0943a2` the stop's flushes. `11287a002`, `78e67bcc6` the new test.
- `test_usbhost_keyed` expected the 300 and 100 ms waits; it now expects none, and the same times by the clock. No check was dropped.

**Tests** at `78e67bcc6`: `test_usbhost_wait` 2,714,282 checks, `test_usbhost_keyed` 390, `test_kbdask` 105, `test_pttover` 1,939, `test_usbkbd` 473, none failed. Of 14 broken copies 13 failed a test; the 14th, a flag left set after its wait, changes nothing the port does. ARM syntax check: 24 files, 0 errors (at `11287a002`'s sources). TX tick check: ok. Not run: the full suite and a firmware build, so the size is not known.

## For the second reader, transmit

1. The gate, `UiDriver_UsbHost`. A key-up can now fall inside a new device's 400 ms, which it couldn't before. A reset under way then ends during the over, and the port starts its 1 ms frames and their interrupts (priority 14); reading the device waits for receive.
2. A keyboard in use: its TAB and A-CALL path is untouched, and a pull still ends its over by `gState` in the interrupt, before any pass.
3. `USB_StopHost` in the pull's interrupt, also while keyed: shorter than before, never longer.

## Left as it was

- A device pulled and put back between two passes is not seen until it is plugged in again. The gap was up to 300 ms and is now one pass.
- A device that answers nothing is asked again without end in receive, each time without a wait. One that is always busy brings an interrupt per try; that load is not known (row 4). The design's "ask once a millisecond" belongs with the stick's reads.

## Rows for the radio (the owner's hand at the port; all receive only except 6)

Read `run.py cpu-idle` (longest main-loop pass since the start) before and after each row.
1. Nothing in the port, 5 minutes. Note the longest pass.
2. A keyboard in, type, out, ten times. It types each time; the longest pass is not 100 ms or more longer.
3. A stick, then a hub, a game pad and a phone. The same, and a keyboard works after each.
4. With each still in: the free processor time against row 1.
5. In and out as fast as you can, twenty times, then a keyboard: it types.
6. With you there, lowest step, a ham band, under the TX rules: PTT held, a keyboard plugged in, PTT let go. TX ends at once and the keyboard works after. Then PTT pressed right after the plug, the same.
