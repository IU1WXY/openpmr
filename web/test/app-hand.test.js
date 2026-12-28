// app-hand: what a person does in the app goes out as the radio's own keys and dial (STATE_SET's by), and a program's set
// through the app doesn't. An older radio gets the message it always got.
'use strict';
const test = require('node:test'), assert = require('node:assert'), fs = require('node:fs'), path = require('node:path');
const O = require('../oproto.js'), L = require('../link.js'), S = require('../strip.js');
const src = f => fs.readFileSync(path.join(__dirname, '..', f), 'utf8');
const app = src('app.js');
const cut = (head, end) => { const i = app.indexOf('\n  ' + head); assert.ok(i > 0, head); return app.slice(i, app.indexOf(end, i) + end.length); };

test('STATE_SET carries by after its other fields, and refuses a value the radio would', () => {
  const p = O.encodePayload(O.T.STATE_SET, { rx_hz: 14230000, mode: 0, by: O.By.KEY });
  assert.deepEqual(Array.from(p), [0x45, 0xF0, 0x21, 0xD9, 0x00, 0, 1]);
  assert.deepEqual(O.decodePayload(O.T.STATE_SET, p), { mask: 0x45, rx_hz: 14230000, mode: 0, by: 1 });
  assert.throws(() => O.decodePayload(O.T.STATE_SET, Uint8Array.from([0x40, 3])), e => e.code === O.Err.BAD_VALUE);
  assert.throws(() => O.decodePayload(O.T.STATE_SET, Uint8Array.from([0x80])), e => e.code === O.Err.BAD_VALUE);
});

test('the link sends by only to a radio that knows it', () => {
  const send = (caps2, f) => { let got; L.Session.prototype.setState.call({ has2: c => !!(caps2 & c), request: (t, x) => { got = x; } }, f); return got; };
  const f = { rx_hz: 7100000, by: O.By.DIAL };
  assert.deepEqual(send(O.Cap2.HAND, f), { rx_hz: 7100000, by: 2 });
  assert.deepEqual(send(O.Cap2.HELL | O.Cap2.WSPR, f), { rx_hz: 7100000 });
  assert.equal(f.by, 2, 'the caller\'s fields stay as they were');
});

// The page's own handlers, cut out of app.js, over a session that keeps what it is sent.
function page(caps2, mode) {
  const sent = [], rows = [], held = [];
  const session = { has2: c => !!(caps2 & c),
    setState: f => { sent.push(f); return new Promise(r => held.push(() => r(Object.assign({ mode, rx_hz: 7100000 }, f)))); },
    request: async (t, f) => { rows.push(f.value); return f; } };
  const win = {}, ui = { step: { value: '1000' }, freq: { value: '', addEventListener(ev, fn) { if (ev === 'keydown') this.key = fn; }, blur() {} }, mode: { value: '0' }, sideband: { value: '0' } };
  const at = app.indexOf('  window.pmrTune = {'), tuneLine = app.slice(at, app.indexOf('\n', at)) + '\n';
  const p = new Function('O', 'S', 'ui', 'session', 'state', 'window', 'localStorage', 'SIDE_KEY', `
    let wanted = null, busy = false, stepDown = 0, powerNo = {}, sideKept = {};
    const control = () => true, showState = () => {}, showMode = () => {}, sayPower = () => {}, rowSaid = () => {}, say = () => {}, fmtHz = h => String(h);
    ${cut('function setState(fields)', '\n  }\n')} ${cut('function tune(dir)', '\n  }\n')} ${cut('function parseFreq(text)', '\n  }\n')}
    ${cut("ui.freq.addEventListener('keydown'", '\n  });\n')} ${cut('ui.mode.onchange = ', '\n  };\n')} ${cut('ui.sideband.onchange = ', '\n  };\n')} ${tuneLine}
    return { tune };`)(O, S, ui, session, { mode, rx_hz: 7100000 }, win, { setItem() {} }, 'k');
  const settle = async () => { for (let i = 0; i < 6; i++) { while (held.length) held.shift()(); await new Promise(r => setImmediate(r)); } };
  return { p, ui, win, sent, rows, settle, type: v => { ui.freq.value = v; ui.freq.key({ key: 'Enter', stopPropagation() {} }); } };
}

test('a sideband tap, a typed frequency and a tune link are KEY; the dial is DIAL', async () => {
  const w = page(O.Cap2.HAND, 1);
  w.ui.sideband.value = '0'; w.ui.sideband.onchange(); await w.settle();
  w.type('14.230'); await w.settle();
  w.win.pmrTune.set({ rx_hz: 7185000, mode: 0 }); await w.settle();
  w.win.pmrTune.set({ rx_hz: 7186000, by: 2 }); await w.settle();
  w.p.tune(1); await w.settle();
  assert.deepEqual(w.sent, [{ mode: 0, by: 1 }, { rx_hz: 14230000, by: 1 }, { by: 1, rx_hz: 7185000, mode: 0 }, { by: 2, rx_hz: 7186000 }, { rx_hz: 7187000, by: 2 }]);
});

test('a dial step on a typed frequency that still waits goes out as typed', async () => {
  const w = page(O.Cap2.HAND, 1);
  w.ui.sideband.onchange();   // on its way: the next two wait
  w.type('14.230'); w.p.tune(1); await w.settle();
  assert.deepEqual(w.sent, [{ mode: 0, by: 1 }, { rx_hz: 14231000, by: 1 }]);
});

test('a mode picked: the new radio chooses the side; an older one is still sent USB for FT8', async () => {
  const row = O.RADIO_MODES.indexOf('FT8');
  for (const [caps2, want] of [[O.Cap2.HAND, []], [0, [{ mode: 1 }]]]) {
    const w = page(caps2, 0);
    w.ui.mode.value = String(row); w.ui.mode.onchange(); await w.settle();
    assert.deepEqual([w.rows, w.sent], [[row], want]);
  }
});

test('the page\'s band lists and dial are a person\'s; the rigctld server\'s sets are a program\'s', () => {
  for (const f of ['ft8-ui.js', 'js8-ui.js', 'wspr-ui.js']) assert.match(src(f), /setState\(Object\.assign\(\{ rx_hz: hz, tx_hz: hz, by: O\.By\.KEY \}/, f);
  assert.match(src('wefax-ui.js'), /setState\(\{ rx_hz: e\.hz, by: O\.By\.KEY \}\)/);
  assert.ok(src('screen.js').includes('pmrTune.set({ rx_hz: to, by: ' + O.By.DIAL + ' })'));
  assert.ok(!/\bby\b\s*:/.test(src('rigctl.js')), 'rigctl.js names no by');
});
