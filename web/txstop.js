/* nav-stop: the one stop (docs/app-dashboard.md § 1, docs/app-nav-design.md § 6 job 5). Every way the page sends (PTT
 * held, FT8 or FT4, JS8, the CW queue, Olivia, the RTTY and PSK box, NBEMS, SSTV) reports its start and end here, and
 * hands over its own stop. The bar's transmit button reads from here: idle "Hold to transmit"; while anything sends it
 * fills red and names the source ("Sending FT8. Stop"), and a click or Esc calls the stop of every source that sends.
 * Two more show here with no stop the page can send: the radio's tuner tuning (TUNER_STATE state 2) and the radio keyed
 * by something other than this page (TX_STATE with none of the page's sources on: the radio's own PTT, or another
 * program on the serial port). The protocol has no message that ends either, so the button names it and says so.
 * No send ends silently: every end the stop did not ask for (the radio ending a run, a refusal, a lost link) leaves a
 * line saying which source ended, for the reason line beside the button. */
(function (root) {
  'use strict';
  const NAMES = { ptt: 'PTT', ft8: 'FT8', ft4: 'FT4', js8: 'JS8', cw: 'CW', olivia: 'Olivia', text: 'RTTY or PSK', nbems: 'NBEMS',
    sstv: 'SSTV', tune: 'the tune', remote: 'keyed elsewhere' };
  const NO_STOP = new Set(['tune', 'remote']);   // nothing the page sends ends these
  const QUIET_MS = 1000;   // TX_STATE this soon after the page's own send ended is its tail, not another sender

  class Hub {
    constructor() { this.on = new Map(); this.stops = new Map(); this.seq = 0; this.endedAt = -Infinity; this.said = ''; this.fns = []; }
    // a sender hands over its stop once: fn() ends its send (sends the radio's stop, clears its queue)
    source(id, fn) { if (!(id in NAMES) || NO_STOP.has(id)) throw new Error('no such source: ' + id); this.stops.set(id, fn); return this; }
    listen(fn) { this.fns.push(fn); return this; }
    // a sender's state: on while it sends; name overrides the shown name (FT4 on the FT8 panel)
    report(id, on, name, now) {
      if (!(id in NAMES)) throw new Error('no such source: ' + id);
      const was = this.on.get(id);
      if (on) {
        if (was && (!name || was.name === name)) return false;
        this.on.set(id, { name: name || (was && was.name) || NAMES[id], seq: was ? was.seq : ++this.seq });
        if (id !== 'remote') this.on.delete('remote');
      } else {
        if (!was) return false;
        this.on.delete(id);
        if (id !== 'remote') this.endedAt = now === undefined ? Date.now() : now;
        if (!this.stopping && id !== 'ptt' && id !== 'remote') this.said = 'Sending ' + was.name + ' ended.';
      }
      this.fns.forEach(f => f(this));
      return true;
    }
    // TX_STATE seen: the radio is keyed. With none of the page's own sources on, something else keyed it.
    keyed(now) {
      const t = now === undefined ? Date.now() : now;
      if ([...this.on.keys()].some(k => k !== 'remote')) return false;
      if (t - this.endedAt < QUIET_MS) return false;
      return this.report('remote', true, null, t);
    }
    unkeyed(now) { return this.report('remote', false, null, now); }
    // the source the button names: the one started last
    current() {
      let best = null;
      for (const [id, v] of this.on) if (!best || v.seq > best.seq) best = { id, name: v.name, seq: v.seq };
      return best && { id: best.id, name: best.name, stoppable: !NO_STOP.has(best.id) };
    }
    sending() { return this.on.size > 0; }
    label() {
      const c = this.current();
      if (!c) return 'Hold to transmit';
      if (c.id === 'ptt') return 'Transmitting. Release to stop';
      if (c.id === 'tune') return 'Tuning. Stop at the radio';
      if (c.id === 'remote') return 'Keyed elsewhere. Stop there';
      return 'Sending ' + c.name + '. Stop';
    }
    // the one stop: calls the stop of every source that sends. Returns { stopped, cannot, failed } (ids).
    stop(now) {
      const out = { stopped: [], cannot: [], failed: [] };
      this.stopping = true;
      try {
        for (const id of [...this.on.keys()]) {
          const fn = this.stops.get(id);
          if (!fn) { out.cannot.push(id); continue; }
          try { fn(); out.stopped.push(id); this.report(id, false, null, now); } catch (e) { out.failed.push(id); }
        }
      } finally { this.stopping = false; }
      const names = ids => ids.map(i => NAMES[i]).join(', ');
      this.said = out.failed.length ? 'The stop of ' + names(out.failed) + ' failed: stop it at the radio.'
        : out.cannot.length ? 'The page has no stop for ' + names(out.cannot) + ': stop it at the radio.'
          : out.stopped.length ? 'Stopped ' + names(out.stopped) + '.' : '';
      this.fns.forEach(f => f(this));
      return out;
    }
    // the last end or stop, once: for the reason line beside the button
    take() { const s = this.said; this.said = ''; return s; }
  }

  const api = { Hub, NAMES, NO_STOP, QUIET_MS };
  root.PmrTxStop = api;
  if (typeof window !== 'undefined' && !window.pmrTxStop) window.pmrTxStop = new Hub();
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
})(typeof window !== 'undefined' ? window : globalThis);
