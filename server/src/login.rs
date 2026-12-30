//! Who may use the dashboard: one Telegram account. There are no names and passwords.
//!
//! The page asks for a login and gets a key that only this browser knows, and a word for the bot. The admin sends the word
//! to the bot (one touch), the bot sends back six numbers, and the page takes them together with its key. So a link that
//! somebody else sends to the admin opens nothing. Root on the VPS can also make a link that works once.
use crate::crypt;
use crate::json::J;
use crate::play::{locked, Shared};
use crate::state::{now, State};
use std::io::Write;
use std::path::Path;
use std::process::{Command, Stdio};
use std::thread;
use std::time::Duration;

const MINUTE: i64 = 60_000;
const WAIT: i64 = 5 * MINUTE;
const MOST_WAITING: usize = 50;
/// How long a browser stays logged in, with and without "remember".
const LONG: i64 = 30 * 24 * 60 * MINUTE;
const SHORT: i64 = 12 * 60 * MINUTE;

/// A browser that waits for its numbers.
pub struct Waiting {
    word: String,
    code: Option<String>, // its sum
    account: i64,         // who got it
    tries: u32,
    until: i64,
    ip: String,
}

#[derive(Clone)]
struct Bot {
    token: String,
    name: String,
    user: String,
}

fn sum(text: &str) -> String {
    crypt::hex(&crypt::sha256(text.as_bytes()))
}

fn bot(data: &Path) -> Option<Bot> {
    let j = J::parse(&std::fs::read_to_string(data.join("telegram.json")).ok()?)?;
    let b = Bot { token: j.str("token").into(), name: j.str("bot").into(), user: j.str("user").into() };
    (good_token(&b.token) && !b.name.is_empty() && !b.user.is_empty()).then(|| b)
}
fn good_token(t: &str) -> bool {
    t.len() < 100 && t.split_once(':').map_or(false, |(a, b)| !a.is_empty() && a.bytes().all(|c| c.is_ascii_digit()) && b.len() >= 20 && b.bytes().all(|c| c.is_ascii_alphanumeric() || c == b'_' || c == b'-'))
}

/// Asks Telegram. curl does the encryption; the token goes through its input, so it is in no list of programs.
fn telegram(token: &str, method: &str, body: &J, seconds: u32) -> Result<J, String> {
    let base = std::env::var("TOTOYO_TELEGRAM").unwrap_or_else(|_| "https://api.telegram.org".into());
    let quoted = body.text().replace('\\', "\\\\").replace('"', "\\\"");
    let config = format!("url = \"{}/bot{}/{}\"\nheader = \"Content-Type: application/json\"\ndata = \"{}\"\n", base, token, method, quoted);
    let mut child = Command::new("curl")
        .args(["-sS", "--connect-timeout", "10", "-m", &seconds.to_string(), "-K", "-"])
        .stdin(Stdio::piped())
        .stdout(Stdio::piped())
        .stderr(Stdio::piped())
        .spawn()
        .map_err(|e| format!("curl: {}", e))?;
    if let Some(mut to) = child.stdin.take() {
        let _ = to.write_all(config.as_bytes());
    }
    let out = child.wait_with_output().map_err(|e| e.to_string())?;
    let answer = J::parse(&String::from_utf8_lossy(&out.stdout)).unwrap_or(J::Null);
    if answer.on("ok") {
        return Ok(answer.get("result").clone());
    }
    let why = if answer.str("description").is_empty() { String::from_utf8_lossy(&out.stderr).trim().to_string() } else { answer.str("description").to_string() };
    Err(if why.is_empty() { "no clear answer, try again".into() } else { why.replace(token, "TOKEN") })
}

/// Command line: keeps the bot and who may log in.
pub fn set_up(data: &Path, user: &str, token: &str) -> Result<String, String> {
    let user = user.trim_start_matches('@');
    if user.len() < 4 || user.len() > 32 || !user.bytes().all(|c| c.is_ascii_alphanumeric() || c == b'_') {
        return Err("This is no Telegram username".into());
    }
    if !good_token(token) {
        return Err("This is no bot token. It looks like 123456789:AAH...".into());
    }
    let me = telegram(token, "getMe", &J::obj(), 20).map_err(|e| format!("Telegram says: {}", e))?;
    let hook = telegram(token, "getWebhookInfo", &J::obj(), 20).map_err(|e| format!("Telegram says: {}", e))?;
    if !hook.str("url").is_empty() {
        return Err(format!("@{} works for another program already. Make a new bot only for this.", me.str("username")));
    }
    let next = data.join("telegram.new");
    std::fs::write(&next, "").and_then(|_| private(&next)).map_err(|e| e.to_string())?;
    let all = J::obj().with("token", token).with("bot", me.str("username")).with("user", user);
    std::fs::write(&next, all.text()).and_then(|_| std::fs::rename(&next, data.join("telegram.json"))).map_err(|e| e.to_string())?;
    Ok(me.str("username").to_string())
}
fn private(file: &Path) -> std::io::Result<()> {
    use std::os::unix::fs::PermissionsExt;
    std::fs::set_permissions(file, std::fs::Permissions::from_mode(0o600))
}

/// Command line: a key for one login, good for ten minutes.
pub fn make_link(data: &Path) -> Result<String, String> {
    let key = crypt::random_hex(32);
    let file = data.join("login.key");
    std::fs::write(&file, format!("{} {}", sum(&key), now() + 10 * MINUTE)).and_then(|_| private(&file)).map_err(|e| e.to_string())?;
    Ok(key)
}

/// At the start: says in the log if the bot works, and forgets all logins if another account is the admin now.
pub fn begin(shared: &Shared, data: &Path) {
    let b = match bot(data) {
        Some(b) => b,
        None => return println!("Telegram login: not set up"),
    };
    {
        let mut s = locked(shared);
        let known = s.db.get("telegram").unwrap_or(J::Null);
        if known.has("id") && !known.str("user").eq_ignore_ascii_case(&b.user) {
            s.db.delete("telegram");
            for (key, _) in s.db.starting("k/") {
                s.db.delete(&format!("k/{}", key));
            }
        }
    }
    thread::spawn(move || match telegram(&b.token, "getMe", &J::obj(), 20) {
        Ok(_) => println!("Telegram login: @{} is ready", b.name),
        Err(why) => println!("Telegram login: PROBLEM: {}", why),
    });
}

/// A browser wants to come in.
pub fn start(shared: &Shared, data: &Path, ip: &str) -> Result<J, String> {
    let b = bot(data).ok_or("The Telegram login is not set up yet. On the VPS write: totoyo")?;
    let mut s = locked(shared);
    if !s.may("admin", ip, 12, 15 * MINUTE) {
        return Err("Too many tries. Wait 15 minutes.".into());
    }
    let at = now();
    s.waiting.retain(|_, w| w.until > at);
    if s.waiting.len() >= MOST_WAITING {
        return Err("Too many logins at once. Wait 5 minutes.".into());
    }
    let (key, word) = (crypt::random_hex(32), crypt::random_hex(16));
    s.waiting.insert(sum(&key), Waiting { word: word.clone(), code: None, account: 0, tries: 0, until: at + WAIT, ip: ip.into() });
    s.bot_problem.clear();
    if !s.bot_listens {
        s.bot_listens = true;
        let (shared, b) = (shared.clone(), b.clone());
        thread::spawn(move || listen(&shared, &b));
    }
    Ok(J::obj().with("key", key).with("word", word).with("bot", b.name).with("until", at + WAIT))
}

/// Has the bot sent the numbers?
pub fn look(s: &State, key: &str) -> Result<J, String> {
    let w = s.waiting.get(&sum(key)).filter(|w| w.until > now()).ok_or("This login is too old. Start again.")?;
    Ok(J::obj().with("sent", w.code.is_some()).with("problem", &s.bot_problem[..]))
}

/// Reads what the bot gets, but only while a browser waits.
fn listen(shared: &Shared, b: &Bot) {
    let mut offset = 0i64;
    loop {
        {
            let mut s = locked(shared);
            let at = now();
            s.waiting.retain(|_, w| w.until > at);
            if s.waiting.values().all(|w| w.code.is_some()) {
                s.bot_listens = false;
                return;
            }
        }
        let ask = J::obj().with("offset", offset).with("timeout", 20).with("allowed_updates", vec![J::from("message")]);
        match telegram(&b.token, "getUpdates", &ask, 35) {
            Ok(J::Arr(list)) => {
                locked(shared).bot_problem.clear();
                for u in &list {
                    offset = offset.max(u.int("update_id") + 1);
                    message(shared, b, u.get("message"));
                }
            }
            Ok(_) => thread::sleep(Duration::from_secs(2)),
            Err(why) => {
                println!("Telegram login: PROBLEM: {}", why);
                locked(shared).bot_problem = "Telegram does not answer the server. On the VPS write totoyo, then choose the login link.".into();
                thread::sleep(Duration::from_secs(3));
            }
        }
    }
}

/// The first login ties the admin to the number of the account: a username can go to somebody else one day, the number can not.
fn allowed(s: &State, b: &Bot, from: &J) -> bool {
    let known = s.db.get("telegram").unwrap_or(J::Null);
    if from.on("is_bot") || from.int("id") <= 0 {
        return false;
    }
    if known.has("id") {
        return known.int("id") == from.int("id");
    }
    from.str("username").eq_ignore_ascii_case(&b.user)
}

fn message(shared: &Shared, b: &Bot, m: &J) {
    let from = m.get("from");
    let word = match m.str("text").strip_prefix("/start ") {
        Some(w) if m.get("chat").str("type") == "private" => w.trim(),
        _ => return,
    };
    let (code, ip) = {
        let mut s = locked(shared);
        if !allowed(&s, b, from) {
            // No answer: a stranger does not learn what this bot is for.
            if s.may("stranger", "all", 20, 60 * MINUTE) {
                println!("Telegram login: refused for account {}", from.int("id"));
            }
            return;
        }
        let id = from.int("id");
        let at = now();
        let w = match s.waiting.values_mut().find(|w| w.word == word && w.until > at) {
            Some(w) => w,
            None => return,
        };
        let code = format!("{:06}", crypt::random_below(1_000_000));
        w.code = Some(sum(&format!("{} {}", id, code)));
        w.account = id;
        (code, w.ip.clone())
    };
    let text = format!("Login code: {}\n\nFor the ToToYo admin page, asked from the address {}. It is good for 5 minutes.\nIf this was not you, do nothing and give the code to nobody.", code, ip);
    let button = J::obj().with("text", "Copy code").with("copy_text", J::obj().with("text", &code[..]));
    let answer = J::obj().with("chat_id", from.int("id")).with("text", text).with("reply_markup", J::obj().with("inline_keyboard", vec![J::from(vec![button])]));
    if let Err(why) = telegram(&b.token, "sendMessage", &answer, 20) {
        println!("Telegram login: PROBLEM: {}", why);
        let mut s = locked(shared);
        s.bot_problem = "The bot could not send the code. Press START in Telegram again.".into();
        if let Some(w) = s.waiting.values_mut().find(|w| w.word == word) {
            w.code = None;
        }
    }
}

/// The numbers from Telegram. Gives the key for the cookie.
pub fn finish(s: &mut State, data: &Path, key: &str, code: &str, keep: bool, ip: &str, agent: &str) -> Result<(String, i64), String> {
    let b = bot(data).ok_or("The Telegram login is not set up yet")?;
    let at = now();
    let place = sum(key);
    let w = s.waiting.get_mut(&place).filter(|w| w.until > at).ok_or("This login is too old. Start again.")?;
    let right = w.code.clone().ok_or("Open Telegram and press START first")?;
    let id = w.account;
    w.tries += 1;
    if w.tries > 5 {
        s.waiting.remove(&place);
        return Err("Too many wrong codes. Start again.".into());
    }
    let code: String = code.chars().filter(|c| c.is_ascii_digit()).collect();
    if !crypt::same(sum(&format!("{} {}", id, code)).as_bytes(), right.as_bytes()) {
        return Err("Wrong code".into());
    }
    s.waiting.remove(&place);
    s.db.put("telegram", &J::obj().with("id", id).with("user", &b.user[..]));
    Ok(enter(s, "admin", keep, ip, agent))
}

/// The link that root made on the VPS.
pub fn finish_link(s: &mut State, data: &Path, key: &str, ip: &str, agent: &str) -> Result<(String, i64), String> {
    if !s.may("admin", ip, 12, 15 * MINUTE) {
        return Err("Too many tries. Wait 15 minutes.".into());
    }
    let file = data.join("login.key");
    let kept = std::fs::read_to_string(&file).unwrap_or_default();
    let (right, until) = kept.trim().split_once(' ').unwrap_or(("", "0"));
    if right.len() != 64 || until.parse::<i64>().unwrap_or(0) < now() || !crypt::same(sum(key).as_bytes(), right.as_bytes()) {
        return Err("This link was used already or is too old. Make a new one on the VPS.".into());
    }
    std::fs::remove_file(&file).map_err(|e| e.to_string())?;
    Ok(enter(s, "admin", true, ip, agent))
}

fn enter(s: &mut State, who: &str, keep: bool, ip: &str, agent: &str) -> (String, i64) {
    let token = crypt::random_hex(32);
    let at = now();
    let agent: String = agent.chars().filter(|c| !c.is_control()).take(200).collect();
    s.db.put(&format!("k/{}", sum(&token)), &J::obj().with("who", who).with("until", at + if keep { LONG } else { SHORT }).with("at", at).with("ip", ip).with("agent", agent));
    s.log(who, format!("logged in from {}{}", ip, if keep { ", for 30 days" } else { "" }));
    (token, if keep { LONG / 1000 } else { 0 })
}

pub fn who(s: &State, token: &str) -> Option<String> {
    if token.is_empty() {
        return None;
    }
    s.db.get(&format!("k/{}", sum(token))).filter(|k| k.int("until") > now()).map(|k| k.str("who").to_string())
}

/// All browsers that are logged in. id is a part of the sum and opens nothing.
pub fn list(s: &State, token: &str) -> Vec<J> {
    let mine = sum(token);
    let mut all: Vec<J> = s.db.starting("k/").into_iter().map(|(k, j)| J::obj().with("id", &k[..16.min(k.len())]).with("here", k == mine).with("at", j.int("at")).with("until", j.int("until")).with("ip", j.str("ip")).with("agent", j.str("agent"))).collect();
    all.sort_by_key(|j| -j.int("at"));
    all
}

/// Logs out one browser, or with "others" all but this one.
pub fn leave(s: &mut State, token: &str, id: &str) {
    let mine = sum(token);
    for (k, _) in s.db.starting("k/") {
        if (id == "others" && k != mine) || (id.len() == 16 && k.starts_with(id)) || (id.is_empty() && k == mine) {
            s.db.delete(&format!("k/{}", k));
        }
    }
}

pub fn clean(s: &mut State) {
    let at = now();
    for (k, j) in s.db.starting("k/") {
        if j.int("until") <= at {
            s.db.delete(&format!("k/{}", k));
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn tokens() {
        assert!(good_token("123456789:AAHabcdefghijklmnopqrstuvwxyz_-12"));
        assert!(!good_token("123456789") && !good_token("12\"3:AAHabcdefghijklmnopqrstuvwxyz") && !good_token("1:AAH\nurl = \"http://x\"aaaaaaaaaaaaaaaa"));
    }
}
