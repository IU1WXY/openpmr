// sound.rs without a line: the buffer on a pretended clock, the talker's steps, damaged messages. The whole road, with
// real lost packets, is app/connector/tests/run.py's.
use super::*;

fn tone(hz: f64, from: usize, n: usize) -> Vec<i16> {
    (from..from + n).map(|i| ((i as f64 * hz * std::f64::consts::TAU / f64::from(RATE)).sin() * 8000.0) as i16).collect()
}
fn loud(s: &[i16]) -> f64 { (s.iter().map(|v| f64::from(*v).powi(2)).sum::<f64>() / s.len().max(1) as f64).sqrt() }

/// Home's end: a frame every 20 ms, a 1 kHz tone.
struct Src {
    t: Talker,
    t0: Instant,
    no: u16,
}
impl Src {
    fn new(no: u16) -> Src {
        let t0 = Instant::now();
        Src { t: Talker::new(t0), t0, no }
    }
    /// The frame of time `ms`, as a message.
    fn at(&mut self, ms: f64) -> Vec<u8> {
        let pcm = tone(1000.0, (ms / STEP) as usize * SAMPLES, SAMPLES).iter().flat_map(|v| v.to_le_bytes()).collect();
        let h = Heard { at: self.t0 + Duration::from_secs_f64(ms / 1000.0), counter: self.no, pcm };
        self.no = self.no.wrapping_add(1);
        self.t.pack(&[h]).unwrap()
    }
}

/// What came out, and when.
type Played = Vec<(f64, [i16; SAMPLES])>;
/// Plays messages that arrive at their times, up to `end`, in steps of 1 ms.
fn play(b: &mut Buffer, mut line: Vec<(f64, Vec<u8>)>, from: f64, end: f64) -> Played {
    line.sort_by(|a, b| a.0.total_cmp(&b.0));
    let (mut line, mut out) = (line.into_iter().peekable(), Vec::new());
    let mut now = from;
    while now < end {
        while line.peek().map_or(false, |m| m.0 <= now) {
            b.put(now, &line.next().unwrap().1);
        }
        while let Some(s) = b.pull(now) {
            out.push((now, s));
        }
        now += 1.0;
    }
    out
}
fn widest(p: &Played) -> f64 { p.windows(2).map(|w| w[1].0 - w[0].0).fold(0.0, f64::max) }

#[test]
fn an_even_line_plays_every_frame_in_its_time() {
    let (mut s, mut b) = (Src::new(65_500), Buffer::new().unwrap());
    let line = (0..500).map(|i| i as f64 * STEP).map(|ms| (ms + 80.0, s.at(ms))).collect();
    let p = play(&mut b, line, 0.0, 9_990.0);
    assert_eq!((b.counts.made, b.counts.skipped, b.counts.trimmed), (0, 0, 0), "{:?}", b.counts);
    assert!((p[0].0 - 180.0).abs() < 2.0, "it starts 100 ms behind: {}", p[0].0);
    assert!(widest(&p) <= 22.0, "{}", widest(&p));
    let all: Vec<i16> = p.iter().skip(5).flat_map(|x| x.1).collect();
    assert!((loud(&all) - 5657.0).abs() < 300.0, "the tone's own level: {}", loud(&all));
}

#[test]
fn a_lost_frame_is_hidden_and_keeps_its_time() {
    let (mut s, mut b) = (Src::new(0), Buffer::new().unwrap());
    let line: Vec<_> = (0..200).map(|i| i as f64 * STEP).map(|ms| (ms + 50.0, s.at(ms))).enumerate().filter(|(i, _)| i % 40 != 30).map(|x| x.1).collect();
    let p = play(&mut b, line, 0.0, 4_400.0);
    assert_eq!((b.counts.played, b.counts.made - 5), (195, 5), "{:?}", b.counts); // 5 more made at the end
    assert!(widest(&p[..200].to_vec()) <= 31.0, "{}", widest(&p));
    assert!((b.behind() - START).abs() < 3.0, "a lost frame makes nothing later: {}", b.behind());
    let low: Vec<_> = p[2..199].iter().enumerate().map(|(i, x)| (i + 2, loud(&x.1) as i32)).filter(|x| x.1 < 5000).collect();
    // Opus's voice kind makes up a pure tone badly: it dips for three frames, but is never silent
    assert!(low.len() <= 15 && low.iter().all(|x| x.1 > 500), "{low:?}");
}

#[test]
fn the_buffer_grows_when_the_line_stalls_and_shrinks_when_it_is_calm() {
    let (mut s, mut b) = (Src::new(0), Buffer::new().unwrap());
    // 300 ms late from 2.0 s to 2.3 s, as when TCP sends a lost piece again; then a calm minute and a half
    let line: Vec<_> = (0..5000).map(|i| i as f64 * STEP).map(|ms| (if (2000.0..2300.0).contains(&ms) { 2350.0 } else { ms + 50.0 }, s.at(ms))).collect();
    let (now, later): (Vec<_>, Vec<_>) = line.into_iter().partition(|m| m.0 < 5000.0);
    play(&mut b, now, 0.0, 5000.0);
    assert!((250.0..330.0).contains(&b.behind()), "grown: {}", b.behind());
    assert!(b.counts.skipped == 0 && b.counts.made == MADE as u64, "{:?}", b.counts);
    let p = play(&mut b, later, 5000.0, 99_000.0);
    assert!((LEAST - 1.0..=LEAST + TOO_MUCH + 1.0).contains(&b.behind()), "shrunk: {}", b.behind());
    assert!(b.counts.trimmed >= 8 && b.counts.made == MADE as u64, "{:?}", b.counts);
    assert!(p.iter().all(|x| loud(&x.1) > 4000.0), "no hole where frames were joined");
}

#[test]
fn it_is_never_more_than_a_second_behind() {
    let (mut s, mut b) = (Src::new(0), Buffer::new().unwrap());
    // nothing for 4 s, then all of it at once
    let line = (0..600).map(|i| i as f64 * STEP).map(|ms| (if (2000.0..6000.0).contains(&ms) { 6050.0 } else { ms + 50.0 }, s.at(ms))).collect();
    let p = play(&mut b, line, 0.0, 12_000.0);
    assert!(b.counts.skipped > 100, "{:?}", b.counts);
    assert!(b.behind() <= MOST + 1.0, "{}", b.behind());
    let after = p.iter().filter(|x| x.0 >= 6050.0).count() as f64 * STEP;
    assert!(after <= 12_000.0 - 6050.0 + 2.0 * STEP, "played no faster than it goes by: {after} ms");
    assert!(p.iter().filter(|x| (2400.0..6050.0).contains(&x.0)).count() == 0, "silent while the line is");
}

#[test]
fn a_line_that_is_always_behind_is_not_taken_for_a_long_one_but_a_longer_one_is() {
    // 900 ms late from 3 s on, for good: too late, silent, and after 5 s it is how this road is
    let (mut s, mut b) = (Src::new(0), Buffer::new().unwrap());
    let line = (0..1000).map(|i| i as f64 * STEP).map(|ms| (ms + if ms < 3000.0 { 50.0 } else { 950.0 }, s.at(ms))).collect();
    let p = play(&mut b, line, 0.0, 19_000.0);
    let gone: Vec<_> = p.iter().filter(|x| (3400.0..8000.0).contains(&x.0)).collect();
    assert!(gone.is_empty(), "{} played", gone.len());
    assert!(p.iter().filter(|x| x.0 > 10_000.0).count() > 440, "{:?}", b.counts);
}

#[test]
fn a_line_that_ends_is_silent_soon_and_never_repeats() {
    let (mut s, mut b) = (Src::new(0), Buffer::new().unwrap());
    let line = (0..100).map(|i| i as f64 * STEP).map(|ms| (ms + 50.0, s.at(ms))).collect();
    let p = play(&mut b, line, 0.0, 20_000.0);
    let last = p.last().unwrap();
    assert!(last.0 < 1980.0 + 50.0 + START + 130.0, "{}", last.0);
    assert!(loud(&last.1) < loud(&p[50].1) / 4.0, "it fades: {}", loud(&last.1));
    let peak = |s: &[i16]| s.iter().map(|v| i32::from(*v).abs()).max().unwrap();
    assert!(peak(&last.1[230..]) * 10 < peak(&last.1), "to nothing: {} of {}", peak(&last.1[230..]), peak(&last.1));
    assert_eq!(b.next(), None, "and its thread sleeps");
}

#[test]
fn a_pause_of_the_radio_makes_nothing_later() {
    let (mut s, mut b) = (Src::new(0), Buffer::new().unwrap());
    // the radio sends for 30 s: no sound, and its counter doesn't move
    let line = (0..200).map(|i| i as f64 * STEP).map(|ms| if ms < 2000.0 { ms } else { ms + 30_000.0 }).map(|ms| (ms + 50.0, s.at(ms))).collect();
    let p = play(&mut b, line, 0.0, 34_400.0);
    assert!((b.behind() - START).abs() < 3.0, "{}", b.behind());
    // 5 made up after each end
    assert_eq!((b.counts.played, b.counts.skipped, b.counts.made), (200, 0, 10), "{} frames", p.len());
}

#[test]
fn two_clocks_that_differ_are_followed_without_a_cut() {
    for ppm in [-200.0, 200.0] {
        let (mut s, mut b) = (Src::new(0), Buffer::new().unwrap());
        let line = (0..15_000).map(|i| i as f64 * STEP).map(|ms| (ms * (1.0 + ppm / 1e6) + 50.0, s.at(ms))).collect();
        play(&mut b, line, 0.0, 299_000.0); // 5 minutes: 60 ms apart by then
        assert_eq!((b.counts.made, b.counts.trimmed, b.counts.skipped), (0, 0, 0), "{ppm} ppm");
        assert!((b.behind() - START).abs() < 15.0, "{ppm} ppm: {}", b.behind());
    }
}

#[test]
fn stop_ends_it_and_the_next_start_is_a_new_sound() {
    let (mut s, mut b) = (Src::new(0), Buffer::new().unwrap());
    let line = (0..50).map(|i| i as f64 * STEP).map(|ms| (ms + 50.0, s.at(ms))).collect();
    play(&mut b, line, 0.0, 1000.0);
    b.stop();
    assert!(b.pull(1010.0).is_none() && b.next().is_none());
    let mut s = Src::new(7);
    let line = (0..50).map(|i| i as f64 * STEP).map(|ms| (ms + 5000.0, s.at(ms))).collect();
    let p = play(&mut b, line, 1000.0, 5900.0);
    assert!((p[0].0 - 5100.0).abs() < 2.0, "{}", p[0].0);
}

#[test]
fn a_damaged_message_plays_nothing_and_breaks_nothing() {
    let (mut s, mut b) = (Src::new(0), Buffer::new().unwrap());
    let good = s.at(0.0);
    assert!(unpack(&good).is_some());
    for m in [&good[..0], &good[..5], &good[..HEAD], &good[..good.len() - 1], &[good.clone(), vec![9]].concat(), &[&good[..HEAD], &[0]].concat(), &[&good[..HEAD], &[1, 1, 1, 1, 1, 1, 1, 1]].concat()] {
        assert!(unpack(m).is_none(), "{} bytes", m.len());
        b.put(0.0, m);
    }
    assert!(!b.started);
    // whole, but not Opus: silence in its place
    let mut junk = good[..HEAD].to_vec();
    junk.extend([4, 0xFF, 0xFF, 0xFF, 0xFF]);
    b.put(0.0, &junk);
    assert!(b.pull(200.0).is_some());
    let mut x = 1u32;
    for i in 0..2000 {
        let l = (x >> 7) as usize % 60;
        let mut m = vec![MARK, i as u8, (i >> 8) as u8, 0, 0, 0, 0, l as u8];
        m.extend((0..l).map(|_| {
            x = x.wrapping_mul(1_664_525).wrapping_add(1_013_904_223);
            (x >> 24) as u8
        }));
        b.put(i as f64, &m);
        b.pull(i as f64);
    }
}

#[test]
fn a_late_line_gets_less_and_a_calm_one_more_again() {
    let t0 = Instant::now();
    let ms = |n: u64| t0 + Duration::from_millis(n);
    let mut t = Talker::new(t0);
    let no = t.echo(ms(0)).unwrap();
    assert!(t.echo(ms(5000)).is_none(), "one at a time");
    t.echoed(&[9; 4], ms(10));
    assert!(t.out.is_some(), "somebody else's number");
    t.echoed(&no, ms(100));
    assert!(t.echo(ms(300)).is_none() && !t.held(ms(3000)), "not before its time; and nothing out, nothing late");
    let no = t.echo(ms(1000)).unwrap();
    assert!(!t.held(ms(1490)) && t.step == 1);
    assert!(t.held(ms(1510)), "100 ms at best, and 400 more");
    assert!(t.held(ms(2500)) && t.step == 1, "a lost packet is made good by then");
    assert!(t.held(ms(2520)) && t.step == 2, "a second behind: less sound");
    assert!(t.held(ms(5500)) && t.step == 2, "a step at a time");
    assert!(t.held(ms(5530)) && t.step == 3 && t.held(ms(9000)) && t.step == 3);
    t.echoed(&no, ms(9100));
    assert!(!t.held(ms(9100)));
    for i in 0..90 {
        let at = 10_000 + i * 1000;
        let no = t.echo(ms(at)).unwrap();
        t.echoed(&no, ms(at + 120));
        assert_eq!(t.step, if at + 120 < 39_100 { 3 } else if at + 120 < 69_120 { 2 } else { 1 }, "at {at}");
    }
}

#[test]
fn the_steps_carry_what_they_say() {
    let n = PACK;
    for (step, bits) in STEPS.iter().enumerate() {
        let mut t = Talker::new(Instant::now());
        t.step = step;
        let mut bytes = 0;
        for i in 0..150usize {
            // a tone in noise, as a band sounds
            let mut x = i as u32 + 1;
            let l: Vec<Heard> = (0..n)
                .map(|k| {
                    let pcm = tone(1000.0, (i * n + k) * SAMPLES, SAMPLES).into_iter().flat_map(|v| {
                        x = x.wrapping_mul(1_664_525).wrapping_add(1_013_904_223);
                        (v / 4 + ((x >> 20) as i16 - 2048) / 2).to_le_bytes()
                    });
                    Heard { at: Instant::now(), counter: (i * n + k) as u16, pcm: pcm.collect() }
                })
                .collect();
            let m = t.pack(&l).unwrap();
            assert_eq!(unpack(&m).unwrap().2.len(), n);
            bytes += m.len() - HEAD - n;
        }
        let got = bytes as f64 * 8.0 / (150 * n) as f64 / 0.02;
        assert!((got / f64::from(*bits) - 1.0).abs() < 0.2, "{bits}: {got}");
    }
}

/// A line that can't take the next step up is asked less and less often.
#[test]
fn a_step_up_that_does_not_last_waits_longer_the_next_time() {
    let t0 = Instant::now();
    let mut t = Talker::new(t0);
    let (mut ups, mut now) = (Vec::new(), 0);
    t.slower(t0);
    while now < 1_600_000 {
        let was = t.step;
        let no = t.echo(t0 + Duration::from_millis(now)).unwrap();
        now += if was == 1 { 900 } else { 100 }; // each echo is late as soon as more is sent
        t.echoed(&no, t0 + Duration::from_millis(now));
        if t.step < was {
            ups.push(now / 1000);
        }
        now += 500;
    }
    let waits: Vec<u64> = ups.windows(2).map(|w| w[1] - w[0]).collect();
    assert!(ups[0] == 30 && waits.len() == 5 && waits.iter().zip([60, 120, 240, 480, 480]).all(|(w, a)| (a..a + 8).contains(w)), "{ups:?} {waits:?}");
}

/// A line too slow for any sound: its echoes are later and later, and the talker does not take that for a long road.
#[test]
fn a_line_too_slow_for_any_sound_stays_known_as_that() {
    let t0 = Instant::now();
    let mut t = Talker::new(t0);
    for i in 0..300u64 {
        let at = t0 + Duration::from_secs(i * 5);
        let no = t.echo(at).unwrap();
        t.echoed(&no, at + Duration::from_millis(100 + (i * 20).min(4000)));
    }
    assert_eq!((t.best, t.step), (Some(Duration::from_millis(1100)), STEPS.len() - 1));
}

/// Better sound is for the device that asks: its line's steps go on where they were, and up to its own top only.
#[test]
fn better_sound_is_for_who_asks() {
    let t0 = Instant::now();
    let ms = |n: u64| t0 + Duration::from_millis(n);
    let mut t = Talker::new(t0);
    assert_eq!(STEPS[t.step], 24_000);
    t.rest(true);
    assert_eq!(STEPS[t.step], 48_000);
    t.slower(ms(1000));
    assert_eq!(STEPS[t.step], 24_000);
    let mut calm = |t: &mut Talker, from: u64| (0..70).for_each(|i| {
        let no = t.echo(ms(from + i * 1000)).unwrap();
        t.echoed(&no, ms(from + i * 1000 + 100));
    });
    calm(&mut t, 2000);
    assert_eq!(STEPS[t.step], 48_000);
    t.rest(false);
    assert_eq!(STEPS[t.step], 24_000);
    calm(&mut t, 80_000);
    assert_eq!(STEPS[t.step], 24_000);
    t.slower(ms(160_000));
    t.rest(true);
    assert_eq!(STEPS[t.step], 16_000, "a slow line is not asked for more at once");
}

// ---- The whole road on a made-up clock: home as remote.rs runs it, a line as TCP makes it, the far end's buffer. ----

/// Chance, the same in every run.
struct Dice(u64);
impl Dice {
    fn roll(&mut self) -> f64 {
        self.0 ^= self.0 << 13;
        self.0 ^= self.0 >> 7;
        self.0 ^= self.0 << 17;
        (self.0 >> 11) as f64 / (1u64 << 53) as f64
    }
}

/// A line: ms each way at a time, ms more by chance, how many in a hundred packets are lost and in rows of how many,
/// and kbit/s (0: any). What the far thread's waking adds is up to 1.5 ms.
#[derive(Clone, Copy)]
struct Case {
    road: fn(f64) -> f64,
    jitter: f64,
    lost: f64,
    row: u32,
    kbit: f64,
    better: bool,
    seed: u64,
    seconds: f64,
}
const LINE: Case = Case { road: |_| 50.0, jitter: 0.0, lost: 0.0, row: 1, kbit: 0.0, better: false, seed: 1, seconds: 90.0 };

/// One way of it. TCP: what is lost comes again, and all behind it waits for that.
struct Tcp {
    c: Case,
    dice: Dice,
    in_row: u32,
    free: f64,
    out: f64,
}
impl Tcp {
    fn new(c: Case, seed: u64) -> Tcp { Tcp { c, dice: Dice(seed), in_row: 0, free: 0.0, out: 0.0 } }
    fn gone(&mut self) -> bool {
        if self.in_row > 0 {
            self.in_row -= 1;
            return true;
        }
        let g = self.dice.roll() * 100.0 < self.c.lost / f64::from(self.c.row);
        self.in_row = if g { self.c.row - 1 } else { 0 };
        g
    }
    /// A piece written at `now`: when the program at the far end gets it. The sender learns of a loss by the three pieces
    /// after it, or by its clock.
    fn send(&mut self, now: f64, bytes: usize) -> f64 {
        self.free = now.max(self.free) + if self.c.kbit > 0.0 { (bytes as f64 + 85.0) * 8.0 / self.c.kbit } else { 0.0 };
        let (mut at, mut wait) = (self.free, 180.0);
        while self.gone() {
            at += 2.0 * (self.c.road)(at) + wait;
            wait = 2.0 * (self.c.road)(at) + 200.0;
        }
        self.out = self.out.max(at + (self.c.road)(at) + self.dice.roll() * self.c.jitter);
        self.out
    }
}

/// What a person hears after the first 5 s: silent % in all and in the last 30 s, the middle and the longest delay from the
/// radio's frame at home to its playing, the longest silence (ms); and the talker's step at the end.
#[derive(Debug)]
struct Went {
    silent: f64,
    end: f64,
    middle: f64,
    longest: f64,
    hole: f64,
    step: usize,
}

fn road(c: Case) -> Went {
    let mut s = Src::new(0);
    let opus: Vec<Vec<u8>> = (0..50).map(|i| s.at(f64::from(i) * STEP)[HEAD + 1..].to_vec()).collect();
    let real = |ms: f64| s.t0 + Duration::from_secs_f64(ms / 1000.0);
    let (mut talk, mut b) = (Talker::new(s.t0), Buffer::new().unwrap());
    talk.rest(c.better);
    let (mut there, mut back, mut dice) = (Tcp::new(c, c.seed * 7919 + 1), Tcp::new(c, c.seed * 104_729 + 5), Dice(c.seed + 77));
    let (mut home, mut far, mut echoes) = (VecDeque::new(), VecDeque::new(), VecDeque::new());
    let (mut no, mut heard, mut delays, mut wake) = (0u16, Vec::new(), Vec::new(), f64::MAX);
    let end = c.seconds * 1000.0;
    for half in 0..(end * 2.0) as u64 {
        let now = half as f64 / 2.0;
        if half % 40 == 0 {
            if home.len() == HOME_WAITS {
                home.pop_front();
            }
            home.push_back((now, no));
            no = no.wrapping_add(1);
        }
        while echoes.front().map_or(false, |e: &(f64, Vec<u8>)| e.0 <= now) {
            talk.echoed(&echoes.pop_front().unwrap().1, real(now));
        }
        let held = talk.held(real(now));
        while let Some(first) = home.front().copied().filter(|_| !held) {
            let k = home.iter().take(PACK).enumerate().take_while(|(i, x)| x.1 == first.1.wrapping_add(*i as u16)).count();
            if k < PACK && k == home.len() && now - first.0 < 100.0 {
                break;
            }
            let mut m = vec![MARK];
            m.extend(first.1.to_le_bytes());
            m.extend((first.0 as u32).to_le_bytes());
            for (_, n) in home.drain(..k) {
                let f = &opus[usize::from(n) % opus.len()];
                m.push(f.len() as u8);
                m.extend(f);
            }
            far.push_back((there.send(now, HEAD + (m.len() - HEAD) * STEPS[talk.step] as usize / STEPS[1] as usize), m));
            if let Some(e) = talk.echo(real(now)) {
                far.push_back((there.send(now, 4), e));
            }
        }
        while far.front().map_or(false, |e: &(f64, Vec<u8>)| e.0 <= now) {
            let (_, m) = far.pop_front().unwrap();
            if m.len() > 4 {
                b.put(now, &m);
                wake = now;
            } else {
                echoes.push_back((back.send(now, 4), m));
            }
        }
        if now >= wake {
            while b.pull(now).is_some() {
                if now >= 5000.0 {
                    let (_, ms, raw, _) = b.last.unwrap();
                    heard.push(now);
                    delays.push(b.line - (f64::from(ms) - raw));
                }
            }
            wake = b.next().map_or(f64::MAX, |n| n + dice.roll() * 1.5);
        }
    }
    let silent = |from: f64| (100.0 * (1.0 - heard.iter().filter(|t| **t >= from).count() as f64 * STEP / (end - from))).max(0.0);
    let mut hole = heard.first().unwrap_or(&end) - 5000.0;
    heard.windows(2).for_each(|w| hole = f64::max(hole, w[1] - w[0] - STEP));
    delays.sort_by(f64::total_cmp);
    let at = |i: usize| delays.get(i).copied().unwrap_or(f64::NAN);
    Went { silent: silent(5000.0), end: silent(end - 30_000.0), middle: at(delays.len() / 2), longest: at(delays.len().max(1) - 1), hole, step: talk.step }
}
/// remote.rs's `SOUND_FRAMES`.
const HOME_WAITS: usize = 25;

/// The bound: a loss costs a trip there and back and 0.2 s more, the buffer takes 0.8 s of it, the rest is a hole.
#[test]
fn a_long_line_that_loses_packets_is_heard() {
    let far: [(fn(f64) -> f64, f64); 5] = [(|_| 0.1, 0.1), (|_| 50.0, 50.0), (|_| 150.0, 150.0), (|_| 300.0, 300.0), (|_| 600.0, 600.0)];
    for ((road_is, ms), most) in far.into_iter().zip([[0.1, 0.1, 1.0], [0.1, 0.5, 1.0], [0.1, 1.0, 4.0], [0.1, 3.0, 12.0], [0.1, 20.0, 42.0]]) {
        for (lost, most) in [0.0, 1.0, 3.0].into_iter().zip(most) {
            let w = road(Case { road: road_is, lost, seed: 3, ..LINE });
            assert!(w.silent <= most, "{ms} ms each way, {lost} % lost: {w:?}");
            assert!((w.longest <= ms + MOST + 5.0 || lost * ms > 900.0) && (lost > 0.0 || w.middle <= ms + START + 2.0 || ms > 400.0), "{ms} ms each way, {lost} % lost: {w:?}");
            assert!(w.step == 1 || lost * ms >= 900.0, "it takes a lost packet for a slow line: {ms} ms each way, {lost} % lost: {w:?}");
        }
    }
    let w = road(Case { road: |_| 300.0, lost: 1.0, jitter: 40.0, ..LINE });
    assert!(w.silent < 3.0, "jitter: {w:?}");
    let w = road(Case { lost: 3.0, row: 4, ..LINE });
    assert!(w.silent < 25.0, "four in a row: {w:?}");
}

#[test]
fn a_slow_line_gets_less_sound_before_there_is_a_hole() {
    for road_is in [|_| 50.0, (|_| 300.0) as fn(f64) -> f64] {
        let w = road(Case { road: road_is, kbit: 30.0, seconds: 60.0, ..LINE });
        assert!(w.silent < 0.1 && w.hole < 30.0 && w.middle < road_is(0.0) + 600.0, "{w:?}");
        let w = road(Case { road: road_is, kbit: 40.0, seconds: 170.0, better: true, ..LINE });
        assert!(w.silent < 8.0 && w.end < 0.1 && w.step == 1, "better sound than it carries: {w:?}");
        let w = road(Case { road: road_is, kbit: 50.0, seconds: 20.0, ..LINE });
        assert!(w.silent < 0.1 && w.step == 1, "a line that carries it: {w:?}");
    }
}

#[test]
fn a_road_that_gets_longer_or_shorter_for_good_is_followed() {
    let w = road(Case { road: |t| if t < 20e3 { 50.0 } else { 650.0 }, seconds: 150.0, ..LINE });
    assert!(w.silent < 15.0 && w.end < 0.1 && w.step == 1, "longer: {w:?}");
    let w = road(Case { road: |t| if t < 20e3 { 1050.0 } else { 50.0 }, seconds: 150.0, ..LINE });
    assert!(w.silent < 1.0 && w.end < 0.1 && w.step == 1, "shorter: {w:?}");
    let w = road(Case { road: |t| if t < 2e3 { 950.0 } else { 50.0 }, seconds: 40.0, ..LINE });
    assert!(w.silent < 1.0 && w.longest <= 50.0 + MOST + 5.0, "slow only at its start: {w:?}");
}

/// Not a test: what a person hears on each line, for docs/reports/remote-sound.md.
#[test]
#[ignore]
fn table() {
    let far: [(&str, fn(f64) -> f64); 5] = [("0", |_| 0.1), ("50", |_| 50.0), ("150", |_| 150.0), ("300", |_| 300.0), ("600", |_| 600.0)];
    for (n, r) in far {
        for (lost, row, kbit) in [(0.0, 1, 0.0), (1.0, 1, 0.0), (3.0, 1, 0.0), (10.0, 1, 0.0), (3.0, 4, 0.0), (0.0, 1, 30.0), (0.0, 1, 15.0)] {
            let l: Vec<Went> = (1..=6).map(|seed| road(Case { road: r, lost, row, kbit, seed, seconds: 120.0, ..LINE })).collect();
            let mean = |f: fn(&Went) -> f64| l.iter().map(f).sum::<f64>() / l.len() as f64;
            println!("| {n} ms | {lost} % in rows of {row}, {kbit} kbit/s | {:.1} | {:.0} | {:.0} |", mean(|w| w.silent), mean(|w| w.middle), l.iter().map(|w| w.hole).fold(0.0, f64::max));
        }
    }
}

/// After 21205ccd7 the far end could fall silent for good: a frame was thrown out at the very moment it was due.
#[test]
fn a_frame_in_its_time_is_never_too_late() {
    // the first second waited for a lost packet, then the line is as quick as it is
    let (mut s, mut b) = (Src::new(0), Buffer::new().unwrap());
    let line = (0..500).map(|i| i as f64 * STEP).map(|ms| ((ms + 50.0).max(1100.0), s.at(ms))).collect();
    let p = play(&mut b, line, 0.0, 9_990.0);
    assert!(b.behind() <= MOST + 0.1 && b.counts.skipped <= 15, "{} {:?}", b.behind(), b.counts);
    assert!(p.iter().filter(|x| x.0 > 2000.0).count() > 395, "{:?}", b.counts);
    // a buffer at its longest, in a thread that wakes a little after each frame's time
    let (mut s, mut b) = (Src::new(0), Buffer::new().unwrap());
    for i in 0..500 {
        let ms = i as f64 * STEP;
        b.put(ms, &s.at(ms));
        b.pull(ms);
        if i == 100 {
            b.line = b.base + MOST;
        }
        b.pull(ms + 11.0);
    }
    assert!(b.counts.skipped == 0 && b.counts.played > 455, "{:?}", b.counts);
}

/// The radio was off and on again: its counter starts over, and home's clock goes on. An old message again is nothing new.
#[test]
fn a_counter_that_starts_over_is_a_new_sound() {
    let (mut s, mut b) = (Src::new(30_000), Buffer::new().unwrap());
    let mut line: Vec<_> = (0..200).map(|i| i as f64 * STEP).map(|ms| {
        if ms == 2000.0 {
            s.no = 0;
        }
        (ms + 50.0, s.at(ms))
    }).collect();
    let again: Vec<_> = (0..4).map(|i| (line[50 + i].0 + 100.0, line[45 + i].1.clone())).collect();
    line.extend(again);
    let p = play(&mut b, line, 0.0, 3_990.0);
    assert!(p.iter().filter(|x| x.0 > 2150.0).count() >= 90, "{:?}", b.counts);
    assert!(b.counts.played >= 185 && b.counts.skipped == 0, "{:?}", b.counts);
}

/// 100 parts in a million, either way: 360 ms in an hour.
#[test]
fn an_hour_on_two_clocks_has_no_hole() {
    let mut s = Src::new(0);
    let opus: Vec<Vec<u8>> = (0..50).map(|i| s.at(f64::from(i) * STEP)[HEAD..].to_vec()).collect();
    for ppm in [-100.0, 100.0] {
        let mut b = Buffer::new().unwrap();
        for i in 0..180_000u32 {
            let far = (f64::from(i) * STEP + 50.0) * (1.0 + ppm / 1e6);
            b.pull(far - 10.0);
            b.pull(far);
            b.put(far, &[&[MARK][..], &(i as u16).to_le_bytes(), &(i * 20).to_le_bytes(), &opus[i as usize % 50]].concat());
        }
        assert_eq!((b.counts.made, b.counts.skipped), (0, 0), "{ppm} ppm");
        assert!(b.counts.trimmed <= 1 && (LEAST..=START + 5.0).contains(&b.behind()), "{ppm} ppm: {} {:?}", b.behind(), b.counts);
    }
}

/// Not a test: raw 12 kHz 16-bit sound in SOUND_IN through Opus to SOUND_OUT, for connector/tests/ears.py. SOUND_BITS a
/// second, SOUND_KIND 0 (as the app does), 1 (audio), 2 (voip) or 3 (low delay), SOUND_BAND 4 for no more than 4 kHz, SOUND_HARD Opus's own effort, SOUND_LOST in a hundred frames missing.
#[test]
#[ignore]
fn through() {
    let get = |k: &str| std::env::var(k).ok();
    let (Some(i), Some(o)) = (get("SOUND_IN"), get("SOUND_OUT")) else { return };
    let num = |k: &str| get(k).and_then(|v| v.parse::<i32>().ok()).unwrap_or(0);
    let kind = match num("SOUND_KIND") {
        1 => Application::Audio,
        2 => Application::Voip,
        3 => Application::LowDelay,
        _ => KIND,
    };
    let (mut e, mut d) = (encoder(kind, num("SOUND_BITS")).unwrap(), Decoder::new(RATE, Channels::Mono).unwrap());
    if num("SOUND_BAND") == 4 {
        e.set_max_bandwidth(opus::Bandwidth::Narrowband).unwrap();
    }
    if num("SOUND_HARD") > 0 {
        e.set_complexity(num("SOUND_HARD")).unwrap();
    }
    let pcm: Vec<i16> = std::fs::read(i).unwrap().chunks_exact(2).map(|b| i16::from_le_bytes([b[0], b[1]])).collect();
    let (mut out, mut x, mut bytes) = (Vec::new(), 7u32, 0);
    for f in pcm.chunks_exact(SAMPLES) {
        let mut b = [0u8; OPUS_MAX];
        let n = e.encode(f, &mut b).unwrap();
        bytes += n;
        x = x.wrapping_mul(1_664_525).wrapping_add(1_013_904_223);
        let mut s = [0f32; SAMPLES];
        d.decode_float(if (x >> 16) % 100 < num("SOUND_LOST") as u32 { &[] } else { &b[..n] }, &mut s, false).unwrap();
        out.extend(whole(&s).iter().flat_map(|v| v.to_le_bytes()));
    }
    eprintln!("through: {} bits a second", bytes * 8 * 50 / (pcm.len() / SAMPLES).max(1));
    std::fs::write(o, out).unwrap();
}
