//! Matches of real players. Phones move their own fighter, the phone that hosts also moves the bots. This file
//! passes everything on, keeps the clock, and decides who is out, who has won and what cannot be true.
//!
//! A phone sends frames that begin with a byte below 32, so they are never mistaken for JSON:
//!   1 states: count, then 21 bytes for each fighter (see Seat::record)
//!   2 event:  kind, then what belongs to it, numbers with the low byte first
//!   3 voice:  who may hear it (0 the team, 1 all), a counter, then sound of 60 milliseconds. The others get the
//!     slot of the speaker after the first number. Nothing of it is kept.
use crate::crypt;
use crate::json::J;
use crate::rank::{self, Report};
use crate::state::{now, Link, Out};
use crate::web;
use std::collections::VecDeque;
use std::sync::mpsc::{SyncSender, TrySendError};
use std::sync::{Arc, Mutex, MutexGuard};

pub const SEATS: usize = 32;
pub const RECORD: usize = 21;
pub const WAIT: i64 = 25_000;
const GRACE: i64 = 25_000; // for a phone that lost its connection
const PROTOCOL: i64 = 1;
const ALL: u8 = 1; // 0: only the team
const LONGEST_CHAT: usize = 90;
const LONGEST_VOICE: usize = 520;
const MOST_SPEAKERS: usize = 5; // of those that everybody hears
const VOICE_REACH: f32 = 160.0; // meters, for strangers in a match

pub mod event {
    pub const SHOT: u8 = 1;
    pub const THROW: u8 = 2;
    pub const HIT: u8 = 3;
    pub const DOWN: u8 = 4;
    pub const LOOT: u8 = 5;
    pub const OPEN: u8 = 6;
    pub const HEAL: u8 = 7;
    pub const CAR: u8 = 8;
    pub const DOOR: u8 = 9;
    pub const READY: u8 = 10;
    pub const DANCE: u8 = 11;
    pub const CHAT: u8 = 12;
    pub const MARK: u8 = 13;
    pub const HOST: u8 = 17;
    pub const WIN: u8 = 19;
    pub const BEGIN: u8 = 20;
}
use event::*;

// 254: the zone
pub const BY_LEFT: u8 = 253;
pub const NOBODY: u8 = 255;

/// What the weapons of the app can do at most. Written by catalog_export of the app.
struct Gun {
    hit: f32,
    second: f32,
    range: f32,
}
fn guns() -> Vec<Gun> {
    match J::parse(include_str!("guns.json")) {
        Some(J::Arr(l)) => l.iter().map(|g| Gun { hit: g.int("h") as f32, second: g.int("m") as f32, range: g.int("r") as f32 }).collect(),
        _ => Vec::new(),
    }
}

#[derive(Clone)]
pub struct Seat {
    pub user: u32, // 0: a bot
    pub name: String,
    pub look: String,
    pub points: i64,
    tx: Option<SyncSender<Out>>,
    away: i64, // since when the phone is gone, 0: it is here
    pub alive: bool,
    settled: bool,
    ready: bool,
    pub kills: i64,
    /// slot, travel and stance, more flags, gun, second gun, health, x y z, speed, yaw, pitch, heading, blade, bag
    record: [u8; RECORD],
    fresh: bool,
    seen: bool,
    anchor: (f32, f32, i64, u8), // x, z, time, travel: where it was a second ago
    strikes: u32,
    dealt: VecDeque<(i64, f32)>,
    taken: VecDeque<(i64, f32, u8)>, // time, damage, who
    lag: u32,
    chat: (f32, i64),  // messages that are left, and when that was counted
    voice: (f32, i64), // the same for pieces of voice
    spoke: i64,        // when all could hear it last
}
/// Takes one from a store that fills up again. False if it is empty.
fn may(store: &mut (f32, i64), most: f32, each_second: f32, at: i64) -> bool {
    store.0 = (store.0 + (at - store.1).max(0) as f32 / 1000.0 * each_second).min(most);
    store.1 = at;
    if store.0 < 1.0 {
        return false;
    }
    store.0 -= 1.0;
    true
}
impl Seat {
    fn bot() -> Seat {
        Seat {
            user: 0,
            name: String::new(),
            look: String::new(),
            points: 0,
            tx: None,
            away: 0,
            alive: true,
            settled: false,
            ready: false,
            kills: 0,
            record: [0; RECORD],
            fresh: false,
            seen: false,
            anchor: (0.0, 0.0, 0, 0),
            strikes: 0,
            dealt: VecDeque::new(),
            taken: VecDeque::new(),
            lag: 0,
            chat: (5.0, 0),
            voice: (20.0, 0),
            spoke: 0,
        }
    }
    fn here(&self) -> bool {
        self.user != 0 && self.tx.is_some()
    }
    fn place(&self) -> (f32, f32) {
        let n = |i: usize| i16::from_le_bytes([self.record[i], self.record[i + 1]]) as f32 / 32.0;
        (n(6), n(10))
    }
    fn send(&mut self, out: Out, must: bool) {
        if let Some(tx) = &self.tx {
            match tx.try_send(out) {
                Ok(()) => self.lag = 0,
                // Old places are worth nothing, so a slow line just gets fewer of them.
                Err(TrySendError::Full(_)) if !must && self.lag < 200 => self.lag += 1,
                Err(_) => self.tx = None,
            }
        }
    }
}

/// Somebody is out or has won.
pub struct Done {
    pub user: u32,
    pub report: Report,
    pub left: bool,
}

pub struct Room {
    pub id: u32,
    pub key: String,
    map: String,
    pub team: usize,
    seed: u32,
    level: i64,
    opened: i64,
    start: i64,
    pub begun: bool,
    pub over: bool,
    won: bool,
    host: usize,
    heard_host: i64,
    turn: u64,
    pub seats: Vec<Seat>,
    done: Vec<Done>,
    guns: Vec<Gun>,
}
pub type SharedRoom = Arc<Mutex<Room>>;
/// The seat of a connection. The connection reads it without waiting for the big lock.
pub type Chair = Arc<Mutex<Option<(SharedRoom, usize)>>>;

pub fn open(room: &SharedRoom) -> MutexGuard<'_, Room> {
    room.lock().unwrap_or_else(|e| e.into_inner())
}

pub struct Guest {
    pub user: u32,
    pub name: String,
    pub look: String,
    pub points: i64,
    pub tx: SyncSender<Out>,
}

fn event(kind: u8, more: &[u8]) -> Vec<u8> {
    let mut b = vec![2, kind];
    b.extend_from_slice(more);
    b
}

impl Room {
    pub fn new(id: u32, key: &str, map: &str, team: usize, points: i64) -> Room {
        let rank = rank::rank_of(rank::level_for(points));
        let at = now();
        Room {
            id,
            key: key.into(),
            map: map.into(),
            team,
            seed: crypt::random_below(2_000_000_000) + 1,
            level: if rank < 2 { 0 } else if rank < 4 { 1 } else { 2 },
            opened: at,
            start: at + WAIT,
            begun: false,
            over: false,
            won: false,
            host: 0,
            heard_host: at,
            turn: 0,
            seats: vec![Seat::bot(); SEATS],
            done: Vec::new(),
            guns: guns(),
        }
    }
    pub fn humans(&self) -> usize {
        self.seats.iter().filter(|s| s.user != 0).count()
    }
    pub fn average(&self) -> i64 {
        let n = self.humans().max(1) as i64;
        self.seats.iter().filter(|s| s.user != 0).map(|s| s.points).sum::<i64>() / n
    }
    /// Where these players could sit together. A party gets a team of its own if there is one.
    pub fn free_team(&self, count: usize) -> Option<usize> {
        if self.begun || self.over || count > self.team || self.start - now() < 2_000 {
            return None;
        }
        let used = |t: usize| self.seats[t * self.team..(t + 1) * self.team].iter().filter(|s| s.user != 0).count();
        let teams = SEATS / self.team;
        if count < self.team {
            // Lonely players fill up teams that need somebody.
            if let Some(t) = (0..teams).find(|t| used(*t) > 0 && used(*t) + count <= self.team) {
                return Some(t);
            }
        }
        (0..teams).find(|t| used(*t) == 0)
    }
    pub fn sit(&mut self, team: usize, guest: Guest) -> usize {
        let first = team * self.team;
        let slot = (first..first + self.team).find(|i| self.seats[*i].user == 0).unwrap_or(first);
        let mut seat = Seat::bot();
        seat.user = guest.user;
        seat.name = guest.name;
        seat.look = guest.look;
        seat.points = guest.points;
        seat.tx = Some(guest.tx);
        self.seats[slot] = seat;
        if !self.seats[self.host].here() {
            self.host = slot;
        }
        slot
    }
    pub fn time(&self) -> i64 {
        now() - self.start
    }
    pub fn hello(&self, slot: usize, again: bool) -> J {
        let who = self.seats.iter().enumerate().filter(|(_, s)| s.user != 0).map(|(i, s)| J::obj().with("s", i).with("n", &s.name[..]).with("l", &s.look[..]).with("p", s.points).with("id", s.user)).collect::<Vec<_>>();
        let dead = self.seats.iter().enumerate().filter(|(_, s)| !s.alive).map(|(i, _)| J::from(i)).collect::<Vec<_>>();
        J::obj().with("t", "room").with("id", self.id).with("seed", self.seed).with("team", self.team).with("map", &self.map[..]).with("slot", slot).with("host", self.host).with("level", self.level).with("time", self.time()).with("begun", self.begun).with("again", again).with("who", who).with("dead", dead)
    }
    /// Everybody hears who is there.
    pub fn tell_seats(&mut self) {
        for i in 0..SEATS {
            let text = self.hello(i, false).text();
            self.seats[i].send(Out::Text(text), true);
        }
    }
    fn all(&mut self, message: &[u8], but: usize) {
        let frame = Arc::new(web::frame(2, message));
        for i in 0..SEATS {
            if i != but {
                self.seats[i].send(Out::Data(frame.clone()), true);
            }
        }
    }
    /// The phone that moves this fighter.
    fn owner(&self, slot: usize) -> usize {
        if self.seats[slot].user != 0 {
            slot
        } else {
            self.host
        }
    }
    fn teams_left(&self) -> usize {
        self.seats.chunks(self.team).filter(|t| t.iter().any(|s| s.alive)).count()
    }

    fn settle(&mut self, slot: usize, left: bool) {
        let team = slot / self.team;
        let others = self.seats.chunks(self.team).enumerate().filter(|(t, c)| *t != team && c.iter().any(|s| s.alive)).count() as i64;
        let teams = (SEATS / self.team) as i64;
        let level = self.level;
        let seat = &mut self.seats[slot];
        if seat.user == 0 || seat.settled {
            return;
        }
        seat.settled = true;
        let won = others == 0 && !left && seat.alive;
        let rank = if won { 1 } else { (others + 1).max(if left { 2 } else { 1 }).min(teams) };
        self.done.push(Done { user: seat.user, report: Report { rank, teams, kills: seat.kills, won: rank == 1, bots: level }, left });
    }

    fn down(&mut self, slot: usize, by: u8, gun: u8, flags: u8, from: usize) {
        if !self.begun || !self.seats[slot].alive {
            return;
        }
        // Only somebody who really hit it a moment ago gets the point.
        let at = now();
        let mut credit = by;
        if (by as usize) < SEATS {
            let real = by as usize != slot && self.seats[slot].taken.iter().any(|t| t.2 == by && at - t.0 < 12_000);
            // The phone that hosts hurts its own bots without telling.
            let inside = self.seats[slot].user == 0 && self.owner(by as usize) == self.host;
            if !real && !inside {
                credit = NOBODY;
            }
        }
        self.seats[slot].alive = false;
        if (credit as usize) < SEATS && credit as usize / self.team != slot / self.team {
            self.seats[credit as usize].kills += 1;
        }
        self.all(&event(DOWN, &[slot as u8, credit, gun, flags]), from);
        self.settle(slot, by == BY_LEFT);
        self.check_end();
    }
    fn check_end(&mut self) {
        if self.begun && !self.won && self.teams_left() <= 1 {
            self.won = true;
            let team = self.seats.iter().position(|s| s.alive).map_or(0, |i| i / self.team);
            self.all(&event(WIN, &[team as u8]), SEATS);
            for i in 0..SEATS {
                if self.seats[i].alive {
                    self.settle(i, false);
                }
            }
        }
    }

    /// A frame of a phone.
    pub fn take(&mut self, slot: usize, data: &[u8]) {
        if self.over || self.seats[slot].user == 0 {
            return;
        }
        match data.first() {
            Some(1) => self.states(slot, &data[1..]),
            Some(2) if data.len() >= 2 => self.happens(slot, data[1], &data[2..]),
            Some(3) if data.len() > 3 && data.len() <= LONGEST_VOICE => self.voice(slot, data[1], &data[2..]),
            _ => {}
        }
    }
    fn states(&mut self, slot: usize, data: &[u8]) {
        let at = now();
        if slot == self.host {
            self.heard_host = at;
        }
        for r in data.get(1..).unwrap_or(&[]).chunks_exact(RECORD).take(SEATS) {
            let who = r[0] as usize;
            if who >= SEATS || self.owner(who) != slot || !self.seats[who].alive {
                continue;
            }
            let human = who == slot;
            let seat = &mut self.seats[who];
            seat.record.copy_from_slice(r);
            seat.fresh = true;
            seat.seen = true;
            if !human {
                continue;
            }
            // Nobody is faster than the game allows.
            let (x, z) = seat.place();
            let travel = r[1] & 7;
            let passed = at - seat.anchor.2;
            if seat.anchor.2 == 0 || !self.begun {
                seat.anchor = (x, z, at, travel);
            } else if passed >= 1000 {
                const FASTEST: [f32; 8] = [60.0, 70.0, 45.0, 16.0, 30.0, 12.0, 48.0, 60.0];
                let most = FASTEST[travel as usize].max(FASTEST[seat.anchor.3 as usize]);
                let way = ((x - seat.anchor.0).powi(2) + (z - seat.anchor.1).powi(2)).sqrt();
                if way > most * 1.4 * passed.min(20_000) as f32 / 1000.0 + 8.0 {
                    seat.strikes += 1;
                    println!("strange move of {}: {:.0} m in {} ms", seat.user, way, passed);
                }
                seat.anchor = (x, z, at, travel);
                if seat.strikes >= 6 {
                    self.down(slot, BY_LEFT, 0, 0, SEATS);
                    return;
                }
            }
        }
    }
    fn happens(&mut self, slot: usize, kind: u8, data: &[u8]) {
        let first = data.first().copied().unwrap_or(NOBODY) as usize;
        match kind {
            READY => {
                self.seats[slot].ready = true;
                if !self.begun && self.seats.iter().all(|s| !s.here() || s.ready) {
                    self.start = self.start.min(now() + 600);
                }
            }
            SHOT | THROW if data.len() == 12 && first < SEATS && self.owner(first) == slot && self.seats[first].alive => {
                self.all(&event(kind, data), slot);
            }
            HIT if data.len() == 12 && self.begun => self.hit(slot, data),
            DOWN if data.len() == 4 && first < SEATS && self.owner(first) == slot => self.down(first, data[1], data[2], data[3], slot),
            // The own fighter, or a bot of this phone. 0 ends the dance.
            DANCE if data.len() == 2 && first < SEATS && self.owner(first) == slot && self.seats[first].alive => {
                let frame = Arc::new(web::frame(2, &event(kind, data)));
                for i in 0..SEATS {
                    if i != slot {
                        self.seats[i].send(Out::Data(frame.clone()), false);
                    }
                }
            }
            // A target on the map, only for the own team.
            MARK if data.len() == 8 && first == slot && data[1] <= 1 && self.begun => {
                let frame = Arc::new(web::frame(2, &event(kind, data)));
                let team = slot / self.team * self.team;
                for i in (team..(team + self.team).min(SEATS)).filter(|i| *i != slot) {
                    self.seats[i].send(Out::Data(frame.clone()), false);
                }
            }
            CHAT if data.len() >= 2 && data.len() <= LONGEST_CHAT + 1 => self.chat(slot, data[0], &data[1..]),
            LOOT if data.len() == 13 && self.begun => self.all(&event(kind, data), slot),
            DOOR if data.len() == 3 && data[2] <= 2 && self.begun => self.all(&event(kind, data), slot),
            OPEN if data.len() == 1 && self.begun => self.all(&event(kind, data), slot),
            CAR if data.len() == 12 && self.begun => {
                let frame = Arc::new(web::frame(2, &event(kind, data)));
                for i in 0..SEATS {
                    if i != slot {
                        self.seats[i].send(Out::Data(frame.clone()), false);
                    }
                }
            }
            HEAL if data.len() == 2 && first < SEATS && first / self.team == slot / self.team && data[1] <= 40 => {
                let owner = self.owner(first);
                self.seats[owner].send(Out::Data(Arc::new(web::frame(2, &event(kind, data)))), true);
            }
            _ => {}
        }
    }
    /// Who hears this player. Who is out can only talk with the own team.
    fn listeners(&self, slot: usize, scope: u8, reach: f32) -> Vec<usize> {
        let here = self.seats[slot].place();
        (0..SEATS)
            .filter(|i| {
                if *i == slot || !self.seats[*i].here() {
                    return false;
                }
                if *i / self.team == slot / self.team {
                    return true;
                }
                if scope != ALL || !self.seats[slot].alive {
                    return false;
                }
                let there = self.seats[*i].place();
                !self.begun || (there.0 - here.0).powi(2) + (there.1 - here.1).powi(2) < reach * reach
            })
            .collect()
    }
    fn chat(&mut self, slot: usize, scope: u8, text: &[u8]) {
        if scope > ALL || !may(&mut self.seats[slot].chat, 5.0, 0.8, now()) {
            return;
        }
        // Only letters that every phone can show.
        let clean: Vec<u8> = text.iter().map(|c| if (32..127).contains(c) { *c } else { b' ' }).collect();
        let clean = String::from_utf8_lossy(&clean).trim().to_string();
        if clean.is_empty() {
            return;
        }
        let mut data = vec![scope, slot as u8];
        data.extend_from_slice(clean.as_bytes());
        let frame = Arc::new(web::frame(2, &event(CHAT, &data)));
        for i in self.listeners(slot, scope, 1.0e6) {
            self.seats[i].send(Out::Data(frame.clone()), true);
        }
    }
    fn voice(&mut self, slot: usize, scope: u8, data: &[u8]) {
        let at = now();
        if scope > ALL || !may(&mut self.seats[slot].voice, 20.0, 20.0, at) {
            return;
        }
        if scope == ALL {
            // When too many speak at once nobody understands a word.
            let others = self.seats.iter().enumerate().filter(|(i, s)| *i != slot && at - s.spoke < 400).count();
            if others >= MOST_SPEAKERS {
                return;
            }
            self.seats[slot].spoke = at;
        }
        let mut out = vec![3, scope, slot as u8];
        out.extend_from_slice(data);
        let frame = Arc::new(web::frame(2, &out));
        for i in self.listeners(slot, scope, VOICE_REACH) {
            self.seats[i].send(Out::Data(frame.clone()), false);
        }
    }
    /// by, victim, damage in eighths, flags (1 head, 2 grenade, 4 car), gun, place
    fn hit(&mut self, slot: usize, data: &[u8]) {
        let (by, victim) = (data[0] as usize, data[1] as usize);
        let damage = u16::from_le_bytes([data[2], data[3]]) as f32 / 8.0;
        let (flags, id) = (data[4], data[5] as usize);
        if by >= SEATS || victim >= SEATS || by == victim || by / self.team == victim / self.team || self.owner(by) != slot || !self.seats[victim].alive || !self.seats[victim].seen {
            return;
        }
        let at = now();
        // A rocket or grenade may still fly when its owner is out.
        if !self.seats[by].alive && flags & 2 == 0 {
            return;
        }
        let gun = self.guns.get(id);
        let (most, second, range) = match gun {
            _ if flags & 4 != 0 => (400.0, 900.0, 14.0),
            _ if id == 0 && flags & 2 != 0 => (200.0, 900.0, 120.0),
            Some(g) => (g.hit, g.second, g.range * 1.2 + 25.0),
            None => return,
        };
        let (a, b) = (self.seats[by].place(), self.seats[victim].place());
        let far = ((a.0 - b.0).powi(2) + (a.1 - b.1).powi(2)).sqrt();
        let alive = self.seats[by].alive;
        let dealt = &mut self.seats[by].dealt;
        while dealt.front().map_or(false, |d| at - d.0 > 1000) {
            dealt.pop_front();
        }
        let sum: f32 = dealt.iter().map(|d| d.1).sum();
        if damage <= 0.0 || damage > most + 1.0 || sum + damage > second + most + 1.0 || (far > range && alive) {
            return;
        }
        dealt.push_back((at, damage));
        let seat = &mut self.seats[victim];
        while seat.taken.front().map_or(false, |d| at - d.0 > 12_000) {
            seat.taken.pop_front();
        }
        seat.taken.push_back((at, damage, by as u8));
        let owner = self.owner(victim);
        if owner == slot {
            return;
        }
        self.seats[owner].send(Out::Data(Arc::new(web::frame(2, &event(HIT, data)))), true);
        // Nobody can take this much in a few seconds, however fast he heals.
        let seat = &self.seats[victim];
        if seat.user != 0 && seat.taken.iter().map(|t| t.1).sum::<f32>() > 700.0 {
            self.down(victim, by as u8, id as u8, flags, SEATS);
        }
    }

    /// The connection of this seat is gone. It may come back.
    pub fn away(&mut self, slot: usize) {
        self.seats[slot].tx = None;
        self.seats[slot].away = now();
    }
    pub fn back(&mut self, slot: usize, tx: SyncSender<Out>) {
        let seat = &mut self.seats[slot];
        seat.tx = Some(tx);
        seat.away = 0;
        seat.anchor.2 = 0;
        let text = self.hello(slot, true).text();
        self.seats[slot].send(Out::Text(text), true);
    }
    /// The player went back to the lobby.
    pub fn leave(&mut self, slot: usize) {
        if self.begun {
            self.down(slot, BY_LEFT, 0, 0, slot);
            self.seats[slot].tx = None;
            self.seats[slot].away = 1;
        } else {
            self.seats[slot] = Seat::bot();
            self.tell_seats();
        }
    }

    /// Called about 15 times each second.
    pub fn tick(&mut self) -> Vec<Done> {
        let at = now();
        self.turn += 1;
        if !self.seats.iter().any(|s| s.user != 0 && (s.here() || (s.alive && at - s.away < GRACE))) {
            // Nobody is left to see it.
            for i in 0..SEATS {
                if self.begun && self.seats[i].alive {
                    self.settle(i, true);
                }
            }
            self.over = true;
            return std::mem::take(&mut self.done);
        }
        for i in 0..SEATS {
            let s = &self.seats[i];
            let patience = if self.begun { GRACE } else { 4_000 };
            if s.user != 0 && s.tx.is_none() && s.alive && s.away > 0 && at - s.away > patience {
                self.leave(i);
            }
        }
        if !self.seats[self.host].here() || (self.begun && at - self.heard_host > 2_500 && self.seats.iter().filter(|s| s.here()).count() > 1) {
            let old = self.host;
            // Players who are still in the match first.
            let next = (0..SEATS).filter(|i| self.seats[*i].here() && *i != old).min_by_key(|i| !self.seats[*i].alive);
            if let Some(next) = next {
                self.host = next;
                self.heard_host = at;
                self.all(&event(HOST, &[next as u8]), SEATS);
            }
        }
        if !self.begun && at >= self.start {
            self.begun = true;
            self.start = at;
            self.heard_host = at;
            for s in &mut self.seats {
                s.seen = false;
                s.anchor.2 = 0;
            }
            self.all(&event(BEGIN, &[]), SEATS);
        }
        self.send_states();
        std::mem::take(&mut self.done)
    }
    fn send_states(&mut self) {
        let time = (self.time() as i32).to_le_bytes();
        let fresh: Vec<usize> = (0..SEATS).filter(|i| self.seats[*i].fresh).collect();
        for me in 0..SEATS {
            if !self.seats[me].here() {
                continue;
            }
            let here = self.seats[me].place();
            let mut out = vec![1, time[0], time[1], time[2], time[3], 0];
            for i in &fresh {
                if self.owner(*i) == me {
                    continue;
                }
                let there = self.seats[*i].place();
                let far = (there.0 - here.0).abs().max((there.1 - here.1).abs());
                // Fighters far away do not need every step.
                if self.begun && far > 260.0 && (self.turn + *i as u64) % 4 != 0 {
                    continue;
                }
                out.extend_from_slice(&self.seats[*i].record);
                out[5] += 1;
            }
            if out[5] > 0 || self.turn % 8 == 0 {
                self.seats[me].send(Out::Data(Arc::new(web::frame(2, &out))), false);
            }
        }
        for i in fresh {
            self.seats[i].fresh = false;
        }
    }
    pub fn age(&self) -> i64 {
        now() - self.opened
    }
}

/// Checks what a phone wants to play. None if this app is too old for it.
pub fn wish(m: &J) -> Option<(usize, String, String)> {
    let team = m.int("team");
    let map = m.str("map");
    let sum = m.str("sum");
    let fine = |s: &str, most: usize| !s.is_empty() && s.len() <= most && s.bytes().all(|c| c.is_ascii_alphanumeric() || c == b'_' || c == b'-');
    if m.int("v") != PROTOCOL || ![1, 2, 4].contains(&team) || !fine(map, 40) || !fine(sum, 20) {
        return None;
    }
    Some((team as usize, map.to_string(), format!("{} {} {}", team, map, sum)))
}
pub fn guest(l: &Link, user: &crate::state::User) -> Guest {
    Guest { user: user.id, name: user.name.clone(), look: l.wears.clone(), points: user.points, tx: l.tx.clone() }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::sync::mpsc::{sync_channel, Receiver};

    fn join(room: &mut Room, user: u32) -> (usize, Receiver<Out>) {
        let (tx, rx) = sync_channel(300);
        let team = room.free_team(1).unwrap();
        (room.sit(team, Guest { user, name: format!("P{}", user), look: String::new(), points: 0, tx }), rx)
    }
    fn record(slot: usize, x: f32) -> Vec<u8> {
        let mut r = vec![0; RECORD];
        r[0] = slot as u8;
        r[1] = 3;
        r[6..8].copy_from_slice(&((x * 32.0) as i16).to_le_bytes());
        r
    }
    fn state(room: &mut Room, slot: usize, all: &[(usize, f32)]) {
        let mut m = vec![1, all.len() as u8];
        for (s, x) in all {
            m.extend(record(*s, *x));
        }
        room.take(slot, &m);
    }
    fn begin(room: &mut Room) {
        room.start = now();
        room.tick();
        assert!(room.begun);
    }
    fn hit(by: usize, victim: usize, damage: f32, gun: u8) -> Vec<u8> {
        let d = ((damage * 8.0) as u16).to_le_bytes();
        vec![2, HIT, by as u8, victim as u8, d[0], d[1], 0, gun, 0, 0, 0, 0, 0, 0]
    }
    fn events(rx: &Receiver<Out>, kind: u8) -> usize {
        rx.try_iter().filter(|o| matches!(o, Out::Data(d) if d[2..].starts_with(&[2, kind]) )).count()
    }

    #[test]
    fn fight_of_two() {
        let mut room = Room::new(1, "k", "m", 1, 0);
        let (a, ra) = join(&mut room, 10);
        let (b, rb) = join(&mut room, 20);
        assert!(a != b && room.host == a);
        begin(&mut room);
        state(&mut room, a, &[(a, 0.0), (5, 10.0)]);
        state(&mut room, b, &[(b, 30.0), (6, 10.0)]); // it does not host, so its bot is not heard
        assert!(room.seats[5].seen && !room.seats[6].seen);
        room.tick();
        // Not more than the weapon can do, not from too far away, not with the hand of another one.
        room.take(a, &hit(a, b, 5000.0, 1));
        room.take(b, &hit(a, b, 20.0, 1));
        assert_eq!(events(&rb, HIT), 0);
        room.take(a, &hit(a, b, 27.0, 1));
        assert_eq!(events(&rb, HIT), 1);
        // Doors: open, closed or broken, nothing else.
        room.take(a, &[2, DOOR, 7, 0, 2]);
        room.take(a, &[2, DOOR, 7, 0, 3]);
        room.take(a, &[2, DOOR, 7]);
        assert_eq!(events(&rb, DOOR), 1);
        // Only the own phone says that somebody is out, or the damage does.
        room.take(a, &[2, DOWN, b as u8, a as u8, 1, 0]);
        assert!(room.seats[b].alive);
        room.take(b, &[2, DOWN, b as u8, a as u8, 1, 0]);
        assert!(!room.seats[b].alive && room.seats[a].kills == 1);
        assert_eq!(events(&ra, DOWN), 1);
        let done = room.tick();
        assert!(done.len() == 1 && done[0].user == 20 && done[0].report.rank == 32 && !done[0].left);
        // The host says that its bots are out, and the last one wins.
        for i in 0..SEATS {
            if i != a && i != b {
                room.take(a, &[2, DOWN, i as u8, a as u8, 1, 0]);
            }
        }
        let done = room.tick();
        assert!(done.len() == 1 && done[0].user == 10 && done[0].report.won && done[0].report.rank == 1 && done[0].report.kills == 31);
        assert_eq!(events(&ra, WIN), 1);
    }

    #[test]
    fn no_credit_without_a_hit() {
        let mut room = Room::new(1, "k", "m", 2, 0);
        let (a, _ra) = join(&mut room, 10);
        let (b, _rb) = join(&mut room, 20);
        assert_eq!(a / 2, b / 2); // both are in one team
        let (c, _rc) = join(&mut room, 30);
        begin(&mut room);
        state(&mut room, b, &[(b, 0.0)]);
        state(&mut room, c, &[(c, 0.0)]);
        room.take(b, &hit(b, a, 20.0, 1)); // friends
        room.take(c, &[2, DOWN, c as u8, b as u8, 1, 0]);
        assert!(!room.seats[c].alive && room.seats[b].kills == 0);
        // Immortal phones are taken out.
        let (mut room, mut rx) = (Room::new(2, "k", "m", 1, 0), Vec::new());
        for u in 1..=2 {
            rx.push(join(&mut room, u).1);
        }
        begin(&mut room);
        state(&mut room, 0, &[(0, 0.0)]);
        state(&mut room, 1, &[(1, 0.0)]);
        for _ in 0..60 {
            room.take(0, &hit(0, 1, 20.0, 1));
            for d in &mut room.seats[0].dealt {
                d.0 -= 200;
            }
        }
        assert!(!room.seats[1].alive && room.seats[0].kills == 1);
    }

    #[test]
    fn host_leaves() {
        let mut room = Room::new(1, "k", "m", 1, 0);
        let (a, _ra) = join(&mut room, 10);
        let (b, rb) = join(&mut room, 20);
        begin(&mut room);
        room.away(a);
        room.tick();
        assert!(room.host == b && events(&rb, HOST) == 1 && room.seats[a].alive);
        // Back in time.
        let (tx, ra) = sync_channel(300);
        room.back(a, tx);
        assert!(matches!(ra.try_recv(), Ok(Out::Text(t)) if t.contains("\"again\":true")));
        // Gone for too long.
        room.away(a);
        room.seats[a].away -= GRACE + 1;
        let done = room.tick();
        assert!(!room.seats[a].alive && done.len() == 1 && done[0].left && done[0].report.rank > 1);
        room.leave(b);
        assert!(room.tick().len() == 1 && room.over);
    }

    #[test]
    fn too_fast() {
        let mut room = Room::new(1, "k", "m", 1, 0);
        let (a, _ra) = join(&mut room, 10);
        let (_b, _rb) = join(&mut room, 20);
        begin(&mut room);
        for i in 0..20 {
            state(&mut room, a, &[(a, if i % 2 == 0 { 0.0 } else { 300.0 })]);
            room.seats[a].anchor.2 -= 1100;
        }
        assert!(!room.seats[a].alive);
        let mut room = Room::new(1, "k", "m", 1, 0);
        let (a, _ra) = join(&mut room, 10);
        begin(&mut room);
        for i in 0..60 {
            state(&mut room, a, &[(a, i as f32 * 9.0)]);
            room.seats[a].anchor.2 -= 1000;
        }
        assert!(room.seats[a].alive && room.seats[a].strikes == 0);
    }

    fn heard(rx: &Receiver<Out>) -> (usize, usize, Vec<u8>) {
        let (mut chats, mut voices, mut last) = (0, 0, Vec::new());
        for o in rx.try_iter() {
            if let Out::Data(d) = o {
                let body = if d[1] == 126 { &d[4..] } else { &d[2..] };
                if body.starts_with(&[2, CHAT]) {
                    chats += 1;
                    last = body[2..].to_vec();
                } else if body.first() == Some(&3) {
                    voices += 1;
                    last = body.to_vec();
                }
            }
        }
        (chats, voices, last)
    }

    #[test]
    fn talk_and_dance() {
        let mut room = Room::new(1, "k", "m", 2, 0);
        let (a, ra) = join(&mut room, 10);
        let (b, rb) = join(&mut room, 20); // a friend
        let (c, rc) = join(&mut room, 30); // an enemy
        let (d, rd) = join(&mut room, 40);
        assert!(a / 2 == b / 2 && c / 2 == d / 2 && a / 2 != c / 2);
        // On the waiting island all hear each other, and the team hears its own words.
        room.take(a, &[&[2, CHAT, 1][..], b"hi \x07all"].concat());
        assert_eq!(heard(&rb), (1, 0, [&[1, a as u8][..], b"hi  all"].concat()));
        assert_eq!(heard(&rc).0, 1);
        room.take(a, &[&[2, CHAT, 0][..], b"team"].concat());
        assert!(heard(&rb).0 == 1 && heard(&rc).0 == 0 && heard(&ra).0 == 0);
        let voice = |scope: u8| [vec![3, scope, 7], vec![9; 483]].concat();
        room.take(a, &voice(1));
        let (_, n, last) = heard(&rd);
        assert!(n == 1 && last[..4] == [3, 1, a as u8, 7] && last.len() == 487);
        // In a match strangers hear a voice only nearby.
        begin(&mut room);
        for (slot, x) in [(a, 0.0), (b, 900.0), (c, 50.0), (d, 400.0)] {
            state(&mut room, slot, &[(slot, x)]);
        }
        heard(&rb);
        heard(&rc);
        heard(&rd);
        room.take(a, &voice(1));
        assert!(heard(&rb).1 == 1 && heard(&rc).1 == 1 && heard(&rd).1 == 0);
        // Dances: only the own fighter.
        room.take(a, &[2, DANCE, a as u8, 3]);
        room.take(a, &[2, DANCE, c as u8, 3]);
        assert_eq!(events(&rc, DANCE), 1);
        // A target on the map: only for the team, and only the own one.
        heard(&rb);
        heard(&rc);
        room.take(a, &[2, MARK, a as u8, 1, 0, 1, 0, 0, 0, 2]);
        room.take(a, &[2, MARK, b as u8, 1, 0, 1, 0, 0, 0, 2]);
        assert_eq!((events(&rb, MARK), events(&rc, MARK)), (1, 0));
        // Who is out talks only with the team.
        room.take(a, &[2, DOWN, a as u8, NOBODY, 1, 0]);
        heard(&rb);
        heard(&rc);
        room.take(a, &[&[2, CHAT, 1][..], b"left"].concat());
        assert!(heard(&rb).0 == 1 && heard(&rc).0 == 0);
        // Not a flood of either.
        for _ in 0..200 {
            room.take(c, &[&[2, CHAT, 1][..], b"x"].concat());
            room.take(c, &voice(0));
        }
        let (chats, voices, _) = heard(&rd);
        assert!(chats <= 6 && voices <= 22 && voices > 10);
    }

    #[test]
    fn strange_frames() {
        let mut room = Room::new(1, "k", "m", 1, 0);
        let (a, _ra) = join(&mut room, 10);
        begin(&mut room);
        let mut n = 7u32;
        for _ in 0..20_000 {
            let len = n as usize % 40;
            let data: Vec<u8> = (0..len)
                .map(|i| {
                    n = n.wrapping_mul(1_103_515_245).wrapping_add(12_345);
                    if i == 0 { (n >> 16) as u8 % 4 } else if i == 1 { (n >> 16) as u8 % 22 } else { (n >> 16) as u8 }
                })
                .collect();
            n = n.wrapping_mul(1_103_515_245).wrapping_add(12_345) >> 1;
            room.take(a, &data);
        }
        room.tick();
    }
}
