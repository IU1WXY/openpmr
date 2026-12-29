//! The home end. For each device that may connect from away it keeps a note in the lookup network ("I am here"), and asks
//! one lookup node every 3.3 s whether the device has left a call. Only a call that is sealed with the pair's secret and
//! carries a higher number than any before makes it send anything to anyone but a lookup node.
use super::book::{Book, DEVICES};
use super::lookup::Lookup;
use super::port::{choose, expect, places, Got, Meet, Port};
use super::record::{Keys, Note, Say, Side, Way};
use super::{clock, lock, pipe, quic, Allowed};
use crate::remote::Own;
use std::collections::HashMap;
use std::io;
use std::net::{SocketAddr, SocketAddrV4, TcpStream};
use std::path::Path;
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant};
use tokio::sync::mpsc;
use tokio::task::{AbortHandle, JoinSet};

/// One node every so often.
pub const ASK_EVERY: Duration = Duration::from_millis(3300);
const NOTE_EVERY: Duration = Duration::from_secs(3600);
/// How often a word goes out in a call, and how long a call is tried.
pub const WORD_EVERY: Duration = Duration::from_millis(250);
pub const CALL: Duration = Duration::from_secs(40);
/// Without a line by then the home takes another port and speaks first from it: a home router that lets strangers'
/// packets into its own system gives the first port away when the device's packets come before the home's.
const RENEW: Duration = Duration::from_secs(4);
/// The device's last address stays open this long after its line.
const AFTER: Duration = Duration::from_secs(600);

/// Hands a line to the link: the socket, and the key the device showed outside.
pub type Inlet = Arc<dyn Fn(TcpStream, [u8; 32]) + Send + Sync>;

struct Shared {
    ok: Allowed,
    own: Own,
    book: Mutex<Book>,
    inlet: Inlet,
    look: tokio::sync::OnceCell<Lookup>,
}

pub struct Home {
    sh: Arc<Shared>,
    rt: Option<tokio::runtime::Runtime>,
    pairs: Mutex<HashMap<String, AbortHandle>>,
}

impl Home {
    pub fn start(ok: Allowed, dir: &Path, own: Own, inlet: Inlet) -> io::Result<Home> {
        let book = Book::load(dir, DEVICES)?;
        let rt = tokio::runtime::Builder::new_multi_thread().worker_threads(1).thread_name("far-home").enable_all().build()?;
        let away: Vec<String> = book.pairs().iter().filter(|p| p.away).map(|p| p.key.clone()).collect();
        let sh = Arc::new(Shared { ok, own, book: Mutex::new(book), inlet, look: tokio::sync::OnceCell::new() });
        let h = Home { sh, rt: Some(rt), pairs: Mutex::default() };
        away.iter().for_each(|k| h.begin(k));
        Ok(h)
    }
    fn begin(&self, key: &str) {
        let Some(rt) = &self.rt else { return };
        let (sh, k) = (self.sh.clone(), key.to_string());
        let a = rt.spawn(async move { pair(sh, k).await }).abort_handle();
        if let Some(old) = lock(&self.pairs).insert(key.into(), a) {
            old.abort();
        }
    }
    /// The tick "May connect from away".
    pub fn away(&self, key: &str, on: bool) -> io::Result<()> {
        if !on {
            return self.end(key, Say::Off);
        }
        lock(&self.sh.book).set(key, |p| p.away = true)?;
        self.begin(key);
        Ok(())
    }
    /// Ends the pair's line, its socket and its question before it returns; for a removed one the secret too. The last
    /// word for the device goes out after that.
    pub fn end(&self, key: &str, say: Say) -> io::Result<()> {
        // the running part first: it ends also when the disk then says no
        if let (Some(rt), Some(t)) = (&self.rt, lock(&self.pairs).remove(key)) {
            t.abort();
            rt.block_on(async {
                while !t.is_finished() {
                    tokio::time::sleep(Duration::from_millis(1)).await;
                }
            });
        }
        let word = {
            let mut b = lock(&self.sh.book);
            let p = b.get(key).cloned();
            let n = b.next(key, clock(), 0);
            if say == Say::Removed { b.remove(key) } else { b.set(key, |p| p.away = false) }?;
            p.zip(n.ok())
        };
        if let (Some(rt), Some((p, n))) = (&self.rt, word) {
            let sh = self.sh.clone();
            rt.spawn(async move { last_word(&sh, &p.secret, say, n).await });
        }
        Ok(())
    }
    /// Sharing goes off, or the app closes: every device's line ends, then each gets the last word, for 5 s at most.
    pub fn stop(&mut self, say: Option<Say>) {
        let Some(rt) = self.rt.take() else { return };
        lock(&self.pairs).drain().for_each(|(_, t)| t.abort());
        if let Some(say) = say {
            let mut b = lock(&self.sh.book);
            let l: Vec<_> = b.pairs().iter().filter(|p| p.away).cloned().collect();
            let l: Vec<_> = l.into_iter().filter_map(|p| b.next(&p.key, clock(), 0).ok().map(|n| (p.secret, n))).collect();
            drop(b);
            let sh = &self.sh;
            rt.block_on(async {
                let all = l.iter().map(|(s, n)| Box::pin(last_word(sh, s, say, *n)));
                let mut all: Vec<_> = all.collect();
                let _ = tokio::time::timeout(Duration::from_secs(5), async {
                    for w in &mut all {
                        w.await;
                    }
                })
                .await;
            });
        }
        rt.shutdown_background();
    }
}

async fn last_word(sh: &Shared, secret: &[u8; 32], say: Say, n: i64) {
    let k = Keys::of(secret, Side::Home);
    if let (Some(l), Ok(b)) = (sh.look.get(), k.seal(&Note { say, ways: vec![] }, n)) {
        let _ = l.leave(&k, &b, n).await;
    }
}

impl Drop for Home {
    fn drop(&mut self) { self.stop(None); }
}

struct Call {
    number: i64,
    ways: Vec<Way>,
    began: Instant,
    renewed: bool,
}

enum News {
    Port(Got),
    /// The nodes nearest to the place of the device's calls.
    Near(Vec<SocketAddrV4>),
    /// What the library found when `rung` said that there is a newer note.
    Note { rung: SocketAddrV4, found: Option<(i64, Vec<u8>)> },
    /// The home's own note is in place, or isn't.
    Left(bool),
    Line { no: u32, c: quinn::Connection, send: quinn::SendStream, recv: quinn::RecvStream },
    Over { id: usize },
}

async fn look<'a>(sh: &'a Shared) -> &'a Lookup {
    loop {
        let known = lock(&sh.book).known().to_vec();
        let known = if known.is_empty() { lock(&sh.book).pairs().iter().flat_map(|p| p.meet.clone()).collect() } else { known };
        if let Ok(l) = sh.look.get_or_try_init(|| Lookup::start(&sh.ok, &known)).await {
            return l;
        }
        tokio::time::sleep(Duration::from_secs(30)).await;
    }
}

/// Everything for one device, until it is aborted: what it owns closes with it.
async fn pair(sh: Arc<Shared>, key: String) {
    let Some(p) = lock(&sh.book).get(&key).cloned() else { return };
    let (mine, theirs) = (Arc::new(Keys::of(&p.secret, Side::Home)), Arc::new(Keys::of(&p.secret, Side::Device)));
    let (public, place) = (theirs.public(), theirs.place());
    let (tx, mut rx) = mpsc::channel::<News>(64);
    let mut jobs: JoinSet<()> = JoinSet::new();
    let (ptx, mut prx) = mpsc::channel::<Got>(64);
    {
        let tx = tx.clone();
        jobs.spawn(async move {
            while let Some(g) = prx.recv().await {
                if tx.send(News::Port(g)).await.is_err() {
                    return;
                }
            }
        });
    }
    let mut made = 0;
    let open = |made: &mut u32| -> io::Result<Port> {
        *made += 1;
        let (s2, k2) = (sh.clone(), key.clone());
        let may: quic::May = Arc::new(move |h: &str| h == k2 && lock(&s2.book).get(h).map_or(false, |p| p.away));
        let mut p = Port::open(&sh.ok, *made, ptx.clone(), |d| quic::at_home(&sh.ok, d, &sh.own, may))?;
        let (no, end, door, tx, k) = (*made, p.end.clone(), p.door.clone(), tx.clone(), key.clone());
        p.tasks.spawn(async move { accept(no, end, door, k, tx).await });
        Ok(p)
    };
    let mut ports = match open(&mut made) {
        Ok(p) => vec![p],
        Err(_) => return,
    };
    let mut meet = Meet::new(p.meet.clone());
    let (mut near, mut answered) = (Vec::new(), HashMap::new());
    let (mut walking, mut choosing): (bool, Option<Instant>) = (false, None);
    let (mut walks, mut next_walk) = (0u32, Instant::now());
    let (mut heard, mut fetching) = (p.heard, false);
    let mut call: Option<Call> = None;
    let mut line: Option<(usize, quinn::Connection)> = None;
    let mut note: Option<(Way, Instant)> = None;
    let mut leaving: Option<Way> = None;
    let mut asked: Option<Instant> = None;
    let mut tick = tokio::time::interval(WORD_EVERY);
    tick.set_missed_tick_behavior(tokio::time::MissedTickBehavior::Delay);
    meet.nodes.iter().for_each(|n| ports[0].ask(*n, &place, heard));
    loop {
        let news = tokio::select! {
            n = rx.recv() => n,
            _ = tick.tick() => None,
        };
        let now = Instant::now();
        match news {
            Some(News::Port(Got::Answer { no, from, a })) => {
                meet.answered(from);
                say!("port {no}: {from} answers {a:?}");
                if choosing.is_some() {
                    answered.insert(from, a.me.is_some());
                }
                if let Some(p) = ports.iter().find(|p| p.no == no) {
                    p.heard(from, &a);
                }
                if a.note.map_or(false, |n| n > heard) && !fetching {
                    fetching = true;
                    let (sh, tx, above) = (sh.clone(), tx.clone(), heard);
                    jobs.spawn(async move {
                        let found = look(&sh).await.newer(&public, above).await;
                        let _ = tx.send(News::Note { rung: from, found }).await;
                    });
                }
            }
            // the device at its last address, or in a call: it hears the same number back, no more than it sent
            Some(News::Port(Got::Word { no, from, number })) => {
                say!("port {no}: word {number} from {from}");
                if let Some(p) = ports.iter().find(|p| p.no == no) {
                    p.door.send(from, &mine.word(number));
                }
            }
            Some(News::Near(l)) => {
                say!("near {}", l.len());
                walking = false;
                answered.clear();
                l.iter().for_each(|n| ports[0].ask(*n, &place, heard));
                (near, choosing) = (l, Some(now));
                let sh = sh.clone();
                jobs.spawn(async move {
                    let l = look(&sh).await.known().await;
                    let _ = lock(&sh.book).keep_known(l);
                });
            }
            Some(News::Note { rung, found }) => {
                say!("rung by {rung}, found {:?}", found.as_ref().map(|f| f.0));
                fetching = false;
                let good = found.and_then(|(n, v)| theirs.open(&v, n).filter(|x| x.say == Say::Call).map(|x| (n, x)));
                match good {
                    Some((n, x)) if lock(&sh.book).counts(&key, n).unwrap_or(false) => {
                        say!("call {n} {:?}", x.ways);
                        heard = n;
                        let mut l = places(&x.ways);
                        // the line that stands goes on until the new one is there
                        l.extend(line.iter().filter_map(|(_, c)| of(c.remote_address())));
                        ports.iter().for_each(|p| expect(p, &key, &theirs, l.clone(), Some(CALL + Duration::from_secs(5))));
                        call = Some(Call { number: n, ways: x.ways, began: now, renewed: false });
                    }
                    _ => meet.false_alarm(rung),
                }
            }
            Some(News::Left(good)) => {
                say!("own note {leaving:?} {good}");
                if let Some(w) = leaving.take().filter(|_| good) {
                    note = Some((w, now));
                }
            }
            Some(News::Line { no, c, send, recv }) => {
                say!("line at port {no} from {}", c.remote_address());
                call = None;
                if let Some((_, old)) = line.take() {
                    old.close(0u32.into(), b"");
                }
                ports.retain(|p| p.no == no); // the other one, if there is one, closes
                let (id, from) = (c.stable_id(), c.remote_address());
                if let Some(p) = ports.first() {
                    expect(p, &key, &theirs, of(from).into_iter().collect(), None);
                }
                let _ = lock(&sh.book).set(&key, |p| (p.last, p.last_s) = (v4(from), clock()));
                line = Some((id, c.clone()));
                tell(&mut jobs, &c, &meet.nodes);
                let (sh, tx, k) = (sh.clone(), tx.clone(), key.clone());
                jobs.spawn(async move {
                    if let (Ok((link, tcp)), Some(shown)) = (pipe::halves().await, quic::shown(&c)) {
                        if crate::remote::hex(&shown) == k {
                            (sh.inlet)(link, shown);
                            pipe::carry(&c, send, recv, tcp).await;
                        }
                    }
                    c.close(0u32.into(), b"");
                    let _ = tx.send(News::Over { id }).await;
                });
            }
            Some(News::Over { id }) => {
                if let Some((_, c)) = line.take_if(|(i, _)| *i == id) {
                    if call.is_none() {
                        if let Some(p) = ports.first() {
                            expect(p, &key, &theirs, of(c.remote_address()).into_iter().collect(), Some(AFTER));
                        }
                    }
                    let _ = lock(&sh.book).set(&key, |p| p.last_s = clock());
                }
            }
            None => {
                if let Some(c) = &mut call {
                    let old = now.duration_since(c.began);
                    if old >= CALL {
                        call = None;
                        ports.truncate(1);
                    } else {
                        if old >= RENEW && !c.renewed {
                            c.renewed = true;
                            if let Ok(p) = open(&mut made) {
                                expect(&p, &key, &theirs, places(&c.ways), Some(CALL));
                                ports.insert(0, p); // it speaks to the device below, before any note names it
                                asked = None;
                            }
                        }
                        let w = mine.word(c.number);
                        for a in c.ways.iter().flat_map(|w| w.places()) {
                            ports.iter().for_each(|p| p.door.send(a, &w));
                        }
                    }
                }
                let way = ports[0].way();
                // a new socket asks all of them at once, then one after the other
                if way.is_none() && asked.is_none() {
                    meet.nodes.iter().for_each(|n| ports[0].ask(*n, &place, heard));
                }
                if asked.map_or(true, |t| now.duration_since(t) >= ASK_EVERY) {
                    asked = Some(now);
                    if let Some(n) = meet.next() {
                        ports[0].ask(n, &place, heard);
                    }
                }
                if meet.worn() && !walking && choosing.is_none() && now >= next_walk {
                    // where the lookup doesn't work it is tried less and less often, every 5 minutes in the end
                    walks = (walks + 1).min(10);
                    next_walk = now + Duration::from_secs(u64::from(walks) * 30);
                    walking = true;
                    let (sh, tx) = (sh.clone(), tx.clone());
                    jobs.spawn(async move {
                        let _ = tx.send(News::Near(look(&sh).await.near(place).await)).await;
                    });
                }
                if choosing.map_or(false, |t| now.duration_since(t) >= super::gate::PATIENCE) {
                    choosing = None;
                    let l = choose(&near, &answered);
                    if l.len() >= 3 {
                        walks = 0;
                        meet = Meet::new(l);
                        let _ = lock(&sh.book).set(&key, |p| p.meet = meet.nodes.clone());
                        line.iter().for_each(|(_, c)| tell(&mut jobs, c, &meet.nodes));
                    }
                }
                let stale = |w: &Way| note.as_ref().map_or(true, |(o, t)| t.elapsed() >= NOTE_EVERY || o.ip != w.ip || o.kept != w.kept || (w.kept && o.ports != w.ports));
                if let Some(w) = way.filter(|w| leaving.is_none() && stale(w)) {
                    leaving = Some(w.clone());
                    let (sh, tx, keys, k) = (sh.clone(), tx.clone(), mine.clone(), key.clone());
                    jobs.spawn(async move {
                        let l = look(&sh).await;
                        let n = lock(&sh.book).next(&k, clock(), 0);
                        let sealed = n.and_then(|n| Ok((n, keys.seal(&Note { say: Say::Here, ways: vec![w] }, n)?)));
                        let good = if let Ok((n, b)) = sealed { l.leave(&keys, &b, n).await.is_ok() } else { false };
                        if !good {
                            // a number in the network above ours, after a backup: the next one goes above it
                            if let Some((n, _)) = l.newer(&keys.public(), clock()).await {
                                let _ = lock(&sh.book).next(&k, clock(), n);
                            }
                            tokio::time::sleep(Duration::from_secs(5)).await;
                        }
                        let _ = tx.send(News::Left(good)).await;
                    });
                }
            }
        }
        while jobs.try_join_next().is_some() {}
    }
}

fn v4(a: SocketAddr) -> Option<SocketAddrV4> { if let SocketAddr::V4(a) = a { Some(a) } else { None } }
fn of(a: SocketAddr) -> Option<super::gate::Place> { v4(a).map(|a| super::gate::Place { ip: *a.ip(), port: Some(a.port()) }) }

/// Tells the device where the two meet next.
fn tell(jobs: &mut JoinSet<()>, c: &quinn::Connection, nodes: &[SocketAddrV4]) {
    let (c, b) = (c.clone(), nodes.iter().flat_map(|n| [&n.ip().octets()[..], &n.port().to_be_bytes()].concat()).collect::<Vec<u8>>());
    jobs.spawn(async move {
        if let Ok(mut s) = c.open_uni().await {
            let _ = s.write_all(&b).await;
            let _ = s.finish();
            let _ = s.stopped().await;
        }
    });
}

/// Takes the device's handshakes, one at a time, each only so long.
async fn accept(no: u32, end: quinn::Endpoint, door: Arc<super::gate::Door>, key: String, tx: mpsc::Sender<News>) {
    while let Some(i) = end.accept().await {
        if !door.who(i.remote_address()).contains(&key) {
            i.ignore();
            continue;
        }
        let shake = async {
            let c = i.await.ok()?;
            let (send, recv) = c.accept_bi().await.ok()?;
            Some(News::Line { no, c, send, recv })
        };
        if let Ok(Some(n)) = tokio::time::timeout(quic::SHAKE, shake).await {
            if tx.send(n).await.is_err() {
                return;
            }
        }
    }
}

#[cfg(test)]
#[path = "home_tests.rs"]
mod tests;
