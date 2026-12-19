# cat-ptt-unplug: CAT's PTT drops when the USB link goes

Job report, 19 Dec 2026. Brief: tx-review-7 finding 3. Branch `cat-ptt-unplug`, from master 4ba3bc82.

## The gap (checked at 4ba3bc82)
- `cat_usb_service` (`pmr171_cat_glue.c:1042-1047`) reset the USB ring and parser on DISCONNECTED but left `cat_ptt_active` (set at :284) as it was. The release at `radio_management.c:2232` needs `CatDriver_CatPttActive()` false, so a CAT key-up over USB stayed keyed after an unplug or a host suspend until the TX timer.
- The FT-817 driver's reset (`cat_driver.c:1336-1341`) leaves `cat_driver.cat_ptt_active` set too; only its own unkey (:56) clears it.
- Suspend: VBUS sensing is off, so an unplug shows up as a bus suspend; `USBD_LL_Suspend` sets `dev_state` to SUSPENDED (`usbd_core.c:467`, wired by `HAL_PCD_SuspendCallback` in the ovi40-h7 `usbd_conf.c:227-230`), and `CatDriver_GetInterfaceState()` reads anything but CONFIGURED as DISCONNECTED. A host suspend and an unplug take the same branch, as `docs/reports/oproto-review.md:23` found for the link.

## The fix (a545e931)
- `glue_set_ptt` notes the interface a key-up came on (`cat_ptt_iface = ctx.active`).
- New `cat_usb_gone()`, called once in `cat_usb_service`'s disconnected edge (`was_connected` going false), the same pass that then calls `Pmr171Oproto_Poll(false)`, where the link drops its own PTT:
  - our CAT keyed on USB: `glue_set_ptt(false)`, the CAT unkey itself (flag off, `RadioManagement_Request_TxOff`);
  - the FT-817 driver keyed on USB (`ft817_port == CAT_IF_USB`): `Ft817Cat_DropPtt()` and `RadioManagement_Request_TxOff()`, what its own `CatDriver_CatEnableTX(false)` does.
  The release then runs through the usual path at `radio_management.c:2232`; no new TX path, and `cat_driver.c` (upstream) is unchanged.
- Default chosen: a key-up that came on the serial port or Bluetooth stays when USB goes; only the USB link's own key-up ends. Mic, link, VOX and tune PTT are untouched, and there is no timeout on CAT silence.

## Tests
- New host test `firmware/test/test_catptt_glue.c` (`build/test_catptt_glue`, in `make test` beside `test_catfreq_glue`): the Makefile takes `glue_set_ptt`, `cat_usb_gone` and `cat_usb_service` out of the glue as written. Cases: our CAT keyed then unplugged releases once; reconnect keys nothing; the same through suspend and resume; the FT-817 driver keyed then unplugged releases; both keyed; a disconnect with no CAT PTT calls nothing; RS232 and Bluetooth key-ups (ours) and an RS232 one (FT-817) stay; a refused key-up leaves nothing to drop.
- On the base glue (4ba3bc82) the same test fails 9 checks; on a545e931 it passes (0 failed). `test_catfreq_glue` passes on a545e931. No full suite run (brief).
## Overlap with open pull requests
IU1WXY's #122, #125 and #144 change `pmr171_cat_glue.c` at lines 22, 509, 563-613 and 713 (their hunks); this change adds lines 77, 286, 1038-1051 and 1064. No overlapping lines. Each of them, and this branch, adds to the glue only; a merge after them should be clean, not checked.

## Stock behaviour
What the stock firmware does when the USB cable is pulled while a CAT program holds it keyed is not recorded in our docs (`docs/stock-firmware.md` and `docs/reports/` searched for unplug and disconnect with PTT or TX). Not known. A stock bench run would settle it: key over USB CAT at the lowest power into a dummy load, pull the cable, and time the unkey; Aram has the dummy load.

## Docs made out of date
None found.

## Builds (a545e931, `tools/build-uhsdr.sh`, no merge check running)
- `firmware-pmr171`: rc=0, 0 errors, flash guard 59 checks 0 failed.
- `firmware-pmr171-rx`: rc=0, 0 errors.

## Next
The coordinator's merge check. A device check needs a key-up, so it waits for the owner: a CAT key-up over USB at the lowest power with the owner watching, the cable pulled, and the time until TX ends noted.
