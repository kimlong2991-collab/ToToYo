#include "game/rank.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "game/save_data.h"

namespace totoyo {
namespace {

constexpr int64_t kFirstDay = 20815;  // 2026-12-28
constexpr int64_t kSeasonDays = 60;
constexpr std::array<const char*, 8> kSeasonNames{"Sun of Angkor", "Moon of Bayon", "Naga River", "Lotus Dawn", "Golden Dunes", "Storm of Stars", "Jade Forest", "Royal Fire"};

std::vector<Season>& knownSeasons() {
    static std::vector<Season> known;
    return known;
}

const char* nameOf(int number) { return kSeasonNames[static_cast<std::size_t>(std::max(0, number - 1)) % kSeasonNames.size()]; }

}  // namespace

int pointsFor(int level) {
    int points = 0;
    for (int i = 0; i < std::min(level, kLevels - 1); ++i) {
        points += kRankLooks[static_cast<std::size_t>(rankOf(i))].step;
    }
    return points;
}

int levelFor(int points) {
    int level = 0;
    while (level + 1 < kLevels && points >= pointsFor(level + 1)) {
        ++level;
    }
    return level;
}

std::string rankName(int level) {
    constexpr const char* kSteps[] = {" I", " II", " III"};
    const std::string name = kRankLooks[static_cast<std::size_t>(rankOf(level))].name;
    return level < 21 ? name + kSteps[level % 3] : name;
}

MatchPoints matchPoints(int level, int rank, int teams, int kills, bool won, int bots) {
    MatchPoints p;
    p.place = static_cast<int>(std::lround(40.0f * static_cast<float>(std::clamp(teams - rank, 0, teams)) / static_cast<float>(std::max(1, teams - 1))));
    p.kills = 5 * std::clamp(kills, 0, 10);
    p.win = won ? 20 : 0;
    const int earned = p.place + p.kills + p.win;
    p.bots = bots == 0 ? -earned / 5 : bots == 2 ? earned / 4 : 0;
    p.entry = kRankLooks[static_cast<std::size_t>(rankOf(level))].entry;
    return p;
}

RankResult finishRanked(SaveData* save, int rank, int teams, int kills, bool won) {
    RankResult r;
    r.pointsBefore = save->points;
    r.levelBefore = levelFor(save->points);
    r.points = matchPoints(r.levelBefore, rank, teams, kills, won, save->bots);
    save->points = std::clamp(save->points + r.points.total(), 0, kMostPoints);
    r.pointsAfter = save->points;
    r.levelAfter = levelFor(save->points);
    ++save->seasonMatches;
    save->seasonWins += won ? 1 : 0;
    save->seasonKills += kills;
    if (won) {
        r.diamonds += kWinDiamonds;
    }
    // Every step is paid once in a season, also after falling back.
    for (int level = save->seasonBest + 1; level <= r.levelAfter; ++level) {
        r.coins += kLevelCoins;
        r.diamonds += kLevelDiamonds;
        if (level == firstLevel(rankOf(level))) {
            r.diamonds += kRankLooks[static_cast<std::size_t>(rankOf(level))].diamonds;
        }
    }
    save->seasonBest = std::max(save->seasonBest, r.levelAfter);
    const bool reached[] = {true, save->wins >= 3, kills >= 8, r.levelAfter >= firstLevel(4), r.levelAfter >= firstLevel(8)};
    for (std::size_t i = 0; i < kTitles.size(); ++i) {
        if (reached[i] && save->winTitle(i)) {
            r.titles.push_back(i);
            r.diamonds += kTitles[i].diamonds;
        }
    }
    save->addCoins(r.coins);
    save->addDiamonds(r.diamonds);
    return r;
}

int64_t dayOf(const std::string& date) {
    int year = 0, month = 0, day = 0;
    if (std::sscanf(date.c_str(), "%4d-%2d-%2d", &year, &month, &day) != 3 || year < 2000 || year > 2200 || month < 1 || month > 12 || day < 1 || day > 31) {
        return -1;
    }
    // Years begin in March here, so the leap day is the last day of a year.
    const int64_t y = month <= 2 ? year - 1 : year;
    const int64_t era = y / 400;
    const int64_t inEra = y - era * 400;
    const int64_t inYear = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    return era * 146097 + inEra * 365 + inEra / 4 - inEra / 100 + inYear - 719468;
}

void setSeasons(std::vector<Season> known) {
    known.erase(std::remove_if(known.begin(), known.end(), [](const Season& s) { return s.number < 1 || s.number > 9999 || s.first < 0 || s.last < s.first; }), known.end());
    std::stable_sort(known.begin(), known.end(), [](const Season& a, const Season& b) { return a.first < b.first; });
    knownSeasons() = std::move(known);
}

Season seasonOn(int64_t today) {
    Season season{1, nameOf(1), kFirstDay, kFirstDay + kSeasonDays - 1};
    const std::vector<Season>& known = knownSeasons();
    if (!known.empty()) {
        season = known.front();
        for (const Season& s : known) {
            season = s.first <= today ? s : season;
        }
    }
    if (season.name.empty()) {
        season.name = nameOf(season.number);
    }
    if (today > season.last) {
        // After the last known one they go on by themselves.
        const int64_t more = (today - season.last - 1) / kSeasonDays;
        season.number += static_cast<int>(std::min<int64_t>(more, 5000)) + 1;
        season.first = season.last + 1 + more * kSeasonDays;
        season.last = season.first + kSeasonDays - 1;
        season.name = nameOf(season.number);
    }
    return season;
}

int seasonDiamonds(int level) { return 20 + 10 * level + kRankLooks[static_cast<std::size_t>(rankOf(level))].diamonds; }

SeasonEnd enterSeason(SaveData* save, const Season& season) {
    SeasonEnd end;
    if (season.number <= save->season) {
        return end;
    }
    if (save->season > 0 && save->seasonMatches > 0) {
        end = {true, save->season, save->seasonBest, seasonDiamonds(save->seasonBest)};
        save->addDiamonds(end.diamonds);
        save->past[save->season] = save->seasonBest;
        if (save->past.size() > 50) {
            save->past.erase(save->past.begin());
        }
    }
    save->season = season.number;
    const int level = std::max(0, levelFor(save->points) - 6);
    save->points = pointsFor(level);
    save->seasonBest = level;
    save->seasonMatches = save->seasonWins = save->seasonKills = 0;
    return end;
}

}  // namespace totoyo
