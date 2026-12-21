'use strict';
// rigctl.js: the page's answers to the app's rigctld server (app/src/rigctld.rs), on the demo radio and a stub session.
const test = require('node:test');
const assert = require('node:assert/strict');
const O = require('../oproto.js');
const R = require('../rigctl.js');
const { Session } = require('../link.js');
const { DemoRadio, DemoTransport } = require('../demo.js');

const flush = () => new Promise(r => setImmediate(r));

// The demo radio through a Session, with window.pmrRig's shape: control and the PTT keep-alive as app.js uses them.
async function demo() {
  const clock = { t: 1000 };
  const radio = new DemoRadio();
  const tr = new DemoTransport({ radio, now: () => clock.t, auto: false });
  const s = new Session(tr, { name: 'node test', now: () => clock.t });
  await s.open();
  const rig = {
    session: () => s,
    control: () => s.connected && s.access === O.Access.CONTROL,
    ptt: on => { if (on) s.pttOn(); else s.pttOff(); return s.keep.held === on; },
  };
  return { clock, radio, s, rig };
}
// Runs a request while the demo's clock and frames move.
async function ask(d, req) {
  const p = R.answer(d.rig, req);
  for (let i = 0; i < 20; i++) { d.clock.t += 20; d.radio.tick(d.clock.t); await flush(); }
  return p;
}

test('state, a set that needs control, and meters with their age', async () => {
  const d = await demo();
  const st = (await ask(d, { id: 1, op: 'state' })).answer;
  assert.deepEqual(Object.keys(st).sort(), ['filter_hz', 'flags', 'mode', 'rx_hz', 'tx_hz']);
  assert.deepEqual(await ask(d, { id: 2, op: 'set_state', fields: { rx_hz: 7074000 } }), { error: { why: 'control' } });
  d.s.askControl(); await flush(); d.radio.operatorAccept(); await flush();
  const set = (await ask(d, { id: 3, op: 'set_state', fields: { rx_hz: 7074000, mode: 7 } })).answer;
  assert.equal(set.rx_hz, 7074000);
  assert.equal(set.mode, 7);
  assert.deepEqual(await ask(d, { id: 4, op: 'meters' }), { answer: {} }); // no METERS yet
  await d.s.subscribe(O.Stream.METERS, 5, 0);
  for (let i = 0; i < 20; i++) { d.clock.t += 20; d.radio.tick(d.clock.t); await flush(); }
  const m = (await R.answer(d.rig, { id: 5, op: 'meters' })).answer;
  assert.ok(typeof m.signal_dbm_x10 === 'number' && typeof m.swr_x100 === 'number' && m.age_ms >= 0 && m.age_ms < 1000);
});

test('PTT keys through the session and waits for the radio', async () => {
  const d = await demo();
  assert.deepEqual(await ask(d, { id: 1, op: 'ptt', on: true }), { error: { why: 'control' } });
  d.s.askControl(); await flush(); d.radio.operatorAccept(); await flush();
  assert.deepEqual(await ask(d, { id: 2, op: 'ptt', on: true }), { answer: { on: true } });
  assert.equal(d.s.keep.held, true);
  assert.deepEqual(await ask(d, { id: 3, op: 'ptt', on: false }), { answer: { on: false } });
  assert.equal(d.s.keep.held, false);
  assert.equal(d.s.handlers.ptt === undefined || d.s.handlers.ptt.length === 0, true, 'no PTT handler left behind');
});

test('no link, a radio error and an unknown op', async () => {
  assert.deepEqual(await R.answer({ session: () => null }, { id: 1, op: 'state' }), { error: { why: 'link' } });
  const err = new O.OprotoError(7, 'busy');
  const s = { connected: true, getState: () => Promise.reject(err), request: () => Promise.reject(new Error('The radio did not answer SET_GET within 1000 ms.')) };
  const rig = { session: () => s, control: () => true };
  assert.deepEqual(await R.answer(rig, { id: 2, op: 'state' }), { error: { why: 'radio', code: 7 } });
  assert.deepEqual(await R.answer(rig, { id: 3, op: 'get_setting', item: 0x4236 }), { error: { why: 'timeout' } });
  assert.deepEqual(await R.answer(rig, { id: 4, op: 'nonsense' }), { error: { why: 'page' } });
});

// A session stub that answers PTT as told: the TX gate's refusal, or nothing.
function stub(reply) {
  const handlers = {};
  const s = { connected: true, ptt: { on: 0 }, on(ev, fn) { (handlers[ev] = handlers[ev] || []).push(fn); return s; },
    off(ev, fn) { handlers[ev] = (handlers[ev] || []).filter(h => h !== fn); return s; }, handlers };
  const presses = [];
  const rig = { session: () => s, control: () => true,
    ptt: on => { presses.push(on); if (on && reply) setImmediate(() => (handlers.ptt || []).forEach(h => h(reply))); return true; } };
  return { s, rig, presses, handlers };
}

test('a refused key-up says why; one with no answer is let go', async () => {
  const no = stub({ on: 0, reason: 1, txcheck: 2 });
  assert.deepEqual(await R.answer(no.rig, { id: 1, op: 'ptt', on: true }), { error: { why: 'refused', reason: 1 } });
  assert.deepEqual(no.presses, [true, false]);
  assert.equal(no.handlers.ptt.length, 0);
  const quiet = stub(null);
  const t0 = Date.now();
  assert.deepEqual(await R.answer(quiet.rig, { id: 2, op: 'ptt', on: true }), { error: { why: 'timeout' } });
  assert.ok(Date.now() - t0 >= 900);
  assert.deepEqual(quiet.presses, [true, false], 'a key-up the radio never answered is released');
});

test('the setting is off by default and keeps its port', () => {
  const mem = { v: {}, getItem(k) { return this.v[k] || null; }, setItem(k, x) { this.v[k] = x; } };
  assert.deepEqual(R.load(mem), { on: false, port: 4532 });
  mem.setItem(R.KEY, JSON.stringify({ on: true, port: 4600 }));
  assert.deepEqual(R.load(mem), { on: true, port: 4600 });
  mem.setItem(R.KEY, 'not json');
  assert.deepEqual(R.load(mem), { on: false, port: 4532 });
});
