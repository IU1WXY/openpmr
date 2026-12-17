'use strict';
// relink.js after a restart: the radio takes about 2.5 s to answer HELLO; the page waits quietly and says nothing
// unless it never answers (app-fixes, 7 Dec 2026).
const test = require('node:test');
const assert = require('node:assert/strict');
const R = require('../relink.js');

// a fake page: connect(port, opts) says its failure unless opts.quiet, like app.js; the radio answers from answerAt
function page(answerAt) {
  let t = 0, up = false;
  const said = [], port = { vid: 0x0483, pid: 0x5740, serial: 'A1' };
  const connect = async (p, opts = {}) => {
    if (!opts.quiet) said.push('Connecting...');
    if (t >= answerAt) { up = true; return; }
    t += 1000; // HELLO's wait for a reply
    if (!opts.quiet) said.push('The radio did not answer HELLO within 1000 ms.');
  };
  const reconnect = () => R.reconnect({ last: port, ports: async () => [port], session: () => (up ? { connected: true } : null), connect });
  return { said, reconnect, open: () => up, now: () => t, sleep: async ms => { t += ms; }, at: () => t };
}

test('a radio that answers HELLO 2.5 s after its restart: connected, nothing said before', async () => {
  const p = page(2500);
  assert.equal(await R.comeBack({ reconnect: p.reconnect, open: p.open, now: p.now, sleep: p.sleep }), true);
  assert.deepEqual(p.said, []);
});

test('a radio that never answers: tried quietly for at least 10 s, then false for the caller to say so', async () => {
  const p = page(Infinity);
  let tries = 0;
  const reconnect = () => { tries++; return p.reconnect(); };
  assert.equal(await R.comeBack({ reconnect, open: p.open, capMs: 3000, now: p.now, sleep: p.sleep }), false);
  assert.ok(p.at() >= R.RESTART_MS && R.RESTART_MS >= 10000, 'gave up after ' + p.at() + ' ms');
  assert.ok(tries > 3);
  assert.deepEqual(p.said, []);
});

test('comeBack: already up, nothing tried', async () => {
  let tries = 0;
  assert.equal(await R.comeBack({ reconnect: async () => { tries++; return true; }, open: () => true }), true);
  assert.equal(tries, 0);
});

// usb-control: after a restart the page that held control comes back and asks for it again by itself
function held(answerAt, access = 0) {
  const p = page(answerAt), asked = [];
  let s = null;
  const reconnect = async () => { const ok = await p.reconnect(); if (ok) s = { connected: true, access, askControl: async () => asked.push(1) }; return ok; };
  return { p, asked, o: { reconnect, open: () => !!(s && s.connected), session: () => s, now: p.now, sleep: p.sleep } };
}
test('rejoin: held control, the link lost: back and control asked again', async () => {
  const h = held(2500);
  assert.equal(await R.rejoin({ ...h.o, had: true, why: 'lost' }), 'asked');
  assert.equal(h.asked.length, 1);
});
test('rejoin: no control held: back by itself, control not asked (app-replug)', async () => {
  const h = held(2500);
  assert.equal(await R.rejoin({ ...h.o, had: false, why: 'lost' }), 'back');
  assert.equal(h.asked.length, 0);
});
test('rejoin: the page closed it: nothing tried', async () => {
  const h = held(2500);
  assert.equal(await R.rejoin({ ...h.o, had: true, why: 'closed' }), 'none');
});
test('rejoin: the radio never back: gone, nothing asked', async () => {
  const h = held(1e9);
  assert.equal(await R.rejoin({ ...h.o, had: true, why: 'lost', capMs: 3000 }), 'gone');
  assert.equal(h.asked.length, 0);
});
test('rejoin: control already given back by the radio: not asked twice', async () => {
  const h = held(2500, 2);
  assert.equal(await R.rejoin({ ...h.o, had: true, why: 'lost' }), 'asked');
  assert.equal(h.asked.length, 0);
});

// app-replug (#82): the cable pulled, plugged back in later; the user's Disconnect stops the tries
const O = require('../oproto.js');
const { Session } = require('../link.js');
const { DemoRadio, DemoTransport } = require('../demo.js');
function cable(plugAt, o = {}) {
  let t = 0, up = false, plugged = false, tries = 0;
  const port = { vid: 0x5680, pid: 0x5740, serial: 'A2A' }, other = { vid: 0x5680, pid: 0x5740, serial: 'B07' };
  const connect = async () => { tries++; if (o.dead) { t += 1000; return; } up = true; };
  const ports = async () => (plugged ? [other, port] : [other]);
  const reconnect = R.once(() => R.reconnect({ last: port, ports, session: () => (up ? { connected: true } : null), connect }));
  const sleep = async ms => { t += ms; plugged = t >= plugAt && (o.unplugAt === undefined || t < o.unplugAt || t >= o.replugAt); if (o.at) o.at(t); };
  return { o: { why: 'lost', had: false, last: port, ports, reconnect, open: () => up, session: () => null, capMs: 60000, now: () => t, sleep },
    tries: () => tries, at: () => t };
}
test('replug: unplugged for 5 minutes, then back: reconnected by itself', async () => {
  const c = cable(300000);
  assert.equal(await R.rejoin(c.o), 'back');
  assert.equal(c.tries(), 1);
  assert.ok(c.at() >= 300000);
});
test('replug: the user pressed Disconnect, then plugged it back: nothing tried', async () => {
  const c = cable(1000);
  assert.equal(await R.rejoin({ ...c.o, why: 'closed' }), 'none');
  assert.equal(c.tries(), 0);
});
test('replug: Disconnect pressed while it waits: no try after it, even once the radio is back', async () => {
  let off = false;
  const c = cable(200000);
  const o = { ...c.o, stop: () => off };
  const run = R.rejoin({ ...o, sleep: async ms => { await c.o.sleep(ms); if (c.at() >= 90000) off = true; } });
  assert.equal(await run, 'stopped');
  assert.equal(c.tries(), 0);
});
test('replug: a port that stays but never answers: tried for the first minute, then only after it goes and comes back', async () => {
  let at90 = null;
  const c = cable(0, { dead: true, unplugAt: 120000, replugAt: 150000 });
  let off = false;
  const sleep = async ms => { await c.o.sleep(ms); if (c.at() >= 90000 && at90 === null) at90 = c.tries(); if (c.at() >= 400000) off = true; };
  assert.equal(await R.rejoin({ ...c.o, sleep, stop: () => off }), 'stopped');
  const after = c.tries() - at90;
  assert.ok(at90 > 10, 'tries in the first minute: ' + at90);
  assert.ok(after > 0 && after < 20, 'tries after the first minute, only for the replug: ' + after);
});
test('once: two reconnects at the same time share one try', async () => {
  let runs = 0, done;
  const f = R.once(() => { runs++; return new Promise(r => { done = r; }); });
  const a = f(), b = f();
  await new Promise(r => setImmediate(r));
  done(true);
  assert.deepEqual(await Promise.all([a, b]), [true, true]);
  assert.equal(runs, 1);
  f(); await new Promise(r => setImmediate(r)); assert.equal(runs, 2);
  done(true);
});
test('replug with a real session: the reconnect sends only the usual start-up (HELLO, the state read), never PTT or control', async () => {
  const radio = new DemoRadio(), types = [];
  const h = radio.handle.bind(radio);
  radio.handle = (fr, now) => { types.push(fr.type); return h(fr, now); };
  const port = { vid: 0x5680, pid: 0x5740, serial: 'A2A' };
  let s = null, tr = null, plugged = true, t = 0;
  const connect = async () => {   // app.js connect(): HELLO, then its start-up's state read and state stream
    tr = new DemoTransport({ radio, auto: false });
    s = new Session(tr, { name: 'node test' });
    try {
      await s.open();
      await s.getState();
      if (s.has(O.Cap.STATE)) await s.subscribe(O.Stream.STATE, 10, 0);
    } catch (e) { await s.close().catch(() => {}); }
  };
  const reconnect = R.once(() => R.reconnect({ last: port, session: () => s, connect, ports: async () => (plugged ? [port] : []) }));
  await connect();
  assert.ok(s.connected);
  const first = new Set(types);
  types.length = 0;
  tr.pull();
  plugged = false;
  assert.equal(s.connected, false);
  const r = await R.rejoin({ why: 'lost', had: false, last: port, ports: async () => (plugged ? [port] : []), reconnect,
    session: () => s, open: () => !!(s && s.connected), capMs: 60000, now: () => t,
    sleep: async ms => { t += ms; plugged = t >= 120000; } });
  assert.equal(r, 'back');
  assert.ok(s.connected);
  assert.ok(types.length > 0);
  for (const ty of types) assert.ok(first.has(ty), 'sent on reconnect but not on the first connect: ' + ty);
  for (const ty of [O.T.PTT, O.T.CONTROL, O.T.STATE_SET, O.T.TEXT_SEND]) assert.ok(!types.includes(ty), 'sent ' + ty);
  await s.close();
});
