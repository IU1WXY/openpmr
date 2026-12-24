// SPDX-License-Identifier: GPL-3.0-or-later
// PMR-171 emulation: the bit-banged I2C bus on PH7 (SCL) / PH8 (SDA) and the chips on it.
//
// The bus is decoded from pin edges only (no timing): it hooks the GPIO port's
// Connections[7]/[8] state changes, so the firmware's delay loop length does not matter.
//
// Slave drive of SDA: STM32_GPIOPort ignores OTYPER (open drain is not modelled) and,
// for a pin in output mode, OnGPIO only stores the external level; IDR returns the
// output latch. So an external pull cannot reach IDR while PH8 is an (open-drain) output,
// which is how OpenPMR reads it. Two paths, both used:
//   - SdaLine (a GPIO into gpioPortH pin 8): drives the pin when the MCU has it as input;
//     also models the pull-up (idles high).
//   - a sysbus read hook on the port that clears IDR bit 8 while a slave pulls SDA low
//     (the open-drain output case).
//
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using Antmicro.Renode.Core;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals.Bus;
using Antmicro.Renode.Peripherals.GPIOPort;

namespace Antmicro.Renode.Peripherals.Miscellaneous
{
    public interface ISoftI2CDevice
    {
        bool Start(bool read);    // addressed; return true to ACK
        bool Write(byte b);       // byte from master; return true to ACK
        byte Read();              // byte to master
        void Stop();              // STOP or repeated START
    }

    // a 4-byte dummy region on sysbus only so the monitor can name it (reads 0)
    public class SoftI2CBus : IDoubleWordPeripheral
    {
        public SoftI2CBus(IMachine machine, STM32_GPIOPort port, int sclPin = 7, int sdaPin = 8)
        {
            this.port = port;
            this.sdaPin = sdaPin;
            SdaLine = new GPIO();
            SdaLine.Connect(port, sdaPin);
            SdaLine.Set(true);                                      // pull-up
            ((IGPIOWithHooks)port.Connections[sclPin]).AddStateChangedHook(OnScl);
            ((IGPIOWithHooks)port.Connections[sdaPin]).AddStateChangedHook(OnSda);
            scl = port.Connections[sclPin].IsSet;
            sda = port.Connections[sdaPin].IsSet;
            machine.GetSystemBus(port).SetHookAfterPeripheralRead<uint>(port,
                (v, off) => (off == IdrOffset && pull) ? v & ~(1u << sdaPin) : v);

            // the board (firmware/expander/expander.c:17-42, rows 0-7)
            for(var row = 0; row < ExpanderAddr.Length; row++)
            {
                Expanders[row] = new PCA9555(row == 0 ? (ushort)0xFF3F : (ushort)0xFFFF); // row 0 bits 6-7 = 0: variant A 2
                devices[ExpanderAddr[row]] = Expanders[row];
            }
            devices[0x54] = Eeprom = new Eeprom24xx(0x10000);
            devices[0x60] = new RegStub("Si5351");
            devices[0x1A] = new RegStub("WM8731");
            devices[0x11] = new RDA5807();
            var mpu = new RegStub("MPU-6050");
            mpu.Regs[0x75] = 0x68;                                  // WHO_AM_I: MPU-6050 class
            devices[0x68] = mpu;
        }

        public uint ReadDoubleWord(long offset) => 0;
        public void WriteDoubleWord(long offset, uint value) { }

        public void Reset()
        {
            mode = Mode.Idle;
            Drive(false);
        }

        public GPIO SdaLine { get; }
        public PCA9555[] Expanders { get; } = new PCA9555[8];
        public Eeprom24xx Eeprom { get; }
        public bool Trace { get; set; }

        // ---- monitor helpers ----
        public void SetExpanderInputs(int row, int pins) { Expanders[row].ExternalPins = (ushort)pins; }
        public void SetExpanderInput(int row, int bit, bool high)
        {
            var e = Expanders[row];
            e.ExternalPins = (ushort)(high ? e.ExternalPins | (1 << bit) : e.ExternalPins & ~(1 << bit));
        }
        public ushort GetExpanderOutput(int row) => Expanders[row].Output;
        public string ExpanderDump()
        {
            var sb = new StringBuilder();
            for(var r = 0; r < Expanders.Length; r++)
            {
                var e = Expanders[r];
                sb.AppendFormat("exp{0} @0x{1:X2}: out 0x{2:X4} cfg 0x{3:X4} pol 0x{4:X4} in 0x{5:X4} writes {6}\n",
                    r, ExpanderAddr[r], e.Output, e.Config, e.Polarity, e.Input, e.Writes);
            }
            return sb.ToString();
        }
        public void LoadEeprom(string path) { Eeprom.Load(path); }
        public string Stats() => string.Join(" ", counts.Select(kv => $"0x{kv.Key:X2}:{kv.Value}"));

        // ---- bus decoder ----
        private void OnScl(bool v)
        {
            if(v == scl) return;
            scl = v;
            if(v) SclRise(); else SclFall();
        }

        private void OnSda(bool v)
        {
            if(v == sda) return;
            sda = v;
            if(!scl) return;
            if(!v)                                                  // START / repeated START
            {
                if(mode != Mode.Idle && current != null) current.Stop();
                current = null;
                mode = Mode.RecvAddr;
                bit = 0; shift = 0;
                Drive(false);
            }
            else if(mode != Mode.Idle)                              // STOP
            {
                if(current != null) current.Stop();
                if(Trace) this.Log(LogLevel.Info, "STOP");
                current = null;
                mode = Mode.Idle;
                Drive(false);
            }
        }

        private void SclRise()
        {
            if(mode == Mode.Idle || mode == Mode.Ignore) return;
            if(bit < 8)
            {
                if(mode != Mode.Send) shift = (shift << 1) | (sda ? 1 : 0);
                bit++;
            }
            else if(bit == 8)
            {
                if(mode == Mode.Send) masterAck = !sda;
                bit = 9;
            }
        }

        private void SclFall()
        {
            if(mode == Mode.Idle || mode == Mode.Ignore) return;
            if(bit == 8)
            {
                if(mode == Mode.Send) { Drive(false); return; }     // master's ACK slot
                var b = (byte)shift;
                bool ack;
                if(mode == Mode.RecvAddr)
                {
                    var addr = b >> 1;
                    read = (b & 1) != 0;
                    devices.TryGetValue(addr, out current);
                    ack = current != null && current.Start(read);
                    counts[addr] = (counts.TryGetValue(addr, out var n) ? n : 0) + 1;
                    if(Trace) this.Log(LogLevel.Info, "addr 0x{0:X2} {1} {2}", addr, read ? "R" : "W", ack ? "ACK" : "NACK");
                    if(!ack) current = null;
                }
                else
                {
                    ack = current.Write(b);
                    if(Trace) this.Log(LogLevel.Info, "  w 0x{0:X2}", b);
                }
                if(!ack) { mode = Mode.Ignore; return; }
                Drive(true);
                next = (mode == Mode.RecvAddr && read) ? Mode.Send : Mode.RecvData;
                return;
            }
            if(bit == 9)
            {
                Drive(false);
                bit = 0; shift = 0;
                if(mode == Mode.Send)
                {
                    if(!masterAck) { mode = Mode.Ignore; return; }  // master NACK: wait for STOP
                }
                else
                {
                    mode = next;
                }
                if(mode == Mode.Send)
                {
                    outByte = current.Read();
                    if(Trace) this.Log(LogLevel.Info, "  r 0x{0:X2}", outByte);
                    Drive((outByte & 0x80) == 0);
                }
                return;
            }
            if(mode == Mode.Send && bit >= 1 && bit < 8)
            {
                Drive(((outByte >> (7 - bit)) & 1) == 0);
            }
        }

        private void Drive(bool low)
        {
            pull = low;
            SdaLine.Set(!low);
        }

        private readonly STM32_GPIOPort port;
        private readonly int sdaPin;
        private readonly Dictionary<int, ISoftI2CDevice> devices = new Dictionary<int, ISoftI2CDevice>();
        private readonly Dictionary<int, int> counts = new Dictionary<int, int>();
        private bool scl, sda, pull, read, masterAck;
        private int bit, shift;
        private byte outByte;
        private Mode mode, next;
        private ISoftI2CDevice current;

        private const long IdrOffset = 0x10;
        public static readonly int[] ExpanderAddr = { 0x26, 0x25, 0x22, 0x23, 0x24, 0x20, 0x21, 0x27 };

        private enum Mode { Idle, RecvAddr, RecvData, Send, Ignore }
    }

    // 16-bit expander, PCA9555/TCA9555 register map; pointer toggles within a register pair.
    public class PCA9555 : ISoftI2CDevice
    {
        public PCA9555(ushort externalPins) { ExternalPins = externalPins; }

        public ushort Output = 0xFFFF, Polarity = 0, Config = 0xFFFF;
        public ushort ExternalPins;                                  // level on pins set as inputs
        public int Writes;
        public ushort Input => (ushort)(((Output & ~Config) | (ExternalPins & Config)) ^ (Polarity & Config));

        public bool Start(bool read) { first = !read; return true; }

        public bool Write(byte b)
        {
            if(first) { ptr = b & 7; first = false; return true; }
            ref var reg = ref Output;
            switch(ptr >> 1)
            {
                case 1: reg = ref Output; break;
                case 2: reg = ref Polarity; break;
                case 3: reg = ref Config; break;
                default: Advance(); return true;                    // input port: read only
            }
            reg = (ptr & 1) == 0 ? (ushort)((reg & 0xFF00) | b) : (ushort)((reg & 0x00FF) | (b << 8));
            Writes++;
            Advance();
            return true;
        }

        public byte Read()
        {
            ushort v;
            switch(ptr >> 1)
            {
                case 0: v = Input; break;
                case 1: v = Output; break;
                case 2: v = Polarity; break;
                default: v = Config; break;
            }
            var b = (byte)((ptr & 1) == 0 ? v : v >> 8);
            Advance();
            return b;
        }

        public void Stop() { }

        private void Advance() { ptr ^= 1; }
        private int ptr;
        private bool first;
    }

    // 24xx serial EEPROM, two address bytes; default erased (0xFF).
    public class Eeprom24xx : ISoftI2CDevice
    {
        public Eeprom24xx(int size)
        {
            Data = Enumerable.Repeat((byte)0xFF, size).ToArray();
        }

        public byte[] Data;

        public void Load(string path)
        {
            var f = File.ReadAllBytes(path);
            Array.Copy(f, Data, Math.Min(f.Length, Data.Length));
        }

        public bool Start(bool read) { addrBytes = read ? 2 : 0; return true; }

        public bool Write(byte b)
        {
            if(addrBytes < 2) { addr = ((addr << 8) | b) & (Data.Length - 1); addrBytes++; return true; }
            Data[addr] = b;                                          // Simplified: no page wrap / write cycle
            addr = (addr + 1) & (Data.Length - 1);
            return true;
        }

        public byte Read()
        {
            var b = Data[addr];
            addr = (addr + 1) & (Data.Length - 1);
            return b;
        }

        public void Stop() { }

        private int addr, addrBytes;
    }

    // Generic 8-bit register file with auto-increment: ACKs everything, keeps writes.
    public class RegStub : ISoftI2CDevice
    {
        public RegStub(string name) { Name = name; }
        public string Name;
        public byte[] Regs = new byte[256];
        public bool Start(bool read) { first = !read; return true; }
        public bool Write(byte b)
        {
            if(first) { ptr = b; first = false; } else { Regs[ptr] = b; ptr = (ptr + 1) & 0xFF; }
            return true;
        }
        public byte Read() { var b = Regs[ptr]; ptr = (ptr + 1) & 0xFF; return b; }
        public void Stop() { }
        private int ptr;
        private bool first;
    }

    // RDA5807 random access (7-bit 0x11): 8-bit register number, 16-bit values MSB first.
    public class RDA5807 : ISoftI2CDevice
    {
        public RDA5807()
        {
            Regs[0x00] = 0x5804;                                     // chip id, high byte 0x58 (fmchip.h:22)
            Regs[0x0A] = 0x4000;                                     // STC set: tune/seek complete at once
        }
        public ushort[] Regs = new ushort[256];
        public bool Start(bool read) { first = !read; hi = true; return true; }
        public bool Write(byte b)
        {
            if(first) { ptr = b; first = false; return true; }
            Regs[ptr] = hi ? (ushort)((Regs[ptr] & 0xFF) | (b << 8)) : (ushort)((Regs[ptr] & 0xFF00) | b);
            if(!hi) ptr = (ptr + 1) & 0xFF;
            hi = !hi;
            return true;
        }
        public byte Read()
        {
            var b = (byte)(hi ? Regs[ptr] >> 8 : Regs[ptr]);
            if(!hi) ptr = (ptr + 1) & 0xFF;
            hi = !hi;
            return b;
        }
        public void Stop() { }
        private int ptr;
        private bool first, hi = true;
    }
}
