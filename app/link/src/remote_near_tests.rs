// Pairing at home only (near.rs), through the server and TLS: a device on each network of `near::tests::places`, by an
// address of this computer's own that stands for it.
use super::*;
use crate::near::tests::places;

const HOME: u8 = 0;
const VPN: u8 = 1;

/// A device's line from network `place`.
fn from(s: &Server, place: u8, own: &Own) -> Result<Remote, String> {
    let k = socket2::Socket::new(socket2::Domain::IPV4, socket2::Type::STREAM, None).unwrap();
    k.bind(&SocketAddr::from(([127, 9, 0, place], 0)).into()).unwrap();
    k.connect(&s.addr().into()).unwrap();
    Remote::over(k.into(), None, own)
}
fn tries(s: &Server) -> u8 { lock(&s.sh.code).as_ref().map_or(0, |c| c.left) }
fn waiting(rig: &Rig) -> Server {
    let mut c = rig.cfg();
    c.backoff = Duration::from_secs(5);
    Server::start(rig.slot(), c).unwrap()
}

#[test]
fn with_a_code_open_only_a_device_on_the_home_network_gets_in() {
    let rig = Rig::new();
    let s = waiting(&rig);
    for (i, (what, near)) in places().into_iter().enumerate() {
        s.new_code().unwrap();
        assert!(!s.far(), "a new code starts clean");
        let own = Own::make().unwrap();
        if !near {
            // The code itself is right, and it is refused as any stranger is: in TLS, before a word of ours.
            let e = from(&s, i as u8, &own).err().unwrap_or_else(|| panic!("{what} got in"));
            assert!(e.contains("AccessDenied") || e.contains("alert"), "{what}: {e}");
            assert_eq!((tries(&s), s.far(), s.code().1), (CODE_TRIES, true, ""), "{what}: no try used, and the page says one came");
            assert!(lock(&s.sh.failed).is_empty() && lock(&s.sh.store).find(&own.pin()).is_none(), "{what}");
        }
        // The right device, by the very same code.
        let place = if near { i as u8 } else { HOME };
        let own = Own::make().unwrap();
        from(&s, place, &own).unwrap().pair(&code(&s), "a device").unwrap_or_else(|e| panic!("{what}: {e}"));
        assert!(lock(&s.sh.store).find(&own.pin()).is_some(), "{what}");
        lock(&s.sh.store).book.devices.clear(); // the list holds 16
    }
}

#[test]
fn a_paired_device_connects_from_anywhere_but_pairs_again_only_at_home() {
    let rig = Rig::new();
    let s = waiting(&rig);
    let own = paired(&s, Level::Tune).own;
    let was = lock(&s.sh.store).find(&own.pin()).unwrap().paired_s;
    rig.wall.fetch_add(100, Ordering::Relaxed);
    assert!(from(&s, VPN, &own).unwrap().hello().unwrap().ok);
    s.new_code().unwrap();
    assert!(from(&s, VPN, &own).unwrap().hello().unwrap().ok, "a code on show changes nothing for it");
    assert!(!s.far());
    let e = from(&s, VPN, &own).unwrap().pair(&code(&s), "a device").unwrap_err();
    assert!(!e.is_empty() && e != "wait", "closed without a word: {e}");
    assert_eq!((tries(&s), s.far()), (CODE_TRIES, true));
    assert!(lock(&s.sh.failed).is_empty());
    assert_eq!(lock(&s.sh.store).find(&own.pin()).unwrap().paired_s, was);
    from(&s, HOME, &own).unwrap().pair(&code(&s), "a device").unwrap();
    assert_eq!(lock(&s.sh.store).find(&own.pin()).unwrap().paired_s, was + 100);
}

#[test]
fn the_page_says_why_a_code_ran_out_unused() {
    let rig = Rig::new();
    let s = waiting(&rig);
    for (place, fate) in [(None, "old"), (Some(VPN), "far")] {
        s.new_code().unwrap();
        place.map(|p| from(&s, p, &Own::make().unwrap()).err().expect("refused"));
        rig.later(CODE_LIFE);
        assert_eq!((s.code(), s.far()), ((None, fate), false));
    }
}

/// Everything the server can be told is here: a field that is new has to be looked at, that it doesn't reach the rule.
#[test]
fn no_setting_reaches_the_rule() {
    let Config { dir: _, bind: _, wall: _, clock: _, store: _, backoff: _, idle: _ } = Rig::new().cfg();
    let src = include_str!("remote.rs");
    assert_eq!(src.matches("near::near(").count(), 1);
    assert!(src.contains("let near = crate::near::near(&tcp);\n"), "nothing beside the rule decides");
    assert_eq!((src.matches("let near").count(), src.matches("doors.near").count(), src.matches("ServerConnection::new(if near { doors.near } else { doors.far })").count()), (1, 1, 1));
    assert!(!src.contains("env::") && !src.contains("cfg!("), "a word from outside, or a kind of build, could reach the rule");
    assert_eq!(src.matches("near: ").count(), 7, "a new `near` in remote.rs has to be looked at");
    assert_eq!(include_str!("road.rs").matches("if !near::reached(&tcp) {").count(), 1);
}

/// What both ends say starts the same.
#[test]
fn both_ends_say_what_to_do() {
    let rule = "Both devices have to be on the same home network to pair.";
    assert!(crate::near::APART.starts_with(rule));
    assert!(include_str!("../../../web/remote-ui.js").contains(rule));
}
