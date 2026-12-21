# Report: appimage-portable (21 Dec 2026)

The Linux app's AppImage and .deb built in a container on Ubuntu 22.04, so they run on more distros than the build
machine's. Brief: `appimage-portable.md` (coordinator's state folder). Branch `appimage-portable` from master 1e3423c9.

## Files
- `tools/app-portable.Containerfile`: the build image (Ubuntu 22.04 pinned by digest, Rust 1.100.1, tauri-cli 2.13.0).
- `tools/build-app-portable.sh R`: builds the image when missing, then the packages into `R/app/`, where
  `tools/publish-firmware.sh` takes them; waits for a merge check and the build lock like `tools/build-uhsdr.sh`.
- `tools/check-app-launch.sh FILE.AppImage LOGDIR SYSTEM...`: the launch check below.

## The base
Ubuntu 22.04 (glibc 2.35): the oldest Ubuntu with webkit2gtk-4.1, which Tauri 2 needs (20.04 has only 4.0).

## Cause, as found
In progress.

## Launch checks
In progress.

## Next
Build with `tools/build-app-portable.sh`, read what the files need with `objdump -T`, run the launch checks.
