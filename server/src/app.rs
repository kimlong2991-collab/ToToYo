//! New versions of the app itself: an APK that the admin put here, for phones that did not get the game from Google Play.
//! Every kind of the app (its package name) has its own newest version.
use crate::content::one_line;
use crate::crypt;
use crate::json::J;
use std::fs;
use std::io;
use std::path::PathBuf;

pub const LARGEST: usize = 64 << 20;

pub struct Apps {
    folder: PathBuf,
    list: J,
}

fn good_package(name: &str) -> bool {
    name.len() <= 100 && name.contains('.') && !name.contains("..") && name.starts_with(|c: char| c.is_ascii_lowercase()) && name.bytes().all(|c| c.is_ascii_alphanumeric() || c == b'_' || c == b'.')
}

fn number(data: &[u8], at: usize, bytes: usize) -> Option<usize> {
    let part = data.get(at..at.checked_add(bytes)?)?;
    usize::try_from(part.iter().rev().fold(0u64, |all, b| all << 8 | *b as u64)).ok()
}
/// A part that begins with its length, and what comes after it.
fn part(data: &[u8]) -> Option<(&[u8], &[u8])> {
    let length = number(data, 0, 4)?;
    let rest = &data[4..];
    (length <= rest.len()).then(|| rest.split_at(length))
}

/// The SHA-256 of the certificate that signed an APK. A phone takes an update only with the same one.
pub fn key_of(apk: &[u8]) -> Option<String> {
    let last = apk.len().checked_sub(22)?;
    let end = (last.saturating_sub(65_535)..=last).rev().find(|at| apk[*at..].starts_with(b"PK\x05\x06"))?;
    let directory = number(apk, end + 16, 4)?;
    if apk.get(directory.checked_sub(16)?..directory)? != b"APK Sig Block 42" {
        return None;
    }
    let size = number(apk, directory.checked_sub(24)?, 8)?;
    let mut at = directory.checked_sub(size)?;
    while at + 12 <= directory - 24 {
        let length = number(apk, at, 8)?;
        let kind = number(apk, at + 8, 4)?;
        let stop = at.checked_add(8)?.checked_add(length)?;
        let value = apk.get(at + 12..stop)?;
        if kind == 0x7109_871a || kind == 0xf053_68c0 {
            let signers = part(value)?.0;
            let signed = part(part(signers)?.0)?.0;
            let certificates = part(part(signed)?.1)?.0;
            return Some(crypt::hex(&crypt::sha256(part(certificates)?.0)));
        }
        at = stop;
    }
    None
}

/// An APK on the disk that is not in the list yet.
pub struct Fresh {
    file: PathBuf,
    sum: String,
    key: String,
    size: usize,
}
/// Checks and stores it. This takes a moment, so it needs no lock.
pub fn receive(data: &std::path::Path, apk: &[u8]) -> Result<Fresh, String> {
    if !apk.starts_with(b"PK\x03\x04") {
        return Err("This is no APK".into());
    }
    let key = key_of(apk).ok_or("This APK has no signature, so no phone would take it. Use the APK from GitHub Actions.")?;
    let sum = crypt::hex(&crypt::sha256(apk));
    let file = data.join("app").join(format!("{}.new", sum));
    fs::write(&file, apk).map_err(|e| e.to_string())?;
    Ok(Fresh { file, sum, key, size: apk.len() })
}

impl Apps {
    pub fn open(data: &std::path::Path) -> io::Result<Apps> {
        let folder = data.join("app");
        fs::create_dir_all(&folder)?;
        let list = fs::read_to_string(folder.join("apps.json")).ok().and_then(|t| J::parse(&t)).filter(|j| matches!(j, J::Obj(_))).unwrap_or_else(J::obj);
        Ok(Apps { folder, list })
    }

    fn keep(&self) -> Result<(), String> {
        let next = self.folder.join("apps.new");
        fs::write(&next, self.list.text()).and_then(|_| fs::rename(next, self.folder.join("apps.json"))).map_err(|e| e.to_string())
    }

    /// For the dashboard.
    pub fn list(&self) -> &J {
        &self.list
    }

    /// about: package, code and name out of the APK. anyway: also with another key or an older version.
    pub fn put(&mut self, about: &J, fresh: Fresh, now: i64, anyway: bool) -> Result<(), String> {
        let done = self.enter(about, &fresh, now, anyway);
        if done.is_err() {
            let _ = fs::remove_file(&fresh.file);
        }
        done
    }
    fn enter(&mut self, about: &J, fresh: &Fresh, now: i64, anyway: bool) -> Result<(), String> {
        let (package, code) = (about.str("package").to_string(), about.int("code"));
        if !good_package(&package) || !(1..=2_100_000_000).contains(&code) {
            return Err("This is no APK".into());
        }
        let old = self.list.get(&package).clone();
        if !anyway && old.has("code") {
            if old.str("key") != fresh.key {
                return Err("OTHER KEY: this APK has another signing key than the one before. Phones refuse it as an update. Players would have to delete the game and install it new.".into());
            }
            if code < old.int("code") {
                return Err(format!("OLDER: this is build {}, but build {} is here already. Phones only take newer ones.", code, old.int("code")));
            }
        }
        fs::rename(&fresh.file, self.folder.join(format!("{}.apk", fresh.sum))).map_err(|e| e.to_string())?;
        let entry = J::obj()
            .with("code", code)
            .with("name", one_line(about.str("name"), 24))
            .with("size", fresh.size as i64)
            .with("sum", &fresh.sum[..])
            .with("key", &fresh.key[..])
            .with("at", now)
            // Nobody gets it before the admin has written what is new and has pressed the button.
            .with("on", false)
            .with("must", false)
            .with("oldest", old.int("oldest"))
            .with("news", J::from(Vec::<J>::new()));
        self.list.set(&package, entry);
        self.keep()?;
        self.clean();
        Ok(())
    }

    /// Files that no entry names any more.
    fn clean(&self) {
        let used: Vec<String> = match &self.list {
            J::Obj(all) => all.iter().map(|(_, a)| format!("{}.apk", a.str("sum"))).collect(),
            _ => return,
        };
        for f in fs::read_dir(&self.folder).into_iter().flatten().flatten() {
            let name = f.file_name().to_string_lossy().into_owned();
            if name.ends_with(".apk") && !used.contains(&name) {
                let _ = fs::remove_file(f.path());
            }
        }
    }

    pub fn change(&mut self, m: &J) -> Result<(), String> {
        let package = m.str("package").to_string();
        let mut a = self.list.get(&package).clone();
        if !a.has("code") {
            return Err("There is no such app".into());
        }
        // The game has only these letters.
        let news: Vec<J> = m.list("news").iter().filter_map(|n| if let J::Str(t) = n { Some(one_line(t, 60)) } else { None }).filter(|t| !t.is_empty()).take(4).map(J::from).collect();
        if news.iter().any(|n| matches!(n, J::Str(t) if !t.bytes().all(|c| (32..127).contains(&c)))) {
            return Err("The game can only show English letters".into());
        }
        a.set("news", news);
        a.set("on", m.on("on"));
        a.set("must", m.on("must"));
        a.set("oldest", if m.on("must") { a.int("code") } else { 0 });
        self.list.set(&package, a);
        self.keep()
    }

    pub fn remove(&mut self, package: &str) -> Result<(), String> {
        if let J::Obj(all) = &mut self.list {
            all.retain(|(name, _)| name != package);
        }
        self.keep()?;
        self.clean();
        Ok(())
    }

    fn live(&self, package: &str) -> Option<&J> {
        Some(self.list.get(package)).filter(|a| a.on("on"))
    }

    /// What a phone reads, see ApkFetcher.kt.
    pub fn about(&self, package: &str) -> Option<String> {
        let a = self.live(package)?;
        let news: String = a.list("news").iter().filter_map(|n| if let J::Str(t) = n { Some(format!("news={}\n", t)) } else { None }).collect();
        Some(format!("totoyo-app=1\npackage={}\ncode={}\nname={}\nsize={}\nsum={}\noldest={}\n{}", package, a.int("code"), a.str("name"), a.int("size"), a.str("sum"), a.int("oldest"), news))
    }

    /// Changes whenever phones should look again.
    pub fn stamp(&self) -> String {
        match &self.list {
            J::Obj(all) => all.iter().filter(|(_, a)| a.on("on")).map(|(_, a)| format!("{}{}", &a.str("sum")[..8.min(a.str("sum").len())], if a.on("must") { "!" } else { "" })).collect::<Vec<_>>().join(" "),
            _ => String::new(),
        }
    }

    /// The file for SUM.apk, or for ToToYo.apk: the one to install the game for the first time.
    pub fn file(&self, name: &str) -> Option<PathBuf> {
        let sum = if name == "ToToYo.apk" {
            self.live("com.totoyo.game").or_else(|| self.live("com.totoyo.game.debug"))?.str("sum")
        } else {
            match &self.list {
                J::Obj(all) => all.iter().map(|(_, a)| a).find(|a| a.on("on") && name.strip_suffix(".apk") == Some(a.str("sum")))?.str("sum"),
                _ => return None,
            }
        };
        Some(self.folder.join(format!("{}.apk", sum)))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn long(data: &[u8]) -> Vec<u8> {
        let mut out = (data.len() as u32).to_le_bytes().to_vec();
        out.extend_from_slice(data);
        out
    }
    /// A file with a signing block like in an APK.
    fn apk(certificate: &[u8], inside: &[u8]) -> Vec<u8> {
        let signed = [long(&long(b"digest")), long(&long(certificate)), long(b"")].concat();
        let value = long(&long(&long(&signed)));
        let mut pairs = Vec::new();
        for (kind, v) in [(0x4272_6577u32, &b"padding"[..]), (0x7109_871a, &value[..])] {
            pairs.extend_from_slice(&(v.len() as u64 + 4).to_le_bytes());
            pairs.extend_from_slice(&kind.to_le_bytes());
            pairs.extend_from_slice(v);
        }
        let size = (pairs.len() as u64 + 24).to_le_bytes();
        let mut out = [&b"PK\x03\x04"[..], inside, &size, &pairs, &size, b"APK Sig Block 42"].concat();
        let directory = out.len() as u32;
        out.extend_from_slice(b"PK\x05\x06\0\0\0\0\0\0\0\0\0\0\0\0");
        out.extend_from_slice(&directory.to_le_bytes());
        out.extend_from_slice(&[0, 0]);
        out
    }

    #[test]
    fn versions() {
        let data = std::env::temp_dir().join(format!("totoyo-app-{}", std::process::id()));
        let _ = fs::remove_dir_all(&data);
        let mut a = Apps::open(&data).unwrap();
        let about = |code: i64| J::obj().with("package", "com.totoyo.game").with("code", code).with("name", "0.30.0");
        let (one, two) = (apk(b"my key", b"1"), apk(b"my key", b"2"));
        assert_eq!(key_of(&one), Some(crypt::hex(&crypt::sha256(b"my key"))));
        assert_eq!(key_of(&one[..one.len() - 5]), None);
        assert!(receive(&data, b"PK\x03\x04 no signature here at all").is_err());
        a.put(&about(5), receive(&data, &one).unwrap(), 1, false).unwrap();
        assert!(a.about("com.totoyo.game").is_none() && a.file("ToToYo.apk").is_none() && a.stamp().is_empty());
        let on = |must: bool, news: &str| J::obj().with("package", "com.totoyo.game").with("on", true).with("must", must).with("news", vec![J::from(news)]);
        assert!(a.change(&on(false, "\u{1780}")).is_err());
        a.change(&on(true, "New\nthings")).unwrap();
        let text = a.about("com.totoyo.game").unwrap();
        assert!(text.contains("code=5\n") && text.contains("oldest=5\n") && text.contains("news=New things\n"));
        let first = a.file("ToToYo.apk").unwrap();
        assert_eq!(fs::read(&first).unwrap(), one);
        assert!(a.put(&about(4), receive(&data, &two).unwrap(), 2, false).is_err());
        assert!(a.put(&about(6), receive(&data, &apk(b"other key", b"2")).unwrap(), 2, false).unwrap_err().starts_with("OTHER KEY"));
        a.put(&about(6), receive(&data, &two).unwrap(), 2, false).unwrap();
        assert!(!first.exists() && a.about("com.totoyo.game").is_none());
        // It is there after a new start as well.
        assert_eq!(Apps::open(&data).unwrap().list().get("com.totoyo.game").int("code"), 6);
        assert!(a.file("../apps.json").is_none() && !good_package("../x.y") && !good_package("a"));
        a.remove("com.totoyo.game").unwrap();
        assert_eq!(fs::read_dir(data.join("app")).unwrap().count(), 1);
        let _ = fs::remove_dir_all(&data);
    }
}
