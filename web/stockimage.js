/* Going back to the stock firmware (docs/reports/revert-stock.md): which file the page takes as the stock firmware of
 * the connected radio, and the image it hands to the radio's writer (serial-update.js, stock: true). Pure: no device.
 * The app carries no stock bytes. A file is recognised only by its size and SHA-256 against KNOWN, the maker's releases
 * the app accepts, each for one model; anything else is refused. Three forms are taken: the maker's update file
 * (FW-NEW.bin, raw from 0x08020000), a copy of sectors 1-9 (1,179,648 bytes) and a whole 2 MB flash read (the
 * ST-Link's), cut to sectors 1-9. Every stock file measured ends in sector 9, so the writer's sectors 1-9 hold it. */
(function (root) {
  'use strict';
  const I = root.PmrImage || require('./fwimage.js');
  const DUMP = 0x200000;                                     // a whole flash read: 16 sectors of 128 KB
  const AREA = I.APP_END - I.APP_BASE;                       // sectors 1-9
  const NOT_STATED = 0xFF;
  // { model: HELLO_ACK's model id, name: what the page shows, size: bytes, sha256: hex of those bytes }.
  // Empty until the maker's files may be listed by their hashes (the report's question 1): until then every file is refused.
  const KNOWN = Object.freeze([]);

  const hexOf = b => Array.from(b, x => x.toString(16).padStart(2, '0')).join('');
  function subtle() {
    if (root.crypto && root.crypto.subtle) return root.crypto.subtle;
    return require('node:crypto').webcrypto.subtle;
  }
  async function sha256hex(b) { return hexOf(new Uint8Array(await subtle().digest('SHA-256', b))); }

  // the part of a file that sits from sector 1 on: a whole flash read is cut to sectors 1-9
  function region(bytes) {
    const b = bytes instanceof Uint8Array ? bytes : new Uint8Array(bytes || 0);
    if (b.length === DUMP) return { form: 'dump', bytes: b.subarray(I.APP_BASE - I.FLASH, I.APP_END - I.FLASH) };
    if (b.length > AREA) return { form: 'big', bytes: b };
    return { form: b.length === AREA ? 'area' : 'file', bytes: b };
  }

  // radio: the session's HELLO_ACK fields (model). opts.known replaces KNOWN (tests).
  // { ok, form, image (padded with 0xFF to 32), model, variant, name } or { ok: false, form, why }
  async function recognise(bytes, radio, opts) {
    const known = (opts && opts.known) || KNOWN;
    const r = region(bytes), b = r.bytes;
    const no = why => ({ ok: false, form: r.form, why });
    if (!b.length) return no('The file is empty. Nothing was written.');
    if (r.form === 'big') return no('The file is ' + b.length + ' bytes: more than sectors 1-9 hold, and not a whole ' +
      '2 MB flash read, so it isn\'t a stock firmware file. Nothing was written.');
    if (!radio || typeof radio.model !== 'number') return no('Connect the radio first: the page needs to know its model.');
    if (!known.length) return no('This app doesn\'t list any stock firmware files yet, so it can\'t check this one. ' +
      'Nothing was written. The USB stick still works (FW-NEW.bin, see the install guide).');
    const sums = new Map();
    const sumOf = async n => { if (!sums.has(n)) sums.set(n, await sha256hex(b.subarray(0, n))); return sums.get(n); };
    let other = null;
    for (const k of known) {
      // the maker's file whole; a copy or a flash read holds it from its start, then what the stick left after it
      if (r.form === 'file' ? k.size !== b.length : k.size > b.length) continue;
      if (await sumOf(k.size) !== String(k.sha256).toLowerCase()) continue;
      if (k.model !== radio.model) { other = other || k; continue; }
      const c = I.checkImage(b.subarray(0, k.size));
      if (!c.ok) return no(k.name + ' fails the image checks (' + c.errs.join('; ') + '), so the ' +
        'page won\'t write it. Nothing was written.');
      return { ok: true, form: r.form, image: c.padded, model: k.model, variant: NOT_STATED, name: k.name };
    }
    if (other) return no('This is ' + other.name + ', for another model of radio, not this one. Nothing was written.');
    const c = I.checkImage(b);
    if (!c.ok && r.form === 'file') return no('This isn\'t a firmware image (' + c.errs.join('; ') + '). Nothing was written.');
    return no('The app doesn\'t know this file as a stock firmware release for this radio. Nothing was written. Use the ' +
      'maker\'s update file for this model, or the USB stick (FW-NEW.bin, see the install guide).');
  }

  const api = { DUMP, AREA, NOT_STATED, KNOWN, region, recognise, sha256hex };
  root.PmrStock = api;
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
})(typeof window !== 'undefined' ? window : globalThis);
