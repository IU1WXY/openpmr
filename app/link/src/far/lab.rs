// The program of the sealed lab (app/link/lab/far-lab.sh): the ends of a line, each started in a network of its own. A
// test, so that no program we give anybody can open the road. FAR_LAB says what to be, FAR_DIR where the lab's files are.
use super::book::{Book, Pair, DEVICES, HOMES};
use super::device;
use super::home::{Home, Inlet};
use super::{clock, for_a_test};
use crate::remote::{Config, Own, Server};
use std::io::{Read, Write};
use std::net::SocketAddrV4;
use std::path::PathBuf;
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant};

fn echo() -> Inlet {
    Arc::new(|mut tcp, _| {
        std::thread::spawn(move || {
            let mut b = [0; 999];
            while let Ok(n @ 1..) = tcp.read(&mut b) {
                if tcp.write_all(&b[..n]).is_err() {
                    return;
                }
            }
        });
    })
}

#[test]
#[ignore = "the sealed lab's"]
fn run() {
    let dir = PathBuf::from(std::env::var("FAR_DIR").unwrap());
    let (h, d) = (dir.join("home"), dir.join("device"));
    let own = |d: &PathBuf| Own::load(Some(d)).unwrap();
    let num = |n: &str| std::env::var(n).ok().and_then(|v| v.parse::<u64>().ok()).unwrap_or(0);
    match std::env::var("FAR_LAB").unwrap().as_str() {
        // the public lookup network
        "board" => {
            // the library's nodes, as its `Testnet` has them, but each at an address of its own: of several nodes at one
            // address, away from loopback, it keeps one
            let at = |i: u8| std::net::Ipv4Addr::new(20, 0, i, 1);
            let mut l: Vec<mainline::Dht> = Vec::new();
            for i in 1..=40 {
                let mut b = mainline::Dht::builder();
                b.server_mode().bind_address(at(i)).public_ip(at(i)).port(6881);
                if i == 1 { b.no_bootstrap() } else { b.bootstrap(&[(at(1), 6881)]) };
                l.push(b.build().unwrap());
                std::thread::sleep(Duration::from_millis(30));
            }
            std::thread::sleep(Duration::from_secs(1));
            let all: Vec<String> = (1..=40).map(|i| format!("{}:6881", at(i))).collect();
            std::fs::write(dir.join("board.part"), all.join("\n")).unwrap();
            std::fs::rename(dir.join("board.part"), dir.join("board")).unwrap();
            std::thread::sleep(Duration::from_secs(600));
        }
        // paired at home, as far-road-2 will do it
        "pair" => {
            let known: Vec<SocketAddrV4> = std::fs::read_to_string(dir.join("board")).unwrap().lines().map(|l| l.parse().unwrap()).collect();
            for x in [&h, &d] {
                std::fs::create_dir_all(x).unwrap();
            }
            let p = Pair { away: true, ..Pair::new(&own(&d).pin()).unwrap() };
            for (at, name, key) in [(&h, DEVICES, own(&d).pin()), (&d, HOMES, own(&h).pin())] {
                let mut b = Book::load(at, name).unwrap();
                b.put(Pair { key, ..p.clone() }).unwrap();
                b.keep_known(known.clone()).unwrap();
            }
        }
        "home" => {
            let _h = Home::start(for_a_test(), &h, own(&h), echo()).unwrap();
            std::thread::sleep(Duration::from_secs(600));
        }
        // the program as everybody gets it: the same folder, with a device ticked, and sharing on
        "off" => {
            assert!(super::allowed().is_none());
            let _s = Server::start(Arc::new(Mutex::new(None)), Config::new(Some(h), "0.0.0.0:7171".parse().unwrap())).unwrap();
            std::thread::sleep(Duration::from_secs(20));
            println!("OFF ran");
        }
        "stray" => {
            let _ = std::net::UdpSocket::bind("0.0.0.0:0").unwrap().send_to(b"x", "36.51.100.77:9"); // the recorder drops it, and says so
        }
        "device" => {
            for i in 0..num("FAR_CALLS").max(1) {
                let began = Instant::now();
                let r = device::call(&for_a_test(), &d, &own(&h).pin(), &own(&d), Duration::from_secs(num("FAR_WAIT")));
                let took = began.elapsed().as_secs_f32();
                let mut l = match r {
                    Ok(l) => l,
                    Err(e) => {
                        println!("CALL {i} NO {e:?} after {took:.1}");
                        continue;
                    }
                };
                let t = l.tcp.as_mut().unwrap();
                t.set_read_timeout(Some(Duration::from_secs(3))).unwrap();
                let (mut back, mut worst, mut b) = (0, 0, [0; 200]);
                for _ in 0..25 {
                    let t0 = Instant::now();
                    if t.write_all(&[7; 200]).is_ok() && t.read_exact(&mut b).is_ok() {
                        back += 1;
                        worst = worst.max(t0.elapsed().as_millis());
                    }
                    std::thread::sleep(Duration::from_millis(200));
                }
                println!("CALL {i} LINE after {took:.1} s, {back} of 25 back, worst {worst} ms, at {}, clock {}", l.home, clock());
                drop(l);
                std::thread::sleep(Duration::from_secs(1));
            }
        }
        x => panic!("{x}?"),
    }
}
