//! Everything that the server knows: players, prices, events, orders. One lock guards it all; slow work happens outside.
use crate::app::Apps;
use crate::content::Content;
use crate::login::Waiting;
use crate::crypt;
use crate::json::J;
use crate::room::{Chair, SharedRoom};
use crate::store::Db;
use std::collections::{BTreeMap, BTreeSet, HashMap, VecDeque};
use std::net::TcpStream;
use std::sync::mpsc::SyncSender;
use std::sync::Arc;
use std::time::{SystemTime, UNIX_EPOCH};

pub const MOST_FRIENDS: usize = 300;
pub const MOST_MONEY: i64 = 9_999_999;
pub const DAY: i64 = 86_400_000;

pub fn now() -> i64 {
    SystemTime::now().duration_since(UNIX_EPOCH).map_or(0, |d| d.as_millis() as i64)
}

pub struct User {
    pub id: u32,
    pub name: String,
    pub lock: String, // the password, stretched
    pub created: i64,
    pub seen: i64,
    pub coins: i64,
    pub diamonds: i64,
    pub ban: Option<String>,
    pub ban_until: i64, // 0: for ever
    pub owned: BTreeSet<String>,
    pub friends: BTreeSet<u32>,
    pub asks: BTreeSet<u32>, // who wants to be a friend
    pub asked: BTreeSet<u32>,
    pub blocked: BTreeSet<u32>,
    pub last: J, // who was in the last match
    pub tokens: Vec<(String, i64)>, // sums of the login keys, and until when they work
    pub look: String,               // what is worn, for the app
    pub season: i64,
    pub points: i64,
    pub best: i64,
    pub matches: i64,
    pub wins: i64,
    pub kills: i64,
    pub all_wins: i64,
    pub all_matches: i64,
    pub past: BTreeMap<i64, i64>,
    pub gift_day: i64,
    pub free_day: i64,
    pub spin_day: i64, // the free turn of the wheel
    pub since: [i64; 2], // draws without a good prize: coins, diamonds
    pub wins_day: (i64, i64),
    pub claimed: BTreeSet<String>, // gifts of events
    pub spent: f64,
    pub active_day: i64,
    pub note: String,
    // Not kept:
    pub started: i64, // the match that runs
}

fn ids(j: &[J]) -> BTreeSet<u32> {
    j.iter().map(|v| v.as_int() as u32).collect()
}
fn list<T: Into<J> + Clone>(set: &BTreeSet<T>) -> Vec<J> {
    set.iter().cloned().map(Into::into).collect()
}

impl User {
    pub fn new(id: u32, name: &str, lock: String, coins: i64, diamonds: i64) -> User {
        User::read(&J::obj().with("id", id).with("name", name).with("lock", lock).with("created", now()).with("seen", now()).with("coins", coins).with("diamonds", diamonds))
    }
    pub fn read(j: &J) -> User {
        User {
            id: j.int("id") as u32,
            name: j.str("name").into(),
            lock: j.str("lock").into(),
            created: j.int("created"),
            seen: j.int("seen"),
            coins: j.int("coins"),
            diamonds: j.int("diamonds"),
            ban: if j.has("ban") { Some(j.str("ban").into()) } else { None },
            ban_until: j.int("banUntil"),
            owned: j.list("owned").iter().map(|k| k.as_str().to_string()).collect(),
            friends: ids(j.list("friends")),
            asks: ids(j.list("asks")),
            asked: ids(j.list("asked")),
            blocked: ids(j.list("blocked")),
            last: j.get("last").clone(),
            tokens: j.list("tokens").iter().map(|t| (t.str("h").to_string(), t.int("u"))).collect(),
            look: j.str("look").into(),
            season: j.int("season"),
            points: j.int("points"),
            best: j.int("best"),
            matches: j.int("matches"),
            wins: j.int("wins"),
            kills: j.int("kills"),
            all_wins: j.int("allWins"),
            all_matches: j.int("allMatches"),
            past: match j.get("past") {
                J::Obj(l) => l.iter().filter_map(|(k, v)| Some((k.parse().ok()?, v.as_int()))).collect(),
                _ => BTreeMap::new(),
            },
            gift_day: j.int("giftDay"),
            spin_day: j.int("spinDay"),
            free_day: j.int("freeDay"),
            since: [j.int("since0"), j.int("since1")],
            wins_day: (j.int("winsDay"), j.int("winsToday")),
            claimed: j.list("claimed").iter().map(|k| k.as_str().to_string()).collect(),
            spent: match j.get("spent") {
                J::Num(n) => *n,
                _ => 0.0,
            },
            active_day: j.int("activeDay"),
            note: j.str("note").into(),
            started: 0,
        }
    }
    pub fn record(&self) -> J {
        let mut j = J::obj()
            .with("id", self.id)
            .with("name", &self.name[..])
            .with("lock", &self.lock[..])
            .with("created", self.created)
            .with("seen", self.seen)
            .with("coins", self.coins)
            .with("diamonds", self.diamonds)
            .with("owned", list(&self.owned))
            .with("blocked", list(&self.blocked))
            .with("last", self.last.clone())
            .with("friends", list(&self.friends))
            .with("asks", list(&self.asks))
            .with("asked", list(&self.asked))
            .with("tokens", self.tokens.iter().map(|(h, u)| J::obj().with("h", &h[..]).with("u", *u)).collect::<Vec<_>>())
            .with("look", &self.look[..])
            .with("season", self.season)
            .with("points", self.points)
            .with("best", self.best)
            .with("matches", self.matches)
            .with("wins", self.wins)
            .with("kills", self.kills)
            .with("allWins", self.all_wins)
            .with("allMatches", self.all_matches)
            .with("past", J::Obj(self.past.iter().map(|(k, v)| (k.to_string(), (*v).into())).collect()))
            .with("giftDay", self.gift_day)
            .with("spinDay", self.spin_day)
            .with("freeDay", self.free_day)
            .with("since0", self.since[0])
            .with("since1", self.since[1])
            .with("winsDay", self.wins_day.0)
            .with("winsToday", self.wins_day.1)
            .with("claimed", list(&self.claimed))
            .with("spent", self.spent)
            .with("activeDay", self.active_day)
            .with("note", &self.note[..]);
        if let Some(why) = &self.ban {
            j.set("ban", &why[..]);
            j.set("banUntil", self.ban_until);
        }
        j
    }
    pub fn add_coins(&mut self, n: i64) {
        self.coins = self.coins.saturating_add(n).clamp(0, MOST_MONEY);
    }
    pub fn add_diamonds(&mut self, n: i64) {
        self.diamonds = self.diamonds.saturating_add(n).clamp(0, MOST_MONEY);
    }
}

pub enum Out {
    Text(String),
    Data(Arc<Vec<u8>>), // a finished frame
    Pong(Vec<u8>),
    Close(String), // the last message
}

/// The connection of one phone.
pub struct Link {
    pub tx: SyncSender<Out>,
    pub stream: Option<TcpStream>,
    pub user: Option<u32>,
    pub in_match: bool,
    pub ip: String,
    pub ping: i64,
    pub chair: Chair,
    pub wears: String, // clothes that others see in a match
    pub nonce: String, // the question for the app, see guard.rs
    pub app: crate::guard::App,
    pub clock: crate::guard::Clock,
}

pub struct Party {
    pub leader: u32,
    pub members: Vec<u32>,
}

#[derive(Clone)]
pub struct Item {
    pub name: String,
    pub price: i64,
    pub diamonds: i64,
    pub quality: usize,
    pub draw_only: bool,
    pub on: bool,
    pub from: i64,
    pub until: i64,
    pub base: (i64, i64),
}
impl Item {
    pub fn open(&self, at: i64) -> bool {
        self.on && in_time(self.from, self.until, at)
    }
}
/// 0 means no limit.
pub fn in_time(from: i64, until: i64, at: i64) -> bool {
    (from == 0 || at >= from) && (until == 0 || at < until)
}
pub fn active(j: &J, at: i64) -> bool {
    j.on("on") && in_time(j.int("from"), j.int("until"), at)
}

pub struct State {
    pub db: Db,
    pub users: HashMap<u32, User>,
    pub names: HashMap<String, u32>,
    pub tokens: HashMap<String, u32>,
    pub links: HashMap<u64, Link>,
    pub online: HashMap<u32, u64>, // player to connection
    pub parties: HashMap<u32, Party>,
    pub party_of: HashMap<u32, u32>,
    pub invites: HashMap<(u32, u32), i64>, // from, to
    pub rooms: Vec<SharedRoom>,
    pub seats: HashMap<u32, (SharedRoom, usize)>, // player to match
    pub cfg: J,
    pub items: BTreeMap<String, Item>,
    pub content: Content,
    pub apps: Apps,
    pub waiting: HashMap<String, Waiting>, // browsers that want to log in to the dashboard, see login.rs
    pub bot_listens: bool,
    pub bot_problem: String,
    pub tries: HashMap<String, VecDeque<i64>>,
    pub graph: VecDeque<(i64, usize)>,
    pub most_online: usize,
    pub next: u64,
    pub sent_cfg: String,
    pub started: i64,
}

fn prizes(list: &[(&str, i64, i64)]) -> Vec<J> {
    list.iter().map(|(k, n, w)| J::obj().with("k", *k).with("n", *n).with("w", *w)).collect()
}
fn chest(id: &str, name: &str, color: &str, one: i64, money: &str, prizes: Vec<J>) -> J {
    J::obj().with("id", id).with("name", name).with("color", color).with("one", one).with("money", money).with("prizes", prizes).with("on", true).with("from", 0).with("until", 0)
}

/// More do not fit on the screen of the game.
pub const MOST_BOXES: usize = 10;
/// Pictures that open one after the other when the game starts.
pub const MOST_ADS: usize = 5;

/// Effects of the game data, see content/effects. A phone without one shows the box without it.
fn styled(b: J, kind: &str, open: &str, back: &str, win: &str) -> J {
    let mut style = J::obj().with("box", kind).with("open", open);
    for (k, v) in [("back", back), ("win", win)] {
        if !v.is_empty() {
            style.set(k, v);
        }
    }
    b.with("style", style)
}

fn usual_boxes() -> Vec<J> {
    let khmer = prizes(&[("diamonds", 25, 42), ("finish/duobluewhite", 0, 16), ("finish/duogoldblack", 0, 14), ("finish/duogreenblack", 0, 12), ("pack/royal", 0, 10), ("finish/khmerdragon", 0, 6)]);
    let angkor = prizes(&[("coins", 200, 40), ("finish/duopinkwhite", 0, 20), ("finish/duopurpleblack", 0, 16), ("finish/duoredblack", 0, 14), ("diamonds", 15, 6), ("outfit/sunking", 0, 4)]);
    let sakura = prizes(&[("coins", 150, 40), ("hair/rose", 0, 16), ("drop/sakura", 0, 16), ("finish/duobluewhite", 0, 12), ("outfit/sakura", 0, 10), ("charm/lotus", 0, 6)]);
    let dragon = prizes(&[("diamonds", 20, 40), ("finish/duogoldblack", 0, 24), ("finish/duogreenblack", 0, 16), ("pack/royal", 0, 10), ("finish/duopinkwhite", 0, 6), ("finish/duopurpleblack", 0, 4)]);
    let moon = prizes(&[("coins", 150, 38), ("charm/lantern", 0, 18), ("finish/duoredblack", 0, 16), ("charm/moon", 0, 12), ("hair/silver", 0, 10), ("finish/duobluewhite", 0, 6)]);
    let star = prizes(&[("diamonds", 15, 40), ("finish/duogoldblack", 0, 18), ("finish/duogreenblack", 0, 16), ("finish/duopinkwhite", 0, 12), ("hair/star", 0, 8), ("finish/duopurpleblack", 0, 6)]);
    vec![
        styled(chest("khmerdragon", "Khmer Dragon Box", "#1e50e0", 90, "diamonds", khmer), "naga", "dragon", "thunder", "firework"),
        styled(chest("angkor", "Angkor Treasure", "#d08a2c", 600, "coins", angkor), "temple", "unlock", "", "mandala"),
        styled(chest("sakura", "Sakura Box", "#ff7ab8", 400, "coins", sakura), "lotus", "float", "sakurawind", ""),
        styled(chest("dragon", "Dragon Box", "#ff5a28", 60, "diamonds", dragon), "egg", "burst", "", "firework"),
        styled(chest("moon", "Moon Lantern", "#8a5aff", 500, "coins", moon), "lantern", "spin", "", ""),
        styled(chest("star", "Star Crystal", "#3ac0ff", 45, "diamonds", star), "crystal", "unlock", "starriver", ""),
    ]
}

/// Boxes that came with a new version. An older server gets each of them once: one that the admin changed or deleted
/// later stays as it is. A box without its own look gets the new one.
fn add_new_boxes(cfg: &mut J) {
    let mut list = cfg.list("boxes").to_vec();
    let mut first = 0;
    for new in usual_boxes() {
        match list.iter().position(|b| b.str("id") == new.str("id")) {
            Some(i) => {
                if !list[i].has("style") {
                    list[i].set("style", new.get("style").clone());
                }
            }
            None if ["sakura", "dragon"].contains(&new.str("id")) || list.len() >= MOST_BOXES => {}
            None => {
                list.insert(first, new);
                first += 1;
            }
        }
    }
    cfg.set("boxes", list);
}

pub fn usual_cfg() -> J {
    let lucky = |one: i64, ten: i64, sure: i64, c: [i64; 4]| {
        J::obj().with("on", true).with("one", one).with("ten", ten).with("sure", sure).with("chances", c.iter().map(|n| J::from(*n)).collect::<Vec<_>>()).with("from", 0).with("until", 0)
    };
    J::obj()
        .with("tz", 420)
        .with("maintenance", false)
        .with("motd", "")
        .with("minVersion", "0.16.0")
        .with("guard", J::obj().with("auto", "kick").with("days", 7).with("app", "note").with("keys", Vec::<J>::new()))
        .with("register", true)
        .with("startCoins", 1000)
        .with("startDiamonds", 100)
        .with("giftCoins", 200)
        .with("giftDiamonds", 5)
        .with("winDiamonds", 5)
        .with("shop", true)
        .with("topup", true)
        .with("payText", "Send the money, then write the code of your order in the message.")
        .with("lucky0", lucky(100, 900, 50, [62, 28, 8, 2]))
        .with("lucky1", lucky(40, 360, 10, [0, 60, 30, 10]))
        .with("seasons", Vec::new())
        .with(
            "wheel",
            J::obj().with("on", true).with("money", "coins").with("one", 200).with("free", true).with("from", 0).with("until", 0).with(
                "prizes",
                prizes(&[("coins", 50, 30), ("diamonds", 2, 16), ("coins", 150, 22), ("finish/duoredblack", 0, 6), ("coins", 100, 12), ("diamonds", 20, 3), ("hair/flame", 0, 8), ("finish/duobluewhite", 0, 3)]),
            ),
        )
        .with("boxes", usual_boxes())
        .with("newBoxes", 1)
        .with("ads", Vec::new())
        .with("appAds", true)
        .with("slides", Vec::new())
        .with("appSlides", true)
}

impl State {
    pub fn open(mut db: Db, content: Content, apps: Apps) -> State {
        let mut cfg = usual_cfg();
        if let Some(J::Obj(kept)) = db.get("cfg") {
            let old = !kept.iter().any(|(k, _)| k == "newBoxes");
            for (k, v) in kept {
                cfg.set(&k, v);
            }
            if old {
                add_new_boxes(&mut cfg);
                cfg.set("newBoxes", 1);
                db.put("cfg", &cfg);
            }
        } else {
            // The first start: some packs to begin with. The admin changes them.
            for (i, (usd, gems, more)) in [(0.99, 100, 0), (2.99, 320, 20), (4.99, 550, 50), (9.99, 1150, 150), (19.99, 2400, 400), (49.99, 6200, 1300)].iter().enumerate() {
                let pack = J::obj().with("name", format!("{} diamonds", gems)).with("price", *usd).with("currency", "USD").with("diamonds", *gems).with("bonus", *more).with("on", true).with("from", 0).with("until", 0);
                db.put(&format!("p/{}", i + 1), &pack);
            }
            db.put("cfg", &cfg);
        }
        let mut s = State {
            users: HashMap::new(),
            names: HashMap::new(),
            tokens: HashMap::new(),
            links: HashMap::new(),
            online: HashMap::new(),
            parties: HashMap::new(),
            party_of: HashMap::new(),
            invites: HashMap::new(),
            rooms: Vec::new(),
            seats: HashMap::new(),
            cfg,
            items: BTreeMap::new(),
            apps,
            content,
            waiting: HashMap::new(),
            bot_listens: false,
            bot_problem: String::new(),
            tries: HashMap::new(),
            graph: VecDeque::new(),
            most_online: 0,
            next: 1,
            sent_cfg: String::new(),
            started: now(),
            db,
        };
        for (_, j) in s.db.starting("u/") {
            let user = User::read(&j);
            s.names.insert(user.name.to_ascii_lowercase(), user.id);
            for (h, _) in &user.tokens {
                s.tokens.insert(h.clone(), user.id);
            }
            s.users.insert(user.id, user);
        }
        s.refresh_items();
        s
    }

    /// What is inside the app, then the download, then what the admin changed.
    pub fn refresh_items(&mut self) {
        let mut items = BTreeMap::new();
        let item = |name: &str, price: i64, diamonds: i64, quality: usize, draw_only: bool| Item { name: name.into(), price, diamonds, quality, draw_only, on: true, from: 0, until: 0, base: (price, diamonds) };
        if let Some(J::Arr(list)) = J::parse(include_str!("catalog.json")) {
            for j in list {
                items.insert(j.str("k").to_string(), item(j.str("n"), j.int("p"), j.int("d"), j.int("q") as usize, j.on("x")));
            }
        }
        for e in self.content.entries() {
            let number = |key: &str| e.get(key).parse::<i64>().unwrap_or(0).clamp(0, 99_999);
            let kind = match &e.kind[..] {
                "clothes" => "outfit",
                "finish" | "blade" | "pet" | "sky" | "pack" | "drop" | "hair" => &e.kind,
                _ => continue,
            };
            let (id, name, diamonds) = (e.get("id"), e.get("name"), number("diamonds"));
            if id.is_empty() || name.is_empty() {
                continue;
            }
            let mut price = number("price");
            let mut quality = if price <= 300 { 0 } else if price <= 800 { 1 } else if price <= 1500 { 2 } else { 3 };
            let mut only = false;
            if kind == "finish" {
                price = if e.get("price").is_empty() { 500 } else { price };
                quality = ["rare", "epic", "legendary", "mythic"].iter().position(|q| *q == e.get("quality")).unwrap_or(0);
                only = number("dragon") == 1 || number("body") > 0 || !e.get("model").is_empty() || number("draw_only") == 1;
            }
            if diamonds > 0 || only {
                price = price.max(1000);
            }
            items.insert(format!("{}/{}", kind, id), item(name, price, diamonds, quality, only));
        }
        for (key, j) in self.db.starting("i/") {
            if let Some(i) = items.get_mut(&key) {
                i.price = j.int_or("price", i.price);
                i.diamonds = j.int_or("diamonds", i.diamonds);
                i.on = !j.has("on") || j.on("on");
                i.from = j.int("from");
                i.until = j.int("until");
                if i.diamonds > 0 {
                    i.price = i.price.max(1000);
                }
            }
        }
        self.items = items;
    }

    pub fn save(&mut self, id: u32) {
        if let Some(u) = self.users.get(&id) {
            self.db.put(&format!("u/{}", id), &u.record());
        }
    }
    pub fn today(&self, at: i64) -> i64 {
        (at + self.cfg.int("tz") * 60_000) / DAY
    }

    pub fn send_link(&self, link: u64, message: &J) {
        if let Some(l) = self.links.get(&link) {
            // A phone that does not read its messages is let go instead of filling the memory.
            if l.tx.try_send(Out::Text(message.text())).is_err() {
                if let Some(s) = &l.stream {
                    let _ = s.shutdown(std::net::Shutdown::Both);
                }
            }
        }
    }
    pub fn send(&self, user: u32, message: &J) {
        if let Some(link) = self.online.get(&user) {
            self.send_link(*link, message);
        }
    }
    pub fn close(&self, link: u64, last: &J) {
        if let Some(l) = self.links.get(&link) {
            let _ = l.tx.try_send(Out::Close(last.text()));
        }
    }
    pub fn all(&self, message: &J) {
        for link in self.links.keys() {
            self.send_link(*link, message);
        }
    }

    /// False if somebody tried something too often: most times in these milliseconds.
    pub fn may(&mut self, what: &str, who: &str, most: usize, span: i64) -> bool {
        let at = now();
        let list = self.tries.entry(format!("{} {}", what, who)).or_default();
        while list.front().map_or(false, |t| at - *t > span) {
            list.pop_front();
        }
        if list.len() >= most {
            return false;
        }
        list.push_back(at);
        true
    }

    /// Percent of an event that runs now, or the usual value.
    pub fn event(&self, kind: &str, usual: i64) -> i64 {
        let at = now();
        self.db.starting("e/").iter().filter(|(_, e)| e.str("kind") == kind && active(e, at)).map(|(_, e)| e.int("value")).max().unwrap_or(usual)
    }
    /// What it costs right now, with a sale.
    pub fn price(&self, item: &Item, sale: i64) -> (i64, i64) {
        let cut = |n: i64| if n <= 0 { 0 } else { (n * (100 - sale.clamp(0, 90)) / 100).max(1) };
        if item.diamonds > 0 {
            (item.price, cut(item.diamonds))
        } else {
            (cut(item.price), 0)
        }
    }

    pub fn log(&mut self, who: &str, what: String) {
        let line = J::obj().with("at", now()).with("who", who).with("what", what);
        self.next += 1;
        let key = format!("l/{:013}{:06}", now(), self.next % 1_000_000);
        self.db.put(&key, &line);
        println!("admin {}: {}", who, line.str("what"));
    }
    pub fn count(&mut self, what: &str, more: i64) {
        let key = format!("s/{}", self.today(now()));
        let mut j = self.db.get(&key).unwrap_or_else(J::obj);
        j.set(what, j.int(what) + more);
        self.db.put(&key, &j);
    }

    pub fn new_id(&self) -> u32 {
        loop {
            let id = 10_000_000 + crypt::random_below(89_999_999);
            if !self.users.contains_key(&id) {
                return id;
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn old_servers_get_new_boxes_once() {
        // A server from before: its admin has changed one box and made one.
        let mut cfg = J::obj().with("boxes", vec![chest("sakura", "My Sakura", "#112233", 77, "coins", vec![]), chest("b1", "Mine", "#112233", 5, "coins", vec![]).with("style", J::obj().with("box", "egg"))]);
        add_new_boxes(&mut cfg);
        let ids: Vec<&str> = cfg.list("boxes").iter().map(|b| b.str("id")).collect();
        assert_eq!(ids, ["khmerdragon", "angkor", "moon", "star", "sakura", "b1"]);
        let sakura = &cfg.list("boxes")[4];
        assert_eq!((sakura.str("name"), sakura.int("one"), sakura.get("style").str("box")), ("My Sakura", 77, "lotus"));
        assert_eq!(cfg.list("boxes")[5].get("style").str("box"), "egg");
        // Never more than fit.
        let mut full = J::obj().with("boxes", (0..MOST_BOXES - 1).map(|i| chest(&format!("b{}", i), "x", "#112233", 5, "coins", vec![])).collect::<Vec<_>>());
        add_new_boxes(&mut full);
        assert_eq!(full.list("boxes").len(), MOST_BOXES);
        // Every prize is a real thing, and the chances are easy to read: they are parts of 100.
        for b in usual_boxes() {
            assert_eq!(b.list("prizes").iter().map(|p| p.int("w")).sum::<i64>(), 100, "{}", b.str("id"));
            for p in b.list("prizes") {
                let k = p.str("k");
                assert!(["coins", "diamonds"].contains(&k) || include_str!("catalog.json").contains(&format!("\"k\":\"{}\"", k)), "{}", k);
            }
        }
    }
}
