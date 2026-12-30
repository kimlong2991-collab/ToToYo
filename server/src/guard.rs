//! Against cheats. What the server decides by itself (money, prizes, damage, points) needs no trust. Here it remembers who
//! did what no honest phone does, so that the admin sees it, and acts by itself if the admin wants that.
//! A cheat can always lie about itself, so nobody is banned for one strange thing: points add up and fade away again.
use crate::crypt;
use crate::json::J;
use crate::state::*;

/// In one match this is enough to be thrown out.
pub const KICK: i64 = 10;
const BAN: f64 = 40.0;
const HALF: f64 = 3.0 * DAY as f64; // after this time half of the points are left
const SALT: &str = "ToToYo guard 1";

/// Something strange that a player did.
#[derive(Clone)]
pub struct Mark {
    pub user: u32,
    pub kind: &'static str,
    pub points: i64,
    pub text: String,
}

/// What the app says about itself when it logs in.
#[derive(Clone, Copy, PartialEq, Debug)]
pub enum App {
    /// Older than 0.31, or somebody who only speaks like the app.
    Silent,
    Good,
    /// On an iPhone. There the signature belongs to whoever installed the app, so it proves nothing.
    Apple,
    /// Signed with a key that is not known here.
    Changed,
    /// A debugger or a tool for cheats is in it. Which one, as bits.
    Tools(i64),
    /// The answer does not fit to the question.
    Wrong,
}

pub fn answer(nonce: &str, key: &str, bits: i64) -> String {
    crypt::hex(&crypt::sha256(format!("{}|{}|{}|{}", nonce, key, bits, SALT).as_bytes()))
}

fn plain(key: &str) -> String {
    key.chars().filter(|c| c.is_ascii_hexdigit()).collect::<String>().to_ascii_lowercase()
}
/// Keys of the apps on this server, and those that the admin wrote down (Google Play has its own).
fn known_keys(s: &State) -> Vec<String> {
    let mut all: Vec<String> = s.cfg.get("guard").list("keys").iter().map(|k| plain(k.as_str())).filter(|k| k.len() == 64).collect();
    if let J::Obj(apps) = s.apps.list() {
        all.extend(apps.iter().map(|(_, a)| a.str("key").to_string()));
    }
    all
}

pub fn read_app(s: &State, nonce: &str, app: &J) -> App {
    if !app.has("proof") {
        return App::Silent;
    }
    let (key, bits) = (app.str("key"), app.int("bits"));
    if nonce.is_empty() || !crypt::same(app.str("proof").as_bytes(), answer(nonce, key, bits).as_bytes()) {
        return App::Wrong;
    }
    if bits != 0 {
        return App::Tools(bits);
    }
    if key == "ios" {
        return App::Apple;
    }
    let known = known_keys(s);
    if known.is_empty() || known.iter().any(|k| *k == plain(key)) {
        App::Good
    } else {
        App::Changed
    }
}
/// Open for iPhones, also when only known apps may come in. So it is until the admin says something else.
fn iphones(s: &State) -> bool {
    let rules = s.cfg.get("guard");
    !rules.has("ios") || rules.on("ios")
}
/// Why this app may not come in, if the admin wants only real ones.
pub fn refuses(s: &State, app: App) -> Option<&'static str> {
    if s.cfg.get("guard").str("app") != "block" {
        return None;
    }
    match app {
        App::Good => None,
        // Somebody could say this without having one, so the admin can close this door too.
        App::Apple if iphones(s) => None,
        App::Apple => Some("The game is closed for iPhones right now."),
        App::Silent => Some("This version is too old for the server. Please install the newest version of the game."),
        App::Tools(_) => Some("Close other tools and start the game again."),
        App::Changed | App::Wrong => Some("This is not the real game. Please install it from the official page."),
    }
}
pub fn mark_app(user: u32, app: App) -> Option<Mark> {
    let (kind, points, text) = match app {
        App::Silent | App::Good | App::Apple => return None,
        App::Tools(bits) => ("tools", 12, format!("{} in the app", [(1, "debugger"), (2, "hook tool"), (4, "cheat tool")].iter().filter(|b| bits & b.0 != 0).map(|b| b.1).collect::<Vec<_>>().join(", "))),
        App::Changed => ("app", 6, "the app is signed by somebody else".to_string()),
        App::Wrong => ("app", 6, "the app gave a wrong answer".to_string()),
    };
    Some(Mark { user, kind, points, text })
}

pub fn faded(score: f64, passed: i64) -> f64 {
    score * 0.5f64.powf(passed.max(0) as f64 / HALF)
}

/// Writes it down. Says true if this player was banned for it.
pub fn note(s: &mut State, m: Mark) -> bool {
    let at = now();
    let key = format!("g/{}", m.user);
    let mut j = s.db.get(&key).unwrap_or_else(J::obj);
    let number = |j: &J| if let J::Num(n) = j.get("score") { *n } else { 0.0 };
    // The same thing again within ten seconds is one thing.
    let last = j.list("list").last().cloned().unwrap_or(J::Null);
    if last.str("kind") == m.kind && at - last.int("at") < 10_000 && m.kind != "move" {
        return false;
    }
    let score = faded(number(&j), at - j.int("at")) + m.points as f64;
    let mut list = j.list("list").to_vec();
    list.push(J::obj().with("at", at).with("kind", m.kind).with("text", &m.text[..]).with("points", m.points));
    let more = list.len().saturating_sub(30);
    j.set("list", list.split_off(more));
    j.set("score", score);
    j.set("at", at);
    j.set("times", j.int("times") + 1);
    s.db.put(&key, &j);
    println!("guard: {} {} {} ({:.0})", m.user, m.kind, m.text, score);
    let rules = s.cfg.get("guard").clone();
    if rules.str("auto") == "ban" && score >= BAN {
        let days = rules.int("days").clamp(1, 365);
        ban(s, m.user, "Cheating", days);
        s.log("guard", format!("banned {} for {} days", m.user, days));
        return true;
    }
    false
}

/// days 0: for ever.
pub fn ban(s: &mut State, id: u32, why: &str, days: i64) {
    if let Some(u) = s.users.get_mut(&id) {
        u.ban = Some(why.into());
        u.ban_until = if days > 0 { now() + days * DAY } else { 0 };
    } else {
        return;
    }
    s.save(id);
    if let Some(link) = s.online.get(&id).copied() {
        s.close(link, &J::obj().with("t", "out").with("why", ban_text(why, if days > 0 { now() + days * DAY } else { 0 })));
    }
}
pub fn ban_text(why: &str, until: i64) -> String {
    let mut text = if why.is_empty() { "This account is banned.".to_string() } else { format!("This account is banned: {}", why) };
    if until > 0 {
        let left = (until - now()).max(0);
        text += &if left > DAY { format!(". {} days left.", left / DAY + 1) } else { format!(". {} hours left.", left / 3_600_000 + 1) };
    }
    text
}

/// Everybody with points, the worst first.
pub fn list(s: &State) -> Vec<J> {
    let at = now();
    let mut all: Vec<(f64, J)> = s
        .db
        .starting("g/")
        .into_iter()
        .filter_map(|(id, j)| {
            let u = s.users.get(&id.parse().ok()?)?;
            let score = faded(if let J::Num(n) = j.get("score") { *n } else { 0.0 }, at - j.int("at"));
            Some((score, J::obj().with("id", u.id).with("name", &u.name[..]).with("score", (score * 10.0).round() / 10.0).with("times", j.int("times")).with("list", j.get("list").clone()).with("banned", u.ban.is_some()).with("until", u.ban_until).with("on", s.online.contains_key(&u.id)).with("matches", u.all_matches).with("wins", u.all_wins)))
        })
        .collect();
    all.sort_by(|a, b| b.0.partial_cmp(&a.0).unwrap_or(std::cmp::Ordering::Equal));
    all.truncate(200);
    all.into_iter().map(|a| a.1).collect()
}

/// Old ones go away by themselves.
pub fn clean(s: &mut State) {
    let at = now();
    for (id, j) in s.db.starting("g/") {
        if faded(if let J::Num(n) = j.get("score") { *n } else { 0.0 }, at - j.int("at")) < 0.3 {
            s.db.delete(&format!("g/{}", id));
        }
    }
}

/// A clock that runs faster than time makes everything in the game faster.
#[derive(Clone, Copy, Default)]
pub struct Clock {
    phone: i64,
    here: i64,
}
impl Clock {
    pub fn tick(&mut self, phone: i64, here: i64) -> bool {
        let (a, b) = (phone - self.phone, here - self.here);
        if self.here == 0 || a < 0 {
            *self = Clock { phone, here };
            return false;
        }
        if b < 45_000 {
            return false;
        }
        *self = Clock { phone, here };
        a as f64 > b as f64 * 1.12 + 2_500.0
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn clock() {
        let mut c = Clock::default();
        let run = |c: &mut Clock, speed: f64| (1..40).filter(|i| c.tick((i * 15_000) as i64 * (speed * 100.0) as i64 / 100, 1_000_000 + i * 15_000)).count();
        assert_eq!(run(&mut c, 1.0), 0);
        assert!(run(&mut Clock::default(), 1.5) > 5);
        assert_eq!(run(&mut Clock::default(), 0.5), 0);
        assert!((faded(8.0, HALF as i64) - 4.0).abs() < 0.01);
    }
}
