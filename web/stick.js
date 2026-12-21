/* The update stick, made by the app (app/src/stick.rs does the drive work): the words the page shows for each drive,
 * the confirmation a format needs, and what to do next on the radio (docs/install.md). Pure, so test/stick.test.js
 * runs it without a window. The app lists only removable USB drives; the page offers only what the app's plan says:
 * "write" (the layout fits), "format" (only after a confirmation naming the drive's model and size), "never". */
(function (root) {
  'use strict';

  // drives are sold in decimal gigabytes, so the size reads as on the box
  function sizeText(bytes) {
    const b = Number(bytes) || 0;
    if (b >= 1e9) return (b / 1e9).toFixed(1) + ' GB';
    if (b >= 1e6) return Math.round(b / 1e6) + ' MB';
    return b + ' bytes';
  }

  function driveLabel(d) {
    return d.model + ', ' + sizeText(d.size) + ' (' + d.path + ')';
  }

  // what the page offers for the picked drive
  function offer(d) {
    const p = d.plan || {};
    if (p.action === 'write') return { action: 'write', button: 'Write the stick', say: 'Fits the radio: ' + p.layout + '. The page writes FW-NEW.bin to it and reads it back. Other files on the stick stay.' };
    if (p.action === 'format') return { action: 'format', button: 'Format and write the stick', say: 'Doesn\'t fit the radio yet: ' + p.layout + '. ' + p.why + ' Formatting it (FAT32, or FAT16 on a small stick) fixes that and erases everything on it.' };
    return { action: 'never', button: null, say: 'Can\'t be used: ' + (p.layout || 'unknown layout') + '. ' + (p.why || '') };
  }

  // the confirmation a format needs: it names the drive so the wrong one is easy to spot
  function confirmText(d) {
    return 'Erase everything on ' + d.model + ' (' + sizeText(d.size) + ', ' + d.path + ') and format it for the radio?';
  }

  // what the app's answer means for the page
  function listSay(drives) {
    if (!drives.length) return 'No USB stick found. Plug one in, then look again.';
    return drives.length === 1 ? 'One USB drive found.' : drives.length + ' USB drives found.';
  }

  // docs/install.md's steps on the radio, short
  const NEXT_STEPS = [
    'Charge the radio\'s battery: a power cut part way leaves no working firmware.',
    'Turn the radio off and put the stick in its USB-A port.',
    'Turn the radio on. If it starts its firmware instead of the updater, turn it off and on again holding the update key (docs/install.md).',
    'Wait for "Finished." and "Remove USB drive to reboot.", then pull the stick out: the radio restarts into the new firmware.',
    'Keep the stick out afterwards: with it in at power-on, the radio installs the file again.',
  ];

  const api = { sizeText, driveLabel, offer, confirmText, listSay, NEXT_STEPS };
  root.PmrStick = api;
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
})(typeof window !== 'undefined' ? window : globalThis);
