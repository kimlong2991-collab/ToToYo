//! Builds the 3D models of the admin page into the server. They are in ToToYo-server.zip and not on GitHub:
//! without the folder web/show the server works too, only without the 3D view.
use std::{env, fs, path::Path};

fn main() {
    let folder = Path::new(&env::var("CARGO_MANIFEST_DIR").unwrap()).join("web/show");
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed={}", folder.display());
    let mut names: Vec<String> = fs::read_dir(&folder).map(|l| l.flatten().filter_map(|f| f.file_name().into_string().ok()).filter(|n| n.ends_with(".gz") || n.ends_with(".webp")).collect()).unwrap_or_default();
    names.sort();
    let list: String = names.iter().map(|n| format!("    ({:?}, include_bytes!({:?})),\n", n, folder.join(n).display().to_string())).collect();
    let out = Path::new(&env::var("OUT_DIR").unwrap()).join("show.rs");
    fs::write(out, format!("pub const FILES: &[(&str, &[u8])] = &[\n{}];\n", list)).unwrap();
}
