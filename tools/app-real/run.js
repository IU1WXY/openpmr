// SPDX-License-Identifier: GPL-3.0-or-later
// Settings, channels, a cut link and the update, done on the app's own page with its own buttons, in a headless browser,
// with a radio behind it over USB as the app has it (road.js). The same rows on the pretend radio and on the real one.
//   node tools/app-real/run.js --pretend                    the pretend radio (needs firmware/build/chan_store)
//   node tools/app-real/run.js --radio [--port /dev/ttyACM0] --image FILE.bin    the real one; FILE: the image already on it
//     --rows settings,channels,cut,update   only these    --out DIR   where the backups and the page's words go (private)
//     --put-back DIR                        only restores the first backups of the run in DIR
// Nothing here can transmit: the guard in road.js lets no such message through, and TX lock must read on before the first
// write. Backups and the page's words stay in the run's folder; the log has counts and hashes only.
// Exit: 0 all right, 1 something wrong, 2 something it can't tell, 3 it could not run or someone is at the radio.
'use strict';
const { spawn } = require('node:child_process');
const crypto = require('node:crypto');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const ROOT = path.resolve(__dirname, '../..');
const O = require(path.join(ROOT, 'web/oproto.js'));
const { Road, Cable, Made } = require('./road.js');
const T = O.T, LOCK = 0x4000 + 169, LEVELS_ON = 0x4000 + 510;

const arg = n => { const i = process.argv.indexOf('--' + n); return i < 0 ? '' : process.argv[i + 1] || ''; }, has = n => process.argv.includes('--' + n);
const PRETEND = has('pretend'), BACK = arg('put-back');
if (PRETEND === has('radio')) { console.log('Say --pretend or --radio.'); process.exit(3); }
const ROWS = (arg('rows') || 'settings,channels,cut,update').split(',');
const OUT = path.resolve(arg('out') || path.join(os.homedir(), '.local/state/openpmr/app-real', new Date().toISOString().replace(/[:.]/g, '-')));
fs.mkdirSync(OUT, { recursive: true, mode: 0o700 }); fs.chmodSync(OUT, 0o700);

// Ten ordinary settings: lists, numbers, on/off and a text. None is a transmit setting.
const TEN = [16563, 16743, 16941, 16692, 16943, 16561, 16744, 17259, 16811, 17381];
// settings.js LEVELS: with Channel levels on, the page sets these on every restore; the guard lets them through then only
const LEVEL_ROWS = [4154, 16872, 16688, 4155, 4158, 16759, 16760, 16744, 16745];
const TABLE = new Map(require(path.join(ROOT, 'web/settings-table.js')).rows.map(r => [r[0], r]));

const wait = ms => new Promise(r => setTimeout(r, ms));
const hash = x => crypto.createHash('sha256').update(typeof x === 'string' ? x : JSON.stringify(x)).digest('hex').slice(0, 12);
class CantTell extends Error {}
class Someone extends Error {}
const table = [], words = [], notes = [];
let road, page, made = null, browser = null, prof = '';

// --- the browser ---
const BRIDGE = `(() => {
  const chans = new Map(), calls = new Map(); let n = 0;
  class Channel { constructor() { this.id = ++n; chans.set(this.id, this); } }
  const plain = a => Object.fromEntries(Object.entries(a || {}).map(([k, v]) => [k, v instanceof Channel ? { chan: v.id } : v]));
  window.__TAURI__ = { core: { Channel, invoke: (cmd, args) => new Promise((ok, no) => { const id = ++n; calls.set(id, [ok, no]); window.__road(JSON.stringify({ id, cmd, args: plain(args) })); }) } };
  window.__roadIn = list => { for (const [kind, id, x] of list) {
    if (kind === 'ok' || kind === 'no') { const c = calls.get(id); calls.delete(id); c[kind === 'ok' ? 0 : 1](x); continue; }
    const c = chans.get(id); if (c && c.onmessage) c.onmessage(kind === 'data' ? Uint8Array.from(atob(x), y => y.charCodeAt(0)).buffer : x);
  } };
})();`;
async function openBrowser() {
  prof = fs.mkdtempSync(path.join(OUT, 'profile-'));
  browser = spawn('/usr/bin/chromium', ['--headless=new', '--disable-gpu', '--mute-audio', '--no-first-run', '--no-default-browser-check', '--window-size=1366,900',
    '--user-data-dir=' + prof, '--remote-debugging-port=0', 'about:blank'], { stdio: ['ignore', 'ignore', 'pipe'] });
  const port = await new Promise((ok, no) => {
    let err = ''; const t = setTimeout(() => no(new Error('the browser did not start in 45 s')), 45000);
    browser.stderr.on('data', d => { err += d; const m = /DevTools listening on ws:\/\/[^:]+:(\d+)/.exec(err); if (m) { clearTimeout(t); ok(m[1]); } });
    browser.once('error', no);
  });
  const target = (await (await fetch(`http://127.0.0.1:${port}/json/list`)).json()).find(t => t.type === 'page');
  const ws = new WebSocket(target.webSocketDebuggerUrl);
  await new Promise(r => { ws.onopen = r; });
  let id = 0; const pend = new Map(), queue = []; let flushing = false;
  const send = (method, params = {}) => new Promise(r => { pend.set(++id, r); ws.send(JSON.stringify({ id, method, params })); });
  const flush = async () => { if (flushing) return; flushing = true; while (queue.length) { const l = queue.splice(0); await send('Runtime.evaluate', { expression: '__roadIn(' + JSON.stringify(l) + ')' }); } flushing = false; };
  const toPage = (to, kind, x) => { queue.push([kind, to, x]); setImmediate(flush); };
  road = new Road(PRETEND ? new Made(made) : new Cable(arg('port')), toPage);
  ws.onmessage = ev => {
    const m = JSON.parse(ev.data);
    if (m.id) { const r = pend.get(m.id); pend.delete(m.id); r(m.error ? { failed: m.error.message } : m.result); return; }
    if (m.method === 'Runtime.exceptionThrown') { const d = m.params.exceptionDetails; notes.push('page error: ' + ((d.exception && d.exception.description) || d.text).split('\n')[0]); }
    if (m.method === 'Runtime.bindingCalled') {
      const c = JSON.parse(m.params.payload);
      road.call(c.cmd, c.args).then(v => { if (/open|find|close/.test(c.cmd)) trace(c.cmd + ' ' + JSON.stringify(v)); toPage(c.id, 'ok', v === undefined ? null : v); },
        e => { trace(c.cmd + ' no: ' + e.message); toPage(c.id, 'no', e.message); });
    }
  };
  const ev = async x => {
    const r = await send('Runtime.evaluate', { expression: x, returnByValue: true, awaitPromise: true });
    if (r.exceptionDetails) throw new Error('page: ' + ((r.exceptionDetails.exception && r.exceptionDetails.exception.description) || r.exceptionDetails.text).split('\n')[0]);
    return r.result && r.result.value;
  };
  await send('Runtime.enable'); await send('Page.enable'); await send('DOM.enable');
  await send('Runtime.addBinding', { name: '__road' });
  await send('Page.addScriptToEvaluateOnNewDocument', { source: BRIDGE });
  await send('Page.navigate', { url: 'file://' + path.join(ROOT, 'web/index.html') });
  page = { send, ev };
  await until(`document.readyState === 'complete' && !!window.pmrChannels && !!window.pmrViews`, 20000, 'the page to load');
}
function alone() {   // someone at the radio, or a link that went by itself: the run ends there and touches nothing more
  if (road && road.lostItself) throw new Someone('the link to the radio was lost, and not by this run');
  if (road && road.pushed) throw new Someone(road.pushed);
}
async function until(x, ms, what) {
  const end = Date.now() + ms;
  for (;;) { alone(); const v = await page.ev(x); if (v) return v; if (Date.now() > end) throw new Error('waited ' + Math.round(ms / 1000) + ' s for ' + what); await wait(80); }
}
const q = s => JSON.stringify(s);
const text = sel => page.ev(`(document.querySelector(${q(sel)}) || {}).textContent || ''`);
const said = async (sel, re, ms, what) => {
  let t;
  try { t = await until(`(t => ${re}.test(t) && t)(document.querySelector(${q(sel)}).textContent.trim())`, ms, what); } catch (e) {
    if (!(e instanceof Someone)) { words.push(sel + ', waited for ' + what + ': ' + await text(sel)); e.message += ' (words.txt has what the page says)'; }
    throw e;
  }
  words.push(sel + ': ' + t); return t;
};
const goTo = async id => {
  const v = await page.ev(`(document.getElementById(${q(id)}).closest('.view') || {dataset:{}}).dataset.view`);
  await page.ev(`location.hash = '#' + ${q(v)}`); await until(`document.getElementById(${q(id)}).checkVisibility()`, 5000, 'the page ' + v);
};
async function press(sel, ms = 10000) {   // a real click in the middle of the button, as a mouse makes it
  try { await until(`(e => !!e && e.checkVisibility() && !e.disabled)(document.querySelector(${q(sel)}))`, ms, 'the button ' + sel); } catch (e) {
    if (!(e instanceof Someone)) e.message += ' (' + await page.ev(`(e => !e ? 'not there' : !e.checkVisibility() ? 'hidden' : e.disabled ? 'shut: ' + e.title : 'open now')(document.querySelector(${q(sel)}))`) + ')';
    throw e;
  }
  const at = await page.ev(`(() => { const e = document.querySelector(${q(sel)}); e.scrollIntoView({ block: 'center' }); const r = e.getBoundingClientRect(), x = r.x + r.width / 2, y = r.y + r.height / 2, h = document.elementFromPoint(x, y);
    return { x, y, hit: !!h && (h === e || e.contains(h) || (h.closest('label') && h.closest('label').contains(e))) }; })()`);
  if (!at.hit) { notes.push('covered: ' + sel); await page.ev(`document.querySelector(${q(sel)}).click()`); return; }
  for (const type of ['mousePressed', 'mouseReleased']) await page.send('Input.dispatchMouseEvent', { type, x: at.x, y: at.y, button: 'left', clickCount: 1 });
}
async function type(sel, value) {   // typed over what is there, and left with Tab's blur
  const kind = await until(`(e => e && !e.disabled && (e.tagName === 'SELECT' ? 'select' : 'input'))(document.querySelector(${q(sel)}))`, 5000, 'the field ' + sel);
  if (kind === 'select') { await page.ev(`(e => { e.value = ${q(String(value))}; e.dispatchEvent(new Event('change', { bubbles: true })); })(document.querySelector(${q(sel)}))`); return; }
  await page.ev(`(e => { e.scrollIntoView({ block: 'center' }); e.focus(); e.select && e.select(); })(document.querySelector(${q(sel)}))`);
  if (value === '') await page.send('Input.dispatchKeyEvent', { type: 'keyDown', key: 'Delete', code: 'Delete', windowsVirtualKeyCode: 46 });
  else await page.send('Input.insertText', { text: String(value) });
  await page.ev(`document.querySelector(${q(sel)}).blur()`);
}
async function give(sel, file) {   // a file picked in the page's own file box
  await until(`(e => !!e && !e.disabled)(document.querySelector(${q(sel)}))`, 5000, 'the file box ' + sel);
  const r = await page.send('Runtime.evaluate', { expression: `document.querySelector(${q(sel)})` });
  const f = await page.send('DOM.setFileInputFiles', { files: [file], objectId: r.result.objectId });
  if (f && f.failed) throw new Error('the browser would not take the file: ' + f.failed);
}
const trace = t => { if (has('trace')) fs.appendFileSync(path.join(OUT, 'road.txt'), new Date().toISOString().slice(11, 23) + ' ' + t + '\n'); };
let dl = 0;
async function saved(act, ms = 20000) {   // what the act downloads: its path
  const dir = path.join(OUT, 'file-' + String(++dl).padStart(2, '0'));
  fs.mkdirSync(dir);
  let r = await page.send('Browser.setDownloadBehavior', { behavior: 'allow', downloadPath: dir });
  if (r && r.failed) r = await page.send('Page.setDownloadBehavior', { behavior: 'allow', downloadPath: dir });
  await act();
  const end = Date.now() + ms;
  for (;;) {
    alone();
    const l = fs.readdirSync(dir).filter(n => !n.endsWith('.crdownload') && !n.startsWith('.'));
    if (l.length && fs.statSync(path.join(dir, l[0])).size) { await wait(150); return path.join(dir, l[0]); }
    if (Date.now() > end) throw new Error('no file came down in ' + ms / 1000 + ' s');
    await wait(80);
  }
}

// --- steps ---
async function step(row, what, fn) {
  const t0 = Date.now(); let verdict = 'right', note = '';
  try { note = await fn() || ''; } catch (e) {
    if (e instanceof Someone) { table.push([row, what, "can't tell", (Date.now() - t0) / 1000, e.message]); throw e; }
    verdict = e instanceof CantTell ? "can't tell" : 'wrong'; note = e.message;
  }
  table.push([row, what, verdict, (Date.now() - t0) / 1000, note]);
  console.log([row, what, verdict, ((Date.now() - t0) / 1000).toFixed(1) + ' s', note].join(' | '));
  return verdict === 'right';
}
const must = (x, why) => { if (!x) throw new Error(why); };
const control = `!!(window.pmrApp.session() && window.pmrApp.session().connected && window.pmrApp.session().access === Oproto.Access.CONTROL)`;
async function getControl(ms = 40000) {
  await until(`!!(window.pmrApp.session() && window.pmrApp.session().connected)`, ms, 'the page to connect');
  if (await page.ev(control)) return;
  await wait(500);
  if (!(await page.ev(control)) && await page.ev(`(e => e.checkVisibility() && !e.disabled)(document.getElementById('ask'))`)) await press('#ask');
  try { await until(control, 30000, 'control'); } catch (e) { if (e instanceof Someone) throw e; throw new CantTell('the radio gave no control: set its USB control to Allow'); }
}
const rowValue = item => page.ev(`window.pmrApp.session().request(Oproto.T.SET_GET, { item: ${item} }, [Oproto.T.SETTING]).then(r => r.value)`);
const readLock = async () => { const v = await rowValue(LOCK); if (v !== 1) throw new Error('TX lock is not on: nothing is written'); };
async function readSettings() {   // Read settings, then Back up: the file, and its values by number
  await goTo('settings');
  await press('#set-read'); await said('#set-why', '/^(Read \\d+ settings|Could not)/', 60000, 'the settings to be read');
  const file = await saved(() => press('#set-backup'));
  await said('#set-why', '/^Saved a backup/', 10000, 'the backup to be said saved');
  return { file, at: settingsOf(file) };
}
function settingsOf(file) {
  const b = JSON.parse(fs.readFileSync(file, 'utf8')), l = Object.values(b).find(v => Array.isArray(v) && v[0] && v[0].item !== undefined);
  return new Map(l.map(s => [s.item, { v: s.kind === 6 ? s.text : s.value, label: s.label }]));
}
const differ = (a, b) => [...new Set([...a.keys(), ...b.keys()])].filter(k => !a.has(k) || !b.has(k) || a.get(k).v !== b.get(k).v);
async function readChannels() {
  await goTo('channels');
  await press('#ch-read'); await said('#ch-why', '/^(Read \\d+|Could not)/', 90000, 'the channels to be read');
  const l = JSON.parse(await page.ev(`JSON.stringify(window.pmrChannels.work(), (k, v) => (v instanceof Uint8Array ? [...v].map(x => x.toString(16).padStart(2, '0')).join('') : v))`));
  must(l.length, 'no channels came: ' + await text('#ch-why'));
  return l;
}
const same = (a, b) => a.map((c, i) => (JSON.stringify(c, Object.keys(c).sort()) === JSON.stringify(b[i] || {}, Object.keys(b[i] || {}).sort()) ? -1 : i)).filter(i => i >= 0);
const planned = () => page.ev(`[...document.querySelectorAll('#ch-plan-list li')].map(l => +(/^Channel (\\d+)/.exec(l.textContent) || [0, -1])[1]).filter(n => n >= 0)`);
async function writePlan(allowed, ms = 60000) {   // the list the page shows before a write, checked, then written
  await until(`!document.getElementById('ch-plan').hidden`, 10000, 'the list of what will be written');
  const l = await planned(), more = l.filter(i => !allowed.has(i));
  if (more.length) { await press('#ch-plan-cancel'); throw new Error('the page would write ' + more.length + ' channels nobody changed'); }
  await press('#ch-plan-go');
  const t = await said('#ch-why', '/^Wrote|refused|not written|lost|Could not/', ms, 'the write to end');
  return { n: l.length, t };
}
const cell = (i, k) => `#ch-table tr[data-i="${i}"] [data-k="${k}"]`;

// --- what the run keeps to put back ---
const first = { settings: null, moving: new Set(), chans: null, block: [] };
async function openSession() {
  await press('#connect'); await getControl();
  await wait(1500);   // the page's own start-up questions
}
async function firstReadings() {
  const a = await readSettings(), b = await readSettings();
  first.settings = a.at; first.file = a.file; first.moving = new Set([...differ(a.at, b.at), 4123, 4124, 4125]);   // the clock's rows too
  if (a.at.get(LEVELS_ON) && a.at.get(LEVELS_ON).v) { notes.push('Channel levels is on: a restore always sets the volume, gain and squelch rows again, to what they were'); LEVEL_ROWS.forEach(i => road.settings.add(i)); }
  return a.at.size + ' settings, hash ' + hash([...a.at]) + ', ' + first.moving.size + ' left out as they move by themselves';
}
async function firstChannels() {
  const l = await readChannels();
  must(l.length === 1000, l.length + ' channels, not 1000');
  let at = -1;
  for (let i = 0; i + 14 <= l.length && at < 0; i++) if (l.slice(i, i + 14).every(c => !c.rx_hz)) at = i;
  if (at < 0) throw new CantTell('no 14 free places side by side');
  first.chans = l; first.block = Array.from({ length: 14 }, (_, n) => at + n);
  await page.ev(`window.__first = window.pmrChannels.work().map(c => Object.assign({}, c)), 0`);
  first.chanFile = await saved(() => press('#ch-backup'));
  return l.filter(c => c.rx_hz).length + ' in use of 1000, hash ' + hash(l);
}
async function settingsAsFirst() {
  const now = await readSettings(), d = differ(first.settings, now.at).filter(k => !first.moving.has(k));
  must(!d.length, d.length + ' settings differ: ' + d.map(k => (first.settings.get(k) || now.at.get(k)).label.split(' / ').pop()).slice(0, 8).join(', '));
  return first.settings.size - first.moving.size + ' equal';
}
async function channelsAsFirst() {
  const now = await readChannels(), d = same(first.chans, now);
  must(!d.length, d.length + ' channels differ');
  return 'all 1000 equal, hash ' + hash(now);
}

// --- the rows ---
async function changeTen() {
  await goTo('settings'); let done = 0; const missed = [];
  for (const id of TEN) {
    const tr = `#set-tree tr[data-item="${id}"]`, was = first.settings.get(id), row = TABLE.get(id);
    if (!was || !(await page.ev(`!!document.querySelector(${q(tr)})`))) { missed.push(id); continue; }
    const before = await page.ev(`document.querySelector(${q(tr)}).querySelector('[data-k=text]').textContent`);
    const how = await page.ev(`(t => ['choice', 'value', 'text', 'up'].find(a => t.querySelector('[data-act=' + a + ']')))(document.querySelector(${q(tr)}))`);
    if (how === 'choice') { const v = await page.ev(`(s => [...s.options].map(o => o.value).find(v => v !== s.value))(document.querySelector(${q(tr + ' [data-act=choice]')}))`); await type(tr + ' [data-act=choice]', v); }
    else if (how === 'value') { const now = +(await page.ev(`document.querySelector(${q(tr + ' [data-act=value]')}).value`)), by = row[7] * row[8], up = was.v + row[7] <= row[6]; await type(tr + ' [data-act=value]', now + (up === !row[13] ? by : -by)); }
    else if (how === 'text') { await type(tr + ' [data-act=text]', 'made up'); await press(tr + ' [data-act=settext]'); }
    else if (how === 'up') await press(tr + (was.v < row[6] ? ' [data-act=up]' : ' [data-act=down]'));
    try { await until(`document.querySelector(${q(tr)}).querySelector('[data-k=text]').textContent !== ${q(before)}`, 4000, row[4]); done++; }
    catch (e) { if (e instanceof Someone) throw e; throw new Error(row[4] + ' (' + how + ') did not change; the page says: ' + await text('#set-why')); }
  }
  must(done >= TEN.length - 2, 'only ' + done + ' changed');
  return done + ' changed' + (missed.length ? ', ' + missed.length + ' not on this radio' : '');
}
async function restoreSettings(file, expect) {
  await goTo('settings'); await give('#set-restore', file);
  await until(`!document.getElementById('set-plan').hidden`, 8000, 'the list of what will change');
  const head = await text('#set-plan-text'), list = await page.ev(`[...document.querySelectorAll('#set-plan-list li')].map(l => l.textContent)`);
  words.push('#set-plan-text: ' + head, ...list.map(l => '  ' + l));
  if (expect === 'nothing') {
    const more = list.filter(l => !/Channel levels is on/.test(l));
    must(!more.length, 'the page would set ' + more.length + ': ' + more.map(l => l.split(':')[0].split(' / ').pop()).slice(0, 6).join(', '));
    await press('#set-plan-cancel'); return 'nothing to set';
  }
  if (!list.length && expect === 'any') { await press('#set-plan-cancel'); return 'nothing to set'; }
  must(list.length, 'the page lists nothing to set');
  await press('#set-plan-go');
  const t = await said('#set-why', '/^Set \\d+/', 60000, 'the restore to end');
  return list.length + ' listed; ' + (/^Set \d+/.exec(t) || [''])[0].toLowerCase();
}
async function rowSettings() {
  TEN.forEach(i => road.settings.add(i)); road.settings.add(LEVELS_ON);
  if (!(await step('settings', 'change ten of different kinds', changeTen))) return;
  await step('settings', 'restore from the file', () => restoreSettings(first.file));
  await step('settings', 'every value as before', settingsAsFirst);
  await step('settings', 'a second restore sets nothing', async () => {
    const n = road.sent.settings, r = await restoreSettings(first.file, 'nothing');
    must(road.sent.settings === n, 'it wrote ' + (road.sent.settings - n)); return r;
  });
}
function testChannels() {   // made up
  const b = first.block;
  return [{ i: b[0], name: 'FULL NAME 12', rx_hz: '146.52', mode: 'FM' }, { i: b[1], name: 'Split', rx_hz: '147.06', tx_hz: '147.66', mode: 'FM', tx_tone: '100.0' },
    { i: b[2], name: 'Twenty', rx_hz: '14.1', mode: 'USB' }, { i: b[3], name: 'Morse', rx_hz: '7.03', mode: 'CW' }, { i: b[4], name: 'Skipped', rx_hz: '433.5', mode: 'FM', skip: true },
    { i: b[5], name: 'Both tones', rx_hz: '446', mode: 'FM', tx_tone: '88.5', rx_tone: '88.5' }, { i: b[6], name: 'Eighty', rx_hz: '3.7', mode: 'LSB' },
    { i: b[7], name: 'Two m', rx_hz: '145.5', mode: 'FM' }, { i: b[8], name: 'Ten', rx_hz: '28.4', mode: 'USB' }, { i: b[9], name: 'Seventy', rx_hz: '432.1', mode: 'USB' }];
}
async function fillTen() {
  for (const c of testChannels()) {
    await type(cell(c.i, 'rx_hz'), c.rx_hz);
    const m = await page.ev(`(s => (s.dispatchEvent(new Event('pointerdown')), [...s.options].find(o => o.text === ${q(c.mode)}) || {}).value)(document.querySelector(${q(cell(c.i, 'mode'))}))`);
    must(m !== undefined, 'the page has no mode ' + c.mode);
    await type(cell(c.i, 'mode'), m);
    for (const k of ['tx_hz', 'tx_tone', 'rx_tone', 'name']) if (c[k]) await type(cell(c.i, k), c[k]);
    if (c.skip) await press(cell(c.i, 'skip'));
  }
}
function tenWrong(l) {
  const hz = s => Math.round(+s * 1e6), out = [];
  for (const c of testChannels()) {
    const g = l[c.i], bad = [];
    if (g.rx_hz !== hz(c.rx_hz)) bad.push('RX'); if (g.tx_hz !== hz(c.tx_hz || c.rx_hz)) bad.push('TX');
    if (O.CHAN_MODES[g.mode] !== c.mode) bad.push('mode'); if (g.name !== c.name) bad.push('name');
    if ((g.tx_tone || 0) !== Math.round((c.tx_tone || 0) * 10)) bad.push('TX tone'); if ((g.rx_tone || 0) !== Math.round((c.rx_tone || 0) * 10)) bad.push('RX tone');
    if (!!(g.flags & O.CF_SKIP) !== !!c.skip) bad.push('skip');
    if (bad.length) out.push(c.name + ' (' + bad.join(', ') + ')');
  }
  return out;
}
const pick = async (...l) => { for (const i of l) await press(cell(i, 'sel')); };
const ours = () => new Set(first.block);
async function rowChannels() {
  const b = first.block;
  if (!(await step('channels', 'write ten into free places', async () => { await readChannels(); await fillTen(); await press('#ch-write'); const r = await writePlan(ours()); must(r.n === 10 && /^Wrote 10 channels\.$/.test(r.t), r.t); return '10'; }))) return;
  await step('channels', 'read them back whole', async () => { const l = await readChannels(), w = tenWrong(l); must(!w.length, w.join('; ')); const d = same(first.chans, l).filter(i => !ours().has(i)); must(!d.length, d.length + ' other channels changed'); return '10 as typed, the rest untouched'; });
  await step('channels', 'edit, move, copy, delete, sort and filter', async () => {
    await type(cell(b[2], 'name'), 'Renamed'); await pick(b[3]); await press('#ch-down');   // 3 and 4 change places
    await page.ev(`document.getElementById('ch-to').value = ''`); await pick(b[4]); await pick(b[2]); await type('#ch-to', b[11]); await press('#ch-copy');
    await pick(b[2]); await pick(b[9]); await press('#ch-clear');
    const drew = await page.ev(`(e => { const t = performance.now(); e.value = 'name'; e.dispatchEvent(new Event('change', { bubbles: true })); document.body.offsetHeight; return performance.now() - t; })(document.getElementById('ch-sort'))`);
    await type('#ch-show', 'used');
    const names = await page.ev(`[...document.querySelectorAll('#ch-table tbody tr')].map(t => t.querySelector('[data-k=name]').value)`);
    must(names.length && names.every((n, i) => !i || names[i - 1].localeCompare(n) <= 0), 'the list is not in order of name');
    await type('#ch-sort', 'index'); await type('#ch-show', '');
    await press('#ch-write'); await writePlan(ours());
    const l = await readChannels();
    must(l[b[2]].name === 'Renamed', 'the new name did not arrive'); must(l[b[3]].name === 'Skipped' && l[b[4]].name === 'Morse', 'the move did not arrive');
    must(l[b[11]].name === 'Renamed', 'the copy did not arrive'); must(!l[b[9]].rx_hz, 'the deleted one is still there');
    return 'all as done; the list of 1000 draws in ' + (drew / 1000).toFixed(1) + ' s';
  });
  for (const [what, btn, word] of [['our CSV', '#ch-export', 'Renamed'], ["CHIRP's CSV", '#ch-chirp', 'Renamed']]) {
    await step('channels', 'export ' + what + ' and import it back', async () => {
      await readChannels();
      const f = await saved(() => press(btn)), lost = await page.ev(`document.querySelectorAll('#ch-errors li').length`), rows = fs.readFileSync(f, 'utf8').trim().split(/\r?\n/).length - 1;
      await give('#ch-import', f); await said('#ch-why', '/^Put \\d+/', 10000, 'the import');
      const n = await page.ev(`window.pmrChannels.pending()`);
      const t = fs.readFileSync(f, 'utf8').split(/\r?\n/), one = path.join(OUT, 'one-line' + (btn === '#ch-chirp' ? '-chirp' : '') + '.csv');
      const line = t.find(x => x.split(',')[0] === String(b[2])); must(line, 'the file has no line for channel ' + b[2]);
      await readChannels(); fs.writeFileSync(one, t[0] + '\r\n' + line.replace(word, 'From a file') + '\r\n');
      await give('#ch-import', one); await said('#ch-why', '/^Put 1 of 1/', 10000, 'the import of one line');
      await press('#ch-write'); await writePlan(ours());
      const l = await readChannels(); must(l[b[2]].name === 'From a file', 'the imported channel did not arrive');
      await type(cell(b[2], 'name'), word); await press('#ch-write'); await writePlan(ours());
      if (btn === '#ch-export') must(!n, 'the file just exported, read back, counts as ' + n + ' changes of ' + rows + ' channels');
      return rows + ' out and in, ' + n + ' would change' + (lost ? ', ' + lost + ' lines on what the file cannot hold' : '');
    });
  }
  await step('channels', 'restore the backup', restoreChannels);
  await step('channels', 'all 1000 as at first', channelsAsFirst);
  await step('channels', 'add a ready list and take it out', async () => {
    await readChannels(); await press('#ch-world-open');
    if (!(await page.ev(`document.querySelectorAll('#ch-world .w-list').length`))) await press('#ch-world-areas button');
    if (await page.ev(`!document.getElementById('ch-world-none').disabled`)) await press('#ch-world-none');
    const n = await page.ev(`(() => { const l = [...document.querySelectorAll('#ch-world .w-list')].map(e => ({ e, n: +(/\\d+/.exec([...e.querySelectorAll('button')].map(b => b.textContent).join(' ')) || [0])[0] })).filter(x => x.n >= 3 && x.n <= 30).sort((a, b) => a.n - b.n)[0];
      if (!l) return 0; l.e.querySelector('input[type=checkbox]').dataset.appReal = '1'; return l.n; })()`);
    if (!n) throw new CantTell('no short list for this region');
    await press('#ch-world [data-app-real]'); await press('#ch-world-add');
    await until(`!document.getElementById('ch-plan').hidden`, 10000, 'the list of what will be added');
    const at = await planned(); must(at.length && at.every(i => !first.chans[i].rx_hz), 'it would write over channels in use');
    at.forEach(i => road.chans.add(i)); const r = await writePlan(new Set(at)); must(/^Wrote \d+ channels?\.$/.test(r.t), r.t);
    const l = await readChannels(); must(at.every(i => l[i].rx_hz), 'some did not arrive');
    await press('#ch-world-open'); await pick(...at); await press('#ch-clear'); await press('#ch-write'); await writePlan(new Set(at));
    await channelsAsFirst(); return at.length + ' in and out again';
  });
}
async function restoreChannels() {
  await goTo('channels'); await give('#ch-restore', first.chanFile);
  await until(`!document.getElementById('ch-plan').hidden || /nothing to write/i.test(document.getElementById('ch-why').textContent)`, 8000, 'the list of what will be written');
  if (await page.ev(`document.getElementById('ch-plan').hidden`)) return 'nothing to write';
  const r = await writePlan(new Set([...road.chans])); must(/^Wrote \d+ channels?\.$/.test(r.t), r.t);
  return r.n + ' written';
}
async function cutThen(type, after) { road.cutAt = { type, left: after, awayMs: 5000 }; }
async function rowCut() {
  await step('cut link', 'channels: cut after 4 of 10', async () => {
    await readChannels(); await fillTen(); await press('#ch-write'); await until(`!document.getElementById('ch-plan').hidden`, 5000, 'the list');
    await cutThen(T.CHAN_SET, 4); await press('#ch-plan-go');
    const t = await said('#ch-why', '/^Wrote|refused|not written|lost|Could not/', 60000, 'the page to say what was written');
    await getControl(); await wait(1000);
    const still = await text('#ch-why'); words.push('#ch-why, back again: ' + still);
    must(/Wrote \d+ of 10/.test(t) && !/refused/.test(t), 'the page says: ' + t); must(/writ/i.test(still) && /\d/.test(still), 'once back, the page no longer says it: ' + still);
    return t;
  });
  await step('cut link', 'channels: write again finishes it', async () => {
    await press('#ch-write'); const r = await writePlan(ours()), l = await readChannels(), w = tenWrong(l);
    must(!w.length, w.join('; ')); return r.n + ' more written, all ten there';
  });
  await step('cut link', 'channels: put back', async () => { await restoreChannels(); return channelsAsFirst(); });
  await step('cut link', 'settings: cut after 4 of 10', async () => {
    await readSettings(); await changeTen(); await cutThen(T.SET_VALUE, 4);
    await give('#set-restore', first.file); await until(`!document.getElementById('set-plan').hidden`, 8000, 'the list'); await press('#set-plan-go');
    const t = await said('#set-why', '/^Set \\d+|lost|not set/', 60000, 'the page to say what was set');
    await getControl();
    must(/link/.test(t) && !/refused/.test(t), 'the page says: ' + t.slice(0, 160)); return t.slice(0, 120);
  });
  await step('cut link', 'settings: restore again finishes it', async () => { await readSettings(); await restoreSettings(first.file); return settingsAsFirst(); });
}
async function rowUpdate() {
  const image = arg('image') || (made && path.join(OUT, 'image.bin'));
  if (!image) { await step('update', 'the image on the radio', async () => { throw new CantTell('no --image given'); }); return; }
  if (made) fs.writeFileSync(image, made.image());
  let name = '', bytes = null;
  if (!(await step('update', 'the backup first', async () => {
    await goTo('dfu'); await give('#dfu-file', image);
    const file = await saved(() => press('#dfu-start'), 240000); name = path.basename(file); bytes = fs.readFileSync(file);
    await said('#upd-why', '/^(Backed up|The backup failed)/', 240000, 'the backup');
    const want = fs.readFileSync(image); must(bytes.subarray(0, want.length).equals(want), 'this image is not the one on the radio: not written');
    return bytes.length + ' bytes, starts with the image';
  }))) { await page.ev(`document.getElementById('upd-close').click()`); return; }
  await step('update', 'write, check and restart', async () => {
    road.update = true;
    await press('#upd-write');
    const busy = `document.getElementById('upd-close').disabled`;   // the page shuts Close while a step runs
    const asked = await until(`(d => d && d.open ? document.getElementById('ask-words').textContent : ${busy} ? 'no question' : /Nothing was written/.test(document.getElementById('upd-why').textContent) && 'not written')(document.getElementById('question'))`, 15000, 'the write to start');
    if (asked === 'not written') throw new Error('the page says: ' + await text('#upd-why'));
    if (asked !== 'no question') { words.push('question: ' + asked); await wait(500); await press('#ask-yes button'); await until(busy, 5000, 'the write to start'); }
    await until(`!${busy}`, 600000, 'the update to end');
    const t = await text('#upd-why');
    words.push('#upd-why: ' + t); must(/^Done/.test(t), 'the page says: ' + t.slice(0, 160)); return road.sent.chunks + ' chunks';
  });
  road.update = false;
  await step('update', 'back, with control and TX lock on', async () => { await getControl(120000); await wait(2500); road.expectLoss = false; road.dial = null; road.pushed = null; await readLock(); return ''; });
  await step('update', 'settings as before', settingsAsFirst);
  await step('update', 'channels as before', channelsAsFirst);
  await step('update', 'the backup is in the list of kept ones', async () => {
    await goTo('dfu'); const l = await text('#dfu-kept'); words.push('#dfu-kept: ' + l.replace(/\s+/g, ' ')); must(l.includes(name.replace(/ \(\d+\)(?=\.\w+$)/, '')), 'it is not there'); return '';
  });
}
// Whatever a failed step left behind, over the page's own link, only where the run was allowed to write.
async function putBack() {
  await getControl(60000); road.cutAt = null;
  const items = [...road.settings].filter(k => first.settings && first.settings.has(k)); let n = 0;
  for (const k of items) {
    const v = first.settings.get(k).v, txt = typeof v === 'string', now = await page.ev(`window.pmrApp.session().request(Oproto.T.SET_GET, { item: ${k} }, [Oproto.T.SETTING]).then(r => ${txt} ? r.text : r.value)`);
    if (now === v || (v === '' && now === TABLE.get(k)[10]) || first.moving.has(k)) continue;
    n++; await page.ev(`window.pmrApp.session().request(Oproto.T.${txt ? 'SET_TEXT' : 'SET_VALUE'}, ${q(txt ? { item: k, text: v } : { item: k, value: v })}, [Oproto.T.SETTING]).then(() => 0)`);
  }
  let c = 0;
  if (first.chans) {
    const d = same(first.chans, await readChannels()); c = d.length;
    for (const i of d) await page.ev(`OprotoChan.writeOne(window.pmrApp.session(), window.__first[${i}], '1.1', window.pmrChannels.info()).then(() => 0)`);
    if (c) await channelsAsFirst();
  }
  return n || c ? 'left by a failed step and put back: ' + n + ' settings, ' + c + ' channels' : 'nothing was left to put back';
}

function finish(code) {
  const w = [Math.max(...table.map(r => r[0].length), 3), Math.max(...table.map(r => r[1].length), 4)];
  console.log('\n' + table.map(r => r[0].padEnd(w[0]) + '  ' + r[1].padEnd(w[1]) + '  ' + r[2].padEnd(10) + '  ' + r[3].toFixed(1).padStart(6) + ' s  ' + r[4]).join('\n'));
  if (road && road.stopped.size) console.log('kept from the radio by the guard: ' + [...road.stopped].map(([k, n]) => k + ' x' + n).join(', '));
  if (road && road.handOn) console.log('settings the radio said were changed on it: ' + road.handOn);
  for (const n of [...new Set(notes)].slice(0, 12)) console.log('note: ' + n);
  fs.writeFileSync(path.join(OUT, 'words.txt'), words.join('\n') + '\n', { mode: 0o600 });
  console.log('backups and the page\'s words: ' + OUT);
  if (made) made.end();
  const out = () => { try { if (prof) fs.rmSync(prof, { recursive: true, force: true, maxRetries: 10, retryDelay: 100 }); } catch (e) { /* left behind */ } console.log('app-real ended ' + code + ' ' + new Date().toISOString()); process.exit(code); };
  Promise.resolve(road ? road.drop() : null).then(() => { if (!browser || browser.exitCode !== null) return out(); browser.once('exit', out); browser.kill(); });
}

(async () => {
  if (PRETEND) { const { Pretend } = require('./pretend.js'); made = new Pretend(path.join(ROOT, 'firmware/build/chan_store'), { lock: has('unlocked') ? 0 : 1 }); await made.seed(); }
  await openBrowser();
  if (PRETEND && has('hand')) setTimeout(() => { made.demo.state.rx_hz += 1000; made.demo.push(T.STATE, made.demo.state); }, 25000);   // someone turns the pretend radio's knob: the run must end there
  if (!(await step('start', 'connect and get control', openSession)) || !(await step('start', 'TX lock reads on', readLock))) { finish(3); return; }
  try {
    if (BACK) {
      const files = fs.readdirSync(BACK).filter(d => d.startsWith('file-')).sort().map(d => path.join(BACK, d, fs.readdirSync(path.join(BACK, d))[0]));
      first.file = files.find(f => f.includes('settings-backup')); first.chanFile = files.find(f => f.includes('channels-backup'));
      TEN.forEach(i => road.settings.add(i)); const from = first.file, chansFrom = first.chanFile;
      if (PRETEND) await step('put back', 'the pretend radio changed first', async () => {   // so that there is something to put back
        await firstReadings(); await firstChannels(); first.block.forEach(i => road.chans.add(i));
        await fillTen(); await press('#ch-write'); await writePlan(ours()); await readSettings(); await changeTen(); return 'ten settings, ten channels';
      });
      first.file = from; first.chanFile = chansFrom;
      await readSettings(); await step('put back', 'settings', () => restoreSettings(first.file, 'any'));
      await readChannels(); for (let i = 0; i < 1000; i++) road.chans.add(i);
      await step('put back', 'channels', restoreChannels);
      if (PRETEND) { await step('put back', 'settings as at first', settingsAsFirst); await step('put back', 'channels as at first', channelsAsFirst); }
    } else if (await step('start', 'read and back up the settings, twice', firstReadings) && await step('start', 'read and back up the channels', firstChannels)) {
      first.block.forEach(i => road.chans.add(i)); TEN.forEach(i => road.settings.add(i));
      if (ROWS.includes('settings')) await rowSettings();
      if (ROWS.includes('channels')) await rowChannels();
      if (ROWS.includes('cut')) await rowCut();
      if (ROWS.includes('update')) await rowUpdate();
      await step('end', 'everything put back', putBack);
      await step('end', 'settings as at first', settingsAsFirst);
    }
    await step('end', 'TX lock still on', readLock);
  } catch (e) {
    if (!(e instanceof Someone)) throw e;
    console.log('Stopped: ' + e.message + '. Nothing more was sent and nothing was put back; when the radio is free: --radio --put-back ' + OUT);
    finish(3); return;
  }
  finish(table.some(r => r[2] === 'wrong') ? 1 : table.some(r => r[2] !== 'right') ? 2 : 0);
})().catch(e => { console.log('failed: ' + e.stack); finish(3); });
process.on('SIGINT', () => { console.log('Interrupted: nothing was put back.'); finish(3); });
