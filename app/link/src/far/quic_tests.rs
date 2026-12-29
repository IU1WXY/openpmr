use super::super::for_a_test;
use super::super::gate::Place;
use super::super::record::{Keys, Side};
use super::*;
use rustls::quic;
use std::sync::atomic::{AtomicBool, Ordering};

/// The extensions of a ClientHello.
fn extensions(h: &[u8]) -> Vec<u16> {
    let u16_at = |i: usize| u16::from_be_bytes([h[i], h[i + 1]]) as usize;
    assert_eq!(h[0], 1, "a ClientHello");
    let mut i = 4 + 2 + 32;
    i += 1 + h[i] as usize; // session id
    i += 2 + u16_at(i); // suites
    i += 1 + h[i] as usize; // compression
    let end = i + 2 + u16_at(i);
    i += 2;
    let mut l = Vec::new();
    while i < end {
        l.push(u16_at(i) as u16);
        i += 4 + u16_at(i + 2);
    }
    l
}

#[test]
fn the_opening_message_names_nobody_and_offers_nothing_old() {
    let c = device_tls(&Own::make().unwrap(), [0; 32]).unwrap();
    for _ in 0..2 {
        let mut c = quic::ClientConnection::new(Arc::new(c.clone()), quic::Version::V1, "home".try_into().unwrap(), vec![]).unwrap();
        let mut b = Vec::new();
        c.write_hs(&mut b);
        let l = extensions(&b);
        assert!(l.contains(&43) && l.contains(&57), "TLS 1.3 and QUIC: {l:?}");
        // 0 a server's name, 16 a protocol's name, 41 a ticket, 42 early data
        assert!(![0, 16, 41, 42].iter().any(|x| l.contains(x)), "{l:?}");
        assert!(!b.windows(4).any(|w| w == b"home") && !b.windows(7).any(|w| w.eq_ignore_ascii_case(b"openpmr")));
    }
    let h = home_tls(&Own::make().unwrap(), Arc::new(|_| true)).unwrap();
    assert_eq!((h.send_tls13_tickets, h.max_early_data_size, h.alpn_protocols.len()), (0, 0, 0));
}

struct Both {
    home: Endpoint,
    door: Arc<Door>,
    hall: Arc<Door>,
    at: SocketAddr,
}
/// Two ends that let each other's packets in, so that only TLS decides.
fn both(own: &Own, may: May) -> Both {
    let ((hall, _), (door, _)) = (Door::open(&for_a_test()).unwrap(), Door::open(&for_a_test()).unwrap());
    let k = Arc::new(Keys::of(&[1; 32], Side::Home));
    let here = |a: SocketAddr| vec![Place { ip: [127, 0, 0, 1].into(), port: Some(a.port()) }];
    let at = hall.local_addr().unwrap();
    hall.expect("d", &k, here(door.local_addr().unwrap()), None);
    door.expect("h", &k, here(at), None);
    Both { home: at_home(&for_a_test(), &hall, own, may).unwrap(), door, hall, at }
}
use quinn::AsyncUdpSocket;

#[tokio::test]
async fn both_keys_are_pinned() {
    let (h, d, x) = (Own::make().unwrap(), Own::make().unwrap(), Own::make().unwrap());
    let pin = |o: &Own| -> [u8; 32] { crate::remote::unhex(&o.pin()).unwrap().try_into().unwrap() };
    let (on, listed) = (Arc::new(AtomicBool::new(true)), d.pin());
    let on2 = on.clone();
    let b = both(&h, Arc::new(move |k| on2.load(Ordering::Relaxed) && k == listed));
    let home = b.home.clone();
    let seen = tokio::spawn(async move {
        let (mut l, mut open) = (Vec::new(), Vec::new()); // a connection nobody holds is closed
        while let Some(i) = home.accept().await {
            if let Ok(c) = i.await {
                l.push((shown(&c).unwrap(), c.accept_bi().await.is_ok()));
                open.push(c);
            }
            if l.len() == 2 {
                break;
            }
        }
        (l, open)
    });
    // whether the home let this one in shows in what comes after the handshake
    let inside = |r: Result<Connection, String>| async move {
        let Ok(c) = r else { return false };
        let Ok((mut s, _r)) = c.open_bi().await else { return false };
        let _ = s.write_all(b"hello").await;
        tokio::time::timeout(Duration::from_millis(400), c.closed()).await.is_err()
    };
    let go = |own: &Own, pin| away(&for_a_test(), &b.door, own, pin).unwrap();
    let (e, c) = go(&d, pin(&h));
    let first = greet(&e, &c, b.at).await;
    assert_eq!(first.as_ref().ok().and_then(shown), Some(pin(&h)));
    assert!(inside(first).await);
    e.close(0u32.into(), b"");
    e.wait_idle().await;
    drop(e);
    let (e, c) = go(&d, pin(&x));
    assert!(greet(&e, &c, b.at).await.is_err(), "a false home at the right address");
    drop(e);
    let (e, c) = go(&x, pin(&h));
    assert!(!inside(greet(&e, &c, b.at).await).await, "a device that isn't on the list");
    drop(e);
    on.store(false, Ordering::Relaxed);
    let (e, c) = go(&d, pin(&h));
    assert!(!inside(greet(&e, &c, b.at).await).await, "cut, or its tick taken away");
    drop(e);
    on.store(true, Ordering::Relaxed);
    let (e, c) = go(&d, pin(&h));
    assert!(inside(greet(&e, &c, b.at).await).await);
    assert_eq!(seen.await.unwrap().0, [(pin(&d), true), (pin(&d), true)]);
    // the gate alone, without a word: from here on the home end is not there
    b.hall.forget("d");
    let (e, c) = go(&d, pin(&h));
    assert_eq!(greet(&e, &c, b.at).await.unwrap_err(), "no answer");
}
