// Both ends in this process, over a lookup network of the library's own on loopback, with the real link inside.
use super::super::book::{Pair, HOMES};
use super::super::device::{self, No};
use super::super::for_a_test;
use super::super::lookup::tests::net;
use super::super::tests::Dir;
use super::*;
use crate::remote::{Config, PairStore, Paired, Remote, Server};
use std::io::{Read, Write};

struct Two {
    home: Option<Home>,
    h: Dir,
    d: Dir,
    own: Own,
    pin: String,
    inlet: Inlet,
    _net: mainline::Testnet,
}

/// A home and a paired device that know the lookup network and not each other's address.
fn two(inlet: Inlet, away: bool) -> Two {
    let (n, known) = net();
    let (h, d) = (Dir::new(), Dir::new());
    let (home, own) = (Own::load(Some(&h.0)).unwrap(), Own::make().unwrap());
    let mut p = Pair::new(&own.pin()).unwrap();
    p.away = away;
    let mut b = Book::load(&h.0, DEVICES).unwrap();
    b.put(p.clone()).unwrap();
    b.keep_known(known.clone()).unwrap();
    let mut b = Book::load(&d.0, HOMES).unwrap();
    b.put(Pair { key: home.pin(), ..p }).unwrap();
    b.keep_known(known).unwrap();
    let pin = home.pin();
    Two { home: Some(Home::start(for_a_test(), &h.0, home, inlet.clone()).unwrap()), inlet, h, d, own, pin, _net: n }
}
impl Two {
    fn call(&self) -> Result<device::Line, No> { device::call(&for_a_test(), &self.d.0, &self.pin, &self.own, Duration::ZERO) }
    fn pair(&self) -> Pair { Book::load(&self.d.0, HOMES).unwrap().get(&self.pin).unwrap().clone() }
}
fn echo() -> Inlet {
    Arc::new(|mut tcp, _| {
        std::thread::spawn(move || {
            let mut b = [0; 99];
            while let Ok(n @ 1..) = tcp.read(&mut b) {
                if tcp.write_all(&b[..n]).is_err() {
                    return;
                }
            }
        });
    })
}
fn says(l: &mut device::Line, w: &[u8]) -> bool {
    let t = l.tcp.as_mut().unwrap();
    t.set_read_timeout(Some(Duration::from_secs(5))).unwrap();
    let mut b = vec![0; w.len()];
    t.write_all(w).is_ok() && t.read_exact(&mut b).is_ok() && b == w
}

#[test]
fn a_call_a_line_and_a_removal() {
    let mut t = two(echo(), true);
    let mut l = t.call().unwrap();
    assert!(says(&mut l, b"hello"));
    std::thread::sleep(Duration::from_millis(500));
    drop(l);
    let p = t.pair();
    assert!(p.meet.len() >= 3 && p.last.is_some(), "the home told where to meet: {}", p.meet.len());
    let mut l = t.call().unwrap(); // the second time, with what is known
    assert!(says(&mut l, b"again"));
    let h = t.home.as_ref().unwrap();
    h.end(&t.own.pin(), Say::Removed).unwrap();
    assert!(!says(&mut l, b"after"), "the line is over when the press returns");
    let b = std::fs::read_to_string(t.h.0.join(DEVICES)).unwrap();
    assert!(!b.contains("secret"), "and the secret is gone");
    drop(l);
    assert_eq!(t.call().map(|_| ()), Err(No::Said(Say::Removed)), "its last word");
    t.home.take().unwrap().stop(None);
    assert!(t.home.is_none());
}

#[test]
fn without_the_tick_nothing_answers() {
    let t = two(echo(), false);
    assert_eq!(lock(&t.home.as_ref().unwrap().pairs).len(), 0);
    let began = Instant::now();
    assert_eq!(t.call().map(|_| ()), Err(No::Line));
    assert!(began.elapsed() >= CALL);
}

/// The link of remote.rs inside the line: a listed device says hello, and can't be paired here.
#[test]
fn the_link_runs_inside_and_pairs_nobody() {
    let h = Dir::new();
    let mut store = PairStore::load(None).unwrap();
    let own = Own::make().unwrap();
    store.add(Paired { key_hash: own.pin(), name: "tablet".into(), level: crate::hub::Level::Listen, paired_s: 1, seen_s: 0, cut: false }).unwrap();
    let cfg = Config { store: Some(Arc::new(Mutex::new(store))), ..Config::new(Some(h.0.clone()), "127.0.0.1:0".parse().unwrap()) };
    let s = Server::start(Arc::new(Mutex::new(None)), cfg).unwrap();
    s.new_code().unwrap();
    let code = s.code().0.unwrap().0;
    let inlet = s.from_away();
    let rt = tokio::runtime::Builder::new_current_thread().enable_all().build().unwrap();
    // one half to the home's link, as home.rs does it, the other to a plain copy in place of QUIC
    let line = |shown: &Own| -> TcpStream {
        let (link, tcp) = rt.block_on(pipe::halves()).unwrap();
        inlet(link, crate::remote::unhex(&shown.pin()).unwrap().try_into().unwrap());
        let tcp = tcp.into_std().unwrap();
        tcp.set_nonblocking(false).unwrap();
        tcp
    };
    let mut r = Remote::over(line(&own), Some(&s.pin()), &own).unwrap();
    assert_eq!(r.hello().unwrap().why, "no radio", "known, and only the radio is missing");
    let mut r = Remote::over(line(&own), Some(&s.pin()), &own).unwrap();
    assert!(r.pair(&code, "x").is_err(), "pairing with the right code");
    let x = Own::make().unwrap();
    assert!(Remote::over(line(&own), None, &x).and_then(|mut r| r.pair(&code, "x")).is_err(), "a stranger's key with the right code");
    // the inner key must be the outer one, also when both are on the list
    let two = Own::make().unwrap();
    assert!(Remote::over(line(&two), Some(&s.pin()), &own).and_then(|mut r| r.hello()).is_err());
    assert_eq!(s.code().0.unwrap().0, code, "none of it used up a try");
}

/// A lookup node of the test's own, asked first of all: it learns the home's port, as every node does.
fn node(t: &mut Two, answers: impl Fn(&[u8]) -> Option<Vec<u8>> + Send + 'static) -> Arc<Mutex<Vec<(SocketAddrV4, Instant)>>> {
    let s = std::net::UdpSocket::bind("127.0.0.1:0").unwrap();
    let SocketAddr::V4(at) = s.local_addr().unwrap() else { unreachable!() };
    let asked: Arc<Mutex<Vec<(SocketAddrV4, Instant)>>> = Arc::default();
    let l = asked.clone();
    std::thread::spawn(move || {
        let mut b = [0; 2000];
        while let Ok((n, SocketAddr::V4(from))) = s.recv_from(&mut b) {
            lock(&l).push((from, Instant::now()));
            if let Some(a) = answers(&b[..n]) {
                let _ = s.send_to(&a, from);
            }
        }
    });
    t.home.take().unwrap().stop(None);
    let mut b = Book::load(&t.h.0, DEVICES).unwrap();
    let meet: Vec<SocketAddrV4> = std::iter::once(at).chain(b.known().iter().copied().take(3)).collect();
    b.set(&t.own.pin(), |p| p.meet = meet).unwrap();
    t.home = Some(Home::start(for_a_test(), &t.h.0, Own::load(Some(&t.h.0)).unwrap(), t.inlet.clone()).unwrap());
    asked
}

#[test]
fn a_node_that_rings_for_nothing_is_asked_no_more() {
    let mut t = two(echo(), true);
    // "there is a newer note", with a signature that nobody here checks, to every question
    let asked = node(&mut t, |q| {
        let no = q.windows(5).position(|w| w == b"1:t4:")? + 5;
        let mut a = b"d1:rd2:id20:aaaaaaaaaaaaaaaaaaaa3:seqi9000000000000e3:sig64:".to_vec();
        a.extend([1; 64]);
        a.extend(b"e1:t4:");
        a.extend(q.get(no..no + 4)?);
        a.extend(b"1:y1:re");
        Some(a)
    });
    // each of four is asked every 13 s: the second alarm by then, and nothing in the two rounds after it
    std::thread::sleep(Duration::from_secs(16));
    let n = lock(&asked).len();
    assert!((2..=4).contains(&n), "{n} questions");
    std::thread::sleep(Duration::from_secs(28));
    assert_eq!(lock(&asked).len(), n, "out after two false alarms");
}

#[test]
fn a_call_gets_through_a_flood() {
    use std::sync::atomic::{AtomicBool, AtomicU64, Ordering::Relaxed};
    let mut t = two(echo(), true);
    let asked = node(&mut t, |_| None);
    while lock(&asked).is_empty() {
        std::thread::sleep(Duration::from_millis(10));
    }
    let port = lock(&asked)[0].0;
    let (stop, sent) = (Arc::new(AtomicBool::new(false)), Arc::new(AtomicU64::new(0)));
    let (s2, n2) = (stop.clone(), sent.clone());
    let flood = std::thread::spawn(move || {
        let s = std::net::UdpSocket::bind("127.0.0.1:0").unwrap();
        let mut dice = super::super::far_tests_dice(5);
        while !s2.load(Relaxed) {
            for i in 0..200u32 {
                let mut b = dice.bytes(40 + i as usize * 6);
                b[0] = [0xc3, 0x45, b'd', b[0]][i as usize % 4];
                n2.fetch_add(u64::from(s.send_to(&b, port).is_ok()), Relaxed);
            }
            std::thread::sleep(Duration::from_millis(10));
        }
    });
    let mut l = t.call().expect("a line in the flood");
    let at_line = sent.load(Relaxed);
    let t0 = Instant::now();
    assert!((0..100).all(|_| says(&mut l, b"through")));
    let took = t0.elapsed();
    stop.store(true, Relaxed);
    flood.join().unwrap();
    println!("{at_line} packets of the flood before the line, {} in all, 100 echoes in {took:?}", sent.load(Relaxed));
    assert!(at_line > 5_000 && took < Duration::from_secs(10), "{at_line}, {took:?}");
    let SocketAddr::V4(h) = l.home else { unreachable!() };
    assert_eq!(h, port, "the flooded port itself has the line");
}
