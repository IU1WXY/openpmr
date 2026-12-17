'use strict';
// app-panel-pointer (#81 review follow-ups): the front panel's buttons (settings.js PanelButtons) over a fake button,
// window, page and session, and a fake clock. No browser, no radio.
const test = require('node:test');
const assert = require('node:assert/strict');
const O = require('../oproto.js');
const S = require('../settings.js');

// Something events are fired at: a button, the window, the page or a session
function target(extra) {
  const on = {};
  return Object.assign({
    addEventListener(t, f) { (on[t] = on[t] || []).push(f); },
    on(t, f) { this.addEventListener(t, f); return this; },
    fire(t, e) { for (const f of on[t] || []) f(Object.assign({ type: t }, e)); },
  }, extra);
}
const button = () => target({ captured: [], setPointerCapture(id) { this.captured.push(id); } });
// What a browser sends a button when a mouse slides off it and is let go elsewhere: pointerleave only while the button
// does not hold the pointer's capture; with the capture, the pointerup, lostpointercapture and click come to it.
function slideOffAndUp(b, e) {
  const captured = b.captured.includes(e.pointerId);
  if (!captured) { b.fire('pointerleave', e); return; }
  b.fire('pointerup', e); b.fire('lostpointercapture', e); b.fire('click', e);
}
function clock() {
  let due = [], n = 0;
  return {
    setTimeout(f, ms) { const id = ++n; due.push({ id, f, ms }); return id; },
    clearTimeout(id) { due = due.filter(x => x.id !== id); },
    run() { const now = due; due = []; for (const x of now) { assert.equal(x.ms, S.HOLD_AFTER_MS); x.f(); } },
    get waiting() { return due.length; },
  };
}
function rig(canHold) {
  const acts = [], c = clock(), b = button();
  const pb = new S.PanelButtons((what, name) => acts.push(name ? what + ' ' + name : what), c);
  pb.bind(b, 'MENU', canHold !== false);
  return { acts, c, b, pb };
}
const MAIN = { button: 0, pointerId: 7, detail: 1 };

test('a click presses; the main button held half a second holds until let go, and its click is not a press', () => {
  const { acts, c, b } = rig();
  b.fire('pointerdown', MAIN); b.fire('pointerup', MAIN); c.run(); b.fire('click', MAIN);
  assert.deepEqual(acts, ['press MENU']);
  b.fire('pointerdown', MAIN); c.run(); b.fire('pointerup', MAIN); b.fire('click', MAIN);
  assert.deepEqual(acts, ['press MENU', 'hold MENU', 'release MENU']);
});

test('a short-press-only key is never held: a long click presses it', () => {
  const { acts, c, b } = rig(false);
  b.fire('pointerdown', MAIN); assert.equal(c.waiting, 0); b.fire('pointerup', MAIN); b.fire('click', MAIN);
  assert.deepEqual(acts, ['press MENU']);
});

test('only the main button starts a hold, and it captures the pointer', () => {
  const { acts, c, b } = rig();
  for (const button of [1, 2, 3, 4]) { b.fire('pointerdown', { button, pointerId: 3 }); c.run(); b.fire('pointerup', { button, pointerId: 3 }); }
  assert.deepEqual(acts, []);
  assert.deepEqual(b.captured, []);
  b.fire('pointerdown', MAIN);
  assert.deepEqual(b.captured, []);   // not before the hold starts: a mouse sliding off must still cancel
  c.run();
  assert.deepEqual(b.captured, [7]);
  assert.deepEqual(acts, ['hold MENU']);
});

test('a mouse pressed, slid off and let go elsewhere sends nothing before the hold, and lets go after it', () => {
  let { acts, c, b } = rig();
  b.fire('pointerdown', MAIN); slideOffAndUp(b, MAIN); c.run();
  assert.deepEqual(acts, []);
  assert.equal(c.waiting, 0);
  ({ acts, c, b } = rig());
  b.fire('pointerdown', MAIN); c.run(); slideOffAndUp(b, MAIN);
  assert.deepEqual(acts, ['hold MENU', 'release MENU']);
});

test('a capture refused when the hold would start holds nothing', () => {
  const { acts, c, b } = rig();
  b.setPointerCapture = () => { throw new Error('NotFoundError'); };
  b.fire('pointerdown', MAIN); c.run(); b.fire('pointerup', MAIN);
  assert.deepEqual(acts, []);
});

test('a hold is let go when the button loses the pointer\'s capture', () => {
  const { acts, c, b } = rig();
  b.fire('pointerdown', MAIN); c.run(); b.fire('lostpointercapture', MAIN);
  assert.deepEqual(acts, ['hold MENU', 'release MENU']);
});

test('the page hidden lets every key go; shown again, nothing', () => {
  const { acts, c, b, pb } = rig(), doc = target({ hidden: false }), win = target();
  pb.watch(win, doc);
  b.fire('pointerdown', MAIN); c.run();
  doc.fire('visibilitychange');
  assert.deepEqual(acts, ['hold MENU']);
  doc.hidden = true; doc.fire('visibilitychange');
  assert.deepEqual(acts, ['hold MENU', 'releaseAll']);
  b.fire('pointerup', MAIN);   // already let go: no second release
  assert.deepEqual(acts, ['hold MENU', 'releaseAll']);
  b.fire('pointerdown', MAIN); doc.fire('visibilitychange'); c.run();   // a hold not yet started never starts
  assert.deepEqual(acts, ['hold MENU', 'releaseAll', 'releaseAll']);
});

test('control lost lets every key go; control kept, nothing', () => {
  const { acts, c, b, pb } = rig(), session = target();
  pb.follow(session);
  b.fire('pointerdown', MAIN); c.run();
  session.fire('access', { access: O.Access.CONTROL });
  assert.deepEqual(acts, ['hold MENU']);
  session.fire('access', { access: O.Access.LISTEN });
  assert.deepEqual(acts, ['hold MENU', 'releaseAll']);
  assert.equal(c.waiting, 0);
});

test('after a finger slides off a held button, the next keyboard press of it is a press', () => {
  const { acts, c, b } = rig();
  b.fire('pointerdown', MAIN); c.run(); b.fire('pointerleave', MAIN);   // no click follows: the pointer is up elsewhere
  assert.deepEqual(acts, ['hold MENU', 'release MENU']);
  b.fire('click', { detail: 0 });   // Enter or Space on the focused button
  assert.deepEqual(acts, ['hold MENU', 'release MENU', 'press MENU']);
  b.fire('pointerdown', MAIN); c.run(); b.fire('pointercancel', MAIN); b.fire('click', { detail: 0 });
  assert.deepEqual(acts.slice(3), ['hold MENU', 'release MENU', 'press MENU']);
});
