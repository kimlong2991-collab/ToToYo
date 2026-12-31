//! What the VPS is doing: processor, memory, network and disk. The admin page shows it.
use crate::json::J;
use crate::state::{now, DAY};
use std::collections::VecDeque;
use std::fs;
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicU8, Ordering};
use std::sync::{Mutex, MutexGuard};
use std::time::Duration;

const EVERY: u64 = 2; // seconds
const KEPT: usize = 1440; // minutes
const DAYS: usize = 62;

#[derive(Default)]
struct Watch {
    /// Busy and all ticks of the processor, and the same for each core.
    ticks: Vec<(u64, u64)>,
    cpu: f64,
    cores: Vec<f64>,
    net: Option<(u64, u64)>,
    down: f64,
    up: f64,
    /// Total and used, in KB.
    disk: (u64, u64),
    own_files: u64,
    /// Sums of the minute that runs: samples, processor, bytes in and out.
    minute: (f64, f64, f64, f64),
    /// Time, processor %, memory %, bytes per second in and out.
    history: VecDeque<[f64; 5]>,
    /// Day, bytes in, bytes out.
    days: Vec<(i64, f64, f64)>,
}

static WATCH: Mutex<Option<Watch>> = Mutex::new(None);

fn read(path: &str) -> String {
    fs::read_to_string(path).unwrap_or_default()
}
fn locked() -> MutexGuard<'static, Option<Watch>> {
    WATCH.lock().unwrap_or_else(|e| e.into_inner())
}

/// The first is the whole processor, then every core.
fn ticks(stat: &str) -> Vec<(u64, u64)> {
    stat.lines()
        .take_while(|l| l.starts_with("cpu"))
        .map(|l| {
            let n: Vec<u64> = l.split_whitespace().skip(1).take(8).filter_map(|n| n.parse().ok()).collect();
            let all: u64 = n.iter().sum();
            let idle = n.get(3).unwrap_or(&0) + n.get(4).unwrap_or(&0);
            (all.saturating_sub(idle), all)
        })
        .collect()
}

/// Bytes in and out of all real network cards. Bridges and tunnels would count everything twice.
fn traffic(dev: &str) -> (u64, u64) {
    const INSIDE: [&str; 9] = ["lo", "docker", "br-", "veth", "virbr", "tun", "tap", "wg", "ifb"];
    let (mut down, mut up) = (0, 0);
    for (name, rest) in dev.lines().filter_map(|l| l.split_once(':')) {
        if INSIDE.iter().any(|i| name.trim().starts_with(i)) {
            continue;
        }
        let n: Vec<u64> = rest.split_whitespace().filter_map(|n| n.parse().ok()).collect();
        down += n.first().unwrap_or(&0);
        up += n.get(8).unwrap_or(&0);
    }
    (down, up)
}

fn memory() -> (i64, i64, i64, i64) {
    let mem = read("/proc/meminfo");
    let kb = |key: &str| mem.lines().find(|l| l.starts_with(key)).and_then(|l| l.split_whitespace().nth(1)).and_then(|n| n.parse().ok()).unwrap_or(0);
    (kb("MemTotal:"), kb("MemAvailable:"), kb("SwapTotal:"), kb("SwapFree:"))
}

/// Total and used KB of the disk where this folder is, from the text of "df -kP".
fn disk_of(text: &str) -> (u64, u64) {
    let n: Vec<u64> = text.lines().nth(1).unwrap_or("").split_whitespace().skip(1).take(3).filter_map(|n| n.parse().ok()).collect();
    match n[..] {
        // What only root may still use counts as used, or the disk is full before it says so.
        [all, _, free] => (all, all.saturating_sub(free)),
        _ => (0, 0),
    }
}
fn disk(folder: &Path) -> (u64, u64) {
    let out = std::process::Command::new("df").arg("-kP").arg(folder).env("LC_ALL", "C").stdin(std::process::Stdio::null()).stderr(std::process::Stdio::null()).output();
    out.map_or((0, 0), |o| disk_of(&String::from_utf8_lossy(&o.stdout)))
}
fn size_of(folder: &Path, deep: u32) -> u64 {
    let list = match fs::read_dir(folder) {
        Ok(l) if deep < 12 => l,
        _ => return 0,
    };
    list.flatten()
        .map(|e| match e.metadata() {
            Ok(m) if m.is_dir() => size_of(&e.path(), deep + 1),
            Ok(m) => m.len(),
            Err(_) => 0,
        })
        .sum()
}

impl Watch {
    fn sample(&mut self, stat: &str, dev: &str) {
        let new = ticks(stat);
        let share = |a: &(u64, u64), b: &(u64, u64)| if b.1 > a.1 { (b.0.saturating_sub(a.0)) as f64 / (b.1 - a.1) as f64 * 100.0 } else { 0.0 };
        if self.ticks.len() == new.len() && !new.is_empty() {
            let all: Vec<f64> = self.ticks.iter().zip(&new).map(|(a, b)| share(a, b)).collect();
            self.cpu = all[0];
            self.cores = all[1..].to_vec();
        }
        self.ticks = new;
        let net = traffic(dev);
        if let Some(old) = self.net {
            // After a restart of the network card it counts from zero again.
            let (down, up) = (net.0.checked_sub(old.0).unwrap_or(net.0) as f64, net.1.checked_sub(old.1).unwrap_or(net.1) as f64);
            self.down = down / EVERY as f64;
            self.up = up / EVERY as f64;
            self.minute = (self.minute.0 + 1.0, self.minute.1 + self.cpu, self.minute.2 + down, self.minute.3 + up);
            let day = now() / DAY;
            match self.days.last_mut() {
                Some(d) if d.0 == day => {
                    d.1 += down;
                    d.2 += up;
                }
                _ => self.days.push((day, down, up)),
            }
            if self.days.len() > DAYS {
                self.days.remove(0);
            }
        }
        self.net = Some(net);
    }
    fn close_minute(&mut self, ram: f64) {
        let (n, cpu, down, up) = std::mem::take(&mut self.minute);
        if n > 0.0 {
            self.history.push_back([now() as f64, cpu / n, ram, down / n / EVERY as f64, up / n / EVERY as f64]);
            if self.history.len() > KEPT {
                self.history.pop_front();
            }
        }
    }
    fn days_text(&self) -> String {
        self.days.iter().map(|d| format!("{} {:.0} {:.0}\n", d.0, d.1, d.2)).collect()
    }
}
fn days_from(text: &str) -> Vec<(i64, f64, f64)> {
    text.lines()
        .filter_map(|l| {
            let mut n = l.split(' ');
            Some((n.next()?.parse().ok()?, n.next()?.parse().ok()?, n.next()?.parse().ok()?))
        })
        .collect()
}

pub fn run(data: PathBuf) {
    let book = data.join("traffic.txt");
    *locked() = Some(Watch { days: days_from(&fs::read_to_string(&book).unwrap_or_default()), ..Watch::default() });
    let mut turn = 0u64;
    let limits = [limit("TOTOYO_FULL_CPU", 90.0), limit("TOTOYO_FULL_RAM", 90.0), limit("TOTOYO_FULL_DISK", 95.0)];
    // A short peak of the processor is not a full server: about the last 20 seconds count.
    let mut busy = 0.0;
    loop {
        // The slow things first, without holding anybody up.
        let minute = turn % (60 / EVERY) == 0;
        let slow = if minute { Some((disk(&data), size_of(&data, 0))) } else { None };
        let (stat, dev) = (read("/proc/stat"), read("/proc/net/dev"));
        let (all, free, _, _) = memory();
        let mut text = None;
        let mut used = None;
        if let Some(w) = locked().as_mut() {
            w.sample(&stat, &dev);
            if let Some((disk, files)) = slow {
                w.disk = disk;
                w.own_files = files;
                w.close_minute((all - free) as f64 / all.max(1) as f64 * 100.0);
                text = Some(w.days_text());
            }
            busy = busy * 0.8 + w.cpu * 0.2;
            used = Some([busy, percent((all - free) as f64, all as f64), percent(w.disk.1 as f64, w.disk.0 as f64)]);
        }
        if let Some(used) = used {
            let before = FULL.load(Ordering::Relaxed);
            let after = judge(before, used, limits);
            if after != before {
                FULL.store(after, Ordering::Relaxed);
                println!("Server {}: processor {:.0}%, memory {:.0}%, disk {:.0}%", if after != 0 { "FULL" } else { "has room again" }, used[0], used[1], used[2]);
            }
        }
        if let Some(text) = text {
            let new = book.with_extension("new");
            if fs::write(&new, text).is_ok() {
                let _ = fs::rename(&new, &book);
            }
        }
        turn += 1;
        std::thread::sleep(Duration::from_secs(EVERY));
    }
}

/// Which parts of the VPS are near their end: 1 processor, 2 memory, 4 disk. 0: there is room.
static FULL: AtomicU8 = AtomicU8::new(0);

pub fn full() -> bool {
    FULL.load(Ordering::Relaxed) != 0
}

/// Full from the limit on. There is room again only some percent below it, so that it does not go on and off all the
/// time. A limit of 0 switches the check off.
fn judge(before: u8, now: [f64; 3], limits: [f64; 3]) -> u8 {
    const BACK: [f64; 3] = [15.0, 7.0, 2.0];
    (0..3).fold(0u8, |bits, i| {
        let was = before & (1 << i) != 0;
        let from = if was { limits[i] - BACK[i] } else { limits[i] };
        bits | if limits[i] > 0.0 && now[i] >= from { 1 << i } else { 0 }
    })
}

/// TOTOYO_FULL_CPU, TOTOYO_FULL_RAM and TOTOYO_FULL_DISK: percent.
fn limit(name: &str, usual: f64) -> f64 {
    std::env::var(name).ok().and_then(|v| v.parse::<f64>().ok()).unwrap_or(usual)
}

fn percent(used: f64, all: f64) -> f64 {
    if all > 0.0 {
        used / all * 100.0
    } else {
        0.0
    }
}

fn round(n: f64) -> f64 {
    (n * 10.0).round() / 10.0
}

pub fn report(whole: bool) -> J {
    let (all, free, swap, swap_free) = memory();
    let load: Vec<J> = read("/proc/loadavg").split(' ').take(3).filter_map(|n| n.parse::<f64>().ok()).map(J::from).collect();
    let up: f64 = read("/proc/uptime").split(' ').next().and_then(|n| n.parse().ok()).unwrap_or(0.0);
    let own = read("/proc/self/status").lines().find(|l| l.starts_with("VmRSS:")).and_then(|l| l.split_whitespace().nth(1)).and_then(|n| n.parse::<i64>().ok()).unwrap_or(0);
    let chip = read("/proc/cpuinfo").lines().find(|l| l.starts_with("model name")).and_then(|l| l.split_once(':')).map_or(String::new(), |l| l.1.trim().to_string());
    let guard = locked();
    let nothing = Watch::default();
    let w = guard.as_ref().unwrap_or(&nothing);
    let j = J::obj()
        .with("cpu", round(w.cpu))
        .with("cores", w.cores.iter().map(|c| J::from(round(*c))).collect::<Vec<_>>())
        .with("chip", chip)
        .with("load", load)
        .with("memory", all)
        .with("free", free)
        .with("swap", swap)
        .with("swapFree", swap_free)
        .with("own", own)
        .with("down", w.down.round())
        .with("up", w.up.round())
        .with("disk", w.disk.0 as f64)
        .with("diskUsed", w.disk.1 as f64)
        .with("files", w.own_files as f64)
        .with("uptime", up.round())
        .with("full", full());
    if !whole {
        return j;
    }
    // A phone is some hundred points wide.
    let step = (w.history.len() + 239) / 240;
    let history = w.history.iter().collect::<Vec<_>>().chunks(step.max(1)).map(|c| J::from((0..5).map(|i| J::from(round(if i == 0 { c[c.len() - 1][0] } else { c.iter().map(|p| p[i]).sum::<f64>() / c.len() as f64 }))).collect::<Vec<_>>())).collect::<Vec<_>>();
    let days = w.days.iter().map(|d| J::obj().with("day", d.0).with("down", d.1).with("up", d.2)).collect::<Vec<_>>();
    j.with("history", history).with("days", days)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn processor() {
        let mut w = Watch::default();
        let dev = "Inter-| Receive\n face |bytes\n    lo: 900 1 0 0 0 0 0 0 900 1 0 0 0 0 0 0\n  eth0: 1000 1 0 0 0 0 0 0 500 1 0 0 0 0 0 0\ndocker0: 77 1 0 0 0 0 0 0 77 1 0 0 0 0 0 0\n";
        w.sample("cpu  10 0 10 80 0 0 0 0 0 0\ncpu0 10 0 10 80 0 0 0 0 0 0\nintr 5\n", dev);
        assert_eq!((w.cpu, w.days.len()), (0.0, 0));
        w.sample("cpu  40 0 30 110 20 0 0 0 0 0\ncpu0 40 0 30 110 20 0 0 0 0 0\nintr 5\n", &dev.replace("1000", "5000").replace(" 500 ", " 2500 "));
        assert_eq!((w.cpu, w.cores.len(), w.down, w.up), (50.0, 1, 2000.0, 1000.0));
        assert_eq!((w.days[0].1, w.days[0].2), (4000.0, 2000.0));
        // The card starts again at zero.
        w.sample("cpu  40 0 30 110 20 0 0 0 0 0\ncpu0 40 0 30 110 20 0 0 0 0 0\n", &dev.replace("1000", "300").replace(" 500 ", " 100 "));
        assert_eq!((w.days[0].1, w.days[0].2), (4300.0, 2100.0));
        assert_eq!(days_from(&w.days_text()), w.days);
        w.close_minute(25.0);
        assert_eq!((w.history.len(), w.history[0][1], w.history[0][2]), (1, 25.0, 25.0));
    }

    #[test]
    fn full_server() {
        let limits = [90.0, 90.0, 95.0];
        assert_eq!(judge(0, [89.0, 50.0, 50.0], limits), 0);
        assert_eq!(judge(0, [90.0, 95.0, 50.0], limits), 3);
        assert_eq!(judge(3, [80.0, 80.0, 50.0], limits), 1);
        assert_eq!(judge(1, [74.0, 50.0, 96.0], limits), 4);
        assert_eq!(judge(0, [100.0, 100.0, 100.0], [0.0, 0.0, 0.0]), 0);
    }

    #[test]
    fn disks() {
        assert_eq!(disk_of("Filesystem 1024-blocks Used Available Capacity Mounted on\n/dev/vda1 1000 600 350 64% /\n"), (1000, 650));
        assert_eq!(disk_of(""), (0, 0));
        assert!(disk(Path::new("/")).0 > 0);
    }
}
