'use strict';
// app-panel-model: the front panel by model and variant, the keys' KEY codes, and the reversed brightness rows.
const test = require('node:test');
const assert = require('node:assert/strict');
const O = require('../oproto.js');
const S = require('../settings.js');
const TABLE = require('../settings-table.js');

const keysOf = p => p.groups.flatMap(g => g.rows.flat());

test('the PMR-171 (model 6, variant 0) has every key KEY carries but the encoder, once each, knob press included', () => {
  const p = S.panelFor({ model: 6, variant: 0 });
  assert.ok(p);
  const keys = keysOf(p);
  assert.deepEqual([...keys].sort(), Object.keys(O.KEYS).filter(k => k !== 'ENCODER').sort());
  assert.equal(new Set(keys).size, keys.length);
  assert.ok(keys.includes('KNOB'));
  assert.equal(S.keyLabel('KNOB'), 'Knob press');
  for (const g of p.groups) for (const r of g.rows) assert.ok(r.length <= 3, g.label + ': three keys a row at most, to fit 390 px');
});

test('an unknown model or variant has no panel', () => {
  for (const r of [{ model: 0, variant: 0 }, { model: 6, variant: 1 }, { model: 255, variant: 0 }, null, undefined]) assert.equal(S.panelFor(r), null);
});

test('each key sends its KEY code: press, hold and release; the knob turns as ENCODER', async () => {
  const sent = [];
  const session = { request(type, f, want) { sent.push({ type, f, want }); return Promise.resolve({}); } };
  const panel = new S.Panel(session);
  for (const name of keysOf(S.panelFor({ model: 6, variant: 0 }))) {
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
