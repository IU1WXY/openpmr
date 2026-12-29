/* SPDX-License-Identifier: GPL-3.0-or-later
 * STATE's mode is named by its own list, O.MODES. O.RADIO_MODES is the Mode key's: from 3 up the names differ, and AM shows as FM. */
'use strict';
const { test } = require('node:test');
const assert = require('node:assert');
const fs = require('node:fs'), path = require('node:path');

test('no page reads STATE\'s mode by the Mode key\'s list', () => {
  const dir = path.join(__dirname, '..'), bad = [];
  for (const f of fs.readdirSync(dir).filter(n => n.endsWith('.js')))
    fs.readFileSync(path.join(dir, f), 'utf8').split('\n').forEach((l, i) => {
      if (/RADIO_MODES[^\[\];]*\[\]\)\[[^\]]*\bmode\]|RADIO_MODES\[[^\]]*\bmode\]|\.mode\s*[!=]==\s*O\.RADIO_MODES\.indexOf/.test(l)) bad.push(f + ':' + (i + 1));
    });
  assert.strictEqual(bad.join(' '), '');
});
