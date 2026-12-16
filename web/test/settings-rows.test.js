'use strict';
// A-9: one control per settings row, chosen and handled in settings.js, on the demo radio.
const test = require('node:test');
const assert = require('node:assert/strict');
const O = require('../oproto.js');
const { Session } = require('../link.js');
const { DemoRadio, DemoTransport } = require('../demo.js');
const S = require('../settings.js');
const flush = () => new Promise(r => setImmediate(r));
async function ready() {
  const clock = { t: 1000 }, radio = new DemoRadio();
  const s = new Session(new DemoTransport({ radio, now: () => clock.t, auto: false }), { name: 'node test', now: () => clock.t });
  await s.open();
  const st = new S.Settings();
  await st.read(s);
  s.askControl(); await flush(); radio.operatorAccept(); await flush();
  assert.equal(s.access, O.Access.CONTROL);
  return { radio, s, st };
}
const held = (radio, i) => radio.menu.find(m => m.item === i.item).value;
const pick = (st, f) => { const i = st.items.find(f); assert.ok(i, 'the demo has such a row'); return i; };

test('each kind of row gets its control', async () => {
  const { st } = await ready();
  for (const i of st.items.filter(x => x.kind !== 0)) {
    const c = st.controlOf(i);
    if (i.kind === 1 && st.inTable(i)) {
      assert.equal(c.kind, 'select', i.label);
      assert.deepEqual(c.options.map(o => o.text), i.desc.choices);
      assert.equal(c.options[0].value, i.value.min);
      assert.ok(c.options.some(o => o.value === i.value.value), 'the radio\'s value is a choice: ' + i.label);
    } else if (i.kind === 2) assert.equal(c.kind, 'number', i.label);
    else if (i.kind === 1 || i.kind === 3) assert.equal(c.kind, 'steps', i.label);
    else if (i.kind === 4) assert.equal(c.kind, 'none', 'info rows stay read-only: ' + i.label);
    if (c.kind === 'select' || c.kind === 'number') assert.equal(c.needsSet, i.tx, i.label);
  }
});

test('a select and a typed value set on change, and show the radio\'s answer', async () => {
  const { radio, s, st } = await ready();
  const list = pick(st, i => st.controlOf(i).kind === 'select' && !i.tx && i.desc.choices.length > 1);
  const to = st.controlOf(list).options.find(o => o.value !== list.value.value);
  const r = await st.change(s, list.item, String(to.value), 'change');
  assert.deepEqual([r.sent, r.ok], [true, true]);
  assert.equal(held(radio, list), to.value);
  assert.equal(list.value.text, to.text);
  const num = st.byId.get(11);   // UHSDR's number row, 0..100
  assert.equal(st.controlOf(num).kind, 'number');
  assert.ok((await st.change(s, 11, ' 42 ', 'change')).ok);
  assert.equal(held(radio, num), 42);
  const row = pick(st, i => st.inTable(i) && i.kind === 2 && !i.tx && i.value.max < 1000);
  const r2 = await st.change(s, row.item, String(row.value.max + 5), 'change');
  assert.ok(r2.ok, 'a table row clamps, as the radio');
  assert.equal(row.value.value, row.value.max, 'the control gets the radio\'s value');
});

test('a refused or unreadable value goes back to the radio\'s', async () => {
  const { radio, s, st } = await ready();
  const num = st.byId.get(11), before = held(radio, num);
  const r = await st.change(s, 11, '101', 'change');
  assert.deepEqual([r.sent, r.ok, r.error], [true, false, O.ERRORS[O.Err.BAD_VALUE]]);
  assert.equal(num.value.value, before, 'read again from the radio');
  for (const bad of ['', '4.5', 'ten']) {
    const b = await st.change(s, 11, bad, 'change');
    assert.deepEqual([b.sent, b.ok], [false, false], JSON.stringify(bad));
  }
  assert.equal(held(radio, num), before);
  const info = pick(st, i => i.kind === 4);
  assert.equal((await st.change(s, info.item, '1', 'set')).sent, false, 'an info row takes no value');
});

test('a TX row waits for Set, and while keyed gets the radio\'s value back', async () => {
  const { radio, s, st } = await ready();
  for (const kind of ['select', 'number']) {
    const i = pick(st, x => x.tx && st.controlOf(x).kind === kind && x.value.max > x.value.min);
    const before = held(radio, i), to = before === i.value.min ? i.value.min + 1 : i.value.min;
    const w = await st.change(s, i.item, String(to), 'change');
    assert.deepEqual([w.sent, w.wait], [false, true], kind + ': nothing sent on change');
    assert.equal(held(radio, i), before);
    radio.keyed = true;
    const k = await st.change(s, i.item, String(to), 'set');
    radio.keyed = false;
    assert.deepEqual([k.sent, k.ok, k.error], [true, false, O.ERRORS[O.Err.BUSY]], kind);
    assert.equal(i.value.value, before, kind + ': the radio\'s value back');
    assert.ok((await st.change(s, i.item, String(to), 'set')).ok);
    assert.equal(held(radio, i), to, kind + ': set by its Set button');
  }
});

test('the mouse wheel never changes a number field', () => {
  let stopped = 0;
  const ev = target => ({ target, preventDefault: () => { stopped++; } });
  const num = { type: 'number' }, sel = { type: 'select-one' };
  assert.equal(S.wheelGuard(ev(num), num), true, 'the field with focus: the wheel is stopped');
  assert.equal(S.wheelGuard(ev(num), null), false, 'without focus the browser leaves it alone, and the page scrolls');
  assert.equal(S.wheelGuard(ev(sel), sel), false);
  assert.equal(stopped, 1);
});
