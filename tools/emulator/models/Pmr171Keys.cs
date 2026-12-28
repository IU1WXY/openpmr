// SPDX-License-Identifier: GPL-3.0-or-later
// PMR-171 emulation: front-panel keys and the tuning knob. None of them is on the I2C
// expanders; all are GPIO (OpenPMR drivers/pmr171/pmr171_keys_glue.c:36-90, firmware/keys/keys_map.c):
//   - a 6-line diode matrix, lines 0 PD13, 1 PH6, 2 PB4, 3 PB3, 4 PE5, 5 PE4; all inputs with
//     pull-up, the scan turns one line into an output driven low and reads the others;
//     a key is an ordered pair (driven, read);
//   - direct keys, low when pressed: PC8 POWER, PB2 BAND, PG9 KNOB (encoder push);
//   - encoder A PD4, B PD5, rest A=1 B=1, polled at 1 kHz; clockwise AB 11,10,00,01,11.
// Renode does not model pull-ups (an input reads 0 unless driven), so this model also
// holds every one of these lines high. Without it PC8 reads "power key held" and PB2
// "BAND held" at boot.
//
using System;
using System.Collections.Generic;
using System.Linq;
using Antmicro.Renode.Core;
using Antmicro.Renode.Exceptions;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals.Bus;
using Antmicro.Renode.Peripherals.GPIOPort;
using Antmicro.Renode.Time;

namespace Antmicro.Renode.Peripherals.Miscellaneous
{
    // Moving a pin takes the GPIO ports' locks, and the firmware's own pin writes come back into Scan with
    // those locks held. A scheduled action (Pmr171Web calls through machine.ScheduleAction) can still run
    // beside the CPU, so "sync" guards the key lists. Never move a pin while holding it: that deadlocks.
    // The 4-byte region on sysbus is a dummy, only there so the monitor can name it (reads 0).
    public class Pmr171Keys : IDoubleWordPeripheral
    {
        public Pmr171Keys(IMachine machine, STM32_GPIOPort gpioB, STM32_GPIOPort gpioC, STM32_GPIOPort gpioD,
                          STM32_GPIOPort gpioE, STM32_GPIOPort gpioG, STM32_GPIOPort gpioH)
        {
            this.machine = machine;
            lines = new[] { (gpioD, 13), (gpioH, 6), (gpioB, 4), (gpioB, 3), (gpioE, 5), (gpioE, 4) };
            direct = new Dictionary<string, (STM32_GPIOPort, int)>
            {
                ["POWER"] = (gpioC, 8), ["BAND"] = (gpioB, 2), ["KNOB"] = (gpioG, 9),
            };
            encA = (gpioD, 4);
            encB = (gpioD, 5);
            // stm32h7.repl wires these pins' levels into timer inputs (CombinedInput) whatever the
            // AF setting; on this board they are plain GPIO, and a level change reaching a timer the
            // firmware left in encoder mode throws in STM32_Timer.HandleEncoderMode (Renode 1.17.1).
            // Keep only the EXTI path.
            foreach(var (p, n) in lines.Concat(direct.Values).Concat(new[] { encA, encB }))
            {
                var gpio = (GPIO)p.Connections[n];
                foreach(var e in gpio.Endpoints.Where(e => e.Receiver is CombinedInput).ToList())
                {
                    gpio.Disconnect(e);
                }
            }
            foreach(var (p, n) in lines)
            {
                ((IGPIOWithHooks)p.Connections[n]).AddStateChangedHook(_ => Scan());
            }
            Reset();
        }

        public uint ReadDoubleWord(long offset) => 0;
        public void WriteDoubleWord(long offset, uint value) { }

        public void Reset()
        {
            lock(sync) { pressed.Clear(); releasing.Clear(); }
            foreach(var (p, n) in direct.Values) p.OnGPIO(n, true);
            encState = 0;
            SetEncoder();
            Scan();
        }

        public string Keys => string.Join(" ", Matrix.Keys.Concat(direct.Keys));

        public bool Has(string name) => Matrix.ContainsKey(name) || direct.ContainsKey(name);

        public void Press(string name) { Set(name, true); }
        public void Release(string name) { Set(name, false); }

        // Release once the firmware has scanned the keys often enough to take the press (its debounce needs
        // a few scans, and a busy screen makes scans rare), so that a quick click is never lost.
        public void ReleaseWhenSeen(string name)
        {
            lock(sync)
            {
                if(pressedAt.TryGetValue(name, out var at) && Scans - at < ScansToTake)
                {
                    releasing.Add(name);
                    return;
                }
            }
            Release(name);
        }

        // whole passes of the key scan so far
        public long Scans { get; private set; }

        // detents > 0 clockwise; each of the 4 states of a detent held msPerState of virtual time.
        // Calls add up, so quick wheel moves queue instead of overlapping (the firmware polls at 1 kHz).
        public void Turn(int detents, int msPerState = 5)
        {
            steps += 4 * detents;
            if(!turning && steps != 0) ScheduleStep(msPerState);
        }

        private void ScheduleStep(int ms)
        {
            turning = true;
            machine.ScheduleAction(TimeInterval.FromMilliseconds((ulong)ms), _ =>
            {
                turning = false;
                if(steps == 0) return;   // turned back meanwhile
                var dir = Math.Sign(steps);
                steps -= dir;
                encState = (encState + dir) & 3;
                SetEncoder();
                if(steps != 0) ScheduleStep(ms);
            });
        }

        private void Set(string name, bool down)
        {
            if(!Has(name))
            {
                throw new RecoverableException($"no key {name}; keys: {Keys}");
            }
            var isDirect = direct.TryGetValue(name, out var d);
            lock(sync)
            {
                releasing.Remove(name);
                if(down) pressedAt[name] = Scans;
                if(!isDirect) { if(down) pressed.Add(name); else pressed.Remove(name); }
            }
            if(isDirect) d.Item1.OnGPIO(d.Item2, !down); else Scan();
        }

        // clockwise sequence AB 11,10,00,01 (B falls first)
        private void SetEncoder()
        {
            var (a, b) = EncSeq[encState];
            encA.Item1.OnGPIO(encA.Item2, a);
            encB.Item1.OnGPIO(encB.Item2, b);
        }

        // a read line is low when a pressed key joins it to a line the MCU drives low
        private void Scan()
        {
            if(scanning) return;
            scanning = true;
            var driven = lines.Select(l => IsDrivenLow(l.Item1, l.Item2)).ToArray();
            if(driven[0] && !firstDriven) Scans++;
            var newPass = driven[0] && !firstDriven;
            firstDriven = driven[0];
            string[] held, due;
            lock(sync)
            {
                due = newPass ? releasing.Where(k => Scans - pressedAt[k] >= ScansToTake).ToArray() : new string[0];
                releasing.ExceptWith(due);
                pressed.ExceptWith(due);
                held = pressed.ToArray();
            }
            for(var r = 0; r < lines.Length; r++)
            {
                var low = held.Any(k => Matrix[k].read == r && driven[Matrix[k].drive]);
                lines[r].Item1.OnGPIO(lines[r].Item2, !low);
            }
            scanning = false;
            foreach(var k in due.Where(direct.ContainsKey)) direct[k].Item1.OnGPIO(direct[k].Item2, true);
        }

        private static bool IsDrivenLow(STM32_GPIOPort p, int n)
        {
            var moder = p.ReadDoubleWord(0x00);
            var odr = p.ReadDoubleWord(0x14);
            return ((moder >> (2 * n)) & 3) == 1 && ((odr >> n) & 1) == 0;
        }

        // firmware/keys/keys_map.c:16-26 (driven line, read line); C11/C14 unnamed there
        public static readonly Dictionary<string, (int drive, int read)> Matrix = new Dictionary<string, (int, int)>
        {
            ["PTT"] = (0, 1), ["7"] = (0, 2), ["4"] = (0, 3), ["1"] = (0, 4), ["."] = (0, 5),
            ["MODE"] = (1, 0), ["0"] = (1, 2), ["8"] = (1, 3), ["5"] = (1, 4), ["2"] = (1, 5),
            ["RF"] = (2, 0), ["9"] = (2, 1), ["6"] = (2, 3), ["3"] = (2, 4), ["SPLIT"] = (2, 5),
            ["BW"] = (3, 0), ["A/B"] = (3, 1), ["LEFT"] = (3, 2), ["AF"] = (3, 4), ["DSP"] = (3, 5),
            ["DOWN"] = (4, 1), ["RIGHT"] = (4, 2), ["UP"] = (4, 3), ["PA"] = (4, 5),
            ["C11"] = (5, 1), ["MENU"] = (5, 2), ["C14"] = (5, 3), ["R/X"] = (5, 4),
        };

        private static readonly (bool, bool)[] EncSeq = { (true, true), (true, false), (false, false), (false, true) };

        private readonly IMachine machine;
        private readonly (STM32_GPIOPort, int)[] lines;
        private readonly Dictionary<string, (STM32_GPIOPort, int)> direct;
        private readonly (STM32_GPIOPort, int) encA, encB;
        private readonly object sync = new object();
        private readonly HashSet<string> pressed = new HashSet<string>();
        private int encState;
        private int steps;
        private bool turning, scanning, firstDriven;
        private readonly HashSet<string> releasing = new HashSet<string>();
        private readonly Dictionary<string, long> pressedAt = new Dictionary<string, long>();
        private const int ScansToTake = 5;
    }
}
