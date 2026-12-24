// SPDX-License-Identifier: GPL-3.0-or-later
// The emulated front panel over HTTP: screen, keys, knob. Loopback only; emu.py serves the page.
//   GET /frame       320x240 RGB565, little-endian
//   GET /stat        emulated seconds, key scans so far
//   GET /restart     the firmware's own restart, for check.py; RAM and the chips around the processor keep what they hold
//   GET /key?MENU=1  press (1) or release (0);  GET /turn?3  knob detents, + is clockwise
using System;
using System.IO;
using System.Net;
using System.Net.Sockets;
using System.Text;
using System.Threading;
using Antmicro.Renode.Core;
using Antmicro.Renode.Peripherals.Bus;
using Antmicro.Renode.Peripherals.Video;
using Antmicro.Renode.Time;

namespace Antmicro.Renode.Peripherals.Miscellaneous
{
    public class Pmr171Web : IDoubleWordPeripheral, IDisposable
    {
        public Pmr171Web(IMachine machine, PMR171_ST7789V lcd, Pmr171Keys keys)
        {
            this.machine = machine;
            this.lcd = lcd;
            this.keys = keys;
        }

        public void Start(int port)
        {
            listener = new TcpListener(IPAddress.Loopback, port);
            listener.Start();
            new Thread(Accept) { IsBackground = true, Name = "pmr171-web" }.Start();
        }

        public void Dispose() { listener?.Stop(); }
        public void Reset() { }
        public uint ReadDoubleWord(long offset) => 0;
        public void WriteDoubleWord(long offset, uint value) { }

        private void Accept()
        {
            while(true)
            {
                TcpClient c;
                try { c = listener.AcceptTcpClient(); }
                catch(Exception) { return; }   // stopped
                ThreadPool.QueueUserWorkItem(_ =>
                {
                    try { using(c) { Serve(c); } }
                    catch(IOException) { }     // the browser went away
                });
            }
        }

        private void Serve(TcpClient c)
        {
            c.NoDelay = true;
            using(var s = c.GetStream())
            using(var r = new StreamReader(s, Encoding.ASCII))
            {
                string line;
                while(!string.IsNullOrEmpty(line = r.ReadLine()))
                {
                    var target = line.Split(' ');
                    while(!string.IsNullOrEmpty(r.ReadLine())) { }
                    var status = "200 OK";
                    var body = new byte[0];
                    try
                    {
                        var parts = Uri.UnescapeDataString(target[1]).Split(new[] { '?' }, 2);
                        var arg = parts.Length > 1 ? parts[1] : "";
                        switch(parts[0])
                        {
                        case "/frame": body = lcd.Frame565(); break;
                        case "/turn":
                            var detents = Math.Max(-50, Math.Min(50, int.Parse(arg)));
                            OnRadio(() => keys.Turn(detents));
                            break;
                        case "/key":
                            var at = arg.LastIndexOf('=');
                            var name = arg.Substring(0, at);
                            if(!keys.Has(name)) { throw new ArgumentException($"no key {name}; keys: {keys.Keys}"); }
                            if(arg.Substring(at + 1) == "1") { OnRadio(() => keys.Press(name)); }
                            else { OnRadio(() => keys.ReleaseWhenSeen(name)); }
                            break;
                        case "/restart": OnRadio(() => machine.SystemBus.WriteDoubleWord(0xE000ED0C, 0x05FA0004)); break;   // SYSRESETREQ, as the firmware does it
                        case "/stat": body = Encoding.ASCII.GetBytes($"{machine.ElapsedVirtualTime.TimeElapsed.TotalSeconds:F3} {keys.Scans}"); break;
                        default: status = "404 Not Found"; break;
                        }
                    }
                    catch(Exception e)
                    {
                        status = "400 Bad Request";
                        body = Encoding.UTF8.GetBytes(e.Message);
                    }
                    var head = Encoding.ASCII.GetBytes($"HTTP/1.1 {status}\r\nContent-Length: {body.Length}\r\nCache-Control: no-store\r\n\r\n");
                    s.Write(head, 0, head.Length);
                    s.Write(body, 0, body.Length);
                }
            }
        }

        // in the emulated radio's own time, between two slices of the CPU (see Pmr171Keys)
        private void OnRadio(Action a) { machine.ScheduleAction(TimeInterval.Empty, _ => a()); }

        private readonly IMachine machine;
        private TcpListener listener;
        private readonly PMR171_ST7789V lcd;
        private readonly Pmr171Keys keys;
    }
}
