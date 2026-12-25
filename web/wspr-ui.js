/* The WSPR beacon view: the band, the station the radio holds, power, how often, for how long, Start, Send one and Stop,
 * and WSPR_STATE in words. The radio sends by itself once started, so a start asks once (wspr.js ask). Only a press here
 * starts one: not a connect, a reconnect or a report from the radio. Stop is the one stop's source too, so the bar's
 * button and Esc end it. Shown when the radio reports Cap2.WSPR. Hooks into app.js's pmrViews. */
(function () {
  'use strict';
  const O = window.Oproto, W = window.OprotoWspr, F = window.OprotoFt8, S = window.PmrStrip;
  const $ = id => document.getElementById(id);
  let session = null, state = null, at = 0, timer = null, touched = false;
  const connected = () => !!(session && session.connected), control = () => connected() && session.access === O.Access.CONTROL;
  const put = (id, t) => { if ($(id).textContent !== t) $(id).textContent = t; };   // drawn each second: a live region must not repeat itself
  const say = t => put('wspr-msg', t);
  const now = () => Date.now();
  const options = (id, list, text) => { for (const v of list) { const o = document.createElement('option'); o.value = String(v); o.textContent = text(v); $(id).append(o); } };
  options('wspr-power', W.POWER, W.watts);
  options('wspr-every', W.EVERY, v => 'one slot in ' + v);
  options('wspr-hours', W.HOURS, v => v + (v === 1 ? ' hour' : ' hours'));
  options('wspr-band', [0].concat(W.DIALS.map(d => d[1])), hz => (hz ? W.DIALS.find(d => d[1] === hz)[0] + ', ' + W.mhz(hz) : 'Pick a band'));
  function show(v) { $('wspr-power').value = String(v.dw); $('wspr-every').value = String(v.every); $('wspr-hours').value = String(v.hours); }
  show(W.DEFAULTS);

  function draw() {
    const f = state && W.aged(state, (now() - at) / 1000), why = W.why({ connected: connected(), access: session && session.access, state: f });
    put('wspr-run', W.runLine(f));
    $('wspr-run').className = f && f.run > 1 ? 'on' : '';
    put('wspr-plan', [W.planLine(f), W.stopLine(f)].filter(Boolean).join(' '));
    put('wspr-last', W.lastLine(f));
    put('wspr-gives', W.powerLine(f));
    put('wspr-why', why);
    $('wspr-start').disabled = $('wspr-one').disabled = !!why;
    $('wspr-stop').disabled = !connected();   // any link may stop it, control or not, whatever the page last heard
    const set = !control() || !!(f && f.run);
    for (const id of ['wspr-power', 'wspr-every', 'wspr-hours', 'wspr-band', 'wspr-save', 'wspr-clock']) $(id).disabled = set;
  }
  function drawDial() {
    const st = session && session.state, d = st && W.DIALS.find(x => x[1] === st.rx_hz);
    $('wspr-dial').textContent = st ? W.mhz(st.rx_hz) : '-';
    $('wspr-band').value = d ? String(d[1]) : '0';
  }
  function took(f) {
    state = f; at = now();
    // the radio's own figures, until the user picks here; while one is on, always the ones it runs by
    if ((!touched || f.run) && W.POWER.includes(f.dw) && W.HOURS.includes(f.hours)) show({ dw: f.dw, hours: f.hours, every: W.EVERY.includes(f.every) ? f.every : +$('wspr-every').value });
    window.pmrTxStop.report('wspr', f.run !== 0);
    draw();
  }
  for (const id of ['wspr-power', 'wspr-every', 'wspr-hours']) $(id).onchange = () => { touched = true; };

  async function go(one) {
    const s = session, st = s && s.state;
    if ($('wspr-start').disabled || !control()) { draw(); return; }
    const v = { one, every: +$('wspr-every').value, hours: +$('wspr-hours').value, dw: +$('wspr-power').value, hz: st ? (st.tx_hz || st.rx_hz) : 0 };
    if (!window.confirm(W.ask(v))) { say('Not started.'); return; }
    if (session !== s || !control()) { say('Not started: the link or control went meanwhile.'); return; }
    try { const f = await W.start(s, v); if (session === s) { took(f); say(''); } }
    catch (e) { if (session === s) say(e && e.takenBack ? e.message : W.refused(e, s.wspr)); }
  }
  $('wspr-start').onclick = () => go(false);
  $('wspr-one').onclick = () => go(true);
  const stop = () => !!session && W.stop(session) >= 0;
  $('wspr-stop').onclick = () => { if (session) session.takeBack('wspr'); say(stop() ? 'Stop sent.' : 'No stop went out: stop it at the radio.'); };
  window.pmrTxStop.source('wspr', () => { if (!stop()) return false; say('Stop sent.'); return true; });

  // The band: WSPR mode, then its dial, on the sideband the strip keeps for this mode (USB at first)
  $('wspr-band').onchange = async () => {
    const hz = +$('wspr-band').value, s = session;
    if (!hz || !control()) { drawDial(); return; }
    try {
      await s.request(O.T.SET_VALUE, { item: O.MODE_ROW, value: W.ROW }, [O.T.SETTING]);
      const st = await s.request(O.T.STATE_GET, {}, [O.T.STATE]);
      let kept = {};
      try { kept = JSON.parse(window.localStorage.getItem('sideband-kept') || '{}') || {}; } catch (e) { /* storage off: USB */ }
      const side = S.sideFor(W.ROW, kept), mode = S.SIDE_OF_STATE[st.mode] === side ? {} : { mode: S.sideMode(st.mode, side) };
      await s.setState(Object.assign({ rx_hz: hz, tx_hz: hz }, mode));
      say('WSPR on ' + W.mhz(hz) + '.');
    } catch (e) { say(e.message); }
    drawDial();
  };
  $('wspr-clock').onclick = async () => {
    if (!control()) return;
    try { await F.setClock(session); say('The radio’s clock is set from this device’s, ' + F.timeOfDay(F.dayMs(now())) + ' UTC.'); } catch (e) { say(e.message); }
  };
  function showStation(st) {
    if (!st) return;
    $('wspr-call').value = st.call; $('wspr-grid').value = st.grid;
    $('wspr-station').textContent = st.call ? 'The radio has ' + st.call + ' in ' + st.grid + '.' : 'No call sign on the radio: nothing sends.';
  }
  $('wspr-save').onclick = async () => {
    if (!control()) return;
    try { showStation(await F.setStation(session, $('wspr-call').value, $('wspr-grid').value)); } catch (e) { $('wspr-station').textContent = e.message; }
  };

  const views = window.pmrViews || {};
  window.pmrViews = Object.assign({}, views, {
    connected(s) {
      if (views.connected) views.connected(s);
      const has = s.has2(O.Cap2.WSPR);
      $('wspr').hidden = !has;
      if (!has) return;
      session = s; state = null; touched = false; say(''); show(W.DEFAULTS);
      $('wspr-station').textContent = 'Station not read yet.';
      s.on('wspr', f => { if (session === s) took(f); }).on('access', draw).on('state', drawDial)
        .on('ft8station', f => showStation(F.parseStation(f.station)));
      if (s.wspr) took(s.wspr);   // the radio reports it right after HELLO
      F.readStation(s).then(st => { if (session === s) showStation(st); });
      if (window.setInterval) timer = window.setInterval(draw, 1000);
      draw(); drawDial();
    },
    closed() {
      if (views.closed) views.closed();
      if (timer !== null) window.clearInterval(timer);
      timer = null; session = null; state = null;
      window.pmrTxStop.report('wspr', false);
      $('wspr').hidden = true; draw(); drawDial();
    },
  });
  draw();
})();
