/* app-strip: the one mode list and the operating strip.
 * The mode list is the radio's own: the settings row "Mode" (O.MODE_ROW, the Mode key's modes, O.RADIO_MODES, then
 * "other"). Picking one sends SET_VALUE on that row, as the old Decoder mode list did. STATE carries the demodulator
 * (O.MODES: LSB, USB, CW, CW-R, AM, FM, DIG-L, DIG-U), so the sideband is shown beside the list from STATE, and picking
 * the other sideband sends STATE_SET's mode, as the old Mode list did: that keeps CW-R, DIG-L and DIG-U, which the
 * row has no entries for. With no row from the radio (an older radio, or no answer) the list shows the row STATE's
 * mode stands for. The strip holds the dial, step, mode, filter, power, meters and Hold to transmit (nav-strip, docs/
 * app-nav-design.md § 3): one row across the top on a laptop, three rows above the bottom bar on a phone, in place
 * whether control is held or not; the two control notices fold into one line while it is. On a phone the step, Mode
 * and Sideband, Filter and Power sit in sheets that open above the strip. While keyed the strip shows it (#strip.tx). */
(function (root) {
  'use strict';
  const O = root.Oproto || (typeof require === 'function' ? require('./oproto.js') : null);
  const OTHER = O.RADIO_MODES.length;                        // the row's last choice, "other": a mode not in the list
  const ROW_OF_STATE = [0, 1, 2, 2, 3, 4, 11, 11];           // STATE's mode -> the row: CW-R is CW, DIG-L and DIG-U are DIGI
  const SIDE_OF_STATE = ['LSB', 'USB', 'USB', 'LSB', '', '', 'LSB', 'USB'];   // CW is the upper side, CW-R the lower
  const PAIRS = [[0, 1], [0, 1], [3, 2], [3, 2], null, null, [6, 7], [6, 7]]; // STATE's mode -> its [lower, upper] modes

  // The row's choices for the list: the radio's names, then "other".
  const choices = () => O.RADIO_MODES.map((name, value) => ({ name, value })).concat([{ name: 'other', value: OTHER }]);
  // Picking a row: the request the page sends (the old Decoder mode list's SET_VALUE).
  const pick = row => ({ type: O.T.SET_VALUE, fields: { item: O.MODE_ROW, value: row } });
  // What the radio reports -> what the list shows: the row's value when the radio gave one, else STATE's mode's row.
  function shown(rowValue, stateMode) {
    const known = Number.isInteger(rowValue) && rowValue >= 0 && rowValue <= OTHER;
    return { row: known ? rowValue : (ROW_OF_STATE[stateMode] !== undefined ? ROW_OF_STATE[stateMode] : OTHER), fromRow: known,
      sideband: SIDE_OF_STATE[stateMode] || '' };
  }
  // The sideband choices beside the list, as STATE modes to send: none for AM and FM.
  function sidebands(stateMode) {
    const p = PAIRS[stateMode];
    return p ? [{ name: 'LSB', mode: p[0] }, { name: 'USB', mode: p[1] }] : [];
  }
  // The notices fold while control is held (body.held); they come back as they were when it isn't.
  function dock(rootEl, held) {
    rootEl.classList.toggle('held', !!held);
    return !!held;
  }

  // nav-strip: the phone's sheets. A sheet's button opens it, and the same button, Esc or a tap outside closes it.
  // Esc while keyed leaves the sheet open: Esc stops transmitting first (docs/app-nav-design.md § 3, Keyboard), and the
  // page's own Esc key does that. A tap on Hold to transmit leaves it open too, so Power can change while keyed.
  const SHEETS = ['freq', 'mode', 'filter', 'power'];
  const toggled = (open, name) => (open === name ? null : SHEETS.includes(name) ? name : open);
  const onEsc = (open, keyed) => (keyed ? open : null);
  const tapCloses = (open, inSheet, onButton, onPtt) => !!open && !inSheet && !onButton && !onPtt;
  // The phone's buttons: what each sheet holds, or its name when it holds nothing yet.
  function labels(v) {
    const mode = [v.mode, v.sideband].filter(Boolean).join(' ');
    return { mode: mode || 'Mode', filter: v.filter || 'Filter', power: v.power ? (v.watts ? v.power + ' W' : 'Power ' + v.power) : 'Power' };
  }
  // While keyed: a red edge, and Forward and SWR in place of Signal (CSS on #strip.tx).
  function keyed(stripEl, on) {
    stripEl.classList.toggle('tx', !!on);
    return !!on;
  }
  const picked = s => (s && s.selectedIndex >= 0 && s.options[s.selectedIndex] ? s.options[s.selectedIndex].text : '');
  // The buttons follow the controls: called whenever the page enables them, and on each change in the strip.
  function refresh(doc) {
    const g = id => doc.getElementById(id), sb = g('sideband'), pl = g('power-label');
    if (!g('sb-mode')) return null;
    const l = labels({ mode: picked(g('mode')), sideband: sb && sb.value ? picked(sb) : '', filter: picked(g('filter')),
      power: g('power').value, watts: !pl || /W/.test(pl.textContent) });
    for (const [n, name] of [['mode', 'Mode'], ['filter', 'Filter'], ['power', 'Power']]) {
      const b = g('sb-' + n);
      b.textContent = l[n];
      b.setAttribute('aria-label', name + ': ' + l[n]);
      b.disabled = g(n).disabled;
    }
    return l;
  }
  function wire(doc) {
    const strip = doc.getElementById('strip'), ptt = doc.getElementById('ptt'), freq = doc.getElementById('freq');
    if (!strip || !ptt || !doc.getElementById('sb-mode')) return null;
    const sheet = n => doc.getElementById('sheet-' + n), btn = n => doc.getElementById('sb-' + n);
    let open = null;
    function show(name) {
      open = name;
      for (const n of SHEETS) {
        sheet(n).classList.toggle('open', n === open);
        const b = btn(n); if (b) b.setAttribute('aria-expanded', String(n === open));
      }
      return open;
    }
    for (const n of SHEETS) { const b = btn(n); if (b) b.addEventListener('click', () => show(toggled(open, n))); }
    if (freq) for (const ev of ['focus', 'click']) freq.addEventListener(ev, () => show('freq'));   // the dial opens the frequency's sheet, with its step
    doc.addEventListener('keydown', e => { if (e.key === 'Escape' && open) show(onEsc(open, strip.classList.contains('tx'))); });
    doc.addEventListener('pointerdown', e => {
      if (!open) return;
      const t = e.target, inSheet = sheet(open).contains(t) || (open === 'freq' && !!freq && freq.contains(t));
      if (tapCloses(open, inSheet, !!(t && t.closest && t.closest('.sheet-btn')), ptt.contains(t))) show(null);
    });
    for (const ev of ['change', 'input']) strip.addEventListener(ev, () => refresh(doc));
    const sync = () => keyed(strip, ptt.getAttribute('aria-pressed') === 'true');
    if (root.MutationObserver) new root.MutationObserver(sync).observe(ptt, { attributes: true, attributeFilter: ['aria-pressed'] });
    sync();
    refresh(doc);
    return { show, open: () => open, sync };
  }

  const api = { OTHER, ROW_OF_STATE, SIDE_OF_STATE, SHEETS, choices, pick, shown, sidebands, dock, toggled, onEsc, tapCloses, labels, keyed, refresh, wire };
  if (typeof document !== 'undefined' && root.document === document) api.wired = wire(document);
  root.PmrStrip = api;
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
})(typeof window !== 'undefined' ? window : globalThis);
