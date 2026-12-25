// SPDX-License-Identifier: GPL-3.0-or-later
// STM32H7 DMA1/DMA2 (RM0433 ch. 15). Renode 1.17.1's DMA.STM32DMA never clears EN at the end
// of a transfer and has no half-transfer flag, circular mode or direct EN polling support,
// all of which OpenPMR uses (panel pixel runs; SAI audio buffers).
//
// Circular streams aimed at SAI1/SAI2 are paced by a timer, since Renode has no SAI:
// every half buffer sets HT or TC at the audio rate. SAI2 receive (the IQ stream) is filled with
// noise plus a few carriers so that the spectrum has something to show; SAI1 receive is silence.
// Simplified: memory-to-peripheral runs are instant; no double buffer, no FIFO thresholds.
using System;
using System.Collections.Generic;
using System.Linq;
using Antmicro.Renode.Core;
using Antmicro.Renode.Peripherals.Bus;
using Antmicro.Renode.Peripherals.Timers;
using Antmicro.Renode.Time;

namespace Antmicro.Renode.Peripherals.DMA
{
    public class H7Dma : IDoubleWordPeripheral, IKnownSize, IGPIOReceiver, INumberedGPIOOutput
    {
        public H7Dma(IMachine machine)
        {
            this.machine = machine;
            streams = Enumerable.Range(0, 8).Select(i => new Stream(this, i)).ToArray();
            Connections = streams.ToDictionary(s => s.Id, s => (IGPIO)s.IRQ);
        }

        public void Reset() { foreach(var s in streams) { s.Reset(); } }

        public uint ReadDoubleWord(long offset)
        {
            if(offset < 8)
            {
                uint v = 0;
                for(var i = 0; i < 4; i++) { v |= streams[i + (int)offset].Flags << Shift[i]; }
                return v;
            }
            var n = (int)(offset - 0x10) / 0x18;
            return offset < 0x10 || n > 7 ? 0 : streams[n].Read((int)(offset - 0x10) % 0x18);
        }

        public void WriteDoubleWord(long offset, uint value)
        {
            if(offset >= 8 && offset < 0x10)
            {
                for(var i = 0; i < 4; i++)
                {
                    var s = streams[i + (int)offset - 8];
                    s.Flags &= ~((value >> Shift[i]) & 0x3D);
                    s.Update();
                }
                return;
            }
            var n = (int)(offset - 0x10) / 0x18;
            if(offset >= 0x10 && n <= 7) { streams[n].Write((int)(offset - 0x10) % 0x18, value); }
        }

        public void OnGPIO(int number, bool value)
        {
            if(value && number < 8) { streams[number].Request(); }
        }

        // knobs, from the monitor: "sysbus.dma2 SignalLevel 0" is an empty band
        public int SignalLevel { get; set; } = 1500;
        public int NoiseLevel { get; set; } = 40;
        // audio frames per emulated second; lower it when the PC cannot keep up
        public uint SampleRate { get; set; } = 48000;

        public long HalfBuffers { get; private set; }
        public long Size => 0x400;
        public IReadOnlyDictionary<int, IGPIO> Connections { get; }

        private readonly IMachine machine;
        private readonly Stream[] streams;
        private static readonly int[] Shift = { 0, 6, 16, 22 };

        private class Stream
        {
            public Stream(H7Dma parent, int id)
            {
                this.parent = parent;
                Id = id;
                pace = new LimitTimer(parent.machine.ClockSource, 1000000, parent, "pace" + id, 1000, Direction.Ascending, false, eventEnabled: true, autoUpdate: true);
                pace.LimitReached += Half;
            }

            public void Reset()
            {
                cr = ndtr = par = m0 = m1 = left = Flags = 0;
                fcr = 0x21;
                pace.Enabled = false;
                IRQ.Unset();
            }

            public uint Read(int r)
            {
                switch(r)
                {
                case 0x00: return cr;
                case 0x04: return left;
                case 0x08: return par;
                case 0x0C: return m0;
                case 0x10: return m1;
                default: return fcr;
                }
            }

            public void Write(int r, uint value)
            {
                switch(r)
                {
                case 0x00:
                    var was = cr;
                    cr = value;
                    if((value & 1) == 0) { pace.Enabled = false; }
                    else if((was & 1) == 0) { Start(); }
                    Update();
                    break;
                case 0x04: if((cr & 1) == 0) { ndtr = left = value & 0xFFFF; } break;
                case 0x08: par = value; break;
                case 0x0C: m0 = value; break;
                case 0x10: m1 = value; break;
                default: fcr = value; break;
                }
            }

            public void Update() { IRQ.Set(((Flags & Tc) != 0 && (cr & 0x10) != 0) || ((Flags & Ht) != 0 && (cr & 8) != 0)); }

            // one peripheral request, peripheral-to-memory only
            public void Request()
            {
                if((cr & 1) == 0 || ToPeripheral || Paced || left == 0) { return; }
                Copy(par, m0 + (ndtr - left) * Unit, Unit);
                left--;
                if(left == ndtr / 2) { Flags |= Ht; }
                if(left == 0)
                {
                    Flags |= Tc;
                    if(Circular) { left = ndtr; } else { cr &= ~1u; }
                }
                Update();
            }

            private void Start()
            {
                if(ndtr == 0) { return; }
                left = ndtr;
                if(ToPeripheral && !Circular && Unit == 1 && (cr & 0x600) == 0x400)   // panel pixel run
                {
                    var target = parent.machine.SystemBus.WhatPeripheralIsAt(par) as IBytePeripheral;
                    if(target != null)
                    {
                        foreach(var b in parent.machine.SystemBus.ReadBytes(m0, (int)ndtr)) { target.WriteByte(par & 0x3FF, b); }
                        Done();
                        return;
                    }
                }
                if(Paced)
                {
                    second = false;
                    pace.Value = 0;
                    pace.Limit = Math.Max(1, (ulong)ndtr / 2 * 1000000 / (parent.SampleRate * 2));   // stereo
                    pace.Enabled = true;
                    return;
                }
                if(!ToPeripheral && ((cr >> 6) & 3) == 0) { return; }   // waits for requests
                if(Circular) { return; }                               // nothing on this board: not modelled
                for(uint i = 0; i < ndtr; i++)
                {
                    var p = par + ((cr & 0x200) != 0 ? i * Unit : 0);
                    var m = m0 + ((cr & 0x400) != 0 ? i * Unit : 0);
                    if(ToPeripheral) { Copy(m, p, Unit); } else { Copy(p, m, Unit); }
                }
                Done();
            }

            private void Done()
            {
                left = 0;
                Flags |= Ht | Tc;
                cr &= ~1u;
            }

            private void Half()
            {
                if((cr & 1) == 0) { return; }
                if(!ToPeripheral) { Fill(m0 + (second ? ndtr / 2 * Unit : 0), ndtr / 2); }
                Flags |= second ? Tc : Ht;
                second = !second;
                left = second ? ndtr - ndtr / 2 : ndtr;
                parent.HalfBuffers++;
                Update();
            }

            private void Fill(uint address, uint units)
            {
                var data = new byte[units * Unit];
                if((par & ~0x3FFu) == Sai2)
                {
                    for(uint i = 0; i + 1 < units; i += 2, n++)
                    {
                        double re = 0, im = 0;
                        for(var k = 0; k < Tones.Length; k++)
                        {
                            var a = 2 * Math.PI * ((n * Tones[k]) % 48000) / 48000;
                            var g = parent.SignalLevel / (double)(1 << k);
                            re += g * Math.Cos(a);
                            im += g * Math.Sin(a);
                        }
                        Put(data, i, re + Noise());
                        Put(data, i + 1, im + Noise());
                    }
                }
                parent.machine.SystemBus.WriteBytes(data, address);
            }

            private void Put(byte[] d, uint i, double v)
            {
                var s = (int)Math.Max(-32768, Math.Min(32767, v));
                var at = i * Unit;
                if(Unit == 4) { d[at + 2] = (byte)s; d[at + 3] = (byte)(s >> 8); }
                else { d[at] = (byte)s; d[at + 1] = (byte)(s >> 8); }
            }

            private double Noise() { return parent.NoiseLevel * (random.NextDouble() + random.NextDouble() - 1); }

            private void Copy(uint from, uint to, uint width)
            {
                var bus = parent.machine.SystemBus;
                switch(width)
                {
                case 1: bus.WriteByte(to, bus.ReadByte(from)); break;
                case 2: bus.WriteWord(to, bus.ReadWord(from)); break;
                default: bus.WriteDoubleWord(to, bus.ReadDoubleWord(from)); break;
                }
            }

            public int Id { get; }
            public uint Flags;
            public GPIO IRQ { get; } = new GPIO();

            private uint Unit => 1u << (int)Math.Min(2, (cr >> 11) & 3);
            private bool ToPeripheral => ((cr >> 6) & 3) == 1;
            private bool Circular => (cr & 0x100) != 0;
            private bool Paced => Circular && ((par & ~0x3FFu) == Sai1 || (par & ~0x3FFu) == Sai2);

            private uint cr, ndtr, left, par, m0, m1, fcr = 0x21;
            private bool second;
            private long n;
            private readonly LimitTimer pace;
            private readonly H7Dma parent;
            private readonly Random random = new Random(171);

            private const uint Ht = 0x10, Tc = 0x20, Sai1 = 0x40015800, Sai2 = 0x40015C00;
            private static readonly long[] Tones = { 3000, 41000, 11000 };   // Hz from the centre; 41000 is -7000
        }
    }
}
