'use strict';
// The radio's side of an update as the writer plays it (firmware/fwwriter/fwwriter.c), for serial-update.test.js and
// tools/app-real's pretend radio. No device.
const assert = require('node:assert/strict');
const crypto = require('node:crypto');
const O = require('../oproto.js');
const I = require('../fwimage.js');

const T = O.T, SECTOR = I.SECTOR, SIZE = I.APP_END - I.APP_BASE;
const hash = b => new Uint8Array(crypto.createHash('sha256').update(b).digest());
// a startable image of n bytes: stack pointer in AXI SRAM, a Thumb reset vector inside it, the rest a pattern
function image(n, seed) {
  const b = new Uint8Array(n);
  for (let i = 8; i < n; i++) b[i] = (i * 31 + seed) & 0xFF;
  const dv = new DataView(b.buffer);
  dv.setUint32(0, 0x24080000, true); dv.setUint32(4, I.APP_BASE + 0x401, true); dv.setUint32(28, 0x4D504F02, true);   // for model 1, the fake radio
  return I.checkImage(b).padded;
}

// fwwriter.c's layout rows, by model: the PMR-171 (6) lets stock mode reach sector 11; its store is 10-13, of which
// the running firmware erases 12-13 (su_stock_erase) and the writer 10-11 when BEGIN asks; else the writer erases 10-11 only as far as the file reaches
const ROWS = { 6: { last: 11, store: [10, 13] } };

class FakeRadio {
  constructor(o = {}) {
    this.o = o;
    this.model = o.model || 1; this.row = ROWS[this.model] || null;   // model 1 by default: no layout row
    this.last = o.caps & O.Cap.UPD11 ? 11 : 9;                               // layout-11-2: 1-11 with bit 31
    this.flash = new Uint8Array(this.row ? 15 * SECTOR : this.last * SECTOR).fill(0xFF);   // from sector 1; with a row, to sector 15
    this.flash.set(image(3 * SECTOR + 1000, 1));            // the old firmware: sectors 1-4 hold data
    if (this.row) { this.flash.fill(0x5A, 9 * SECTOR, 13 * SECTOR); if (!o.code) for (const n of [9, 10]) this.flash.set(Buffer.from('P171stor'), n * SECTOR);   // an old settings page in each, else code
      this.flash.fill(0xC5, 13 * SECTOR); }   // the store 10-13, the unit's 14-15
    this.boot = new Uint8Array(SECTOR).fill(0xB0);          // sector 0: nothing here writes it
    this.log = [];                                          // every erase and write by sector, in order: 'store 12', 'erase 1', 'write 1'
    this.mode = 'app'; this.caps = o.caps === undefined ? O.Cap.UPDATE : o.caps; this.release = 'OpenPMR 1.0';
    this.w = null; this.confirm = false; this.t = null; this.down = false;
    this.chunks = 0; this.offsets = []; this.acks = []; this.reads = []; this.inflight = 0; this.maxInflight = 0;
    this.order = []; this.begins = 0; this.hellos = 0;
  }
  transport() {
    const r = this, t = { up: false, dec: new O.Decoder(), onData: null, onClose: null };
    t.open = async () => { if (r.down) throw new Error('no port'); t.up = true; r.t = t; };
    t.write = b => r.rx(t, b);
    t.close = async () => { t.up = false; if (r.t === t) r.t = null; };
    return t;
  }
  out(t, type, fields, seq) {
    const b = O.encode(type, seq, fields);
    setImmediate(() => { if (type === T.UPDATE_ACK) this.inflight--; if (t.up && t.onData) t.onData(b); });   // the page's window: sent, not yet answered
  }
  drop() {                                                  // the cable out, or Bluetooth out of range
    const t = this.t;
    if (!t) return;
    t.up = false; this.t = null;
    if (this.w && this.w.state === 4) this.w.state = 9;
    setImmediate(() => { if (t.onClose) t.onClose('lost'); });
  }
  push() { if (this.t) this.out(this.t, T.UPDATE_STATE, this.state(), 0); }
  used(n) { return this.flash.subarray((n - 1) * SECTOR, n * SECTOR).some(x => x !== 0xFF); }
  page(n) { return n >= 10 && Buffer.from(this.flash.subarray((n - 1) * SECTOR, (n - 1) * SECTOR + 8)).toString('latin1') === 'P171stor'; }   // an old settings page
  held() { let h = 0; for (let n = 1; n <= this.last; n++) if (this.used(n) && !this.page(n)) h |= 1 << n; return h; }
  state(size) {
    const w = this.mode === 'writer' ? this.w : null;
    const f = { state: this.confirm ? 1 : 0, reason: 0, next: 0, size: 0, sha256: new Uint8Array(32), erased: 0, to_erase: 0, held: this.held() };
    if (w) Object.assign(f, { state: w.state, reason: w.reason, next: w.next, size: w.size, sha256: w.sha, erased: w.erased, to_erase: w.list.length });
    if (size !== undefined) Object.assign(f, { size, sha256: hash(this.flash.subarray(0, size)) });
    return f;
  }
  rx(t, bytes) {
    if (t.up && this.mode === 'stock') this.toStock = (this.toStock || 0) + 1;   // bytes the stock firmware's CAT parser would see
    if (!t.up || this.mode === 'stock') return;            // the stock firmware: no open protocol, so no answer
    for (const fr of t.dec.feed(bytes, Date.now())) {
      const f = O.decodePayload(fr.type, fr.payload);         // the page's frames all decode, or the test fails
      if (fr.type === T.BYE) this.byes = (this.byes || 0) + 1;
      if (fr.type === T.UPDATE_CHUNK) { this.inflight++; this.maxInflight = Math.max(this.maxInflight, this.inflight); }
      if (this.o.hook && this.o.hook(this, fr, f) === false) { if (fr.type === T.UPDATE_CHUNK) this.inflight--; continue; }
      this.handle(t, fr, f);
    }
  }
  handle(t, fr, f) {
    const say = (type, g) => this.out(t, type, g, fr.seq);
    const unknown = () => say(T.ERROR, { code: O.Err.UNKNOWN_TYPE, about_type: fr.type, about_seq: fr.seq, detail: 0 });
    const writer = this.mode === 'writer';
    const update = [T.HELLO, T.PING, T.BYE].includes(fr.type) || (fr.type >= 0xB8 && fr.type <= 0xBF);
    if (writer && this.o.busy && !update) return say(T.ERROR, { code: O.Err.BUSY, about_type: fr.type, about_seq: fr.seq, detail: 0 });
    switch (fr.type) {
      case T.STATE_GET: return unknown();                   // the page's start-up asks; this fake app keeps no state
      case T.HELLO:
        this.hellos++;
        say(T.HELLO_ACK, { major: O.VERSION.major, minor: O.VERSION.minor, max_payload: O.PAYLOAD_MAX, model: this.model, variant: 0,
          caps: writer ? O.Cap.UPDATE : this.caps, access: O.Access.CONTROL, release: writer ? 'updater' : this.release, caps2: writer ? 0 : this.o.caps2 });
        if (writer) this.push();
        return;
      case T.FLASH_READ:
        if (this.o.noRead) return unknown();
        this.reads.push(f.offset);
        return say(T.FLASH_DATA, { offset: f.offset, data: this.flash.subarray(f.offset, f.offset + f.length) });
      case T.UPDATE_GET: return !writer && !(this.caps & O.Cap.UPDATE) ? unknown() : say(T.UPDATE_STATE, this.state(f.size));
      case T.UPDATE_BEGIN:
        this.begins++;
        if (writer && this.o.partWay) return say(T.UPDATE_STATE, Object.assign(this.state(), { state: 2, reason: 6, size: 1127552 }));
        if (writer) { this.start(f); say(T.UPDATE_STATE, this.state()); this.erase(); return; }
        if (this.o.refuse) return say(T.UPDATE_STATE, Object.assign(this.state(), { state: 2, reason: this.o.refuse }));
        this.confirm = true; this.pending = f; this.flags = f.flags;
        say(T.UPDATE_STATE, this.state());
        if (this.o.press !== false) setTimeout(() => (this.o.cancel ? this.cancel() : this.press()), 5);
        return;
      case T.UPDATE_CHUNK: return writer ? this.chunk(say, f) : unknown();
      case T.UPDATE_END: return writer ? this.end() : unknown();
      default: return;                                      // TIME_SET and the rest: not this test's
    }
  }
  cancel() { this.confirm = false; this.push(); }
  press() {                                                 // the notice's 5 s on the radio: the handoff to the writer
    if ((this.pending.flags & O.UPD_FLAG_ERASE) && this.row)   // su_stock_erase, only when asked: the store, once, before the handoff
      for (let n = this.row.last + 1; n <= this.row.store[1]; n++) { this.flash.fill(0xFF, (n - 1) * SECTOR, n * SECTOR); this.log.push('store ' + n); }
    this.confirm = false; this.mode = 'writer'; this.start(this.pending);
    if (this.o.bluetooth) { this.push(); this.erase(); } else { this.drop(); this.gone(); this.o.eraseMs ? setTimeout(() => this.erase(), this.o.eraseMs) : this.erase(); }
  }
  gone() {                                                  // USB: the port leaves the bus while the radio changes program
    if (!this.o.goneMs) return;
    this.down = true;
    setTimeout(() => { this.down = false; }, this.o.goneMs);
  }
  start(f) {
    const last = Math.ceil(f.size / SECTOR), row = f.flags && this.row, top = row ? row.last : this.last, ask = !!(row && f.flags & O.UPD_FLAG_ERASE);
    // fwwriter.c plan_erase: asked for, a sector of 10-11 with an old settings page first; past the file, all but such a page
    const list = [];
    for (let n = 10; ask && n <= top; n++) if (this.page(n)) list.push(n);
    for (let n = 1; n <= top; n++) if (!list.includes(n) && (n <= last || (ask && n >= row.store[0]) || (this.used(n) && !this.page(n)))) list.push(n);
    this.w = { size: f.size, sha: f.sha256, first: f.first, next: 0, state: 3, reason: 0, erased: 0, list, held0: null, flashErr: 0 };
  }
  erase() {
    const w = this.w;
    for (const n of w.list) { this.flash.fill(0xFF, (n - 1) * SECTOR, n * SECTOR); w.erased++; this.log.push('erase ' + n); }
    w.state = 4; this.push();
  }
  chunk(say, f) {
    const w = this.w;
    this.chunks++; this.offsets.push(f.offset);
    const ack = status => { this.acks.push(status); say(T.UPDATE_ACK, { next: w.next, status }); };
    if (O.crc32(f.data) !== f.crc) return ack(1);
    if (f.offset !== w.next) return ack(2);
    if (this.o.flashError && this.o.flashError(this, f)) {
      const s0 = Math.floor(f.offset / SECTOR) * SECTOR;
      this.flash.fill(0xFF, s0, s0 + SECTOR); w.next = s0;
      return ack(3);
    }
    if (f.offset === 0) { assert.deepEqual(f.data.subarray(0, 32), w.first); w.held0 = f.data.slice(); }   // the vectors: last
    else {
      this.flash.set(f.data, f.offset);
      for (let n = Math.floor(f.offset / SECTOR); n <= Math.floor((f.offset + f.data.length - 1) / SECTOR); n++) this.log.push('write ' + (n + 1));
    }
    w.next += f.data.length; w.state = 4;
    ack(0);
    if (this.o.dropAt === this.chunks) { this.o.dropAt = 0; if (this.o.stayDown) this.down = true; this.drop(); }
  }
  end() {
    const w = this.w;
    if (w.next < w.size) return;
    w.state = 5; this.push();
    const all = this.flash.slice(0, w.size);
    all.set(w.held0, 0);
    if (this.o.damage) all[w.size - 1] ^= 1;
    if (!hash(all).every((x, i) => x === w.sha[i])) { w.state = 8; w.reason = 8; this.push(); return; }
    this.flash.set(w.held0, 0); this.order.push('vectors'); this.log.push('write 1');
    w.state = 7; if (!this.o.missDone) this.push();         // missDone: the restart beats DONE to the page
    setTimeout(() => {                                      // the reboot into the new firmware
      this.mode = this.o.stock ? 'stock' : 'app'; this.w = null; this.release = this.o.newRelease || 'OpenPMR 1.1';
      if (this.o.oldApp) this.caps = 0;
      if (!this.o.bluetooth) { this.drop(); this.gone(); }
    }, 5);
  }
}

module.exports = { FakeRadio, ROWS, image, hash };
