// The USB update stick: lists removable USB drives, checks a stick's layout against what the stock bootloader
// reads (docs/reports/usb-stick.md), and writes FW-NEW.bin into its root folder with our own small FAT writer,
// then reads it back. The same writer runs on disk image files in the tests and on the stick through udisks2.
//
// Hard rules: only a drive the filter in usb_drives() passes is ever opened, and it is picked again (path, model
// and size all the same) right before each step, so a swapped drive is refused. Formatting happens only when the
// page asks after its confirmation. Nothing is written outside the one volume the bootloader would read.
use serde::Serialize;
use serde_json::Value;
use std::io::{Read, Seek, SeekFrom, Write};

/// The bootloader's file, as a FAT short name: `FW-NEW.BIN` (FatFs without long names; case is ignored).
pub const NAME83: [u8; 11] = *b"FW-NEW  BIN";
const SS: u64 = 512;

// tools/make-update.py's checks, the same numbers
const APP_BASE: u32 = 0x0802_0000;
const APP_END: u32 = 0x0814_0000;
const FLASH_WORD: usize = 32;
const SP_LOW: u32 = 0x2400_0000;
const SP_HIGH: u32 = 0x2410_0000;
const BOOT_MAX: usize = 0x1E_0000;

fn u16le(b: &[u8], o: usize) -> u32 {
    u16::from_le_bytes([b[o], b[o + 1]]) as u32
}
fn u32le(b: &[u8], o: usize) -> u32 {
    u32::from_le_bytes([b[o], b[o + 1], b[o + 2], b[o + 3]])
}

/// FW-NEW.bin as tools/make-update.py makes it: the image padded with 0xFF to a whole flash word, or its refusals.
pub fn update_file(img: &[u8]) -> Result<Vec<u8>, Vec<String>> {
    if img.len() < 8 {
        return Err(vec![format!("image too short for a vector table ({} bytes)", img.len())]);
    }
    let (sp, reset) = (u32le(img, 0), u32le(img, 4));
    let mut errs = Vec::new();
    if !(SP_LOW < sp && sp < SP_HIGH) {
        errs.push(format!("stack pointer 0x{sp:08x} outside 0x{SP_LOW:08x}-0x{SP_HIGH:08x}"));
    }
    let end = APP_BASE as u64 + img.len() as u64;
    if reset & 1 == 0 {
        errs.push(format!("reset vector 0x{reset:08x} is not a Thumb address"));
    } else if !((APP_BASE as u64) <= (reset & !1) as u64 && ((reset & !1) as u64) < end) {
        errs.push(format!("reset vector 0x{reset:08x} outside the image (0x{APP_BASE:08x}-0x{end:08x})"));
    }
    let mut padded = img.to_vec();
    padded.resize(img.len() + (FLASH_WORD - img.len() % FLASH_WORD) % FLASH_WORD, 0xFF);
    let pend = APP_BASE as u64 + padded.len() as u64;
    if pend > APP_END as u64 || padded.len() > BOOT_MAX {
        errs.push(format!("image of {} bytes ends at 0x{pend:08x}, past sector 9 (0x{APP_END:08x})", padded.len()));
    }
    if errs.is_empty() { Ok(padded) } else { Err(errs) }
}

// ---- which drives are offered ----

/// A drive the page may offer. `parts` are its partitions in table order, with what lsblk read of each.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Drive {
    pub path: String,
    pub name: String,
    pub size: u64,
    pub model: String,
    pub sector: u64,
    pub fstype: String,
    pub fsver: String,
    pub pttype: String,
    pub parts: Vec<Part>,
    pub mounted: Vec<(String, String)>,
}

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Part {
    pub name: String,
    pub fstype: String,
    pub fsver: String,
}

/// The lsblk columns read (MOUNTPOINTS needs util-linux 2.37; older ones get MOUNTPOINT).
pub const LSBLK_COLS: [&str; 2] = [
    "NAME,PATH,TYPE,TRAN,RM,HOTPLUG,RO,SIZE,LOG-SEC,VENDOR,MODEL,FSTYPE,FSVER,PTTYPE,MOUNTPOINTS",
    "NAME,PATH,TYPE,TRAN,RM,HOTPLUG,RO,SIZE,LOG-SEC,VENDOR,MODEL,FSTYPE,FSVER,PTTYPE,MOUNTPOINT",
];
/// Mounts a stick may have: the desktop's own places for removable drives. A drive mounted anywhere else (/, /boot,
/// /home, swap...) is a disk the system is using and is never offered.
const STICK_MOUNTS: [&str; 3] = ["/run/media/", "/media/", "/mnt/"];

fn flag(v: &Value) -> bool {
    match v {
        Value::Bool(b) => *b,
        Value::String(s) => s.trim() == "1",
        Value::Number(n) => n.as_u64() == Some(1),
        _ => false,
    }
}
fn num(v: &Value) -> u64 {
    match v {
        Value::Number(n) => n.as_u64().unwrap_or(0),
        Value::String(s) => s.trim().parse().unwrap_or(0),
        _ => 0,
    }
}
fn text(v: &Value) -> String {
    v.as_str().unwrap_or("").trim().to_string()
}
fn mounts(d: &Value, out: &mut Vec<(String, String)>) {
    let name = text(&d["name"]);
    let mut add = |m: &Value| {
        if let Some(s) = m.as_str() {
            if !s.is_empty() { out.push((name.clone(), s.to_string())); }
        }
    };
    match &d["mountpoints"] {
        Value::Array(a) => a.iter().for_each(&mut add),
        _ => add(&d["mountpoint"]),
    }
    if let Value::Array(c) = &d["children"] {
        c.iter().for_each(|k| mounts(k, out));
    }
}
/// A kernel name safe to put in a udisks2 object path: letters and digits only.
fn plain_name(n: &str) -> bool {
    !n.is_empty() && n.bytes().all(|c| c.is_ascii_lowercase() || c.is_ascii_digit())
}

/// The drives to offer, from `lsblk -J -b -o LSBLK_COLS`: whole disks on USB, removable or hot-plugged, writable,
/// not empty, named sdX, and mounted nowhere but the removable-drive places. Everything else is left out.
pub fn usb_drives(json: &str) -> Result<Vec<Drive>, String> {
    let v: Value = serde_json::from_str(json).map_err(|e| format!("could not read lsblk's list: {e}"))?;
    let mut out = Vec::new();
    for d in v["blockdevices"].as_array().into_iter().flatten() {
        let name = text(&d["name"]);
        let path = text(&d["path"]);
        let path = if path.is_empty() { format!("/dev/{name}") } else { path };
        let mut mounted = Vec::new();
        mounts(d, &mut mounted);
        let ok = text(&d["type"]) == "disk"
            && text(&d["tran"]) == "usb"
            && (flag(&d["rm"]) || flag(&d["hotplug"]))
            && !flag(&d["ro"])
            && num(&d["size"]) > 0
            && name.starts_with("sd")
            && plain_name(&name)
            && path == format!("/dev/{name}")
            && mounted.iter().all(|(_, m)| STICK_MOUNTS.iter().any(|p| m.starts_with(p)));
        if !ok {
            continue;
        }
        let parts = d["children"]
            .as_array()
            .into_iter()
            .flatten()
            .filter(|c| text(&c["type"]) == "part" && plain_name(&text(&c["name"])))
            .map(|c| Part { name: text(&c["name"]), fstype: text(&c["fstype"]), fsver: text(&c["fsver"]) })
            .collect();
        let model = [text(&d["vendor"]), text(&d["model"])].iter().filter(|s| !s.is_empty()).cloned().collect::<Vec<_>>().join(" ");
        out.push(Drive {
            path,
            name,
            size: num(&d["size"]),
            model: if model.is_empty() { "USB drive".into() } else { model },
            sector: num(&d["log-sec"]),
            fstype: text(&d["fstype"]),
            fsver: text(&d["fsver"]),
            pttype: text(&d["pttype"]),
            parts,
            mounted,
        });
    }
    Ok(out)
}

/// What the page shows before any write: from lsblk alone (no password). The bytes are checked again after opening.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Plan {
    /// "write": the layout fits; "format": it doesn't, a format fixes it; "never": no format helps.
    pub action: String,
    pub layout: String,
    pub why: String,
}

fn fat_label(fsver: &str) -> String {
    if fsver.is_empty() { "FAT".into() } else { fsver.to_string() }
}

pub fn plan(d: &Drive) -> Plan {
    let p = |a: &str, l: String, w: &str| Plan { action: a.into(), layout: l, why: w.into() };
    if d.sector != 512 {
        return p("never", format!("{}-byte sectors", d.sector), "The radio reads only drives with 512-byte sectors. Use another stick.");
    }
    let fat = |fstype: &str, fsver: &str, whr: String| -> Plan {
        if fstype != "vfat" {
            let what = if fstype.is_empty() { "no file system".to_string() } else { fstype.to_string() };
            return p("format", format!("{what}{whr}"), "The radio reads only FAT32 or FAT16.");
        }
        if fsver == "FAT12" {
            return p("format", format!("FAT12{whr}"), "This app writes only FAT32 or FAT16.");
        }
        p("write", format!("{}{whr}", fat_label(fsver)), "")
    };
    if d.fstype == "vfat" || (d.pttype.is_empty() && d.parts.is_empty()) {
        return fat(&d.fstype, &d.fsver, ", no partition table".into());
    }
    match d.pttype.as_str() {
        "dos" => match d.parts.iter().position(|q| q.fstype == "vfat") {
            Some(i) => fat("vfat", &d.parts[i].fsver, format!(" on partition {}", i + 1)),
            None => fat(d.parts.first().map(|q| q.fstype.as_str()).unwrap_or(""), "", " on partition 1".into()),
        },
        "gpt" => p("format", "GPT partition table".into(), "The radio can't read a GPT partition table."),
        o => p("format", format!("{o} partition table"), "The radio reads only an MBR partition table or none."),
    }
}

// ---- the volume, as the bootloader finds it ----

#[derive(Debug, Clone, Copy, PartialEq, Serialize)]
pub enum Fat {
    Fat16,
    Fat32,
}

#[derive(Debug, Clone)]
pub struct Volume {
    pub start: u64,
    pub fat: Fat,
    spc: u64,
    fat_start: u64,
    fatsz: u64,
    nfats: u64,
    root_start: u64,
    root_ents: u64,
    root_clus: u32,
    data_start: u64,
    nclst: u32,
    fsinfo: u64,
}

#[derive(Debug, Clone, PartialEq)]
pub enum Problem {
    Blank,
    Gpt,
    NotFat(String),
    SectorSize(u32),
    Fat12,
    Damaged(String),
    Full(String),
    Io(String),
}

impl Problem {
    pub fn text(&self) -> String {
        match self {
            Problem::Blank => "The stick has no file system the radio can read.".into(),
            Problem::Gpt => "The stick has a GPT partition table, which the radio can't read.".into(),
            Problem::NotFat(w) => format!("The stick holds {w}; the radio reads only FAT32 or FAT16."),
            Problem::SectorSize(s) => format!("The file system uses {s}-byte sectors; the radio needs 512."),
            Problem::Fat12 => "The stick is FAT12; this app writes only FAT32 or FAT16.".into(),
            Problem::Damaged(w) => format!("The file system looks damaged: {w}."),
            Problem::Full(w) => w.clone(),
            Problem::Io(w) => format!("Could not read or write the stick: {w}."),
        }
    }
    /// A format fixes every problem but a read or write error.
    pub fn format_helps(&self) -> bool {
        !matches!(self, Problem::Io(_))
    }
}

impl From<std::io::Error> for Problem {
    fn from(e: std::io::Error) -> Self {
        Problem::Io(e.to_string())
    }
}

fn read_at<D: Read + Seek>(d: &mut D, off: u64, len: usize) -> Result<Vec<u8>, Problem> {
    let mut b = vec![0u8; len];
    d.seek(SeekFrom::Start(off))?;
    d.read_exact(&mut b)?;
    Ok(b)
}
fn write_at<D: Write + Seek>(d: &mut D, off: u64, b: &[u8]) -> Result<(), Problem> {
    d.seek(SeekFrom::Start(off))?;
    d.write_all(b)?;
    Ok(())
}

/// The stock bootloader's check_fs: 55AA, a jump, and "FAT" at 0x36 or "FAT32" at 0x52.
fn is_fat(b: &[u8]) -> bool {
    b[510] == 0x55 && b[511] == 0xAA && (b[0] == 0xE9 || (b[0] == 0xEB && b[2] == 0x90)) && (&b[0x36..0x39] == b"FAT" || &b[0x52..0x57] == b"FAT32")
}
fn foreign(b: &[u8]) -> Option<String> {
    match &b[3..11] {
        b"EXFAT   " => Some("exFAT".into()),
        b"NTFS    " => Some("NTFS".into()),
        _ => None,
    }
}

/// The volume the bootloader reads (its find_volume): sector 0 if that is a FAT boot sector, else the first of the
/// four MBR entries whose first sector is one. GPT, exFAT, NTFS and blank sticks are refused, as the radio would.
pub fn find_volume<D: Read + Seek>(d: &mut D) -> Result<Volume, Problem> {
    let s0 = read_at(d, 0, SS as usize)?;
    if s0[510] != 0x55 || s0[511] != 0xAA {
        return Err(Problem::Blank);
    }
    if is_fat(&s0) {
        return volume(&s0, 0);
    }
    if let Some(w) = foreign(&s0) {
        return Err(Problem::NotFat(w));
    }
    let ents: Vec<(u8, u64)> = (0..4).map(|i| (s0[0x1BE + 16 * i + 4], u32le(&s0, 0x1BE + 16 * i + 8) as u64)).collect();
    if ents.iter().any(|e| e.0 == 0xEE) {
        return Err(Problem::Gpt);
    }
    let mut first = None;
    for &(t, lba) in &ents {
        if t == 0 || lba == 0 {
            continue;
        }
        let b = read_at(d, lba * SS, SS as usize)?;
        if is_fat(&b) {
            return volume(&b, lba * SS);
        }
        first = first.or_else(|| foreign(&b));
    }
    Err(Problem::NotFat(first.unwrap_or_else(|| "no FAT file system".into())))
}

fn volume(b: &[u8], start: u64) -> Result<Volume, Problem> {
    let bps = u16le(b, 11);
    if bps != 512 {
        return Err(Problem::SectorSize(bps));
    }
    let spc = b[13] as u64;
    let (rsvd, nfats, root_ents) = (u16le(b, 14) as u64, b[16] as u64, u16le(b, 17) as u64);
    let total = if u16le(b, 19) != 0 { u16le(b, 19) } else { u32le(b, 32) } as u64;
    let fatsz = if u16le(b, 22) != 0 { u16le(b, 22) } else { u32le(b, 36) } as u64;
    if spc == 0 || spc & (spc - 1) != 0 || rsvd == 0 || !(1..=2).contains(&nfats) || fatsz == 0 || root_ents % 16 != 0 {
        return Err(Problem::Damaged("its boot sector has impossible values".into()));
    }
    let sys = rsvd + nfats * fatsz + root_ents * 32 / SS;
    if total <= sys {
        return Err(Problem::Damaged("it is smaller than its own tables".into()));
    }
    let nclst = (total - sys) / spc;
    let fat = if nclst <= 0xFF5 {
        return Err(Problem::Fat12);
    } else if nclst <= 0xFFF5 {
        Fat::Fat16
    } else {
        Fat::Fat32
    };
    let width = if fat == Fat::Fat32 { 4 } else { 2 };
    if fatsz * SS < (nclst + 2) * width || (fat == Fat::Fat32) != (root_ents == 0) {
        return Err(Problem::Damaged("its tables don't match its size".into()));
    }
    let fat_start = start + rsvd * SS;
    Ok(Volume {
        start,
        fat,
        spc,
        fat_start,
        fatsz,
        nfats,
        root_start: fat_start + nfats * fatsz * SS,
        root_ents,
        root_clus: if fat == Fat::Fat32 { u32le(b, 44) } else { 0 },
        data_start: start + sys * SS,
        nclst: nclst as u32,
        fsinfo: if fat == Fat::Fat32 { u16le(b, 48) as u64 } else { 0 },
    })
}

impl Volume {
    fn width(&self) -> u64 {
        if self.fat == Fat::Fat32 { 4 } else { 2 }
    }
    fn eoc(&self) -> u32 {
        if self.fat == Fat::Fat32 { 0x0FFF_FFFF } else { 0xFFFF }
    }
    fn is_end(&self, v: u32) -> bool {
        if self.fat == Fat::Fat32 { v >= 0x0FFF_FFF8 } else { v >= 0xFFF8 }
    }
    fn valid(&self, c: u32) -> bool {
        c >= 2 && c < self.nclst + 2
    }
    fn cbytes(&self) -> u64 {
        self.spc * SS
    }
    fn coff(&self, c: u32) -> u64 {
        self.data_start + (c as u64 - 2) * self.cbytes()
    }
    fn get<D: Read + Seek>(&self, d: &mut D, c: u32) -> Result<u32, Problem> {
        let b = read_at(d, self.fat_start + c as u64 * self.width(), self.width() as usize)?;
        Ok(if self.fat == Fat::Fat32 { u32le(&b, 0) & 0x0FFF_FFFF } else { u16le(&b, 0) })
    }
    /// Sets entry `c` in every copy of the FAT; FAT32 keeps the entry's top four bits.
    fn set<D: Read + Write + Seek>(&self, d: &mut D, c: u32, v: u32) -> Result<(), Problem> {
        for i in 0..self.nfats {
            let off = self.fat_start + i * self.fatsz * SS + c as u64 * self.width();
            if self.fat == Fat::Fat32 {
                let old = u32le(&read_at(d, off, 4)?, 0);
                write_at(d, off, &((old & 0xF000_0000) | (v & 0x0FFF_FFFF)).to_le_bytes())?;
            } else {
                write_at(d, off, &(v as u16).to_le_bytes())?;
            }
        }
        Ok(())
    }
    fn chain<D: Read + Seek>(&self, d: &mut D, first: u32) -> Result<Vec<u32>, Problem> {
        let mut out = Vec::new();
        let mut c = first;
        while self.valid(c) {
            if out.len() > self.nclst as usize {
                return Err(Problem::Damaged("a cluster chain loops".into()));
            }
            out.push(c);
            c = self.get(d, c)?;
        }
        if c != 0 && !self.is_end(c) && !out.is_empty() {
            return Err(Problem::Damaged("a cluster chain points outside the volume".into()));
        }
        Ok(out)
    }
    /// The byte offsets of the root folder's blocks (the FAT16 root region, or the FAT32 root cluster chain).
    fn root_blocks<D: Read + Seek>(&self, d: &mut D) -> Result<Vec<(u64, usize)>, Problem> {
        if self.fat == Fat::Fat16 {
            return Ok(vec![(self.root_start, (self.root_ents * 32) as usize)]);
        }
        Ok(self.chain(d, self.root_clus)?.into_iter().map(|c| (self.coff(c), self.cbytes() as usize)).collect())
    }
    /// The root entry named `name` (offset, first cluster, size, attributes) and the first free slot.
    #[allow(clippy::type_complexity)]
    fn lookup<D: Read + Seek>(&self, d: &mut D, name: &[u8; 11]) -> Result<(Option<(u64, u32, u32, u8)>, Option<u64>), Problem> {
        let mut free = None;
        for (off, len) in self.root_blocks(d)? {
            let blk = read_at(d, off, len)?;
            for (i, e) in blk.chunks(32).enumerate() {
                let at = off + i as u64 * 32;
                if e[0] == 0 {
                    return Ok((None, free.or(Some(at))));
                }
                if e[0] == 0xE5 {
                    free = free.or(Some(at));
                    continue;
                }
                if e[11] == 0x0F || e[11] & 0x08 != 0 || !e[..11].eq_ignore_ascii_case(name) {
                    continue;
                }
                let first = (u16le(e, 20) << 16 | u16le(e, 26)) & if self.fat == Fat::Fat32 { 0x0FFF_FFFF } else { 0xFFFF };
                return Ok((Some((at, first, u32le(e, 28), e[11])), free));
            }
        }
        Ok((None, free))
    }
}

/// `y-m-d h:m:s` in UTC as FAT's date and time words.
fn fat_time(secs: u64) -> (u16, u16) {
    let days = (secs / 86400) as i64;
    let s = secs % 86400;
    let z = days + 719_468;
    let era = z.div_euclid(146_097);
    let doe = z - era * 146_097;
    let yoe = (doe - doe / 1460 + doe / 36524 - doe / 146_096) / 365;
    let doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    let mp = (5 * doy + 2) / 153;
    let day = doy - (153 * mp + 2) / 5 + 1;
    let month = if mp < 10 { mp + 3 } else { mp - 9 };
    let year = (yoe + era * 400 + if month <= 2 { 1 } else { 0 }).clamp(1980, 2107);
    let date = ((year - 1980) << 9 | month << 5 | day) as u16;
    let time = ((s / 3600) << 11 | (s % 3600 / 60) << 5 | (s % 60) / 2) as u16;
    (date, time)
}

/// Writes `data` as FW-NEW.BIN in the volume's root folder: data first, then the cluster chain in every FAT, then the
/// folder entry, and only then frees an older file's clusters, so a stick pulled part way keeps a consistent folder.
pub fn write_file<D: Read + Write + Seek>(d: &mut D, v: &Volume, data: &[u8], now: u64) -> Result<(), Problem> {
    let (old, free) = v.lookup(d, &NAME83)?;
    if let Some((_, _, _, attr)) = old {
        if attr & 0x10 != 0 {
            return Err(Problem::Full("The stick has a folder named FW-NEW.BIN in its top folder.".into()));
        }
    }
    let slot = match (old, free) {
        (Some((at, ..)), _) => at,
        (None, Some(at)) => at,
        (None, None) => return Err(Problem::Full("The stick's top folder is full.".into())),
    };
    let n = (data.len() as u64).div_ceil(v.cbytes()) as usize;
    let mut new = Vec::with_capacity(n);
    let per = 32768usize;
    let mut base = 2u64;
    while new.len() < n && base < v.nclst as u64 + 2 {
        let cnt = per.min((v.nclst as u64 + 2 - base) as usize);
        let blk = read_at(d, v.fat_start + base * v.width(), cnt * v.width() as usize)?;
        for i in 0..cnt {
            let e = if v.fat == Fat::Fat32 { u32le(&blk, i * 4) & 0x0FFF_FFFF } else { u16le(&blk, i * 2) };
            if e == 0 && new.len() < n {
                new.push((base + i as u64) as u32);
            }
        }
        base += cnt as u64;
    }
    if new.len() < n {
        return Err(Problem::Full("The stick has too little free space for the file.".into()));
    }
    for (i, &c) in new.iter().enumerate() {
        let lo = i * v.cbytes() as usize;
        let mut blk = data[lo..data.len().min(lo + v.cbytes() as usize)].to_vec();
        blk.resize(v.cbytes() as usize, 0);
        write_at(d, v.coff(c), &blk)?;
    }
    for (i, &c) in new.iter().enumerate() {
        v.set(d, c, new.get(i + 1).copied().unwrap_or(v.eoc()))?;
    }
    let first = new.first().copied().unwrap_or(0);
    let (date, time) = fat_time(now);
    let mut e = [0u8; 32];
    e[..11].copy_from_slice(&NAME83);
    e[11] = 0x20;
    e[14..16].copy_from_slice(&time.to_le_bytes());
    e[16..18].copy_from_slice(&date.to_le_bytes());
    e[18..20].copy_from_slice(&date.to_le_bytes());
    if v.fat == Fat::Fat32 {
        e[20..22].copy_from_slice(&((first >> 16) as u16).to_le_bytes());
    }
    e[22..24].copy_from_slice(&time.to_le_bytes());
    e[24..26].copy_from_slice(&date.to_le_bytes());
    e[26..28].copy_from_slice(&(first as u16).to_le_bytes());
    e[28..32].copy_from_slice(&(data.len() as u32).to_le_bytes());
    write_at(d, slot, &e)?;
    if let Some((_, old_first, ..)) = old {
        for c in v.chain(d, old_first)? {
            v.set(d, c, 0)?;
        }
    }
    if v.fat == Fat::Fat32 && v.fsinfo != 0 {
        let at = v.start + v.fsinfo * SS;
        let fs = read_at(d, at, SS as usize)?;
        if u32le(&fs, 0) == 0x4161_5252 && u32le(&fs, 484) == 0x6141_7272 {
            write_at(d, at + 488, &[0xFF; 8])?; // free count and next free: unknown, so readers count again
        }
    }
    d.flush()?;
    Ok(())
}

/// FW-NEW.BIN read from the volume's root folder through its cluster chain, as the bootloader reads it.
pub fn read_file<D: Read + Seek>(d: &mut D, v: &Volume) -> Result<Vec<u8>, Problem> {
    let Some((_, first, size, attr)) = v.lookup(d, &NAME83)?.0 else {
        return Err(Problem::Full("FW-NEW.BIN is not on the stick.".into()));
    };
    if attr & 0x10 != 0 {
        return Err(Problem::Full("FW-NEW.BIN on the stick is a folder.".into()));
    }
    let mut out = Vec::with_capacity(size as usize);
    for c in v.chain(d, first)? {
        let want = (size as usize - out.len()).min(v.cbytes() as usize);
        if want == 0 {
            break;
        }
        out.extend(read_at(d, v.coff(c), want)?);
    }
    if out.len() != size as usize {
        return Err(Problem::Damaged("FW-NEW.BIN is shorter than its folder entry says".into()));
    }
    Ok(out)
}

/// Writes the file, then reads it back after `fresh` (on a stick: drop the cached blocks) and compares.
pub fn write_and_verify<D: Read + Write + Seek>(d: &mut D, file: &[u8], now: u64, fresh: impl Fn(&mut D) -> Result<(), Problem>) -> Result<Volume, Problem> {
    let v = find_volume(d)?;
    write_file(d, &v, file, now)?;
    fresh(d)?;
    let v = find_volume(d)?;
    if read_file(d, &v)? != file {
        return Err(Problem::Io("the file read back from the stick differs from what was written".into()));
    }
    Ok(v)
}

#[cfg(test)]
#[path = "stick_tests.rs"]
mod tests;

// ---- the stick itself (Linux: lsblk and udisks2) ----

#[cfg(target_os = "linux")]
pub mod device {
    use super::*;
    use std::collections::HashMap;
    use std::process::{Command, Stdio};
    use zbus::zvariant::{OwnedFd, Value as ZValue};

    pub fn list() -> Result<Vec<Drive>, String> {
        let mut last = String::new();
        for cols in LSBLK_COLS {
            match Command::new("lsblk").args(["-J", "-b", "-o", cols]).stdin(Stdio::null()).output() {
                Ok(o) if o.status.success() => return usb_drives(&String::from_utf8_lossy(&o.stdout)),
                Ok(o) => last = String::from_utf8_lossy(&o.stderr).trim().to_string(),
                Err(e) => last = e.to_string(),
            }
        }
        Err(format!("could not list drives: {last}"))
    }

    /// The drive again, only if it is still offered with the same path, model and size.
    pub fn pick(path: &str, model: &str, size: u64) -> Result<Drive, String> {
        list()?
            .into_iter()
            .find(|d| d.path == path && d.model == model && d.size == size)
            .ok_or_else(|| "That drive is gone or has changed. Pick it again.".into())
    }

    fn call<B, R>(name: &str, iface: &str, method: &str, body: &B) -> Result<R, String>
    where
        B: serde::Serialize + zbus::zvariant::DynamicType,
        R: for<'d> zbus::zvariant::DynamicDeserialize<'d>,
    {
        if !plain_name(name) {
            return Err("not a drive name".into());
        }
        let conn = zbus::blocking::Connection::system().map_err(|e| format!("udisks2 is not reachable: {e}"))?;
        let path = format!("/org/freedesktop/UDisks2/block_devices/{name}");
        let p = zbus::blocking::Proxy::new(&conn, "org.freedesktop.UDisks2", path.as_str(), iface).map_err(|e| e.to_string())?;
        p.call_with_flags::<_, B, R>(method, zbus::proxy::MethodFlags::AllowInteractiveAuth.into(), body)
            .map_err(|e| format!("{method} failed: {e}"))?
            .ok_or_else(|| format!("{method} gave no answer"))
    }

    fn unmount_all(d: &Drive) -> Result<(), String> {
        for (name, _) in &d.mounted {
            let opts: HashMap<&str, ZValue> = HashMap::new();
            call::<_, ()>(name, "org.freedesktop.UDisks2.Filesystem", "Unmount", &(opts,))?;
        }
        Ok(())
    }

    /// The whole drive, opened read-write through udisks2 (the desktop's own password window, at most once).
    fn open(d: &Drive) -> Result<std::fs::File, String> {
        let opts: HashMap<&str, ZValue> = HashMap::new();
        let fd: OwnedFd = call(&d.name, "org.freedesktop.UDisks2.Block", "OpenDevice", &("rw", opts))?;
        Ok(std::fs::File::from(std::os::fd::OwnedFd::from(fd)))
    }

    /// FAT on the whole drive, no partition table (udisks2 runs mkfs.vfat; FAT32 on drives over 512 MB).
    fn format(d: &Drive) -> Result<(), String> {
        let mut opts: HashMap<&str, ZValue> = HashMap::new();
        opts.insert("label", ZValue::from("OPENPMR"));
        call::<_, ()>(&d.name, "org.freedesktop.UDisks2.Block", "Format", &("vfat", opts))
    }

    /// Formats first when asked, then writes FW-NEW.BIN and reads it back from the stick, not the cache.
    pub fn make(path: &str, model: &str, size: u64, file: &[u8], do_format: bool) -> Result<String, String> {
        let d = pick(path, model, size)?;
        if plan(&d).action == "never" {
            return Err(plan(&d).why);
        }
        if do_format {
            unmount_all(&d)?;
            format(&d)?;
        }
        let d = pick(path, model, size)?;
        unmount_all(&d)?;
        let mut f = open(&d)?;
        let now = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map(|t| t.as_secs()).unwrap_or(0);
        let v = write_and_verify(&mut f, file, now, |f| {
            f.sync_all()?;
            use std::os::fd::AsRawFd;
            // SAFETY: a plain advice call on a descriptor we own; drops the clean cached blocks so the read is the stick's
            let r = unsafe { libc::posix_fadvise(f.as_raw_fd(), 0, 0, libc::POSIX_FADV_DONTNEED) };
            if r != 0 { Err(Problem::Io(format!("could not drop the cached blocks ({r})"))) } else { Ok(()) }
        })
        .map_err(|p| p.text())?;
        f.sync_all().map_err(|e| e.to_string())?;
        let kind = if v.fat == Fat::Fat32 { "FAT32" } else { "FAT16" };
        Ok(format!("FW-NEW.bin written to the {kind} volume of {} and read back the same ({} bytes).", d.model, file.len()))
    }
}
