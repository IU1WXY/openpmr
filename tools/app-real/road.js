// SPDX-License-Identifier: GPL-3.0-or-later
// The page's road to a radio, in the app's place: it answers the page's Tauri calls (serial_find, hub_open, hub_write,
// hub_close) as app/src/commands.rs does, over a real USB port (port.py) or the pretend radio (pretend.js). In between
// stands the guard: a message that is not on the list, a setting or a channel that the run has not named, and anything that
// could transmit never reach the radio.
'use strict';
const { spawn, execFileSync } = require('node:child_process');
const path = require('node:path');
const O = require(path.resolve(__dirname, '../../web/oproto.js'));
const T = O.T;

const MAY = new Set(['HELLO', 'BYE', 'PING', 'CONTROL', 'STATE_GET', 'SUBSCRIBE', 'CHAN_INFO_GET', 'CHAN_READ', 'MENU_READ', 'SET_GET', 'SET_DESC',
  'TIME_SET', 'UPDATE_GET', 'FLASH_READ', 'DIAG_GET', 'KEY_LIST', 'SAT_LIST', 'TEXT_STATE_GET', 'LOG_GET', 'TUNER_MEM'].map(n => T[n]));
const NAMES = Object.fromEntries(Object.entries(T).map(([k, v]) => [v, k]));

class Cable {   // the radio's own USB port
  constructor(port) { this.port = port || ''; }
  list() {
    const l = execFileSync('python3', ['-I', path.join(__dirname, 'port.py'), 'find'], { encoding: 'utf8' }).split('\n').filter(Boolean)
      .map(x => x.split(' ')).map(([p, vid, pid]) => ({ path: p, vid: parseInt(vid, 16), pid: parseInt(pid, 16), name: 'PMR-171' }));
    if (!this.port || !l.length) return l;
    return l.filter(p => p.path === this.port).concat(l.length === 1 && l[0].path !== this.port ? l : []);   // back under another number
  }
  open(where, onData, onLost) {
    return new Promise((resolve, reject) => {
      const p = spawn('python3', ['-I', path.join(__dirname, 'port.py'), 'open', where], { stdio: ['pipe', 'pipe', 'pipe'] });
      let said = '';
      p.stdin.on('error', () => {});
      p.stdout.on('data', onData);
      p.stderr.on('data', d => { said += d; if (said.startsWith('open')) resolve(); });
      p.on('exit', () => { this.p = this.p === p ? null : this.p; reject(new Error(said.replace(/^lost: /, '').trim() || 'the port closed')); if (!p.asked) onLost(); });
      this.p = p;
    });
  }
  write(b) { if (this.p) this.p.stdin.write(b); }
  close() { const p = this.p; if (!p) return Promise.resolve(); p.asked = true; this.p = null; return new Promise(r => { p.once('exit', r); p.stdin.end(); }); }
  end() { return this.close(); }
}

class Made {   // the pretend radio, on a port that is not there
  constructor(radio) { this.r = radio; }
  list() { return this.r.present() ? [{ path: 'the pretend radio', vid: 0x5680, pid: 0x5740, name: 'PMR-171' }] : []; }
  open(where, onData, onLost) { return this.r.open(onData, onLost); }
  write(b) { this.r.write(b); }
  close() { this.r.close(); return Promise.resolve(); }
  end() { this.r.end(); }
}

class Road {
  constructor(under, toPage) {
    this.under = under; this.toPage = toPage; this.id = 0; this.open = null; this.awayTo = 0;
    this.settings = new Set(); this.chans = new Set(); this.update = false;   // what the run may write now
    this.sent = { settings: 0, chans: 0, chunks: 0 }; this.stopped = new Map(); this.lostItself = 0; this.expectLoss = false;
    this.cutAt = null; this.pushed = null;
  }
  dataTo(ch, b) { this.toPage(ch, 'data', Buffer.from(b).toString('base64')); }
  async call(cmd, a) {
    if (cmd === 'serial_find') return Date.now() < this.awayTo ? [] : this.under.list();
    if (cmd === 'hub_open') {
      if (this.open) await this.drop();
      if (Date.now() < this.awayTo) throw new Error('No such file or directory');
      const me = { id: ++this.id, data: a.data.chan, events: a.events.chan, dec: new O.Decoder(), back: new O.Decoder() };
      await this.under.open(a.path, b => { if (this.open !== me) return; this.watch(me, b); this.dataTo(me.data, b); }, () => {
        clearInterval(me.pings);
        if (this.open !== me) return;
        this.open = null; if (!this.expectLoss) this.lostItself++;
        this.toPage(me.events, 'event', { kind: 'lost', why: 'No such device' });
      });
      this.open = me;
      // the app's hub pings the radio every 2 s (app/link/src/hub.rs, PING_EVERY) and the page leaves it to that: a session silent for 5 s is closed by the radio
      me.pings = setInterval(() => { if (this.open === me && me.hello) this.under.write(Buffer.from(O.encode(T.PING, 0, { token: 0 }))); }, 2000);
      return me.id;
    }
    if (cmd === 'hub_write') {
      if (!this.open || this.open.id !== a.port) throw new Error('This link is closed');
      for (const fr of this.open.dec.feed(Uint8Array.from(a.data), Date.now())) {
        if (!this.open) throw new Error('This link is closed');
        if (this.may(fr)) this.under.write(Buffer.from(O.frame(fr.type, fr.seq, fr.payload)));
        if (this.cutAt && this.cutAt.type === this.last && --this.cutAt.left === 0) { const s = this.cutAt; this.cutAt = null; await this.cut(s.awayMs); throw new Error('This link is closed'); }
      }
      return null;
    }
    if (cmd === 'hub_close') { if (this.open && this.open.id === a.id) await this.drop(); return null; }
    throw new Error('Not here: ' + cmd);
  }
  async drop() { if (this.open) clearInterval(this.open.pings); this.open = null; await this.under.close(); }
  async cut(awayMs) {   // the link pulled by the run itself: the port closed, and no radio to be found for awayMs
    const me = this.open;
    if (!me) return;
    this.awayTo = Date.now() + awayMs;
    await this.drop();
    this.toPage(me.events, 'event', { kind: 'lost', why: 'No such device' });
  }
  may(fr) {
    let f = null; this.last = fr.type;
    const no = why => { const k = (NAMES[fr.type] || fr.type) + (why ? ' ' + why : ''); this.stopped.set(k, (this.stopped.get(k) || 0) + 1); return false; };
    try { f = O.decodePayload(fr.type, fr.payload); } catch (e) { return no('unreadable'); }
    if (fr.type === T.HELLO) this.open.hello = true;
    if (MAY.has(fr.type)) return true;
    if (fr.type === T.CHAN_SET) { if (!this.chans.has(f.index)) return no('for a channel the run did not name'); this.sent.chans++; return true; }
    if (fr.type === T.SET_VALUE || fr.type === T.SET_STEP || fr.type === T.SET_TEXT) {
      if (!this.settings.has(f.item)) return no('of setting ' + f.item);
      this.sent.settings++; return true;
    }
    if (fr.type === T.UPDATE_BEGIN || fr.type === T.UPDATE_CHUNK || fr.type === T.UPDATE_END) {
      if (!this.update || (fr.type === T.UPDATE_BEGIN && f.flags)) return no('now');
      this.expectLoss = true; if (fr.type === T.UPDATE_CHUNK) this.sent.chunks++;
      return true;
    }
    return no('');
  }
  watch(me, b) {   // a hand on the radio: a setting it says was changed there, or another frequency or mode
    for (const fr of me.back.feed(b, Date.now())) {
      if (fr.type !== T.SETTING && fr.type !== T.STATE && fr.type !== T.TX_STATE) continue;
      let f; try { f = O.decodePayload(fr.type, fr.payload); } catch (e) { continue; }
      if (fr.type === T.TX_STATE) this.pushed = 'the radio transmits';
      else if (fr.type === T.STATE) {
        if (f.flags & 1) this.pushed = 'the radio transmits';
        const now = f.rx_hz + '/' + f.mode;
        if (this.dial && this.dial !== now && !this.expectLoss) this.pushed = 'its frequency or mode was changed on it';
        this.dial = now;
      } else if (f.flags & O.SF.PUSHED && !this.settings.has(f.item)) this.handOn = (this.handOn || 0) + 1;
    }
  }
}
module.exports = { Road, Cable, Made };
