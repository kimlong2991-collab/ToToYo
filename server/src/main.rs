//! Server of ToToYo: accounts, friends, shop, events and downloads for the game, and the dashboard for the admin.
//!
//!   totoyo-server run          TOTOYO_DATA=folder  TOTOYO_LISTEN=127.0.0.1:7788
//!   totoyo-server admin NAME   makes an admin or a new password; reads the password from the input
mod admin;
mod app;
mod content;
mod crypt;
mod effect;
mod guard;
mod json;
mod login;
mod play;
mod rank;
mod room;
mod show {
    include!(concat!(env!("OUT_DIR"), "/show.rs"));
}
mod state;
mod store;
mod watch;
mod web;

use json::J;
use play::{locked, Shared};
use state::{Link, Out, State};
use std::io::{self, Read, Seek, SeekFrom, Write};
use std::net::{TcpListener, TcpStream};
use std::path::PathBuf;
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::mpsc::{sync_channel, Receiver};
use std::sync::{Arc, Mutex};
use std::thread;
use std::time::Duration;
use web::{Incoming, Request};

static OPEN: AtomicUsize = AtomicUsize::new(0);
const MOST_CONNECTIONS: usize = 20_000;
const MOST_FROM_ONE_ADDRESS: usize = 400;

/// Gives the place of a connection back, whatever happens.
struct Place;
impl Drop for Place {
    fn drop(&mut self) {
        OPEN.fetch_sub(1, Ordering::Relaxed);
    }
}

fn writer(mut stream: TcpStream, from: Receiver<Out>) {
    for out in from {
        let (frame, last) = match out {
            Out::Data(frame) => {
                if stream.write_all(&frame).is_err() {
                    break;
                }
                continue;
            }
            Out::Text(text) => (web::frame(1, text.as_bytes()), false),
            Out::Pong(data) => (web::frame(10, &data), false),
            Out::Close(text) => {
                let mut f = web::frame(1, text.as_bytes());
                f.extend(web::frame(8, &1000u16.to_be_bytes()));
                (f, true)
            }
        };
        if stream.write_all(&frame).is_err() || last {
            break;
        }
    }
    let _ = stream.shutdown(std::net::Shutdown::Both);
}

fn play_socket(shared: &Shared, mut request: Request) -> io::Result<()> {
    let ip = request.ip.clone();
    {
        let mut s = locked(shared);
        let same = s.links.values().filter(|l| l.ip == ip).count();
        if same >= MOST_FROM_ONE_ADDRESS || !s.may("connect", &ip, 300, 60_000) {
            drop(s);
            return request.answer(429, "text/plain", "", b"Too many connections");
        }
    }
    request.upgrade()?;
    let stream = request.reader.get_ref().try_clone()?;
    // Phones say something every few seconds. Silence means the network is gone.
    stream.set_read_timeout(Some(Duration::from_secs(40)))?;
    let (tx, rx) = sync_channel(256);
    let out = stream.try_clone()?;
    thread::Builder::new().stack_size(64 * 1024).spawn(move || writer(out, rx))?;
    let link;
    let chair = room::Chair::default();
    {
        let mut s = locked(shared);
        s.next += 1;
        link = s.next;
        let nonce = crypt::random_hex(16);
        s.links.insert(link, Link { tx: tx.clone(), stream: Some(stream), user: None, in_match: false, ip: ip.clone(), ping: 0, chair: chair.clone(), wears: String::new(), nonce: nonce.clone(), app: guard::App::Silent, clock: Default::default() });
        s.send_link(link, &J::obj().with("t", "hi").with("nonce", nonce));
        s.send_link(link, &play::cfg_message(&s));
        let n = s.links.len();
        s.send_link(link, &J::obj().with("t", "n").with("n", n));
    }
    // 40 messages at once, then 12 each second. More is no player.
    let mut room = 40.0_f64;
    let mut before = std::time::Instant::now();
    // A match needs more: places 12 times each second, shots, and all bots if this phone hosts them.
    let mut frames = 300.0_f64;
    let mut frames_before = before;
    loop {
        match web::read_message(&mut request.reader) {
            Ok(Incoming::Text(text)) => {
                let since = std::mem::replace(&mut before, std::time::Instant::now()).elapsed().as_secs_f64();
                room = (room + since * 12.0).min(40.0) - 1.0;
                if room < 0.0 {
                    break;
                }
                play::handle(shared, link, &ip, &text);
            }
            Ok(Incoming::Data(data)) => {
                let since = std::mem::replace(&mut frames_before, std::time::Instant::now()).elapsed().as_secs_f64();
                frames = (frames + since * 180.0).min(300.0) - 1.0;
                if frames < 0.0 {
                    break;
                }
                let seat = chair.lock().unwrap_or_else(|e| e.into_inner()).clone();
                if let Some((room, slot)) = seat {
                    room::open(&room).take(slot, &data);
                }
            }
            Ok(Incoming::Ping(data)) => {
                let _ = tx.try_send(Out::Pong(data));
            }
            Ok(Incoming::Close) | Err(_) => break,
        }
    }
    play::gone(&mut locked(shared), link);
    let _ = request.reader.get_ref().shutdown(std::net::Shutdown::Both);
    Ok(())
}

/// Skins and maps for the app. A download that stopped can go on.
fn send_file(shared: &Shared, request: &mut Request, name: &str) -> io::Result<()> {
    // Cloudflare is nearer and has more room. A phone that comes back for the same file could not get it there, and one
    // that wants to go on in the middle of a file gets the rest from here.
    if request.header("range").is_empty() {
        let ip = request.ip.clone();
        let mut s = locked(shared);
        if let Some(there) = s.content.cloud_address(name) {
            if s.may("file", &format!("{} {}", ip, name.get(..12).unwrap_or("")), 2, 600_000) {
                drop(s);
                return request.answer(302, "text/plain", &format!("Location: {}\r\nCache-Control: no-store\r\n", there), b"");
            }
        }
    }
    let path = locked(shared).content.file(name);
    send(request, path, "application/octet-stream", "Cache-Control: public, max-age=31536000, immutable\r\n")
}

fn send(request: &mut Request, path: Option<PathBuf>, kind: &str, more: &str) -> io::Result<()> {
    let mut file = match path.and_then(|p| std::fs::File::open(p).ok()) {
        Some(f) => f,
        None => return request.answer(404, "text/plain", "", b"Not found"),
    };
    let size = file.metadata()?.len();
    let from = request.header("range").strip_prefix("bytes=").and_then(|r| r.strip_suffix('-')).and_then(|r| r.parse::<u64>().ok()).unwrap_or(0);
    if from >= size {
        return request.answer(416, "text/plain", "", b"");
    }
    file.seek(SeekFrom::Start(from))?;
    let head = if from > 0 { format!("HTTP/1.1 206 Partial Content\r\nContent-Range: bytes {}-{}/{}\r\n", from, size - 1, size) } else { "HTTP/1.1 200 OK\r\n".into() };
    let out = request.reader.get_mut();
    write!(out, "{}Content-Type: {}\r\nContent-Length: {}\r\nAccept-Ranges: bytes\r\n{}Connection: close\r\n\r\n", head, kind, size - from, more)?;
    if request.method != "HEAD" {
        io::copy(&mut file.take(size - from), out)?;
    }
    Ok(())
}

fn serve(shared: &Shared, stream: TcpStream) -> io::Result<()> {
    web::prepare(&stream)?;
    let mut request = Request::read(stream)?;
    let path = request.path.clone();
    if path == "/ws" && request.method == "GET" {
        return play_socket(shared, request);
    }
    if path == "/admin" || path.starts_with("/admin/") {
        return admin::serve(shared, &mut request);
    }
    if request.method != "GET" && request.method != "HEAD" {
        return request.answer(400, "text/plain", "", b"Only GET");
    }
    if path == "/health" {
        return request.answer(200, "text/plain", "", b"ok");
    }
    if path == "/content/content-1.txt" {
        let list = locked(shared).content.list();
        return match list {
            Some(list) => request.answer(200, "text/plain; charset=utf-8", "Cache-Control: no-cache\r\n", list.as_bytes()),
            None => request.answer(404, "text/plain", "", b"Nothing is published"),
        };
    }
    if let Some(name) = path.strip_prefix("/content/files/") {
        return send_file(shared, &mut request, name);
    }
    if let Some(name) = path.strip_prefix("/app/") {
        // New versions of the app. An address with the checksum in it never changes, the others do.
        if let Some(package) = name.strip_suffix(".txt") {
            let about = locked(shared).apps.about(package);
            return match about {
                Some(text) => request.answer(200, "text/plain; charset=utf-8", "Cache-Control: no-cache\r\n", text.as_bytes()),
                None => request.answer(404, "text/plain", "", b"Nothing is here"),
            };
        }
        let file = locked(shared).apps.file(name);
        return send(&mut request, file, "application/vnd.android.package-archive", if name == "ToToYo.apk" { "Cache-Control: no-cache\r\nContent-Disposition: attachment; filename=\"ToToYo.apk\"\r\n" } else { "Cache-Control: public, max-age=31536000, immutable\r\n" });
    }
    request.answer(404, "text/plain", "", b"Not found")
}

/// Keeps all matches going.
fn matches(shared: Shared) {
    loop {
        thread::sleep(Duration::from_millis(66));
        let rooms = locked(&shared).rooms.clone();
        for shared_room in rooms {
            let (done, over, marks, facts) = {
                let mut r = room::open(&shared_room);
                let done = r.tick();
                let facts = if done.is_empty() { None } else { Some(play::Facts::of(&r, &done)) };
                (done, r.over, std::mem::take(&mut r.marks), facts)
            };
            if !done.is_empty() || over || !marks.is_empty() {
                let mut s = locked(&shared);
                for m in marks {
                    guard::note(&mut s, m);
                }
                if let Some(facts) = facts {
                    play::match_over(&mut s, done, facts);
                }
                if over {
                    play::close_room(&mut s, &shared_room);
                }
            }
        }
    }
}

/// Prices, events and dates change by time as well, so all phones hear about it.
fn clock(shared: Shared) {
    let mut turn = 0u64;
    loop {
        thread::sleep(Duration::from_secs(1));
        turn += 1;
        let mut file = None;
        {
            let mut s = locked(&shared);
            file = s.db.to_sync().or(file);
            if turn % 5 == 0 {
                tell_cfg(&mut s);
                play::new_season(&mut s);
                let n = s.links.len();
                s.all(&J::obj().with("t", "n").with("n", n));
            }
            if turn % 60 == 0 {
                let at = state::now();
                let players = s.online.len();
                s.graph.push_back((at, players));
                while s.graph.len() > 1440 {
                    s.graph.pop_front();
                }
                s.tries.retain(|_, l| l.back().map_or(false, |t| at - *t < state::DAY));
                s.invites.retain(|_, t| *t > at);
                login::clean(&mut s);
                guard::clean(&mut s);
                let old: Vec<String> = s.db.starting("l/").iter().map(|l| format!("l/{}", l.0)).collect();
                for key in old.iter().take(old.len().saturating_sub(3000)) {
                    s.db.delete(key);
                }
            }
        }
        // Waiting for the disk must not stop the game.
        if let Some(file) = file {
            let _ = file.sync_data();
        }
    }
}
pub fn tell_cfg(s: &mut State) {
    let message = play::cfg_message(s);
    let text = message.text();
    if text != s.sent_cfg {
        s.sent_cfg = text;
        s.all(&message);
    }
}

fn data_folder() -> PathBuf {
    PathBuf::from(std::env::var("TOTOYO_DATA").unwrap_or_else(|_| "data".into()))
}

fn main() -> io::Result<()> {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let data = data_folder();
    std::fs::create_dir_all(&data)?;
    let done = |result: Result<String, String>| match result {
        Ok(text) => println!("{}", text),
        Err(why) => {
            eprintln!("{}", why);
            std::process::exit(1);
        }
    };
    match (args.first().map(|a| &a[..]), args.len()) {
        (Some("run"), 1) => {}
        (Some("telegram"), 2) => {
            let mut token = String::new();
            io::stdin().read_line(&mut token)?;
            return Ok(done(login::set_up(&data, &args[1], token.trim())));
        }
        (Some("login"), 1) => return Ok(done(login::make_link(&data))),
        _ => {
            eprintln!("totoyo-server run\ntotoyo-server telegram USERNAME   (the token of the bot comes from the input)\ntotoyo-server login              a key for one login");
            std::process::exit(2);
        }
    }
    let db = store::Db::open(&data.join("game.db"))?;
    let content = content::Content::open(&data)?;
    let apps = app::Apps::open(&data)?;
    match content.take_shipped(&data) {
        Ok(Some(r)) => println!("Published update {} with the new files of this version", r),
        Ok(None) => {}
        Err(why) => eprintln!("The new files of this version could not be published: {}", why),
    }
    let shared: Shared = Arc::new(Mutex::new(State::open(db, content, apps)));
    {
        let s = locked(&shared);
        println!("{} players, {} things, update {}", s.users.len(), s.items.len(), s.content.revision());
        if s.content.list().is_none() {
            if let Ok(r) = s.content.publish("Welcome", &[]) {
                println!("Published update {}", r);
            }
        }
    }
    login::begin(&shared, &data);
    let listen = std::env::var("TOTOYO_LISTEN").unwrap_or_else(|_| "127.0.0.1:7788".into());
    let listener = TcpListener::bind(&listen)?;
    println!("Listening on {}", listen);
    let ticking = shared.clone();
    thread::spawn(move || clock(ticking));
    thread::spawn(move || watch::run(data));
    let playing = shared.clone();
    thread::spawn(move || matches(playing));
    for stream in listener.incoming() {
        let stream = match stream {
            Ok(s) => s,
            Err(_) => {
                thread::sleep(Duration::from_millis(50));
                continue;
            }
        };
        if OPEN.fetch_add(1, Ordering::Relaxed) >= MOST_CONNECTIONS {
            OPEN.fetch_sub(1, Ordering::Relaxed);
            continue;
        }
        let shared = shared.clone();
        let made = thread::Builder::new().stack_size(256 * 1024).spawn(move || {
            let _place = Place;
            let _ = serve(&shared, stream);
        });
        if made.is_err() {
            OPEN.fetch_sub(1, Ordering::Relaxed);
        }
    }
    Ok(())
}
