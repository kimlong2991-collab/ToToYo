//! Skins, maps and pictures that the app downloads. The admin edits a folder and publishes it as a new update.
use crate::crypt;
use std::cell::RefCell;
use std::collections::{BTreeMap, HashMap, HashSet};
use std::fs;
use std::io;
use std::path::{Path, PathBuf};
use std::time::SystemTime;

pub const FIRST_REVISION: i64 = 100_000; // always newer than the updates that once came from GitHub

/// The app does not start without these files. The same names are in needed.txt of the app.
pub const NEEDED: [&str; 12] = ["textures.bin", "sounds.bin", "characters/angkor.glb", "characters/female.glb", "characters/mage.glb", "models/haunted.glb", "characters/male_head.glb", "models/turtle.glb", "models/ship.glb", "pictures/ranks.png", "pictures/home.png", "lobby/clear.png"];

pub struct Content {
    pub folder: PathBuf,
    published: PathBuf,
    /// Checksums of files that did not change since: size, time, sum.
    sums: RefCell<HashMap<PathBuf, (u64, SystemTime, String)>>,
    /// Which files are on Cloudflare too. cloudflare.py writes it after it has checked them.
    cloud_file: Option<PathBuf>,
    cloud: RefCell<Cloud>,
}

#[derive(Default, Clone)]
pub struct Cloud {
    read: Option<SystemTime>,
    pub url: String,
    pub error: String,
    pub files: HashSet<String>,
}
impl Cloud {
    fn parse(text: &str) -> Cloud {
        let mut c = Cloud::default();
        for line in text.lines() {
            match line.split_once('=') {
                Some(("url", v)) if v.starts_with("https://") && v.bytes().all(|b| b.is_ascii_alphanumeric() || b":/.-".contains(&b)) => c.url = v.to_string(),
                Some(("error", v)) => c.error = one_line(v, 200),
                Some(("file", v)) if v.len() == 64 && v.bytes().all(|b| b.is_ascii_hexdigit()) => {
                    c.files.insert(v.to_string());
                }
                _ => {}
            }
        }
        c
    }
}

pub struct Entry {
    pub file: String,
    pub kind: String,
    pub fields: Vec<(String, String)>,
}
impl Entry {
    pub fn get(&self, key: &str) -> &str {
        self.fields.iter().find(|(k, _)| k == key).map_or("", |(_, v)| v)
    }
}

pub fn good_name(name: &str) -> bool {
    !name.is_empty()
        && name.len() <= 80
        && !name.contains("..")
        && !name.contains("//")
        && !name.starts_with('/')
        && !name.starts_with('.')
        && !name.contains("/.")
        && !name.ends_with('/')
        && name.bytes().all(|c| c.is_ascii_lowercase() || c.is_ascii_digit() || matches!(c, b'_' | b'-' | b'.' | b'/'))
}

pub fn parse_catalog(file: &str, text: &str) -> Vec<Entry> {
    let mut out: Vec<Entry> = Vec::new();
    for line in text.lines() {
        let line = line.trim_end();
        if line.is_empty() || line.starts_with('#') {
            continue;
        }
        if line.starts_with('[') && line.ends_with(']') {
            out.push(Entry { file: file.to_string(), kind: line[1..line.len() - 1].to_string(), fields: Vec::new() });
        } else if let (Some(entry), Some((k, v))) = (out.last_mut(), line.split_once('=')) {
            entry.fields.push((k.trim().to_string(), v.trim().to_string()));
        }
    }
    out
}
pub fn write_catalog(entries: &[&Entry]) -> String {
    let mut out = String::from("# Written by the admin page.\n");
    for e in entries {
        out.push_str(&format!("\n[{}]\n", e.kind));
        for (k, v) in &e.fields {
            out.push_str(&format!("{}={}\n", k, v));
        }
    }
    out
}

fn all_files(folder: &Path) -> BTreeMap<String, u64> {
    fn walk(root: &Path, at: &Path, out: &mut BTreeMap<String, u64>) {
        for e in fs::read_dir(at).into_iter().flatten().flatten() {
            let path = e.path();
            match e.file_type() {
                Ok(t) if t.is_dir() => walk(root, &path, out),
                Ok(t) if t.is_file() => {
                    let name = path.strip_prefix(root).ok().and_then(|p| p.to_str()).unwrap_or("").to_string();
                    if good_name(&name) && !name.ends_with(".md") {
                        out.insert(name, e.metadata().map_or(0, |m| m.len()));
                    }
                }
                _ => {}
            }
        }
    }
    let mut out = BTreeMap::new();
    walk(folder, folder, &mut out);
    out
}
/// Files that are no part of an update.
fn is_note(name: &str) -> bool {
    name == "update.txt" || name == "removed.txt"
}

/// Text that cannot break out of its line in a list.
pub fn one_line(text: &str, most: usize) -> String {
    text.chars().map(|c| if c.is_control() { ' ' } else { c }).take(most).collect::<String>().trim().to_string()
}

impl Content {
    pub fn open(data: &Path) -> io::Result<Content> {
        let c = Content { folder: data.join("content"), published: data.join("published"), sums: RefCell::new(HashMap::new()), cloud_file: std::env::var_os("TOTOYO_CLOUD").map(PathBuf::from), cloud: RefCell::default() };
        fs::create_dir_all(&c.folder)?;
        fs::create_dir_all(&c.published)?;
        Ok(c)
    }
    pub fn files(&self) -> BTreeMap<String, u64> {
        all_files(&self.folder)
    }
    fn sum_of(&self, path: &Path) -> io::Result<String> {
        let about = fs::metadata(path)?;
        let (size, time) = (about.len(), about.modified()?);
        if let Some((s, t, sum)) = self.sums.borrow().get(path) {
            if *s == size && *t == time {
                return Ok(sum.clone());
            }
        }
        let sum = crypt::hex(&crypt::sha256(&fs::read(path)?));
        self.sums.borrow_mut().insert(path.to_path_buf(), (size, time, sum.clone()));
        Ok(sum)
    }
    /// Looks at the file again when it has changed. Without it, everything comes from here.
    pub fn cloud(&self) -> std::cell::Ref<'_, Cloud> {
        let time = self.cloud_file.as_ref().and_then(|f| fs::metadata(f).and_then(|m| m.modified()).ok());
        if self.cloud.borrow().read != time {
            let text = self.cloud_file.as_ref().and_then(|f| fs::read_to_string(f).ok()).unwrap_or_default();
            let mut new = if time.is_some() { Cloud::parse(&text) } else { Cloud::default() };
            new.read = time;
            *self.cloud.borrow_mut() = new;
        }
        self.cloud.borrow()
    }
    /// The address of a published file on Cloudflare.
    pub fn cloud_address(&self, name: &str) -> Option<String> {
        let cloud = self.cloud();
        let sum = name.strip_suffix(".bin")?;
        if cloud.url.is_empty() || !cloud.files.contains(sum) {
            return None;
        }
        Some(format!("{}/{}", cloud.url, name))
    }
    pub fn read(&self, name: &str) -> Option<Vec<u8>> {
        if good_name(name) {
            fs::read(self.folder.join(name)).ok()
        } else {
            None
        }
    }
    pub fn write(&self, name: &str, data: &[u8]) -> io::Result<()> {
        if !good_name(name) {
            return Err(io::Error::new(io::ErrorKind::InvalidInput, "name"));
        }
        let path = self.folder.join(name);
        if let Some(folder) = path.parent() {
            fs::create_dir_all(folder)?;
        }
        let next = path.with_extension("uploading~");
        fs::write(&next, data)?;
        fs::rename(next, path)
    }
    pub fn delete(&self, name: &str) -> bool {
        good_name(name) && fs::remove_file(self.folder.join(name)).is_ok()
    }
    pub fn entries(&self) -> Vec<Entry> {
        let files = self.files();
        let mut names: Vec<&String> = files.keys().filter(|n| *n == "catalog.txt" || (n.starts_with("catalog-") && n.ends_with(".txt"))).collect();
        names.sort_by_key(|n| (*n != "catalog.txt", n.to_string()));
        names.iter().flat_map(|n| parse_catalog(n, &String::from_utf8_lossy(&self.read(n).unwrap_or_default()))).collect()
    }
    /// What the admin has changed since the last update: new or changed files, and files that are gone.
    pub fn pending(&self) -> (Vec<String>, Vec<String>) {
        let list = self.list().unwrap_or_default();
        let mut old: HashMap<&str, &str> = list.lines().filter_map(|l| l.strip_prefix("file=")).filter_map(|l| {
            let mut parts = l.splitn(3, ' ');
            let sum = parts.next()?;
            Some((parts.nth(1)?, sum))
        }).collect();
        let mut new = Vec::new();
        for name in self.files().into_keys().filter(|n| !is_note(n)) {
            let sum = self.sum_of(&self.folder.join(&name)).unwrap_or_default();
            if old.remove(&name[..]) != Some(&sum[..]) {
                new.push(name);
            }
        }
        let mut gone: Vec<String> = old.into_keys().map(|n| n.to_string()).collect();
        gone.sort();
        (new, gone)
    }
    /// Copies what is new, then writes the list. Phones never see a list with missing files.
    pub fn publish(&self, title: &str, news: &[String]) -> Result<i64, String> {
        let revision = self.revision() + 1;
        let mut list = format!("totoyo-content=1\nrevision={}\ntitle={}\n", revision, one_line(title, 40));
        for n in news.iter().filter(|n| !n.trim().is_empty()).take(4) {
            list.push_str(&format!("news={}\n", one_line(n, 64)));
        }
        let files = self.files();
        let mut count = 0;
        for (name, _) in files.iter().filter(|(n, _)| !is_note(n)) {
            let (sum, size) = self.put_out(name)?;
            list.push_str(&format!("file={} {} {}\n", sum, size, name));
            count += 1;
        }
        if count == 0 {
            return Err("There are no files".into());
        }
        if count > 400 {
            return Err("More than 400 files".into());
        }
        self.write_list(&list).map_err(|e| e.to_string())?;
        Ok(revision)
    }
    fn write_list(&self, list: &str) -> io::Result<()> {
        let next = self.published.join("list");
        fs::write(&next, list)?;
        fs::rename(&next, self.published.join("content-1.txt"))
    }
    /// Checks a file of the folder and lays it where phones get it. Returns its sum and size.
    fn put_out(&self, name: &str) -> Result<(String, u64), String> {
        let path = self.folder.join(name);
        let unreadable = |_| format!("Cannot read {}", name);
        let size = fs::metadata(&path).map_err(unreadable)?.len();
        if size == 0 || size > 64 << 20 {
            return Err(format!("{} is empty or larger than 64 MB", name));
        }
        if name.ends_with(".png") {
            let mut head = [0u8; 4];
            fs::File::open(&path).and_then(|mut f| io::Read::read_exact(&mut f, &mut head)).map_err(unreadable)?;
            if &head != b"\x89PNG" {
                return Err(format!("{} is not a real PNG picture", name));
            }
        }
        let sum = self.sum_of(&path).map_err(unreadable)?;
        let to = self.published.join(format!("{}.bin", sum));
        if fs::metadata(&to).map_or(true, |m| m.len() != size) {
            let next = self.published.join("next");
            fs::copy(&path, &next).and_then(|_| fs::rename(&next, &to)).map_err(|e| e.to_string())?;
        }
        Ok((sum, size))
    }
    /// A new version of the server brings new files in the folder "shipped". Phones get them at once, without
    /// a click in the admin page. What the admin has changed or deleted stays like that, and changes that the
    /// admin has not published yet stay unpublished. Returns the number of the new update, if there is one.
    pub fn take_shipped(&self, data: &Path) -> Result<Option<i64>, String> {
        let shipped = data.join("shipped");
        let notes = data.join("shipped.txt");
        let known: HashMap<String, String> = fs::read_to_string(&notes).unwrap_or_default().lines().filter_map(|l| l.split_once(' ')).map(|(s, n)| (n.to_string(), s.to_string())).collect();
        let mut now = String::new();
        let mut fresh: Vec<String> = Vec::new(); // names that phones should have as they were shipped
        for name in all_files(&shipped).into_keys().filter(|n| !is_note(n)) {
            let from = shipped.join(&name);
            let sum = self.sum_of(&from).map_err(|e| e.to_string())?;
            now.push_str(&format!("{} {}\n", sum, name));
            let before = known.get(&name);
            let to = self.folder.join(&name);
            let mine = if to.is_file() { Some(self.sum_of(&to).map_err(|e| e.to_string())?) } else { None };
            let take = match &mine {
                None => before.is_none() || NEEDED.contains(&&name[..]),
                Some(m) => *m != sum && before == Some(m),
            };
            if take {
                if let Some(folder) = to.parent() {
                    fs::create_dir_all(folder).map_err(|e| e.to_string())?;
                }
                let next = to.with_extension("uploading~");
                fs::copy(&from, &next).and_then(|_| fs::rename(&next, &to)).map_err(|e| e.to_string())?;
            }
            if take || mine.as_ref() == Some(&sum) {
                fresh.push(name);
            }
        }
        if now.is_empty() {
            return Ok(None);
        }
        let mut done = None;
        if let Some(list) = self.list() {
            let mut lines: Vec<String> = list.lines().map(|l| l.to_string()).collect();
            let mut changed = false;
            for name in fresh {
                let (sum, size) = self.put_out(&name)?;
                let line = format!("file={} {} {}", sum, size, name);
                let end = format!(" {}", name);
                match lines.iter().position(|l| l.starts_with("file=") && l[5..].splitn(3, ' ').nth(2) == Some(&end[1..])) {
                    None => {
                        // Phones do not have it. If it is no news, the admin took it out of the update.
                        if known.contains_key(&name) && !NEEDED.contains(&&name[..]) {
                            continue;
                        }
                        lines.push(line);
                        changed = true;
                    }
                    Some(i) => {
                        let old = lines[i][5..].split(' ').next().unwrap_or("").to_string();
                        if old != sum && known.get(&name) == Some(&old) {
                            lines[i] = line;
                            changed = true;
                        }
                    }
                }
            }
            if changed {
                let revision = self.revision() + 1;
                for l in lines.iter_mut().filter(|l| l.starts_with("revision=")) {
                    *l = format!("revision={}", revision);
                }
                if lines.iter().filter(|l| l.starts_with("file=")).count() > 400 {
                    return Err("More than 400 files".into());
                }
                self.write_list(&(lines.join("\n") + "\n")).map_err(|e| e.to_string())?;
                done = Some(revision);
            }
        } else {
            done = Some(self.publish("Welcome", &[])?);
        }
        let next = data.join("shipped.new");
        fs::write(&next, now).and_then(|_| fs::rename(&next, &notes)).map_err(|e| e.to_string())?;
        Ok(done)
    }
    pub fn list(&self) -> Option<String> {
        fs::read_to_string(self.published.join("content-1.txt")).ok()
    }
    pub fn revision(&self) -> i64 {
        self.list().and_then(|l| l.lines().find_map(|l| l.strip_prefix("revision=")?.parse().ok())).unwrap_or(FIRST_REVISION)
    }
    /// The file behind /content/files/<sum>.bin
    pub fn file(&self, name: &str) -> Option<PathBuf> {
        let sum = name.strip_suffix(".bin")?;
        if sum.len() == 64 && sum.bytes().all(|c| c.is_ascii_digit() || (b'a'..=b'f').contains(&c)) {
            Some(self.published.join(name))
        } else {
            None
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn publishes() {
        let folder = std::env::temp_dir().join(format!("totoyo-content-{}", std::process::id()));
        let _ = fs::remove_dir_all(&folder);
        let c = Content::open(&folder).unwrap();
        assert!(c.publish("x", &[]).is_err());
        c.write("catalog.txt", b"[finish]\nid=a\nname=A\n# no\n[pet]\nid=b\n").unwrap();
        c.write("maps/one.txt", b"id=one").unwrap();
        for wrong in ["../x", "/x", "a/../b", "A.txt", "a b", "", ".x", "a/.x", "a//b", "a/"] {
            assert!(c.write(wrong, b"x").is_err(), "{}", wrong);
        }
        assert_eq!(c.entries().len(), 2);
        assert_eq!(c.pending().0.len(), 2);
        let first = c.publish("Title\nfile=evil 1 x", &["News".into()]).unwrap();
        assert_eq!(first, FIRST_REVISION + 1);
        let list = c.list().unwrap();
        assert_eq!(list.lines().filter(|l| l.starts_with("file=")).count(), 2);
        let sum = list.lines().find(|l| l.ends_with("maps/one.txt")).unwrap()[5..69].to_string();
        assert_eq!(fs::read(c.file(&format!("{}.bin", sum)).unwrap()).unwrap(), b"id=one");
        assert!(c.file("../users.bin").is_none());
        assert_eq!(c.pending(), (vec![], vec![]));
        c.write("maps/one.txt", b"id=two").unwrap();
        c.delete("catalog.txt");
        assert_eq!(c.pending(), (vec!["maps/one.txt".to_string()], vec!["catalog.txt".to_string()]));
        c.write("maps/one.txt", b"id=one").unwrap();
        c.write("catalog.txt", b"[finish]\nid=a\nname=A\n").unwrap();
        assert_eq!(c.publish("x", &[]).unwrap(), first + 1);
        c.write("bad.png", b"JFIF").unwrap();
        assert!(c.publish("x", &[]).is_err());
        fs::remove_dir_all(&folder).unwrap();
    }

    /// The names in the list of the phones, with what is in the files.
    fn seen(c: &Content) -> BTreeMap<String, String> {
        c.list()
            .unwrap()
            .lines()
            .filter_map(|l| l.strip_prefix("file="))
            .map(|l| {
                let p: Vec<&str> = l.splitn(3, ' ').collect();
                let data = fs::read(c.file(&format!("{}.bin", p[0])).unwrap()).unwrap();
                assert_eq!(p[1], data.len().to_string());
                (p[2].to_string(), String::from_utf8(data).unwrap())
            })
            .collect()
    }

    #[test]
    fn new_versions_bring_their_files() {
        let data = std::env::temp_dir().join(format!("totoyo-shipped-{}", std::process::id()));
        let _ = fs::remove_dir_all(&data);
        let c = Content::open(&data).unwrap();
        let ship = |name: &str, text: &str| {
            let to = data.join("shipped").join(name);
            fs::create_dir_all(to.parent().unwrap()).unwrap();
            fs::write(&to, text).unwrap();
            c.sums.borrow_mut().clear(); // two writes in one moment
        };
        assert_eq!(c.take_shipped(&data).unwrap(), None);
        // A server from before: the admin has published own things and is working on more.
        c.write("catalog.txt", b"old").unwrap();
        c.write("maps/one.txt", b"by admin").unwrap();
        let first = c.publish("My title", &["My news".into()]).unwrap();
        c.write("draft.txt", b"not ready").unwrap();
        for (name, text) in [("catalog.txt", "old"), ("maps/one.txt", "shipped"), ("textures.bin", "t1"), ("sky/new.txt", "s1"), ("update.txt", "title=x")] {
            ship(name, text);
        }
        assert_eq!(c.take_shipped(&data).unwrap(), Some(first + 1));
        let list = c.list().unwrap();
        assert!(list.contains("title=My title\n") && list.contains("news=My news\n") && list.contains(&format!("revision={}\n", first + 1)));
        let s = seen(&c);
        assert_eq!(s.len(), 4);
        assert_eq!((&s["maps/one.txt"][..], &s["textures.bin"][..], &s["sky/new.txt"][..]), ("by admin", "t1", "s1"));
        // The next start changes nothing.
        assert_eq!(c.take_shipped(&data).unwrap(), None);
        // The admin deletes one thing and changes another. A newer version does not bring them back.
        assert!(c.delete("sky/new.txt"));
        c.write("catalog.txt", b"mine").unwrap();
        let second = c.publish("Two", &[]).unwrap();
        c.sums.borrow_mut().clear();
        for (name, text) in [("catalog.txt", "newer"), ("textures.bin", "t2"), ("sky/new.txt", "s2")] {
            ship(name, text);
        }
        assert_eq!(c.take_shipped(&data).unwrap(), Some(second + 1));
        let s = seen(&c);
        assert_eq!((&s["catalog.txt"][..], &s["textures.bin"][..]), ("mine", "t2"));
        assert!(!s.contains_key("sky/new.txt") && s.contains_key("draft.txt"));
        // The app cannot live without this one.
        assert!(c.delete("textures.bin"));
        c.publish("Three", &[]).unwrap();
        assert!(!seen(&c).contains_key("textures.bin"));
        assert!(c.take_shipped(&data).unwrap().is_some());
        assert_eq!(seen(&c)["textures.bin"], "t2");
        fs::remove_dir_all(&data).unwrap();
    }

    #[test]
    fn knows_what_the_app_needs() {
        if let Ok(list) = fs::read_to_string("../app/src/main/assets/needed.txt") {
            assert_eq!(list.split_whitespace().collect::<Vec<_>>(), NEEDED);
            // The game data itself is only in the server zip, not in the repo.
            for name in NEEDED.iter().filter(|_| Path::new("../content").is_dir()) {
                assert!(Path::new("../content").join(name).is_file(), "{}", name);
            }
        }
    }
}
