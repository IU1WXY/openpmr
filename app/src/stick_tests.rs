// stick.rs on disk image files made with mkfs.fat (no root, no device) and on lsblk lists shaped as util-linux 2.42
// prints them (`lsblk -J -b -o ...`), with older lsblk's "0"/"1" strings too. Checked with fsck.fat when present.
use super::*;
use std::fs::{self, File, OpenOptions};
use std::path::{Path, PathBuf};
use std::process::{Command, Stdio};

struct Img(PathBuf);
impl Drop for Img {
    fn drop(&mut self) {
        let _ = fs::remove_file(&self.0);
    }
}

fn img(tag: &str, mib: u64) -> Img {
    let p = std::env::temp_dir().join(format!("openpmr-stick-{}-{tag}.img", std::process::id()));
    File::create(&p).unwrap().set_len(mib << 20).unwrap();
    Img(p)
}
fn mkfs(p: &Path, args: &[&str]) {
    let ok = Command::new("mkfs.fat").args(args).arg(p).stdin(Stdio::null()).stdout(Stdio::null()).status().expect("mkfs.fat (dosfstools) is needed for these tests");
    assert!(ok.success(), "mkfs.fat {args:?} failed");
}
fn open(p: &Path) -> File {
    OpenOptions::new().read(true).write(true).open(p).unwrap()
}
/// fsck.fat's verdict on the image (exit 0: clean) and its file list; None when dosfstools has no fsck.fat.
fn fsck(p: &Path) -> Option<(bool, String)> {
    let o = Command::new("fsck.fat").args(["-n", "-l"]).arg(p).stdin(Stdio::null()).output().ok()?;
    Some((o.status.success(), String::from_utf8_lossy(&o.stdout).to_string()))
}
/// A firmware image the bootloader would start, `len` bytes, its body a pattern seeded by `seed`.
fn firmware(len: usize, seed: u8) -> Vec<u8> {
    let mut b: Vec<u8> = (0..len).map(|i| (i as u8).wrapping_mul(31).wrapping_add(seed)).collect();
    b[..8].copy_from_slice(&[0x00, 0x00, 0x08, 0x24, 0x01, 0x03, 0x02, 0x08]); // sp 0x24080000, reset 0x08020301
    b
}
fn used(f: &mut File, v: &Volume) -> usize {
    (2..v.nclst + 2).filter(|&c| v.get(f, c).unwrap() != 0).count()
}
fn none(_: &mut File) -> Result<(), Problem> {
    Ok(())
}

#[test]
fn update_file_pads_and_refuses_as_make_update_py() {
    let f = update_file(&firmware(300_010, 1)).unwrap();
    assert_eq!(f.len(), 300_032);
    assert!(f[300_010..].iter().all(|&b| b == 0xFF));
    let mut bad = firmware(1024, 1);
    bad[3] = 0x20; // sp 0x20080000
    assert!(update_file(&bad).unwrap_err()[0].contains("stack pointer"));
    let mut even = firmware(1024, 1);
    even[4] = 0x00;
    assert!(update_file(&even).unwrap_err()[0].contains("Thumb"));
    assert!(update_file(&firmware(0x12_0001, 1)).unwrap_err().iter().any(|e| e.contains("past sector 9")));
    assert!(update_file(&[0; 4]).is_err());
}

#[test]
fn fat32_image_gets_the_file_and_reads_back_the_same() {
    let i = img("fat32", 40);
    mkfs(&i.0, &["-F", "32", "-s", "1", "-I", "-n", "OPENPMR"]);
    let mut f = open(&i.0);
    let file = update_file(&firmware(300_010, 7)).unwrap();
    let v = write_and_verify(&mut f, &file, 1_797_811_200, none).unwrap();
    assert_eq!(v.fat, Fat::Fat32);
    assert_eq!(read_file(&mut f, &v).unwrap(), file);
    assert_eq!(used(&mut f, &v), 1 + file.len().div_ceil(512)); // the root folder's cluster and the file's
    // a second write replaces the file and frees the first one's clusters
    let file2 = update_file(&firmware(200_000, 9)).unwrap();
    write_and_verify(&mut f, &file2, 1_797_811_200, none).unwrap();
    assert_eq!(read_file(&mut f, &v).unwrap(), file2);
    assert_eq!(used(&mut f, &v), 1 + file2.len().div_ceil(512));
    drop(f);
    if let Some((clean, list)) = fsck(&i.0) {
        assert!(clean, "fsck.fat found errors:\n{list}");
        assert!(list.contains("FW-NEW.BIN"), "fsck.fat does not list the file:\n{list}");
    }
}

#[test]
fn fat16_and_a_dos_partition_get_the_file() {
    let i = img("fat16", 16);
    mkfs(&i.0, &["-F", "16", "-I"]);
    let file = update_file(&firmware(150_000, 3)).unwrap();
    assert_eq!(write_and_verify(&mut open(&i.0), &file, 0, none).unwrap().fat, Fat::Fat16);
    if let Some((clean, list)) = fsck(&i.0) {
        assert!(clean && list.contains("FW-NEW.BIN"), "{list}");
    }
    // the same volume as partition 1 of an MBR stick, starting at sector 2048
    let part = fs::read(&i.0).unwrap();
    let whole = img("mbr", 18);
    let mut w = open(&whole.0);
    let mut mbr = [0u8; 512];
    mbr[0x1BE + 4] = 0x0E;
    mbr[0x1BE + 8..0x1BE + 12].copy_from_slice(&2048u32.to_le_bytes());
    mbr[0x1BE + 12..0x1BE + 16].copy_from_slice(&((part.len() / 512) as u32).to_le_bytes());
    mbr[510] = 0x55;
    mbr[511] = 0xAA;
    write_at(&mut w, 0, &mbr).unwrap();
    write_at(&mut w, 2048 * 512, &part).unwrap();
    let v = find_volume(&mut w).unwrap();
    assert_eq!(v.start, 2048 * 512);
    assert_eq!(read_file(&mut w, &v).unwrap(), file);
    let file2 = update_file(&firmware(90_000, 5)).unwrap();
    write_and_verify(&mut w, &file2, 0, none).unwrap();
    assert_eq!(read_at(&mut w, 0, 512).unwrap(), mbr.to_vec()); // the table itself is left alone
}

#[test]
fn wrong_layouts_are_refused_and_left_untouched() {
    let file = update_file(&firmware(4096, 1)).unwrap();
    let refuse = |tag: &str, setup: &dyn Fn(&Path)| -> Problem {
        let i = img(tag, 40);
        setup(&i.0);
        let before = fs::read(&i.0).unwrap();
        let p = write_and_verify(&mut open(&i.0), &file, 0, none).unwrap_err();
        assert_eq!(fs::read(&i.0).unwrap(), before, "{tag}: a refused stick was changed");
        assert!(p.format_helps(), "{tag}: {p:?}");
        p
    };
    assert_eq!(refuse("blank", &|_| {}), Problem::Blank);
    let sector = |b: [(usize, &'static [u8]); 2]| {
        move |p: &Path| {
            let mut s = [0u8; 512];
            for (o, v) in b {
                s[o..o + v.len()].copy_from_slice(v);
            }
            s[510] = 0x55;
            s[511] = 0xAA;
            write_at(&mut open(p), 0, &s).unwrap();
        }
    };
    assert_eq!(refuse("gpt", &sector([(0x1BE + 4, &[0xEE]), (0x1BE + 8, &[1])])), Problem::Gpt);
    assert_eq!(refuse("exfat", &sector([(0, &[0xEB, 0x76, 0x90]), (3, b"EXFAT   ")])), Problem::NotFat("exFAT".into()));
    assert_eq!(refuse("ntfs", &sector([(0, &[0xEB, 0x52, 0x90]), (3, b"NTFS    ")])), Problem::NotFat("NTFS".into()));
    assert_eq!(refuse("s4096", &|p| mkfs(p, &["-S", "4096", "-I"])), Problem::SectorSize(4096));
    assert_eq!(refuse("fat12", &|p| { open(p).set_len(2 << 20).unwrap(); mkfs(p, &["-F", "12", "-I"]) }), Problem::Fat12);
}

const LSBLK: &str = r#"{"blockdevices": [
 {"name":"nvme0n1","path":"/dev/nvme0n1","type":"disk","tran":"nvme","rm":false,"hotplug":false,"ro":false,"size":1000204886016,"log-sec":512,"vendor":null,"model":"Internal SSD","fstype":null,"fsver":null,"pttype":"gpt","mountpoints":[null],
  "children":[{"name":"nvme0n1p1","path":"/dev/nvme0n1p1","type":"part","fstype":"vfat","fsver":"FAT32","mountpoints":["/boot"]},
              {"name":"nvme0n1p2","path":"/dev/nvme0n1p2","type":"part","fstype":"ext4","fsver":"1.0","mountpoints":["/"]}]},
 {"name":"sda","path":"/dev/sda","type":"disk","tran":"sata","rm":false,"hotplug":false,"ro":false,"size":500107862016,"log-sec":512,"vendor":"ATA     ","model":"Data disk","fstype":"vfat","fsver":"FAT32","pttype":null,"mountpoints":[null]},
 {"name":"sdb","path":"/dev/sdb","type":"disk","tran":"usb","rm":true,"hotplug":true,"ro":false,"size":8004304896,"log-sec":512,"vendor":"Generic ","model":"Flash Disk","fstype":null,"fsver":null,"pttype":"dos","mountpoints":[null],
  "children":[{"name":"sdb1","path":"/dev/sdb1","type":"part","fstype":"vfat","fsver":"FAT32","mountpoints":["/run/media/user/STICK"]}]},
 {"name":"sdc","path":"/dev/sdc","type":"disk","tran":"usb","rm":false,"hotplug":true,"ro":false,"size":256060514304,"log-sec":512,"vendor":"Samsung ","model":"Portable SSD","fstype":null,"fsver":null,"pttype":"gpt","mountpoints":[null],
  "children":[{"name":"sdc1","path":"/dev/sdc1","type":"part","fstype":"ext4","fsver":"1.0","mountpoints":["/"]}]},
 {"name":"sdd","path":"/dev/sdd","type":"disk","tran":"usb","rm":true,"hotplug":true,"ro":false,"size":64023257088,"log-sec":512,"vendor":"SanDisk ","model":"Ultra","fstype":null,"fsver":null,"pttype":"dos","mountpoints":[null],
  "children":[{"name":"sdd1","path":"/dev/sdd1","type":"part","fstype":"exfat","fsver":"1.0","mountpoints":[null]}]},
 {"name":"sde","path":"/dev/sde","type":"disk","tran":"usb","rm":true,"hotplug":true,"ro":false,"size":0,"log-sec":512,"vendor":"Generic ","model":"SD Reader","fstype":null,"fsver":null,"pttype":null,"mountpoints":[null]},
 {"name":"sdf","path":"/dev/sdf","type":"disk","tran":"usb","rm":true,"hotplug":true,"ro":true,"size":4004304896,"log-sec":512,"vendor":"Kingston","model":"Locked","fstype":"vfat","fsver":"FAT32","pttype":null,"mountpoints":[null]},
 {"name":"sdg","path":"/dev/sdg","type":"disk","tran":"usb","rm":true,"hotplug":true,"ro":false,"size":4004304896,"log-sec":512,"vendor":"Generic ","model":"Home disk","fstype":"ext4","fsver":"1.0","pttype":null,"mountpoints":["/home"]},
 {"name":"sdh","path":"/dev/sdh","type":"disk","tran":"usb","rm":true,"hotplug":true,"ro":false,"size":2000398934016,"log-sec":4096,"vendor":"WD      ","model":"Big disk","fstype":null,"fsver":null,"pttype":"gpt","mountpoints":[null],"children":[]},
 {"name":"sr0","path":"/dev/sr0","type":"rom","tran":"usb","rm":true,"hotplug":true,"ro":false,"size":1073741312,"log-sec":2048,"vendor":"HL-DT-ST","model":"DVD","fstype":null,"fsver":null,"pttype":null,"mountpoints":[null]},
 {"name":"mmcblk0","path":"/dev/mmcblk0","type":"disk","tran":null,"rm":true,"hotplug":false,"ro":false,"size":31914983424,"log-sec":512,"vendor":null,"model":null,"fstype":"vfat","fsver":"FAT32","pttype":null,"mountpoints":[null]},
 {"name":"loop0","path":"/dev/loop0","type":"loop","tran":null,"rm":false,"hotplug":false,"ro":false,"size":104857600,"log-sec":512,"vendor":null,"model":null,"fstype":"vfat","fsver":"FAT32","pttype":null,"mountpoints":[null]},
 {"name":"zram0","path":"/dev/zram0","type":"disk","tran":null,"rm":false,"hotplug":false,"ro":false,"size":8589934592,"log-sec":4096,"vendor":null,"model":null,"fstype":"swap","fsver":"1","pttype":null,"mountpoints":["[SWAP]"]}
]}"#;

#[test]
fn only_removable_usb_drives_not_in_system_use_are_listed() {
    let d = usb_drives(LSBLK).unwrap();
    let names: Vec<&str> = d.iter().map(|x| x.name.as_str()).collect();
    assert_eq!(names, ["sdb", "sdd", "sdh"]); // never nvme0n1, sda, sdc (/ on it), sde (empty), sdf (read-only), sdg (/home), sr0, mmcblk0, loop0, zram0
    assert_eq!(d[0].model, "Generic Flash Disk");
    assert_eq!(d[0].mounted, vec![("sdb1".to_string(), "/run/media/user/STICK".to_string())]);
    assert_eq!(plan(&d[0]), Plan { action: "write".into(), layout: "FAT32 on partition 1".into(), why: "".into() });
    assert_eq!(plan(&d[1]).action, "format");
    assert_eq!(plan(&d[1]).layout, "exfat on partition 1");
    assert_eq!(plan(&d[2]).action, "never");
    // older lsblk: "0"/"1" strings, numbers as text, one MOUNTPOINT
    let old = r#"{"blockdevices":[
      {"name":"sdb","type":"disk","tran":"usb","rm":"1","hotplug":"1","ro":"0","size":"1006632960","log-sec":"512","vendor":"","model":"","fstype":"vfat","fsver":"FAT32","pttype":"","mountpoint":null},
      {"name":"sdc","type":"disk","tran":"usb","rm":"0","hotplug":"0","ro":"0","size":"1006632960","log-sec":"512","model":"Fixed","fstype":"vfat","mountpoint":null},
      {"name":"sdd","type":"disk","tran":"usb","rm":"1","hotplug":"1","ro":"0","size":"1006632960","log-sec":"512","model":"Root","mountpoint":"/"}]}"#;
    let d = usb_drives(old).unwrap();
    assert_eq!(d.len(), 1);
    assert_eq!((d[0].path.as_str(), d[0].model.as_str(), d[0].size), ("/dev/sdb", "USB drive", 1_006_632_960));
    assert_eq!(plan(&d[0]).layout, "FAT32, no partition table");
    assert!(usb_drives("not json").is_err());
}

#[test]
fn plans_follow_the_bootloader() {
    let base = usb_drives(LSBLK).unwrap().remove(0);
    let with = |pt: &str, parts: &[(&str, &str)]| {
        let mut d = base.clone();
        d.pttype = pt.into();
        d.parts = parts.iter().map(|(t, v)| Part { name: "sdb1".into(), fstype: (*t).into(), fsver: (*v).into() }).collect();
        plan(&d)
    };
    assert_eq!(with("dos", &[("exfat", ""), ("vfat", "FAT16")]).layout, "FAT16 on partition 2");
    assert_eq!(with("dos", &[("vfat", "FAT12")]).action, "format");
    assert_eq!(with("gpt", &[("vfat", "FAT32")]).action, "format");
    assert_eq!(with("", &[]).layout, "no file system, no partition table");
}

#[test]
fn fat_dates_are_utc_calendar_days() {
    let (date, time) = fat_time(1_797_811_200 + 13 * 3600 + 5 * 60 + 9); // 2026-12-21 13:05:09 UTC
    assert_eq!(((date >> 9) + 1980, (date >> 5) & 15, date & 31), (2026, 12, 21));
    assert_eq!((time >> 11, (time >> 5) & 63, (time & 31) * 2), (13, 5, 8));
}
