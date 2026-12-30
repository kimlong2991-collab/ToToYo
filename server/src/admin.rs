//! The dashboard: one page, and the actions behind it.
use crate::content::{self, Entry};
use crate::crypt;
use crate::json::J;
use crate::play::{self, locked, Shared};
use crate::rank;
use crate::state::*;
use crate::web::Request;
use std::io;
use std::path::Path;

const HOURS: i64 = 12;

/// Admins have their own file, so that the command line can change it while the server runs.
fn read_admins(data: &Path) -> J {
    std::fs::read_to_string(data.join("admins.json")).ok().and_then(|t| J::parse(&t)).unwrap_or_else(J::obj)
}
fn write_admins(data: &Path, admins: &J) -> io::Result<()> {
    let next = data.join("admins.new");
    std::fs::write(&next, admins.text())?;
    std::fs::rename(next, data.join("admins.json"))
}
pub fn make(data: &Path, name: &str, password: &str) -> Result<(), String> {
    if name.len() < 3 || name.len() > 24 || !name.bytes().all(|c| c.is_ascii_alphanumeric() || c == b'_') {
        return Err("The name needs 3 to 24 letters or numbers".into());
    }
    if password.len() < 10 {
        return Err("The password of an admin needs at least 10 signs".into());
    }
    if let Some(why) = play::password_problem(password, name) {
        return Err(why.into());
    }
    let mut admins = read_admins(data);
    admins.set(name, crypt::lock_password(password));
    write_admins(data, &admins).map_err(|e| e.to_string())
}

const PAGE: &str = include_str!("../web/index.html");
const SCRIPT: &str = include_str!("../web/app.js");
const STYLE: &str = include_str!("../web/style.css");
const VIEW: &str = include_str!("../web/show.js");

pub fn serve(shared: &Shared, r: &mut Request) -> io::Result<()> {
    const SAFE: &str = "Content-Security-Policy: default-src 'none'; script-src 'self'; style-src 'self' 'unsafe-inline'; img-src 'self' data: blob:; connect-src 'self'; form-action 'none'; frame-ancestors 'none'; base-uri 'none'\r\nCache-Control: no-store\r\n";
    match (&r.method[..], &r.path[..]) {
        ("GET", "/admin") => r.answer(200, "text/html; charset=utf-8", SAFE, PAGE.as_bytes()),
        ("GET", "/admin/app.js") => r.answer(200, "text/javascript; charset=utf-8", SAFE, SCRIPT.as_bytes()),
        ("GET", "/admin/style.css") => r.answer(200, "text/css; charset=utf-8", SAFE, STYLE.as_bytes()),
        ("GET", "/admin/show.js") => r.answer(200, "text/javascript; charset=utf-8", SAFE, VIEW.as_bytes()),
        ("GET", p) if p.starts_with("/admin/show/") => {
            // 3D models of the game. The name changes with what is inside, so a phone can keep them.
            let name = p["/admin/show/".len()..].to_string();
            let file = user_of(shared, r).and_then(|_| crate::show::FILES.iter().find(|f| f.0 == name));
            let keep = if name == "index.gz" { "no-cache" } else { "private, max-age=31536000, immutable" };
            match file {
                Some(f) => r.answer(200, if name.ends_with(".webp") { "image/webp" } else { "application/octet-stream" }, &format!("Cache-Control: {}\r\n", keep), f.1),
                None => r.answer(404, "text/plain", SAFE, b"Not found"),
            }
        }
        ("GET", "/admin/file") => {
            // Pictures and 3D models of the content folder, for the page only.
            let name = r.param("name");
            let who = user_of(shared, r);
            let data = who.and_then(|_| locked(shared).content.read(&name)).filter(|_| name.ends_with(".png") || name.ends_with(".glb"));
            match data {
                Some(d) => r.answer(200, if name.ends_with(".png") { "image/png" } else { "model/gltf-binary" }, SAFE, &d),
                None => r.answer(404, "text/plain", SAFE, b"Not found"),
            }
        }
        ("POST", p) if p.starts_with("/admin/api/") => {
            // Another website can neither set this sign nor read the answer.
            if r.header("x-totoyo") != "1" {
                return r.answer(403, "text/plain", SAFE, b"No");
            }
            let action = p["/admin/api/".len()..].to_string();
            api(shared, r, &action, SAFE)
        }
        _ => r.answer(404, "text/plain", SAFE, b"Not found"),
    }
}

fn user_of(shared: &Shared, r: &Request) -> Option<String> {
    let sum = crypt::hex(&crypt::sha256(r.cookie("totoyo").as_bytes()));
    let s = locked(shared);
    s.admins.get(&sum).filter(|a| a.1 > now()).map(|a| a.0.clone())
}

fn api(shared: &Shared, r: &mut Request, action: &str, safe: &str) -> io::Result<()> {
    let json = "application/json; charset=utf-8";
    let data = crate::data_folder();
    if action == "login" {
        let body = r.body(4096)?;
        let m = J::parse(&String::from_utf8_lossy(&body)).unwrap_or(J::Null);
        let ip = r.ip.clone();
        if !locked(shared).may("admin", &ip, 8, 15 * 60_000) || !locked(shared).may("admin", "all", 60, 15 * 60_000) {
            return r.answer(429, json, safe, br#"{"error":"Too many tries. Wait 15 minutes."}"#);
        }
        let (name, password) = (m.str("name").to_string(), m.str("pass").to_string());
        let lock = read_admins(&data).str(&name).to_string();
        let right = if lock.is_empty() || password.len() > 200 {
            crypt::waste_time("x");
            false
        } else {
            crypt::check_password(&password, &lock)
        };
        if !right {
            println!("wrong admin password from {}", ip);
            return r.answer(401, json, safe, br#"{"error":"Wrong name or password"}"#);
        }
        let token = crypt::random_hex(32);
        let mut s = locked(shared);
        s.admins.insert(crypt::hex(&crypt::sha256(token.as_bytes())), (name.clone(), now() + HOURS * 3_600_000));
        s.log(&name, format!("logged in from {}", ip));
        drop(s);
        let secure = if r.header("x-forwarded-proto") == "https" { "; Secure" } else { "" };
        let head = format!("{}Set-Cookie: totoyo={}; Path=/admin; HttpOnly; SameSite=Strict; Max-Age={}{}\r\n", safe, token, HOURS * 3600, secure);
        return r.answer(200, json, &head, J::obj().with("name", name).text().as_bytes());
    }
    let who = match user_of(shared, r) {
        Some(w) => w,
        None => return r.answer(401, json, safe, br#"{"error":"login"}"#),
    };
    let result = if action == "upload" {
        let name = r.param("name");
        let body = r.body(64 << 20)?;
        upload(shared, &who, &name, &body)
    } else if action == "app_upload" {
        let about = J::obj().with("package", r.param("package")).with("code", r.param("code").parse::<i64>().unwrap_or(0)).with("name", r.param("name"));
        let body = r.body(crate::app::LARGEST)?;
        crate::app::receive(&data, &body).and_then(|fresh| {
            let mut s = locked(shared);
            s.apps.put(&about, fresh, now(), r.param("anyway") == "1")?;
            s.log(&who, format!("uploaded app {} build {}", content::one_line(about.str("package"), 60), about.int("code")));
            crate::tell_cfg(&mut s);
            Ok(J::obj())
        })
    } else {
        let body = r.body(2 << 20)?;
        match J::parse(&String::from_utf8_lossy(&body)) {
            Some(m) => act(shared, r, &who, action, &m),
            None => Err("This is no JSON".into()),
        }
    };
    match result {
        Ok(j) => r.answer(200, json, safe, j.text().as_bytes()),
        Err(why) => r.answer(400, json, safe, J::obj().with("error", why).text().as_bytes()),
    }
}

fn upload(shared: &Shared, who: &str, name: &str, body: &[u8]) -> Result<J, String> {
    if !content::good_name(name) {
        return Err("Only small letters, numbers, _ - . and / in the name".into());
    }
    let good = match name.rsplit('.').next().unwrap_or("") {
        "png" => body.starts_with(b"\x89PNG"),
        "glb" => body.starts_with(b"glTF"),
        "txt" => std::str::from_utf8(body).is_ok(),
        _ => return Err("Only .png, .glb and .txt files".into()),
    };
    if !good {
        return Err("The file is not what its name says. A JPG with a new name does not work.".into());
    }
    let mut s = locked(shared);
    s.content.write(name, body).map_err(|e| e.to_string())?;
    s.log(who, format!("uploaded {}", name));
    s.refresh_items();
    Ok(J::obj())
}

fn short(s: &State, u: &User) -> J {
    let link = s.online.get(&u.id).and_then(|l| s.links.get(l));
    J::obj()
        .with("id", u.id)
        .with("name", &u.name[..])
        .with("coins", u.coins)
        .with("diamonds", u.diamonds)
        .with("rank", rank::name(rank::level_for(u.points)))
        .with("points", u.points)
        .with("on", link.map_or(0, |l| if l.in_match { 2 } else { 1 }))
        .with("ping", link.map_or(0, |l| l.ping))
        .with("seen", u.seen)
        .with("created", u.created)
        .with("banned", u.ban.is_some())
        .with("spent", u.spent)
}

/// Copies these fields if they have the right kind.
fn take(from: &J, keys: &[&str], to: &mut J) {
    for k in keys {
        match from.get(k) {
            J::Str(t) => to.set(k, content::one_line(t, 300)),
            J::Num(n) if *n >= 0.0 && *n < 1e14 => to.set(k, *n),
            J::Bool(b) => to.set(k, *b),
            _ => {}
        }
    }
}
fn texts(list: Vec<String>) -> Vec<J> {
    list.into_iter().map(J::from).collect()
}
fn color(text: &str) -> &str {
    if text.len() == 7 && text.starts_with('#') && text[1..].bytes().all(|c| c.is_ascii_hexdigit()) {
        text
    } else {
        "#e8a030"
    }
}
fn keep_cfg(s: &mut State) {
    let kept = s.cfg.clone();
    s.db.put("cfg", &kept);
}
/// The price and the prizes of the wheel or a box. The chance of a prize is its part of all weights.
fn read_chest(s: &State, m: &J) -> Result<J, String> {
    let mut b = J::obj().with("on", true).with("from", 0).with("until", 0);
    take(m, &["on", "from", "until"], &mut b);
    if m.int("one") < 1 || m.int("one") > 99_999 {
        return Err("The price must be 1 or more".into());
    }
    let mut prizes = Vec::new();
    for p in m.list("prizes").iter().take(12) {
        let (k, n, w) = (p.str("k"), p.int("n"), p.int("w"));
        let money = k == "coins" || k == "diamonds";
        if !money && !s.items.contains_key(k) {
            return Err(format!("There is no thing with the name {}", content::one_line(k, 40)));
        }
        if money && !(1..=99_999).contains(&n) {
            return Err("Coins and diamonds as a prize need a number".into());
        }
        if !(1..=100_000).contains(&w) {
            return Err("Every prize needs a chance of 1 or more".into());
        }
        prizes.push(J::obj().with("k", k).with("n", if money { n } else { 0 }).with("w", w));
    }
    if prizes.len() < 2 {
        return Err("There must be 2 prizes or more".into());
    }
    Ok(b.with("one", m.int("one")).with("money", if m.str("money") == "diamonds" { "diamonds" } else { "coins" }).with("prizes", prizes))
}
fn next_id(s: &State, prefix: &str) -> String {
    let most = s.db.starting(prefix).iter().filter_map(|(k, _)| k.parse::<u64>().ok()).max().unwrap_or(0);
    (most + 1).to_string()
}
fn all(s: &State, prefix: &str) -> J {
    J::from(s.db.starting(prefix).into_iter().map(|(id, j)| j.with("id", id)).collect::<Vec<_>>())
}

fn act(shared: &Shared, r: &Request, who: &str, action: &str, m: &J) -> Result<J, String> {
    let data = crate::data_folder();
    let done = Ok(J::obj());
    // Passwords take a while, so these do not hold the lock.
    if action == "admin_save" {
        make(&data, m.str("name"), m.str("pass"))?;
        locked(shared).log(who, format!("saved admin {}", m.str("name")));
        return done;
    }
    if action == "user_password" {
        let (id, pass) = (m.int("id") as u32, m.str("pass"));
        let name = locked(shared).users.get(&id).map(|u| u.name.clone()).ok_or("No such player")?;
        if let Some(why) = play::password_problem(pass, &name) {
            return Err(why.into());
        }
        let lock = crypt::lock_password(pass);
        let mut s = locked(shared);
        let old = match s.users.get_mut(&id) {
            Some(u) => {
                u.lock = lock;
                std::mem::take(&mut u.tokens)
            }
            None => return Err("No such player".into()),
        };
        for (h, _) in old {
            s.tokens.remove(&h);
        }
        s.save(id);
        s.log(who, format!("gave {} a new password", name));
        return done;
    }
    let mut guard = locked(shared);
    let s = &mut *guard;
    let at = now();
    let id = m.int("id") as u32;
    match action {
        "logout" => {
            let sum = crypt::hex(&crypt::sha256(r.cookie("totoyo").as_bytes()));
            s.admins.remove(&sum);
        }
        "me" => return Ok(J::obj().with("name", who)),
        "stats" => {
            let today = s.today(at);
            let days = (today - 13..=today).map(|d| s.db.get(&format!("s/{}", d)).unwrap_or_else(J::obj).with("day", d)).collect::<Vec<_>>();
            let step = (s.graph.len() / 200).max(1);
            let graph = s.graph.iter().step_by(step).map(|(t, n)| J::from(vec![J::from(*t), J::from(*n)])).collect::<Vec<_>>();
            let playing = s.links.values().filter(|l| l.in_match && l.user.is_some()).count();
            let pings: Vec<i64> = s.links.values().map(|l| l.ping).filter(|p| *p > 0).collect();
            let waiting = s.db.starting("o/").iter().filter(|(_, o)| o.str("state") == "waiting").count();
            return Ok(J::obj()
                .with("online", s.online.len())
                .with("connections", s.links.len())
                .with("playing", playing)
                .with("most", s.most_online)
                .with("users", s.users.len())
                .with("ping", if pings.is_empty() { 0 } else { pings.iter().sum::<i64>() / pings.len() as i64 })
                .with("waiting", waiting)
                .with("diamonds", s.users.values().map(|u| u.diamonds).sum::<i64>())
                .with("days", days)
                .with("graph", graph)
                .with("started", s.started)
                .with("revision", s.content.revision())
                .with("maintenance", s.cfg.on("maintenance"))
                .with("system", crate::watch::report(false)));
        }
        "vps" => return Ok(crate::watch::report(true)),
        "users" => {
            let q = m.str("q").trim().to_ascii_lowercase();
            let mut list: Vec<&User> = s.users.values().filter(|u| q.is_empty() || u.name.to_ascii_lowercase().contains(&q) || u.id.to_string().starts_with(&q)).filter(|u| !m.on("online") || s.online.contains_key(&u.id)).filter(|u| !m.on("banned") || u.ban.is_some()).collect();
            match m.str("sort") {
                "diamonds" => list.sort_by_key(|u| -u.diamonds),
                "points" => list.sort_by_key(|u| -u.points),
                "new" => list.sort_by_key(|u| -u.created),
                "spent" => list.sort_by_key(|u| -((u.spent * 100.0) as i64)),
                _ => list.sort_by_key(|u| (!s.online.contains_key(&u.id), -u.seen)),
            }
            let page = m.int("page").max(0) as usize;
            let rows = list.iter().skip(page * 50).take(50).map(|u| short(s, u)).collect::<Vec<_>>();
            return Ok(J::obj().with("total", list.len()).with("list", rows));
        }
        "user" => {
            let u = s.users.get(&id).ok_or("No such player")?;
            let names = |ids: &std::collections::BTreeSet<u32>| ids.iter().filter_map(|f| s.users.get(f)).map(|f| J::obj().with("id", f.id).with("name", &f.name[..]).with("on", s.online.contains_key(&f.id))).collect::<Vec<_>>();
            let link = s.online.get(&id).and_then(|l| s.links.get(l));
            return Ok(short(s, u)
                .with("owned", u.owned.iter().map(|k| J::from(&k[..])).collect::<Vec<_>>())
                .with("friends", names(&u.friends))
                .with("matches", u.all_matches)
                .with("wins", u.all_wins)
                .with("ban", u.ban.clone().unwrap_or_default())
                .with("note", &u.note[..])
                .with("ip", link.map_or("", |l| &l.ip[..]))
                .with("orders", s.db.starting("o/").into_iter().filter(|(_, o)| o.int("user") == id as i64).map(|(c, o)| o.with("id", c)).collect::<Vec<_>>()));
        }
        "user_money" => {
            let (coins, gems) = (m.int("coins"), m.int("diamonds"));
            let u = s.users.get_mut(&id).ok_or("No such player")?;
            u.add_coins(coins);
            u.add_diamonds(gems);
            let name = u.name.clone();
            s.save(id);
            s.send(id, &play::me_message(s, id));
            if gems > 0 || coins > 0 {
                let mut parts = Vec::new();
                if coins > 0 {
                    parts.push(format!("+{} coins", coins));
                }
                if gems > 0 {
                    parts.push(format!("+{} diamonds", gems));
                }
                s.send(id, &J::obj().with("t", "say").with("text", format!("A gift for you: {}", parts.join(", "))));
            }
            s.log(who, format!("{} ({}): {:+} coins, {:+} diamonds. {}", name, id, coins, gems, content::one_line(m.str("why"), 100)));
        }
        "user_item" => {
            let key = m.str("key").to_string();
            if !s.items.contains_key(&key) && !key.starts_with("title/") {
                return Err("There is no such thing".into());
            }
            let u = s.users.get_mut(&id).ok_or("No such player")?;
            if m.on("take") {
                u.owned.remove(&key);
            } else {
                u.owned.insert(key.clone());
            }
            let name = u.name.clone();
            s.save(id);
            s.send(id, &play::me_message(s, id));
            s.log(who, format!("{} {} {} {}", if m.on("take") { "took" } else { "gave" }, key, if m.on("take") { "from" } else { "to" }, name));
        }
        "user_ban" => {
            let why = content::one_line(m.str("why"), 100);
            let on = m.on("on");
            let u = s.users.get_mut(&id).ok_or("No such player")?;
            u.ban = if on { Some(why.clone()) } else { None };
            let name = u.name.clone();
            s.save(id);
            if on {
                if let Some(link) = s.online.get(&id).copied() {
                    s.close(link, &J::obj().with("t", "out").with("why", format!("This account is banned: {}", why)));
                }
            }
            s.log(who, format!("{} {}: {}", if on { "banned" } else { "freed" }, name, why));
        }
        "user_note" => {
            s.users.get_mut(&id).ok_or("No such player")?.note = content::one_line(m.str("note"), 300);
            s.save(id);
        }
        "user_delete" => {
            let name = s.users.get(&id).map(|u| u.name.clone()).ok_or("No such player")?;
            if m.str("name") != name {
                return Err("Write the exact name to delete the account".into());
            }
            play::delete_user(s, id);
            s.log(who, format!("deleted the account {} ({})", name, id));
        }
        "packs" => return Ok(J::obj().with("list", all(s, "p/")).with("payText", s.cfg.str("payText")).with("on", s.cfg.on("topup"))),
        "pack_save" => {
            let key = if m.str("id").is_empty() { next_id(s, "p/") } else { m.str("id").to_string() };
            let mut p = s.db.get(&format!("p/{}", key)).unwrap_or_else(|| J::obj().with("on", true).with("from", 0).with("until", 0).with("currency", "USD"));
            take(m, &["name", "price", "currency", "diamonds", "bonus", "tag", "on", "from", "until"], &mut p);
            if p.int("diamonds") < 1 || p.str("name").is_empty() {
                return Err("A pack needs a name and diamonds".into());
            }
            s.db.put(&format!("p/{}", key), &p);
            s.log(who, format!("saved pack {}: {} diamonds for {} {}", p.str("name"), p.int("diamonds"), p.get("price").text(), p.str("currency")));
        }
        "pack_delete" => {
            s.db.delete(&format!("p/{}", m.str("id")));
            s.log(who, format!("deleted pack {}", m.str("id")));
        }
        "orders" => {
            let mut list: Vec<J> = s.db.starting("o/").into_iter().filter(|(_, o)| m.str("state").is_empty() || o.str("state") == m.str("state")).map(|(c, o)| {
                let name = s.users.get(&(o.int("user") as u32)).map_or("(deleted)".to_string(), |u| u.name.clone());
                o.with("id", c).with("player", name)
            }).collect();
            list.sort_by_key(|o| -o.int("at"));
            list.truncate(300);
            return Ok(J::obj().with("list", list));
        }
        "order_close" => {
            play::settle_order(s, m.str("id"), m.on("paid"), who)?;
            s.log(who, format!("{} order {}", if m.on("paid") { "paid" } else { "refused" }, m.str("id")));
        }
        "shop" => {
            let sale = s.event("sale", 0);
            let list = s.items.iter().map(|(k, i)| {
                let (price, diamonds) = s.price(i, sale);
                J::obj().with("key", &k[..]).with("name", &i.name[..]).with("price", i.price).with("diamonds", i.diamonds).with("quality", i.quality).with("drawOnly", i.draw_only).with("on", i.on).with("from", i.from).with("until", i.until).with("nowPrice", price).with("nowDiamonds", diamonds).with("open", i.open(at)).with("changed", s.db.get(&format!("i/{}", k)).is_some())
            }).collect::<Vec<_>>();
            return Ok(J::obj().with("list", list).with("on", s.cfg.on("shop")).with("sale", sale));
        }
        "item_save" => {
            let keys: Vec<String> = m.list("keys").iter().map(|k| k.as_str().to_string()).filter(|k| s.items.contains_key(k)).collect();
            if keys.is_empty() {
                return Err("Nothing is chosen".into());
            }
            for key in &keys {
                let place = format!("i/{}", key);
                if m.on("reset") {
                    s.db.delete(&place);
                    continue;
                }
                let mut j = s.db.get(&place).unwrap_or_else(J::obj);
                take(m, &["on", "from", "until"], &mut j);
                for k in ["price", "diamonds"] {
                    if let J::Num(n) = m.get(k) {
                        j.set(k, (*n as i64).clamp(0, 99_999));
                    }
                }
                s.db.put(&place, &j);
            }
            s.refresh_items();
            s.log(who, format!("changed {}: {}", keys.join(", "), J::Obj(match m { J::Obj(l) => l.iter().filter(|(k, _)| k != "keys").cloned().collect(), _ => Vec::new() }).text()));
        }
        "cfg" => return Ok(s.cfg.clone().with("nowSeason", { let n = rank::season_on(s.cfg.list("seasons"), s.today(at)); J::obj().with("number", n.0).with("name", n.1).with("first", n.2).with("last", n.3) })),
        "cfg_save" => {
            let mut c = s.cfg.clone();
            take(m, &["maintenance", "motd", "minVersion", "register", "startCoins", "startDiamonds", "giftCoins", "giftDiamonds", "winDiamonds", "shop", "topup", "payText", "tz"], &mut c);
            for k in ["lucky0", "lucky1"] {
                let n = m.get(k);
                if n.has("chances") {
                    let chances: Vec<i64> = n.list("chances").iter().map(|v| v.as_int()).collect();
                    if chances.len() != 4 || chances.iter().any(|v| *v < 0) || chances.iter().sum::<i64>() != 100 {
                        return Err("The four chances must make 100 together".into());
                    }
                    if n.int("one") < 1 || n.int("ten") < 1 || n.int("sure") < 1 {
                        return Err("Prices and the sure prize must be 1 or more".into());
                    }
                    let mut l = c.get(k).clone();
                    take(n, &["on", "one", "ten", "sure", "from", "until"], &mut l);
                    l.set("chances", chances.iter().map(|v| J::from(*v)).collect::<Vec<_>>());
                    c.set(k, l);
                }
            }
            if m.has("seasons") {
                let mut list = Vec::new();
                for x in m.list("seasons") {
                    if x.int("number") < 1 || x.int("first") < 1 || x.int("last") < x.int("first") {
                        return Err("A season needs a number and its first and last day".into());
                    }
                    list.push(J::obj().with("number", x.int("number")).with("name", content::one_line(x.str("name"), 24)).with("first", x.int("first")).with("last", x.int("last")));
                }
                c.set("seasons", list);
            }
            s.cfg = c;
            let kept = s.cfg.clone();
            s.db.put("cfg", &kept);
            if s.cfg.on("maintenance") {
                let links: Vec<u64> = s.links.iter().filter(|(_, l)| l.user.is_some() && !l.in_match).map(|(k, _)| *k).collect();
                for l in links {
                    s.close(l, &J::obj().with("t", "no").with("why", "The server is under maintenance now."));
                }
            }
            s.log(who, format!("changed settings: {}", content::one_line(&m.text(), 200)));
        }
        "chests" => return Ok(J::obj().with("wheel", s.cfg.get("wheel").clone()).with("boxes", s.cfg.get("boxes").clone()).with("now", at)),
        "wheel_save" => {
            let wheel = read_chest(s, m)?;
            if wheel.list("prizes").len() < 4 || wheel.list("prizes").len() > 12 {
                return Err("The wheel needs 4 to 12 prizes".into());
            }
            s.cfg.set("wheel", wheel.with("free", m.on("free")));
            keep_cfg(s);
            s.log(who, "saved the lucky wheel".into());
        }
        "box_save" | "box_delete" => {
            let mut list = s.cfg.list("boxes").to_vec();
            let key = m.str("id").to_string();
            let place = list.iter().position(|b| b.str("id") == key);
            if action == "box_delete" {
                list.remove(place.ok_or("There is no such box")?);
            } else {
                let name = content::one_line(m.str("name"), 24);
                if name.is_empty() {
                    return Err("The box needs a name".into());
                }
                let b = read_chest(s, m)?.with("name", &name[..]).with("color", color(m.str("color")));
                match place {
                    Some(i) => list[i] = b.with("id", key),
                    None if list.len() >= 5 => return Err("At most 5 boxes. Turn one off or change it.".into()),
                    None => list.push(b.with("id", format!("b{}", at))),
                }
            }
            s.cfg.set("boxes", list);
            keep_cfg(s);
            s.log(who, format!("{} box {}", if action == "box_save" { "saved" } else { "deleted" }, if m.has("name") { m.str("name") } else { m.str("id") }));
        }
        "slides" => return Ok(J::obj().with("list", s.cfg.get("slides").clone()).with("app", s.cfg.on("appSlides")).with("now", at)),
        "slides_save" => {
            let mut list = Vec::new();
            for x in m.list("list").iter().take(8) {
                let mut b = J::obj().with("on", true).with("from", 0).with("until", 0);
                take(x, &["on", "from", "until"], &mut b);
                let (picture, item) = (x.str("picture"), x.str("item"));
                if !picture.is_empty() && s.content.read(picture).is_none() {
                    return Err("The picture of a slide is not there".into());
                }
                for (k, most) in [("title", 28), ("small", 24), ("button", 12), ("go", 40)] {
                    b.set(k, content::one_line(x.str(k), most));
                }
                if picture.is_empty() && b.str("title").is_empty() {
                    return Err("A slide needs a picture or a title".into());
                }
                list.push(b.with("picture", picture).with("item", if s.items.contains_key(item) { item } else { "" }).with("color", color(x.str("color"))));
            }
            let own = m.on("app") || list.is_empty();
            s.cfg.set("slides", list);
            s.cfg.set("appSlides", own);
            keep_cfg(s);
            s.log(who, "changed the slides of the lobby".into());
        }
        "pending" => {
            let (new, gone) = s.content.pending();
            return Ok(J::obj().with("new", texts(new)).with("gone", texts(gone)).with("revision", s.content.revision()));
        }
        "events" => return Ok(J::obj().with("list", all(s, "e/")).with("now", at)),
        "event_save" => {
            let key = if m.str("id").is_empty() { next_id(s, "e/") } else { m.str("id").to_string() };
            let mut e = s.db.get(&format!("e/{}", key)).unwrap_or_else(|| J::obj().with("on", true).with("from", 0).with("until", 0).with("value", 0));
            take(m, &["title", "text", "kind", "value", "coins", "diamonds", "color", "on", "from", "until"], &mut e);
            if e.str("title").is_empty() || !["news", "sale", "points", "coins", "bonus", "gift"].contains(&e.str("kind")) {
                return Err("An event needs a title and a kind".into());
            }
            if e.str("kind") == "sale" && e.int("value") > 90 {
                return Err("A sale can take away at most 90%".into());
            }
            s.db.put(&format!("e/{}", key), &e);
            s.log(who, format!("saved event {}", e.str("title")));
        }
        "event_delete" => {
            s.db.delete(&format!("e/{}", m.str("id")));
            s.log(who, format!("deleted event {}", m.str("id")));
        }
        "say" => {
            let text = content::one_line(m.str("text"), 90);
            if !text.is_empty() {
                s.all(&J::obj().with("t", "say").with("text", &text[..]));
                s.log(who, format!("said to all: {}", text));
            }
        }
        "files" => {
            let list = s.content.files().into_iter().map(|(n, size)| J::obj().with("name", n).with("size", size)).collect::<Vec<_>>();
            let published = s.content.list().unwrap_or_default();
            let cloud = s.content.cloud();
            let all = published.lines().filter_map(|l| l.strip_prefix("file=")).filter_map(|l| l.get(..64)).collect::<Vec<_>>();
            let there = all.iter().filter(|sum| cloud.files.contains(**sum)).count();
            let about = J::obj().with("url", &cloud.url[..]).with("error", &cloud.error[..]).with("there", there as i64).with("all", all.len() as i64);
            return Ok(J::obj().with("list", list).with("revision", s.content.revision()).with("cloud", about).with("published", published.clone()));
        }
        "file" => {
            let text = s.content.read(m.str("name")).and_then(|d| String::from_utf8(d).ok()).ok_or("This is no text file")?;
            return Ok(J::obj().with("text", text));
        }
        "file_save" => {
            let name = m.str("name");
            if !name.ends_with(".txt") {
                return Err("Only .txt files are texts".into());
            }
            s.content.write(name, m.str("text").replace('\r', "").as_bytes()).map_err(|_| "Only small letters, numbers, _ - . and / in the name")?;
            s.log(who, format!("wrote {}", name));
            s.refresh_items();
        }
        "file_delete" => {
            if content::NEEDED.contains(&m.str("name")) {
                return Err("The game does not start without this file. You can only replace it.".into());
            }
            if !s.content.delete(m.str("name")) {
                return Err("There is no such file".into());
            }
            s.log(who, format!("deleted {}", m.str("name")));
            s.refresh_items();
        }
        "entries" => {
            let list = s.content.entries().into_iter().map(|e| J::obj().with("file", &e.file[..]).with("kind", &e.kind[..]).with("fields", J::Obj(e.fields.into_iter().map(|(k, v)| (k, J::Str(v))).collect()))).collect::<Vec<_>>();
            return Ok(J::obj().with("list", list));
        }
        "entry_save" | "entry_delete" => {
            let (file, kind, entry_id) = (m.str("file"), m.str("kind"), m.str("entry"));
            let file = if file.is_empty() { "catalog-admin.txt" } else { file };
            if !["finish", "clothes", "hair", "blade", "sky", "pack", "drop", "season"].contains(&kind) {
                return Err("Unknown kind".into());
            }
            if entry_id.is_empty() || entry_id.len() > 24 || !entry_id.bytes().all(|c| c.is_ascii_lowercase() || c.is_ascii_digit()) {
                return Err("The id needs small letters and numbers only, at most 24".into());
            }
            let old = s.content.entries();
            let mut mine: Vec<&Entry> = old.iter().filter(|e| e.file == file).collect();
            let new;
            let place = mine.iter().position(|e| e.kind == kind && e.get("id") == entry_id);
            if action == "entry_delete" {
                mine.remove(place.ok_or("There is no such thing")?);
            } else {
                let mut fields = vec![("id".to_string(), entry_id.to_string())];
                if let J::Obj(l) = m.get("fields") {
                    for (k, v) in l {
                        let v = content::one_line(v.as_str(), 80);
                        if k != "id" && !v.is_empty() && k.bytes().all(|c| c.is_ascii_lowercase() || c.is_ascii_digit() || c == b'_') {
                            fields.push((k.clone(), v));
                        }
                    }
                }
                new = Entry { file: file.into(), kind: kind.into(), fields };
                if new.get("name").is_empty() {
                    return Err("It needs a name".into());
                }
                match place {
                    Some(i) => mine[i] = &new,
                    None => mine.push(&new),
                }
            }
            let text = content::write_catalog(&mine);
            s.content.write(file, text.as_bytes()).map_err(|e| e.to_string())?;
            s.log(who, format!("{} {}/{}", if action == "entry_save" { "saved" } else { "deleted" }, kind, entry_id));
            s.refresh_items();
        }
        "apps" => return Ok(J::obj().with("list", s.apps.list().clone())),
        "app_save" => {
            s.apps.change(m)?;
            s.log(who, format!("app {}: {}{}", content::one_line(m.str("package"), 60), if m.on("on") { "phones get it" } else { "off" }, if m.on("must") { ", everybody must update" } else { "" }));
            crate::tell_cfg(s);
        }
        "app_delete" => {
            s.apps.remove(m.str("package"))?;
            s.log(who, format!("deleted app {}", content::one_line(m.str("package"), 60)));
            crate::tell_cfg(s);
        }
        "publish" => {
            let news: Vec<String> = m.list("news").iter().map(|n| n.as_str().to_string()).collect();
            let revision = s.content.publish(m.str("title"), &news)?;
            s.refresh_items();
            s.log(who, format!("published update {}", revision));
            crate::tell_cfg(s);
            return Ok(J::obj().with("revision", revision));
        }
        "admins" => {
            let names = match read_admins(&data) {
                J::Obj(l) => l.into_iter().map(|(k, _)| J::from(k)).collect(),
                _ => Vec::new(),
            };
            return Ok(J::obj().with("list", names));
        }
        "admin_delete" => {
            let name = m.str("name");
            if name == who {
                return Err("You cannot delete yourself".into());
            }
            if let J::Obj(mut l) = read_admins(&data) {
                l.retain(|(k, _)| k != name);
                write_admins(&data, &J::Obj(l)).map_err(|e| e.to_string())?;
            }
            s.admins.retain(|_, a| a.0 != name);
            s.log(who, format!("deleted admin {}", name));
        }
        "log" => {
            let mut list = s.db.starting("l/").into_iter().map(|(_, j)| j).collect::<Vec<_>>();
            list.reverse();
            list.truncate(300);
            return Ok(J::obj().with("list", list));
        }
        _ => return Err("Unknown action".into()),
    }
    // Phones hear about new prices and events at once.
    crate::tell_cfg(s);
    done
}
