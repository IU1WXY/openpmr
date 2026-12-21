# Report: appimage-portable (21 Dec 2026)

The Linux app's AppImage and .deb, to be built in a container on Ubuntu 22.04 so they run on more distros than the
build machine's. Brief: `appimage-portable.md` (coordinator's state folder). Branch `appimage-portable` from master
1e3423c9. The build itself was not run: a merge check ran for the whole job (see Next).

## Files
- `tools/app-portable.Containerfile` (171b80c8): the build image, Ubuntu 22.04 pinned by digest (sha256:9040fa52...,
  pulled 21 Dec 2026), Rust 1.100.1 and tauri-cli 2.13.0 (the build machine's versions), linuxdeploy without FUSE.
- `tools/build-app-portable.sh R` (171b80c8, 41ae9566): builds the image when missing, then copies `app/` and `web/`
  into a container (the checkout is not written to), runs `cargo tauri build` there with the 8G cap
  (`tools/capped.sh` and the container's own limit), and puts the .deb and AppImage in `R/app/`, where
  `tools/publish-firmware.sh` takes them. Waits for a merge check, then the build lock, like `tools/build-uhsdr.sh`
  (60 min cap). Cargo registry, target folder and the last full log in `~/.cache/openpmr-app-portable/`.
- `tools/check-app-launch.sh FILE.AppImage LOGDIR SYSTEM...` (171b80c8, 41ae9566): the launch check below.
- `docs/release-checklist.md` 5.5 (a8107004): release builds of the app are made with the script, then checked.

## The base
Ubuntu 22.04 (glibc 2.35): the oldest Ubuntu with webkit2gtk-4.1, which Tauri 2 needs (20.04 has only 4.0). What
the new files need (`objdump -T`): not known yet, the build has not run.

## Cause, as found
- test.11's AppImage (103 MB, the main checkout's `app/target/release/bundle/appimage/`; .deb 4 MB) was built on
  this machine's glibc 2.44 (the brief's figures: binary GLIBC_2.39, bundled libraries up to GLIBC_2.44).
- On a plain `ubuntu:22.04` container with only Xvfb, xauth and dbus added, it stops at once (rc 127):
  `openpmr: error while loading shared libraries: libfribidi.so.0: cannot open shared object file`.
  The loader names the first missing library only, so the GLIBC errors behind it did not show here.
- On this machine (host, below) it stays up 15 s with no output: it runs where it was built.
- Whether that is what failed on the owner's other PC is not known: its distro and the error it showed are not.

## Launch checks (`tools/check-app-launch.sh`)
- Pass: still running after 15 s, no missing-library, GLIBC, crash or panic line. Containers run with `--init`, so a
  stop reaches them; none outlives the script. `host` runs the AppImage on this machine with `env -i`, a scratch
  home, no Wayland and no desktop session bus, against Xvfb in a container on the host network (its abstract
  socket): no window on the desktop, and the app's single-instance check can't reach a copy open on the desktop.
- Old AppImage (test.11), finished by 16:52 UTC: `ubuntu:22.04: FAIL, rc 127, ... libfribidi.so.0 ...`; `host: pass, up 15 s`.
- Finding: a plain container with only a display stub lacks libraries every desktop has and the AppImage does not
  carry (libfribidi first; the rest not known), so it fails there whatever base it was built on. The check's install
  lines likely need a desktop's base set added (for example `libgtk-3-0` on Ubuntu, `gtk3` on Fedora and Arch):
  not done, as the brief says "only a display stub"; the coordinator's call.

## Next
1. Coordinator, with no merge check running: `tools/build-app-portable.sh <R>` from this branch (first run builds the
   image and compiles tauri-cli, time not known).
2. `objdump -T` the binary and bundled libraries (`--appimage-extract`) for the highest GLIBC_ needed, and the .deb's
   `Depends` for the webkit2gtk-4.1 version.
3. `tools/check-app-launch.sh <R>/app/*.AppImage <logs> ubuntu:22.04 fedora:41 host` (after the finding above).
4. Fill in sizes and results here. Stub image kept: `localhost/openpmr-launch-ubuntu-22.04` (372 MB).
