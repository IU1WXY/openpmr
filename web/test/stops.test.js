'use strict';
// Every Stop and PTT off the page sends goes out at once, not behind the requests that wait for the radio's answers.
// FT8's own is ft8.test.js's.
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const O = require('../oproto.js');
const L = require('../link.js');
const J = require('../js8.js');
const S = require('../scan.js');
const Sat = require('../sat.js');
const U = require('../tuner.js');
const A = require('../rxaudio.js');
const T = O.T;

// A link that never answers by itself: what went out, and a way to answer it
function link() {
  const dec = new O.Decoder(), sent = [];
  const s = new L.Session({ write(b) { for (const f of dec.feed(b, 0)) sent.push({ type: f.type, seq: f.seq, p: Array.from(f.payload) }); return Promise.resolve(); }, close: async () => {} }, { replyMs: 400 });
  s.connected = true; s.radio = { caps: 0xFFFFFFFF, caps2: 0xFFFFFFFF }; s.access = O.Access.CONTROL;
  return { s, sent, types: () => sent.map(f => O.NAMES[f.type]) };
}
const turn = () => new Promise(r => setImmediate(r));
const quiet = p => { if (p && p.catch) p.catch(() => {}); return p; };
const scanning = { state: 1 };
const SCAN = { state: 0, kind: 0, stop: 1, flags: 0, mem: 0xFFFF, hz: 7074000 };
const player = async s => {   // a player that is on, over this session
  const ctx = { currentTime: 0, resume: async () => {}, suspend: async () => {}, audioWorklet: { addModule: async () => {} }, destination: {},
    createGain: () => ({ gain: { setTargetAtTime() {} }, connect: d => d }) };
  const p = new A.Player({ url: 'x', context: () => ctx, node: () => ({ port: { postMessage() {} }, connect: g => g }) });
  const go = p.start(s);
  for (let i = 0; i < 20 && !s.pending; i++) await turn();
  s.feed(O.encode(T.SUBSCRIBED, s.pending.seq, { stream: 5, rate: 50, points: 0 }));
  await go;
  assert.equal(p.state, 'on');
  return p;
};

const STOPS = [
  ['PTT off', 'PTT', s => s.pttStop()],
  ['the tune\'s', 'TUNER_CTL', s => new U.Control(s, { hub: { report() {}, drop() {}, noSource() {} }, say() {}, timer: null }).stop()],
  ['JS8\'s', 'JS8_SEND', s => J.stop(s)],
  ['JS8\'s automatic replies off', 'JS8_SEND', s => J.setAuto(s, false)],
  ['the scan\'s', 'SCAN_CTL', s => S.send(s, true, scanning, S.ACT.STOP)],
  ['the satellite track\'s', 'SAT_CTL', s => Sat.stop(s)],
  ['the sound\'s', 'SUBSCRIBE', (s, p) => p.stop(s), player],
];
for (const [name, type, go, before] of STOPS) {
  test('a stop goes out at once with three requests ahead of it: ' + name, async () => {
    const { s, sent, types } = link(), had = before ? await before(s) : null;
    sent.length = 0;
    for (let i = 0; i < 3; i++) quiet(s.request(T.SET_GET, { item: 1 }, [T.SETTING]));
    await turn();
    const r = quiet(go(s, had));
    await turn();
    assert.deepEqual(types(), ['SET_GET', type]);
    assert.ok(s.pending && s.pending.type === T.SET_GET, 'the request on its way still waits for its own answer');
    await s.close(); await Promise.resolve(r).catch(() => {});
  });
}

test('requestNow settles by its own number: the answer, a refusal, no answer, a closed link; the queue goes on as it was', async () => {
  const { s, sent } = link(), errors = [];
  s.on('error', e => errors.push(e));
  const first = s.request(T.SCAN_CTL, { action: 2, kind: 0, dir: 0 }, [T.SCAN_STATE]);
  await turn();
  const now = s.requestNow(T.SCAN_CTL, { action: 0, kind: 0, dir: 0 }, [T.SCAN_STATE]);
  s.feed(O.encode(T.SCAN_STATE, sent[1].seq, SCAN));
  assert.equal((await now).stop, 1);
  assert.equal(s.pending.seq, sent[0].seq, 'the first is not answered by it');
  s.feed(O.encode(T.SCAN_STATE, sent[0].seq, Object.assign({}, SCAN, { stop: 2 })));
  assert.equal((await first).stop, 2);
  const no = s.requestNow(T.JS8_SEND, { action: 4, value: 0, text: '' }, [T.JS8_TX]);
  s.feed(O.encode(T.ERROR, sent[2].seq, { code: O.Err.BUSY, about_type: T.JS8_SEND, about_seq: sent[2].seq, detail: 0 }));
  await assert.rejects(no, e => e.code === O.Err.BUSY && /refused JS8_SEND/.test(e.message));
  assert.deepEqual(errors, [], 'its caller has it');
  await assert.rejects(s.requestNow(T.SCAN_CTL, { action: 0, kind: 0, dir: 0 }, [T.SCAN_STATE]), /did not answer SCAN_CTL within 400 ms/);
  const cut = s.requestNow(T.SCAN_CTL, { action: 0, kind: 0, dir: 0 }, [T.SCAN_STATE]);
  s.lost('gone');
  await assert.rejects(cut, /link dropped/);
  await assert.rejects(s.requestNow(T.SCAN_CTL, { action: 0, kind: 0, dir: 0 }, [T.SCAN_STATE]), /Not connected/);
  assert.equal(s.aside.size, 0);
});

test('a start still waiting its turn never goes out after the stop that overtook it', async () => {
  for (const [start, stop] of [
    [s => J.setAuto(s, true), s => J.setAuto(s, false)],
    [s => s.scanCtl(1), s => s.scanCtl(0)], [s => s.scanCtl(2), s => s.scanCtl(0)],
    [(s, tag) => Sat.track(s, { slot: 1, down_hz: 145900000, up_hz: 0, pos: 0, lat_e7: 0, lon_e7: 0, alt_dm: 0 }, tag), (s, tag) => Sat.stop(s, tag)],
  ]) {
    const { s, sent, types } = link(), tag = {};
    quiet(s.request(T.SET_GET, { item: 1 }, [T.SETTING]));
    const held = start(s, tag);
    held.catch(() => {});
    await turn();
    quiet(stop(s, tag));
    s.feed(O.encode(T.ERROR, sent[0].seq, { code: O.Err.BAD_VALUE, about_type: T.SET_GET, about_seq: sent[0].seq, detail: 0 }));
    await assert.rejects(held, /Cancelled before it was sent/);
    assert.equal(types().length, 2, types().join());
    assert.equal(sent[1].p[0] === 4 ? sent[1].p[1] : sent[1].p[0], 0, 'the stop');
    // The next start is its own again.
    quiet(start(s, {})); await turn();
    assert.equal(types().length, 3);
    s.lost('gone');
  }
});

// app-next-8 (review-app-next-4 finding 4): two starts waiting, not only the last one, and a second start doesn't bring
// the first back.
test('a stop takes back every start still waiting, in any order of presses', async () => {
  const track = s => Sat.track(s, { slot: 1, down_hz: 145900000, up_hz: 0, pos: 0, lat_e7: 0, lon_e7: 0, alt_dm: 0 });
  for (const [name, on, off] of [['JS8 replies', s => J.setAuto(s, true), s => J.setAuto(s, false)],
    ['scan', s => s.scanCtl(1), s => s.scanCtl(0)], ['satellite', track, s => Sat.stop(s)]]) {
    for (const presses of ['110', '1010', '10110', '1100']) {
      const { s, sent } = link();
      quiet(s.request(T.SET_GET, { item: 1 }, [T.SETTING]));
      await turn();
      for (const p of presses) quiet((p === '1' ? on : off)(s));
      for (let i = 0; i < 8; i++) {   // the radio answers each request in its turn
        const f = s.pending && sent.find(x => x.seq === s.pending.seq);
        if (f) s.feed(O.encode(T.ERROR, f.seq, { code: O.Err.BUSY, about_type: f.type, about_seq: f.seq, detail: 0 }));
        await turn(); await turn();
      }
      const went = sent.slice(1).map(f => (f.p[0] === 4 ? f.p[1] : f.p[0]) ? 'on' : 'off');
      assert.deepEqual(went, [...presses].filter(p => p === '0').map(() => 'off'), name + ' ' + presses);
      s.lost('gone');
    }
  }
});

test('the sound\'s Stop before the radio has answered the start keeps its turn: ahead of that start, the radio would send on', async () => {
  const { s, sent, types } = link();
  const ctx = { currentTime: 0, resume: async () => {}, suspend: async () => {}, audioWorklet: { addModule: async () => {} }, destination: {},
    createGain: () => ({ gain: { setTargetAtTime() {} }, connect: d => d }) };
  const p = new A.Player({ url: 'x', context: () => ctx, node: () => ({ port: { postMessage() {} }, connect: g => g }) });
  quiet(s.request(T.SET_GET, { item: 1 }, [T.SETTING]));
  const go = p.start(s);
  await turn(); await turn();
  const off = p.stop(s);
  for (let i = 0; i < 3; i++) {   // the radio answers each in its turn
    await turn();
    const f = sent[sent.length - 1];
    s.feed(O.encode(T.ERROR, f.seq, { code: O.Err.BUSY, about_type: f.type, about_seq: f.seq, detail: 0 }));
  }
  await go; await off;
  assert.deepEqual([types(), sent.slice(1).map(f => f.p[1])], [['SET_GET', 'SUBSCRIBE', 'SUBSCRIBE'], [1, 0]]);
});

test('the page\'s satellite Stop is the one that goes at once', () => {
  const ui = fs.readFileSync(path.join(__dirname, '../sat-ui.js'), 'utf8');
  assert.match(ui, /\$\('sat-stop'\)\.addEventListener\('click', stop\);/);
  assert.match(ui, /S\.stop\(session\)/);
  assert.doesNotMatch(ui, /request\(O\.T\.SAT_CTL/);
});
