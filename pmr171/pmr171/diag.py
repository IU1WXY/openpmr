# SPDX-License-Identifier: GPL-3.0-or-later
"""The radio's insides over the open protocol (DIAG_GET, 0xD0) and a restart (RESTART, 0xD2): docs/protocol.md.
Reads need no control; the restart needs it, and the USB cable."""
from __future__ import annotations

import struct

from .fwupdate import LinkLost, RadioError, UpdateError
from .oproto import CAP2_DIAG, DIAG_SECTOR, RESTART_NOT_SAVED, RESTART_SAVE, RESTART_UNSAVED, Err, T

# Each section's words in order; a newer radio adds words at the end, kept under "more".
SECTIONS = {
    0: ("reset_cause", "uptime_ms", "faulted_starts", "fault_mark", "fault_pc", "fault_lr", "fault_cfsr", "fault_hfsr",
        "fault_bfar", "fault_ipsr",
        "diag_magic", "rcc_rsr", "dim_ticks", "backlight", "display", "power_key", "polls", "leds", "expanders",
        "panel_reset", "lcd_cmd", "lcd_bytes", "lcd_errors", "spi2", "exp0_in", "spi2_cfg2", "rx_set", "rx_store",
        "lcd_dma", "lcd_dma_fb", "wf_lines", "bk_seq", "scope_bad"),
    1: ("magic", "keyups", "tx_hz", "keyed_ms", "fwd_mw", "rev_mw", "swr_x100", "step", "dac", "factor_x1000", "scales",
        "flags", "temp_kp", "temp_un", "counts", "rest", "first", "steady", "info", "now", "supply", "supply_lo"),
    2: ("init", "last_save", "error", "error_bits", "pages", "slots", "ecc", "autosaves", "autosaves_failed",
        "autosaves_skipped"),
}
FAULT_MARK = 0xFA17FA17
FAULTS = {2: "NMI", 3: "HardFault", 4: "MemManage", 5: "BusFault", 6: "UsageFault", 15: "a stall while keyed"}
PAGES = ("erased", "neither erased nor marked", "receiving", "received", "valid")
OLD = "This radio's firmware doesn't have the reports yet: update it first."
WORDS = {Err.BUSY: "the radio is transmitting, a key-up waits, or it is busy with another request",
         Err.LINK_REFUSED: "only over the USB cable", Err.LISTEN_ONLY: "the radio didn't give this link control"}


def name_words(section: int, data: bytes) -> dict:
    w = struct.unpack(f"<{len(data) // 4}I", data)
    names = SECTIONS[section]
    out = dict(zip(names, w))
    if len(w) > len(names):
        out["more"] = list(w[len(names):])
    if section == 2 and "slots" in out:
        out["slots_used"], out["slots_total"] = out["slots"] & 0xFFFF, out["slots"] >> 16
    return out


def _link(u, control: bool = False):
    link = u.link or u.connect(control=control)
    if not link.radio.get("caps2", 0) & CAP2_DIAG:
        raise UpdateError(OLD, "refused")
    return link


def _ask(link, mtype, fields, reply, timeout):
    try:
        return link.request(mtype, fields, {reply}, timeout)
    except RadioError as e:
        raise UpdateError(f"The radio refused: {WORDS.get(e.code, e)}.", "refused") from None
    except LinkLost as e:
        raise UpdateError(f"The link was lost: {e}.", "stopped") from None


def read(u, sections=(0, 1, 2)) -> dict:
    """The sections by number, each its words by name."""
    link = _link(u)
    return {s: name_words(s, _ask(link, T.DIAG_GET, {"section": s}, T.DIAG, 2.0)["data"]) for s in sections}


def sector_hash(u, sector: int) -> str:
    """One flash sector's SHA-256 in hex, worked out on the radio; its bytes never leave it."""
    f = _ask(_link(u), T.DIAG_GET, {"section": DIAG_SECTOR, "arg": sector}, T.DIAG, 5.0)
    if (f["section"], f["arg"]) != (DIAG_SECTOR, sector):
        raise UpdateError("The radio answered for another sector.", "stopped")
    return f["data"].hex()


def restart(u, save: bool = True, back_s: float = 40.0) -> int:
    """RESTART, then the radio seen again with a new uptime (ms), which is returned."""
    link = _link(u, control=True)
    before = _uptime(link)
    how = _ask(link, T.RESTART, {"how": RESTART_SAVE if save else RESTART_UNSAVED}, T.RESTART, 20.0)["how"]
    if how == RESTART_NOT_SAVED:
        raise UpdateError("The settings were not saved, so the radio did not restart.", "stopped")
    u.say("Settings saved; the radio restarts." if how == RESTART_SAVE else "The radio restarts, settings not saved.")
    u.drop()
    end = u.clock.now() + back_s
    while u.clock.now() < end:
        u.clock.sleep(1.0)
        try:
            up = _uptime(u.connect(max(1.0, end - u.clock.now()), control=False))
            if up < before:                       # a new start: its count began again
                return up
        except OSError:
            pass
        u.drop()
    raise UpdateError(f"The radio answered but didn't restart within {back_s:.0f} s.", "stopped")


def _uptime(link) -> int:
    return name_words(0, _ask(link, T.DIAG_GET, {"section": 0}, T.DIAG, 2.0)["data"])["uptime_ms"]


def lines(d: dict) -> list:
    """The sections as text: what the words say, then every word."""
    out = []
    s = d.get(0)
    if s:
        out.append(f"uptime   : {s['uptime_ms'] / 1000:.1f} s, reset cause 0x{s['reset_cause']:08x} (RCC_RSR), "
                   f"{s['faulted_starts']} faulted starts in a row before this one")
        if s["fault_mark"] == FAULT_MARK:
            what = FAULTS.get(s["fault_ipsr"], f"exception {s['fault_ipsr']}")
            out.append(f"fault    : {what} at PC 0x{s['fault_pc']:08x}, LR 0x{s['fault_lr']:08x}, CFSR 0x{s['fault_cfsr']:08x}")
        else:
            out.append("fault    : none since power-on")
    k = d.get(1)
    if k:
        out.append(f"key-up   : {k['keyups']} since the start; the last {k['tx_hz'] / 1e6:.6f} MHz, {k['keyed_ms']} ms, step {k['step']}, "
                   f"{k['fwd_mw']} mW forward, SWR {k['swr_x100'] / 100:.2f}, trip reason {k['flags'] >> 8 & 0xFF}")
    st = d.get(2)
    if st and "slots" in st:
        state = [PAGES[x] if x < len(PAGES) else str(x) for x in (st["pages"] & 0xFF, st["pages"] >> 8 & 0xFF)]
        out.append(f"store    : page 10: {state[0]}, page 11: {state[1]}; {st['slots_used']} of {st['slots_total']} slots used, "
                   f"{st['last_save'] >> 16} saves, first error 0x{st['error']:08x}")
    for n, sec in d.items():
        out.append(f"section {n}: " + " ".join(f"{name}=0x{v:x}" if isinstance(v, int) else f"{name}={v}" for name, v in sec.items()))
    return out
