// A rigctld-protocol server on 127.0.0.1, off by default, so WSJT-X, JS8Call, fldigi and loggers share the radio
// through the app with Hamlib's NET rigctl model (2) while the app keeps the radio's link. The server parses
// Hamlib's text commands and maps each onto the link (docs/protocol.md): STATE, STATE_SET, METERS, PTT and the
// settings row "Antenna tuner". The page does the link work (web/rigctl.js answers each `Op` through its own Session
// and PTT path), so PTT from a client goes through the same radio TX gate as the app's own button. Anything with no
// link mapping answers Hamlib's "not available" (RPRT -11), never a made-up value. Set-up: docs/rigctld.md.

use serde::{Deserialize, Serialize};
use std::collections::HashMap;
use std::io::{BufRead, BufReader, Read, Write};
use std::net::{Shutdown, SocketAddr, TcpListener, TcpStream};
use std::sync::atomic::{AtomicBool, AtomicU64, Ordering};
use std::sync::{mpsc, Arc, Mutex};
use std::thread::JoinHandle;
use std::time::Duration;

// Hamlib's error codes (include/hamlib/rig.h, rig_errcode_e), sent negated as "RPRT -n".
pub const EINVAL: i32 = 1;
pub const ETIMEOUT: i32 = 5;
pub const EIO: i32 = 6;
pub const EINTERNAL: i32 = 7;
pub const EPROTO: i32 = 8;
pub const ERJCTED: i32 = 9;
pub const ENAVAIL: i32 = 11;

// rmode_t bits, setting_t bits and VFO names (rig.h)
const M_AM: u64 = 1 << 0;
const M_CW: u64 = 1 << 1;
const M_USB: u64 = 1 << 2;
const M_LSB: u64 = 1 << 3;
const M_FM: u64 = 1 << 5;
const M_PKTLSB: u64 = 1 << 10;
const M_PKTUSB: u64 = 1 << 11;
const MODES: u64 = M_AM | M_CW | M_USB | M_LSB | M_FM | M_PKTLSB | M_PKTUSB;
const L_RFPOWER: u64 = 1 << 12;
const L_SWR: u64 = 1 << 28;
const L_STRENGTH: u64 = 1 << 30;
const L_RFPOWER_METER_WATTS: u64 = 1 << 39;
const F_TUNER: u64 = 1 << 30;

/// The link's modes (docs/protocol.md, Modes) by number, with Hamlib's names. 3 (CW reverse) is taken as CW.
const LINK_MODES: [(u8, &str); 7] =
    [(0, "LSB"), (1, "USB"), (2, "CW"), (4, "AM"), (5, "FM"), (6, "PKTLSB"), (7, "PKTUSB")];
/// The settings row "Antenna tuner" (firmware/settings, store id 566, on/off) as a settings-link item (0x4000 + id).
pub const TUNER_ITEM: u16 = 0x4000 + 566;
/// The radio's power steps (STATE's power step, 1.6): RFPOWER 1.0 is step 25.
const POWER_STEPS: u8 = 25;
/// METERS older than this (the app takes them at 5 Hz) count as none.
const METERS_MAX_AGE_MS: u32 = 2000;

/// What the server asks of the link. web/rigctl.js answers each through the page's Session.
#[derive(Serialize, Clone, Debug, PartialEq)]
#[serde(tag = "op", rename_all = "snake_case")]
pub enum Op {
    State,
    SetState { fields: SetFields },
    Meters,
    Ptt { on: bool },
    GetSetting { item: u16 },
    SetSetting { item: u16, value: i32 },
}

/// STATE_SET's fields; only those present are sent.
#[derive(Serialize, Clone, Debug, Default, PartialEq)]
pub struct SetFields {
    #[serde(skip_serializing_if = "Option::is_none")]
    pub rx_hz: Option<u32>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub tx_hz: Option<u32>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub mode: Option<u8>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub filter_hz: Option<u16>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub power_step: Option<u8>,
}

/// The page's answer: the fields its op fills (STATE's, METERS' with their age, PTT's, a setting's value).
#[derive(Deserialize, Clone, Debug, Default, PartialEq)]
#[serde(default)]
pub struct Answer {
    pub rx_hz: Option<u32>,
    pub tx_hz: Option<u32>,
    pub mode: Option<u8>,
    pub flags: Option<u8>,
    pub filter_hz: Option<u16>,
    pub power_step: Option<u8>,
    pub signal_dbm_x10: Option<i16>,
    pub fwd_dw: Option<u16>,
    pub swr_x100: Option<u16>,
    pub age_ms: Option<u32>,
    pub on: Option<bool>,
    pub value: Option<i32>,
}

/// Why the link could not do it.
#[derive(Deserialize, Clone, Debug, PartialEq)]
#[serde(tag = "why", rename_all = "snake_case")]
pub enum LinkErr {
    /// No radio connected.
    Link,
    /// The app doesn't have control of the radio.
    Control,
    /// No answer in time.
    Timeout,
    /// The radio answered ERROR with this code (docs/protocol.md, Errors).
    Radio { code: u8 },
    /// The radio refused the key-up (PTT_STATE's reason).
    Refused { reason: u8 },
    /// The page failed or is gone.
    Page,
}

impl LinkErr {
    /// Hamlib's code for it.
    pub fn code(&self) -> i32 {
        match self {
            LinkErr::Link => EIO,
            LinkErr::Control | LinkErr::Refused { .. } => ERJCTED,
            LinkErr::Timeout => ETIMEOUT,
            LinkErr::Page => EINTERNAL,
            LinkErr::Radio { code } => match code {
                1 | 14 | 15 => ENAVAIL, // unknown type, receive-only image, not on this link
                2 | 3 => EINVAL,        // bad length or value
                4 | 7 | 9 => ERJCTED,   // listen only, busy, TX refused
                _ => EPROTO,
            },
        }
    }
}

/// The link as the server sees it. One call, one answer; the page's Session queues them.
pub trait Link: Send + Sync {
    fn call(&self, op: Op) -> Result<Answer, LinkErr>;
}

/// STATE, as far as the server needs it.
struct State {
    rx_hz: u32,
    tx_hz: u32,
    mode: u8,
    flags: u8,
    filter_hz: u16,
    power_step: Option<u8>,
}

impl State {
    fn of(a: Answer) -> Result<State, i32> {
        match (a.rx_hz, a.tx_hz, a.mode, a.flags, a.filter_hz) {
            (Some(rx_hz), Some(tx_hz), Some(mode), Some(flags), Some(filter_hz)) => {
                Ok(State { rx_hz, tx_hz, mode, flags, filter_hz, power_step: a.power_step })
            }
            _ => Err(EPROTO),
        }
    }
    fn transmitting(&self) -> bool { self.flags & 1 != 0 }
    fn split(&self) -> bool { self.flags & 2 != 0 }
    fn vfo(&self) -> &'static str { if self.flags & 4 != 0 { "VFOB" } else { "VFOA" } }
    fn other_vfo(&self) -> &'static str { if self.flags & 4 != 0 { "VFOA" } else { "VFOB" } }
}

/// What a command gives back: labelled values (none for a set), or text sent as it is.
enum Out {
    Values(Vec<(&'static str, String)>),
    Raw(String),
}

fn set() -> Result<Out, i32> { Ok(Out::Values(Vec::new())) }
fn one(label: &'static str, v: impl ToString) -> Result<Out, i32> { Ok(Out::Values(vec![(label, v.to_string())])) }

/// rigctl's one-letter commands by their long names.
const SHORT: &[(char, &str)] = &[
    ('f', "get_freq"), ('F', "set_freq"), ('m', "get_mode"), ('M', "set_mode"), ('v', "get_vfo"), ('V', "set_vfo"),
    ('t', "get_ptt"), ('T', "set_ptt"), ('s', "get_split_vfo"), ('S', "set_split_vfo"), ('i', "get_split_freq"),
    ('I', "set_split_freq"), ('x', "get_split_mode"), ('X', "set_split_mode"), ('l', "get_level"), ('L', "set_level"),
    ('u', "get_func"), ('U', "set_func"), ('_', "get_info"), ('q', "quit"), ('Q', "quit"),
];

/// \dump_state as rigctld's protocol 1 gives it (tests/rigctl_parse.c, read by rigs/dummy/netrigctl.c).
/// The ranges are the link's u32 Hz: the radio's own limits and its TX gate decide, not Hamlib.
pub fn dump_state() -> String {
    let mut s = String::new();
    let range = format!("0.000000 4294967295.000000 0x{MODES:x} -1 -1 0x3 0x1\n");
    s += "1\n2\n0\n";
    s += &range;
    s += "0 0 0 0 0 0 0\n";
    s += &range;
    s += "0 0 0 0 0 0 0\n";
    s += &format!("0x{MODES:x} 1\n0 0\n"); // any 1 Hz step
    s += &format!("0x{MODES:x} 0\n0 0\n"); // any passband: STATE_SET's filter width
    s += "0\n0\n0\n0\n\n\n"; // max RIT, XIT, IF shift, announces; no preamp, no attenuator
    let get_level = L_RFPOWER | L_SWR | L_STRENGTH | L_RFPOWER_METER_WATTS;
    s += &format!("0x{F_TUNER:x}\n0x{F_TUNER:x}\n0x{get_level:x}\n0x{L_RFPOWER:x}\n0x0\n0x0\n");
    s += "vfo_ops=0x0\nptt_type=0x1\ntargetable_vfo=0x0\nhas_set_vfo=1\nhas_get_vfo=1\nhas_set_freq=1\n";
    s += "has_get_freq=1\nhas_set_conf=0\nhas_get_conf=0\nhas_power2mW=0\nhas_mW2power=0\nhas_get_ant=0\n";
    s += "has_set_ant=0\ntimeout=1500\nrig_model=2\n";
    s += &format!("rigctld_version=OpenPMR {}\ndone\n", env!("CARGO_PKG_VERSION"));
    s
}

/// What all clients of one server share.
struct Shared {
    link: Arc<dyn Link>,
    /// The client whose set_ptt keyed the radio, unkeyed when it goes.
    ptt: Mutex<Option<u64>>,
    clients: Mutex<HashMap<u64, TcpStream>>,
    next: AtomicU64,
    stop: AtomicBool,
}

impl Shared {
    fn state(&self) -> Result<State, i32> { State::of(self.link.call(Op::State).map_err(|e| e.code())?) }

    fn set_state(&self, fields: SetFields) -> Result<State, i32> {
        State::of(self.link.call(Op::SetState { fields }).map_err(|e| e.code())?)
    }

    /// Unkeys the radio if this client keyed it.
    fn release(&self, client: u64) {
        let mut held = self.ptt.lock().unwrap();
        if *held == Some(client) {
            *held = None;
            drop(held);
            let _ = self.link.call(Op::Ptt { on: false });
        }
    }

    /// One command line, its reply, and whether the client asked to quit.
    fn handle(&self, client: u64, line: &str) -> (String, bool) {
        let line = line.trim();
        if line.is_empty() {
            return (String::new(), false);
        }
        let (ext, body) = match line.strip_prefix('+') {
            Some(b) => (true, b.trim_start()),
            None => (false, line),
        };
        let (name, rest) = if let Some(b) = body.strip_prefix('\\') {
            let n = b.split_whitespace().next().unwrap_or("");
            (n, &b[n.len()..])
        } else {
            let c = body.chars().next().unwrap_or(' ');
            (SHORT.iter().find(|s| s.0 == c).map_or("", |s| s.1), &body[c.len_utf8()..])
        };
        if name == "quit" {
            return (String::new(), true);
        }
        let args: Vec<&str> = rest.split_whitespace().collect();
        let r = self.run(client, name, &args);
        (reply(ext, name, &args, r), false)
    }

    fn run(&self, client: u64, name: &str, args: &[&str]) -> Result<Out, i32> {
        let arg = |i: usize| args.get(i).copied().ok_or(EINVAL);
        match name {
            "chk_vfo" => Ok(Out::Raw("0\n".into())),
            // Hamlib's rig_set_mode asks this first; rigctld answers its own lock, which this server never sets.
            "get_lock_mode" => one("Locked", 0),
            "dump_state" => Ok(Out::Raw(dump_state())),
            "get_info" => one("Info", "OpenPMR"),
            "get_freq" => one("Frequency", self.state()?.rx_hz),
            "set_freq" => {
                self.set_state(SetFields { rx_hz: Some(hz(args.last().copied().ok_or(EINVAL)?)?), ..Default::default() })?;
                set()
            }
            "get_mode" => {
                let s = self.state()?;
                let m = if s.mode == 3 { "CW" } else { LINK_MODES.iter().find(|m| m.0 == s.mode).ok_or(EPROTO)?.1 };
                Ok(Out::Values(vec![("Mode", m.into()), ("Passband", s.filter_hz.to_string())]))
            }
            "set_mode" => {
                if arg(0)? == "?" {
                    return one("", LINK_MODES.map(|m| m.1).join(" "));
                }
                let want = arg(0)?;
                let mode = LINK_MODES.iter().find(|m| m.1.eq_ignore_ascii_case(want)).ok_or(ENAVAIL)?.0;
                // A width of 0 (RIG_PASSBAND_NORMAL) or -1 (RIG_PASSBAND_NOCHANGE) leaves the filter as it is.
                let width: i64 = args.get(1).map_or(Ok(0), |w| w.parse().map_err(|_| EINVAL))?;
                let filter_hz = match width {
                    -1 | 0 => None,
                    w if (1..=u16::MAX as i64).contains(&w) => Some(w as u16),
                    _ => return Err(EINVAL),
                };
                self.set_state(SetFields { mode: Some(mode), filter_hz, ..Default::default() })?;
                set()
            }
            "get_vfo" => one("VFO", self.state()?.vfo()),
            "set_vfo" => {
                let v = arg(0)?;
                if v == "?" {
                    return one("", "VFOA VFOB");
                }
                // The link reads which VFO is in use but can't change it: only that one is accepted.
                let s = self.state()?;
                if v == s.vfo() || v == "currVFO" || v == "VFO" || v == "RX" { set() } else { Err(ENAVAIL) }
            }
            "get_ptt" => one("PTT", self.state()?.transmitting() as u8),
            "set_ptt" => {
                let on = match arg(0)? { "0" => false, "1" | "2" | "3" => true, _ => return Err(EINVAL) };
                self.link.call(Op::Ptt { on }).map_err(|e| e.code())?;
                *self.ptt.lock().unwrap() = if on { Some(client) } else { None };
                set()
            }
            "get_split_vfo" => {
                let s = self.state()?;
                let tx = if s.split() { s.other_vfo() } else { "None" };
                Ok(Out::Values(vec![("Split", (s.split() as u8).to_string()), ("TX VFO", tx.into())]))
            }
            "set_split_vfo" => {
                // The link reads split but can't turn it on or off: asking for what it is already is fine.
                let want = match arg(0)? { "0" => false, "1" => true, _ => return Err(EINVAL) };
                if self.state()?.split() == want { set() } else { Err(ENAVAIL) }
            }
            "get_split_freq" => one("TX Frequency", self.state()?.tx_hz),
            "set_split_freq" => {
                let tx = hz(args.last().copied().ok_or(EINVAL)?)?;
                // The radio takes a TX frequency only in split; without it TX is RX.
                if !self.state()?.split() {
                    return Err(ENAVAIL);
                }
                self.set_state(SetFields { tx_hz: Some(tx), ..Default::default() })?;
                set()
            }
            "get_level" => self.get_level(arg(0)?),
            "set_level" => {
                let v: f64 = arg(1)?.parse().map_err(|_| EINVAL)?;
                if !arg(0)?.eq_ignore_ascii_case("RFPOWER") {
                    return Err(ENAVAIL);
                }
                if !(0.0..=1.0).contains(&v) {
                    return Err(EINVAL);
                }
                if self.state()?.power_step.is_none() {
                    return Err(ENAVAIL);
                }
                let step = ((v * POWER_STEPS as f64).round() as u8).clamp(1, POWER_STEPS);
                self.set_state(SetFields { power_step: Some(step), ..Default::default() })?;
                set()
            }
            "get_func" | "set_func" => {
                let f = arg(0)?;
                if f == "?" {
                    return one("", "TUNER");
                }
                if !f.eq_ignore_ascii_case("TUNER") {
                    return Err(ENAVAIL);
                }
                let op = if name == "get_func" {
                    Op::GetSetting { item: TUNER_ITEM }
                } else {
                    let on = match arg(1)? { "0" => 0, "1" => 1, _ => return Err(EINVAL) };
                    Op::SetSetting { item: TUNER_ITEM, value: on }
                };
                let a = self.link.call(op).map_err(|e| e.code())?;
                if name == "set_func" {
                    return set();
                }
                one("", (a.value.ok_or(EPROTO)? != 0) as u8)
            }
            _ => Err(ENAVAIL),
        }
    }

    fn get_level(&self, level: &str) -> Result<Out, i32> {
        let level = level.to_ascii_uppercase();
        if level == "?" {
            return one("", "RFPOWER STRENGTH SWR RFPOWER_METER_WATTS");
        }
        if level == "RFPOWER" {
            let step = self.state()?.power_step.ok_or(ENAVAIL)?;
            return one("", fmt_f(step as f64 / POWER_STEPS as f64));
        }
        if !matches!(level.as_str(), "STRENGTH" | "SWR" | "RFPOWER_METER_WATTS") {
            return Err(ENAVAIL);
        }
        let m = self.link.call(Op::Meters).map_err(|e| e.code())?;
        if m.age_ms.map_or(true, |a| a > METERS_MAX_AGE_MS) {
            return Err(ENAVAIL); // no meter reading coming in
        }
        match level.as_str() {
            "STRENGTH" => {
                // Hamlib's STRENGTH is dB over S9: S9 is -73 dBm below 30 MHz and -93 dBm above (IARU R.1).
                let dbm = m.signal_dbm_x10.ok_or(ENAVAIL)? as f64 / 10.0;
                let s9 = if self.state()?.rx_hz < 30_000_000 { -73.0 } else { -93.0 };
                one("", (dbm - s9).round() as i32)
            }
            "SWR" => match m.swr_x100 {
                Some(x) if x > 0 => one("", fmt_f(x as f64 / 100.0)),
                _ => Err(ENAVAIL), // none while receiving
            },
            _ => one("", fmt_f(m.fwd_dw.ok_or(ENAVAIL)? as f64 / 10.0)),
        }
    }
}

/// Hz from Hamlib's "%f" text, inside the link's u32.
fn hz(text: &str) -> Result<u32, i32> {
    let f: f64 = text.parse().map_err(|_| EINVAL)?;
    if !(0.0..=u32::MAX as f64).contains(&f) {
        return Err(EINVAL);
    }
    Ok(f.round() as u32)
}

fn fmt_f(v: f64) -> String { format!("{:.6}", v) }

/// The reply in rigctld's plain form (values one a line, or RPRT for a set or an error), or its extended form ("+").
fn reply(ext: bool, name: &str, args: &[&str], r: Result<Out, i32>) -> String {
    let mut s = String::new();
    if ext {
        s += name;
        s += ":";
        for a in args {
            s += " ";
            s += a;
        }
        s += "\n";
    }
    match r {
        Ok(Out::Raw(text)) => s += &text,
        Ok(Out::Values(v)) => {
            for (label, value) in &v {
                if ext && !label.is_empty() {
                    s += label;
                    s += ": ";
                }
                s += value;
                s += "\n";
            }
            // rigctld's table gives get_lock_mode no ARG_OUT, so its value is followed by RPRT 0, which netrigctl reads.
            if ext || v.is_empty() || name == "get_lock_mode" {
                s += "RPRT 0\n";
            }
        }
        Err(code) => s += &format!("RPRT -{code}\n"),
    }
    s
}

/// A running server: one thread taking connections on 127.0.0.1, one a client.
pub struct Server {
    addr: SocketAddr,
    shared: Arc<Shared>,
    accept: Option<JoinHandle<()>>,
}

/// The message the page shows when the server can't start.
fn start_error(port: u16, e: &std::io::Error) -> String {
    if e.kind() == std::io::ErrorKind::AddrInUse {
        format!("Port {port} on 127.0.0.1 is already in use by another program (another rigctld?): choose another port.")
    } else {
        format!("127.0.0.1:{port}: {e}")
    }
}

impl Server {
    /// Listens on 127.0.0.1:`port` (0: any free port, for tests).
    pub fn start(port: u16, link: Arc<dyn Link>) -> std::io::Result<Server> {
        let listener = TcpListener::bind(("127.0.0.1", port))?;
        let addr = listener.local_addr()?;
        let shared = Arc::new(Shared {
            link,
            ptt: Mutex::new(None),
            clients: Mutex::new(HashMap::new()),
            next: AtomicU64::new(0),
            stop: AtomicBool::new(false),
        });
        let sh = shared.clone();
        let accept = std::thread::Builder::new().name("rigctld".into()).spawn(move || {
            for conn in listener.incoming() {
                if sh.stop.load(Ordering::SeqCst) {
                    break;
                }
                let Ok(stream) = conn else { continue };
                let id = sh.next.fetch_add(1, Ordering::Relaxed) + 1;
                let Ok(keep) = stream.try_clone() else { continue };
                sh.clients.lock().unwrap().insert(id, keep);
                let c = sh.clone();
                let _ = std::thread::Builder::new()
                    .name(format!("rigctld-{id}"))
                    .spawn(move || serve(c, id, stream));
            }
        })?;
        Ok(Server { addr, shared, accept: Some(accept) })
    }

    pub fn port(&self) -> u16 { self.addr.port() }

    /// Stops taking connections, closes every client and unkeys the radio if a client had keyed it.
    pub fn stop(&mut self) {
        let Some(accept) = self.accept.take() else { return };
        self.shared.stop.store(true, Ordering::SeqCst);
        let _ = TcpStream::connect(self.addr); // wakes the accept loop
        let _ = accept.join();
        for (_, c) in self.shared.clients.lock().unwrap().drain() {
            let _ = c.shutdown(Shutdown::Both);
        }
        let held = self.shared.ptt.lock().unwrap().take();
        if held.is_some() {
            let _ = self.shared.link.call(Op::Ptt { on: false });
        }
    }
}

impl Drop for Server {
    fn drop(&mut self) { self.stop(); }
}

/// One client: a command a line until it quits or goes; then the radio is unkeyed if this client keyed it.
fn serve(shared: Arc<Shared>, id: u64, stream: TcpStream) {
    if let Ok(mut out) = stream.try_clone() {
        let mut rd = BufReader::new(stream);
        let mut line = Vec::new();
        loop {
            line.clear();
            match (&mut rd).take(4096).read_until(b'\n', &mut line) {
                Ok(0) | Err(_) => break,
                Ok(_) => {}
            }
            if line.last() != Some(&b'\n') && line.len() >= 4096 {
                break; // no line end in 4 KiB: not a rigctl client
            }
            let (text, quit) = shared.handle(id, &String::from_utf8_lossy(&line));
            if (!text.is_empty() && out.write_all(text.as_bytes()).is_err()) || quit {
                break;
            }
        }
    }
    if let Some(c) = shared.clients.lock().unwrap().remove(&id) {
        let _ = c.shutdown(Shutdown::Both);
    }
    shared.release(id);
}

/// A request to the page: its id for the reply, and the op.
#[derive(Serialize, Clone, Debug)]
pub struct Request {
    pub id: u64,
    #[serde(flatten)]
    pub op: Op,
}

/// The link through the page: each call goes out as a `Request` and waits for `reply` with its id.
pub struct PageLink {
    send: Box<dyn Fn(Request) -> bool + Send + Sync>,
    next: AtomicU64,
    waiting: Mutex<HashMap<u64, mpsc::Sender<Result<Answer, LinkErr>>>>,
    wait: Duration,
}

impl PageLink {
    pub fn new(send: Box<dyn Fn(Request) -> bool + Send + Sync>, wait: Duration) -> PageLink {
        PageLink { send, next: AtomicU64::new(0), waiting: Mutex::new(HashMap::new()), wait }
    }

    pub fn reply(&self, id: u64, r: Result<Answer, LinkErr>) {
        if let Some(tx) = self.waiting.lock().unwrap().remove(&id) {
            let _ = tx.send(r);
        }
    }
}

impl Link for PageLink {
    fn call(&self, op: Op) -> Result<Answer, LinkErr> {
        let id = self.next.fetch_add(1, Ordering::Relaxed) + 1;
        let (tx, rx) = mpsc::channel();
        self.waiting.lock().unwrap().insert(id, tx);
        if !(self.send)(Request { id, op }) {
            self.waiting.lock().unwrap().remove(&id);
            return Err(LinkErr::Page);
        }
        let r = rx.recv_timeout(self.wait);
        self.waiting.lock().unwrap().remove(&id);
        r.unwrap_or(Err(LinkErr::Timeout))
    }
}

/// The server the page turned on, if any.
#[derive(Default)]
pub struct Rigctld {
    run: Mutex<Option<(Server, Arc<PageLink>)>>,
}

/// The page's answer wait: its link request times out at 1 s and a key-up's PTT_STATE wait at 1 s.
const PAGE_WAIT: Duration = Duration::from_millis(1500);

/// Starts the server on 127.0.0.1:`port` (one already running stops first); requests go to the page on `requests`.
#[tauri::command]
pub async fn rigctld_start(
    state: tauri::State<'_, Rigctld>,
    port: u16,
    requests: tauri::ipc::Channel<Request>,
) -> Result<u16, String> {
    let old = state.run.lock().unwrap().take(); // stopped outside the lock: it may unkey through the page
    drop(old);
    let link = Arc::new(PageLink::new(Box::new(move |r| requests.send(r).is_ok()), PAGE_WAIT));
    let server = Server::start(port, link.clone()).map_err(|e| start_error(port, &e))?;
    let p = server.port();
    *state.run.lock().unwrap() = Some((server, link));
    Ok(p)
}

/// Stops the server; a client's key-up ends.
#[tauri::command]
pub async fn rigctld_stop(state: tauri::State<'_, Rigctld>) -> Result<(), String> {
    let old = state.run.lock().unwrap().take();
    drop(old);
    Ok(())
}

/// The page's answer to request `id`: `answer`, or `error` saying why not.
#[tauri::command]
pub async fn rigctld_reply(
    state: tauri::State<'_, Rigctld>,
    id: u64,
    answer: Option<Answer>,
    error: Option<LinkErr>,
) -> Result<(), String> {
    let link = state.run.lock().unwrap().as_ref().map(|r| r.1.clone());
    if let Some(link) = link {
        link.reply(id, match (answer, error) {
            (_, Some(e)) => Err(e),
            (Some(a), None) => Ok(a),
            (None, None) => Err(LinkErr::Page),
        });
    }
    Ok(())
}

#[cfg(test)]
#[path = "rigctld_tests.rs"]
mod tests;
