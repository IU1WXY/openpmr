//! The device's end: it calls the computer at home, and has a line or knows why not within 40 s.
use super::book::{Book, HOMES};
use super::lookup::Lookup;
use super::port::{expect, places, Got, Meet, Port};
use super::record::{Keys, Note, Say, Side, Way};
use super::{clock, gate::Place, lock, outside, pipe, quic, Allowed};
use crate::remote::Own;
use std::net::{Ipv4Addr, SocketAddr, SocketAddrV4, TcpStream};
use std::path::Path;
use std::sync::mpsc::{sync_channel, SyncSender};
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant};
use tokio::sync::mpsc;
use tokio::task::JoinSet;

/// Why there is no line. The words for the person belong to the page.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum No {
    /// This device has no such home, or its file can't be read or written.
    Pair,
    /// No lookup node answered.
    Lookup,
    /// The home's last word.
    Said(Say),
    /// The home was not heard of, or no way in was found.
    Line,
}

/// A line: the socket for `Remote::over`. It ends when that socket closes, or when this is dropped.
pub struct Line {
    pub tcp: Option<TcpStream>,
    pub home: SocketAddr,
    rt: Option<tokio::runtime::Runtime>,
}
impl Drop for Line {
    // a runtime dropped as it is, inside another one, is a panic
    fn drop(&mut self) { self.rt.take().into_iter().for_each(|r| r.shutdown_background()) }
}

const NODES: usize = 16;

/// Calls the home with this pin. `wait`: how long the device keeps silent towards the home's address (none but in a test).
pub fn call(ok: &Allowed, dir: &Path, pin: &str, own: &Own, wait: Duration) -> Result<Line, No> {
    let rt = tokio::runtime::Builder::new_multi_thread().worker_threads(1).thread_name("far-line").enable_all().build().map_err(|_| No::Line)?;
    let (tx, rx) = sync_channel(1);
    let (ok, book, pin, own) = (ok.clone(), Book::load(dir, HOMES).map_err(|_| No::Pair)?, pin.to_string(), own.clone());
    rt.spawn(async move { run(ok, book, pin, own, wait, tx).await });
    match rx.recv().unwrap_or(Err(No::Line)) {
        Ok((tcp, home)) => Ok(Line { tcp: Some(tcp), home, rt: Some(rt) }),
        Err(no) => {
            rt.shutdown_background();
            Err(no)
        }
    }
}

enum News {
    Port(Got),
    Ready(Option<Arc<Lookup>>),
    /// The nodes nearest to the place of the calls, and to that of the home's note.
    Near(Vec<SocketAddrV4>),
    Watch(Vec<SocketAddrV4>),
    Note(Option<(i64, Vec<u8>)>),
    Left(bool),
    Greeted(SocketAddrV4, Option<(quinn::Connection, quinn::SendStream, quinn::RecvStream)>),
}

type Told = SyncSender<Result<(TcpStream, SocketAddr), No>>;

async fn run(ok: Allowed, book: Book, pin: String, own: Own, wait: Duration, tell: Told) {
    let r = find(&ok, book, &pin, &own, wait).await;
    let (port, book, c, send, recv) = match r {
        Ok(l) => l,
        Err(no) => return drop(tell.send(Err(no))),
    };
    let home = c.remote_address();
    match pipe::halves().await {
        Ok((link, tcp)) => {
            if tell.send(Ok((link, home))).is_ok() {
                tokio::select! {
                    _ = pipe::carry(&c, send, recv, tcp) => {}
                    _ = told(&c, &book, &pin) => {}
                }
            }
        }
        Err(_) => drop(tell.send(Err(No::Line))),
    }
    c.close(0u32.into(), b"");
    let _ = lock(&book).set(&pin, |p| p.last_s = clock());
    // the last word goes out before the socket closes
    let _ = tokio::time::timeout(Duration::from_secs(1), port.end.wait_idle()).await;
}

/// What the home says about where to meet next, for as long as the line stands.
async fn told(c: &quinn::Connection, book: &Mutex<Book>, pin: &str) {
    while let Ok(mut s) = c.accept_uni().await {
        let Ok(b) = s.read_to_end(6 * super::port::MEET).await else { continue };
        let l: Vec<SocketAddrV4> = b.chunks_exact(6).map(|x| SocketAddrV4::new(Ipv4Addr::new(x[0], x[1], x[2], x[3]), u16::from_be_bytes([x[4], x[5]]))).filter(|a| outside(*a)).collect();
        if l.len() >= 3 {
            let _ = lock(book).set(pin, |p| p.meet = l);
        }
    }
}

type Found = (Port, Mutex<Book>, quinn::Connection, quinn::SendStream, quinn::RecvStream);

async fn find(ok: &Allowed, mut book: Book, pin: &str, own: &Own, wait: Duration) -> Result<Found, No> {
    let p = book.get(pin).cloned().ok_or(No::Pair)?;
    let want: [u8; 32] = crate::remote::unhex(pin).and_then(|b| b.try_into().ok()).ok_or(No::Pair)?;
    let (mine, theirs) = (Arc::new(Keys::of(&p.secret, Side::Device)), Arc::new(Keys::of(&p.secret, Side::Home)));
    let (tx, mut rx) = mpsc::channel::<News>(64);
    let (ptx, mut prx) = mpsc::channel::<Got>(64);
    let mut greeting = None;
    let port = Port::open(ok, 0, ptx, |d| {
        let (e, c) = quic::away(ok, d, own, want)?;
        greeting = Some(c);
        Ok(e)
    });
    let (Ok(port), Some(greeting)) = (port, greeting) else { return Err(No::Line) };
    let mut jobs: JoinSet<()> = JoinSet::new();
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
    let (public, call_place, home_place) = (theirs.public(), mine.place(), theirs.place());
    // where the home was last, and where its note says it is
    let mut homes: Vec<Place> = p.last.iter().map(|a| Place { ip: *a.ip(), port: Some(a.port()) }).collect();
    let mut knock: Vec<SocketAddrV4> = p.last.into_iter().collect();
    expect(&port, pin, &theirs, homes.clone(), None);
    {
        let (ok, tx) = (ok.clone(), tx.clone());
        let first: Vec<SocketAddrV4> = p.meet.iter().chain(book.known()).copied().collect();
        jobs.spawn(async move { drop(tx.send(News::Ready(Lookup::start(&ok, &first).await.ok().map(Arc::new))).await) });
    }
    let (mut meet, mut watch) = (Meet::new(p.meet.clone()), Meet::default());
    meet.nodes.iter().for_each(|n| port.ask(*n, &home_place, p.heard));
    let (mut look, mut answers): (Option<Arc<Lookup>>, usize) = (None, 0);
    let (mut walking, mut walked, mut leaving, mut left): (bool, bool, bool, Option<Way>) = (false, false, false, None);
    let (mut fetching, mut rung, mut fetched): (bool, bool, Option<Instant>) = (false, true, None);
    let mut heard = p.heard;
    let mut number = 0;
    let mut greeted: Vec<SocketAddrV4> = Vec::new();
    let began = Instant::now();
    let mut asked = began;
    let mut tick = tokio::time::interval(super::home::WORD_EVERY);
    tick.set_missed_tick_behavior(tokio::time::MissedTickBehavior::Delay);
    loop {
        let news = tokio::select! {
            n = rx.recv() => n,
            _ = tick.tick() => None,
        };
        let old = began.elapsed();
        match news {
            Some(News::Port(Got::Answer { from, a, .. })) => {
                say!("{from} answers {a:?}");
                answers += 1;
                port.heard(from, &a);
                rung |= a.note.map_or(false, |n| n > heard);
            }
            // the home speaks from here: greet it there
            Some(News::Port(Got::Word { from, .. })) => {
                say!("word from {from}");
                if !greeted.contains(&from) && greeted.len() < 4 {
                    greeted.push(from);
                    let (e, c, tx) = (port.end.clone(), greeting.clone(), tx.clone());
                    jobs.spawn(async move {
                        let r = async {
                            let c = quic::greet(&e, &c, from.into()).await.ok()?;
                            let (s, r) = c.open_bi().await.ok()?;
                            Some((c, s, r))
                        };
                        let _ = tx.send(News::Greeted(from, r.await)).await;
                    });
                }
            }
            Some(News::Greeted(from, None)) => {
                say!("no greeting at {from}");
                greeted.retain(|a| *a != from);
            }
            Some(News::Greeted(from, Some((c, s, r)))) => {
                expect(&port, pin, &theirs, vec![Place { ip: *from.ip(), port: Some(from.port()) }], None);
                let _ = book.set(pin, |p| (p.last, p.last_s) = (Some(from), clock()));
                if let Some(l) = &look {
                    if let Ok(l) = tokio::time::timeout(Duration::from_millis(200), l.known()).await {
                        let _ = book.keep_known(l);
                    }
                }
                return Ok((port, Mutex::new(book), c, s, r));
            }
            Some(News::Ready(l)) => {
                if l.is_none() {
                    return Err(No::Lookup);
                }
                look = l;
                if let Some(l) = look.clone() {
                    let tx = tx.clone();
                    jobs.spawn(async move { drop(tx.send(News::Watch(l.near(home_place).await)).await) });
                }
            }
            Some(News::Watch(l)) => watch = Meet::new(l.into_iter().take(super::port::MEET).collect()),
            Some(News::Near(l)) => {
                say!("near {}", l.len());
                walked = true;
                l.iter().take(NODES).for_each(|n| port.ask(*n, &home_place, heard));
                meet = Meet::new(l);
            }
            Some(News::Note(found)) => {
                say!("note {:?}", found.as_ref().map(|f| f.0));
                (fetching, fetched) = (false, Some(Instant::now()));
                if let Some((n, note)) = found.and_then(|(n, v)| Some((n, theirs.open(&v, n)?))).filter(|(_, x)| x.say != Say::Call) {
                    if book.counts(pin, n).map_err(|_| No::Pair)? {
                        heard = n;
                        if note.say != Say::Here {
                            return Err(No::Said(note.say));
                        }
                        homes.extend(places(&note.ways));
                        say!("home at {:?}", note.ways);
                        homes = homes.split_off(homes.len().saturating_sub(3));
                        knock.extend(note.ways.iter().flat_map(|w| w.places()));
                        knock = knock.split_off(knock.len().saturating_sub(super::record::PORTS));
                        expect(&port, pin, &theirs, homes.clone(), None);
                    }
                }
            }
            Some(News::Left(good)) => {
                say!("call left {good}");
                leaving = false;
                if !good {
                    left = None;
                }
            }
            None => {
                if old >= super::home::CALL {
                    return Err(if answers == 0 { No::Lookup } else { No::Line });
                }
                if old >= wait {
                    let w = mine.word(number.max(p.sent));
                    knock.iter().for_each(|a| port.door.send(*a, &w));
                }
                // one node after the other, for the home's newer note: it may take a new port in the middle of a call
                if asked.elapsed() >= Duration::from_millis(500) {
                    asked = Instant::now();
                    if let Some(n) = watch.next().or_else(|| meet.next()) {
                        port.ask(n, &home_place, heard);
                    }
                }
            }
        }
        let Some(l) = &look else { continue };
        if !walking && (p.meet.len() < 3 || (answers < 3 && old >= Duration::from_secs(3))) {
            walking = true;
            let (l, tx) = (l.clone(), tx.clone());
            jobs.spawn(async move { drop(tx.send(News::Near(l.near(call_place).await)).await) });
        }
        // the home's note: at once, then whenever a node says there is a newer one, and every 10 s in any case
        if !fetching && fetched.map_or(true, |t| t.elapsed() >= Duration::from_secs(if rung { 1 } else { 10 })) {
            (fetching, rung) = (true, false);
            let (l, tx) = (l.clone(), tx.clone());
            jobs.spawn(async move { drop(tx.send(News::Note(l.newer(&public, heard).await)).await) });
        }
        if let Some(w) = port.way().filter(|w| !leaving && (walked || !walking) && left.as_ref().map_or(true, |o| o.ip != w.ip || (w.kept && o != w))) {
            number = book.next(pin, clock(), 0).map_err(|_| No::Pair)?;
            let b = mine.seal(&Note { say: Say::Call, ways: vec![w.clone()] }, number).map_err(|_| No::Line)?;
            (leaving, left) = (true, Some(w));
            let (l, tx, k, n) = (l.clone(), tx.clone(), mine.clone(), number);
            jobs.spawn(async move { drop(tx.send(News::Left(l.leave(&k, &b, n).await.is_ok())).await) });
        }
    }
}
