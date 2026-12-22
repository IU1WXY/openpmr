'use strict';
// refusal-texts: the app has a text for every refusal code the protocol table (docs/protocol.md, PTT_STATE's third
// byte) lists, so a refused key-up tells the user why. A code with no text shows its number.
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const O = require('../oproto.js');

// the codes of the protocol table: the text from "1-16 the TX policy's" to "A key-up refused from any source", the
// parentheses taken out (they nest), split at commas, each piece's leading "n" or "n-m"
function protocolCodes() {
  const doc = fs.readFileSync(path.join(__dirname, '../../docs/protocol.md'), 'utf8');
  const a = doc.indexOf("1-16 the TX policy's");
  const b = doc.indexOf('A key-up refused from any source', a);
  assert.ok(a > 0 && b > a, 'the TX refusal table in docs/protocol.md');
  let t = '', depth = 0;
  for (const ch of doc.slice(a, b)) {
    if (ch === '(') depth++;
    else if (ch === ')') depth--;
    else if (depth === 0) t += ch;
  }
  const codes = [];
  for (const piece of t.split(/[,;] /)) {
    const m = /^(\d+)(?:-(\d+))? [A-Za-z]/.exec(piece.trim());
    if (!m) continue;
    for (let c = +m[1]; c <= +(m[2] || m[1]); c++) codes.push(c);
  }
  return codes;
}

test('refusal texts: every code in the protocol table has a text', () => {
  const codes = protocolCodes();
  // the parse found the table: the policy's, the protection's and the other refusals
  for (const c of [1, 16, 17, 33, 47, 48, 56, 57, 60, 61, 62]) assert.ok(codes.includes(c), 'parsed ' + c);
  // 17 is "none named": it has no text on purpose (oproto.test.js)
  const missing = codes.filter(c => c !== 17 && !O.TX_CHECKS[c] && !O.TX_CHECKS_MORE[c]);
  assert.deepEqual(missing, [], 'codes with no text: ' + missing.join(', '));
});

test('refusal texts: the codes the open pull requests add have a text (63 #255, 64 #251, 65 #283, 66 #299)', () => {
  for (let c = 63; c <= 66; c++) assert.ok(O.TX_CHECKS_MORE[c], 'text for ' + c);
});

test('refusal texts: a code with no text shows its number', () => {
  assert.equal(O.txCheckText(2), 'TX lock on');
  assert.equal(O.txCheckText(57), O.TX_CHECKS_MORE[57]);
  assert.equal(O.txCheckText(200), 'check 200');
  assert.equal(O.txCheckText(17), 'check 17');
});
