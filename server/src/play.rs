//! What phones ask for. Money, prizes and points are decided here, never on the phone.
use crate::crypt;
use crate::guard;
use crate::json::J;
use crate::rank;
use crate::room::{self, Done, Room, SharedRoom};
use crate::state::*;
use std::sync::{Arc, Mutex, MutexGuard};

pub type Shared = Arc<Mutex<State>>;

/// If one message ever breaks something, the game goes on for all others.
pub fn locked(shared: &Shared) -> MutexGuard<'_, State> {
    shared.lock().unwrap_or_else(|e| e.into_inner())
}

const TOKEN_DAYS: i64 = 60;
const HOUR: i64 = 3_600_000;

fn message(kind: &str) -> J {
    J::obj().with("t", kind)
}
fn no(text: &str) -> J {
    message("no").with("why", text)
}

/// None if the name can be used.
pub fn name_problem(name: &str) -> Option<&'static str> {
    const TAKEN: [&str; 12] = ["admin", "administrator", "moderator", "support", "system", "server", "totoyo", "official", "staff", "root", "gamemaster", "owner"];
    if name.len() < 3 {
        Some("At least 3 letters")
    } else if name.len() > 16 {
        Some("At most 16 letters")
    } else if !name.bytes().all(|c| c.is_ascii_alphanumeric() || c == b'_') {
        Some("Only a-z, 0-9 and _")
    } else if !name.as_bytes()[0].is_ascii_alphabetic() {
        Some("Must begin with a letter")
    } else if TAKEN.iter().any(|t| name.to_ascii_lowercase().replace('_', "") == *t) {
        Some("This name is reserved")
    } else {
        None
    }
}
pub fn password_problem(password: &str, name: &str) -> Option<&'static str> {
    const WEAK: [&str; 10] = ["12345678", "123456789", "1234567890", "password", "password1", "11111111", "00000000", "qwertyui", "qwerty123", "abcd1234"];
    let lower = password.to_ascii_lowercase();
    if password.len() < 8 {
        Some("The password needs at least 8 signs")
    } else if password.len() > 64 {
        Some("The password is too long")
    } else if WEAK.contains(&&lower[..]) || lower == name.to_ascii_lowercase() || password.bytes().all(|c| c == password.as_bytes()[0]) {
        Some("This password is too easy")
    } else {
        None
    }
}

fn friend(s: &State, id: u32) -> Option<J> {
    let u = s.users.get(&id)?;
    let link = s.online.get(&id).and_then(|l| s.links.get(l));
    Some(
        J::obj()
            .with("id", id)
            .with("name", &u.name[..])
            .with("on", if link.is_none() { 0 } else if link.map_or(false, |l| l.in_match) { 2 } else { 1 })
            .with("seen", u.seen)
            .with("points", u.points),
    )
}
fn people(s: &State, ids: impl Iterator<Item = u32>) -> Vec<J> {
    ids.filter_map(|id| friend(s, id)).collect()
}
pub fn friends_message(s: &State, id: u32) -> J {
    let u = &s.users[&id];
    let mut all = people(s, u.friends.iter().copied());
    all.sort_by_key(|f| (f.int("on") == 0, f.str("name").to_ascii_lowercase()));
    message("friends").with("max", MOST_FRIENDS).with("list", all).with("asks", people(s, u.asks.iter().copied())).with("asked", people(s, u.asked.iter().copied())).with("blocked", people(s, u.blocked.iter().copied()))
}
/// The last match, with the people as they are now.
pub fn last_message(s: &State, id: u32) -> J {
    let last = &s.users[&id].last;
    let list = last.list("list").iter().filter_map(|p| Some(friend(s, p.int("id") as u32)?.with("kills", p.int("k")).with("mate", p.on("m")))).collect::<Vec<_>>();
    message("last").with("at", last.int("at")).with("map", last.str("map")).with("rank", last.int("rank")).with("teams", last.int("teams")).with("kills", last.int("kills")).with("list", list)
}
fn tell_friends(s: &State, id: u32) {
    if let (Some(u), Some(me)) = (s.users.get(&id), friend(s, id)) {
        for f in &u.friends {
            s.send(*f, &message("friend").with("who", me.clone()));
        }
    }
}
pub fn me_message(s: &State, id: u32) -> J {
    let u = &s.users[&id];
    message("me")
        .with("id", id)
        .with("name", &u.name[..])
        .with("coins", u.coins)
        .with("diamonds", u.diamonds)
        .with("owned", u.owned.iter().map(|k| J::from(&k[..])).collect::<Vec<_>>())
        .with("season", u.season)
        .with("points", u.points)
        .with("best", u.best)
        .with("matches", u.matches)
        .with("wins", u.wins)
        .with("kills", u.kills)
        .with("allWins", u.all_wins)
        .with("past", J::Obj(u.past.iter().map(|(k, v)| (k.to_string(), (*v).into())).collect()))
        .with("giftDay", u.gift_day)
        .with("freeDay", u.free_day)
        .with("spinDay", u.spin_day)
        .with("since0", u.since[0])
        .with("since1", u.since[1])
        .with("claimed", u.claimed.iter().map(|k| J::from(&k[..])).collect::<Vec<_>>())
}

/// What can come out of the wheel or a box right now. A thing that does not exist any more is left out.
fn ready_prizes(s: &State, j: &J) -> Vec<J> {
    j.list("prizes").iter().filter(|p| p.int("w") > 0 && (matches!(p.str("k"), "coins" | "diamonds") || s.items.contains_key(p.str("k")))).cloned().collect()
}
/// The wheel or a box, with all chances: players always see them.
fn chest_message(s: &State, j: &J, at: i64) -> J {
    let prizes = ready_prizes(s, j);
    j.clone().with("on", active(j, at) && !prizes.is_empty()).with("prizes", prizes)
}

/// Everything that is the same for all players.
pub fn cfg_message(s: &State) -> J {
    let at = now();
    let today = s.today(at);
    let c = &s.cfg;
    let sale = s.event("sale", 0);
    let mut shop = Vec::new();
    for (key, i) in &s.items {
        let (price, diamonds) = s.price(i, sale);
        let open = i.open(at);
        if (price, diamonds) != i.base || !open || i.until > 0 {
            let mut j = J::obj().with("k", &key[..]).with("p", price).with("d", diamonds).with("on", open);
            if i.until > 0 && open {
                j.set("until", i.until);
            }
            if sale > 0 {
                j.set("was", if i.diamonds > 0 { i.diamonds } else { i.price });
            }
            shop.push(j);
        }
    }
    let lucky = |key: &str| {
        let l = c.get(key);
        J::obj().with("on", active(l, at)).with("one", l.int("one")).with("ten", l.int("ten")).with("sure", l.int("sure")).with("chances", l.get("chances").clone()).with("until", l.int("until"))
    };
    let events = s
        .db
        .starting("e/")
        .into_iter()
        .filter(|(_, e)| active(e, at))
        .map(|(id, e)| {
            J::obj().with("id", id).with("title", e.str("title")).with("text", e.str("text")).with("kind", e.str("kind")).with("value", e.int("value")).with("coins", e.int("coins")).with("diamonds", e.int("diamonds")).with("until", e.int("until")).with("color", e.str("color"))
        })
        .collect::<Vec<_>>();
    let more = s.event("bonus", 0);
    let mut packs = s.db.starting("p/").into_iter().filter(|(_, p)| c.on("topup") && active(p, at)).collect::<Vec<_>>();
    let cents = |p: &J| match p.get("price") {
        J::Num(n) => (n * 100.0) as i64,
        _ => 0,
    };
    packs.sort_by_key(|(_, p)| cents(p));
    let packs = packs
        .into_iter()
        .map(|(id, p)| J::obj().with("id", id).with("name", p.str("name")).with("price", p.get("price").clone()).with("currency", p.str("currency")).with("diamonds", p.int("diamonds")).with("bonus", p.int("bonus") + p.int("diamonds") * more / 100).with("tag", p.str("tag")).with("until", p.int("until")))
        .collect::<Vec<_>>();
    let season = rank::season_on(c.list("seasons"), today);
    message("cfg")
        .with("full", crate::watch::full())
        .with("tz", c.int("tz"))
        .with("today", today)
        .with("maintenance", c.on("maintenance"))
        .with("motd", c.str("motd"))
        .with("min", c.str("minVersion"))
        .with("register", c.on("register"))
        .with("giftCoins", c.int("giftCoins"))
        .with("giftDiamonds", c.int("giftDiamonds"))
        .with("shopOn", c.on("shop"))
        .with("pay", c.str("payText"))
        .with("revision", s.content.revision())
        .with("app", s.apps.stamp())
        .with("season", J::obj().with("number", season.0).with("name", season.1).with("first", season.2).with("last", season.3))
        .with("lucky0", lucky("lucky0"))
        .with("lucky1", lucky("lucky1"))
        .with("wheel", chest_message(s, c.get("wheel"), at))
        .with("boxes", c.list("boxes").iter().filter(|b| active(b, at)).map(|b| chest_message(s, b, at)).filter(|b| !b.list("prizes").is_empty()).collect::<Vec<_>>())
        .with("slides", c.list("slides").iter().filter(|b| active(b, at)).cloned().collect::<Vec<_>>())
        .with("appSlides", c.on("appSlides"))
        .with("ads", c.list("ads").iter().filter(|b| active(b, at)).cloned().collect::<Vec<_>>())
        .with("appAds", c.on("appAds"))
        .with("events", events)
        .with("packs", packs)
        .with("shop", shop)
}

fn orders_message(s: &State, id: u32) -> J {
    let mut mine = s
        .db
        .starting("o/")
        .into_iter()
        .filter(|(_, o)| o.int("user") == id as i64)
        .map(|(code, o)| J::obj().with("code", code).with("state", o.str("state")).with("name", o.str("name")).with("price", o.get("price").clone()).with("currency", o.str("currency")).with("diamonds", o.int("diamonds")).with("at", o.int("at")))
        .collect::<Vec<_>>();
    mine.sort_by_key(|o| -o.int("at"));
    mine.truncate(10);
    message("orders").with("list", mine)
}

/// A key for this phone, so that the password is needed only once.
fn new_token(s: &mut State, id: u32) -> String {
    let token = crypt::random_hex(32);
    let sum = crypt::hex(&crypt::sha256(token.as_bytes()));
    let at = now();
    if let Some(u) = s.users.get_mut(&id) {
        u.tokens.retain(|t| t.1 > at);
        while u.tokens.len() >= 5 {
            let old = u.tokens.remove(0).0;
            s.tokens.remove(&old);
        }
        u.tokens.push((sum.clone(), at + TOKEN_DAYS * DAY));
    }
    s.tokens.insert(sum, id);
    token
}

const FULL: &str = "Server is full. Please wait a moment.";

/// Old apps know "login" and stop waiting. "full" shows the text, and new apps try again by themselves.
fn say_full(s: &State, link: u64) {
    s.send_link(link, &no(FULL).with("for", "login"));
    s.send_link(link, &no(FULL).with("for", "full"));
}

/// The player is in. Another phone with the same account has to leave.
fn enter(s: &mut State, link: u64, id: u32, token: Option<String>) {
    let at = now();
    if let Some(u) = s.users.get_mut(&id) {
        if u.ban.is_some() && u.ban_until > 0 && u.ban_until <= at {
            u.ban = None;
            u.ban_until = 0;
        }
        if let Some(why) = &u.ban {
            let text = guard::ban_text(why, u.ban_until);
            s.send_link(link, &message("out").with("why", text));
            return;
        }
    }
    let app = s.links.get(&link).map_or(guard::App::Silent, |l| l.app);
    if let Some(why) = guard::refuses(s, app) {
        s.send_link(link, &no(why).with("for", "login"));
        return;
    }
    if let Some(m) = guard::mark_app(id, app) {
        // Once each day is enough.
        if s.may("app", &id.to_string(), 1, DAY) && guard::note(s, m) {
            return;
        }
    }
    // Who is playing stays, and who lost the line a moment ago may come back.
    let back = s.online.contains_key(&id) || s.users.get(&id).map_or(false, |u| at - u.seen < 120_000);
    if crate::watch::full() && !back {
        return say_full(s, link);
    }
    if s.cfg.on("maintenance") {
        s.send_link(link, &no("The server is under maintenance. Please come back later."));
        return;
    }
    if let Some(before) = s.online.get(&id).copied() {
        if before != link {
            s.close(before, &message("out").with("why", "Your account was opened on another phone."));
            if let Some(l) = s.links.get_mut(&before) {
                l.user = None;
            }
        }
    }
    if let Some(l) = s.links.get_mut(&link) {
        l.user = Some(id);
        l.in_match = false;
    }
    s.online.insert(id, link);
    let players = s.online.len();
    s.most_online = s.most_online.max(players);
    let season = rank::season_on(s.cfg.list("seasons"), s.today(at));
    let mut end = None;
    let day = s.today(at);
    let mut fresh = false;
    if let Some(u) = s.users.get_mut(&id) {
        fresh = u.active_day != day;
        u.active_day = day;
        u.seen = at;
        end = rank::enter(u, season.0);
    }
    if fresh {
        s.count("active", 1);
    }
    s.save(id);
    let mut hello = message("in");
    if let Some(t) = token {
        hello.set("token", t);
    }
    hello.set("look", &s.users[&id].look[..]);
    s.send_link(link, &hello);
    s.send_link(link, &me_message(s, id));
    s.send_link(link, &friends_message(s, id));
    s.send_link(link, &last_message(s, id));
    s.send_link(link, &orders_message(s, id));
    if let Some((number, best, gems)) = end {
        s.send_link(link, &message("season").with("number", number).with("best", best).with("diamonds", gems));
    }
    tell_friends(s, id);
    // The match of this player still runs.
    if let Some((shared, slot)) = s.seats.get(&id).cloned() {
        if let Some(l) = s.links.get_mut(&link) {
            *l.chair.lock().unwrap_or_else(|e| e.into_inner()) = Some((shared.clone(), slot));
            l.in_match = true;
            room::open(&shared).back(slot, l.tx.clone());
        }
    }
}

/// Players who are online when a new season begins.
pub fn new_season(s: &mut State) {
    let season = rank::season_on(s.cfg.list("seasons"), s.today(now()));
    let late: Vec<u32> = s.online.keys().copied().filter(|id| s.users.get(id).map_or(false, |u| u.season < season.0)).collect();
    for id in late {
        let end = s.users.get_mut(&id).and_then(|u| rank::enter(u, season.0));
        s.save(id);
        s.send(id, &me_message(s, id));
        if let Some((number, best, gems)) = end {
            s.send(id, &message("season").with("number", number).with("best", best).with("diamonds", gems));
        }
    }
}

pub fn party_message(s: &State, party: u32) -> J {
    let p = &s.parties[&party];
    let list = p.members.iter().filter_map(|id| Some(friend(s, *id)?.with("look", worn(&s.users[id].look)))).collect::<Vec<_>>();
    message("party").with("leader", p.leader).with("list", list)
}
/// The part of a look that friends see in the lobby: body, clothes, hair and blade.
fn worn(look: &str) -> String {
    const SEEN: [&str; 8] = ["body=", "warrior=", "wear=outfit/", "wear=hair/", "wear=blade/", "skin=outfit/", "skin=blade/", "hold="];
    // Of all weapons only the one in the hands, with its skin.
    let held = look.lines().find_map(|l| l.strip_prefix("hold=")).and_then(|g| g.parse::<u32>().ok()).map_or(String::new(), |g| format!("skin=gun/{}:", g));
    let mut out = String::new();
    for l in look.lines().filter(|l| l.len() < 80 && (SEEN.iter().any(|w| l.starts_with(w)) || (!held.is_empty() && l.starts_with(&held)))) {
        if out.len() + l.len() > 3000 {
            break;
        }
        out.push_str(l);
        out.push('\n');
    }
    out
}
fn tell_party(s: &State, party: u32) {
    if let Some(p) = s.parties.get(&party) {
        let m = party_message(s, party);
        for id in &p.members {
            s.send(*id, &m);
        }
    }
}
fn leave_party(s: &mut State, id: u32) {
    let party = match s.party_of.remove(&id) {
        Some(p) => p,
        None => return,
    };
    let mut empty = false;
    if let Some(p) = s.parties.get_mut(&party) {
        p.members.retain(|m| *m != id);
        if p.leader == id {
            p.leader = p.members.first().copied().unwrap_or(0);
        }
        empty = p.members.len() < 2;
    }
    s.send(id, &message("party").with("leader", 0).with("list", Vec::new()));
    if empty {
        if let Some(p) = s.parties.remove(&party) {
            for m in p.members {
                s.party_of.remove(&m);
                s.send(m, &message("party").with("leader", 0).with("list", Vec::new()));
            }
        }
    } else {
        tell_party(s, party);
    }
}

/// The connection is gone.
pub fn gone(s: &mut State, link: u64) {
    let user = s.links.remove(&link).and_then(|l| l.user);
    if let Some(id) = user {
        if s.online.get(&id) == Some(&link) {
            s.online.remove(&id);
            if let Some(u) = s.users.get_mut(&id) {
                u.seen = now();
            }
            s.save(id);
            if let Some((shared, slot)) = s.seats.get(&id) {
                room::open(shared).away(*slot);
            }
            leave_party(s, id);
            tell_friends(s, id);
        }
    }
}

/// Out of the match, back in the lobby or gone for good.
fn leave_room(s: &mut State, id: u32) {
    if let Some((shared, slot)) = s.seats.remove(&id) {
        room::open(&shared).leave(slot);
    }
    if let Some(l) = s.online.get(&id).and_then(|l| s.links.get(l)) {
        *l.chair.lock().unwrap_or_else(|e| e.into_inner()) = None;
    }
}
pub fn close_room(s: &mut State, shared: &SharedRoom) {
    s.rooms.retain(|r| !Arc::ptr_eq(r, shared));
    let users: Vec<u32> = s.seats.iter().filter(|(_, (r, _))| Arc::ptr_eq(r, shared)).map(|(u, _)| *u).collect();
    for u in users {
        leave_room(s, u);
    }
}
/// What the room knows at the moment when somebody is paid.
pub struct Facts {
    people: Vec<room::Mate>,
    kills: Vec<(usize, i64)>, // of the teams that are paid, with their bots
    size: usize,
    map: String,
}
impl Facts {
    pub fn of(r: &Room, done: &[Done]) -> Facts {
        let mut teams: Vec<usize> = done.iter().map(|d| d.team).collect();
        teams.sort_unstable();
        teams.dedup();
        Facts { people: r.people(), kills: teams.iter().flat_map(|t| r.team_kills(*t)).collect(), size: r.team, map: r.map().into() }
    }
}
/// The server counts a match of real players by itself. A team is paid together, so everybody sees the points of all.
pub fn match_over(s: &mut State, done: Vec<Done>, facts: Facts) {
    let at = now();
    let mut paid = Vec::new();
    for d in done {
        if s.users.contains_key(&d.user) {
            let (rank, teams, kills) = (d.report.rank, d.report.teams, d.report.kills);
            let reply = pay_match(s, d.user, d.report, d.left);
            paid.push((d.user, d.team, d.slot, d.room, rank, teams, kills, reply));
        }
    }
    for (user, team, slot, room, rank, teams, kills, reply) in &paid {
        let list = facts
            .kills
            .iter()
            .filter(|k| k.0 / facts.size == *team)
            .map(|(place, kills)| {
                let mut row = J::obj().with("s", *place).with("k", *kills);
                if let Some(p) = facts.people.iter().find(|p| p.slot == *place) {
                    row = row.with("id", p.user).with("n", &p.name[..]);
                }
                if let Some(p) = paid.iter().find(|p| p.1 == *team && p.2 == *place) {
                    row = row.with("b", p.7.int("before")).with("a", p.7.int("after"));
                }
                row
            })
            .collect::<Vec<_>>();
        // Friends of the team first, then the others by what they did.
        let mut others: Vec<&room::Mate> = facts.people.iter().filter(|p| p.user != *user).collect();
        others.sort_by_key(|p| (p.slot / facts.size != *team, -p.kills));
        let last = others.iter().map(|p| J::obj().with("id", p.user).with("k", p.kills).with("m", p.slot / facts.size == *team)).collect::<Vec<_>>();
        if let Some(u) = s.users.get_mut(user) {
            u.last = J::obj().with("at", at).with("map", &facts.map[..]).with("rank", *rank).with("teams", *teams).with("kills", *kills).with("list", last);
        }
        s.save(*user);
        s.send(*user, &me_message(s, *user));
        s.send(*user, &reply.clone().with("room", *room).with("slot", *slot).with("rank", *rank).with("teams", *teams).with("team", list));
        s.send(*user, &last_message(s, *user));
    }
}

/// If this player may wear it: it is free or was bought here. What the phone says does not count.
fn has(s: &State, id: u32, key: &str) -> bool {
    s.users.get(&id).map_or(false, |u| u.owned.contains(key)) || s.items.get(key).map_or(false, |i| i.base.0 == 0 || i.price == 0)
}
/// The clothes that others see in a match.
fn put_on(s: &mut State, link: u64, id: u32, wears: &str) {
    let name: String = wears.chars().filter(|c| c.is_ascii_alphanumeric() || *c == '_' || *c == '-').take(40).collect();
    let key = format!("outfit/{}", name);
    // Clothes that nobody knows can be from an update that is not out yet.
    let mine = name.is_empty() || has(s, id, &key);
    if !mine && s.items.contains_key(&key) && s.may("skin", &id.to_string(), 2, DAY) {
        guard::note(s, guard::Mark { user: id, kind: "skin", points: 3, text: format!("wanted to wear {} without owning it", key) });
    }
    if let Some(l) = s.links.get_mut(&link) {
        l.wears = if mine { name } else { String::new() };
    }
}
/// Takes everything out of a look that this player does not own.
fn own_look(s: &State, id: u32, look: &str) -> String {
    look.lines()
        .filter(|l| {
            if let Some(key) = l.strip_prefix("wear=") {
                has(s, id, key) || !s.items.contains_key(key)
            } else if let Some((_, finish)) = l.strip_prefix("skin=").and_then(|r| r.rsplit_once(':')) {
                has(s, id, &format!("finish/{}", finish)) || !s.items.contains_key(&format!("finish/{}", finish))
            } else if let Some(charm) = l.strip_prefix("charm=") {
                has(s, id, &format!("charm/{}", charm)) || !s.items.contains_key(&format!("charm/{}", charm))
            } else {
                true
            }
        })
        .map(|l| format!("{}\n", l))
        .collect()
}

/// Looks for a match. The leader brings the whole party.
fn find_match(s: &mut State, me: u32, m: &J) -> Result<Option<J>, String> {
    if crate::watch::full() {
        return Err(FULL.into());
    }
    let (team, map, key) = room::wish(m).ok_or("Please update the game to play with others.")?;
    let mut group = vec![me];
    if let Some(p) = s.party_of.get(&me).and_then(|p| s.parties.get(p)) {
        if p.leader != me {
            return Err("The leader of your party starts the match.".into());
        }
        // Friends who are still in a match stay there.
        group.extend(p.members.iter().filter(|id| **id != me && s.online.get(*id).and_then(|l| s.links.get(l)).map_or(false, |l| !l.in_match)));
    }
    if group.len() > team {
        return Err(if group.len() == 2 { "Choose Duo or Squad for your party." } else { "Choose Squad for your party." }.into());
    }
    for id in &group {
        leave_room(s, *id);
    }
    let points = s.users[&me].points;
    let my_rank = rank::rank_of(rank::level_for(points));
    // With few players online everybody plays together. With many, only ranks that are close.
    let far = if s.online.len() < 60 { 9 } else { 2 };
    let mut best: Option<(i64, SharedRoom, usize)> = None;
    for shared in &s.rooms {
        let r = room::open(shared);
        if r.key != key {
            continue;
        }
        let gap = (rank::rank_of(rank::level_for(r.average())) - my_rank).abs();
        if let Some(t) = r.free_team(group.len()) {
            // Waiting makes it easier.
            if gap <= far + r.age() / 8_000 && best.as_ref().map_or(true, |b| gap < b.0) {
                best = Some((gap, shared.clone(), t));
            }
        }
    }
    let (shared, place) = match best {
        Some((_, r, t)) => (r, t),
        None => {
            if s.rooms.len() >= 2_000 {
                return Err("The server is full. Try again in a minute.".into());
            }
            s.next += 1;
            let mut room = Room::new(s.next as u32, &key, &map, team, points);
            room.kick = s.cfg.get("guard").str("auto") != "off";
            let shared: SharedRoom = Arc::new(Mutex::new(room));
            s.rooms.push(shared.clone());
            (shared, 0)
        }
    };
    let mut r = room::open(&shared);
    for id in group {
        let link = s.online[&id];
        let l = s.links.get_mut(&link).ok_or("")?;
        let slot = r.sit(place, room::guest(l, &s.users[&id]));
        *l.chair.lock().unwrap_or_else(|e| e.into_inner()) = Some((shared.clone(), slot));
        l.in_match = true;
        s.seats.insert(id, (shared.clone(), slot));
    }
    r.tell_seats();
    Ok(None)
}

/// Players who may become friends: friends of friends first, then those with a rank close to the own one.
fn suggest(s: &State, me: u32) -> J {
    let u = &s.users[&me];
    let known = |id: &u32| *id == me || u.friends.contains(id) || u.asks.contains(id) || u.asked.contains(id) || u.blocked.contains(id) || s.users.get(id).map_or(false, |o| o.blocked.contains(&me));
    let mut shared: std::collections::HashMap<u32, i64> = std::collections::HashMap::new();
    for f in u.friends.iter().filter_map(|f| s.users.get(f)) {
        for id in f.friends.iter().filter(|id| !known(id)) {
            *shared.entry(*id).or_insert(0) += 1;
        }
    }
    let mut all: Vec<(i64, u32)> = Vec::new();
    for id in shared.keys().chain(s.online.keys()).filter(|id| !known(id)) {
        if let Some(o) = s.users.get(id) {
            if o.ban.is_some() || o.friends.len() >= MOST_FRIENDS || o.asks.len() >= 100 {
                continue;
            }
            let common = shared.get(id).copied().unwrap_or(0).min(20);
            let gap = (rank::level_for(o.points) - rank::level_for(u.points)).abs();
            let here = s.online.contains_key(id) as i64;
            // A little luck, so that REFRESH shows others.
            all.push((-common * 6 - here * 25 + gap * 2 + crypt::random_below(12) as i64, *id));
        }
    }
    all.sort_unstable();
    all.dedup_by_key(|a| a.1);
    all.truncate(8);
    let list = all.iter().filter_map(|(_, id)| Some(friend(s, *id)?.with("common", shared.get(id).copied().unwrap_or(0)))).collect::<Vec<_>>();
    message("suggest").with("list", list)
}

pub fn delete_user(s: &mut State, id: u32) {
    leave_room(s, id);
    if let Some(link) = s.online.remove(&id) {
        if let Some(l) = s.links.get_mut(&link) {
            l.user = None;
        }
        s.close(link, &message("out").with("why", "This account was deleted."));
    }
    leave_party(s, id);
    if let Some(u) = s.users.remove(&id) {
        s.names.remove(&u.name.to_ascii_lowercase());
        for (h, _) in &u.tokens {
            s.tokens.remove(h);
        }
        for other in u.friends.iter().chain(&u.asks).chain(&u.asked) {
            if let Some(o) = s.users.get_mut(other) {
                o.friends.remove(&id);
                o.asks.remove(&id);
                o.asked.remove(&id);
            }
            s.save(*other);
            if s.online.contains_key(other) {
                s.send(*other, &friends_message(s, *other));
            }
        }
        s.db.delete(&format!("u/{}", id));
    }
}

fn draw(s: &mut State, id: u32, gems: bool, count: i64, m: &J) -> Result<J, String> {
    let at = now();
    let c = s.cfg.get(if gems { "lucky1" } else { "lucky0" }).clone();
    if !active(&c, at) || (count != 1 && count != 10) {
        return Err("This draw is closed right now.".into());
    }
    let today = s.today(at);
    let u = s.users.get_mut(&id).ok_or("")?;
    let free = !gems && count == 1 && m.on("free");
    if free && u.free_day >= today {
        return Err("The free draw of today is used.".into());
    }
    let cost = if free { 0 } else { c.int(if count == 1 { "one" } else { "ten" }) };
    let purse = if gems { &mut u.diamonds } else { &mut u.coins };
    if *purse < cost {
        return Err("Not enough money for this draw.".into());
    }
    *purse -= cost;
    if free {
        u.free_day = today;
    }
    let chances: Vec<u32> = (0..4).map(|i| c.list("chances").get(i).map_or(0, |n| n.as_int().clamp(0, 100) as u32)).collect();
    let mut wins = Vec::new();
    let mut drawn: Vec<String> = Vec::new();
    for _ in 0..count {
        let since = &mut u.since[gems as usize];
        let best = chances[2] + chances[3];
        let sure = *since + 1 >= c.int("sure").max(1) && best > 0;
        let total: u32 = chances.iter().sum::<u32>().max(1);
        let mut dice = if sure { chances[0] + chances[1] + crypt::random_below(best) } else { crypt::random_below(total) };
        let mut quality = 0;
        while quality < 3 && dice >= chances[quality] {
            dice -= chances[quality];
            quality += 1;
        }
        *since = if quality >= 2 { 0 } else { *since + 1 };
        let fitting: Vec<(&String, &Item)> = s.items.iter().filter(|(k, i)| i.price > 0 && !k.starts_with("pet/") && gun_skin(k) && i.quality == quality && i.open(at) && (gems || i.diamonds == 0) && !drawn.contains(k)).collect();
        // Coins are one more thing among the rare ones.
        let coins = quality == 0 || fitting.is_empty();
        let pick = crypt::random_below((fitting.len() + coins as usize) as u32) as usize;
        if pick >= fitting.len() {
            u.add_coins(150);
            wins.push(J::obj().with("k", "coins").with("c", 150).with("f", true));
            continue;
        }
        let (key, item) = fitting[pick];
        let fresh = u.owned.insert(key.clone());
        let back = if fresh { 0 } else { (item.price / 5).max(20) };
        u.add_coins(back);
        drawn.push(key.clone());
        wins.push(J::obj().with("k", &key[..]).with("c", back).with("f", fresh));
    }
    s.save(id);
    s.count("draws", count);
    if gems {
        s.count("diamondsUsed", cost);
    }
    Ok(message("wins").with("list", wins))
}

/// One turn of the wheel, or one box.
fn open_chest(s: &mut State, id: u32, wheel: bool, m: &J) -> Result<J, String> {
    let at = now();
    let closed = "This is closed right now.";
    let c = if wheel { s.cfg.get("wheel").clone() } else { s.cfg.list("boxes").iter().find(|b| b.str("id") == m.str("id")).cloned().ok_or(closed)? };
    let prizes = ready_prizes(s, &c);
    let total: i64 = prizes.iter().map(|p| p.int("w")).sum();
    if !active(&c, at) || total < 1 {
        return Err(closed.into());
    }
    let gems = c.str("money") == "diamonds";
    let today = s.today(at);
    let free = wheel && c.on("free") && m.on("free");
    let cost = if free { 0 } else { c.int("one") };
    // The player must have seen this price.
    if !free && m.int("price") != cost {
        return Err("The price has changed. Please look again.".into());
    }
    let mut dice = crypt::random_below(total as u32) as i64;
    let mut slot = 0;
    while dice >= prizes[slot].int("w") {
        dice -= prizes[slot].int("w");
        slot += 1;
    }
    let key = prizes[slot].str("k").to_string();
    let count = prizes[slot].int("n");
    let price = s.items.get(&key).map_or(0, |i| i.price);
    let u = s.users.get_mut(&id).ok_or("")?;
    if free && u.spin_day >= today {
        return Err("The free turn of today is used.".into());
    }
    let purse = if gems { &mut u.diamonds } else { &mut u.coins };
    if *purse < cost {
        return Err("You do not have enough.".into());
    }
    *purse -= cost;
    if free {
        u.spin_day = today;
    }
    let (got, fresh) = match &key[..] {
        "coins" => {
            u.add_coins(count);
            (count, true)
        }
        "diamonds" => {
            u.add_diamonds(count);
            (count, true)
        }
        _ => {
            let fresh = u.owned.insert(key.clone());
            let back = if fresh { 0 } else { (price / 5).max(20) };
            u.add_coins(back);
            (back, fresh)
        }
    };
    s.save(id);
    s.count(if wheel { "spins" } else { "boxes" }, 1);
    if gems {
        s.count("diamondsUsed", cost);
    }
    let wins = message("wins").with("list", vec![J::obj().with("k", key).with("c", got).with("f", fresh)]);
    Ok(if wheel { wins.with("slot", slot) } else { wins })
}

fn buy(s: &mut State, id: u32, m: &J) -> Result<J, String> {
    let key = m.str("key").to_string();
    let item = s.items.get(&key).cloned().ok_or("This is not for sale.")?;
    if !s.cfg.on("shop") || key.starts_with("pet/") || !gun_skin(&key) || !item.open(now()) || item.draw_only {
        return Err("This is not for sale right now.".into());
    }
    let (price, diamonds) = s.price(&item, s.event("sale", 0));
    // The player must have seen this price.
    if m.int("p") != price || m.int("d") != diamonds {
        return Err("The price has changed. Please look again.".into());
    }
    let u = s.users.get_mut(&id).ok_or("")?;
    if price == 0 || u.owned.contains(&key) {
        return Err("You have this already.".into());
    }
    let (purse, cost) = if diamonds > 0 { (&mut u.diamonds, diamonds) } else { (&mut u.coins, price) };
    if *purse < cost {
        return Err("You do not have enough.".into());
    }
    *purse -= cost;
    u.owned.insert(key.clone());
    s.save(id);
    s.count("bought", 1);
    if diamonds > 0 {
        s.count("diamondsUsed", diamonds);
    }
    Ok(message("bought").with("key", key))
}

fn finish_match(s: &mut State, id: u32, m: &J) -> Result<J, String> {
    let at = now();
    // A match with others is counted by the room.
    if s.seats.contains_key(&id) {
        return Err("This match is counted already.".into());
    }
    let u = s.users.get_mut(&id).ok_or("")?;
    let span = (at - u.started) / 1000;
    if u.started == 0 {
        return Err("No match was running.".into());
    }
    u.started = 0;
    let r = rank::Report { rank: m.int("rank"), teams: m.int("teams"), kills: m.int("kills"), won: m.on("won"), bots: m.int("bots") };
    // The match runs on the phone, so only what is possible in this time counts.
    let possible = [32, 16, 8].contains(&r.teams)
        && (1..=r.teams).contains(&r.rank)
        && (0..=31).contains(&r.kills)
        && r.won == (r.rank == 1)
        && (0..=2).contains(&r.bots)
        && r.kills * 3 <= span
        && (!r.won || span >= 60)
        && (r.rank == r.teams || span >= 15);
    if !possible {
        println!("strange match of {}: {} after {}s", id, m.text(), span);
        return Err("This match does not count.".into());
    }
    Ok(pay_match(s, id, r, m.on("left")))
}

/// Coins, diamonds and points for a match.
fn pay_match(s: &mut State, id: u32, r: rank::Report, left: bool) -> J {
    let today = s.today(now());
    let (more_points, more_coins, win_gems) = (s.event("points", 100), s.event("coins", 100), s.cfg.int("winDiamonds"));
    let u = s.users.get_mut(&id).expect("checked by the caller");
    let mut coins = if left { 0 } else { (20 + r.kills * 25 + (r.teams - r.rank) * 4 + if r.won { 200 } else { 0 }) * more_coins / 100 };
    u.all_matches += 1;
    let mut gems = 0;
    if r.won {
        u.all_wins += 1;
        if u.wins_day.0 != today {
            u.wins_day = (today, 0);
        }
        u.wins_day.1 += 1;
        if u.wins_day.1 <= 10 {
            gems = win_gems;
        }
    }
    u.add_coins(coins);
    u.add_diamonds(gems);
    let out = rank::finish(u, &r, more_points);
    coins += out.coins;
    let p = &out.points;
    let reply = message("result")
        .with("before", out.before)
        .with("after", out.after)
        .with("coins", coins)
        .with("diamonds", gems + out.diamonds)
        .with("titles", out.titles.iter().map(|t| J::from(*t)).collect::<Vec<_>>())
        .with("place", p.place)
        .with("kills", p.kills)
        .with("win", p.win)
        .with("bots", p.bots)
        .with("entry", p.entry)
        .with("event", p.event);
    s.save(id);
    s.count("matches", 1);
    reply
}

fn order(s: &mut State, id: u32, m: &J) -> Result<J, String> {
    let at = now();
    let pack = s.db.get(&format!("p/{}", m.str("pack"))).filter(|p| s.cfg.on("topup") && active(p, at)).ok_or("This pack is not there any more.")?;
    let waiting = s.db.starting("o/").iter().filter(|(_, o)| o.int("user") == id as i64 && o.str("state") == "waiting").count();
    if waiting >= 3 {
        return Err("You have 3 open orders. Pay or cancel one first.".into());
    }
    let mut code;
    loop {
        // No letters that look like numbers.
        code = (0..8).map(|_| b"ABCDEFGHJKLMNPQRSTUVWXYZ23456789"[crypt::random_below(32) as usize] as char).collect::<String>();
        if s.db.get(&format!("o/{}", code)).is_none() {
            break;
        }
    }
    let bonus = pack.int("bonus") + pack.int("diamonds") * s.event("bonus", 0) / 100;
    let o = J::obj().with("user", id).with("pack", m.str("pack")).with("name", pack.str("name")).with("price", pack.get("price").clone()).with("currency", pack.str("currency")).with("diamonds", pack.int("diamonds") + bonus).with("state", "waiting").with("at", at);
    s.db.put(&format!("o/{}", code), &o);
    s.send(id, &orders_message(s, id));
    Ok(message("order").with("code", code))
}

/// The admin saw the money, or did not.
pub fn settle_order(s: &mut State, code: &str, paid: bool, who: &str) -> Result<(), String> {
    let key = format!("o/{}", code);
    let mut o = s.db.get(&key).ok_or("There is no such order")?;
    if o.str("state") != "waiting" {
        return Err("This order is closed already".into());
    }
    let id = o.int("user") as u32;
    o.set("state", if paid { "paid" } else { "refused" });
    o.set("by", who);
    o.set("closed", now());
    let gems = o.int("diamonds");
    if paid {
        let u = s.users.get_mut(&id).ok_or("The player is gone")?;
        u.add_diamonds(gems);
        if let J::Num(n) = o.get("price") {
            u.spent += n;
        }
        s.save(id);
        s.count("sold", gems);
        s.count("orders", 1);
    }
    s.db.put(&key, &o);
    if s.online.contains_key(&id) {
        s.send(id, &me_message(s, id));
        s.send(id, &orders_message(s, id));
        s.send(id, &message("say").with("text", if paid { format!("Thank you! +{} diamonds", gems) } else { format!("Order {} was refused.", code) }));
    }
    Ok(())
}

/// Messages that work without the lock for most of their time.
fn login(shared: &Shared, link: u64, ip: &str, m: &J) {
    let name = m.str("name").trim().to_string();
    let password = m.str("pass").to_string();
    let fresh = m.str("t") == "register";
    let mut s = locked(shared);
    let refuse = |s: &State, text: &str| s.send_link(link, &no(text).with("for", "login"));
    if s.links.get(&link).map_or(true, |l| l.user.is_some()) {
        return;
    }
    if password.len() > 200 || !s.may("password", ip, 30, 10 * 60_000) {
        return refuse(&s, "Too many tries. Wait some minutes.");
    }
    if fresh {
        if crate::watch::full() {
            return say_full(&s, link);
        }
        if !s.cfg.on("register") {
            return refuse(&s, "New accounts are closed right now.");
        }
        if let Some(why) = name_problem(&name).or_else(|| password_problem(&password, &name)) {
            return refuse(&s, why);
        }
        if s.names.contains_key(&name.to_ascii_lowercase()) {
            return refuse(&s, "This name is already used.");
        }
        // Many phones share one address, so this is not too small.
        if !s.may("register", ip, 12, 24 * HOUR) {
            return refuse(&s, "Too many new accounts from here today.");
        }
        drop(s);
        let lock = crypt::lock_password(&password);
        let mut s = locked(shared);
        // Somebody else may have taken it in the meantime.
        if s.names.contains_key(&name.to_ascii_lowercase()) {
            return refuse(&s, "This name is already used.");
        }
        let id = s.new_id();
        let user = User::new(id, &name, lock, s.cfg.int("startCoins"), s.cfg.int("startDiamonds"));
        s.names.insert(name.to_ascii_lowercase(), id);
        s.users.insert(id, user);
        s.count("new", 1);
        let token = new_token(&mut s, id);
        enter(&mut s, link, id, Some(token));
        return;
    }
    let who = format!("{} {}", ip, name.to_ascii_lowercase());
    if !s.may("login", &who, 8, 10 * 60_000) || !s.may("account", &name.to_ascii_lowercase(), 60, HOUR) {
        return refuse(&s, "Too many tries. Wait some minutes.");
    }
    // The number of the player works as well as the name.
    let id = s.names.get(&name.to_ascii_lowercase()).copied().or_else(|| name.parse().ok().filter(|id| s.users.contains_key(id)));
    let lock = id.map(|id| s.users[&id].lock.clone());
    drop(s);
    let right = match &lock {
        Some(lock) => crypt::check_password(&password, lock),
        None => {
            crypt::waste_time(&password);
            false
        }
    };
    let mut s = locked(shared);
    match id {
        // The password may have changed while it was checked.
        Some(id) if right && s.users.get(&id).map(|u| &u.lock) == lock.as_ref() => {
            let token = new_token(&mut s, id);
            enter(&mut s, link, id, Some(token));
        }
        _ => refuse(&s, "Wrong name or password."),
    }
}

pub fn handle(shared: &Shared, link: u64, ip: &str, text: &str) {
    let m = match J::parse(text) {
        Some(m) => m,
        None => return,
    };
    let kind = m.str("t").to_string();
    if kind == "login" || kind == "register" {
        return login(shared, link, ip, &m);
    }
    let mut guard = locked(shared);
    let s = &mut *guard;
    match &kind[..] {
        "ping" => {
            if let Some(l) = s.links.get_mut(&link) {
                l.ping = m.int("ms").clamp(0, 9999);
            }
            return s.send_link(link, &message("pong").with("n", m.int("n")));
        }
        // What the app says about itself, as an answer to "hi". It comes before the login, and again if something changes.
        "app" => {
            let nonce = s.links.get(&link).map(|l| l.nonce.clone()).unwrap_or_default();
            let app = guard::read_app(s, &nonce, &m);
            let user = s.links.get_mut(&link).and_then(|l| {
                l.app = app;
                l.user
            });
            if let Some(id) = user {
                if let Some(why) = guard::refuses(s, app) {
                    return s.close(link, &message("out").with("why", why));
                }
                if let Some(m) = guard::mark_app(id, app) {
                    if s.may("app", &id.to_string(), 1, DAY) {
                        guard::note(s, m);
                    }
                }
            }
            return;
        }
        "clock" => {
            let fast = s.links.get_mut(&link).map_or(false, |l| l.clock.tick(m.int("c"), now()));
            if let (true, Some(id)) = (fast, s.links.get(&link).and_then(|l| l.user)) {
                guard::note(s, guard::Mark { user: id, kind: "clock", points: 6, text: "the clock of the phone runs too fast".into() });
            }
            return;
        }
        "check" => {
            let name = m.str("name");
            let why = if !s.may("check", ip, 120, 60_000) { Some("Wait a moment") } else { name_problem(name) };
            let why = why.or_else(|| if s.names.contains_key(&name.to_ascii_lowercase()) { Some("This name is already used") } else { None });
            return s.send_link(link, &message("check").with("name", name).with("ok", why.is_none()).with("why", why.unwrap_or("This name is free")));
        }
        "resume" => {
            let sum = crypt::hex(&crypt::sha256(m.str("token").as_bytes()));
            let id = s.tokens.get(&sum).copied().filter(|id| s.users.get(id).map_or(false, |u| u.tokens.iter().any(|t| t.0 == sum && t.1 > now())));
            return match id {
                Some(id) if s.may("resume", ip, 200, 60_000) => enter(s, link, id, None),
                _ => s.send_link(link, &message("out").with("why", "Please log in again.")),
            };
        }
        _ => {}
    }
    let me = match s.links.get(&link).and_then(|l| l.user) {
        Some(id) if s.users.contains_key(&id) => id,
        _ => return s.send_link(link, &no("Please log in first.").with("for", "session")),
    };
    let id = m.int("id") as u32;
    let mut money = false;
    let result: Result<Option<J>, String> = match &kind[..] {
        "logout" => {
            let sum = crypt::hex(&crypt::sha256(m.str("token").as_bytes()));
            s.tokens.remove(&sum);
            if let Some(u) = s.users.get_mut(&me) {
                u.tokens.retain(|t| t.0 != sum);
                u.seen = now();
            }
            s.save(me);
            leave_room(s, me);
            leave_party(s, me);
            s.online.remove(&me);
            if let Some(l) = s.links.get_mut(&link) {
                l.user = None;
            }
            tell_friends(s, me);
            Ok(Some(message("out").with("why", "")))
        }
        "look" => {
            let look = m.str("look");
            if look.len() <= 16_000 {
                let look = own_look(s, me, look);
                let mut other = false;
                if let Some(u) = s.users.get_mut(&me) {
                    other = worn(&u.look) != worn(&look);
                    u.look = look;
                }
                s.save(me);
                // Friends in the lobby see the new clothes at once.
                if let Some(p) = s.party_of.get(&me).filter(|_| other) {
                    tell_party(s, *p);
                }
            }
            Ok(None)
        }
        "buy" => {
            money = true;
            buy(s, me, &m).map(Some)
        }
        "draw" => {
            money = true;
            draw(s, me, m.on("gems"), m.int("count"), &m).map(Some)
        }
        "spin" | "box" => {
            money = true;
            open_chest(s, me, m.str("t") == "spin", &m).map(Some)
        }
        "gift" => {
            money = true;
            let today = s.today(now());
            let (coins, gems) = (s.cfg.int("giftCoins"), s.cfg.int("giftDiamonds"));
            let u = s.users.get_mut(&me).unwrap();
            if u.gift_day >= today {
                Err("You have the gift of today already.".into())
            } else {
                u.gift_day = today;
                u.add_coins(coins);
                u.add_diamonds(gems);
                s.save(me);
                Ok(Some(message("gift").with("coins", coins).with("diamonds", gems)))
            }
        }
        "claim" => {
            money = true;
            let event = m.str("event").to_string();
            match s.db.get(&format!("e/{}", event)) {
                Some(e) if active(&e, now()) && e.str("kind") == "gift" => {
                    let u = s.users.get_mut(&me).unwrap();
                    if u.claimed.insert(event) {
                        u.add_coins(e.int("coins"));
                        u.add_diamonds(e.int("diamonds"));
                        s.save(me);
                        Ok(Some(message("gift").with("coins", e.int("coins")).with("diamonds", e.int("diamonds"))))
                    } else {
                        Err("You have this gift already.".into())
                    }
                }
                _ => Err("This event is over.".into()),
            }
        }
        // "busy": the connection came back in the middle of a match.
        "start" | "busy" => {
            if let Some(u) = s.users.get_mut(&me) {
                if kind == "start" || u.started == 0 {
                    u.started = now();
                }
            }
            if let Some(l) = s.links.get_mut(&link) {
                l.in_match = true;
            }
            tell_friends(s, me);
            if let Some(p) = s.party_of.get(&me) {
                tell_party(s, *p);
            }
            Ok(None)
        }
        "lobby" => {
            leave_room(s, me);
            if let Some(l) = s.links.get_mut(&link) {
                l.in_match = false;
            }
            tell_friends(s, me);
            if let Some(p) = s.party_of.get(&me) {
                tell_party(s, *p);
            }
            Ok(None)
        }
        "find" => {
            put_on(s, link, me, m.str("wears"));
            if s.may("find", &me.to_string(), 20, 60_000) {
                find_match(s, me, &m)
            } else {
                Err("Too many tries. Wait a moment.".into())
            }
        }
        "wears" => {
            put_on(s, link, me, m.str("wears"));
            Ok(None)
        }
        "suggest" => {
            if s.may("suggest", &me.to_string(), 20, 60_000) {
                Ok(Some(suggest(s, me)))
            } else {
                Ok(None)
            }
        }
        "match" => {
            money = true;
            finish_match(s, me, &m).map(Some)
        }
        "order" => {
            if s.may("order", &me.to_string(), 10, HOUR) {
                order(s, me, &m).map(Some)
            } else {
                Err("Too many orders. Wait a while.".into())
            }
        }
        "cancel" => {
            let key = format!("o/{}", m.str("code"));
            match s.db.get(&key) {
                Some(mut o) if o.int("user") == me as i64 && o.str("state") == "waiting" => {
                    o.set("state", "cancelled");
                    s.db.put(&key, &o);
                    Ok(Some(orders_message(s, me)))
                }
                _ => Err("This order is closed already.".into()),
            }
        }
        "add" => {
            let who = m.str("who").trim().to_ascii_lowercase();
            let other = s.names.get(&who).copied().or_else(|| who.parse().ok()).filter(|o| s.users.contains_key(o));
            match other {
                _ if !s.may("add", &me.to_string(), 40, HOUR) => Err("Too many requests. Wait a while.".into()),
                None => Err("There is no such player.".into()),
                Some(o) if o == me => Err("That is you.".into()),
                Some(o) if s.users[&me].blocked.contains(&o) => Err("You blocked this player. Unblock first.".into()),
                Some(o) if s.users[&o].blocked.contains(&me) => Err("This player takes no requests.".into()),
                Some(o) if s.users[&me].friends.contains(&o) => Err("You are friends already.".into()),
                Some(_) if s.users[&me].friends.len() >= MOST_FRIENDS => Err(format!("You have {} friends already.", MOST_FRIENDS)),
                Some(o) if s.users[&me].asks.contains(&o) => accept(s, me, o),
                Some(o) if s.users[&o].asks.len() >= 100 || s.users[&me].asked.len() >= 100 => Err("Too many open requests.".into()),
                Some(o) => {
                    s.users.get_mut(&me).unwrap().asked.insert(o);
                    s.users.get_mut(&o).unwrap().asks.insert(me);
                    s.save(me);
                    s.save(o);
                    if s.online.contains_key(&o) {
                        s.send(o, &friends_message(s, o));
                        s.send(o, &message("say").with("text", format!("{} wants to be your friend", s.users[&me].name)));
                    }
                    s.send(me, &friends_message(s, me));
                    Ok(Some(message("say").with("text", format!("Request sent to {}", s.users[&o].name))))
                }
            }
        }
        "accept" => accept(s, me, id),
        "block" | "unblock" => {
            let on = kind == "block";
            if id == me || !s.users.contains_key(&id) {
                Err("There is no such player.".into())
            } else if on && s.users[&me].blocked.len() >= MOST_FRIENDS {
                Err("Your block list is full.".into())
            } else {
                let mut told = vec![me];
                if on {
                    // No friends and no open questions any more.
                    for (a, b) in [(me, id), (id, me)] {
                        let u = s.users.get_mut(&a).unwrap();
                        if u.friends.remove(&b) | u.asks.remove(&b) | u.asked.remove(&b) && a == id {
                            told.push(id);
                        }
                    }
                    s.invites.remove(&(id, me));
                    s.invites.remove(&(me, id));
                    s.users.get_mut(&me).unwrap().blocked.insert(id);
                } else {
                    s.users.get_mut(&me).unwrap().blocked.remove(&id);
                }
                if let Some((shared, slot)) = s.seats.get(&me) {
                    room::open(shared).block(*slot, id, on);
                }
                for u in told {
                    s.save(u);
                    if s.online.contains_key(&u) {
                        s.send(u, &friends_message(s, u));
                    }
                }
                let text = format!("{} is {}", s.users[&id].name, if on { "blocked" } else { "not blocked any more" });
                Ok(Some(message("say").with("text", text)))
            }
        }
        "decline" | "remove" => {
            for (a, b) in [(me, id), (id, me)] {
                if let Some(u) = s.users.get_mut(&a) {
                    u.friends.remove(&b);
                    u.asks.remove(&b);
                    u.asked.remove(&b);
                    s.save(a);
                    if s.online.contains_key(&a) {
                        s.send(a, &friends_message(s, a));
                    }
                }
            }
            Ok(None)
        }
        "invite" => {
            let mine = s.party_of.get(&me).and_then(|p| s.parties.get(p)).map_or(1, |p| p.members.len());
            if !s.users[&me].friends.contains(&id) {
                Err("You can invite friends only.".into())
            } else if mine >= 4 {
                Err("Your party is full.".into())
            } else if !s.online.contains_key(&id) {
                Err("Your friend is offline.".into())
            } else if !s.may("invite", &format!("{} {}", me, id), 4, 60_000) {
                Err("Wait a moment before you invite again.".into())
            } else {
                s.invites.insert((me, id), now() + 60_000);
                s.send(id, &message("invited").with("id", me).with("name", &s.users[&me].name[..]));
                Ok(Some(message("say").with("text", format!("Invited {}", s.users[&id].name))))
            }
        }
        "join" => {
            if s.invites.remove(&(id, me)).map_or(true, |t| t < now()) || !s.online.contains_key(&id) {
                Err("This invitation is over.".into())
            } else if s.party_of.get(&id).and_then(|p| s.parties.get(p)).map_or(0, |p| p.members.len()) >= 4 {
                Err("The party is full.".into())
            } else {
                leave_party(s, me);
                let party = match s.party_of.get(&id) {
                    Some(p) => *p,
                    None => {
                        s.next += 1;
                        let p = s.next as u32;
                        s.parties.insert(p, Party { leader: id, members: vec![id] });
                        s.party_of.insert(id, p);
                        p
                    }
                };
                s.parties.get_mut(&party).unwrap().members.push(me);
                s.party_of.insert(me, party);
                tell_party(s, party);
                Ok(None)
            }
        }
        "leave" => {
            leave_party(s, me);
            Ok(None)
        }
        "password" | "delete" => {
            // Both need the password once more, and that takes a while.
            if !s.may("login", &me.to_string(), 6, 10 * 60_000) {
                Err("Too many tries. Wait some minutes.".into())
            } else {
                let (lock, name) = (s.users[&me].lock.clone(), s.users[&me].name.clone());
                drop(guard);
                let right = crypt::check_password(m.str("pass"), &lock);
                let next = m.str("next");
                let problem = if !right {
                    Some("Wrong password.")
                } else if kind == "password" {
                    password_problem(next, &name)
                } else {
                    None
                };
                let new_lock = if problem.is_none() && kind == "password" { crypt::lock_password(next) } else { String::new() };
                let mut s = locked(shared);
                if let Some(why) = problem {
                    return s.send_link(link, &no(why));
                }
                if kind == "delete" {
                    println!("player {} deleted the account", me);
                    return delete_user(&mut s, me);
                }
                // All other phones have to log in again.
                if let Some(u) = s.users.get_mut(&me) {
                    u.lock = new_lock;
                    let old = std::mem::take(&mut u.tokens);
                    for (h, _) in old {
                        s.tokens.remove(&h);
                    }
                }
                let token = new_token(&mut s, me);
                s.save(me);
                s.send_link(link, &message("token").with("token", token));
                return s.send_link(link, &message("say").with("text", "Your password is changed"));
            }
        }
        _ => Ok(None),
    };
    match result {
        Ok(reply) => {
            // First how much there is now, then what happened.
            if money {
                s.send_link(link, &me_message(s, me));
            }
            if let Some(reply) = reply {
                s.send_link(link, &reply);
            }
        }
        Err(why) => s.send_link(link, &no(&why).with("for", kind)),
    }
}

fn accept(s: &mut State, me: u32, other: u32) -> Result<Option<J>, String> {
    if !s.users.get_mut(&me).map_or(false, |u| u.asks.contains(&other)) || !s.users.contains_key(&other) {
        return Err("This request is over.".into());
    }
    if s.users[&me].friends.len() >= MOST_FRIENDS || s.users[&other].friends.len() >= MOST_FRIENDS {
        return Err(format!("One of you has {} friends already.", MOST_FRIENDS));
    }
    for (a, b) in [(me, other), (other, me)] {
        let u = s.users.get_mut(&a).unwrap();
        u.asks.remove(&b);
        u.asked.remove(&b);
        u.friends.insert(b);
        s.save(a);
    }
    for id in [me, other] {
        if s.online.contains_key(&id) {
            s.send(id, &friends_message(s, id));
        }
    }
    s.send(other, &message("say").with("text", format!("{} is your friend now", s.users[&me].name)));
    Ok(None)
}

/// Of the finishes only the two-color skins and the Khmer dragon can still be got.
fn gun_skin(key: &str) -> bool {
    !key.starts_with("finish/") || key == "finish/khmerdragon" || key.starts_with("finish/duo")
}
