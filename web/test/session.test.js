'use strict';
const test = require('node:test');
const assert = require('node:assert/strict');
const O = require('../oproto.js');
const { Session } = require('../link.js');
const { DemoRadio, DemoTransport } = require('../demo.js');

const flush = () => new Promise(r => setImmediate(r));
function setup() {
  const clock = { t: 1000 };
  const radio = new DemoRadio();
  const tr = new DemoTransport({ radio, now: () => clock.t, auto: false });
  const s = new Session(tr, { name: 'node test', now: () => clock.t });
  const ev = { ptt: [], access: [], spectrum: [], close: [] };
  for (const k of Object.keys(ev)) s.on(k, f => ev[k].push(f));
  // advance time in 50 ms steps; the client's worker ticks only while `client` is true
  const run = async (ms, client) => {
    for (let end = clock.t + ms; clock.t < end;) { clock.t += 50; if (client) s.pttTick(); radio.tick(clock.t); await flush(); }
  };
  return { clock, radio, tr, s, ev, run };
}

test('a whole session against the demo radio', async () => {
  const { radio, s, ev, run } = setup();
  const ack = await s.open();
  assert.equal(ack.major, 1);
  assert.ok(s.has(O.Cap.PTT) && s.has(O.Cap.SPECTRUM) && !s.has(O.Cap.AUDIO));
  assert.equal(s.access, O.Access.LISTEN);

  assert.equal((await s.getState()).rx_hz, 14074000);
  await assert.rejects(s.setState({ rx_hz: 7074000 }), e => e.code === O.Err.LISTEN_ONLY);

  for (const n of [512, 100]) {
    const sub = await s.subscribe(O.Stream.SPECTRUM, 10, n);
    assert.deepEqual([sub.rate, sub.points], [10, n]);
    ev.spectrum.length = 0;
    await run(300);
    assert.ok(ev.spectrum.length >= 2, String(n));
    const last = ev.spectrum[ev.spectrum.length - 1];
    assert.equal(last.points.length, n);
    assert.equal(last.centre_hz, 14074000);
  }
  assert.equal(s.gaps, 0);
  await s.subscribe(O.Stream.SPECTRUM, 0, 0);

  assert.equal(s.pttOn(), true);
  await flush();
  assert.deepEqual(ev.ptt.at(-1), { on: 0, reason: 2, txcheck: 0 });
  assert.equal(s.keep.held, false);
  assert.equal(radio.keyed, false);

  s.askControl();
  await flush();
  assert.equal(s.access, O.Access.WAITING);
  radio.operatorAccept();
  await flush();
  assert.deepEqual(ev.access.at(-1), { access: 2, reason: 1 });
  const st = await s.setState({ rx_hz: 7074000, mode: 6 });
  assert.deepEqual([st.rx_hz, st.tx_hz, st.mode], [7074000, 7074000, 6]);

  s.pttOn();
  await flush();
  assert.deepEqual(ev.ptt.at(-1), { on: 1, reason: 0, txcheck: 0 });
  const answers = ev.ptt.length;
  await run(2000, true);
  assert.equal(radio.keyed, true);
  assert.equal(ev.ptt.length, answers, 'the repeats get no answer');
  await run(1100, false); // the tab hangs: no repeats
  assert.equal(radio.keyed, false);
  assert.deepEqual(ev.ptt.at(-1), { on: 0, reason: 3, txcheck: 0 });
  assert.equal(s.keep.held, false);

  s.pttOn();
  await run(100, true);
  assert.equal(radio.keyed, true);
  s.pttOff();
  await flush();
  assert.equal(radio.keyed, false);
  assert.deepEqual(ev.ptt.at(-1), { on: 0, reason: 0, txcheck: 0 });

  await s.close();
  assert.equal(radio.hello, false);
  assert.equal(ev.close.length, 1);
});

test('the demo refuses TX outside its ranges, unkeys on a pulled cable, and wants hello first', async () => {
  const { radio, tr, s, ev, run } = setup();
  radio.reply(O.T.STATE, 0, radio.state); // noise before hello must not upset the client
  await s.open();
  s.askControl(); await flush(); radio.operatorAccept(); await flush();
  await s.setState({ rx_hz: 60000000 });
  s.pttOn(); await flush();
  assert.deepEqual(ev.ptt.at(-1), { on: 0, reason: 1, txcheck: 1 });
  await s.setState({ rx_hz: 145500000 });
  s.pttOn(); await run(100, true);
  assert.equal(radio.keyed, true);
  tr.pull();
  assert.equal(radio.keyed, false);
  assert.deepEqual(ev.close.at(-1), { why: 'lost' });
  assert.equal(s.pttOn(), false);

  const r2 = new DemoRadio(), out = [];
  r2.connect(b => out.push(...new O.Decoder().feed(b)));
  r2.receive(O.encode(O.T.STATE_GET, 3, {}), 0);
  r2.receive(O.encode(O.T.STATE, 4, radio.state), 0);
  assert.deepEqual(out.map(f => O.decodePayload(f.type, f.payload).code), [O.Err.HELLO_FIRST, O.Err.WRONG_SIDE]);
});

test("a page handler that throws is reported once per frame and the link stays up", async () => {
  const { s, ev, run } = setup();
  await s.open();
  const faults = [];
  s.on('spectrum', () => { throw new Error('a display bug'); });
  s.on('fault', f => faults.push(f.ev));
  await s.subscribe(O.Stream.SPECTRUM, 10, 64);
  ev.spectrum.length = 0;
  await run(300);
  assert.ok(ev.spectrum.length >= 2 && faults.length === ev.spectrum.length, faults.length + ' of ' + ev.spectrum.length);
  assert.deepEqual([...new Set(faults)], ['spectrum']);
  assert.equal(s.connected, true);
  assert.equal(ev.close.length, 0);
});

// cat-unkey-3: a CAT program (WSJT-X, Hamlib) transmits over the same port: the radio refuses HELLO with ERROR 7, detail 1
test('a HELLO refused while another program transmits: said once, asked again on the open port, connected after the over', async () => {
  const setup1 = (busy, stops) => {
    const sent = [], raw = [];
    let opens = 0, s = null;
    const t = {
      async open() { opens++; }, async close() {}, write(b) {
        if (b[0] !== 0xC3) { raw.push([...b]); if (raw.length === stops) busy = 0; return; }
        const f = new O.Decoder().feed(b)[0];
        sent.push(f.type);
        if (f.type !== O.T.HELLO) return;
        const refuse = busy-- > 0;
        setImmediate(() => s.feed(refuse ? O.encode(O.T.ERROR, f.seq, { code: 7, about_type: O.T.HELLO, about_seq: f.seq, detail: 1 })
          : O.encode(O.T.HELLO_ACK, f.seq, { major: 1, minor: 6, max_payload: 1024, model: 6, variant: 0, caps: 0, access: 0 })));
      } };
    s = new Session(t, { name: 'node test' });
    const held = [];
    s.on('held', e => held.push(e.text));
    return { s, t, sent, raw, held, opens: () => opens };
  };
  const a = setup1(3);
  const ack = await a.s.open({ wait: true, stepMs: 5 });
  assert.equal(ack.major, 1);
  assert.deepEqual(a.held, ['Another program is transmitting over this cable']);
  assert.equal(a.sent.filter(x => x === O.T.HELLO).length, 4);
  assert.equal(a.opens(), 1);
  assert.ok(!a.t.shared);
  assert.equal(await a.s.stopOther(0), false, 'connected: nothing of another program to stop');
  assert.deepEqual(a.raw, []);

  const b = setup1(1000);   // Disconnect while it waits: no more tries, and no fault to show
  const p = b.s.open({ wait: true, stepMs: 5 }).then(() => null, e => e);
  while (!b.held.length) await flush();
  await b.s.close();
  const e = await p, n = b.sent.length;
  assert.equal(e.closed, true);
  assert.ok(!b.t.shared);   // Disconnect lowers DTR as it does from a session, which ends a CAT key-up outside CW (review-cat-unkey-3, 3)
  assert.equal(await b.s.stopOther(0), false, 'closed: nothing is written');
  assert.deepEqual(b.raw, []);
  await new Promise(r => setTimeout(r, 30));
  assert.equal(b.sent.length, n);

  const c = setup1(1);      // a quiet try doesn't wait: its caller tries again
  await assert.rejects(c.s.open(), /^Error: Another program is transmitting over this cable\.$/);
  assert.equal(c.t.shared, true);   // and its close leaves the lines alone: DTR falling would end the other program's over

  const d = setup1(1000, 2);   // that program is gone: Stop transmitting sends both kinds of PTT off, and asks again at once
  const q = d.s.open({ wait: true, stepMs: 60000 });
  while (!d.held.length || !d.s.waiting) await flush();
  assert.equal(await d.s.stopOther(0), true);
  assert.equal((await q).major, 1);
  assert.deepEqual(d.raw, [[0, 0, 0, 0, 0x88], [0xA5, 0xA5, 0xA5, 0xA5, 0x04, 0x07, 0x01, 0x99, 0xEA]]);
  assert.equal(d.sent.filter(x => x === O.T.HELLO).length, 2);
});

// app.js's own handlers, cut out by name: the button shows with the wait, says what it does, and goes when the wait ends
test('the page waiting for another program: Stop transmitting, and what it says', async () => {
  const app = require('node:fs').readFileSync(require('node:path').join(__dirname, '..', 'app.js'), 'utf8');
  const held = app.match(/\.on\('held', (\(\{ text \}\) => \{[\s\S]*?\n      \})\)\n/), click = app.match(/\n  ui\['cat-stop'\]\.onclick = (async \(\) => \{[\s\S]*?\n  \});\n/);
  assert.ok(held && click, 'app.js has both');
  const el = hidden => ({ hidden }), ui = { connect: el(false), demo: el(false), disconnect: el(true), 'cat-stop': el(true) }, said = [];
  let stops = 0, open = true;
  const session = { async stopOther() { stops++; return open; } };
  const make = src => new Function('ui', 'say', 'session', 'return ' + src)(ui, t => said.push(t), session);
  make(held[1])({ text: O.CAT_KEYED_TEXT });
  assert.deepEqual([ui.connect.hidden, ui.disconnect.hidden, ui['cat-stop'].hidden], [true, false, false]);
  assert.match(said[0], /^Another program is transmitting over this cable\. .*press Stop transmitting or pull the USB cable: with the radio's TX timer off/);
  await make(click[1])();
  assert.equal(stops, 1);
  assert.match(said[1], /^Sent the radio both kinds of PTT off/);
  open = false;            // the wait ended meanwhile: nothing sent, nothing said
  await make(click[1])();
  assert.equal(said.length, 2);
  assert.equal(app.split("ui['cat-stop'].hidden = true").length, 3, 'hidden once connected, and once closed');
});
