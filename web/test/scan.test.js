'use strict';
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const O = require('../oproto.js');
const S = require('../scan.js');
const N = require('../nav.js');

const idle = { state: 0, kind: 0, stop: 0, flags: 0, mem: 0xFFFF, hz: 145500000 };
const band = { state: 1, kind: 0, stop: 0, flags: 0, mem: 0xFFFF, hz: 7074000 };
const held = { state: 2, kind: 1, stop: 0, flags: 1, mem: 4, hz: 446006250 };

test('Scan, Skip and Stop are enabled from the cap bit and SCAN_STATE', () => {
  const none = { start: false, skip: false, stop: false };
  assert.deepEqual(S.controls(false, idle), none);              // no cap bit 22
  assert.deepEqual(S.controls(true, null), none);               // no SCAN_STATE yet
  assert.deepEqual(S.controls(true, idle), { start: true, skip: false, stop: false });
  assert.deepEqual(S.controls(true, band), { start: false, skip: true, stop: true });
  assert.deepEqual(S.controls(true, held), { start: false, skip: true, stop: true });
  assert.equal(O.Cap.SCAN, 1 << 22);
  assert.deepEqual([S.ACT.STOP, S.ACT.START, S.ACT.SKIP, S.KIND.KEYS, S.KIND.BAND, S.KIND.CHANNELS], [0, 1, 2, 0, 1, 2]);
});

test('the scan state in words: idle, why the last scan ended, scanning, held on the priority channel', () => {
  assert.equal(S.summary(null), '-');
  assert.equal(S.summary(idle), 'Not scanning.');
  assert.equal(S.summary({ ...idle, stop: 2 }), 'Not scanning. The last scan ended by PTT, at 145.500000 MHz.');
  assert.equal(S.summary({ ...idle, stop: 4 }), 'Not scanning. The radio found nothing to scan.');
  assert.equal(S.summary(band), 'Scanning, the band, 7.074000 MHz.');
  assert.equal(S.summary(held), 'Held on a signal, the channels, 446.006250 MHz, channel 5, on the priority channel.');
});

test('each control sends SCAN_CTL with its action, kind and direction; one that does not apply sends nothing', async () => {
  const sent = [];
  const session = { scanCtl(action, kind, down) { sent.push([action, kind, down]); return Promise.resolve(band); } };
  assert.equal(await S.send(session, true, idle, S.ACT.START, S.KIND.BAND, true), band);
  await S.send(session, true, idle, S.ACT.START);
  await S.send(session, true, band, S.ACT.SKIP, S.KIND.KEYS, true);
  await S.send(session, true, held, S.ACT.STOP);
  assert.deepEqual(sent, [[1, 1, true], [1, 0, false], [2, 0, true], [0, 0, false]]);
  await assert.rejects(S.send(session, false, idle, S.ACT.START), /takes no scans from the app/);
  await assert.rejects(S.send(session, true, null, S.ACT.START), /not sent its scan state/);
  await assert.rejects(S.send(session, true, band, S.ACT.START), /Stop it first/);
  await assert.rejects(S.send(session, true, idle, S.ACT.SKIP), /No scan is running/);
  await assert.rejects(S.send(session, true, idle, S.ACT.STOP), /No scan is running/);
  await assert.rejects(S.send(session, true, band, 3), /Unknown scan action 3/);
  assert.equal(sent.length, 4);
  // the link's own call: a stop needs no control, a start and a skip do
  assert.equal(O.needsControl(O.T.SCAN_CTL, { action: 0 }), false);
  assert.equal(O.needsControl(O.T.SCAN_CTL, { action: 1 }), true);
  assert.equal(O.needsControl(O.T.SCAN_CTL, { action: 2 }), true);
});

test('the Receive view carries the Scan section, hidden until a radio connects, with its scripts loaded', () => {
  const html = fs.readFileSync(path.join(__dirname, '..', 'index.html'), 'utf8');
  assert.match(html, /<section id="scan" aria-label="Scan" hidden>/);
  for (const id of ['scan-kind', 'scan-dir', 'scan-start', 'scan-skip', 'scan-stop', 'scan-now', 'scan-note'])
    assert.match(html, new RegExp('id="' + id + '"'), id);
  const at = s => html.indexOf('<script src="' + s + '"></script>');
  assert.ok(at('oproto.js') >= 0 && at('oproto.js') < at('scan.js') && at('scan.js') < at('scan-ui.js'));
  const receive = N.GROUPS.flatMap(g => g.views || []).find(v => v.id === 'receive');
  assert.ok(receive && receive.sections.includes('scan'));
});

test('a refusal says why in words; any other error keeps its own', () => {
  assert.match(S.why({ code: 7 }, S.ACT.START), /started no scan: it is transmitting or tuning, a menu or another screen/);
  assert.match(S.why({ code: 7 }, S.ACT.SKIP), /did not skip/);
  assert.equal(S.why(new Error('No answer.'), S.ACT.START), 'No answer.');
});

test('the demo radio scans, steps, and stops on Stop and on PTT', () => {
  const { DemoRadio } = require('../demo.js');
  const r = new DemoRadio(), got = [], dec = new O.Decoder();
  r.connect(b => { for (const fr of dec.feed(b)) if (fr.type === O.T.SCAN_STATE || fr.type === O.T.ERROR) got.push([fr.type, O.decodePayload(fr.type, fr.payload)]); });
  r.hello = true; r.access = O.Access.CONTROL;
  const ask = (action, dir) => { got.length = 0; r.receive(O.encode(O.T.SCAN_CTL, 1, { action, kind: 0, dir: dir || 0 }), 1000); return got[0]; };
  const from = r.state.rx_hz;
  assert.equal(ask(1)[1].state, 1);
  got.length = 0; r.tick(1100); assert.equal(got.length, 0); r.tick(1300);
  assert.equal(got[0][1].hz, from + 1000); assert.equal(r.state.rx_hz, from + 1000);
  assert.equal(ask(1)[0], O.T.ERROR, 'one runs');
  ask(2, 1); r.tick(1600); assert.equal(r.state.rx_hz, from);
  assert.deepEqual([ask(0)[1].state, got[0][1].stop], [0, 1]);
  ask(1); got.length = 0; r.keyed = true; r.tick(2000);
  assert.deepEqual([got[0][1].state, got[0][1].stop], [0, 2]);
});
