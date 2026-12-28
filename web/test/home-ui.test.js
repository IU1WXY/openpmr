'use strict';
// "My radio at home": the transport to it, its place in the Connect choice, and how what isn't available from here reads.
const test = require('node:test');
const assert = require('node:assert');
const O = require('../oproto.js');
const { Session, NativeTransport } = require('../link.js');
const R = require('../relink.js');
const H = require('../home-ui.js');

const USB = { path: '/dev/ttyACM0', vid: 0x5680, pid: 0x5740, serial: 'R1' };
class Channel {}
function bridge(ports) {
  const calls = [];
  return { Channel, calls, invoke: async (cmd, args) => { calls.push([cmd, args]); return cmd === 'serial_find' ? ports : 3; } };
}

test('Connect offers the radios on USB and the ones at home, by name', async () => {
  let asked = null;
  const t = await NativeTransport.pick(async l => { asked = l; return l[1]; }, bridge([USB]), ['House']);
  assert.deepEqual(asked.map(p => p.home || p.path), ['/dev/ttyACM0', 'House']);
  assert.equal(t.label, 'radio at home (House)');
});
test('with one road there is no question', async () => {
  const no = () => assert.fail('asked');
  assert.equal((await NativeTransport.pick(no, bridge([]), ['House'])).far, true);
  assert.equal((await NativeTransport.pick(no, bridge([USB]), [])).far, false);
  await assert.rejects(NativeTransport.pick(no, bridge([])), /No radio found on USB/);
});
test('a radio at home opens by its name, and the hub at this end takes the rest', async () => {
  const b = bridge([]), t = await NativeTransport.pick(null, b, ['House']);
  await t.open();
  await t.write(new Uint8Array([1]));
  const [cmd, args] = b.calls[1];
  assert.equal(cmd, 'home_open');
  assert.equal(args.name, 'House');
  assert.equal(b.calls[2][0], 'hub_write');
});
test('a line that breaks is found again; one ended at home says why and is not', async () => {
  for (const [e, want] of [[{ kind: 'lost', why: 'The line broke.', again: true }, 'lost'], [{ kind: 'lost', why: 'You were cut off.', again: false }, 'home: You were cut off.']]) {
    const b = bridge([]), t = await NativeTransport.pick(null, b, ['House']);
    let why = null;
    t.onClose = w => { why = w; };
    await t.open();
    b.calls.find(c => c[0] === 'home_open')[1].events.onmessage(e);
    assert.equal(why, want);
  }
  const home = { home: 'House', vid: 'home', pid: 'House' };
  assert.ok(R.findable(home) && R.same(home, { ...home }) && !R.same(home, { home: 'Cabin', vid: 'home', pid: 'Cabin' }) && !R.same(home, USB));
  assert.match(R.dropText(home, true), /at home/);
});
test('a radio at home is tried again after 3, 5, 10, 30, then every 60 s, until the home end says no more', async () => {
  const R = require('../relink.js');
  const run = async (o, had) => {
    const waits = [], o2 = { why: 'lost', had, last: { home: 'House', vid: 'home', pid: 'House' }, ports: () => { throw new Error('no port to watch'); },
      sleep: async ms => { waits.push(ms / 1000); }, reconnect: async () => o.up(waits.length), stop: () => !!o.stop && o.stop(waits.length),
      over: () => !!o.over && o.over(waits.length), session: () => ({ connected: true, access: 0, askControl: async () => {} }) };
    return [await R.rejoin(o2), waits];
  };
  assert.deepEqual(await run({ up: n => n === 7 }, false), ['back', [3, 5, 10, 30, 60, 60, 60]]);
  assert.deepEqual(await run({ up: n => n === 1 }, true), ['asked', [3]]);
  assert.deepEqual(await run({ up: () => false, over: n => n === 2 }, false), ['over', [3, 5]]);
  assert.deepEqual(await run({ up: () => true, stop: n => n === 1 }, false), ['stopped', [3]]);
  const port = { home: 'House' };
  assert.equal(R.dropText(port, true, 'The app on the computer at home was closed.'), 'The app on the computer at home was closed. It reconnects by itself; Disconnect stops that.');
  assert.match(R.dropText(port, true, ''), /^The line to the radio at home broke\. It reconnects/);
});

test('why a line can not be opened comes with whether to try on', async () => {
  const { NativeTransport } = require('../link.js');
  for (const again of [true, false]) {
    const t = new NativeTransport({ home: 'House', vid: 'home', pid: 'House' }, 115200, { Channel: class {}, invoke: async () => { throw { why: 'Because.', again }; } });
    await assert.rejects(t.open(), e => e.message === 'Because.' && e.over === !again);
  }
});

test('over the line one PTT off goes out as the stop, and nothing else that sends', () => {
  const L = require('../link.js'), O = require('../oproto.js'), sent = [];
  const s = far => Object.assign(Object.create(L.Session.prototype), { connected: true, t: { far }, keep: { release: () => false }, has: () => false, has2: () => false,
    send: (ty, f) => { sent.push([ty, f]); return 1; } });
  assert.equal(s(true).stopAny(), true);
  assert.deepEqual(sent, [[O.T.PTT, { on: 0 }]]);
  assert.equal(s(false).stopAny(), false);
  assert.equal(sent.length, 1);
});

test('what the home end refuses is not available from here, no error of the radio', () => {
  const s = new Session({ far: true, open: async () => {}, close: async () => {}, write: async () => {} }, {});
  const say = detail => s.refusal(O.T.STATE_SET, { code: O.Err.NOT_ON_LINK, detail }).message;
  assert.equal(say(2), 'Not available from here: over this line the radio can be listened to and tuned.');
  assert.match(say(3), /May tune/);
  const near = new Session({ open: async () => {}, close: async () => {}, write: async () => {} }, {});
  assert.match(near.refusal(O.T.STATE_SET, { code: O.Err.NOT_ON_LINK, detail: 2 }).message, /The radio refused/);
});
test('a pairing says what is missing before anything is sent', () => {
  assert.match(H.lacks('', 'x', '12345678'), /name/);
  assert.match(H.lacks('House', ' ', '12345678'), /address/);
  assert.match(H.lacks('House', 'x', '1234 567'), /8 digits/);
  assert.equal(H.lacks('House', '192.168.1.20', '1234 5678'), '');
});
