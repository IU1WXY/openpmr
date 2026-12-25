// SPDX-License-Identifier: GPL-3.0-or-later
// PMR-171 front panel: ST7789V, 320x240 landscape, RGB565, on SPI2 (8-bit frames, mode 0).
// The command decoding is a port of OpenPMR tools/panelsim/check.py (class Panel), so a frame
// here and panelsim's PNG of the same byte stream are the same pixels.
//
// GPIO inputs: 0 = D/C (PI8, high = data), 1 = CS (PD7, active low), 2 = backlight (PD2).
using System;
using System.IO;
using System.IO.Compression;
using Antmicro.Renode.Backends.Display;
using Antmicro.Renode.Core;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals.SPI;

namespace Antmicro.Renode.Peripherals.Video
{
    public class PMR171_ST7789V : AutoRepaintingVideo, ISPIPeripheral, IGPIOReceiver
    {
        public PMR171_ST7789V(IMachine machine) : base(machine)
        {
            Reconfigure(W, H, PixelFormat.RGB565);
            Reset();
        }

        public override void Reset()
        {
            lock(sync)
            {
                for(var i = 0; i < frame.Length; i++)
                {
                    frame[i] = -1;
                }
                InitState();
                backlight = false;
                win = (0, W - 1, 0, H - 1);
                cmd = -1;
                half = -1;
                px = py = 0;
                empty = false;
                dataSelected = true;   // D/C idles high on this board
                selected = true;       // an unwired CS counts as selected
                Errors = 0;
                BytesIgnored = 0;
            }
        }

        // 0: D/C, 1: CS (active low), 2: backlight
        public void OnGPIO(int number, bool value)
        {
            lock(sync)
            {
                switch(number)
                {
                case 0: dataSelected = value; break;
                case 1:
                    if(value && !selected && half >= 0)
                    {
                        Err("select rose inside a pixel");
                    }
                    selected = !value;
                    break;
                case 2: backlight = value; break;
                }
            }
        }

        public byte Transmit(byte b)
        {
            lock(sync)
            {
                if(!selected)
                {
                    BytesIgnored++;   // another SPI2 device's byte (BK4819, NOR flash, PD6)
                    return 0;
                }
                if(dataSelected)
                {
                    Data(b);
                }
                else
                {
                    Command(b);
                }
            }
            return 0;   // the panel is never read; SPI2's other chips are not modelled
        }

        public void FinishTransmission()
        {
        }

        public bool DisplayOn => on;
        public bool Asleep => sleep;
        public bool Inverted => inverted;
        public bool Backlight => backlight;
        public byte? Madctl => madctl;
        public byte? Colmod => colmod;
        public int Errors { get; private set; }
        public long BytesIgnored { get; private set; }

        // the frame as panelsim's png() writes it: inversion applied as the panel shows it, unwritten pixels magenta
        public void SavePng(string path)
        {
            var rows = new byte[H * (1 + W * 3)];
            lock(sync)
            {
                var k = 0;
                for(var y = 0; y < H; y++)
                {
                    rows[k++] = 0;
                    for(var x = 0; x < W; x++)
                    {
                        var v = frame[y * W + x];
                        if(v < 0)
                        {
                            rows[k++] = 0xFF; rows[k++] = 0; rows[k++] = 0xFF;
                            continue;
                        }
                        if(!inverted)
                        {
                            v ^= 0xFFFF;   // this panel shows true colours with inversion on
                        }
                        int r = (v >> 11) & 0x1F, g = (v >> 5) & 0x3F, bl = v & 0x1F;
                        rows[k++] = (byte)((r << 3) | (r >> 2));
                        rows[k++] = (byte)((g << 2) | (g >> 4));
                        rows[k++] = (byte)((bl << 3) | (bl >> 2));
                    }
                }
            }
            WritePng(path, rows);
        }

        // the same picture as raw RGB565, for the web panel
        public byte[] Frame565()
        {
            lock(sync)
            {
                Repaint();
                return (byte[])buffer.Clone();
            }
        }

        private static void WritePng(string path, byte[] rows)
        {
            var ihdr = new byte[13];
            BE(ihdr, 0, W); BE(ihdr, 4, H);
            ihdr[8] = 8; ihdr[9] = 2;   // 8-bit RGB
            byte[] idat;
            using(var ms = new MemoryStream())
            {
                using(var z = new ZLibStream(ms, CompressionLevel.Optimal, true))
                {
                    z.Write(rows, 0, rows.Length);
                }
                idat = ms.ToArray();
            }
            using(var f = File.Create(path))
            {
                f.Write(new byte[] { 0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A }, 0, 8);
                Chunk(f, "IHDR", ihdr);
                Chunk(f, "IDAT", idat);
                Chunk(f, "IEND", new byte[0]);
            }
        }

        protected override void Repaint()
        {
            lock(sync)
            {
                // Simplified: backlight not applied, PD2 is PWM-dimmed from the audio interrupt and would flicker
                var dark = sleep || !on;
                for(var i = 0; i < frame.Length; i++)
                {
                    var v = frame[i];
                    var o = (v < 0 || dark) ? 0 : (inverted ? v : v ^ 0xFFFF);
                    buffer[2 * i] = (byte)o;          // Renode's RGB565: little-endian words
                    buffer[2 * i + 1] = (byte)(o >> 8);
                }
            }
        }

        private void Command(byte c)
        {
            half = -1;
            if(Array.IndexOf(ParamCmds, c) < 0 && Array.IndexOf(PlainCmds, c) < 0)
            {
                Err($"unknown command 0x{c:X2}");
            }
            if(c == 0x00)   // NOP: ends a memory write, nothing else
            {
                cmd = -1;
                return;
            }
            cmd = c;
            nparams = 0;
            switch(c)
            {
            case 0x01: InitState(); break;
            case 0x11: sleep = false; break;
            case 0x10: sleep = true; break;
            case 0x28: on = false; break;
            case 0x29: on = true; break;
            case 0x20: inverted = false; break;
            case 0x21: inverted = true; break;
            case 0x2C:
                var (xs, xe, ys, ye) = win;
                if(madctl != 0x60 || colmod != 0x05)
                {
                    Err($"memory write with MADCTL {madctl} COLMOD {colmod}: only 0x60 and 0x05 modelled");
                }
                if(sleep)
                {
                    Err("memory write while asleep");
                }
                if(!(xe < W && ye < H))
                {
                    Err($"window {win} outside the frame");
                }
                empty = xe < xs || ye < ys;   // harmless until a pixel is sent
                px = xs;
                py = ys;
                break;
            }
        }

        private void Data(byte b)
        {
            if(cmd == 0x2C)
            {
                if(half < 0)
                {
                    half = b;
                    return;
                }
                var pix = (half << 8) | b;
                half = -1;
                var (xs, xe, ys, ye) = win;
                if(empty)
                {
                    Err($"pixel sent into the empty window {win}");
                    return;
                }
                if(py > ye)
                {
                    Err($"pixel past the end of window {win}");
                    return;
                }
                if(px >= 0 && px < W && py >= 0 && py < H)
                {
                    frame[py * W + px] = pix;
                }
                else
                {
                    Err($"pixel at {px},{py} outside the frame");
                }
                if(px < xe)
                {
                    px++;
                }
                else
                {
                    px = xs;
                    py++;
                }
            }
            else if(cmd >= 0 && Array.IndexOf(ParamCmds, (byte)cmd) >= 0)
            {
                if(nparams < param.Length)
                {
                    param[nparams] = b;
                }
                nparams++;
                if(cmd == 0x36 && nparams == 1)
                {
                    madctl = b;
                }
                else if(cmd == 0x3A && nparams == 1)
                {
                    colmod = b;
                }
                else if((cmd == 0x2A || cmd == 0x2B) && nparams == 4)
                {
                    int a = (param[0] << 8) | param[1], e = (param[2] << 8) | param[3];
                    win = cmd == 0x2A ? (a, e, win.ys, win.ye) : (win.xs, win.xe, a, e);
                }
            }
            else
            {
                Err($"data byte 0x{b:X2} after command {cmd}");
            }
        }

        private void InitState()
        {
            madctl = colmod = null;
            sleep = true;
            on = false;
            inverted = false;
        }

        private void Err(string msg)
        {
            Errors++;
            if(Errors <= 20)
            {
                this.Log(LogLevel.Warning, msg);
            }
        }

        private static void BE(byte[] a, int o, int v)
        {
            a[o] = (byte)(v >> 24); a[o + 1] = (byte)(v >> 16); a[o + 2] = (byte)(v >> 8); a[o + 3] = (byte)v;
        }

        private static void Chunk(Stream f, string type, byte[] data)
        {
            var t = System.Text.Encoding.ASCII.GetBytes(type);
            var len = new byte[4];
            BE(len, 0, data.Length);
            f.Write(len, 0, 4);
            f.Write(t, 0, 4);
            f.Write(data, 0, data.Length);
            var crc = 0xFFFFFFFFu;
            foreach(var b in t)
            {
                crc = Crc(crc, b);
            }
            foreach(var b in data)
            {
                crc = Crc(crc, b);
            }
            var c = new byte[4];
            BE(c, 0, (int)~crc);
            f.Write(c, 0, 4);
        }

        private static uint Crc(uint crc, byte b)
        {
            crc ^= b;
            for(var k = 0; k < 8; k++)
            {
                crc = (crc & 1) != 0 ? 0xEDB88320u ^ (crc >> 1) : crc >> 1;
            }
            return crc;
        }

        private const int W = 320, H = 240;
        private static readonly byte[] ParamCmds = { 0x04, 0x09, 0x0A, 0x0C, 0xDA, 0xDB, 0xDC, 0x36, 0x3A, 0x2A, 0x2B, 0xB2, 0xB7, 0xBB, 0xC0, 0xC2, 0xC3, 0xC4, 0xC6, 0xD0, 0xE0, 0xE1 };
        private static readonly byte[] PlainCmds = { 0x00, 0x01, 0x10, 0x11, 0x20, 0x21, 0x28, 0x29, 0x2C };

        private readonly object sync = new object();
        private readonly int[] frame = new int[W * H];   // RGB565 as sent, -1 never written
        private readonly byte[] param = new byte[16];
        private int nparams;
        private byte? madctl, colmod;
        private bool sleep, on, inverted, backlight, empty, dataSelected, selected;
        private (int xs, int xe, int ys, int ye) win;
        private int cmd, half, px, py;
    }
}
