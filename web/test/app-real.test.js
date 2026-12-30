'use strict';
// What tools/app-real found on the pretend radio: a restore that set the clock back, a lost link told as a refusal, and a
// channel file read back unchanged that counted as changes.
const test = require('node:test');
const assert = require('node:assert/strict');
const C = require('../channels.js');
const L = require('../link.js');
const O = require('../oproto.js');
const S = require('../settings.js');
const { DemoRadio, DemoTransport } = require('../demo.js');

async function linked() {   // a page with control of the demo radio, and what it asked to have written
  const radio = new DemoRadio(), t = new DemoTransport({ radio }), s = new L.Session(t), asked = [];
  const handle = radio.handle.bind(radio);
  radio.handle = (fr, now) => { if ([O.T.SET_VALUE, O.T.SET_TEXT, O.T.CHAN_SET].includes(fr.type)) { asked.push(fr.type); if (asked.length === radio.pullAt) { t.pull(); return null; } } return handle(fr, now); };
  await s.open();
  radio.acceptNext = true; await s.askControl();
  for (let i = 0; i < 100 && s.access !== O.Access.CONTROL; i++) await new Promise(r => setTimeout(r, 10));
  assert.equal(s.access, O.Access.CONTROL);
  return { radio, s, asked };
}

test('a restore never sets the clock back to the file\'s time', async () => {
  const { radio, s } = await linked(), st = new S.Settings();
  try {
    await st.read(s);
    const file = st.backup();
    for (const item of [4123, 4124, 4125]) { assert.ok(file.some(r => r.item === item)); const i = st.byId.get(item); i.value = Object.assign({}, i.value, { value: 17, text: '17' }); }
    const p = st.plan(file);
    assert.deepEqual([p.changes.length, p.missing.length], [0, 0]);
  } finally { await s.close(); radio.disconnect(); }
});

test('settings: a link lost in the middle of a restore is said so, and nothing is called refused', async () => {
  const { radio, s } = await linked(), st = new S.Settings();
  try {
    await st.read(s);
    const file = st.backup(), rows = file.filter(r => [16563, 16743, 16941, 16692, 16943].includes(r.item));
    for (const r of rows) r.value += 1, r.text = undefined;
    const p = { changes: rows.map(r => ({ item: r.item, label: r.label, value: r.value })) };
    radio.pullAt = 3;
    const r = await st.restore(s, p, true);
    assert.deepEqual([r.done, r.lost, r.errors.length], [2, 3, 0]);
    assert.match(S.restored(r), /^Set 2\. The link to the radio was lost, so 3 more may not be set\./);
  } finally { radio.disconnect(); }
});

test('channels: a link lost in the middle of a write counts what was not confirmed', async () => {
  const { radio, s } = await linked(), r = await C.readAll(s), work = r.chans.map(c => Object.assign({}, c));
  for (let i = 20; i < 26; i++) work[i] = { index: i, rx_hz: 145000000 + i * 12500, tx_hz: 145000000 + i * 12500, mode: 5, name: 'N' + i };
  radio.pullAt = 3;
  const out = await C.writeChanged(s, r.chans, work, r.proto, r.info);
  assert.deepEqual([out.stored.length, out.errors.length, out.lost], [2, 0, 4]);
  for (const b of out.stored) work[b.index] = Object.assign({}, b);
  assert.equal(C.changed(r.chans, work).length, 4);   // these are still to write
});

test('a channel file read back unchanged changes nothing, and keeps what a file has no word for', () => {
  const info = { count: 1000, name_len: 12, raw_len: 4, fields: 0xFFFFFFFF >>> 0, tones: new Uint8Array(7).fill(255), dcs: new Uint8Array(13).fill(255), ranges: [[100000, 470000000]], power_dw: [] };
  const old = { index: 3, rx_hz: 146520000, tx_hz: 147120000, mode: 5, rx_tone: 0, tx_tone: 1000, rx_dcs: 0, tx_dcs: 0, name: 'Made up', power_step: 4, watts_dw: 0, flags: O.CF_SKIP, raw: Uint8Array.of(1, 2, 3, 4) };
  const [row] = C.parseCsv(C.exportCsv([old]), info, null);
  assert.equal(row.error, undefined);
  const back = C.overStored(row.chan, old);
  assert.deepEqual(C.changed({ 0: old }, [back]).length, 0);
  const bare = Object.assign({}, old); delete bare.rx_dcs; delete bare.tx_dcs;   // a PMR-171 keeps no DCS, and sends none
  const [again] = C.parseCsv(C.exportCsv([bare]), info, null);
  const none = Object.assign({}, info, { fields: (info.fields & ~(1 << O.TAG_OF.rx_dcs | 1 << O.TAG_OF.tx_dcs | 1 << O.TAG_OF.step_hz)) >>> 0 });
  assert.equal(C.changed({ 0: bare }, [C.overStored(Object.assign({}, again.chan, { step_hz: 5000 }), bare, none)]).length, 0);   // CHIRP's file has a step on every line
  assert.equal(C.changed({ 0: old }, [C.overStored(Object.assign({}, row.chan, { tx_dcs: 0o23 }), old, info)]).length, 1);   // a radio that keeps it: a change
  // the file's power stands alone: watts from the file aren't mixed with the step the radio holds, nor the other way about
  assert.equal(C.overStored({ index: 3, rx_hz: 1, watts_dw: 50 }, old).power_step, undefined);
  assert.equal(C.overStored({ index: 3, rx_hz: 1, power_step: 9 }, Object.assign({}, old, { watts_dw: 50 })).watts_dw, undefined);
  // into an empty place: as the file has it
  assert.deepEqual(C.overStored(row.chan, { index: 3, rx_hz: 0 }), row.chan);
});

test('a choice in the channel table is filled when it is pressed, and keeps its value', () => {
  const heard = {}, el = { list: [], value: '', add(o) { this.list.push(o); }, replaceChildren(...l) { this.list = l; this.value = ''; }, addEventListener(e, f) { heard[e] = f; } };
  C.lateOptions(el, [['LSB', 0], ['USB', 1], ['FM', 5]], 5, (t, v) => ({ t, v }));
  assert.deepEqual([el.list, el.value], [[{ t: 'FM', v: 5 }], '5']);
  heard.pointerdown(); heard.focus();
  assert.deepEqual([el.list.map(o => o.t), el.value], [['LSB', 'USB', 'FM'], '5']);
});

test('app-real: its guard lets nothing through that transmits, or that the run has not named', () => {
  const { Road } = require('../../tools/app-real/road.js'), r = new Road(null, () => {}), T = O.T;
  const may = (type, f) => r.may({ type, seq: 1, payload: O.encodePayload(type, f) });
  assert.ok(may(T.STATE_GET, {}) && may(T.SET_GET, { item: 0x4000 + 169 }));
  r.settings.add(16563); r.chans.add(100);
  assert.ok(may(T.SET_VALUE, { item: 16563, value: 1 }) && may(T.CHAN_SET, { index: 100, rx_hz: 145000000 }));
  assert.ok(!may(T.SET_VALUE, { item: 0x4000 + 169, value: 0 }) && !may(T.CHAN_SET, { index: 101, rx_hz: 145000000 }));
  assert.ok(!may(T.PTT, { on: 1 }) && !may(T.STATE_SET, { rx_hz: 14100000 }));
  for (const type of [T.TEXT_SEND, T.FT8_SEND, T.JS8_SEND, T.SSTV_SEND, T.WSPR_CTL, T.TUNER_CTL, T.KEY, T.SWEEP, T.PACKET, T.SET_STEP, T.VFO_CTL, T.RESTART, T.FW_UPDATE, T.UPDATE_BEGIN, T.UPDATE_CHUNK])
    assert.ok(!r.may({ type, seq: 1, payload: new Uint8Array(0) }), O.NAMES[type]);
  r.update = true;
  const begin = flags => may(T.UPDATE_BEGIN, { size: 4096, sha256: new Uint8Array(32), first: new Uint8Array(32), model: 6, variant: 0, flags, chunk: 992 });
  assert.ok(begin(0) && !begin(1));   // never the stock path
});

test('the radio pushing its clock every second leaves the page\'s line alone, another row\'s change is said', () => {
  const f = { item: 0x1000 + 29, flags: O.SF.PUSHED, text: '7' };
  assert.equal(S.pushedWords('Time: second', f), '');
  assert.equal(S.pushedWords('Sound / Volume', { ...f, item: 16563 }), 'Sound / Volume changed on the radio: 7.');
  assert.equal(S.pushedWords('Sound / Volume', { ...f, item: 16563, flags: 0 }), '');
});
