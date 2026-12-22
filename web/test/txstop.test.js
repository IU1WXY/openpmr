'use strict';
// nav-stop: the one stop (txstop.js). Every sender reports its start and end there; the bar's transmit button names the
// one sending and stops it on a click or Esc; the per-mode stop buttons are gone; no send ends without a line saying so.
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs'), path = require('node:path'), vm = require('node:vm');
const { Hub, NAMES } = require('../txstop.js');
const read = f => fs.readFileSync(path.join(__dirname, '..', f), 'utf8');

const ALL = ['ptt', 'ft8', 'js8', 'cw', 'olivia', 'text', 'nbems', 'sstv'];   // the sources the page can stop
function hubWith() {
  const h = new Hub(), called = [];
  for (const id of ALL) h.source(id, () => called.push(id));
  return { h, called };
}

test('idle the button reads Hold to transmit; each source fills it with its name, and the one stop calls its stop', () => {
  for (const id of ALL) {
    const { h, called } = hubWith();
    assert.equal(h.label(), 'Hold to transmit');
    assert.equal(h.sending(), false);
    h.report(id, true, null, 0);
    assert.equal(h.current().id, id);
    assert.equal(h.label(), id === 'ptt' ? 'Transmitting. Release to stop' : 'Sending ' + NAMES[id] + '. Stop');
    const r = h.stop(10);
    assert.deepEqual(r, { stopped: [id], cannot: [], failed: [] });
    assert.deepEqual(called, [id]);
    assert.equal(h.sending(), false);
    assert.equal(h.label(), 'Hold to transmit');
    assert.equal(h.take(), 'Stopped ' + NAMES[id] + '.');
  }
});

test('FT4 on the FT8 panel is named FT4; with two sending the button names the later and stops both', () => {
  const { h, called } = hubWith();
  h.report('ft8', true, 'FT4', 0);
  assert.equal(h.label(), 'Sending FT4. Stop');
  h.report('cw', true, null, 1);
  assert.equal(h.label(), 'Sending CW. Stop');
  h.report('ft8', true, 'FT4', 2);   // a repeat report changes nothing
  assert.equal(h.current().id, 'cw');
  h.stop(3);
  assert.deepEqual(called.sort(), ['cw', 'ft8']);
  assert.equal(h.sending(), false);
});

test('no send ends silently: an end the stop did not ask for leaves a line naming the source', () => {
  const { h } = hubWith();
  h.report('js8', true, null, 0);
  h.report('js8', false, null, 5);   // the radio ended the run, or the link dropped
  assert.equal(h.take(), 'Sending JS8 ended.');
  assert.equal(h.take(), '', 'said once');
  h.report('ptt', true, null, 6); h.report('ptt', false, null, 7);   // a released PTT says nothing more
  assert.equal(h.take(), '');
  assert.equal(h.report('nbems', false, null, 8), false, 'an end with no start changes nothing');
  const seen = [];
  h.listen(x => seen.push(x.label()));
  h.report('sstv', true, null, 9); h.report('sstv', false, null, 10);
  assert.deepEqual(seen, ['Sending SSTV. Stop', 'Hold to transmit'], 'every change reaches the button');
});

test('the tune and a radio keyed elsewhere show, and the stop says the page cannot end them', () => {
  const { h, called } = hubWith();
  h.report('tune', true, null, 0);
  assert.equal(h.label(), 'Tuning. Stop at the radio');
  assert.equal(h.current().stoppable, false);
  assert.deepEqual(h.stop(1), { stopped: [], cannot: ['tune'], failed: [] });
  assert.match(h.take(), /no stop for the tune: stop it at the radio/);
  assert.equal(h.sending(), true, 'still shown until the radio says the tune ended');
  h.report('tune', false, null, 2);
  assert.equal(h.keyed(500), false, 'TX_STATE within 1 s of the page\'s own end is its tail');
  assert.equal(h.keyed(3000), true);
  assert.equal(h.label(), 'Keyed elsewhere. Stop there');
  h.report('ft8', true, null, 3001);
  assert.equal(h.current().id, 'ft8', 'a page source that starts replaces "keyed elsewhere"');
  assert.equal(h.keyed(3002), false);
  h.stop(3003);
  assert.deepEqual(called, ['ft8']);
  assert.throws(() => h.source('tune', () => {}), /no such source/);
  assert.throws(() => h.report('wspr', true), /no such source/);
});

test('a stop that throws is reported as failed, and the others still stop', () => {
  const h = new Hub(), called = [];
  h.source('ft8', () => { throw new Error('x'); }).source('cw', () => called.push('cw'));
  h.report('ft8', true, null, 0); h.report('cw', true, null, 1);
  assert.deepEqual(h.stop(2), { stopped: ['cw'], cannot: [], failed: ['ft8'] });
  assert.match(h.take(), /The stop of FT8 failed/);
});

test('the per-mode stop buttons are gone; the bar\'s button is the one stop, by click and by Esc', () => {
  const html = read('index.html'), app = read('app.js');
  for (const id of ['ft8-stop', 'js8-stop', 'olivia-stop', 'nbems-stop', 'sstv-stop', 'kbd-stop', 'cw-clear'])
    assert.ok(!html.includes('id="' + id + '"'), id);
  assert.ok(html.indexOf('src="txstop.js"') > 0 && html.indexOf('src="txstop.js"') < html.indexOf('src="app.js"'));
  assert.match(app, /if \(k === 'Escape'\) \{ oneStop\(\); return; \}/);
  assert.match(app, /'pointerdown', e => \{ if \(e\.button !== 0\) return; if \(stopFirst\(\)\)/);
  assert.match(app, /function oneStop\(\) \{ txHub\.stop\(\); releasePtt\(\); \}/);
  assert.equal((app.match(/k === 'Escape'/g) || []).length, 1, 'one Esc handler for the page (the frequency box has its own, to leave the box)');
  // each sender hands its stop to the hub and reports there; none keeps a stop of its own
  const wired = { 'ft8-ui.js': ['ft8'], 'js8-ui.js': ['js8'], 'sstv-ui.js': ['sstv'], 'olivia-ui.js': ['olivia'], 'decoders-ui.js': ['text'],
    'nbems-ui.js': ['nbems'], 'app.js': ['ptt', 'cw'] };
  for (const [f, ids] of Object.entries(wired)) for (const id of ids) {
    assert.match(read(f), new RegExp("\\.source\\('" + id + "'"), f + ' ' + id);
    assert.match(read(f), new RegExp("\\.report\\('" + id + "'"), f + ' ' + id);
  }
  assert.match(app, /\.on\('tuner', f => txHub\.report\('tune', f\.state === 2\)\)/);
  assert.match(app, /txHub\.keyed\(\)/);
  assert.match(read('link.js'), /case T\.TUNER_STATE: this\.tuner = f; this\.emit\('tuner', f\)/);
});

// The panels themselves, in a bare page: the radio's own reports fill the button, and the one stop sends each stop.
function page() {
  const stub = () => { const p = new Proxy(function () {}, { get: (t, k) => (k === Symbol.toPrimitive ? () => '' : k === 'then' ? undefined : p), set: () => true, apply: () => p }); return p; };
  const els = {};
  const el = id => {
    const o = { id, value: '', textContent: '', hidden: false, disabled: false, dataset: {}, children: [], style: {}, handlers: {},
      classList: { toggle() {}, add() {}, remove() {}, contains: () => false }, addEventListener(t, f) { this.handlers[t] = f; } };
    return new Proxy(o, { get: (t, k) => (k in t ? t[k] : stub()) });
  };
  const ctx = { console, TextEncoder, TextDecoder, setTimeout, clearTimeout, setInterval: () => 0, clearInterval() {}, performance: { now: () => 0 }, localStorage: { getItem: () => null, setItem() {} } };
  ctx.window = ctx;
  ctx.document = { getElementById: id => (els[id] = els[id] || el(id)), createElement: () => el(''), querySelector: () => el(''), querySelectorAll: () => [], addEventListener() {} };
  vm.createContext(ctx);
  for (const f of ['oproto.js', 'ft8.js', 'js8.js', 'sstv.js', 'txstop.js', 'ft8-ui.js', 'js8-ui.js', 'sstv-ui.js']) vm.runInContext(read(f), ctx, { filename: f });
  const O = ctx.Oproto, h = {}, sent = [];
  const s = { connected: true, access: O.Access.CONTROL, has: () => true, sent,
    on(n, f) { (h[n] = h[n] || []).push(f); return s; }, emit(n, f) { (h[n] || []).forEach(g => g(f)); },
    send(t, f) { sent.push([t, f]); return 1; }, request(t, f) { sent.push([t, f]); return new Promise(() => {}); } };
  ctx.pmrViews.connected(s);
  return { ctx, O, s, hub: ctx.pmrTxStop };
}

test('FT8, JS8 and SSTV panels: the radio\'s report names the source, the one stop sends its stop, an end says so', () => {
  const cases = [['ft8tx', { run: 1, step: 1, stop: 0, parity: 0, hz: 1000, wd_s: 0, text: 'CQ X1DEMO FN74' }, 'FT8', 'FT8_SEND', f => f.action === 0],
    ['js8tx', { run: 1, step: 1, stop: 0, parity: 0, hz: 1000, wd_s: 0, text: 'X1DEMO: HB' }, 'JS8', 'JS8_SEND', f => f.action === 0],
    ['sstvtx', { state: 2, mode: 0, row: 3, late: 0 }, 'SSTV', 'SSTV_SEND', f => f.action === 0]];
  for (const [ev, on, name, type, isStop] of cases) {
    const { O, s, hub } = page();
    s.emit(ev, on);
    assert.equal(hub.label(), 'Sending ' + name + '. Stop', ev);
    hub.stop();
    const last = s.sent[s.sent.length - 1];
    assert.equal(last[0], O.T[type], ev);
    assert.ok(isStop(last[1]), ev + ' sends a stop');
    assert.equal(hub.sending(), false);
    s.emit(ev, on); hub.take();
    s.emit(ev, Object.assign({}, on, { run: 0, state: 0 }));   // the radio ends it
    assert.equal(hub.take(), 'Sending ' + name + ' ended.', ev);
  }
});
