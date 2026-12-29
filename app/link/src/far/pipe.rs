//! The link of remote.rs speaks through a TCP socket. On this road each end hands it one half of a connection inside
//! this computer, and carries the bytes between the other half and QUIC.
use quinn::{Connection, RecvStream, SendStream};
use std::io;
use std::net::{Ipv4Addr, TcpStream};
use tokio::io::{AsyncReadExt, AsyncWriteExt};
use tokio::net::{TcpListener, TcpSocket};

/// Kept small, as everything that waits in it is late.
const BUFFER: u32 = 8 * 1024;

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

/// Carries both ways until either side ends; then the line is over. What was read is passed on first.
pub async fn carry(line: &Connection, mut send: SendStream, mut recv: RecvStream, tcp: tokio::net::TcpStream) {
    let (mut r, mut w) = tcp.into_split();
    let out = async {
        let mut b = [0; 2048];
        while let Ok(n @ 1..) = r.read(&mut b).await {
            if send.write_all(&b[..n]).await.is_err() {
                return;
            }
        }
        // the link's last word is on its way: wait until the other end has it, but not for long
        let _ = send.finish();
        let _ = tokio::time::timeout(std::time::Duration::from_secs(2), send.stopped()).await;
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
        _ = &mut back => { let _ = tokio::time::timeout(std::time::Duration::from_secs(2), out).await; }
    }
    line.close(0u32.into(), b"");
}

#[cfg(test)]
#[path = "pipe_tests.rs"]
mod tests;
