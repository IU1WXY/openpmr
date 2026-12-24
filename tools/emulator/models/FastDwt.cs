// SPDX-License-Identifier: GPL-3.0-or-later
// DWT cycle counter for PMR-171 emulation. CYCCNT follows virtual time, and every read also moves it
// on by SkipPerRead cycles: OpenPMR's soft-I2C delay (Pmr171I2c_Delay) spins on this register about
// 5 million times a second, which took most of the PC's time and buys nothing here, because the bus
// model works from pin edges.
// Simplified: cycle measurements (CPU load, scope) read high by SkipPerRead per read; 0 turns it off.
using Antmicro.Renode.Core;
using Antmicro.Renode.Peripherals;
using Antmicro.Renode.Peripherals.Bus;

namespace Antmicro.Renode.Peripherals.Miscellaneous
{
    public class FastDwt : IDoubleWordPeripheral, IKnownSize, IHasFrequency
    {
        public FastDwt(IMachine machine) { this.machine = machine; Reset(); }

        public void Reset() { ctrl = 0x40000000; offset = 0; }

        public uint ReadDoubleWord(long register)
        {
            if(register == 0) { return ctrl; }
            if(register != 4) { return 0; }
            offset += SkipPerRead;
            return Now + offset;
        }

        public void WriteDoubleWord(long register, uint value)
        {
            if(register == 0) { ctrl = 0x40000000 | value; }
            else if(register == 4) { offset = value - Now; }
        }

        public uint SkipPerRead { get; set; } = 2000;
        public ulong Frequency { get; set; } = 400000000;
        public long Size => 0x1000;

        private uint Now => (uint)(ulong)(machine.ElapsedVirtualTime.TimeElapsed.TotalSeconds * Frequency);

        private uint ctrl, offset;
        private readonly IMachine machine;
    }
}
