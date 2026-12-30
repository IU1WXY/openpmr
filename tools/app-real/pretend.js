// SPDX-License-Identifier: GPL-3.0-or-later
// The pretend radio for tools/app-real/run.js: web/demo.js's radio with 1000 channels kept by the firmware's own channel
// code (chan_store.c), a clock that runs, and the update as web/test/fake-updater.js plays it. Everything in it is made up.
'use strict';
const { spawn } = require('node:child_process');
const path = require('node:path');
const WEB = path.resolve(__dirname, '../../web');
const O = require(path.join(WEB, 'oproto.js'));
const { DemoRadio } = require(path.join(WEB, 'demo.js'));
const { FakeRadio } = require(path.join(WEB, 'test/fake-updater.js'));
const T = O.T;
const UPDATE = new Set([T.UPDATE_GET, T.UPDATE_BEGIN, T.UPDATE_CHUNK, T.UPDATE_END, T.FLASH_READ]);
const CLOCK = { 4123: d => d.getHours(), 4124: d => d.getMinutes(), 4125: d => d.getSeconds() };

class ChanStore {   // chan_store as a queue of questions
  constructor(exe) {
    this.asked = []; this.part = '';
    this.p = spawn(exe, [], { stdio: ['pipe', 'pipe', 'inherit'] });
    this.p.stdout.on('data', d => {
      const lines = (this.part + d).split('\n');
      this.part = lines.pop();
      for (const l of lines) this.asked.shift()(l);
    });
  }
  ask(line) { return new Promise(r => { this.asked.push(r); this.p.stdin.write(line + '\n'); }); }
  end() { this.p.stdin.end(); }
}

const payloadOf = (type, fields) => Buffer.from(O.encodePayload(type, fields)).toString('hex');

class Pretend {
  // o.lock: the TX lock's value (1, on); o.paceMs: how long each channel message takes, as a link would
  constructor(exe, o = {}) {
    this.o = o; this.t = null;
    this.demo = new DemoRadio({ seed: 7 });
    this.demo.caps = (this.demo.caps | O.Cap.UPDATE | O.Cap.UPD11) >>> 0;
    this.lock = this.demo.menu.find(m => m.item === 0x4000 + 169);
    if (this.lock) this.lock.value = o.lock === undefined ? 1 : o.lock;
    this.fw = new FakeRadio({ model: 6, caps: (O.Cap.UPDATE | O.Cap.UPD11) >>> 0, goneMs: 700, eraseMs: 400, newRelease: 'OpenPMR 1.0' });
    this.fw.flash[28] = 1 << 6;   // the image's model mark: a PMR-171's (web/fwimage.js)
    this.store = new ChanStore(exe);
    this.tail = Promise.resolve();
  }
  image() { return Buffer.from(this.fw.flash.subarray(0, 3 * 128 * 1024 + 1024)); }   // the firmware "on the radio"
  async seed() {
    const say = f => this.store.ask('S ' + payloadOf(T.CHAN_SET, f));
    const bad = [];
    const put = async f => { const a = await say(f); if (a[0] === 'E') bad.push(f.index + ': ' + a); };
    for (let i = 0; i < 40; i++) await put({ index: i, rx_hz: 145000000 + i * 12500, tx_hz: 145000000 + i * 12500 + (i % 3 ? 0 : 600000), mode: 5, name: 'Made up ' + i, tx_tone: i % 4 ? 0 : 1000, rx_tone: i % 8 ? 0 : 885, flags: i % 5 ? 0 : O.CF_SKIP, power_step: i % 6, watts_dw: 0 });
    for (let i = 40; i < 60; i++) await put({ index: i, rx_hz: 7000000 + i * 1000, tx_hz: 7000000 + i * 1000, mode: i % 2, name: 'HF ' + i, watts_dw: i % 3 ? 0 : 50 });
    for (let i = 990; i < 1000; i++) await put({ index: i, rx_hz: 430000000 + i * 25000, tx_hz: 430000000 + i * 25000, mode: 5, name: 'Top end ' + i, flags: i % 2 ? O.CF_TX_OFF : 0 });
    // a record of the stock's, with bytes no field of ours names
    const c = O.decodePayload(T.CHAN, Buffer.from(await this.store.ask('G 12'), 'hex'));
    if (c.raw) { const raw = Uint8Array.from(c.raw); raw[1] ^= 0x5A; await put({ index: 12, raw }); }
    if (bad.length) throw new Error('the pretend channels were refused: ' + bad.slice(0, 3).join(', '));
  }
  present() { return !this.fw.down; }
  async open(onData, onLost) {
    if (this.fw.down) throw new Error('no such port');
    const t = { up: true, dec: new O.Decoder(), onData, onClose: onLost };
    this.t = this.fw.t = t;
    this.demo.connect(b => setImmediate(() => { if (t.up) onData(b); }));
    this.heard = performance.now();
    t.tick = setInterval(() => { this.clock(); if (performance.now() - this.heard > 5000) this.demo.hello = false; /* the radio's own rule: silent for 5 s, its session is closed */ if (this.fw.mode !== 'writer') this.demo.tick(performance.now()); }, 10);
  }
  clock() {   // and once the menu was read, each change of it is pushed, as the real radio does every second
    const d = new Date();
    for (const m of this.demo.menu) if (CLOCK[m.item] && m.value !== CLOCK[m.item](d)) { if (this.menuRead) this.demo.operatorSet(m.item, CLOCK[m.item](d)); else m.value = CLOCK[m.item](d); }
  }
  close() {
    const t = this.t;
    if (!t) return;
    t.up = false; clearInterval(t.tick); this.t = null;
    if (this.fw.t === t) this.fw.t = null;
    this.demo.disconnect();
  }
  write(bytes) {
    const t = this.t;
    if (!t || !t.up) return;
    this.heard = performance.now();
    for (const fr of t.dec.feed(bytes, performance.now())) this.tail = this.tail.then(() => this.take(t, fr)).catch(e => { console.error('pretend radio: ' + e.stack); });
  }
  async take(t, fr) {
    if (!t.up) return;
    const out = (type, f) => { if (t.up) setImmediate(() => t.up && t.onData(O.encode(type, fr.seq, f))); };
    const raw = (type, hex) => { const p = O.decodePayload(type, Buffer.from(hex, 'hex')); out(type, p); };
    if (this.fw.mode === 'writer' || UPDATE.has(fr.type)) { this.fw.handle(t, fr, O.decodePayload(fr.type, fr.payload)); return; }
    if (fr.type === T.MENU_READ) this.menuRead = true;
    if (fr.type === T.CONTROL) this.demo.acceptNext = true;   // the radio's "USB control" at Allow
    if (this.demo.hello && [T.CHAN_INFO_GET, T.CHAN_READ, T.CHAN_SET].includes(fr.type)) {
      if (this.o.paceMs) await new Promise(r => setTimeout(r, this.o.paceMs));
      if (fr.type === T.CHAN_INFO_GET) { raw(T.CHAN_INFO, await this.store.ask('I')); return; }
      if (fr.type === T.CHAN_READ) {
        const f = O.decodePayload(fr.type, fr.payload), end = Math.min(1000, f.first + f.count);
        for (let i = f.first; i < end; i++) raw(T.CHAN, await this.store.ask('G ' + i));
        out(T.CHAN_END, { next: end });
        return;
      }
      if (this.demo.access !== O.Access.CONTROL) { out(T.ERROR, { code: O.Err.LISTEN_ONLY || 4, about_type: fr.type, about_seq: fr.seq, detail: 0 }); return; }
      const a = await this.store.ask('S ' + Buffer.from(fr.payload).toString('hex'));
      if (a[0] === 'E') out(T.ERROR, { code: +a.slice(2), about_type: fr.type, about_seq: fr.seq, detail: 0 }); else raw(T.CHAN, a);
      return;
    }
    this.demo.handle(fr, performance.now());
  }
  end() { this.close(); this.store.end(); }
}
module.exports = { Pretend };
