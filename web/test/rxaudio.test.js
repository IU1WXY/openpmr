'use strict';
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const O = require('../oproto.js');
const A = require('../rxaudio.js');
const W = require('../rxaudio-worklet.js');

const frameOf = v => new Float32Array(W.FRAME).fill(v);
const maxStep = a => { let m = 0; for (let i = 1; i < a.length; i++) m = Math.max(m, Math.abs(a[i] - a[i - 1])); return m; };
const near = (a, b, m) => assert.ok(Math.abs(a - b) < 1e-6, (m || '') + ' ' + a + ' vs ' + b);
const pullN = (r, n, ratio) => { const out = new Float32Array(n); r.pull(out, ratio); return out; };

test('AUDIO format 2 decodes; other formats are refused; samples are little-endian 16-bit', () => {
  const p = Uint8Array.from([5, 0, 2, 0x00, 0x80, 0xFF, 0x7F, 0x00, 0x40]);
  const m = O.decodePayload(O.T.AUDIO, p);
  assert.equal(m.counter, 5); assert.equal(m.format, 2);
  assert.deepEqual(Array.from(A.pcm16(m.samples)), [-1, 32767 / 32768, 0.5]);
  assert.throws(() => O.decodePayload(O.T.AUDIO, Uint8Array.from([5, 0, 3, 0, 0])));
  assert.equal(O.Cap.AUDIO, 1 << 8); assert.equal(O.Stream.AUDIO, 5);
});

test('playout waits for 80 ms, then plays at the output rate', () => {
  const r = new W.RxRing();
  for (let c = 0; c < 3; c++) r.frame(c, frameOf(0.5));
  assert.ok(pullN(r, 128, 0.25).every(v => v === 0), 'silence before the prefill');
  r.frame(3, frameOf(0.5));                         // 960 samples: it starts, ramping up
  const out = pullN(r, 512, 0.25);
  near(out[0], 0.5 / W.FADE); near(out[100], 0.5);
  assert.ok(maxStep(out) <= 0.5 / W.FADE + 1e-6, 'no step on the start');
  assert.equal(r.buffered, 960 - 128);
});

test('a counter gap plays as silence, with ramps on both sides', () => {
  const r = new W.RxRing({ prefill: 240 });
  r.frame(10, frameOf(0.8)); r.frame(11, frameOf(0.8));
  r.frame(14, frameOf(0.8));                        // frames 12 and 13 lost on the radio
  assert.equal(r.stats.gaps, 1); assert.equal(r.stats.lost, 2);
  assert.equal(r.w, 5 * W.FRAME, 'two frames of silence in their place');
  const out = pullN(r, 4 * 5 * W.FRAME - 8, 0.25);
  assert.ok(maxStep(out) <= 0.8 / W.FADE * 0.25 + 1e-6 + 0.8 / W.FADE, 'no click: ' + maxStep(out));
  assert.equal(out[4 * 3 * W.FRAME], 0, 'the gap is silent');
  r.frame(15, frameOf(0.8)); assert.equal(r.stats.gaps, 1, 'next in order: no gap');
});

test('the counter wraps; a long gap or a step back is a new start, not seconds of silence', () => {
  const r = new W.RxRing();
  r.frame(65535, frameOf(0.1)); r.frame(0, frameOf(0.1));
  assert.equal(r.stats.gaps, 0);
  const w = r.w;
  r.frame(1000, frameOf(0.1));
  assert.equal(r.stats.restarts, 1); assert.equal(r.w - w, W.FADE + W.FRAME);
  r.frame(999, frameOf(0.1));
  assert.equal(r.stats.restarts, 2);
});

test('an underrun ramps down from the last value, then resumes after the prefill without a step', () => {
  const r = new W.RxRing({ prefill: 240 });
  r.frame(0, frameOf(0.6)); r.frame(1, frameOf(0.6));
  const out = pullN(r, 4 * 480 + 200, 0.25);         // more than it holds
  assert.equal(r.stats.underruns, 1);
  assert.ok(maxStep(out) <= 0.6 / W.FADE + 1e-6, 'no click into the underrun');
  assert.equal(out[out.length - 1], 0);
  r.frame(2, frameOf(0.6));
  const more = pullN(r, 400, 0.25);
  near(more[0], 0.6 / W.FADE); assert.ok(maxStep(more) <= 0.6 / W.FADE + 1e-6);
});

test('more than 400 ms buffered: it skips back to the prefill through a ramp', () => {
  const r = new W.RxRing();
  for (let c = 0; c < 4; c++) r.frame(c, frameOf(0.3));
  pullN(r, 64, 0.25);
  for (let c = 4; c < 30; c++) r.frame(c, frameOf(0.3));   // the radio's clock ahead of the browser's
  assert.ok(r.buffered > W.MAX_LATENCY);
  const out = pullN(r, 256, 0.25);
  assert.equal(r.stats.skips, 1);
  assert.ok(r.buffered <= W.PREFILL, 'back near 80 ms: ' + r.buffered);
  assert.ok(maxStep(out) <= 0.3 / W.FADE + 1e-6);
});

function fakes(rate) {
  const posts = [], subs = [], gains = [], handlers = {};
  const ctx = {
    currentTime: 1, suspended: 0, destination: {},
    resume: () => Promise.resolve(), suspend() { this.suspended++; },
    audioWorklet: { addModule: url => { ctx.url = url; return Promise.resolve(); } },
    createGain: () => ({ gain: { setTargetAtTime: v => gains.push(v) }, connect: d => d }),
  };
  const node = { port: { postMessage: (m, t) => posts.push({ m, t }) }, connect: g => g };
  const session = {
    connected: true, has: c => c === O.Cap.AUDIO, on: (ev, fn) => { handlers[ev] = fn; },
    subscribe: (stream, r, points) => { subs.push(points ? [stream, r, points] : [stream, r]); return Promise.resolve({ stream, rate: r ? rate : 0 }); },
  };
  const p = new A.Player({ url: 'rxaudio-worklet.js', context: () => ctx, node: () => node });
  return { p, ctx, posts, subs, gains, handlers, session };
}

test('Play subscribes to stream 5, hands frames to the worklet; volume, mute and Stop', async () => {
  const f = fakes(50), states = [];
  f.p.onstate = (s, note) => states.push([s, note]);
  await f.p.start(f.session);
  assert.equal(f.p.state, 'on'); assert.equal(f.ctx.url, 'rxaudio-worklet.js');
  assert.deepEqual(f.subs, [[O.Stream.AUDIO, 1]]);
  f.handlers.audio({ counter: 7, format: 2, samples: Uint8Array.from([0, 0x40, 0, 0xC0]) });
  const last = f.posts[f.posts.length - 1];
  assert.equal(last.m.counter, 7); assert.deepEqual(Array.from(last.m.pcm), [0.5, -0.5]); assert.equal(last.t[0], last.m.pcm.buffer);
  f.handlers.audio({ counter: 8, format: 1, samples: new Uint8Array(4) });
  assert.equal(f.p.skipped, 1, 'format 1 (48 kHz) is not played');
  f.p.setVolume(50); assert.equal(f.gains[f.gains.length - 1], 0.25);
  f.p.setMuted(true); assert.equal(f.gains[f.gains.length - 1], 0);
  f.p.setMuted(false); f.p.setVolume(250); assert.equal(f.gains[f.gains.length - 1], 1);
  await f.p.stop(f.session);
  assert.equal(f.p.state, 'off'); assert.deepEqual(f.subs[1], [O.Stream.AUDIO, 0]); assert.equal(f.ctx.suspended, 1);
  const n = f.posts.length;
  f.handlers.audio({ counter: 9, format: 2, samples: new Uint8Array(4) });
  assert.equal(f.posts.length, n, 'nothing played after Stop');
  assert.deepEqual(states.map(s => s[0]), ['starting', 'on', 'off']);
});

test('better sound is asked for over the line alone, and the choice shows only there', async () => {
  const f = fakes(50);
  f.p.better = true;
  await f.p.start(f.session); await f.p.stop(f.session);
  f.session.t = { far: true };
  await f.p.start(f.session); await f.p.stop(f.session);
  f.p.better = false;
  await f.p.start(f.session);
  const A5 = O.Stream.AUDIO;
  assert.deepEqual(f.subs, [[A5, 1], [A5, 0], [A5, 1, 1], [A5, 0], [A5, 1]]);
  // the section itself on a stand-in page
  const read = n => fs.readFileSync(path.join(__dirname, '..', n), 'utf8');
  assert.match(read('index.html'), /<label id="rxa-better-lab" hidden>Sound <select id="rxa-better">/);
  const els = {}, el = id => els[id] = els[id] || { id, on: {}, addEventListener(k, fn) { this.on[k] = fn; } }, kept = { 'pmr-rx-better': '1' }, did = [];
  let player = null;
  const R = Object.assign({}, A, { Player: class { constructor() { player = this; this.state = 'off'; } async stop() { did.push('stop'); this.state = 'off'; } start() { did.push('start ' + this.better); } } });
  const win = { Oproto: O, OprotoRxAudio: R, isSecureContext: true };
  new Function('window', 'document', 'localStorage', 'AudioWorkletNode', read('rxaudio-ui.js'))(win, { getElementById: el }, { getItem: k => k in kept ? kept[k] : null, setItem(k, v) { kept[k] = v; } }, class {});
  assert.equal(player.better, true); assert.equal(els['rxa-better'].value, '1');
  win.pmrViews.connected({ has: () => true, t: {} });
  assert.equal(els['rxa-better-lab'].hidden, true, 'on the cable the sound comes whole');
  win.pmrViews.connected({ has: () => true, t: { far: true } });
  assert.equal(els['rxa-better-lab'].hidden, false);
  await els['rxa-better'].on.change({ target: { value: '0' } });
  assert.deepEqual([player.better, kept['pmr-rx-better'], did], [false, '0', []]);
  player.state = 'on';
  await els['rxa-better'].on.change({ target: { value: '1' } });
  assert.deepEqual(did, ['stop', 'start true'], 'what plays starts anew');
});

test('a link that does not carry audio, or a radio without cap bit 8, says so and stays off', async () => {
  const f = fakes(0); let said = '';
  f.p.onstate = (s, n) => { said = n; };
  await f.p.start(f.session);
  assert.equal(f.p.state, 'off'); assert.match(said, /Bluetooth/); assert.equal(f.ctx.suspended, 1);
  const g = fakes(50); let note = '';
  g.p.onstate = (s, n) => { note = n; };
  g.session.has = () => false;
  await g.p.start(g.session);
  assert.equal(g.p.state, 'off'); assert.equal(note, A.NO_SOUND); assert.equal(g.subs.length, 0);
  g.session.t = { far: true };
  await g.p.start(g.session);
  assert.equal(note, A.NO_SOUND_HOME); assert.equal(g.subs.length, 0);
  near(A.gainOf(70, false), 0.49); assert.equal(A.gainOf('x', false), 0);
});

test('the radio pausing the sound for a backup shows it, and its going on clears it; another stream says nothing', async () => {
  const f = fakes(50), notes = [];
  f.p.onstate = (s, note) => notes.push([s, note]);
  await f.p.start(f.session);
  notes.length = 0;
  f.handlers.subscribed({ stream: O.Stream.SPECTRUM, rate: 0 });
  f.handlers.subscribed({ stream: O.Stream.AUDIO, rate: 0 });
  f.handlers.subscribed({ stream: O.Stream.AUDIO, rate: 50 });
  assert.deepEqual(notes, [['on', A.PAUSED], ['on', A.PLAYING]]);
  // the push that says it goes on can miss this page: a frame says it too, once
  f.handlers.subscribed({ stream: O.Stream.AUDIO, rate: 0 });
  notes.length = 0;
  for (let c = 1; c < 4; c++) f.handlers.audio({ counter: c, format: 2, samples: new Uint8Array(4) });
  assert.deepEqual(notes, [['on', A.PLAYING]]);
  await f.p.stop(f.session); notes.length = 0;
  f.handlers.subscribed({ stream: O.Stream.AUDIO, rate: 0 });
  assert.deepEqual(notes, [], 'stopped: nothing to say');
});

// Stop pressed while it says "Starting...": each wait in start() held open in turn (Aram's review of #79)
function held() { let open; const p = new Promise(r => { open = r; }); return { p, open }; }
for (const at of ['module', 'resume', 'subscribe']) {
  test('Stop during the ' + at + ' wait stays stopped: off, the radio unsubscribed, no frame played', async () => {
    const f = fakes(50), states = [], h = held();
    f.p.onstate = s => states.push(s);
    if (at === 'module') { const add = f.ctx.audioWorklet.addModule; f.ctx.audioWorklet.addModule = u => h.p.then(() => add(u)); }
    if (at === 'resume') f.ctx.resume = () => h.p;
    if (at === 'subscribe') { const sub = f.session.subscribe; f.session.subscribe = (s, r) => { const sent = sub(s, r); return r ? h.p.then(() => sent) : sent; }; }
    const starting = f.p.start(f.session);
    await Promise.resolve();
    assert.equal(f.p.state, 'starting');
    await f.p.stop(f.session);
    h.open(); await starting;
    assert.equal(f.p.state, 'off', 'Stop is not undone');
    assert.deepEqual(states, ['starting', 'off']);
    const on = f.subs.filter(s => s[1]).length, last = f.subs[f.subs.length - 1];
    assert.ok(!on || f.subs.findIndex(s => s[1]) < f.subs.length - 1, 'no subscribe after the unsubscribe');
    assert.deepEqual(last, [O.Stream.AUDIO, 0]);
    const n = f.posts.length;
    if (f.handlers.audio) f.handlers.audio({ counter: 1, format: 2, samples: new Uint8Array(4) });
    assert.equal(f.posts.length, n, 'no frame handed to the player');
    assert.equal(f.ctx.suspended, 1);
  });
}

test('Stop then Play while the first start still waits: one start wins, on once, nodes made once', async () => {
  const f = fakes(50), states = [], h = held(); let made = 0;
  f.p.env.node = () => { made++; return { port: { postMessage: m => f.posts.push({ m }) }, connect: g => g }; };
  const add = f.ctx.audioWorklet.addModule; let first = true;
  f.ctx.audioWorklet.addModule = u => { if (first) { first = false; return h.p.then(() => add(u)); } return add(u); };
  f.p.onstate = s => states.push(s);
  const a = f.p.start(f.session);
  await f.p.stop(f.session);
  const b = f.p.start(f.session);
  h.open(); await a; await b;
  assert.equal(f.p.state, 'on'); assert.equal(made, 1);
  assert.deepEqual(states, ['starting', 'off', 'starting', 'on']);
  assert.deepEqual(f.subs[f.subs.length - 1], [O.Stream.AUDIO, 1]);
});

test('the link closing during the start leaves it off without an error note', async () => {
  const f = fakes(50), notes = [], h = held();
  f.ctx.resume = () => h.p;
  f.p.onstate = (s, n) => notes.push([s, n]);
  const a = f.p.start(f.session);
  f.p.closed(); f.session.connected = false;
  f.session.subscribe = () => Promise.reject(new Error('link closed'));
  h.open(); await a;
  assert.equal(f.p.state, 'off'); assert.deepEqual(notes, [['starting', 'Starting...'], ['off', '']]);
});

test('the link closing while it plays suspends the sound and empties the player, so the next Play starts with nothing old', async () => {
  const f = fakes(50);
  await f.p.start(f.session);
  f.handlers.audio({ counter: 1, format: 2, samples: new Uint8Array(4) });
  const n = f.posts.length;
  f.p.closed();
  assert.equal(f.p.state, 'off'); assert.equal(f.ctx.suspended, 1, 'the context does not run on');
  assert.deepEqual(f.posts.slice(n).map(p => p.m), [{ reset: true }]);
  f.p.closed();
  assert.equal(f.ctx.suspended, 1, 'off already: nothing more');
});

test('no answer to the start, or a refusal: off with the reason, the radio told to stop, the context suspended', async () => {
  for (const connected of [true, false]) {
    const f = fakes(50), states = [];
    f.p.onstate = (s, note) => states.push([s, note]);
    const sub = f.session.subscribe;
    f.session.subscribe = (s, r) => { const sent = sub(s, r); return r ? Promise.reject(new Error('The radio did not answer.')) : sent; };
    f.session.connected = connected;
    await f.p.start(f.session);
    assert.deepEqual(states[states.length - 1], ['off', 'The radio did not answer.']);
    assert.deepEqual(f.subs, connected ? [[O.Stream.AUDIO, 1], [O.Stream.AUDIO, 0]] : [[O.Stream.AUDIO, 1]]);
    assert.equal(f.ctx.suspended, 1);
  }
  const f = fakes(50);   // the player's file did not load: the radio was never asked
  f.ctx.audioWorklet.addModule = () => Promise.reject(new Error('no file'));
  await f.p.start(f.session);
  assert.equal(f.p.state, 'off'); assert.deepEqual(f.subs, []); assert.equal(f.ctx.suspended, 1);
});

test('a screen reader hears what it does: a note while it plays, and a button whose name changes, never "Stop, pressed"', async () => {
  const f = fakes(50), notes = [];
  f.p.onstate = (s, note) => notes.push([s, note]);
  await f.p.start(f.session);
  assert.deepEqual(notes[notes.length - 1], ['on', 'Playing what the radio hears.']);
  const read = n => fs.readFileSync(path.join(__dirname, '..', n), 'utf8');
  assert.match(read('index.html'), /id="rxa-play"/);
  assert.doesNotMatch(read('index.html').match(/<button[^>]*id="rxa-play"[^>]*>/)[0], /aria-pressed/);
  // the section itself on a stand-in page
  const els = {}, el = id => els[id] = els[id] || { id, on: {}, attrs: {}, setAttribute(k, v) { this.attrs[k] = v; }, addEventListener(k, fn) { this.on[k] = fn; } };
  let player = null;
  const R = Object.assign({}, A, { Player: class { constructor() { player = this; this.state = 'off'; } } });
  const win = { Oproto: O, OprotoRxAudio: R, isSecureContext: true };
  new Function('window', 'document', 'localStorage', read('rxaudio-ui.js'))(win, { getElementById: el }, { getItem: () => null, setItem() {} });
  player.onstate('on', A.PLAYING);
  assert.equal(els['rxa-play'].textContent, 'Stop'); assert.equal(els['rxa-note'].textContent, A.PLAYING);
  player.onstate('off', '');
  assert.equal(els['rxa-play'].textContent, 'Play');
  assert.deepEqual(els['rxa-play'].attrs, {});
});

test('ERROR 17 has its own text, not only a code', () => {
  assert.equal(typeof O.ERRORS[17], 'string');
  assert.match(O.ERRORS[17], /too big/);
});

// The browser's AudioContext as far as its state goes: running, suspended from outside, closed for good
function browser(f) {
  const made = [];
  f.p.env.context = () => {
    const c = Object.assign({}, f.ctx, { state: 'suspended', to(s) { c.state = s; if (c.onstatechange) c.onstatechange(); },
      resume: () => c.state === 'closed' ? Promise.reject(new Error('Cannot resume a closed AudioContext')) : Promise.resolve(c.to('running')),
      suspend: () => c.state === 'closed' ? Promise.reject(new Error('Cannot suspend a closed AudioContext')) : Promise.resolve(c.to('suspended')) });
    made.push(c);
    return c;
  };
  return made;
}

test('the browser stopping the sound by itself is said, and its going on again; a pause of the radio\'s still shows', async () => {
  const f = fakes(50), made = browser(f), notes = [];
  await f.p.start(f.session);
  f.p.onstate = (s, note) => notes.push([s, note]);
  made[0].to('suspended');
  f.handlers.audio({ counter: 1, format: 2, samples: new Uint8Array(4) });   // the radio sends on: that is no sound here
  f.handlers.subscribed({ stream: O.Stream.AUDIO, rate: 50 });
  made[0].to('interrupted');
  assert.deepEqual([...new Set(notes.map(String))], ['on,' + A.SILENT]);
  notes.length = 0;
  made[0].to('running');
  f.handlers.subscribed({ stream: O.Stream.AUDIO, rate: 0 });
  made[0].to('suspended'); made[0].to('running');
  assert.deepEqual(notes.map(n => n[1]), [A.PLAYING, A.PAUSED, A.SILENT, A.PAUSED]);
  notes.length = 0;
  await f.p.stop(f.session);
  assert.deepEqual(notes, [['off', '']], 'its own Stop says nothing of the browser');
  assert.match(A.SILENT, /Stop, then Play/);
});

test('a context the browser closed: the sound is said to have stopped, and the next Play makes a new one', async () => {
  const f = fakes(50), made = browser(f), notes = [];
  let nodes = 0;
  f.p.env.node = () => { nodes++; return { port: { postMessage: m => f.posts.push({ m }) }, connect: g => g }; };
  await f.p.start(f.session);
  f.p.onstate = (s, note) => notes.push([s, note]);
  made[0].to('closed');
  assert.deepEqual(notes, [['on', A.SILENT]]);
  await f.p.stop(f.session);
  await f.p.start(f.session);
  assert.deepEqual([made.length, nodes, notes[notes.length - 1]], [2, 2, ['on', A.PLAYING]]);
  notes.length = 0;
  made[0].to('closed');                                          // the old one's word is nobody's
  assert.deepEqual(notes, []);
  made[1].to('closed'); f.p.closed();                            // the link closing meets a closed context too
  assert.equal(f.p.state, 'off');
  await f.p.start(f.session);
  assert.deepEqual([made.length, f.p.state], [3, 'on']);
});

// The test above presses Stop before the start has asked the radio; here the radio has been asked and has not answered
test('Stop pressed while the radio has the start and has not answered it: the answer does not start the sound', async () => {
  const f = fakes(50), states = [], h = held();
  const sub = f.session.subscribe;
  f.session.subscribe = (s, r) => { const sent = sub(s, r); return r ? h.p.then(() => sent) : sent; };
  f.p.onstate = s => states.push(s);
  const starting = f.p.start(f.session);
  for (let i = 0; i < 50 && !f.subs.length; i++) await Promise.resolve();
  assert.deepEqual([f.subs, f.p.state], [[[O.Stream.AUDIO, 1]], 'starting']);
  await f.p.stop(f.session);
  h.open(); await starting;
  assert.deepEqual([states, f.subs], [['starting', 'off'], [[O.Stream.AUDIO, 1], [O.Stream.AUDIO, 0]]]);
  const n = f.posts.length;
  f.handlers.audio({ counter: 1, format: 2, samples: new Uint8Array(4) });
  assert.equal(f.posts.length, n, 'and no frame plays');
});
