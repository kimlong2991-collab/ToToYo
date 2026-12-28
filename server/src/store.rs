//! Keeps records on the disk. Every change is one line at the end of a file, so a crash can damage at most the last
//! line. At the start the file is written again without old lines.
use crate::json::J;
use std::collections::BTreeMap;
use std::fs::{self, File, OpenOptions};
use std::io::{self, BufRead, BufReader, BufWriter, Write};
use std::path::{Path, PathBuf};

pub struct Db {
    path: PathBuf,
    file: File,
    all: BTreeMap<String, String>,
    lines: usize,
    dirty: bool,
}

impl Db {
    pub fn open(path: &Path) -> io::Result<Db> {
        let mut all = BTreeMap::new();
        if path.exists() {
            for line in BufReader::new(File::open(path)?).split(b'\n') {
                // Damaged lines are left out.
                let line = match String::from_utf8(line?) {
                    Ok(line) => line,
                    Err(_) => continue,
                };
                if let Some((key, value)) = line.split_once('\t') {
                    if value == "-" {
                        all.remove(key);
                    } else if J::parse(value).is_some() {
                        all.insert(key.to_string(), value.to_string());
                    }
                }
            }
        }
        let file = Self::rewrite(path, &all)?;
        let lines = all.len();
        Ok(Db { path: path.to_path_buf(), file, all, lines, dirty: false })
    }

    fn rewrite(path: &Path, all: &BTreeMap<String, String>) -> io::Result<File> {
        let next = path.with_extension("new");
        {
            let mut out = BufWriter::new(File::create(&next)?);
            for (key, value) in all {
                writeln!(out, "{}\t{}", key, value)?;
            }
            out.flush()?;
            out.get_ref().sync_all()?;
        }
        fs::rename(&next, path)?;
        if let Some(folder) = path.parent() {
            File::open(folder)?.sync_all()?;
        }
        OpenOptions::new().append(true).open(path)
    }

    pub fn put(&mut self, key: &str, value: &J) {
        let text = value.text();
        if self.all.get(key) == Some(&text) {
            return;
        }
        self.write(key, &text);
        self.all.insert(key.to_string(), text);
    }
    pub fn delete(&mut self, key: &str) {
        if self.all.remove(key).is_some() {
            self.write(key, "-");
        }
    }
    fn write(&mut self, key: &str, text: &str) {
        // One call for the whole line. If the disk is full the game goes on, and the log says so.
        if let Err(e) = self.file.write_all(format!("{}\t{}\n", key, text).as_bytes()) {
            eprintln!("CANNOT SAVE: {}", e);
        }
        self.lines += 1;
        self.dirty = true;
    }
    pub fn get(&self, key: &str) -> Option<J> {
        self.all.get(key).and_then(|t| J::parse(t))
    }
    pub fn starting(&self, prefix: &str) -> Vec<(String, J)> {
        self.all
            .range(prefix.to_string()..)
            .take_while(|(k, _)| k.starts_with(prefix))
            .filter_map(|(k, v)| Some((k[prefix.len()..].to_string(), J::parse(v)?)))
            .collect()
    }
    /// What must reach the disk now. The caller syncs it without holding the lock.
    pub fn to_sync(&mut self) -> Option<File> {
        if self.lines > 20_000 && self.lines > 6 * self.all.len() {
            match Self::rewrite(&self.path, &self.all) {
                Ok(file) => {
                    self.file = file;
                    self.lines = self.all.len();
                }
                Err(e) => eprintln!("CANNOT TIDY UP: {}", e),
            }
        }
        if !std::mem::take(&mut self.dirty) {
            return None;
        }
        self.file.try_clone().ok()
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn survives_a_crash() {
        let path = std::env::temp_dir().join(format!("totoyo-db-{}", std::process::id()));
        let _ = fs::remove_file(&path);
        let mut db = Db::open(&path).unwrap();
        db.put("u/1", &J::obj().with("a", 1));
        db.put("u/1", &J::obj().with("a", 2));
        db.put("u/2", &J::obj().with("n", "x\ty\nz"));
        db.put("u/3", &J::Null);
        db.delete("u/3");
        drop(db);
        // The power went away in the middle of a line.
        OpenOptions::new().append(true).open(&path).unwrap().write_all(b"u/1\t{\"a\":3").unwrap();
        let db = Db::open(&path).unwrap();
        assert_eq!(db.get("u/1").unwrap().int("a"), 2);
        assert_eq!(db.get("u/2").unwrap().str("n"), "x\ty\nz");
        assert_eq!(db.starting("u/").len(), 2);
        fs::remove_file(&path).unwrap();
    }
}
