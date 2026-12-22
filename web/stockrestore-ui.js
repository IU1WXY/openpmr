/* "Put a backup back" in the "Back up the stock radio" section: writes a stock backup back to a radio on the stock
 * firmware (stockrestore.js). The port opens as the backup's does (stockbackup.js connectSerial: RTS and DTR low before
 * any byte). The page saves a fresh backup of the radio first and waits for "Write the backup" before it writes. */
(function () {
  'use strict';
  const B = window.StockBackup, R = window.StockRestore, $ = id => document.getElementById(id);
  if (!B || !R || !$('sr-start')) return;
  const say = t => { $('sr-say').textContent = t; };
  const lines = l => { $('sr-done').textContent = l.join('\n'); $('sr-done').hidden = false; };
  let file = null, busy = false;
  function draw() {
    $('sr-start').disabled = busy || !file;
    $('sr-start').title = file ? '' : 'Open the backup to put back first.';
    $('sr-open').disabled = busy;
  }
  function save(doc) {
    const stamp = doc.time.slice(0, 16).replace(/[-:]/g, '').replace('T', '-'), name = 'pmr171-stock-before-' + stamp + '.json';
    const a = document.createElement('a');
    a.href = URL.createObjectURL(new Blob([B.toText(doc)], { type: 'application/json' }));
    a.download = name; a.click();
    setTimeout(() => URL.revokeObjectURL(a.href), 10000);
    return name;
  }
  // The before file goes to Downloads; nothing is written until the person has seen it there and pressed Write.
  function saveBefore(doc) {
    const name = save(doc);
    say('Saved the radio as it is now: ' + name + ' in your Downloads folder. Check that it is there, then press "Write the backup". ' +
      'To go back later, put that file back the same way.');
    $('sr-write').hidden = false; $('sr-cancel').hidden = false;
    return new Promise((resolve, reject) => {
      const end = ok => {
        $('sr-write').hidden = true; $('sr-cancel').hidden = true;
        $('sr-write').onclick = null; $('sr-cancel').onclick = null;
        if (ok) { say('Writing...'); resolve(); } else reject(new Error('Cancelled. Nothing was written.'));
      };
      $('sr-write').onclick = () => end(true); $('sr-cancel').onclick = () => end(false);
    });
  }
  $('sr-open').addEventListener('click', () => $('sr-file').click());
  $('sr-file').addEventListener('change', async () => {
    const f = $('sr-file').files[0];
    $('sr-file').value = ''; file = null;
    if (f) {
      try {
        file = B.openBackup(await f.text());
        lines(B.summary(file));
        say('Opened ' + f.name + '. Its checksum matches. Press "Put it back" to write it to the radio.');
      } catch (e) { $('sr-done').hidden = true; say(e.message); }
    }
    draw();
  });
  $('sr-start').addEventListener('click', async () => {
    if (!file) return;
    if (!('serial' in navigator)) { say('This browser can\'t open a serial port. Use Chrome or Edge on a computer.'); return; }
    if (!$('sb-txoff').checked) { say('Turn SET › TX-EN off on the radio first, then tick the box above.'); return; }
    let port;
    try { port = await navigator.serial.requestPort({ filters: [B.USB_ID] }); } catch (e) {
      if (e && e.name === 'NotFoundError') say('No radio was picked. The list shows only a PMR-171 connected by its USB-C port.');
      return;
    }
    let conn = null;
    busy = true; draw(); $('sr-progress').hidden = false; $('sr-progress').value = 0;
    say('Checking the radio and reading it as it is now...');
    const steps = { before: 'Reading the radio as it is now', write: 'Writing and reading back channels', region: 'Setting the region' };
    try {
      try { conn = await B.connectSerial(port); } catch (e) {
        if (e.code === 'lines') throw e;
        throw new Error('The port didn\'t open: ' + e.message + ' If this page is connected to it, disconnect first.');
      }
      const r = await R.restore(conn.link, file, {
        saveBefore, stockVersion: file.stock_version,
        progress: p => { $('sr-progress').value = p.done / p.total; if (p.step !== 'before') say(steps[p.step] + ': ' + p.done + ' of ' + p.total + '.'); },
      });
      lines(R.summary(r));
      say('Done. The radio was read back after each write and matches the backup, apart from what is listed below.');
    } catch (e) {
      say(e.message);
    } finally {
      if (conn) await conn.close();
      $('sb-txoff').checked = false;                        // TX-EN can come back on at a power-up: ask each time
      busy = false; $('sr-progress').hidden = true; draw();
    }
  });
  draw();
})();
