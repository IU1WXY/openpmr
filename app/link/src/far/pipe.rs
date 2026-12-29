//! The link of remote.rs speaks through a TCP socket. On this road each end hands it one half of a connection inside
//! this computer, and carries the bytes between the other half and QUIC.
use quinn::{Connection, RecvStream, SendStream};
use std::io;
use std::net::{Ipv4Addr, TcpStream};
use std::sync::Mutex;
use std::time::{Duration, Instant};
use tokio::io::{AsyncReadExt, AsyncWriteExt};
use tokio::net::{TcpListener, TcpSocket};

/// Kept small, as everything that waits in it is late.
const BUFFER: u32 = 8 * 1024;

/// A line in use answers every packet: with no packet back this long after something was sent, it is broken. A new one is
/// made then, and nothing waits for QUIC's own 50 s.
pub const BROKEN: Duration = Duration::from_secs(2);

/// Both halves. The port takes one connection only, the one made here, and is shut before anything goes through it: a
/// program that got there first is dropped.
pub async fn halves() -> io::Result<(TcpStream, tokio::net::TcpStream)> {
    let door = TcpListener::bind((Ipv4Addr::LOCALHOST, 0)).await?;
    ours(door).await
}
async fn ours(door: TcpListener) -> io::Result<(TcpStream, tokio::net::TcpStream)> {
    let s = TcpSocket::new_v4()?;
    s.set_recv_buffer_size(BUFFER)?;
    s.set_send_buffer_size(BUFFER)?;
    let near = s.connect(door.local_addr()?).await?;
    let me = near.local_addr()?;
    for _ in 0..64 {
        let (far, from) = door.accept().await?;
        if from == me {
            near.set_nodelay(true)?;
            let far = far.into_std()?;
            far.set_nonblocking(false)?;
            return Ok((far, near));
        }
    }
    Err(io::Error::other("other programs keep connecting to this one"))
}

/// Carries both ways until either side ends or the line is broken; then the line is over. What was read is passed on
/// first. `quiet`: how long ago the other end was last heard.
pub async fn carry(line: &Connection, mut send: SendStream, mut recv: RecvStream, tcp: tokio::net::TcpStream, quiet: impl Fn() -> Option<Duration>) {
    let (mut r, mut w) = tcp.into_split();
    // when the first thing was sent that no packet has come after
    let owed: Mutex<Option<Instant>> = Mutex::new(None);
    let broken = async {
        loop {
            tokio::time::sleep(Duration::from_millis(100)).await;
            let mut o = super::lock(&owed);
            if let Some(t) = o.map(|t| t.elapsed()) {
                if quiet().map_or(false, |q| q < t) {
                    *o = None;
                } else if t >= BROKEN {
                    return;
                }
            }
        }
    };
    let out = async {
        let mut b = [0; 2048];
        while let Ok(n @ 1..) = r.read(&mut b).await {
            super::lock(&owed).get_or_insert_with(Instant::now);
            if send.write_all(&b[..n]).await.is_err() {
                return;
            }
        }
        // the link's last word is on its way: wait until the other end has it, but not for long
        let _ = send.finish();
        let _ = tokio::time::timeout(Duration::from_secs(2), send.stopped()).await;
    };
    let back = async {
        let mut b = [0; 2048];
        while let Ok(Some(n)) = recv.read(&mut b).await {
            if w.write_all(&b[..n]).await.is_err() {
                return;
            }
        }
        let _ = w.shutdown().await;
    };
    tokio::pin!(out, back);
    tokio::select! {
        _ = &mut out => {}
        _ = broken => { say!("broken: nothing heard for {BROKEN:?}"); }
        _ = &mut back => { let _ = tokio::time::timeout(Duration::from_secs(2), out).await; }
    }
    line.close(0u32.into(), b"");
}

#[cfg(test)]
#[path = "pipe_tests.rs"]
mod tests;
