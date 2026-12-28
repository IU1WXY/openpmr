# SPDX-License-Identifier: GPL-3.0-or-later
# Self-test for SoftI2CBus / Pmr171Keys: bit-bangs PH7/PH8 through the GPIO registers the
# way firmware/softi2c/softi2c.c does (open-drain output, SDA read from IDR) and checks
# the expander, EEPROM and stub results; then the key matrix and the encoder.

def mc_i2c_selftest():
    bus = monitor.Machine.SystemBus
    GH = 0x58021C00          # gpioPortH
    MODER, IDR, BSRR = 0x00, 0x10, 0x18
    SCL, SDA = 7, 8
    fails = []

    def check(name, got, want):
        ok = got == want
        print("%s %s: got 0x%X want 0x%X" % ("ok  " if ok else "FAIL", name, got, want))
        if not ok:
            fails.append(name)

    def pin(n, v):
        bus.WriteDoubleWord(GH + BSRR, (1 << n) if v else (1 << (n + 16)))

    def sda_read():
        return (bus.ReadDoubleWord(GH + IDR) >> SDA) & 1

    # PH7/PH8 outputs (open drain is ignored by Renode), released high
    pin(SCL, 1); pin(SDA, 1)
    m = bus.ReadDoubleWord(GH + MODER)
    m = (m & ~((3 << 14) | (3 << 16))) | (1 << 14) | (1 << 16)
    bus.WriteDoubleWord(GH + MODER, m)

    def start():
        pin(SDA, 1); pin(SCL, 1); pin(SDA, 0); pin(SCL, 0)

    def restart():
        pin(SDA, 1); pin(SCL, 1); pin(SDA, 0); pin(SCL, 0)

    def stop():
        pin(SDA, 0); pin(SCL, 1); pin(SDA, 1)

    def put(v):
        for i in range(7, -1, -1):
            pin(SDA, (v >> i) & 1); pin(SCL, 1); pin(SCL, 0)
        pin(SDA, 1); pin(SCL, 1)
        ack = sda_read() == 0
        pin(SCL, 0)
        return ack

    def get(ack):
        v = 0
        pin(SDA, 1)
        for i in range(8):
            pin(SCL, 1)
            v = (v << 1) | sda_read()
            pin(SCL, 0)
        pin(SDA, 0 if ack else 1); pin(SCL, 1); pin(SCL, 0); pin(SDA, 1)
        return v

    def write(a7, data):
        start()
        ok = put(a7 << 1)
        for b in data:
            ok = ok and put(b)
        stop()
        return ok

    def write_read(a7, wr, n):
        start()
        if not put(a7 << 1):
            stop(); return None
        for b in wr:
            put(b)
        restart()
        if not put((a7 << 1) | 1):
            stop(); return None
        out = [get(i + 1 < n) for i in range(n)]
        stop()
        return out

    i2c = monitor.Machine["sysbus.i2c"]

    # expander 2 (0x22): output 0x1840, polarity 0, config 0x00F0, as expander_start_ms
    check("exp2 ack", int(write(0x22, [2, 0x40, 0x18])), 1)
    check("exp2 cfg ack", int(write(0x22, [6, 0xF0, 0x00])), 1)
    check("exp2 output", i2c.GetExpanderOutput(2), 0x1840)
    check("exp2 config", i2c.Expanders[2].Config, 0x00F0)
    # inputs: output bits where config=0, pins where config=1; press pin 4 low
    i2c.SetExpanderInput(2, 4, False)
    r = write_read(0x22, [0], 2)
    check("exp2 input", r[0] | (r[1] << 8), (0x1840 & ~0xF0) | (0xFFEF & 0xF0))
    r = write_read(0x22, [6], 2)
    check("exp2 cfg readback", r[0] | (r[1] << 8), 0x00F0)
    # row 0 variant bits 6-7 read 0 (variant A 2)
    r = write_read(0x26, [0], 2)
    check("exp0 bits 6-7", (r[0] >> 6) & 3, 0)
    # absent address NACKs
    check("0x3F nack", int(write(0x3F, [0])), 0)
    # EEPROM 0x54: erased, then a written byte reads back
    r = write_read(0x54, [0x00, 0x00], 2)
    check("eeprom erased", r[0] | (r[1] << 8), 0xFFFF)
    i2c.Eeprom.Data[0x1001] = 0x5A
    r = write_read(0x54, [0x10, 0x01], 1)
    check("eeprom 0x1001", r[0], 0x5A)
    # stubs: MPU WHO_AM_I, FM id, Si5351 address-only probe, codec write
    check("mpu who_am_i", write_read(0x68, [0x75], 1)[0], 0x68)
    check("fm id high", write_read(0x11, [0x00], 2)[0], 0x58)
    check("si5351 ready", int(write(0x60, [])), 1)
    check("codec write", int(write(0x1A, [0x1E, 0x00])), 1)
    check("sda idle high", sda_read(), 1)

    # keys: MODE is (drive line 1 PH6, read line 0 PD13); drive PH6 low as km_drive_low does
    keys = monitor.Machine["sysbus.keys"]
    GD = 0x58020C00
    keys.Press("MODE")
    bus.WriteDoubleWord(GH + BSRR, 1 << (6 + 16))
    bus.WriteDoubleWord(GH + MODER, (bus.ReadDoubleWord(GH + MODER) & ~(3 << 12)) | (1 << 12))
    check("MODE pressed: PD13", (bus.ReadDoubleWord(GD + IDR) >> 13) & 1, 0)
    bus.WriteDoubleWord(GH + MODER, bus.ReadDoubleWord(GH + MODER) & ~(3 << 12))
    check("line released: PD13", (bus.ReadDoubleWord(GD + IDR) >> 13) & 1, 1)
    keys.Release("MODE")
    check("BAND up: PB2", (bus.ReadDoubleWord(0x58020400 + IDR) >> 2) & 1, 1)

    print("SELFTEST " + ("PASS" if not fails else "FAIL " + ", ".join(fails)))
