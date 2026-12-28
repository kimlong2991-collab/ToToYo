//! Skins, maps and pictures that the app downloads. The admin edits a folder and publishes it as a new update.
use crate::crypt;
use std::collections::BTreeMap;
use std::fs;
use std::io;
use std::path::{Path, PathBuf};

pub const FIRST_REVISION: i64 = 100_000; // always newer than an update from GitHub

pub struct Content {
    pub folder: PathBuf,
    published: PathBuf,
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

/// Text that cannot break out of its line in a list.
pub fn one_line(text: &str, most: usize) -> String {
    text.chars().map(|c| if c.is_control() { ' ' } else { c }).take(most).collect::<String>().trim().to_string()
}

impl Content {
    pub fn open(data: &Path) -> io::Result<Content> {
        let c = Content { folder: data.join("content"), published: data.join("published") };
        fs::create_dir_all(&c.folder)?;
        fs::create_dir_all(&c.published)?;
        Ok(c)
    }
    pub fn files(&self) -> BTreeMap<String, u64> {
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
        walk(&self.folder, &self.folder, &mut out);
        out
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
    /// Copies what is new, then writes the list. Phones never see a list with missing files.
    pub fn publish(&self, title: &str, news: &[String]) -> Result<i64, String> {
        let revision = self.revision() + 1;
        let mut list = format!("totoyo-content=1\nrevision={}\ntitle={}\n", revision, one_line(title, 40));
        for n in news.iter().filter(|n| !n.trim().is_empty()).take(4) {
            list.push_str(&format!("news={}\n", one_line(n, 64)));
        }
        let files = self.files();
        let mut count = 0;
        for (name, _) in files.iter().filter(|(n, _)| *n != "update.txt" && *n != "removed.txt") {
            let data = self.read(name).ok_or_else(|| format!("Cannot read {}", name))?;
            if data.is_empty() || data.len() > 64 << 20 {
                return Err(format!("{} is empty or larger than 64 MB", name));
            }
            if name.ends_with(".png") && !data.starts_with(b"\x89PNG") {
                return Err(format!("{} is not a real PNG picture", name));
            }
            let sum = crypt::hex(&crypt::sha256(&data));
            let to = self.published.join(format!("{}.bin", sum));
            if fs::metadata(&to).map_or(true, |m| m.len() != data.len() as u64) {
                let next = self.published.join("next");
                fs::write(&next, &data).and_then(|_| fs::rename(&next, &to)).map_err(|e| e.to_string())?;
            }
            list.push_str(&format!("file={} {} {}\n", sum, data.len(), name));
            count += 1;
        }
        if count == 0 {
            return Err("There are no files".into());
        }
        if count > 400 {
            return Err("More than 400 files".into());
        }
        let next = self.published.join("list");
        fs::write(&next, list).and_then(|_| fs::rename(&next, self.published.join("content-1.txt"))).map_err(|e| e.to_string())?;
        Ok(revision)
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
        let first = c.publish("Title\nfile=evil 1 x", &["News".into()]).unwrap();
        assert_eq!(first, FIRST_REVISION + 1);
        let list = c.list().unwrap();
        assert_eq!(list.lines().filter(|l| l.starts_with("file=")).count(), 2);
        let sum = list.lines().find(|l| l.ends_with("maps/one.txt")).unwrap()[5..69].to_string();
        assert_eq!(fs::read(c.file(&format!("{}.bin", sum)).unwrap()).unwrap(), b"id=one");
        assert!(c.file("../users.bin").is_none());
        assert_eq!(c.publish("x", &[]).unwrap(), first + 1);
        c.write("bad.png", b"JFIF").unwrap();
        assert!(c.publish("x", &[]).is_err());
        fs::remove_dir_all(&folder).unwrap();
    }
}
