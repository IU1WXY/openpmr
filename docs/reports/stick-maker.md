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
- `cargo test`: not yet run (a merge check held the machine). Next.

## Next

Build and run `cargo test stick` when no merge check runs; `node --test web/test/`; docs/install.md; draft pull request.
