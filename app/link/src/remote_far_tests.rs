// The line from away as the rest of the program uses it (far/): the secret at the pairing, the tick, and the three presses
// that end it. Each test turns the road on for its own thread; the lookup network is the library's own, on loopback.
use super::*;
use crate::far::book::{Pair, HOMES};
use crate::far::device::{self, Line, No};
use crate::far::{lookup::tests::net, tests::Dir, ON_HERE};

struct Pairing {
    r: Remotes,
    rig: Rig,
    h: Dir,
    d: Dir,
    own: Own,
    pin: String,
    _net: mainline::Testnet,
}
fn book(d: &Dir, name: &str) -> Vec<Pair> { FarBook::load(&d.0, name).unwrap().pairs().to_vec() }

impl Pairing {
    /// A home with sharing on, and a device that has just been paired with it.
    fn new() -> Pairing {
        ON_HERE.set(true);
        let (n, known) = net();
        let (h, d) = (Dir::new(), Dir::new());
        FarBook::load(&h.0, DEVICES).unwrap().keep_known(known).unwrap();
        let own = Own::load(Some(&d.0)).unwrap();
        let mut p = Pairing { r: Remotes::default(), rig: Rig::new(), h, d, own, pin: String::new(), _net: n };
        p.share(true);
        p.pin = p.pair();
        p
    }
    fn share(&self, on: bool) {
        self.r.switch(self.rig.slot(), &self.h.0, "127.0.0.1:0".parse().unwrap(), on).unwrap();
        assert_eq!(*lock(&self.r.trouble), "");
    }
    fn pair(&self) -> String {
        self.r.code(true).unwrap();
        let s = self.r.status(&self.h.0).unwrap();
        let (pin, _) = crate::road::pair(&format!("127.0.0.1:{}", s.port), &s.code, "tablet", &self.own, &self.d.0).unwrap_or_else(|f| panic!("{}", f.why));
        pin
    }
    fn who(&self) -> String { self.own.pin() }
    fn tick(&self) -> Option<bool> { self.r.status(&self.h.0).unwrap().devices.first().and_then(|d| d.away) }
    fn call(&self) -> Result<Line, No> { device::call(&crate::far::for_a_test(), &self.d.0, &self.pin, &self.own, Duration::ZERO) }
    /// The link inside the line, past its hello.
    fn talk(&self, l: &mut Line) -> Remote {
        let mut r = Remote::over(l.tcp.take().unwrap(), Some(&self.pin), &self.own).unwrap();
        assert!(r.hello().unwrap().ok);
        r
    }
    /// A press as the app makes it: from inside a runtime, where waiting for another one is a panic.
    fn press<T>(&self, f: impl FnOnce(&Remotes, &Path) -> T) -> T {
        let rt = tokio::runtime::Builder::new_current_thread().build().unwrap();
        let t0 = Instant::now();
        let r = rt.block_on(async { f(&self.r, &self.h.0) });
        assert!(t0.elapsed() < Duration::from_secs(2), "{:?}", t0.elapsed());
        r
    }
}
/// The device's side of a line that is over.
fn is_over(mut r: Remote) -> bool {
    let t0 = Instant::now();
    while t0.elapsed() < Duration::from_secs(3) {
        if r.next(Duration::from_millis(100)).is_err() {
            return true;
        }
    }
    false
}

#[test]
fn a_pairing_hands_the_secret_and_remove_ends_everything() {
    let p = Pairing::new();
    let (a, b) = (book(&p.h, DEVICES), book(&p.d, HOMES));
    assert!(a.len() == 1 && b.len() == 1 && a[0].secret == b[0].secret && a[0].secret != [0; 32]);
    assert_eq!((a[0].key.clone(), b[0].key.clone()), (p.who(), p.pin.clone()));
    assert!(!FarBook::load(&p.d.0, HOMES).unwrap().known().is_empty(), "and nodes to start from");
    assert_eq!(p.tick(), Some(false), "off until the person at home sets it");
    p.press(|r, d| r.away(d, &p.who(), true)).unwrap();
    assert_eq!(p.tick(), Some(true));
    let mut l = p.call().unwrap();
    let r = p.talk(&mut l);
    assert!(p.r.status(&p.h.0).unwrap().devices[0].here);
    p.press(|r, d| r.remove(d, &p.who())).unwrap();
    assert!(book(&p.h, DEVICES).is_empty(), "its secret is gone when the press returns");
    assert!(is_over(r));
    drop(l);
    assert_eq!(p.call().map(|_| ()), Err(No::Said(Say::Removed)));
    assert!(p.r.away(&p.h.0, &p.who(), true).is_err(), "no tick for one that isn't on the list");
}

#[test]
fn cut_off_it_has_to_be_paired_again_at_home() {
    let p = Pairing::new();
    p.r.away(&p.h.0, &p.who(), true).unwrap();
    let mut l = p.call().unwrap();
    let r = p.talk(&mut l);
    p.press(|r, d| r.cut(d)).unwrap();
    assert!(book(&p.h, DEVICES).is_empty());
    assert!(is_over(r));
    drop(l);
    assert_eq!(p.call().map(|_| ()), Err(No::Said(Say::Cut)));
    assert_eq!(p.r.away(&p.h.0, &p.who(), true), Err("cut".into()));
    p.r.let_in(&p.h.0, &p.who()).unwrap();
    assert!(p.r.away(&p.h.0, &p.who(), true).is_err() && p.tick().is_none(), "let in again at home, and not from away");
    // paired again: another secret, and the tick is off
    let old = book(&p.d, HOMES)[0].secret;
    p.pair();
    let new = book(&p.h, DEVICES);
    assert!(new[0].secret != old && new[0].secret == book(&p.d, HOMES)[0].secret && !new[0].away);
}

#[test]
fn sharing_off_ends_the_line_and_keeps_the_tick() {
    let p = Pairing::new();
    p.r.away(&p.h.0, &p.who(), true).unwrap();
    let mut l = p.call().unwrap();
    let r = p.talk(&mut l);
    p.press(|r, d| r.switch(p.rig.slot(), d, "127.0.0.1:0".parse().unwrap(), false)).unwrap();
    assert!(is_over(r));
    drop(l);
    assert_eq!((p.tick(), book(&p.h, DEVICES).len()), (Some(true), 1));
    assert_eq!(p.call().map(|_| ()), Err(No::Said(Say::Off)));
    p.share(true);
    let mut l = p.call().expect("on again, and it calls as before");
    p.talk(&mut l);
    drop(l);
    // paired again while it may connect: the old secret opens nothing any more, and the tick is off
    let old = book(&p.h, DEVICES)[0].secret;
    p.pair();
    assert!(book(&p.h, DEVICES)[0].secret != old && p.tick() == Some(false));
    // removed while sharing is off: the file alone
    p.share(false);
    p.r.away(&p.h.0, &p.who(), true).unwrap();
    assert_eq!(p.tick(), Some(true), "the tick can be set while sharing is off");
    p.r.remove(&p.h.0, &p.who()).unwrap();
    assert!(book(&p.h, DEVICES).is_empty());
}

/// A press that could write only one of the two files: the next start puts it right before anything is opened.
#[test]
fn a_device_that_is_not_on_the_list_loses_its_secret_at_the_start() {
    let p = Pairing::new();
    p.share(false);
    FarBook::load(&p.h.0, DEVICES).unwrap().put(Pair { away: true, ..Pair::new("somebody").unwrap() }).unwrap();
    p.share(true);
    assert_eq!(book(&p.h, DEVICES).iter().map(|x| x.key.clone()).collect::<Vec<_>>(), [p.who()]);
    // and the device forgets a home's secret with the home
    crate::road::forget_home(&p.d.0, "any").unwrap();
    assert!(book(&p.d, HOMES).is_empty());
}
