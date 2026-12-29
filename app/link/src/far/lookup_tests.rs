use super::super::for_a_test;
use super::super::record::{Keys, Note, Say, Side};
use super::*;
use mainline::Testnet;
use std::net::{Ipv4Addr, UdpSocket};

pub(crate) fn net() -> (Testnet, Vec<SocketAddrV4>) {
    let t = Testnet::builder(12).bind_address(Ipv4Addr::LOCALHOST).build().unwrap();
    let l = t.bootstrap.iter().map(|a| a.parse::<SocketAddrV4>().unwrap()).collect();
    (t, l)
}

#[tokio::test]
async fn a_note_is_left_and_found_by_the_other_end() {
    let (_t, first) = net();
    let (a, b) = (Lookup::start(&for_a_test(), &first).await.unwrap(), Lookup::start(&for_a_test(), &first).await.unwrap());
    let k = Keys::of(&[3; 32], Side::Device);
    let n = Note { say: Say::Off, ways: vec![] };
    assert!(b.newer(&k.public(), 0).await.is_none());
    a.leave(&k, &k.seal(&n, 41).unwrap(), 41).await.unwrap();
    let (no, value) = b.newer(&k.public(), 0).await.unwrap();
    assert_eq!((no, k.open(&value, no)), (41, Some(n.clone())));
    assert!(b.newer(&k.public(), 41).await.is_none(), "no newer one");
    assert!(a.leave(&k, &k.seal(&n, 40).unwrap(), 40).await.is_err(), "an older number is refused");
    assert!(b.near(k.place()).await.len() >= 8);
    assert!(!b.known().await.is_empty());
}

/// Every kind of request, at a client and, for the proof that they are good ones, at a node that answers.
#[tokio::test]
async fn it_answers_nobody() {
    let (_t, first) = net();
    let c = settings(first.clone());
    assert_eq!((c.port, c.server_mode, c.bootstrap.unwrap()), (Some(0), false, first.clone()));
    // as the library is after a quarter of an hour in the open: a server, with our filter
    let served = Dht::new(Config { server_mode: true, ..settings(first.clone()) }).unwrap();
    let info = served.clone().as_async().info().await;
    assert!(info.server_mode());
    let us = info.local_addr().port();
    assert_ne!(us, 6881);
    let s = UdpSocket::bind("127.0.0.1:0").unwrap();
    s.set_read_timeout(Some(Duration::from_millis(300))).unwrap();
    let mut b = [0; 2048];
    let id = "aaaaaaaaaaaaaaaaaaaa";
    let all = [
        format!("d1:ad2:id20:{id}e1:q4:ping1:t4:abcd1:y1:qe"),
        format!("d1:ad2:id20:{id}6:target20:{id}e1:q9:find_node1:t4:abcd1:y1:qe"),
        format!("d1:ad2:id20:{id}9:info_hash20:{id}e1:q9:get_peers1:t4:abcd1:y1:qe"),
        String::from_utf8_lossy(&super::super::question::ask(&[b'a'; 20], &[b'a'; 20], 0, 0x61626364)).into_owned(),
    ];
    for q in &all {
        s.send_to(q.as_bytes(), first[0]).unwrap();
        assert!(s.recv_from(&mut b).is_ok(), "a node answers {q}");
        s.send_to(q.as_bytes(), ("127.0.0.1", us)).unwrap();
        assert!(s.recv_from(&mut b).is_err(), "we answered {q}");
    }
}
