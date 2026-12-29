//! What each end keeps on disk for this road: a pair's secret, whether it may be used, the numbers of its notes, and
//! where the two meet. A number is on disk before the note goes out or counts, so that a restart can't use one twice.
use crate::remote::write_private;
use serde::{Deserialize, Serialize};
use std::io;
use std::net::SocketAddrV4;
use std::path::{Path, PathBuf};

/// At home: the devices. On the device: its homes.
pub const DEVICES: &str = "remote-far.json";
pub const HOMES: &str = "remote-far-homes.json";
/// How many lookup nodes are kept, so that a later start needs nobody's name.
pub const KNOWN: usize = 200;

#[derive(Clone, PartialEq, Eq, Serialize, Deserialize)]
pub struct Pair {
    /// SHA-256 of the other end's certificate, hex: a device's `key_hash`, a home's `pin`.
    pub key: String,
    pub secret: [u8; 32],
    /// "May connect from away", ticked by the person at home. Off until then.
    #[serde(default)]
    pub away: bool,
    /// The number of the last note sent, and of the last one from the other end that counted.
    #[serde(default)]
    pub sent: i64,
    #[serde(default)]
    pub heard: i64,
    /// The lookup nodes where the two meet next, chosen by the home.
    #[serde(default)]
    pub meet: Vec<SocketAddrV4>,
    /// The other end's outside address on the last line, and when that line was last there (Unix s).
    #[serde(default)]
    pub last: Option<SocketAddrV4>,
    #[serde(default)]
    pub last_s: i64,
}
/// Never the secret in a message or a log.
impl std::fmt::Debug for Pair {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result { f.write_str("Pair") }
}
impl Pair {
    pub fn new(key: &str) -> io::Result<Pair> {
        Ok(Pair { key: key.into(), secret: super::random()?, away: false, sent: 0, heard: 0, meet: Vec::new(), last: None, last_s: 0 })
    }
}

#[derive(Default, Serialize, Deserialize)]
struct Page {
    pairs: Vec<Pair>,
    #[serde(default)]
    known: Vec<SocketAddrV4>,
}

pub struct Book {
    path: PathBuf,
    page: Page,
}

impl Book {
    /// A file that can't be read is an error, never an empty book: its numbers would start again.
    pub fn load(dir: &Path, name: &str) -> io::Result<Book> {
        let path = dir.join(name);
        let page = match std::fs::read(&path) {
            Ok(b) => serde_json::from_slice(&b).map_err(|_| io::Error::other(format!("{name} can't be read")))?,
            Err(e) if e.kind() == io::ErrorKind::NotFound => Page::default(),
            Err(e) => return Err(e),
        };
        Ok(Book { path, page })
    }
    pub fn pairs(&self) -> &[Pair] { &self.page.pairs }
    pub fn get(&self, key: &str) -> Option<&Pair> { self.page.pairs.iter().find(|p| p.key == key) }
    pub fn known(&self) -> &[SocketAddrV4] { &self.page.known }

    /// Changes the book on disk first; when that fails nothing has changed.
    fn change<T>(&mut self, f: impl FnOnce(&mut Page) -> T) -> io::Result<T> {
        let mut next = Page { pairs: self.page.pairs.clone(), known: self.page.known.clone() };
        let r = f(&mut next);
        write_private(&self.path, &serde_json::to_vec(&next).map_err(io::Error::other)?)?;
        self.page = next;
        Ok(r)
    }
    pub fn set(&mut self, key: &str, f: impl FnOnce(&mut Pair)) -> io::Result<()> {
        if self.get(key).is_none() {
            return Err(io::Error::other("no such pair"));
        }
        self.change(|p| p.pairs.iter_mut().filter(|x| x.key == key).take(1).for_each(|x| f(x)))
    }
    pub fn put(&mut self, pair: Pair) -> io::Result<()> {
        self.change(|p| {
            p.pairs.retain(|x| x.key != pair.key);
            p.pairs.push(pair);
        })
    }
    /// Forgets the pair, and its secret with it.
    pub fn remove(&mut self, key: &str) -> io::Result<()> { self.change(|p| p.pairs.retain(|x| x.key != key)) }
    pub fn keep_known(&mut self, l: impl IntoIterator<Item = SocketAddrV4>) -> io::Result<()> {
        self.change(|p| {
            let mut n: Vec<SocketAddrV4> = l.into_iter().collect();
            n.extend(&p.known);
            let mut had = std::collections::HashSet::new();
            n.retain(|a| had.insert(*a));
            n.truncate(KNOWN);
            p.known = n;
        })
    }

    /// The number of the next note: the clock's, and always above every one sent, or seen in the network under this
    /// end's own name (`seen`: a folder that came back from a backup).
    pub fn next(&mut self, key: &str, now: i64, seen: i64) -> io::Result<i64> {
        let last = self.get(key).ok_or_else(|| io::Error::other("no such pair"))?.sent.max(seen);
        let n = last.checked_add(1).ok_or_else(|| io::Error::other("no number left"))?.max(now);
        self.set(key, |p| p.sent = n)?;
        Ok(n)
    }
    /// Whether a note with this number counts: once, and only above the last.
    pub fn counts(&mut self, key: &str, number: i64) -> io::Result<bool> {
        match self.get(key) {
            Some(p) if number > p.heard => self.set(key, |p| p.heard = number).map(|_| true),
            _ => Ok(false),
        }
    }
}
