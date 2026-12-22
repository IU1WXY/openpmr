/* Puts a stock backup (stockbackup.js) back on a radio on the stock firmware, over the stock's own CAT, as designed in
 * docs/reports/stock-backup.md § Part 2 and reported in docs/reports/stock-restore.md.
 *
 * Reads go through stockbackup.js's StockLink (its fixed list of reads). Writes are built here by request() from
 * WRITES, a fixed list of three: 0x40 (a channel's number, modes, frequencies, tones and name), 0x43 (its DMR fields,
 * channels 0-255 only: the stock takes the number from d1 alone, docs/reports/cat-unknown.md) and 0x54 with d0 1 (the
 * region). Nothing else can be sent: no calibration (0x55-0x64), factory flag (0x65), model (0x67), receive LO
 * (0x45), FHSS (0x49), TX command, clock, band set (0x1D) or menu setting, so never TX-EN, and no flash or EEPROM
 * access of any kind. Settings are not written: the design needs a setter and value table, each row proven on a stock
 * radio, and no row is proven yet (SETTERS is empty).
 *
 * In order: 0x53 must report the backup's model; a fresh read of the radio (the "before" file) is handed to the
 * caller to save, and nothing is written until that save has finished; then each channel that differs is written
 * and read back, and the region last. The first read-back that differs stops the job, with its reason.
 *
 * test/stockrestore.test.js runs it against a stand-in stock radio. Our own code: no outside libraries. */
(function (root) {
  'use strict';
  const B = root.StockBackup || require('./stockbackup.js');

  const DMR_LAST = 255;            // 0x43 truncates the channel number to a byte: never sent above this
  const PAD40 = 6;                 // 0x40 goes out with 32 data bytes, as firmware/channel's chan_write_wire takes it
  const entry = (what, len) => Object.freeze({ what, len });
  const WRITES = Object.freeze({
    0x40: entry('channel', 32),
    0x43: entry('channel DMR fields', 26),
    0x54: entry('region', 2),
  });
  // Setting byte (0x2E's order) -> setter command and value conversion. Empty until each row is proven on a stock
  // radio (docs/reports/stock-backup.md § Part 2, item 3).
  const SETTERS = Object.freeze({});

  function encode(cmd, data) {
    const body = [data.length + 3, cmd, ...data], c = B.crc16(body);
    return Uint8Array.from([0xA5, 0xA5, 0xA5, 0xA5, ...body, c >> 8, c & 0xFF]);
  }
  const bytes24 = h => { const b = B.fromHex(h || ''); if (b.length !== 24) throw new Error('bad'); return b; };
  // The frame for write `cmd`. Throws for anything not on WRITES, a channel out of range, 0x43 above 255, or a
  // region outside the stock's 0-4.
  function request(cmd, n, raw) {
    if (!Object.prototype.hasOwnProperty.call(WRITES, cmd)) throw new Error('Command 0x' + cmd.toString(16) + ' is not on this page\'s list of writes.');
    if (cmd === 0x54) {
      if (!(Number.isInteger(n) && n >= 0 && n < B.REGIONS.length)) throw new Error('No region ' + n + '.');
      return encode(0x54, [0x01, n]);
    }
    if (!(Number.isInteger(n) && n >= 0 && n < B.CHANNELS)) throw new Error('No channel ' + n + '.');
    if (cmd === 0x43 && n > DMR_LAST) throw new Error('Channel ' + n + ' is above 255: 0x43 would write channel ' + (n & 0xFF) + '.');
    const d = [n >> 8, n & 0xFF, ...bytes24(raw)];
    if (cmd === 0x40) for (let k = 0; k < PAD40; k++) d.push(0);
    return encode(cmd, d);
  }

  const StockError = B.StockError;
  const label = cmd => '0x' + cmd.toString(16).toUpperCase() + ' (' + WRITES[cmd].what + ')';
  // One write: waits for the radio's answer with the same command (the stock echoes these); a write sends the same
  // values each try, so a repeat changes nothing more.
  function once(link, cmd, frame) {
    return new Promise((resolve, reject) => {
      const t = setTimeout(() => { link.waiting = null; resolve(null); }, link.timeout);
      link.waiting = { cmd, done: f => { clearTimeout(t); resolve(f); } };
      Promise.resolve(link.write(frame)).catch(e => { clearTimeout(t); link.waiting = null; reject(e); });
    });
  }
  async function put(link, cmd, n, raw) {
    const frame = request(cmd, n, raw);
    for (let k = 0; k < link.tries; k++) if (await once(link, cmd, frame)) return;
    throw new StockError('silent', 'The radio didn\'t answer ' + label(cmd) + (cmd === 0x54 ? '' : ' for channel ' + n) + '.');
  }

  // Which part of a channel's 24 bytes (0x41's data after the number) differs.
  const PARTS41 = [[0, 2, 'modes'], [2, 6, 'RX frequency'], [6, 10, 'TX frequency'], [10, 12, 'tones'], [12, 24, 'name']];
  function differs(want, got, parts) {
    const a = B.fromHex(want), b = B.fromHex(got), out = [];
    for (const [s, e, what] of parts) for (let i = s; i < e; i++) if (a[i] !== b[i]) { out.push(what); break; }
    return out;
  }
  // A backup's channels, checked: numbers 0-999, each once, both raw fields 24 bytes.
  function channelsOf(file) {
    const seen = new Set();
    for (const c of file.channels) {
      if (!(Number.isInteger(c.n) && c.n >= 0 && c.n < B.CHANNELS) || seen.has(c.n)) throw new Error('The backup lists channel ' + c.n + ' twice or out of range.');
      try { bytes24(c.raw41); bytes24(c.raw44); } catch (e) { throw new Error('The backup\'s channel ' + c.n + ' is not whole.'); }
      seen.add(c.n);
    }
    return file.channels.slice().sort((x, y) => x.n - y.n);
  }

  // What would change: channels whose 0x41 or 0x44 bytes differ (0x44 only up to 255), DMR fields above 255 that
  // differ (left as they are), settings that differ (not written), and the region.
  function plan(file, before) {
    const now = new Map(before.channels.map(c => [c.n, c]));
    const chans = [], dmrLeft = [], settings = [];
    for (const c of channelsOf(file)) {
      const b = now.get(c.n);
      const w40 = !b || b.raw41 !== c.raw41, d44 = !b || b.raw44 !== c.raw44;
      const w43 = d44 && c.n <= DMR_LAST;
      if (d44 && !w43) dmrLeft.push(c.n);
      if (w40 || w43) chans.push({ c, b, w40, w43 });
    }
    for (const k of Object.keys(file.settings)) if (file.settings[k] !== before.settings[k]) settings.push(k);
    const region = file.region && Number.isInteger(file.region.value) && file.region.value !== before.region.value ? file.region.value : null;
    return { chans, dmrLeft, settings, region };
  }

  // Writes backup `file` (as openBackup returns it) to the radio on `link` (a StockLink). opts: saveBefore(doc), a
  // promise that resolves once the "before" file is saved (required); progress({ step: 'before' | 'write' | 'region',
  // done, total }); now() and stockVersion for the before file. Returns what was done; throws a StockError with
  // .done (channels written so far) and .before (the before file, once read).
  async function restore(link, file, opts) {
    opts = opts || {};
    const progress = opts.progress || (() => {});
    if (typeof opts.saveBefore !== 'function') throw new Error('The page must save a backup of the radio first.');
    if (!file || !file.model || !Number.isInteger(file.model.id)) throw new Error('This file is not a stock backup.');
    const chans = channelsOf(file);
    const id = (await link.read(0x53))[0];
    if (id !== file.model.id) {
      throw new StockError('model', 'This radio reports model ' + (B.MODELS[id] || 'number ' + id) + ', but the backup is from a ' +
        (B.MODELS[file.model.id] || 'model number ' + file.model.id) + '. Nothing was written.');
    }
    const count = chans.length ? chans[chans.length - 1].n + 1 : 0;
    const before = await B.backup(link, { count: Math.max(count, 1), now: opts.now, stockVersion: opts.stockVersion,
      progress: (d, t) => progress({ step: 'before', done: d, total: t }) });
    await opts.saveBefore(before);
    const p = plan(file, before), done = [];
    const stop = (e, n) => {
      const err = e instanceof StockError ? e : new StockError('stopped', e.message);
      err.message = err.message + (n === undefined ? '' : ' Stopped at channel ' + n + '.') + ' Written before it: ' + done.length +
        ' channels. The "before" file holds the radio as it was.';
      err.done = done; err.before = before; return err;
    };
    for (let i = 0; i < p.chans.length; i++) {
      const { c, b, w40, w43 } = p.chans[i];
      try {
        if (w40) await put(link, 0x40, c.n, c.raw41);
        if (w43) await put(link, 0x43, c.n, c.raw44);
        const a = B.hex((await link.read(0x41, c.n)).subarray(2)), d = B.hex((await link.read(0x44, c.n)).subarray(2));
        const want41 = c.raw41, want44 = c.n <= DMR_LAST ? c.raw44 : (b ? b.raw44 : d);
        const bad = differs(want41, a, PARTS41).concat(want44 !== d ? ['DMR fields'] : []);
        if (bad.length) throw new StockError('mismatch', 'Channel ' + c.n + ' read back with its ' + bad.join(', ') + ' not as written.');
      } catch (e) { throw stop(e, c.n); }
      done.push(c.n);
      progress({ step: 'write', done: i + 1, total: p.chans.length });
    }
    let region = null;
    if (p.region !== null) {
      try {
        await put(link, 0x54, p.region);
        const r = (await link.read(0x54))[1];
        if (r !== p.region) throw new StockError('mismatch', 'The region read back as ' + (B.REGIONS[r] || r) + ', not ' + (B.REGIONS[p.region] || p.region) + '.');
      } catch (e) { throw stop(e); }
      region = B.REGIONS[p.region] || p.region;
      progress({ step: 'region', done: 1, total: 1 });
    }
    return { channels: done, dmrLeft: p.dmrLeft, settingsLeft: p.settings, region, before };
  }

  // The result in lines for the page.
  function summary(r) {
    const lines = [r.channels.length ? 'Channels written and read back: ' + r.channels.length + ' (' + r.channels.slice(0, 20).join(', ') +
      (r.channels.length > 20 ? ', ...' : '') + ')' : 'Channels: all already matched the backup; none written.'];
    if (r.dmrLeft.length) lines.push('DMR fields left as they are on channels above 255 (the stock can\'t take them there): ' + r.dmrLeft.join(', '));
    lines.push(r.region ? 'Region set to ' + r.region + '.' : 'Region: already as in the backup.');
    if (r.settingsLeft.length) lines.push('Settings that differ, not written (this page doesn\'t write settings yet): ' + r.settingsLeft.join(', '));
    lines.push('Turn the radio off with its power key, not by pulling its power: the stock keeps written channels in ' +
      'memory until its next save of its channel store.');
    return lines;
  }

  const api = { WRITES, SETTERS, DMR_LAST, request, plan, restore, summary };
  Object.freeze(api);
  root.StockRestore = api;
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
})(typeof globalThis !== 'undefined' ? globalThis : this);
