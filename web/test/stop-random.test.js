'use strict';
// After a Stop nothing asked for before it starts, and every send on the wire gets its stop, whatever the order: the
// page's own scripts, with app.js's own PTT and CW parts, on a fake radio and a fake clock, in seeded random orders of
// presses, Stops, answers (apart or in one read), refusals, lost answers, time-outs, control lost, given and asked, and
// links dropped and made again. stop-takes-back.test.js has each case by name. No radio, no browser.
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs'), path = require('node:path'), vm = require('node:vm');
const read = f => fs.readFileSync(path.join(__dirname, '..', f), 'utf8');
const src = {}; const code = f => src[f] || (src[f] = new vm.Script(read(f), { filename: f }));
const cut = (t, a, b) => { const i = t.indexOf(a), j = t.indexOf(b, i); if (i < 0 || j < 0) throw new Error('app.js: ' + a); return t.slice(i, j); };
const app = read('app.js');
const APP = new vm.Script(`(function () {
  const O = window.Oproto, Cw = window.OprotoCw, PmrTxStop = window.PmrTxStop, $ = id => document.getElementById(id), CW_KEY = 'cw';
  const ui = new Proxy({}, { get: (t, k) => $(k) });
  let session = null, demo = null, state = null, ticker = null, txStateTimer = 0;
  const control = () => !!(session && session.connected && session.access === O.Access.CONTROL);
  const fmtHz = String; function startTicker() {}
  ${cut(app, 'let pttClient = false;', '  // Esc from any box')}
  ${cut(app, 'const cwDefaults =', "  // The presets (A-CALL's slots)")}
  window.app = {
    connect(s) {
      session = s; cwSender.radio(null);
      s.on('txstate', () => { clearTimeout(txStateTimer); txStateTimer = setTimeout(() => txHub.unkeyed(), 1000); txHub.keyed(); })
        .on('access', f => { if (f.access !== O.Access.CONTROL) { releasePtt(); cwStop(); } showPttButton(); })
        .on('ptt', showPtt)
        .on('starts', e => txHub.changed(e))
        .on('textstate', f => { if (f.target === 1) { cwSender.radio(f); cwShowQueue(); } })
        .on('close', () => {
          txHub.lost(); for (const id of ['ptt', 'tune']) txHub.report(id, false); txHub.unkeyed();
          ui['ptt-why'].textContent = ''; window.pmrViews.closed(); showPttButton(); cwStop(); session = null;
        });
      cwSpeed(); return window.pmrViews.connected(s);
    },
    esc: oneStop, button() { if (stopFirst()) return true; pressPtt(); releasePtt(); return false; }, cw: cwQueue,
  };
})()`, { filename: 'app-part.js' });
const settle = async (n = 6) => { for (let i = 0; i < n; i++) await new Promise(r => setImmediate(r)); };

// A page, a clock and a radio of its own
function world() {
  let t = 1e6, ids = 0; const timers = new Map();
  const clock = { now: () => t, set: (f, ms, every) => { timers.set(++ids, { at: t + (ms || 0), f, every: every ? ms || 1 : 0 }); return ids; }, clear: id => timers.delete(id) };
  const advance = async ms => {
    const end = t + ms;
    for (;;) {
      let k = null, b = null; for (const [i, x] of timers) if (x.at <= end && (!b || x.at < b.at)) { k = i; b = x; }
      if (!b) break;
      t = Math.max(t, b.at); if (b.every) b.at = t + b.every; else timers.delete(k);
      b.f(); await settle(2);
    }
    t = end; await settle(2);
  };
  const stub = () => { const p = new Proxy(function () {}, { get: (q, k) => (k === Symbol.toPrimitive ? () => '' : k === 'then' ? undefined : k === Symbol.iterator ? function* () {} : p), set: () => true, apply: () => p }); return p; };
  const els = {};
  const el = id => {
    const o = { id, value: '', textContent: '', hidden: false, disabled: false, checked: false, type: '', dataset: {}, children: [], options: [], style: {}, handlers: {},
      classList: { toggle() {}, add() {}, remove() {}, contains: () => false }, addEventListener(e, f) { this.handlers[e] = f; } };
    return new Proxy(o, { get: (q, k) => (k in q ? q[k] : stub()) });
  };
  class D extends Date { constructor(...a) { if (a.length) super(...a); else super(t); } static now() { return t; } }
  const geo = [];
  const ctx = { console, TextEncoder, TextDecoder, Date: D, performance: { now: () => t }, localStorage: { getItem: () => null, setItem() {} },
    setTimeout: (f, ms) => clock.set(f, ms), clearTimeout: i => clock.clear(i), setInterval: (f, ms) => clock.set(f, ms, true), clearInterval: i => clock.clear(i),
    Option: class { constructor(text, value) { this.text = text; this.value = value; } }, createImageBitmap: async () => ({ width: 320, height: 256 }), Uint8ClampedArray,
    navigator: { geolocation: { getCurrentPosition: (ok, no) => clock.set(() => ok({ coords: { latitude: 1, longitude: 1, altitude: 0 } }), 3000) } } };
  ctx.window = ctx;
  ctx.document = { getElementById: id => (els[id] = els[id] || el(id)), createElement: () => el(''), querySelector: () => el(''), querySelectorAll: () => [], addEventListener() {} };
  const $ = ctx.document.getElementById;
  for (const [id, v] of [['nbems-call', 'X1DEMO'], ['nbems-name', 'test'], ['nbems-form', 'plaintext'], ['sstv-mode', '0'], ['olivia-pair', '0'], ['js8-hz', '1000'], ['ft8-hz', '1500'], ['ft8-parity', '0'],
    ['cw-call', 'X1DEMO'], ['cw-grid', 'FN74'], ['cw-nr', '1'], ['cw-wpm', '20'], ['cw-eff', '0'], ['cw-tone', '600'], ['sat-down', '145.9'], ['sat-up', '435.1'], ['sat-pick', '0']]) $(id).value = v;
  $('sat-here').checked = true; $('sstv-file').files = [{}];
  $('sstv-tx').getContext = () => ({ fillRect() {}, drawImage() {}, getImageData: (x, y, w, h) => ({ data: new Uint8ClampedArray(w * h * 4) }) });
  vm.createContext(ctx);
  for (const f of ['oproto.js', 'link.js', 'cw.js', 'ft8.js', 'js8.js', 'spots.js', 'memories.js', 'channels.js', 'settings-table.js', 'settings.js', 'sstv.js', 'decoders.js', 'olivia.js', 'nbems.js', 'sat.js', 'txstop.js', 'dash-line.js',
    'ft8-ui.js', 'js8-ui.js', 'sstv-ui.js', 'decoders-ui.js', 'olivia-ui.js', 'nbems-ui.js', 'sat-ui.js', 'cw-ui.js']) code(f).runInContext(ctx);
  APP.runInContext(ctx);
  $('nbems-call').value = 'X1DEMO'; $('nbems-fields').handlers.input();
  const O = ctx.Oproto, T = O.T;
  const w = { ctx, $, O, T, clock, advance, settle, hub: ctx.pmrTxStop, log: [], op: 0, reqs: [], app: ctx.app };

  // --- the fake radio ---
  const run0 = () => ({ ft8: 0, js8: 0, auto: 0, sstv: 0, 1: 0, 2: 0, 3: 0, 4: 0, beacon: 0, aprs: 0, acall: 0, vox: 0 });
  const R = w.radio = { run: run0(), held: {}, inbox: [], out: [], values: { 0x101F: 0, 0x4220: 0, 0x1000: 0, 0x41FA: 0 }, control: true, deaf: false, refuse: 0, lose: 0 };
  const startIs = (type, f) => type === T.FT8_SEND ? f.action !== 0 && 'ft8' : type === T.JS8_SEND ? (f.action === 4 ? f.value !== 0 && 'auto' : f.action !== 0 && 'js8')
    : type === T.SSTV_SEND ? f.action !== 0 && 'sstv' : type === T.TEXT_SEND ? f.flags & 1 && String(f.target)
      : type === T.SET_VALUE ? (f.item === 0x101F && f.value && 'beacon') || (f.item === 0x4220 && f.value && 'aprs') || (f.item === 0x41FA && f.value && 'vox')
        : type === T.SET_STEP ? f.steps > 0 && ((f.item === 0x101F && 'beacon') || (f.item === 0x4220 && 'aprs')) : type === T.KEY ? f.action === 0 && f.key >= 1 && f.key <= 8 && 'acall' : type === T.SAT_CTL ? f.action && 'sat' : false;
  const stopIs = (type, f) => type === T.FT8_SEND ? f.action === 0 && 'ft8' : type === T.JS8_SEND ? (f.action === 4 ? f.value === 0 && 'auto' : f.action === 0 && 'js8') : type === T.SSTV_SEND ? f.action === 0 && 'sstv'
    : type === T.TEXT_SEND ? f.flags === O.TS.CLEAR && !f.text && String(f.target) : false;
  const enc = (type, f, seq) => O.encode(type, seq || 0, f);
  const ft8tx = () => [T.FT8_TX, { run: R.run.ft8, step: 0, frame: 0, frames: 0, stop: 0, parity: 0, hz: 1500, wd_s: 0, text: '' }];
  const js8tx = () => [T.JS8_TX, { run: R.run.js8, frame: 0, frames: 0, stop: 0, flags: R.run.auto << 1, hz: 1000, wd_s: 0, text: '' }];
  const sstv = () => [T.SSTV_TX, { state: R.run.sstv, mode: 0, want: 0, row: 0, late: 0 }];
  const text = k => [T.TEXT_STATE, { target: k, wpm: 20, queued: R.run[k] + (R.held[k] || 0), room: k === 2 ? 0 : 126 - R.run[k] - (R.held[k] || 0) }];
  const setting = item => [T.SETTING, { item, flags: 0, value: R.values[item] || 0, min: 0, max: 60, text: String(R.values[item] || 0) }];
  w.push = a => R.out.push(enc(a[0], a[1]));
  R.handle = fr => {
    const { type, seq, f } = fr, say = a => { if (R.lose && w.rnd() < R.lose) { return; } R.out.push(enc(a[0], a[1], seq)); };
    const err = c => say([T.ERROR, { code: c, about_type: type, about_seq: seq, detail: 0 }]);
    const st = startIs(type, f), sp = stopIs(type, f);
    if (st && !R.control) return err(4);
    if (st && R.refuse && w.rnd() < R.refuse) { fr.refused = true; return err(7); }
    switch (type) {
      case T.CONTROL: R.control = !!f.want; say([T.ACCESS, { access: f.want ? O.Access.CONTROL : O.Access.LISTEN, reason: f.want ? 1 : 5 }]); if (!f.want) R.controlEnds(); break;
      case T.FT8_SEND: R.run.ft8 = f.action ? 1 : 0; say(ft8tx()); break;
      case T.JS8_SEND: if (f.action === 4) R.run.auto = f.value; else R.run.js8 = f.action ? 1 : 0; say(js8tx()); break;
      case T.SSTV_SEND: R.run.sstv = f.action ? 1 : 0; say(sstv()); break;
      case T.TEXT_SEND: if (f.flags & 2) { R.run[f.target] = 0; R.held[f.target] = 0; } R.held[f.target] = Math.min(126, (R.held[f.target] || 0) + f.text.length); if (f.flags & 1) { R.run[f.target] = Math.min(126, R.run[f.target] + R.held[f.target]); R.held[f.target] = 0; } say(text(f.target)); break;
      case T.TEXT_STATE_GET: say(text(f.target)); break;
      case T.SET_VALUE: R.values[f.item] = f.value; say(setting(f.item)); break;
      case T.SET_STEP: R.values[f.item] = Math.max(0, (R.values[f.item] || 0) + f.steps); say(setting(f.item)); break;
      case T.SET_GET: say(f.item >= 0x4000 + 686 && f.item < 0x4000 + 686 + 128 ? [T.SETTING, { item: f.item, flags: 0, value: 0, min: 0, max: 32, text: 'CQ CQ' }] : setting(f.item)); break;
      case T.KEY: if (st) R.run.acall = 1; say([T.KEY_DONE, { key: f.key, action: f.action }]); break;
      case T.PTT: say([T.PTT_STATE, { on: f.on, reason: 0, txcheck: 0 }]); break;
      case T.PING: case T.TIME_SET: case T.BYE: case T.SSTV_PUT: break;
      default: err(1);
    }
    if (st || sp) w.log.push({ k: 'radio', did: (st ? 'start ' : 'stop ') + (st || sp) });
  };
  R.stopAll = () => { R.held = {}; for (const k of ['ft8', 'js8', 'auto', 'sstv', 1, 2, 3, 4]) R.run[k] = 0; };
  // control's end: the radio stops what the link sends, and says so (Pmr171Oproto_InControl in its senders)
  R.controlEnds = () => { const was = Object.assign({}, R.run); R.control = false; R.stopAll(); for (const [k, m] of [['ft8', ft8tx], ['js8', js8tx], ['auto', js8tx], ['sstv', sstv]]) if (was[k]) w.push(m()); for (const k of [1, 3, 4]) if (was[k]) w.push(text(k)); };
  R.step = n => { if (!R.deaf) for (let i = 0; i < n && R.inbox.length; i++) R.handle(R.inbox.shift()); };
  // the radio's own progress: a text queue drains and is pushed, a run ends, TX_STATE while keyed
  // a setting's value once the radio has read what is on the wire before this frame
  R.will = (item, till) => { let v = R.values[item] || 0; for (const x of R.inbox) { if (x === till) break; if (x.f.item !== item) continue; if (x.type === T.SET_VALUE) v = x.f.value; else if (x.type === T.SET_STEP) v = Math.max(0, v + x.f.steps); } return v; };
  R.live = () => R.run.ft8 || R.run.js8 || R.run.sstv || R.run[1] || R.run[2] || R.run[3] || R.run[4];
  R.drain = n => { for (const k of [1, 3, 4]) if (R.run[k]) { R.run[k] = Math.max(0, R.run[k] - n); w.push(text(k)); } };
  R.end = k => { if (R.run[k]) { R.run[k] = 0; w.push(k === 'ft8' ? ft8tx() : k === 'js8' ? js8tx() : sstv()); } };
  R.keyed = () => { if (R.live()) w.push([T.TX_STATE, { band: 0, pins: 0, dac1: 0, dac2: 0, factor_x1000: 0, fwd_dw: 0, rev_dw: 0, swr_x100: 100 }]); };
  // deliver: all waiting answers, in one chunk (as USB brings them) or one at a time
  R.deliver = async one => {
    const s = w.s, out = R.out.splice(0);
    if (!s || !s.connected) return;
    if (one) { const b = new Uint8Array(out.reduce((n, x) => n + x.length, 0)); let at = 0; for (const x of out) { b.set(x, at); at += x.length; } s.feed(b); await settle(); } else for (const x of out) { s.feed(x); await settle(); }
  };
  w.connect = async () => {
    const dec = new O.Decoder(); R.inbox = []; R.out = []; R.control = true; R.stopAll();
    const s = w.s = new ctx.OprotoLink.Session({ open: async () => {}, close: async () => {}, write(b) {
      for (const fr of dec.feed(b, 0)) {
        const x = { type: fr.type, seq: fr.seq, f: O.decodePayload(fr.type, fr.payload), op: w.op };
        R.inbox.push(x); const st = startIs(x.type, x.f), sp = stopIs(x.type, x.f);
        const wasOn = (st === 'beacon' || st === 'aprs' || st === 'vox') && R.will(x.f.item, x) > 0;
        if (st || sp || x.type === T.CONTROL) w.log.push({ k: 'frame', start: st || null, stop: sp || null, wasOn, f: x.f, type: O.NAMES[x.type], x });
      }
      return Promise.resolve();
    } }, { name: 'sim', replyMs: 1000 });
    const req = s.request.bind(s);
    s.request = (type, f, ...r) => {
      const q = { type: O.NAMES[type], start: startIs(type, f) || null, op: w.op, end: null, at: w.log.length }; w.reqs.push(q);
      const p = req(type, f, ...r); p.then(() => { q.end = 'ok'; }, e => { q.end = e.takenBack ? 'back' : e.message; }); return p;
    };
    s.connected = true; s.radio = { caps: 0xFFFFFFFF, caps2: 0xFFFFFFFF, model: 6, variant: 0, minor: 6 }; s.access = O.Access.CONTROL;
    s.on('access', f => { if (f.access !== O.Access.CONTROL) w.soft = w.op; }).on('close', () => { w.soft = w.op; }); const done = ctx.app.connect(s); w.settings = new ctx.OprotoSettings.Settings(); w.panel = new ctx.OprotoSettings.Panel(s);
    for (const item of [0x101F, 0x4220, 0x1000, 0x41FA]) w.settings.byId.set(item, { item, kind: 2, label: 'x', value: { value: R.values[item], min: 0, max: 60, text: '' } });
    for (let i = 0; i < 80; i++) { R.step(8); await R.deliver(false); }
    await done; $('sstv-file').onchange(); await settle(); w.reqs.length = 0; w.log.length = 0;
  };
  w.quiet = async () => { R.deaf = false; R.lose = 0; R.refuse = 0; for (let i = 0; i < 60; i++) { R.step(8); await R.deliver(true); await advance(200); } };
  w.label = () => w.hub.label();
  const press = { preventDefault() {} };
  const swallow = p => { if (p && p.catch) p.catch(() => {}); };
  w.press = {
    ft8: () => { $('ft8-tx-6').value = 'CQ X1DEMO FN74'; $('ft8-now-6').onclick(); },
    js8: () => $('js8-cq').onclick(), auto: () => { $('js8-auto').checked = true; $('js8-auto').onchange(); },
    autoOff: () => { $('js8-auto').checked = false; $('js8-auto').onchange(); },
    sstv: () => $('sstv-arm').onclick(), psk: () => { $('kbd-text').value = 'CQ CQ DE X1DEMO'; $('kbd-form').handlers.submit(press); },
    pskQueue: () => { $('kbd-text').value = 'LATER'; $('kbd-queue').onclick(); },
    olivia: () => { $('olivia-text').value = 'CQ CQ'; $('olivia-form').handlers.submit(press); }, nbems: () => $('nbems-send').onclick(),
    cw: () => ctx.app.cw('CQ CQ CQ DE X1DEMO X1DEMO K'), preset: () => swallow(ctx.pmrCw.fill(0)),
    beacon: () => swallow(w.settings.step(w.s, 0x101F, 1)), beaconOff: () => swallow(w.settings.set(w.s, 0x101F, 0)), aprs: () => swallow(w.settings.set(w.s, 0x4220, 5)),
    restore: () => swallow(w.settings.restore(w.s, { changes: [{ item: 0x1000, value: 3, label: 'a' }, { item: 0x1000, value: 4, label: 'b' }, { item: 0x4220, value: 5, label: 'APRS beacon', tx: true }] }, true)),
    vox: () => swallow(w.settings.set(w.s, 0x41FA, 1)), acall: () => swallow(w.panel.press('1')),
    sat: () => $('sat-start').handlers.click(), satOff: () => $('sat-stop').handlers.click(), slow: () => swallow(w.settings.refresh(w.s, 0x1000)),
  };
  return w;
}

// which of the radio's sources each press starts
const SRC = { ft8: 'ft8', js8: 'js8', auto: 'auto', sstv: 'sstv', psk: '3', olivia: '4', nbems: '3', cw: '1', preset: '1', beacon: 'beacon', aprs: 'aprs', restore: 'aprs', vox: 'vox', acall: 'acall' };
const SETTINGS = ['beacon', 'aprs', 'vox', 'acall', 'sat'];   // the page has no stop for these once they are on the wire

// One order, the same for a seed every time. bad(what): something the page must never do.
async function order(seed, bad) {
  let x = (seed * 2654435761 + 12345) >>> 0;
  const rnd = () => { x ^= x << 13; x >>>= 0; x ^= x >>> 17; x ^= x << 5; x >>>= 0; return x / 4294967296; };
  const w = world(); w.rnd = rnd; await w.connect();
  const R = w.radio, pick = a => a[Math.floor(rnd() * a.length)], lossy = rnd() < 0.25;
  const names = Object.keys(w.press), few = [pick(names), pick(names), pick(names), 'slow'];
  let since = {}, last = null, stops = 0, checked = 0;   // since: the presses of each source after the last Stop (or loss)
  const mark = (why, at) => { since = {}; last = { why, at: at === undefined ? w.log.length : at, op: w.op }; checked = Math.min(checked, last.at); };
  // every start on the wire after a Stop was pressed after it
  const check = () => {
    for (; checked < w.log.length; checked++) {
      const e = w.log[checked];
      if (e.k !== 'frame' || !e.start || !last || checked < last.at || e.start === 'sat' || e.wasOn) continue;
      if ((e.start === '3' && since.nbems) || (e.start === '1' && since[1])) continue;   // a form goes in pieces, CW a word a frame
      if (e.start === '1' && last.why === 'control was given back') continue;   // a word after CONTROL 0: the radio reads that first and refuses it
      if (since[e.start] > 0) since[e.start]--; else bad('a start went out after ' + last.why + ': ' + e.start);
    }
  };
  // the sends the page put on the wire that nothing has ended yet, by the frames alone
  const open = () => {
    const o = {};
    for (const e of w.log) {
      if (e.k !== 'frame') continue;
      if (e.start && !SETTINGS.includes(e.start) && e.start !== 'auto' && !e.x.refused) o[e.start] = e;
      if (e.stop) delete o[e.stop];
      if (e.type === 'CONTROL' && !e.f.want) for (const k of Object.keys(o)) delete o[k];
    }
    return R.control ? Object.entries(o).filter(([k, e]) => R.inbox.includes(e.x) || R.run[k]).map(([k]) => k) : [];
  };
  const n = 10 + Math.floor(rnd() * 25);
  for (let i = 0; i < n; i++) {
    w.op++; const d = rnd();
    if (d < 0.38) {
      const name = rnd() < 0.7 ? pick(few) : pick(names), s = SRC[name];
      if (s) since[s] = (since[s] || 0) + 1;
      if (name === 'nbems') since.nbems = 1;
      w.press[name]();
    } else if (d < 0.58) {
      stops++; check();
      const live = open(), from = w.log.length;
      if (rnd() < 0.5 && w.hub.sending()) w.app.button(); else w.app.esc();
      mark('a Stop', from);
      const sent = w.log.slice(from).filter(e => e.k === 'frame' && e.stop).map(e => e.stop);
      for (const k of live) if (!sent.includes(k)) bad('a Stop sent no stop for ' + k);
    } else if (d < 0.86) {
      R.lose = lossy ? 0.3 : 0; R.refuse = rnd() < 0.2 ? 0.7 : 0;
      R.step(1 + Math.floor(rnd() * 8));
      if (rnd() < 0.3) R.drain(8);
      if (rnd() < 0.05) R.end(pick(['ft8', 'js8', 'sstv']));
      R.keyed(); await R.deliver(rnd() < 0.5);
    } else if (d < 0.92) await w.advance(pick([50, 300, 1100, 3500]));
    else if (d < 0.945) { R.controlEnds(); w.push([w.T.ACCESS, { access: w.O.Access.LISTEN, reason: 6 }]); await R.deliver(false); mark('control was lost'); }
    else if (d < 0.965) { w.s.giveControl(); mark('control was given back'); }
    else if (d < 0.985) w.s.askControl();
    else {
      w.s.lost('lost'); await settle();
      if (w.reqs.some(q => !q.end)) bad('a request did not end with the link');
      await w.connect(); w.log.length = 0; checked = 0; mark('the link dropped');
    }
    if (rnd() < 0.8) await settle(2);
    check();
  }
  // the radio answers everything now, and nothing more is pressed
  w.op++; await w.quiet(); check();
  if (w.reqs.some(q => !q.end)) bad('a request never ended');
  if (last) for (const q of w.reqs) if (q.start && q.end === 'back' && q.op > Math.max(last.op, w.soft === undefined ? -1 : w.soft)) bad('a start pressed after the last Stop was taken back: ' + q.start);
  const live = () => ['ft8', 'js8', 'sstv', 1, 3, 4].filter(k => R.run[k]);
  if (live().length && !w.hub.sending()) bad('shows nothing, the radio sends ' + live());
  // CW: a word the radio refused as control ended still counts as queued on the page, until a Stop or the radio's next word
  if (!lossy && !live().length && w.hub.sending() && w.hub.current().id !== 'cw') bad('shows ' + w.label() + ', the radio is idle');
  // one more Stop, answered, always ends at an idle radio and an idle button
  w.app.esc(); await w.quiet();
  if (live().length) bad('the radio sends after the last Stop: ' + live());
  if (w.hub.sending()) bad('still shows ' + w.label() + ' after the last Stop');
  return stops;
}

test('150 random orders of presses, Stops, answers, refusals, losses and links: nothing starts after a Stop, and every send on the wire gets its stop', async () => {
  const found = new Map(); let stops = 0;
  for (let seed = 1; seed <= 150; seed++) stops += await order(seed, what => { if (!found.has(what)) found.set(what, []); found.get(what).push(seed); });
  assert.deepEqual([...found].map(([what, seeds]) => what + ' (seeds ' + [...new Set(seeds)].slice(0, 5).join(', ') + ')'), []);
  assert.ok(stops > 400, stops + ' Stops');
});
