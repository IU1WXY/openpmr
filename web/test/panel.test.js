'use strict';
// app-panel-model: the front panel by model and variant, the keys' KEY codes, and the reversed brightness rows.
const test = require('node:test');
const assert = require('node:assert/strict');
const O = require('../oproto.js');
const S = require('../settings.js');
const TABLE = require('../settings-table.js');

const keysOf = p => p.blocks.flatMap(g => g.rows.flat());
const linkedOf = p => keysOf(p).filter(S.keyLinked);

test('the PMR-171 (model 6, variant 0) is laid out as on the radio, with every key KEY carries but the encoder, once each', () => {
  const p = S.panelFor({ model: 6, variant: 0 });
  assert.ok(p);
  const [left, right, knob] = p.blocks;
  assert.deepEqual(left.rows, [['POWER', 'BAND', 'SPLIT'], ['1', '2', '3'], ['4', '5', '6'], ['7', '8', '9'], ['PTT', '0', '.']]);
  assert.deepEqual(right.rows, [['AF', 'RF', 'RX'], ['MODE', 'UP', 'TUNE'], ['LEFT', 'MENU', 'RIGHT'], ['AB', 'DOWN', 'NR'], ['DSP', 'PA', 'BW']]);
  assert.deepEqual(knob.rows, [['KNOB']]);
  assert.ok(knob.knob);
  const keys = keysOf(p);
  assert.equal(keys.length, 31);   // 30 keys and the knob press
  assert.equal(new Set(keys).size, keys.length);
  assert.deepEqual([...linkedOf(p)].sort(), Object.keys(O.KEYS).filter(k => k !== 'ENCODER').sort());
  assert.deepEqual(keys.filter(k => !S.keyLinked(k)).sort(), ['.', 'AB', 'DSP', 'NR', 'POWER', 'PTT', 'RX', 'SPLIT', 'TUNE'].sort());
  assert.equal(S.keyLabel('KNOB'), 'Knob press');
  assert.equal(S.keyLabel('RX'), 'R/X');
  assert.ok(!S.keyLinked('ENCODER'));
  for (const g of p.blocks) for (const r of g.rows) assert.ok(r.length <= 3, g.label + ': three keys a row at most, to fit 390 px');
});

test('a key with no link id does nothing and says so; PTT and TUNE never reach the link', async () => {
  const sent = [];
  const panel = new S.Panel({ request(type, f) { sent.push(f); return Promise.resolve({}); } });
  for (const name of ['POWER', 'SPLIT', 'RX', 'AB', 'DSP', 'NR', '.', 'PTT', 'TUNE']) {
    assert.ok(!(name in O.KEYS), name);
    await assert.rejects(panel.press(name), /No key/);
    await assert.rejects(panel.hold(name), /No key/);
    assert.match(S.keyNote(name), /the app has no/);
  }
  assert.equal(sent.length, 0);
  assert.match(S.keyNote('PTT'), /keys up the radio/);
  assert.match(S.keyNote('TUNE'), /keys up the radio/);
});

test('an unknown model or variant has no panel', () => {
  for (const r of [{ model: 0, variant: 0 }, { model: 6, variant: 1 }, { model: 255, variant: 0 }, null, undefined]) assert.equal(S.panelFor(r), null);
});

test('each key sends its KEY code: press, hold and release; the knob turns as ENCODER', async () => {
  const sent = [];
  const session = { request(type, f, want) { sent.push({ type, f, want }); return Promise.resolve({}); } };
  const panel = new S.Panel(session);
  for (const name of linkedOf(S.panelFor({ model: 6, variant: 0 }))) {
    sent.length = 0;
    await panel.press(name); await panel.hold(name); await panel.release(name);
    assert.deepEqual(sent.map(m => [m.type, m.f.key, m.f.action]), [[O.T.KEY, O.KEYS[name], O.KeyAction.PRESS],
      [O.T.KEY, O.KEYS[name], O.KeyAction.HOLD], [O.T.KEY, O.KEYS[name], O.KeyAction.RELEASE]], name);
    assert.deepEqual(sent[0].want, [O.T.KEY_DONE]);
  }
  assert.equal(O.KEYS.KNOB, 0x21);
  sent.length = 0;
  await panel.turn(-2);
  assert.deepEqual([sent[0].f.key, sent[0].f.action, sent[0].f.steps], [0x20, O.KeyAction.TURN, -2]);
  await assert.rejects(panel.press('PTT'), /No key PTT/);
});

test('Brightness and LED brightness: shown as the top minus the stored value, and typed back the same way', () => {
  const rev = TABLE.rows.filter(r => r[13]).map(r => r[4]).sort();
  assert.deepEqual(rev, ['Brightness', 'LED brightness']);
  const st = new S.Settings();
  for (const id of [0x4000 + 497, 0x4000 + 496]) {
    const i = { item: id, kind: 2, value: { value: 0, min: 0, max: 5 }, desc: { step: 1, unit: '' } };
    assert.equal(S.shownValue(i, 0), 5);          // stored 0 is the brightest, shown 5
    assert.equal(S.shownValue(i, 5), 0);
    assert.equal(S.shownValue(i, 5, true), 0);    // typed 5 stores 0
    assert.equal(S.shownValue(i, 2, true), 3);
    const c = st.controlOf(i);
    assert.deepEqual([c.kind, c.min, c.max, c.step], ['number', 0, 5, 1]);
  }
  const swr = { item: 0x4000 + 426, kind: 2, value: { value: 3, min: 2, max: 10 }, desc: { step: 1 } };   // a row not reversed
  assert.equal(S.shownValue(swr, 3), 3);
  assert.equal(S.shownValue(swr, 4, true), 4);
});
