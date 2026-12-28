/* The spectrum's trace and the waterfall, one drawing for every page: the radio page, FT8, JS8, CW, pictures and text.
 *
 * Rows come when the radio sends them (SPECTRUM, 1 to 30 a second and 32 to 512 points by docs/protocol.md § 4; the app
 * asks for 20, and Bluetooth gives 14 at 512 points), or from the receive audio (Ear, below). The picture doesn't wait
 * for them: it moves by the clock, at the screen's own rate, a fixed number of pixels a second.
 *   Clock  gives each row its time, with the link's jitter taken out.
 *   Level  the noise floor and the top, in dB: slow, so the picture doesn't pump; quick only after a real change.
 *   Fall   paints each line of real pixels once, from the rows around its time and with the bins smoothed across, into
 *          a ring a little higher and twice as wide as the picture. A frame is then a copy of that ring, a part of a
 *          pixel further down. The ring's columns stand for frequencies, so tuning only moves where the copy starts:
 *          the picture shifts sideways and nothing is lost.
 * Frequencies are on an axis that grows to the right: Hz on the radio page, the audio's Hz from the dial elsewhere. */
(function (root) {
  'use strict';
  const page = () => (typeof document !== 'undefined' ? document : root.document);
  const mod = (a, n) => ((a % n) + n) % n, clamp = (v, a, b) => (v < a ? a : v > b ? b : v);

  // --- colours -------------------------------------------------------------------------------------------------
  const parse = h => { const m = /^rgba?\(([^)]*)\)/.exec(h); if (m) { const v = m[1].split(/[ ,/]+/).map(Number); return [v[0], v[1], v[2], v.length > 3 ? v[3] : 1]; } const s = h.replace('#', ''), n = i => parseInt(s.slice(i, i + 2), 16); return [n(0), n(2), n(4), s.length > 6 ? n(6) / 255 : 1]; };
  const lin = v => ((v /= 255) <= 0.04045 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4));
  const gam = v => 255 * (v <= 0.0031308 ? 12.92 * v : 1.055 * Math.pow(v, 1 / 2.4) - 0.055);
  function lab(hex) {   // OKLab: equal steps look equal, so a weak signal's colours don't bunch up
    const [r, g, b] = parse(hex).map((v, i) => (i < 3 ? lin(v) : v));
    const l = Math.cbrt(0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b), m = Math.cbrt(0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b), s = Math.cbrt(0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b);
    return [0.2104542553 * l + 0.793617785 * m - 0.0040720468 * s, 1.9779984951 * l - 2.428592205 * m + 0.4505937099 * s, 0.0259040371 * l + 0.7827717662 * m - 0.808675766 * s];
  }
  function unlab([L, a, b]) {
    const l = (L + 0.3963377774 * a + 0.2158037573 * b) ** 3, m = (L - 0.1055613458 * a - 0.0638541728 * b) ** 3, s = (L - 0.0894841775 * a - 1.291485548 * b) ** 3;
    return [4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s, -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s, -0.0041960863 * l - 0.7034186147 * m + 1.707614701 * s].map(v => clamp(Math.round(gam(clamp(v, 0, 1))), 0, 255));
  }
  function ramp(stops) {   // 256 colours as the four bytes of a pixel each
    const px = new Uint32Array(256), by = new Uint8ClampedArray(px.buffer), at = stops.map(s => [s[0], lab(s[1])]);
    for (let i = 0, k = 1; i < 256; i++) {
      const x = i / 255; while (k < at.length - 1 && x > at[k][0]) k++;
      const [a, A] = at[k - 1], [b, B] = at[k], t = clamp((x - a) / (b - a), 0, 1), c = unlab(A.map((v, j) => v + (B[j] - v) * t));
      by.set([c[0], c[1], c[2], 255], i * 4);
    }
    return px;
  }
  const alpha = (hex, a) => { const c = parse(hex); return 'rgba(' + c[0] + ',' + c[1] + ',' + c[2] + ',' + (c[3] * a).toFixed(3) + ')'; };

  // --- time: rows come early, late and in pairs; the picture wants them evenly -------------------------------------
  class Clock {
    constructor(dt) { this.dt = dt; this.n = 0; this.skip = 0; }
    stamp(now) {
      if (!this.n++) { this.last = now; this.t = now; return now; }
      const gap = now - this.last; this.last = now;
      if (gap > Math.max(1, 6 * this.dt)) { this.skip += now - this.skip - (this.t + this.dt); this.t += this.dt; return this.t; }   // a stop: the picture stood still, and goes on from there
      this.dt += (gap - this.dt) * Math.max(0.03, 1 / (this.n + 3));
      const due = this.t + this.dt, off = now - this.skip - due;
      this.t = Math.max(this.t + this.dt * 0.25, due + off * 0.15);
      return this.t;
    }
  }

  // --- the floor and the top ---------------------------------------------------------------------------------------
  class Level {
    constructor(o) { this.o = Object.assign({ at: 0.35, up: 2, down: 4, least: 34, most: 50 }, o); this.floor = null; this.far = 0; }
    measure(db, a, b) {   // the noise: the level a third of the bins are under. The peak: the strongest pair of bins.
      let lo = Infinity, hi = -Infinity, peak = -Infinity;
      for (let i = a; i < b; i++) { const v = db[i]; if (v < lo) lo = v; if (v > hi) hi = v; if (i > a) { const p = (v + db[i - 1]) / 2; if (p > peak) peak = p; } }
      const k = 127 / Math.max(1e-6, hi - lo), h = this.h || (this.h = new Uint16Array(128)); h.fill(0);
      for (let i = a; i < b; i++) h[(db[i] - lo) * k | 0]++;
      let n = 0, i = 0; for (const want = (b - a) * this.o.at; i < 127 && (n += h[i]) < want; i++);
      return [lo + (i + 0.5) / k, peak];
    }
    follow(db, a, b, dt) {
      const o = this.o, [noise, peak] = this.measure(db, a, b);
      if (this.floor === null) { this.floor = noise; this.top = clamp(peak, noise + o.least, noise + o.most); return; }
      const d = noise - this.floor;
      this.far = Math.abs(d) > 7 ? this.far + dt : 0;               // another band, an attenuator, an antenna: it stays far for a while
      const fast = this.far > 0.5 ? 30 : 1;
      this.floor += clamp(d * Math.min(1, dt * 0.9 * fast), -o.down * fast * dt, o.up * fast * dt);
      const want = clamp(peak, this.floor + o.least, this.floor + o.most), e = want - this.top;
      this.top += clamp(e, -1.5 * fast * dt, 10 * fast * dt);
    }
    reset() { this.floor = null; this.far = 0; }
  }

  // --- the picture -------------------------------------------------------------------------------------------------
  const PH = 64, MITCHELL = (() => {   // four neighbours' shares by phase (Mitchell and Netravali, 1/3 and 1/3): smooth, and a lone carrier keeps its height
    const w = new Float32Array(PH * 4), f = x => { x = Math.abs(x); return x < 1 ? (7 * x * x * x - 12 * x * x + 16 / 3) / 6 : x < 2 ? (-7 / 3 * x * x * x + 12 * x * x - 20 * x + 32 / 3) / 6 : 0; };
    for (let p = 0; p < PH; p++) for (let j = 0; j < 4; j++) w[p * 4 + j] = f((p + 0.5) / PH + 1 - j);
    return w;
  })();
  const spline = x => (x < 1 ? 2 / 3 - x * x + x * x * x / 2 : x < 2 ? (2 - x) ** 3 / 6 : 0);
  const GONE = -999;

  class Fall {
    /* falls: the waterfall's canvas; trace: the spectrum's, if any; look: a look's fall row; speed: CSS pixels a second;
     * band: [lo, hi] Hz from the centre to measure the floor in; marks(g, fall, 'falls' | 'trace'): the page's own marks;
     * moved(fall): the picture moved sideways; scale: words for the dB lines, or none. */
    constructor(o) {
      this.o = Object.assign({ speed: 24, dpr: 0, rate: 20, soft: 1, tint: true }, o);
      this.now = o.now || (() => (root.performance ? root.performance.now() : Date.now()));
      this.raf = o.raf || (f => (root.requestAnimationFrame ? root.requestAnimationFrame(f) : 0));
      this.still = o.still !== undefined ? o.still : !!(root.matchMedia && root.matchMedia('(prefers-reduced-motion: reduce)').matches);
      this.clock = new Clock(1 / this.o.rate); this.level = new Level(o.level);
      this.rows = []; this.p = -1; this.w = 0; this.at = 0; this.to = null; this.span = 0; this.pass = null; this.cost = 0; this.slow = 0; this.busy = false;
      this.look(o.look);
    }
    look(c) {
      this.c = c; this.lut = ramp(c.ramp); this.fade = null;
      if (this.ring) { for (let y = 0; y < this.H; y++) this.put(y); this.wake(); }
    }
    // --- what comes in
    push(r) {   // { centre, span, db } on the axis; or points with floor and step as the radio sends them
      const n = r.db ? r.db.length : r.points.length; if (!n || !r.span) return;
      let db = r.db; if (!db) { db = new Float32Array(n); for (let i = 0; i < n; i++) db[i] = r.floor + r.points[i] * r.step; }
      const now = this.now() / 1000;
      if (this.to === null) this.view(r.centre, this.o.span || r.span, true);
      // more rows than lines: put them together by power, so noise gets smoother and nothing short is lost
      const many = Math.floor(1 / (this.v || this.o.speed) / this.clock.dt / 0.6), s = this.sum;
      if (s && (s.centre !== r.centre || s.n !== n || s.span !== r.span)) this.sum = null;
      const t = this.clock.stamp(now);
      if (many > 1) {
        const q = this.sum || (this.sum = { a: new Float32Array(n), n, k: 0, t: 0, centre: r.centre, span: r.span });
        for (let i = 0; i < n; i++) q.a[i] += Math.pow(10, db[i] / 10);
        q.t += t; if (++q.k < many) return this.wake();
        db = new Float32Array(n); for (let i = 0; i < n; i++) db[i] = 10 * Math.log10(q.a[i] / q.k);
        this.take({ t: q.t / q.k, centre: r.centre, span: r.span, db }, this.clock.dt * many); this.sum = null;
      } else this.take({ t, centre: r.centre, span: r.span, db: this.calm(db, r) }, this.clock.dt);
      this.wake();
    }
    // One look at noise jumps 6 dB from row to row and bin to bin: snow. A small change is taken slowly, a real one at once.
    calm(db, r) {
      const n = db.length, bin = r.span / n, m = this.mean, by = m && m.n === n && m.span === r.span ? Math.round((r.centre - m.centre) / bin) : n, out = new Float32Array(n);
      for (let i = 0; i < n; i++) {
        const j = i + by; if (j < 0 || j >= n) { out[i] = db[i]; continue; }
        const e = db[i] - m.db[j]; out[i] = m.db[j] + e * (e > 0 ? clamp((e - 4) / 9, 0.18, 1) : clamp(-e / 24, 0.18, 0.6));
      }
      this.mean = { n, span: r.span, centre: by && by < n ? m.centre + by * bin : by ? r.centre : m.centre, db: out };
      const soft = new Float32Array(n);   // and across: a bin that stands out stays as it is, the grain between is evened out
      for (let i = 0; i < n; i++) { const e = (out[i ? i - 1 : 0] + out[i < n - 1 ? i + 1 : i]) / 2 - out[i]; soft[i] = out[i] + e * 0.55 * clamp(2 - Math.abs(e) / 4, 0, 1); }
      return soft;
    }
    take(r, dt) {
      const bin = r.span / r.db.length, lo = r.centre - r.span / 2, b = this.o.band || [-this.span / 2, this.span / 2], n = r.db.length;
      let i = clamp(Math.floor((this.to + b[0] - lo) / bin), 0, n), j = clamp(Math.ceil((this.to + b[1] - lo) / bin), 0, n);
      if (j - i < 8) { i = 0; j = n; }
      this.level.follow(r.db, i, j, dt);
      r.floor = this.level.floor; r.top = this.level.top; r.dt = dt; this.step = dt;
      this.rows.push(r);
      const keep = (this.h || 400) / (this.v || this.o.speed) + 1; let k = 0; while (this.rows[k].t < r.t - keep) k++;
      if (k) this.rows.splice(0, k);
      this.fresh = r;
    }
    // Where the middle is, and how wide. Small moves glide; a far one starts a clean picture, as the old one has nothing to do with it.
    view(centre, span, now) {
      if (this.to === null) now = true;
      if (span && span !== this.span) { this.span = span; this.resize = true; }
      const far = this.to !== null && Math.abs(centre - this.at) > 1.5 * this.span;
      this.to = centre;
      if (now || far || this.still) { if (far) this.clear(); this.at = centre; }
      this.wake();
    }
    band(pass) { this.pass = pass; this.wake(); }   // { lo, hi, tune }, each in Hz from the middle: they stay put while the picture moves
    // Other canvases: a page that builds itself again goes on with the picture it had.
    on(falls, trace) { this.o.falls = falls; this.o.trace = trace || null; this.resize = true; this.fade = null; this.wake(); }
    other() { this.sum = this.mean = null; this.level.reset(); }   // the rows come from somewhere else now: another scale
    heard(hz) { const c = Math.floor(hz / this.per), y = mod(-this.p, this.H); return c >= this.from[y] && c < this.till[y] ? this.lev[y * this.W + mod(c, this.W)] / 255 : 0; }   // the newest line there, 0 to 1
    x(hz) { return (hz - this.at) / this.span * this.w / this.d + this.w / this.d / 2; }   // in CSS pixels
    hz(x) { return this.at + (x * this.d / this.w - 0.5) * this.span; }
    clear() { this.rows = []; this.sum = this.mean = null; this.level.reset(); if (this.ring) { this.lev.fill(0); for (let y = 0; y < this.H; y++) { this.from[y] = this.till[y] = 0; this.put(y); } } this.range = null; }

    // --- the ring: line p of the picture is at row mod(-p, H), its column c (a frequency) at mod(c, W)
    fit() {
      const cv = this.o.falls, d = Math.min(this.o.dpr || root.devicePixelRatio || 1, this.slow ? 1 : 2), w = Math.round(cv.clientWidth * d), h = Math.round(cv.clientHeight * d);
      if (w < 8 || h < 2 || !this.span) return false;
      if (w === this.w && h === this.h && d === this.d && !this.resize) return true;
      const old = this.ring && { W: this.W, H: this.H, hz: this.per, v: this.v, p: this.p, lev: this.lev, from: this.from, till: this.till };
      Object.assign(this, { w, h, d, W: 2 * w, H: h + 2, per: this.span / w, v: this.o.speed * d, resize: false, range: null, fade: null });
      const { W, H } = this;
      cv.width = w; cv.height = h; this.g = cv.getContext('2d', { alpha: false }) || cv.getContext('2d');
      if (!this.ring) { this.ring = this.o.ring || page().createElement('canvas'); }
      this.ring.width = W; this.ring.height = H + 1; this.rg = this.ring.getContext('2d');
      this.lev = new Uint8Array(W * H); this.from = new Float64Array(H); this.till = new Float64Array(H);
      this.line = this.rg.createImageData(W, 1); this.pix = this.line.data.buffer ? new Uint32Array(this.line.data.buffer) : null;
      this.acc = new Float32Array(W); this.wt = new Float32Array(W); this.cur = new Float32Array(W).fill(GONE); this.top = new Float32Array(W).fill(GONE); this.tgt = new Float32Array(W).fill(GONE); this.held = new Float32Array(W);
      for (const r of this.rows) r.px = null;
      this.p = old ? Math.floor(old.p / old.v * this.v) : -1;
      if (old && old.p >= 0) for (let p = Math.max(0, this.p - H + 1); p <= this.p; p++) {   // another size: the picture so far, stretched to it
        const q = Math.floor((p + 0.5) / this.v * old.v); if (q > old.p || q <= old.p - old.H) continue;
        const y = mod(-p, H), o = mod(-q, old.H), k = this.per / old.hz, a = Math.ceil(old.from[o] / k), b = Math.floor(old.till[o] / k);
        for (let c = Math.max(a, b - W); c < b; c++) this.lev[y * W + mod(c, W)] = old.lev[o * old.W + mod(Math.floor((c + 0.5) * k), old.W)];
        this.from[y] = Math.max(a, b - W); this.till[y] = b;
      }
      for (let y = 0; y < H; y++) this.put(y);
      return true;
    }
    put(y) {
      const { W, lut, pix } = this, at = y * W, lev = this.lev;
      if (pix) for (let c = 0; c < W; c++) pix[c] = lut[lev[at + c]];
      this.rg.putImageData(this.line, 0, y);
      if (!y) this.rg.putImageData(this.line, 0, this.H);   // the first row again under the last: the seam has its own neighbour
    }
    columns(r) {   // a row's bins on the ring's columns, around the middle
      if (r.px && r.per === this.per) return r.px;
      let db = r.db, n = db.length; const mid = Math.round(this.to / this.per), room = Math.round(this.w * 0.75);
      const few = Math.floor(this.per / (r.span / n));
      if (few > 1) { const m = Math.ceil(n / few), a = new Float32Array(m).fill(-Infinity); for (let i = 0; i < n; i++) { const j = i / few | 0; if (db[i] > a[j]) a[j] = db[i]; } db = a; n = m; }   // more bins than pixels: the strongest, as the radio does
      const bin = r.span / n, lo = r.centre - r.span / 2, a = Math.max(Math.floor(lo / this.per), mid - room), b = Math.min(Math.ceil((lo + r.span) / this.per), mid + room), px = new Float32Array(Math.max(0, b - a));
      for (let c = a, pos = ((a + 0.5) * this.per - lo) / bin - 0.5, dp = this.per / bin; c < b; c++, pos += dp) {
        const i = Math.floor(pos), w = ((pos - i) * PH | 0) * 4, i0 = i < 1 ? 0 : i - 1, i1 = i < 0 ? 0 : i, i2 = i + 1 < n ? i + 1 : n - 1, i3 = i + 2 < n ? i + 2 : n - 1;
        px[c - a] = db[i0] * MITCHELL[w] + db[i1] * MITCHELL[w + 1] + db[i2] * MITCHELL[w + 2] + db[i3] * MITCHELL[w + 3];
      }
      r.per = this.per; r.a = a; r.b = Math.max(a, b); return (r.px = px);
    }
    paint(p) {   // one line of pixels: the rows around its time, the nearest most
      const { W, acc, wt, rows, lev } = this, t = (p + 0.5) / this.v, y = mod(-p, this.H), s = Math.max(this.step, 1 / this.v) * this.o.soft;
      let first = null, floor = 0, top = 0, sum = 0; acc.fill(0); wt.fill(0);
      const add = (r, k) => {
        const px = this.columns(r); if (!px.length) return;
        if (!first) { first = r; this.from[y] = r.a; this.till[y] = r.b; } else if (Math.abs(r.a - first.a) >= this.w) return;
        this.from[y] = Math.min(this.from[y], r.a); this.till[y] = Math.max(this.till[y], r.b);
        floor += r.floor * k; top += r.top * k; sum += k;
        for (let c = mod(r.a, W), i = 0; i < px.length; i++) { acc[c] += px[i] * k; wt[c] += k; if (++c === W) c = 0; }
      };
      let i = rows.length - 1; while (i >= 0 && rows[i].t > t + 2 * s) i--;
      const near = i;
      for (; i >= 0 && rows[i].t > t - 2 * s; i--) { const k = spline(Math.abs(rows[i].t - t) / s); if (k > 1e-4) add(rows[i], k); }
      if (!first && near >= 0 && t - rows[near].t < 1.5) add(rows[near], 1);   // the link missed some: the last one stays
      if (!first) { this.from[y] = this.till[y] = 0; lev.fill(0, y * W, y * W + W); return this.put(y); }
      const lo = floor / sum - LIFT, k = 255 / (top / sum - lo);
      for (let c = 0, o = y * W; c < W; c++, o++) lev[o] = wt[c] > 0 ? clamp((acc[c] / wt[c] - lo) * k, 1, 255) : 0;
      this.put(y);
    }

    // --- a frame
    wake() { if (!this.busy) { this.busy = true; this.raf(() => this.tick()); } }
    tick() {
      this.busy = false;
      const t0 = this.now(), now = t0 / 1000, gone = this.was ? Math.min(0.25, now - this.was) : 1 / 60;
      if (this.still && this.was && now - this.was < 0.24) { this.wake(); return; }   // asked for less motion: four steps a second
      if (!this.o.falls.clientWidth || !this.fit()) { this.was = 0; return; }        // not on the screen: the next row asks again
      this.pace(gone); this.was = now;
      const move = this.to - this.at, near = Math.abs(move) < this.per * 0.6;
      if (move) { this.at = near ? this.to : this.at + move * (1 - Math.exp(-gone / 0.055)); if (this.o.moved) this.o.moved(this); }
      const last = this.rows.length ? this.rows[this.rows.length - 1].t : 0, lag = 2 * Math.max(this.step || 0, 1 / this.v) * this.o.soft + Math.min(0.12, this.clock.dt);
      const T = Math.max(this.T || 0, Math.min(now - this.clock.skip - lag, last)), pos = T * this.v, p = Math.floor(pos), run = T > (this.T || 0);
      this.T = T;
      for (let q = Math.max(this.p + 1, p - this.H + 2); q <= p; q++) this.paint(q);
      this.p = Math.max(this.p, p);
      const v0 = Math.round(this.at / this.per - this.w / 2);
      for (let y = 0; y < this.H; y++) if (this.till[y] > this.from[y] && (v0 + this.w > this.from[y] + this.W || v0 < this.till[y] - this.W)) { this.lev.fill(0, y * this.W, (y + 1) * this.W); this.from[y] = this.till[y] = 0; this.put(y); }   // tuned so far that the ring would come round
      this.copy(v0, this.still ? 1 : pos - p);
      const g = this.g; g.setTransform(this.d, 0, 0, this.d, 0, 0);
      if (this.pass && this.o.tint) this.passband(g, this.h / this.d, 0.5);
      if (this.o.marks) this.o.marks(g, this, 'falls');
      g.setTransform(1, 0, 0, 1, 0, 0);
      const lively = this.o.trace ? this.trace(gone, v0) : false;
      this.cost += (this.now() - t0 - this.cost) * 0.05;
      if (this.o.drawn) this.o.drawn(this);
      if (run || move || lively || now - this.clock.last < 0.5) this.wake();
    }
    pace(gone) {   // a screen that can't keep up gets one pixel for each of its own, once
      if (this.slow || this.o.dpr) return;
      this.gap = (this.gap || 1 / 60) * 0.985 + gone * 0.015; this.count = (this.count || 0) + 1;
      if (this.count > 240 && this.gap > 0.034 && (root.devicePixelRatio || 1) > 1) { this.slow = 1; this.resize = true; }
    }
    copy(v0, frac) {
      const { g, ring, w, h, W, H } = this, x0 = mod(v0, W), y0 = mod(-this.p, H), dy = frac - 1, n = Math.min(w, W - x0), top = H - y0;
      g.imageSmoothingEnabled = true;
      for (const [sx, dx, cw] of n < w ? [[x0, 0, n], [0, n, w - n]] : [[x0, 0, w]]) {
        if (top < h + 1) g.drawImage(ring, sx, 0, cw, h + 1 - top, dx, dy + top, cw, h + 1 - top);
        g.drawImage(ring, sx, y0, cw, Math.min(top + 1, h + 2), dx, dy, cw, Math.min(top + 1, h + 2));
      }
    }
    passband(g, h, much) {
      const a = this.pass, w = this.w / this.d, k = w / this.span, x = w / 2 + a.lo * k, x1 = w / 2 + a.hi * k, day = lab(this.c.ground)[0] > 0.5;
      g.fillStyle = alpha(this.c.pass, (day ? 0.13 : 0.17) * much); g.fillRect(x, 0, Math.max(1, x1 - x), h);
      g.fillStyle = alpha(this.c.pass, 0.55 * much); g.fillRect(x, 0, 1, h); g.fillRect(x1 - 1, 0, 1, h);
      if (a.tune !== undefined) { g.fillStyle = alpha(this.c.tune, much < 1 ? 0.75 : 1); g.fillRect(w / 2 + a.tune * k - 0.75, 0, 1.5, h); }
    }

    // --- the trace: rises quickly to a signal, slowly in the noise, and falls gently; a thin line keeps the peaks
    trace(gone, v0) {
      const cv = this.o.trace, d = this.d, w = this.w, h = Math.round(cv.clientHeight * d), { W, cur, top, tgt, held, c } = this;
      if (h < 8) return false;
      if (cv.width !== w || cv.height !== h) { cv.width = w; cv.height = h; this.fade = null; }
      const g = cv.getContext('2d'), r = this.fresh; let lively = false;
      if (r) {
        this.fresh = null; const px = this.columns(r), old = this.range || [0, 0];
        for (let i = 0, k = mod(r.a, W); i < px.length; i++) { const col = r.a + i; if (col < old[0] || col >= old[1]) { cur[k] = r.floor - LIFT; top[k] = GONE; } tgt[k] = px[i]; if (++k === W) k = 0; }
        this.range = [r.a, r.b];
      }
      if (!this.range || this.level.floor === null) return false;
      const lo = this.level.floor - LIFT, hi = this.level.top + 5, H = h - 1, y = v => H - (v - lo) / (hi - lo) * (H - 10 * d);
      const up = 1 - Math.exp(-gone / 0.035), calm = 1 - Math.exp(-gone / 0.2), down = 1 - Math.exp(-gone / 0.3), fall = 9 * gone;
      const [a, b] = this.range, from = Math.max(a, v0), till = Math.min(b, v0 + w);
      for (let col = from, k = mod(from, W); col < till; col++) {
        const e = tgt[k] - cur[k]; cur[k] += e * (e < 0 ? down : e > 9 ? up : calm + (up - calm) * e / 9);
        if (cur[k] >= top[k]) { top[k] = cur[k]; held[k] = 1.2; } else if ((held[k] -= gone) < 0) { top[k] -= fall; if (top[k] < cur[k]) top[k] = cur[k]; else lively = true; } else lively = true;
        if (++k === W) k = 0;
      }
      g.setTransform(1, 0, 0, 1, 0, 0); g.fillStyle = c.ground; g.fillRect(0, 0, w, h);
      const cw = w / d, ch = h / d;
      g.setTransform(d, 0, 0, d, 0, 0);
      if (this.o.scale) {   // a line every 10 dB, its words at the left
        g.font = '500 12px ' + (this.o.font || 'ui-monospace, monospace'); g.textBaseline = 'alphabetic';
        for (let v = Math.ceil(lo / 10) * 10; v < hi; v += 10) { const yy = Math.round(y(v) / d) + 0.5; if (yy < 16 || yy > ch - 3) continue; g.fillStyle = alpha(c.grid, 1); g.fillRect(0, yy - 0.5, cw, 1); g.fillStyle = c.words; g.fillText(this.o.scale(v), 5, yy - 4); }
      }
      if (this.pass) this.passband(g, ch, 1);
      if (this.o.marks) this.o.marks(g, this, 'under');
      const st = Math.max(1, Math.round(d * (cw > 900 ? 1.5 : 1))), line = arr => {
        let yy = 0; for (let x = 0, k = mod(v0, W), begun = false; x < w; x += st, k = (k + st) % W) {
          const col = v0 + x, v = col < a || col >= b ? lo : st > 1 ? Math.max(arr[k], arr[(k + 1) % W]) : arr[k]; yy = Math.max(1, y(v < lo ? lo : v)) / d;
          if (begun) g.lineTo((x + st / 2) / d, yy); else { g.moveTo(-1, yy); g.lineTo((x + st / 2) / d, yy); begun = true; }
        }
        g.lineTo(cw + 1, yy);
      };
      if (!this.fade) { this.fade = g.createLinearGradient(0, 0, 0, ch); this.fade.addColorStop(0, alpha(c.under, 0.5)); this.fade.addColorStop(1, alpha(c.under, 0.1)); }
      g.lineJoin = 'round'; g.lineWidth = 1; g.strokeStyle = alpha(c.peak, 0.75); g.beginPath(); line(top); g.stroke();
      g.beginPath(); line(cur); g.lineWidth = 1.5; g.strokeStyle = c.trace; g.stroke();
      g.lineTo(cw + 1, ch + 1); g.lineTo(-1, ch + 1); g.closePath(); g.fillStyle = this.fade; g.fill();
      if (this.o.marks) this.o.marks(g, this, 'trace');
      return lively;
    }
  }
  const LIFT = 4;   // the picture starts this many dB under the noise, so the noise itself has some depth

  // --- the receive audio as rows: 12 kHz samples in (AUDIO format 2), a power spectrum from 0 to 3000 Hz out -----------
  class Ear {
    /* size: samples in a look, a power of two (2048 is 171 ms and 5.9 Hz a bin); hop: samples between looks */
    constructor(o, row) {
      this.o = Object.assign({ rate: 12000, size: 2048, hop: 480, to: 3000 }, o); this.row = row;
      const n = this.o.size; this.buf = new Float32Array(n); this.fill = 0; this.due = n; this.re = new Float32Array(n); this.im = new Float32Array(n);
      this.win = Float32Array.from({ length: n }, (_, i) => 0.5 - 0.5 * Math.cos(2 * Math.PI * (i + 0.5) / n));
      this.cos = Float32Array.from({ length: n / 2 }, (_, i) => Math.cos(2 * Math.PI * i / n)); this.sin = Float32Array.from({ length: n / 2 }, (_, i) => -Math.sin(2 * Math.PI * i / n));
      const bits = Math.log2(n); this.rev = Uint16Array.from({ length: n }, (_, i) => { let r = 0; for (let b = 0; b < bits; b++) r |= (i >> b & 1) << (bits - 1 - b); return r; });
    }
    push(pcm) {   // -1 to 1. True when there was sound in it: a muted radio sends zeros
      const n = this.o.size; let any = false;
      for (let i = 0; i < pcm.length; i++) {
        if (pcm[i]) any = true;
        this.buf[this.fill] = pcm[i]; this.fill = (this.fill + 1) & (n - 1);
        if (--this.due <= 0) { this.due = this.o.hop; this.look(); }
      }
      return any;
    }
    look() {
      const { re, im, rev, win, buf, cos, sin } = this, n = this.o.size, bins = Math.round(n * this.o.to / this.o.rate), out = new Float32Array(bins);
      let sum = 0; for (let i = 0; i < n; i++) { const v = buf[(this.fill + i) & (n - 1)] * win[i]; re[rev[i]] = v; sum += v * v; } im.fill(0);
      if (!sum) return;
      for (let len = 2; len <= n; len <<= 1) for (let i = 0, half = len >> 1, st = n / len; i < n; i += len) for (let j = 0, k = 0; j < half; j++, k += st) {
        const a = i + j, b = a + half, x = re[b] * cos[k] - im[b] * sin[k], y = re[b] * sin[k] + im[b] * cos[k];
        re[b] = re[a] - x; im[b] = im[a] - y; re[a] += x; im[a] += y;
      }
      for (let i = 0; i < bins; i++) out[i] = 10 * Math.log10((re[i] * re[i] + im[i] * im[i]) / n + 1e-9);
      this.row(out);
    }
  }

  // --- 0 to 3000 Hz of audio, for the FT8, JS8, CW, pictures and text pages ----------------------------------------------
  /* From the receive audio (stream 5) while the radio sends it: 5.9 Hz a bin, so an FT8 signal shows its tones. Else cut from
   * the radio's spectrum around the dial, 94 Hz a bin at 48 kHz wide. The page asks for the audio while its waterfall is on
   * the screen and lets it go after, unless Play has it (rxaudio-ui.js: pmrHear). A link that can't carry it says rate 0. */
  const share = { s: null };   // one link, one stream 5: what was asked, for all the pages
  class AudioFall {
    constructor(id, o) {
      this.id = id; this.o = o || {}; this.from = ''; this.heard = -1e9; this.looked = -1e9; this.colours = '';
      this.fall = new Fall(Object.assign({ falls: page().getElementById(id), span: 3000, speed: 5, rate: 20, band: [-1250, 1250], look: this.look(), level: { at: 0.3, least: 30, most: 44, up: 6, down: 9 } }, this.o));
      this.fall.o.falls.fall = this.fall;   // to look at from a test or the console
      this.ear = new Ear({ size: this.o.size || 2048 }, db => this.row('audio', { centre: this.dial + 1500, span: 3000, db }));
    }
    look() {   // the page's own colours: paper, through the trace's, to the ink
      const css = typeof getComputedStyle === 'function' ? getComputedStyle(page().documentElement) : null, v = n => (css && css.getPropertyValue(n).trim()) || '#000000', p = v('--paper'), t = v('--trace'), i = v('--ink');
      this.colours = p + t; return { ground: p, ramp: [[0, p], [0.7, t], [1, i]], trace: t, under: t, peak: t, pass: t, tune: t, grid: t, words: i };
    }
    connected(s, state) {
      this.s = s; this.state = state; if (share.s !== s) Object.assign(share, { s, came: -1e9, asked: -1e9, seen: -1e9, mine: false, no: false });
      s.on('spectrum', f => { if (this.s === s) this.spectrum(f); }).on('audio', f => { if (this.s === s) this.audio(f); });
    }
    closed() { this.s = null; if (share.s && !share.s.connected) share.s = null; }
    tuned() {   // the dial on the audio's axis: with the lower sideband the audio runs the other way
      const st = (this.state && this.state()) || this.s.state; if (!st) return false;
      const flip = st.mode === 0 || st.mode === 6; this.dial = flip ? -st.rx_hz : st.rx_hz;
      if (flip !== this.flip) { this.flip = flip; this.fall.clear(); this.fall.to = null; }
      this.fall.view(this.dial + 1500, 3000); return true;
    }
    row(from, r) { if (from !== this.from) { this.from = from; this.fall.other(); } this.fall.push(r); }
    spectrum(f) {
      const now = this.fall.now() / 1000, cv = this.fall.o.falls, there = !!(cv.clientWidth && cv.clientHeight);
      this.hear(now, there);
      if (!there || !f.points || !f.points.length || now - this.heard < 1.2 || !this.tuned()) return;
      if (now - this.looked > 1) { this.looked = now; const was = this.colours, l = this.look(); if (was !== this.colours) this.fall.look(l); }
      this.row('spectrum', { centre: this.flip ? -f.centre_hz : f.centre_hz, span: f.span_hz, points: this.flip ? Uint8Array.from(f.points).reverse() : f.points, floor: f.floor_dbm_x10 / 10, step: f.step_x10 / 10 || 1 });
    }
    audio(f) {
      const now = this.fall.now() / 1000, cv = this.fall.o.falls; share.came = now;
      if (f.format !== 2 || !cv.clientWidth || !this.tuned()) return;
      const b = f.samples, n = b.length >> 1, pcm = new Float32Array(n);
      for (let i = 0; i < n; i++) pcm[i] = ((b[2 * i] | b[2 * i + 1] << 8) << 16 >> 16) / 32768;
      if (this.ear.push(pcm)) this.heard = now;   // a muted speaker sends zeros: then the spectrum has to do
    }
    hear(now, there) {
      const O = root.Oproto, s = this.s, q = share; if (!O || !s.has || !s.has(O.Cap.AUDIO)) return;
      if (there) q.seen = now;
      if (q.mine && now - q.seen > 2) { q.mine = false; if (!(root.pmrHear && root.pmrHear.playing())) s.subscribe(O.Stream.AUDIO, 0, 0).catch(() => {}); }
      if (!there || q.no || now - q.came < 1.5 || now - q.asked < 10 || (s.ptt && s.ptt.on)) return;
      q.asked = now; q.mine = true; s.subscribe(O.Stream.AUDIO, 1, 0).then(r => { if (r && !r.rate) q.no = true; }, () => {});   // refused while a backup runs: asked again in 10 s
    }
  }
  const audio = (id, o) => new AudioFall(id, o);

  const api = { Fall, AudioFall, audio, Level, Clock, Ear, ramp, lab, unlab, alpha, LIFT };
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  else root.PmrFall = api;
})(typeof window !== 'undefined' ? window : globalThis);
