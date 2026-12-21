# stick-maker: the app writes the USB update stick

Brief `stick-maker` (job 3 of the USB control plan, #237), branch `stick-maker` from master `642cfbdf`. No radio and no real USB drive: tests run on disk image files and recorded drive lists.

## What it does (commit 74e6f65c)

- `app/src/stick.rs`, Linux only for now (Windows and macOS get "use the steps in docs/install.md").
- Drive filter (`usb_drives`, from `lsblk -J -b`): a drive is offered only if it is a whole disk (`TYPE disk`), on USB (`TRAN usb`), marked removable by the kernel (`RM`; `HOTPLUG` alone no longer counts, since 5d143351), not read-only, not empty, named `sdX`, and mounted nowhere but `/run/media/`, `/media/` or `/mnt/`. A disk holding `/`, `/boot`, `/home`, swap or any other mount is never listed, nor NVMe, SATA, MMC, loop, zram or optical drives.
- Layout: the page first shows lsblk's view (no password): FAT32 or FAT16 on the whole drive or on the first FAT partition of an MBR table fits; exFAT, NTFS, GPT, FAT12, blank: format offered; sectors other than 512: refused, no format offered. After opening, the boot sectors are read again and checked as the bootloader does (`find_volume`: 55AA, the jump byte, "FAT" at 0x36 or "FAT32" at 0x52, sector 0 first, then the four MBR entries; 512-byte sectors; FAT type by cluster count), and only that volume is written.
- Writer: our own small FAT16/FAT32 writer puts `FW-NEW.BIN` (8.3 name, no long name) in the root folder: data first, then the chain in every FAT, then the folder entry, then the old file's clusters freed. The FSInfo free count is set to "unknown". Then, after `fsync`, the file is read back through an `O_DIRECT` descriptor (aligned reads, `Aligned`) and compared (since 5d143351; before, `posix_fadvise DONTNEED`).
- The file: `update_file` repeats `tools/make-update.py`'s checks (stack pointer, Thumb reset vector inside the image, end before sector 10) and pads with 0xFF to 32 bytes.
- The drive is picked again before the format and before the write by its key (path, model, size, serial, WWN, partition table, file systems, UUIDs, labels) and its plan must still be the one the page showed (since 5d143351; before, path, model and size only).
- udisks2 (D-Bus): `Filesystem.Unmount` on its mounted partitions, `Block.Format("vfat", label OPENPMR)` on the whole drive when the page asks, `Block.OpenDevice("rw")`. On this machine's udisks2 policy, format of a removable drive is `modify-device` (allowed for the active session, no password) and the open is `open-device` (`auth_admin_keep`): one password window. Other distributions' policies: not known.
- Page: "Make an update stick" in "Update the radio" (`web/stick.js`, `web/stick-ui.js`), only in the app. It uses the firmware chosen under "Firmware to write" (`pmrFirmware.chosen()`, added to `dfu-ui.js`). A format needs a second button ("Erase /dev/sdX and write") after a line naming the device, model, size and each partition's file system, label and used space. After a good write it lists `docs/install.md`'s radio steps.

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

## Review 244 (stick-maker-3, 21 Dec 2026): code 5d143351, docs 4b5f90d2

1. Medium, backup drives offered for a format: fixed. Only `RM` drives are listed (a USB backup drive is hot-plugged but not removable); `plan` gives "never" over `MAX_STICK`, 64 GiB, so every stick sold as 64 GB fits. Source: `docs/reports/usb-stick.md` (the LUNs item) has the loader size each drive with Read Capacity(10), a 32-bit sector count, so it takes up to 2 TiB; the cap is ours, for safety. usb-stick.md's "32 GB or less" stays the advice for sticks made by hand. The confirmation names the device, model, size and each partition's file system, label and used space (lsblk's `FSUSED`, known only while mounted; otherwise "not known"), and the second button reads "Erase /dev/sdX and write". `install.md` and the page hint now say this. Test: `only_sticks_the_radio_reads_get_a_plan` (the backup drive `sdc` and the 128 GB stick fail without the fix), `stick.test.js` "the format confirmation names...".
2. Medium, swapped stick: fixed. lsblk now gives `SERIAL`, `WWN`, `PTUUID`, `UUID`, `LABEL`; each drive has an `ident` and a `key`; the page sends the key back; `choose` refuses unless a fresh listing has that key and the same plan ("format" or "write"), right before the format, and right before the open for the write (by `ident` after a format). A stick with no serial and no WWN is matched by path, model, size and layout only. Test: `a_swapped_or_changed_stick_is_refused`.
3. Low, LUN: fixed for the LUN part. `HCTL` is read: "never" unless LUN 0, and when more than 2 drives share its SCSI host (usb-stick.md, the LUNs item); no `HCTL` also gives "never". Interface 0's class and a hub inside the stick are not checked: lsblk doesn't show them and a sysfs walk is a larger change; row 9 settles what the radio does. Test: `only_sticks_the_radio_reads_get_a_plan` (`sde`, `sdf`, `sdi`).
4. Low, `O_EXCL`: fixed: `OpenDevice` gets `flags` `O_EXCL|O_CLOEXEC`. That this machine's udisks2 accepts the flag is not checked (row 6).
5. Low, read-back from the cache: fixed with `O_DIRECT` (set by `fcntl` on the open descriptor after `fsync`, read through `Aligned`, 4096-byte aligned): `posix_fadvise` is only advice, and `BLKFLSBUF` needs `CAP_SYS_ADMIN`. The aligned reader is tested on an image (`the_read_back_goes_through_aligned_reads`); `O_DIRECT` on a real stick is not (row 6).
6. Low, volume extent: fixed: the boot sector's total sectors must end inside its MBR entry and the drive (`find_volume`, `volume(.., end)`). Test: `the_file_system_must_fit_its_partition_and_the_drive`.
7. Low, logical partitions: fixed: the plan counts primary partitions 1-4 only and names the real partition number. Test: `logical_partitions_are_not_planned_as_the_loader_skips_them`; `plans_follow_the_bootloader`'s fixture now names its partitions sdb1, sdb2 (all were sdb1).
8. Low, one mount point on older lsblk: fixed: every mount in `/proc/self/mounts` is added to lsblk's. Test: `every_mount_counts_even_where_lsblk_shows_one`. Which mount lsblk 2.36 itself shows is still not known (row 10).

Fixtures: `LSBLK`'s USB drives gained an `hctl` (lsblk is now asked for it). Hardware rows, no radio needed, on a stick with no data:

6. Make a stick in the app. Pass: no "OpenDevice failed" (udisks2 takes `O_EXCL`), "read back the same", and `cmp` of `FW-NEW.BIN` with `make-update.py`'s file.
7. A USB hard drive or SSD (`RM` 0) plugged in: not listed. A stick over 64 GB: listed, no button.
8. Pull stick A after "Format and write", plug in another stick, click the erase button. Pass: "gone or has changed", the other stick untouched.
9. A multi-slot card reader, a card in slot 2: listed with no button. Whether the radio reads a U3-type stick or one behind a hub: radio row, not run.
10. On util-linux 2.36, a stick mounted twice, once outside `/run/media`, `/media`, `/mnt`: not listed.

Tests for these fixes (code at 5d143351): `node --test web/test/stick.test.js` 6 pass, 0 fail. `cargo test --offline --no-fail-fast` (app): not run, so the Rust changes have not been compiled yet. The run waited on a merge check from 16:14 to 16:33 UTC (still running then) and was stopped at the job's call budget; it is left to the coordinator. That each new test fails on the old code is by reading; none was run on 786f80a1.

## Radio rows (for the coordinator)

With an SWD backup first, a FAT32 stick, and the rows of `docs/reports/usb-update.md` § What a device run would confirm:

1. In the app, "Make an update stick" with our build chosen under "Firmware to write", on a stick that already holds files. Pass: the page says the file was written and read back; `FW-NEW.BIN` on the stick is byte for byte the file `tools/make-update.py` makes from the same build (`cmp`).
2. The same on a stick the page formats first (an exFAT or blank stick). Pass: as row 1, and the stick reads as FAT on the PC after.
3. Radio off, the stick in, the update key held at power-on (usb-update row 1). Pass: the update screen, progress, "Finished", and our firmware starts once the stick is out (usb-update row 2).
4. Power on normally with the stick still in. Pass: the app boots and nothing is reflashed (usb-update row 3).
5. Going back to stock (usb-update row 5) uses the stock file: whether the page accepts it is not checked (its size against `update_file`'s sector 10 limit is not known); `docs/install.md`'s manual steps are the fallback.

## Next

Coordinator review of 5d143351 and 4b5f90d2 (review-244 fixes); hardware rows 6-10; the radio rows above.
