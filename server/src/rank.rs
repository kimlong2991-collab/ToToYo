//! The same rules as in game/rank.cpp of the app.
use crate::state::User;

const STEP: [i64; 9] = [40, 80, 100, 120, 140, 160, 200, 500, 0];
const ENTRY: [i64; 9] = [0, 0, 8, 14, 20, 26, 32, 38, 44];
const DIAMONDS: [i64; 9] = [0, 20, 30, 40, 60, 80, 100, 150, 200];
pub const LEVELS: i64 = 23;
pub const TITLES: [(&str, i64); 5] = [("rookie", 10), ("expert", 30), ("ace", 40), ("elite", 80), ("champion", 200)];

pub fn rank_of(level: i64) -> i64 {
    if level < 21 {
        level / 3
    } else {
        level - 14
    }
}
fn first(rank: i64) -> i64 {
    if rank < 7 {
        rank * 3
    } else {
        rank + 14
    }
}
pub fn points_for(level: i64) -> i64 {
    (0..level.min(LEVELS - 1)).map(|l| STEP[rank_of(l) as usize]).sum()
}
pub fn level_for(points: i64) -> i64 {
    (1..LEVELS).take_while(|l| points >= points_for(*l)).last().unwrap_or(0)
}
pub fn name(level: i64) -> String {
    let n = ["Bronze", "Silver", "Gold", "Platinum", "Diamond", "Master", "Grand Master", "Legendary", "Conqueror"][rank_of(level) as usize];
    if level < 21 {
        format!("{} {}", n, ["I", "II", "III"][(level % 3) as usize])
    } else {
        n.into()
    }
}

#[derive(Default, Debug)]
pub struct Points {
    pub place: i64,
    pub kills: i64,
    pub win: i64,
    pub bots: i64,
    pub entry: i64,
    pub event: i64,
}
pub struct Report {
    pub rank: i64,
    pub teams: i64,
    pub kills: i64,
    pub won: bool,
    pub bots: i64,
}

pub fn points(level: i64, r: &Report, percent: i64) -> Points {
    let place = (40.0 * (r.teams - r.rank).clamp(0, r.teams) as f64 / (r.teams - 1).max(1) as f64).round() as i64;
    let kills = 5 * r.kills.clamp(0, 10);
    let win = if r.won { 20 } else { 0 };
    let earned = place + kills + win;
    let bots = match r.bots {
        0 => -(earned / 5),
        2 => earned / 4,
        _ => 0,
    };
    Points { place, kills, win, bots, entry: ENTRY[rank_of(level) as usize], event: (earned + bots) * (percent - 100).max(0) / 100 }
}

#[derive(Default)]
pub struct Result {
    pub points: Points,
    pub before: i64,
    pub after: i64,
    pub coins: i64,
    pub diamonds: i64,
    pub titles: Vec<usize>,
}

/// Counts a match and pays for new steps and titles. all_wins must be counted before.
pub fn finish(u: &mut User, r: &Report, percent: i64) -> Result {
    let level = level_for(u.points);
    let p = points(level, r, percent);
    let mut out = Result { before: u.points, ..Default::default() };
    u.points = (u.points + p.place + p.kills + p.win + p.bots + p.event - p.entry).clamp(0, 99_999);
    out.points = p;
    out.after = u.points;
    let now = level_for(u.points);
    u.matches += 1;
    u.wins += r.won as i64;
    u.kills += r.kills;
    for level in u.best + 1..=now {
        out.coins += 100;
        out.diamonds += 10;
        if level == first(rank_of(level)) {
            out.diamonds += DIAMONDS[rank_of(level) as usize];
        }
    }
    u.best = u.best.max(now);
    let reached = [true, u.all_wins >= 3, r.kills >= 8, now >= first(4), now >= first(8)];
    for (i, (id, gems)) in TITLES.iter().enumerate() {
        if reached[i] && u.owned.insert(format!("title/{}", id)) {
            out.titles.push(i);
            out.diamonds += gems;
        }
    }
    u.add_coins(out.coins);
    u.add_diamonds(out.diamonds);
    out
}

/// Season, first and last day. Seasons of the admin first, then one every 60 days.
pub fn season_on(known: &[crate::json::J], today: i64) -> (i64, String, i64, i64) {
    const NAMES: [&str; 8] = ["Sun of Angkor", "Moon of Bayon", "Naga River", "Lotus Dawn", "Golden Dunes", "Storm of Stars", "Jade Forest", "Royal Fire"];
    let name = |n: i64| NAMES[(n.max(1) - 1) as usize % NAMES.len()].to_string();
    let mut all: Vec<_> = known.iter().filter(|s| s.int("number") > 0 && s.int("last") >= s.int("first")).map(|s| (s.int("number"), s.str("name").to_string(), s.int("first"), s.int("last"))).collect();
    all.sort_by_key(|s| s.2);
    let mut s = all.first().cloned().unwrap_or((1, name(1), 20815, 20874));
    for k in all {
        if k.2 <= today {
            s = k;
        }
    }
    if s.1.is_empty() {
        s.1 = name(s.0);
    }
    if today > s.3 {
        let more = (today - s.3 - 1) / 60;
        s.0 += more + 1;
        s.2 = s.3 + 1 + more * 60;
        s.3 = s.2 + 59;
        s.1 = name(s.0);
    }
    s
}

/// None if it is no newer season. Otherwise: the old one, its best step and the diamonds for it.
pub fn enter(u: &mut User, number: i64) -> Option<(i64, i64, i64)> {
    if number <= u.season {
        return None;
    }
    let mut end = None;
    if u.season > 0 && u.matches > 0 {
        let gems = 20 + 10 * u.best + DIAMONDS[rank_of(u.best) as usize];
        u.add_diamonds(gems);
        u.past.insert(u.season, u.best);
        end = Some((u.season, u.best, gems));
    }
    u.season = number;
    let level = (level_for(u.points) - 6).max(0);
    u.points = points_for(level);
    u.best = level;
    u.matches = 0;
    u.wins = 0;
    u.kills = 0;
    end
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn same_as_the_app() {
        assert_eq!((points_for(21), points_for(22), level_for(100), level_for(99_999)), (2520, 3020, 2, 22));
        for l in 1..LEVELS {
            assert_eq!((level_for(points_for(l)), level_for(points_for(l) - 1)), (l, l - 1));
        }
        let mut u = User::new(1, "a", String::new(), 0, 0);
        u.all_wins = 1;
        let r = Report { rank: 1, teams: 32, kills: 8, won: true, bots: 1 };
        let out = finish(&mut u, &r, 100);
        // As in core_tests.cpp, without the diamonds for the win.
        assert_eq!((u.points, out.diamonds, out.coins, out.titles), (100, 70, 200, vec![0, 2]));
        assert_eq!(finish(&mut u, &r, 200).after, 300);
        assert_eq!(season_on(&[], 20874).0, 1);
        assert_eq!(season_on(&[], 20875).0, 2);
        assert_eq!(season_on(&[], 20935).0, 3);
        assert!(enter(&mut u, 1).is_none());
        assert!(u.matches == 0 && enter(&mut u, 1).is_none());
        u.points = points_for(13);
        u.best = 14;
        u.matches = 3;
        assert_eq!(enter(&mut u, 2), Some((1, 14, 220)));
        assert_eq!(u.points, points_for(7));
    }
}
