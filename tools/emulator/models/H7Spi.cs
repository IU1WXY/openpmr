// SPDX-License-Identifier: GPL-3.0-or-later
// STM32H7 SPI master (RM0433 ch. 50), enough for the ST HAL and TX DMA.
// Renode 1.17.1's own SPI.STM32H7_SPI never sets RXPLVL/RXWNE in SR, and the HAL's polled
// TransmitReceive waits on exactly those bits, so every byte ran into the 200 ms timeout.
// ponytail: transfers are instant (no bit timing), no slave mode, no CRC, no overrun flag.
using System;
using System.Collections.Generic;
using Antmicro.Renode.Core;
using Antmicro.Renode.Core.Structure;
using Antmicro.Renode.Peripherals.Bus;
using Antmicro.Renode.Peripherals.SPI;

namespace Antmicro.Renode.Peripherals.SPI
{
    public class H7Spi : NullRegistrationPointPeripheralContainer<ISPIPeripheral>, IDoubleWordPeripheral, IWordPeripheral, IBytePeripheral, IKnownSize
    {
        public H7Spi(IMachine machine) : base(machine)
        {
            IRQ = new GPIO();
            Reset();
        }

        public override void Reset()
        {
            lock(sync)
            {
                Array.Clear(regs, 0, regs.Length);
                regs[Cfg1 / 4] = 0x00070007;
                Stop();
                Update();
            }
        }

        public uint ReadDoubleWord(long offset) { return Read(offset, 4); }
        public ushort ReadWord(long offset) { return (ushort)Read(offset, 2); }
        public byte ReadByte(long offset) { return (byte)Read(offset, 1); }
        public void WriteDoubleWord(long offset, uint value) { Write(offset, value, 4); }
        public void WriteWord(long offset, ushort value) { Write(offset, value, 2); }
        public void WriteByte(long offset, byte value) { Write(offset, value, 1); }

        public long Size => 0x400;
        public GPIO IRQ { get; }

        private uint Read(long offset, int width)
        {
            lock(sync)
            {
                if(offset >= RxDr && offset < RxDr + 4)
                {
                    uint v = 0;
                    for(var i = 0; i < width && rx.Count > 0; i++)
                    {
                        v |= (uint)rx.Dequeue() << (8 * i);
                    }
                    Update();
                    return v;
                }
                var word = (offset & ~3L) == Sr ? Status() : (offset < Size ? regs[offset / 4] : 0);
                return word >> (int)(8 * (offset & 3));
            }
        }

        private void Write(long offset, uint value, int width)
        {
            lock(sync)
            {
                if(offset >= TxDr && offset < TxDr + 4)
                {
                    for(var i = 0; i < width; i++)
                    {
                        tx.Enqueue((byte)(value >> (8 * i)));
                    }
                    Pump();
                    Update();
                    return;
                }
                if(width != 4)   // sub-word register write: merge
                {
                    var shift = (int)(8 * (offset & 3));
                    var mask = (width == 1 ? 0xFFu : 0xFFFFu) << shift;
                    value = (regs[offset / 4] & ~mask) | ((value << shift) & mask);
                    offset &= ~3L;
                }
                switch(offset)
                {
                case Sr:
                    break;
                case Ifcr:
                    if((value & Eot) != 0) { eot = false; }
                    break;
                case Cr1:
                    var was = regs[Cr1 / 4];
                    regs[Cr1 / 4] = value;
                    if((value & Spe) == 0)
                    {
                        regs[Cr1 / 4] &= ~CStart;
                        Stop();
                    }
                    else
                    {
                        if((value & CStart) != 0 && (was & CStart) == 0)
                        {
                            sent = 0;
                            eot = false;
                        }
                        Pump();
                    }
                    break;
                default:
                    if(offset < Size) { regs[offset / 4] = value; }
                    break;
                }
                Update();
            }
        }

        private void Pump()
        {
            var bytes = FrameBytes;
            var tsize = regs[Cr2 / 4] & 0xFFFF;
            while((regs[Cr1 / 4] & (Spe | CStart)) == (Spe | CStart) && tx.Count >= bytes)
            {
                var f = new byte[bytes];
                for(var i = 0; i < bytes; i++) { f[i] = tx.Dequeue(); }
                for(var i = bytes - 1; i >= 0; i--)   // most significant byte goes out first
                {
                    f[i] = RegisteredPeripheral == null ? (byte)0xFF : RegisteredPeripheral.Transmit(f[i]);
                }
                if(((regs[Cfg2 / 4] >> 17) & 3) != 1 && rx.Count + bytes <= FifoBytes)   // COMM 1 = transmit only
                {
                    foreach(var b in f) { rx.Enqueue(b); }
                }
                sent++;
                if(tsize != 0 && sent >= tsize)
                {
                    eot = true;
                    regs[Cr1 / 4] &= ~CStart;
                    RegisteredPeripheral?.FinishTransmission();
                }
            }
        }

        private uint Status()
        {
            var tsize = regs[Cr2 / 4] & 0xFFFF;
            var packet = (int)(((regs[Cfg1 / 4] >> 5) & 0xF) + 1) * FrameBytes;
            uint s = 0;
            if(rx.Count >= packet) { s |= 1; }                                        // RXP
            if((regs[Cr1 / 4] & Spe) != 0 && tx.Count + packet <= FifoBytes) { s |= 2; } // TXP
            if((s & 3) == 3) { s |= 4; }                                              // DXP
            if(eot) { s |= Eot; }
            if(tx.Count == 0) { s |= 1u << 12; }                                      // TXC
            if(rx.Count >= 4) { s |= 1u << 15; }                                      // RXWNE
            s |= (uint)Math.Min(3, (rx.Count % 4) / FrameBytes) << 13;                // RXPLVL
            if(tsize > sent) { s |= (tsize - sent) << 16; }                           // CTSIZE
            return s;
        }

        private void Stop()
        {
            tx.Clear();
            rx.Clear();
            sent = 0;
            eot = false;
        }

        private void Update() { IRQ.Set(regs[Ier / 4] != 0 && (Status() & regs[Ier / 4] & 0x3FF) != 0); }

        private int FrameBytes => (int)((regs[Cfg1 / 4] & 0x1F) / 8 + 1);

        private bool eot;
        private uint sent;
        private readonly object sync = new object();
        private readonly uint[] regs = new uint[0x100];
        private readonly Queue<byte> tx = new Queue<byte>();
        private readonly Queue<byte> rx = new Queue<byte>();

        private const long Cr1 = 0x00, Cr2 = 0x04, Cfg1 = 0x08, Cfg2 = 0x0C, Ier = 0x10, Sr = 0x14, Ifcr = 0x18, TxDr = 0x20, RxDr = 0x30;
        private const uint Spe = 1, CStart = 1u << 9, Eot = 8;
        private const int FifoBytes = 16;
    }
}
