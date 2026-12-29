//! The radio's sound over the line (docs/reports/remote-sound.md): from home to a paired device, never the other way.
//! At home each device that listens has a `Talker` in its own connection's thread (remote.rs): Opus, 20 ms a frame. The
//! device has a `Buffer`, which evens out what the line does to the time, and a thread that hands the hub there the
//! radio's own AUDIO frames again (stream 5, format 2), so that whoever plays them can't tell the line from the cable.
//!
//! A message is not a frame of the link's protocol (it starts with `MARK`, not SYNC0), so an app that doesn't know it
//! skips it, and the home end closes the line of a device that sends one. After the mark: the first frame's counter
//! (u16), when the radio's frame reached the app at home (u32, ms, that computer's own clock), then 1 to `PACK`
//! frames in a row, each a length (u8) and its Opus bytes.
use crate::hub::{frame, t, Hub};
use opus::{Application, Bitrate, Channels, Decoder, Encoder};
use std::collections::VecDeque;
use std::sync::{Arc, Condvar, Mutex, MutexGuard};
use std::time::{Duration, Instant};

pub const MARK: u8 = b'S';
pub const RATE: u32 = 12_000;
/// Samples a frame, 20 ms, and an AUDIO payload's length and format: the radio's receive audio (docs/protocol.md).
pub const SAMPLES: usize = 240;
pub const PAYLOAD: usize = 3 + 2 * SAMPLES;
pub const FORMAT: u8 = 2;
/// In SUBSCRIBE's points, which the sound has no use for: a device asks for better sound. The radio takes no notice of it.
pub const BETTER: u8 = 1;
const STEP: f64 = 20.0;
const HEAD: usize = 7;
/// Frames a message. One a message would cost three times what the sound itself does in the line's own wrapping (33 MB
/// an hour for 11, measured); three wait 40 ms for each other.
pub const PACK: usize = 3;
/// A frame's Opus bytes at the most: its length is one byte. Opus keeps to it.
const OPUS_MAX: usize = 255;

/// Bits a second: for a device that asks for better sound, for all others, and the steps down on a line that doesn't keep up.
pub const STEPS: [i32; 4] = [48_000, 24_000, 16_000, 12_000];
/// The echo of a mark in the line comes back this much later than the quickest did: what waits in the line is late, and
/// nothing more is put behind it.
const HOLD: Duration = Duration::from_millis(400);
/// Behind for this long, the line carries less than the sound is; a packet lost on the way is made good sooner.
const SLOWER: Duration = Duration::from_millis(1000);
/// Or it carries nearly enough: each echo is this much late, one after the other. On a line that only loses packets the
/// next one is quick again. So many more late ones than quick ones, and less sound is sent, before the far end's buffer is full.
const LATE: Duration = Duration::from_millis(200);
const LATE_MOST: u32 = 5;
/// More sound than before is a trial: fewer late ones end it.
const TRIAL: u32 = LATE_MOST - 2;
/// The quickest trip there and back is that of the last minute, as a road may get longer for good; but never this much over
/// the quickest of all, so that a line too slow for any sound is not taken for a long one.
const HALF: Duration = Duration::from_secs(30);
const LONGER: Duration = Duration::from_millis(1000);
/// More than any trip.
const NEVER: Duration = Duration::from_secs(3600);
/// How often the line is asked, the least time between two steps down, and the calm time before a step up.
const ECHO_EVERY: Duration = Duration::from_millis(500);
const DOWN_EVERY: Duration = Duration::from_secs(3);
const UP_AFTER: Duration = Duration::from_secs(30);
/// A step up that did not last makes the next one wait twice as long, up to this.
const UP_MOST: Duration = Duration::from_secs(480);

fn lock<T>(m: &Mutex<T>) -> MutexGuard<'_, T> { m.lock().unwrap_or_else(|e| e.into_inner()) }

pub fn encoder(app: Application, bits: i32) -> Result<Encoder, opus::Error> {
    let mut e = Encoder::new(RATE, Channels::Mono, app)?;
    e.set_bitrate(Bitrate::Bits(bits))?;
    e.set_vbr(true)?;
    Ok(e)
}
/// Opus's voice kind. It also keeps the most of FT8 at each of these rates (connector/tests/ears.py measured them all); at
/// the highest its low-delay kind does.
pub const KIND: Application = Application::Voip;
const KIND_BETTER: Application = Application::LowDelay;

/// A frame of the radio's sound as it waits at home: when it came, its counter, its samples as bytes.
pub struct Heard {
    pub at: Instant,
    pub counter: u16,
    pub pcm: Vec<u8>,
}

/// The home end's side for one device: its encoder, and what the line can take.
pub struct Talker {
    enc: Option<Encoder>,
    step: usize,
    /// The step this device's sound begins at and goes back up to: 0 for better sound, else 1.
    top: usize,
    since: Instant,
    /// The echo that is out: its number and when it left.
    out: Option<(u32, Instant)>,
    no: u32,
    asked: Option<Instant>,
    best: Option<Duration>,
    /// The quickest trip of this half minute, of the one before, and of all; and when this half minute began.
    trips: [Duration; 3],
    turned: Instant,
    stepped: Option<Instant>,
    behind: Option<Instant>,
    late: u32,
    calm: Instant,
    /// How long it has to be calm before a step up, and when the last one was.
    patience: Duration,
    up: Option<Instant>,
}

impl Talker {
    pub fn new(now: Instant) -> Talker {
        Talker { enc: None, step: 1, top: 1, since: now, out: None, no: 0, asked: None, best: None, trips: [NEVER; 3], turned: now, stepped: None, behind: None, late: 0, calm: now, patience: UP_AFTER, up: None }
    }
    /// The line is behind: what is still at home waits there, where the oldest of it can be dropped.
    pub fn held(&mut self, now: Instant) -> bool {
        let held = match (self.out, self.best) {
            (Some((_, at)), best) => now.saturating_duration_since(at) > best.unwrap_or(HOLD) + HOLD,
            _ => false,
        };
        if !held {
            self.behind = None;
        } else if now.saturating_duration_since(*self.behind.get_or_insert(now)) >= SLOWER {
            self.slower(now);
        }
        held
    }
    fn slower(&mut self, now: Instant) {
        self.calm = now;
        if self.up.take().map_or(false, |u| now.saturating_duration_since(u) < UP_AFTER) {
            self.patience = (self.patience * 2).min(UP_MOST);
        }
        if self.step + 1 < STEPS.len() && self.stepped.map_or(true, |s| now.saturating_duration_since(s) >= DOWN_EVERY) {
            self.step += 1;
            self.stepped = Some(now);
            self.rate();
        }
    }
    fn rate(&mut self) {
        if self.step <= 1 {
            self.enc = None; // the other kind
        } else if let Some(e) = &mut self.enc {
            let _ = e.set_bitrate(Bitrate::Bits(STEPS[self.step]));
        }
    }
    /// The number to send through the line and back, when it is time to ask.
    pub fn echo(&mut self, now: Instant) -> Option<Vec<u8>> {
        if self.out.is_some() || self.asked.map_or(false, |a| now.saturating_duration_since(a) < ECHO_EVERY) {
            return None;
        }
        self.no = self.no.wrapping_add(1);
        self.out = Some((self.no, now));
        self.asked = Some(now);
        Some(self.no.to_le_bytes().to_vec())
    }
    pub fn echoed(&mut self, b: &[u8], now: Instant) {
        let Some((_, at)) = self.out.filter(|o| o.0.to_le_bytes() == b) else { return };
        self.out = None;
        let took = now.saturating_duration_since(at);
        let [new, old, least] = &mut self.trips;
        if now.saturating_duration_since(self.turned) >= HALF {
            self.turned = now;
            *old = std::mem::replace(new, NEVER);
        }
        *new = took.min(*new);
        *least = took.min(*least);
        let best = (*new).min(*old).min(*least + LONGER);
        self.best = Some(best);
        self.late = if took > best + LATE { self.late + 1 } else { self.late.saturating_sub(1) };
        if self.late >= LATE_MOST {
            self.late = 0;
            self.slower(now);
        }
        if self.step > self.top && now.saturating_duration_since(self.calm) >= self.patience {
            self.step -= 1;
            self.up = Some(now);
            self.late = TRIAL;
            self.calm = now;
            self.rate();
        }
    }
    /// Frames in a row as one message. None: Opus refused them, which it has no reason to.
    pub fn pack(&mut self, l: &[Heard]) -> Option<Vec<u8>> {
        let first = l.first()?;
        if self.enc.is_none() {
            self.enc = Some(encoder(if self.step == 0 { KIND_BETTER } else { KIND }, STEPS[self.step]).ok()?);
        }
        let e = self.enc.as_mut()?;
        let ms = first.at.saturating_duration_since(self.since).as_millis() as u32;
        let mut m = vec![MARK];
        m.extend_from_slice(&first.counter.to_le_bytes());
        m.extend_from_slice(&ms.to_le_bytes());
        for h in l {
            let pcm: Vec<i16> = h.pcm.chunks_exact(2).map(|b| i16::from_le_bytes([b[0], b[1]])).collect();
            let mut b = [0u8; OPUS_MAX];
            let n = e.encode(&pcm, &mut b).ok()?;
            m.push(n as u8);
            m.extend_from_slice(&b[..n]);
        }
        Some(m)
    }
    /// The device starts or stops listening: a new sound, no better than the line was seen to carry.
    pub fn rest(&mut self, better: bool) {
        self.enc = None;
        self.top = usize::from(!better);
        self.step = if self.step <= 1 { self.top } else { self.step };
        self.late = TRIAL;
    }
}

/// A message's counter, time and frames. None: it isn't one, or is damaged.
pub fn unpack(m: &[u8]) -> Option<(u16, u32, Vec<&[u8]>)> {
    if m.len() < HEAD + 2 || m[0] != MARK {
        return None;
    }
    let (mut l, mut rest) = (Vec::new(), &m[HEAD..]);
    while let Some((&n, r)) = rest.split_first() {
        if n == 0 || r.len() < n as usize || l.len() == PACK {
            return None;
        }
        let (a, b) = r.split_at(n as usize);
        l.push(a);
        rest = b;
    }
    Some((u16::from_le_bytes([m[1], m[2]]), u32::from_le_bytes([m[3], m[4], m[5], m[6]]), l))
}

/// The buffer at the start, at its least, and at its most, in ms behind the quickest frame.
const START: f64 = 100.0;
const LEAST: f64 = 60.0;
pub const MOST: f64 = 800.0;
/// Kept over the slowest frame of the last minute; and this much more is too much, and is taken out.
const MARGIN: f64 = 20.0;
const TOO_MUCH: f64 = 40.0;
/// A missing frame is waited for this long past its time.
const GRACE: f64 = 10.0;
/// So many missing frames are made up, the later ones fading out: after them it is silent.
const MADE: u32 = 5;
const MADE_LOUD: u32 = 2;
/// A frame taken out every so often at most, at once where it isn't heard, after this long anywhere.
const TRIM_EVERY: f64 = 400.0;
const TRIM_ANYWAY: f64 = 3000.0;
/// The line's times are kept in bins: 12 of 5 s.
const BIN: f64 = 5000.0;
const BINS: usize = 12;
/// The quickest frame's lateness is the base. It rises no faster than two computers' clocks may part (ms a ms), so that a
/// line that is always behind stays known as that; the playing follows its small moves.
const PART: f64 = 0.000_25;
const DRIFT: f64 = 10.0;
/// Frames come, and all of them are too late for this long: the road itself got longer, and the sound starts anew.
const LOST: f64 = 5000.0;
/// Frames that may wait: more than `MOST` ever needs.
const WAIT_MAX: usize = 150;
const FADE: usize = 48;

type Pcm = [f32; SAMPLES];
enum What {
    Opus(Vec<u8>),
    Ready(Box<Pcm>),
}
struct Item {
    /// The radio's own time of it, in home's ms, evened out.
    at: f64,
    what: What,
}
struct Bin {
    from: f64,
    most: f64,
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Counts {
    pub played: u64,
    pub made: u64,
    pub skipped: u64,
    pub trimmed: u64,
}

/// The device's side. Times are in ms on this computer's clock, given in, so that the tests need no waiting.
pub struct Buffer {
    dec: Decoder,
    q: VecDeque<Item>,
    /// The last frame that came: its counter, home's time as sent, the same unwrapped, and evened out.
    last: Option<(u16, u32, f64, f64)>,
    bins: VecDeque<Bin>,
    base: f64,
    /// When the last frame came, and the last one that was not too late.
    came: f64,
    good: f64,
    /// A frame plays at its `at` plus this.
    line: f64,
    started: bool,
    /// When the frame after the last one played should follow; the made-up ones since a true one.
    expect: f64,
    made: u32,
    quiet: bool,
    trimmed: f64,
    trim_from: Option<f64>,
    pub counts: Counts,
}

impl Buffer {
    pub fn new() -> Result<Buffer, opus::Error> {
        Ok(Buffer {
            dec: Decoder::new(RATE, Channels::Mono)?, q: VecDeque::new(), last: None, bins: VecDeque::new(), base: 0.0, came: 0.0, good: 0.0, line: 0.0, started: false,
            expect: 0.0, made: MADE, quiet: true, trimmed: f64::MIN, trim_from: None, counts: Counts::default(),
        })
    }
    /// The sound stops here, and what comes next is a new one.
    pub fn stop(&mut self) {
        self.q.clear();
        self.bins.clear();
        self.last = None;
        self.started = false;
        self.made = MADE;
        self.quiet = true;
        self.trim_from = None;
        let _ = self.dec.reset_state();
    }
    /// How far behind the quickest frame the sound is, in ms.
    pub fn behind(&self) -> f64 { if self.started { self.line - self.base } else { 0.0 } }

    /// A message came at `now`.
    pub fn put(&mut self, now: f64, m: &[u8]) {
        let Some((counter, ms, l)) = unpack(m) else { return };
        if self.started && now - self.good > LOST && now - self.came < LOST {
            self.stop();
        }
        for (i, b) in l.iter().enumerate() {
            let (counter, ms) = (counter.wrapping_add(i as u16), ms.wrapping_add(i as u32 * STEP as u32));
            let (raw, at) = match self.last {
                None => (0.0, 0.0),
                Some((c, m0, raw0, at0)) => {
                    let raw = raw0 + f64::from(ms.wrapping_sub(m0) as i32);
                    let n = counter.wrapping_sub(c);
                    if n == 0 || n > 0x8000 {
                        if raw <= raw0 {
                            continue; // an old one again
                        }
                        self.stop(); // later, and yet a lower counter: the radio counts anew, so this is a new sound
                        (0.0, 0.0)
                    } else {
                        // the counter goes evenly; the time it reached the app at home does not
                        let even = at0 + f64::from(n) * STEP;
                        (raw, if (raw - even).abs() < 100.0 { even + 0.02 * (raw - even) } else { raw })
                    }
                }
            };
            self.last = Some((counter, ms, raw, at));
            self.late(now, now - at);
            if self.q.len() >= WAIT_MAX {
                self.q.pop_front();
                self.counts.skipped += 1;
            }
            self.q.push_back(Item { at, what: What::Opus(b.to_vec()) });
        }
        if !self.started && !self.q.is_empty() {
            self.started = true;
            self.line = self.base + START;
        }
    }
    fn late(&mut self, now: f64, late: f64) {
        let first = self.bins.is_empty();
        match self.bins.back_mut() {
            Some(b) if now < b.from + BIN => b.most = b.most.max(late),
            _ => self.bins.push_back(Bin { from: now, most: late }),
        }
        while self.bins.len() > BINS {
            self.bins.pop_front();
        }
        let base = if first { late } else { late.min(self.base + PART * (now - self.came)) };
        if self.started && (base - self.base).abs() < DRIFT {
            self.line += base - self.base;
        }
        self.base = base;
        self.line = self.line.min(base + MOST); // a frame quicker than all before it: what was kept may be too much now
        self.came = now;
        if late - base <= MOST || !self.started {
            self.good = now;
        }
    }
    /// The buffer this line needs, by its last minute.
    fn need(&self) -> f64 {
        let most = self.bins.iter().fold(f64::MIN, |m, b| m.max(b.most));
        (most - self.base + MARGIN).clamp(LEAST, MOST)
    }
    /// When to call `pull` next, if nothing comes before.
    pub fn next(&self) -> Option<f64> {
        let may = self.started && self.made < MADE;
        match self.q.front() {
            Some(i) if may => Some((i.at + self.line).min(self.expect + GRACE)),
            Some(i) => Some(i.at + self.line),
            None if may => Some(self.expect + GRACE),
            None => None,
        }
    }
    /// What plays at `now`: 20 ms of sound, or nothing yet.
    pub fn pull(&mut self, now: f64) -> Option<[i16; SAMPLES]> {
        // Too far behind even for the longest buffer: the oldest go unheard. In that buffer a frame's own time is at `MOST`,
        // and this thread wakes a little after it: such a frame is not late.
        while self.q.front().map_or(false, |i| now - i.at - self.base > MOST + STEP) {
            self.q.pop_front();
            self.counts.skipped += 1;
        }
        let Some(i) = self.q.front() else { return self.make(now) };
        let (at, mut due) = (i.at, i.at + self.line);
        if due > now {
            return self.make(now); // a hole before it, or not its time yet
        }
        // It came later than the buffer is long: the buffer grows by that. A few ms are the timer's.
        if now - due > STEP {
            due = now;
            self.line = now - at;
        }
        let mut s = self.take()?;
        self.trim(now, at, &mut s);
        if self.quiet {
            s.iter_mut().take(FADE).enumerate().for_each(|(k, v)| *v *= k as f32 / FADE as f32);
        }
        self.quiet = false;
        self.made = 0;
        self.expect = due + STEP;
        self.counts.played += 1;
        Some(whole(&s))
    }
    /// The next frame's samples. One Opus can't read is made up, as a lost one is.
    fn take(&mut self) -> Option<Pcm> {
        let i = self.q.pop_front()?;
        Some(match i.what {
            What::Ready(s) => *s,
            What::Opus(b) => self.decode(&b),
        })
    }
    fn decode(&mut self, b: &[u8]) -> Pcm {
        let mut s = [0f32; SAMPLES];
        if !matches!(self.dec.decode_float(b, &mut s, false), Ok(SAMPLES)) {
            s = [0f32; SAMPLES];
        }
        s
    }
    /// A frame that isn't there: Opus goes on from the last ones, fading, and then nothing.
    fn make(&mut self, now: f64) -> Option<[i16; SAMPLES]> {
        if !self.started || self.made >= MADE || now < self.expect + GRACE {
            return None;
        }
        let mut s = self.decode(&[]);
        let loud = |n: u32| (1.0 - n.saturating_sub(MADE_LOUD) as f32 / (MADE - MADE_LOUD) as f32).clamp(0.0, 1.0);
        let (a, b) = (loud(self.made), loud(self.made + 1));
        s.iter_mut().enumerate().for_each(|(k, v)| *v *= a + (b - a) * k as f32 / SAMPLES as f32);
        self.made += 1;
        self.quiet = self.made >= MADE;
        self.expect += STEP;
        self.counts.made += 1;
        Some(whole(&s))
    }
    /// The line got better: two frames become one, where they are alike or quiet if that comes soon.
    fn trim(&mut self, now: f64, at: f64, s: &mut Pcm) {
        if self.behind() <= self.need() + TOO_MUCH {
            self.trim_from = None;
            return;
        }
        let from = *self.trim_from.get_or_insert(now);
        if now - self.trimmed < TRIM_EVERY || !self.q.front().map_or(false, |i| i.at - at < 1.5 * STEP) {
            return;
        }
        let Some(next) = self.q.pop_front() else { return };
        let b = match next.what {
            What::Ready(b) => b,
            What::Opus(o) => Box::new(self.decode(&o)),
        };
        let (mut ab, mut aa, mut bb) = (0f32, 1e-9f32, 1e-9f32);
        s.iter().zip(b.iter()).for_each(|(x, y)| {
            ab += x * y;
            aa += x * x;
            bb += y * y;
        });
        let alike = ab / (aa * bb).sqrt();
        let quiet = (aa + bb) / (2 * SAMPLES) as f32 <= 1e-5; // -50 dB of full scale
        if alike < 0.6 && !quiet && now - from < TRIM_ANYWAY {
            self.q.push_front(Item { at: next.at, what: What::Ready(b) });
            return;
        }
        for (k, (x, y)) in s.iter_mut().zip(b.iter()).enumerate() {
            let w = k as f32 / SAMPLES as f32;
            let (p, q) = if alike > 0.3 { (1.0 - w, w) } else { ((1.0 - w).sqrt(), w.sqrt()) };
            *x = *x * p + y * q;
        }
        self.line -= STEP;
        self.trimmed = now;
        self.counts.trimmed += 1;
    }
}

fn whole(s: &Pcm) -> [i16; SAMPLES] {
    let mut o = [0i16; SAMPLES];
    o.iter_mut().zip(s).for_each(|(o, v)| *o = (v * 32768.0).round().clamp(-32768.0, 32767.0) as i16);
    o
}

struct Ear {
    b: Buffer,
    over: bool,
}
/// The device's playing: a buffer, and a thread of its own that gives the hub a frame when its time has come. The thread
/// sleeps while there is no sound.
pub struct Player {
    ear: Mutex<Ear>,
    more: Condvar,
    from: Instant,
}

impl Player {
    pub fn start(hub: &Arc<Hub>) -> Result<Arc<Player>, String> {
        let b = Buffer::new().map_err(|e| e.to_string())?;
        let p = Arc::new(Player { ear: Mutex::new(Ear { b, over: false }), more: Condvar::new(), from: Instant::now() });
        let (me, hub) = (p.clone(), Arc::downgrade(hub));
        std::thread::Builder::new()
            .name("line-sound".into())
            .spawn(move || me.run(|b| hub.upgrade().map(|h| h.from_radio(b)).is_some()))
            .map_err(|e| e.to_string())?;
        Ok(p)
    }
    fn now(&self) -> f64 { self.from.elapsed().as_secs_f64() * 1000.0 }
    fn run(&self, out: impl Fn(&[u8]) -> bool) {
        let mut counter = 0u16;
        let mut g = lock(&self.ear);
        while !g.over {
            let now = self.now();
            if let Some(s) = g.b.pull(now) {
                let mut p = Vec::with_capacity(PAYLOAD);
                p.extend_from_slice(&counter.to_le_bytes());
                p.push(FORMAT);
                s.iter().for_each(|v| p.extend_from_slice(&v.to_le_bytes()));
                counter = counter.wrapping_add(1);
                // Under the lock, so that after `stop` returns not one more frame reaches the hub. The hub never calls
                // back here (its sinks only queue).
                if !out(&frame(t::AUDIO, counter as u8, &p)) {
                    return;
                }
                continue;
            }
            g = match g.b.next() {
                None => self.more.wait(g).unwrap_or_else(|e| e.into_inner()),
                Some(at) => {
                    let ms = (at - now).clamp(0.5, 1000.0);
                    self.more.wait_timeout(g, Duration::from_secs_f64(ms / 1000.0)).unwrap_or_else(|e| e.into_inner()).0
                }
            };
        }
    }
    pub fn put(&self, m: &[u8]) {
        let now = self.now();
        lock(&self.ear).b.put(now, m);
        self.more.notify_all();
    }
    pub fn stop(&self) { lock(&self.ear).b.stop() }
    pub fn close(&self) {
        let mut g = lock(&self.ear);
        g.b.stop();
        g.over = true;
        self.more.notify_all();
    }
    #[allow(dead_code)] // the connector's
    pub fn behind(&self) -> Duration { Duration::from_secs_f64(lock(&self.ear).b.behind().max(0.0) / 1000.0) }
}

#[cfg(test)]
#[path = "sound_tests.rs"]
mod tests;
