#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "core/color.h"

namespace totoyo {

struct SaveData;

// The ladder: seven ranks with three steps each, then Legendary and Conqueror.
struct RankLook {
    const char* name;
    Color light;   // of the effects
    int step;      // points for each of its steps
    int entry;     // points that a match costs in this rank
    int diamonds;  // for reaching it
};
constexpr int kRanks = 9;
constexpr int kLevels = 23;
constexpr std::array<RankLook, kRanks> kRankLooks{{
    {"Bronze", rgb(0xE08A50), 40, 0, 0},
    {"Silver", rgb(0xC8D4F0), 80, 0, 20},
    {"Gold", rgb(0xFFC83C), 100, 8, 30},
    {"Platinum", rgb(0x4AC4FF), 120, 14, 40},
    {"Diamond", rgb(0x8C6CFF), 140, 20, 60},
    {"Master", rgb(0xC45CFF), 160, 26, 80},
    {"Grand Master", rgb(0xFF4A32), 200, 32, 100},
    {"Legendary", rgb(0xFFB43C), 500, 38, 150},
    {"Conqueror", rgb(0xFFE27A), 0, 44, 200},
}};
constexpr int kLevelCoins = 100;    // for every new step
constexpr int kLevelDiamonds = 10;
constexpr int kWinDiamonds = 5;

constexpr int rankOf(int level) { return level < 21 ? level / 3 : level - 14; }
// The first step of a rank.
constexpr int firstLevel(int rank) { return rank < 7 ? rank * 3 : rank + 14; }
// Points where this step begins.
int pointsFor(int level);
int levelFor(int points);
// How good the bots are for somebody with these points: 0 easy, 1 normal, 2 hard. The same as in server/src/room.rs.
constexpr int botsForRank(int rank) { return rank < 2 ? 0 : rank < 4 ? 1 : 2; }
// Like "Gold II".
std::string rankName(int level);

struct MatchPoints {
    int place = 0;
    int kills = 0;
    int win = 0;
    int bots = 0;   // more against hard bots, less against easy ones
    int entry = 0;  // what is taken away
    int event = 0;  // more during an event of the server
    int total() const { return place + kills + win + bots + event - entry; }
};
// rank: 1 is the best of all teams. bots: 0 easy, 1 normal, 2 hard.
MatchPoints matchPoints(int level, int rank, int teams, int kills, bool won, int bots);

// Things to reach, once for each player.
struct Title {
    const char* id;  // written to the save file: never change it
    const char* name;
    const char* goal;
    int diamonds;
};
constexpr std::array<Title, 5> kTitles{{
    {"rookie", "Rookie", "Play a match", 10},
    {"expert", "Expert", "Win 3 matches", 30},
    {"ace", "Ace", "8 knockouts in a match", 40},
    {"elite", "Elite", "Reach Diamond", 80},
    {"champion", "Season Champion", "Reach Conqueror", 200},
}};

struct RankResult {
    MatchPoints points;
    int pointsBefore = 0;
    int pointsAfter = 0;
    int levelBefore = 0;
    int levelAfter = 0;
    int coins = 0;     // for new steps, already paid
    int diamonds = 0;  // for new steps, titles and the win, already paid
    std::vector<std::size_t> titles;
    bool up() const { return levelAfter > levelBefore; }
};
// Counts a match that is over and pays everything that was reached. save->wins must be counted before.
RankResult finishRanked(SaveData* save, int rank, int teams, int kills, bool won);

// A season has its own points. At its end everybody gets diamonds and starts two ranks lower.
struct Season {
    int number = 1;
    std::string name;
    int64_t first = 0;  // days since 1970
    int64_t last = 0;
};
// "2026-12-28" to days since 1970, or -1.
int64_t dayOf(const std::string& date);
// The seasons of a download, in any order. Without one the game makes a new season every 60 days.
void setSeasons(std::vector<Season> known);
Season seasonOn(int64_t today);

struct SeasonEnd {
    bool ended = false;
    int number = 0;
    int best = 0;      // the best step of that season
    int diamonds = 0;  // already paid
};
int seasonDiamonds(int level);
// Call it with the season of today. Nothing happens if it is the same one, or an older one.
SeasonEnd enterSeason(SaveData* save, const Season& season);

}  // namespace totoyo
