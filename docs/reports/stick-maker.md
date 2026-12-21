# stick-maker: the app writes the USB update stick

Brief `stick-maker` (job 3 of the USB control plan, #237), branch `stick-maker` from master `642cfbdf`. No radio and no real USB drive: tests run on disk image files and recorded drive lists.

## What it does (commit 74e6f65c)

- `app/src/stick.rs`, Linux only for now (Windows and macOS get "use the steps in docs/install.md").
- Drive filter (`usb_drives`, from `lsblk -J -b`): a drive is offered only if it is a whole disk (`TYPE disk`), on USB (`TRAN usb`), removable or hot-plugged (`RM` or `HOTPLUG`), not read-only, not empty, named `sdX`, and mounted nowhere but `/run/media/`, `/media/` or `/mnt/`. A disk holding `/`, `/boot`, `/home`, swap or any other mount is never listed, nor NVMe, SATA, MMC, loop, zram or optical drives.
- Layout: the page first shows lsblk's view (no password): FAT32 or FAT16 on the whole drive or on the first FAT partition of an MBR table fits; exFAT, NTFS, GPT, FAT12, blank: format offered; sectors other than 512: refused, no format offered. After opening, the boot sectors are read again and checked as the bootloader does (`find_volume`: 55AA, the jump byte, "FAT" at 0x36 or "FAT32" at 0x52, sector 0 first, then the four MBR entries; 512-byte sectors; FAT type by cluster count), and only that volume is written.
- Writer: our own small FAT16/FAT32 writer puts `FW-NEW.BIN` (8.3 name, no long name) in the root folder: data first, then the chain in every FAT, then the folder entry, then the old file's clusters freed. The FSInfo free count is set to "unknown". Then the device's cached blocks are dropped (`posix_fadvise DONTNEED` after `fsync`) and the file is read back through the volume and compared.
- The file: `update_file` repeats `tools/make-update.py`'s checks (stack pointer, Thumb reset vector inside the image, end before sector 10) and pads with 0xFF to 32 bytes.
- The drive is picked again (same path, model and size) before the format and before the write, so a swapped stick is refused.
- udisks2 (D-Bus): `Filesystem.Unmount` on its mounted partitions, `Block.Format("vfat", label OPENPMR)` on the whole drive when the page asks, `Block.OpenDevice("rw")`. On this machine's udisks2 policy, format of a removable drive is `modify-device` (allowed for the active session, no password) and the open is `open-device` (`auth_admin_keep`): one password window. Other distributions' policies: not known.
- Page: "Make an update stick" in "Update the radio" (`web/stick.js`, `web/stick-ui.js`), only in the app. It uses the firmware chosen under "Firmware to write" (`pmrFirmware.chosen()`, added to `dfu-ui.js`). A format needs a second button after a line naming the drive's model, size and path. After a good write it lists `docs/install.md`'s radio steps.

## Defaults chosen

- FAT12 sticks are offered a format (the bootloader reads FAT12; the writer doesn't write it).
- The format is udisks2's `mkfs.vfat` on the whole drive, no partition table; mkfs.fat chooses FAT32 above 512 MB. The layout is checked again from the bytes after the format.
- The stick gets the image as the update page holds it: padded to 32 bytes, with trailing blank (0xFF) sectors cut, as `fwimage.js` does. For our own build that is the same file `make-update.py` makes.
- A dependency on `zbus` 5, `libc` and `serde_json`, all already in `Cargo.lock` through Tauri and the single-instance plugin: no new crates (checked after the build, see Tests).

## Tests

- `node --test web/test/stick.test.js`: 5 pass, 0 fail (commit 74e6f65c).
- `cargo test --offline stick` (commit 8b188825, code as at 5f7218a0): 7 pass, 0 fail (6 filtered out). The first run, on 9496f2a6, stopped on a lifetime error in `stick_tests.rs`, fixed in 5f7218a0.
- `cargo test --offline`, whole app (8b188825): 13 pass, 0 fail.
- `node --test web/test/` (8b188825): 337 tests, 336 pass, 1 fail: `stockbackup.test.js` "by default it reads all 1000 channels" (a `deepStrictEqual` on the channel list). Run again once on its own: 15 pass, 0 fail. Why it failed in the full run is not known.

## Radio rows (for the coordinator)

With an SWD backup first, a FAT32 stick, and the rows of `docs/reports/usb-update.md` § What a device run would confirm:

1. In the app, "Make an update stick" with our build chosen under "Firmware to write", on a stick that already holds files. Pass: the page says the file was written and read back; `FW-NEW.BIN` on the stick is byte for byte the file `tools/make-update.py` makes from the same build (`cmp`).
2. The same on a stick the page formats first (an exFAT or blank stick). Pass: as row 1, and the stick reads as FAT on the PC after.
3. Radio off, the stick in, the update key held at power-on (usb-update row 1). Pass: the update screen, progress, "Finished", and our firmware starts once the stick is out (usb-update row 2).
4. Power on normally with the stick still in. Pass: the app boots and nothing is reflashed (usb-update row 3).
5. Going back to stock (usb-update row 5) uses the stock file: whether the page accepts it is not checked (its size against `update_file`'s sector 10 limit is not known); `docs/install.md`'s manual steps are the fallback.

## Next

Coordinator review; the radio rows above.
