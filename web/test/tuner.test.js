'use strict';
const test = require('node:test');
const assert = require('node:assert/strict');
const O = require('../oproto.js');
const U = require('../tuner.js');

const fr = (state, end, band = 5, swr_x100 = 0, readings = 0) => ({ state, band, swr_x100, readings, end });

test('TUNER_STATE decodes state, band, last SWR, readings and the end reason', () => {
  assert.equal(O.T.TUNER_STATE, 0xA8); assert.equal(O.NAMES[0xA8], 'TUNER_STATE'); assert.equal(O.Cap.TUNER, 1 << 23);
  assert.ok(O.RADIO_TYPES.has(O.T.TUNER_STATE));
  const p = Uint8Array.from([1, 5, 0x02, 0x01, 0xE8, 0x03, 1]);   // as firmware/test/test_oproto.c's round trip
  const m = O.decodePayload(O.T.TUNER_STATE, p);
  assert.deepEqual(m, { state: 1, band: 5, swr_x100: 0x0102, readings: 1000, end: 1 });
  assert.deepEqual(Array.from(O.encodePayload(O.T.TUNER_STATE, m)), Array.from(p));
  assert.throws(() => O.decodePayload(O.T.TUNER_STATE, p.subarray(0, 6)));
  const t = new U.Tracker(); t.setOn(1); t.state(m);
  assert.deepEqual(t.summary(), { t: 'matched', text: 'Matched', state: 'matched', band: '20 m', swr: '2.58', readings: 1000, end: 'Matched' });
});

test('each T: unknown, off, on, tuning, matched, failed', () => {
  const t = new U.Tracker();
  assert.equal(t.t(), 'unknown');                       // the on setting not read yet
  assert.equal(t.setOn(0), 'off');
  assert.equal(t.state(fr(0, 0)), 'off');               // off: dim, whatever the relays
  assert.equal(t.setOn(1), 'on');
  assert.equal(t.state(fr(2, 0)), 'tuning');
  assert.equal(t.state(fr(1, 1, 5, 130, 44)), 'matched');
  assert.equal(t.state(fr(2, 0)), 'tuning');
  assert.equal(t.state(fr(0, 3, 5, 410, 160)), 'failed');
  assert.equal(t.summary().end, 'No match: bypassed');
  assert.equal(t.summary().swr, '4.10');
});

test('failed holds until a match, a band change, off, or a later tune ends otherwise', () => {
  for (const e of U.FAILED) {
    const t = new U.Tracker(); t.setOn(1); t.state(fr(2, 0));
    assert.equal(t.state(fr(0, e)), 'failed', 'end ' + e);
  }
  const t = new U.Tracker(); t.setOn(1); t.state(fr(2, 0)); t.state(fr(0, 5));
  assert.equal(t.state(fr(0, 5, 5, 0, 7)), 'failed');   // a readings-only push
  assert.equal(t.state(fr(0, 5, 6)), 'on');             // a band change (the radio's recall clears it)
  t.state(fr(2, 0, 6)); t.state(fr(0, 7, 6));
  assert.equal(t.t(), 'failed');
  assert.equal(t.state(fr(2, 0, 6)), 'tuning');
  assert.equal(t.state(fr(0, 15, 6)), 'failed');        // a start refused (busy): the T as it was
  assert.equal(t.state(fr(1, 2, 6)), 'matched');        // a stored match recalled
  assert.equal(t.state(fr(0, 2, 7)), 'on');
  t.state(fr(2, 0, 7)); t.state(fr(0, 4, 7));
  assert.equal(t.setOn(0), 'off');
  assert.equal(t.setOn(1), 'on');                       // off clears it, as the radio's bypass does
  const n = new U.Tracker(); n.setOn(1);
  assert.equal(n.state(fr(2, 0)), 'tuning');
  assert.equal(n.state(fr(0, 13)), 'on');               // no tuner on this model: a refusal, not a failed tune
});

test('end reasons, bands and SWR in words', () => {
  assert.equal(U.ENDS.length, 17);
  assert.equal(U.endText(0), 'none'); assert.equal(U.endText(6), 'TX not allowed here'); assert.equal(U.endText(40), 'reason 40');
  assert.equal(U.bandText(0), '160 m'); assert.equal(U.bandText(11), '4 m'); assert.equal(U.bandText(255), 'none');
  assert.equal(U.swrText(0), '-'); assert.equal(U.swrText(150), '1.50');
});

test('on/off sends SET_VALUE on Antenna tuner; a refusal leaves the T as it was', async () => {
  const menu = [{ item: 1, kind: 0, label: 'Tuner' }, { item: 566, kind: 3, label: 'ANTENNA TUNER' }, { item: 568, kind: 4, label: 'Tuner accepts SWR' }];
  const items = U.find(menu);
  assert.deepEqual([items.on.item, items.accept.item], [566, 568]);
  const sent = [];
  let refuse = false;
  const session = { request(type, f, want) {
    sent.push([type, f.item, f.value, want[0]]);
    return refuse ? Promise.reject(new Error('Refused while transmitting')) : Promise.resolve({ item: f.item, value: f.value, text: f.value ? 'ON' : 'OFF' });
  } };
  const t = new U.Tracker(); t.setOn(0);
  const r = await U.setOn(session, items, true);
  t.setOn(r.value);
  assert.equal(t.t(), 'on');
  assert.deepEqual(sent, [[O.T.SET_VALUE, 566, 1, O.T.SETTING]]);
  refuse = true;
  await assert.rejects(U.setOn(session, items, false), /Refused while transmitting/);
  assert.equal(t.t(), 'on');                            // the radio said no: still on
  await assert.rejects(U.setOn(session, {}, true), /Antenna tuner/);
  assert.equal(sent.length, 2);
});

test('the session keeps the last TUNER_STATE and emits it', async () => {
  const { Session } = require('../link.js');
  const dec = new O.Decoder();
  const tr = { label: 'fake', open: async () => {}, close: async () => {},
    write(bytes) {
      for (const f of dec.feed(bytes, 0)) if (f.type === O.T.HELLO) queueMicrotask(() => tr.onData(O.encode(O.T.HELLO_ACK, f.seq,
        { major: 1, minor: 6, max_payload: O.PAYLOAD_MAX, model: 1, variant: 0, caps: O.Cap.TUNER, access: O.Access.LISTEN })));
    } };
  const s = new Session(tr, { name: 'node test', now: () => 5000, utc: () => 0 });
  await s.open();
  assert.equal(s.tuner, null);
  const got = [];
  s.on('tuner', f => got.push(f));
  tr.onData(O.encode(O.T.TUNER_STATE, 0, fr(0, 3, 9, 390, 160)));
  await new Promise(r => setImmediate(r));
  assert.deepEqual(got, [fr(0, 3, 9, 390, 160)]);
  assert.deepEqual(s.tuner, fr(0, 3, 9, 390, 160));
  await s.close();
});
