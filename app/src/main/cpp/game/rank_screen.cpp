// The rank: badges with their light, the ladder, seasons, and the show after a rank up.
#include <algorithm>
#include <cmath>
#include <iterator>

#include "game/game.h"
#include "game/rank.h"
#include "game/shine.h"

namespace totoyo {
namespace {

using namespace shine;

const Color kNight = rgb(0x0A0F2C);

std::string signedNumber(int value) { return (value >= 0 ? "+" : "") + std::to_string(value); }

// How far it is from this step to the next one.
float progressOf(int points) {
    const int level = levelFor(points);
    if (level + 1 >= kLevels) {
        return 1.0f;
    }
    const int from = pointsFor(level);
    return static_cast<float>(points - from) / static_cast<float>(pointsFor(level + 1) - from);
}

std::string wayOf(int points) {
    const int level = levelFor(points);
    return level + 1 >= kLevels ? std::to_string(points) + " points" : std::to_string(points) + " / " + std::to_string(pointsFor(level + 1)) + " points";
}

// Small lines of light that jump around the badge.
void lightning(UiRenderer& draw, float x, float y, float radius, float seconds, Color color) {
    for (int i = 0; i < 4; ++i) {
        const float own = seconds * 1.7f + static_cast<float>(i) * 0.53f;
        const float t = own - std::floor(own);
        if (t > 0.30f) {
            continue;
        }
        const int seed = static_cast<int>(std::floor(own)) * 31 + i * 7;
        float a = props::chance(seed) * kTau;
        float r = radius * 0.75f;
        const Color c = mix(color, colors::kWhite, 0.6f).withAlpha(0.9f * (1.0f - t / 0.30f));
        for (int k = 0; k < 5; ++k) {
            const float a2 = a + (props::chance(seed + k * 3 + 1) - 0.5f) * 0.55f;
            const float r2 = r + radius * (0.10f + 0.10f * props::chance(seed + k * 5 + 2));
            const Point2 p{x + std::cos(a) * r, y + std::sin(a) * r};
            const Point2 q{x + std::cos(a2) * r2, y + std::sin(a2) * r2};
            const float w = 2.6f - 0.4f * static_cast<float>(k);
            const float nx = -(q.y - p.y) / std::max(1.0f, std::hypot(q.x - p.x, q.y - p.y)) * w;
            const float ny = (q.x - p.x) / std::max(1.0f, std::hypot(q.x - p.x, q.y - p.y)) * w;
            draw.polygon({{p.x - nx, p.y - ny}, {p.x + nx, p.y + ny}, {q.x + nx * 0.7f, q.y + ny * 0.7f}, {q.x - nx * 0.7f, q.y - ny * 0.7f}}, c);
            a = a2;
            r = r2;
        }
    }
}

}  // namespace

void Game::drawBadgePicture(Ui& ui, int cell, float x, float y, float wide, float high, float opacity) {
    const GLuint sheet = gpu_->badges.texture();
    if (sheet == 0) {
        // Without the file a star stands in.
        ui.draw().icon(Icon::kStar, x, y, high * 0.8f, colors::kGold.withAlpha(opacity));
        return;
    }
    const float u = static_cast<float>(cell % 4) * 0.25f;
    const float v = static_cast<float>(cell / 4) * 0.25f;
    ui.draw().setPicture(sheet);
    ui.draw().picture({x - wide * 0.5f, y - high * 0.5f, wide, high}, u, v, u + 0.25f, v + 0.25f, Color{}.withAlpha(opacity));
}

// Every rank has more light than the one before it. Small badges get only what can be seen on them.
void Game::drawBadge(Ui& ui, int rank, float x, float y, float size, float opacity) {
    UiRenderer& draw = ui.draw();
    const RankLook& look = kRankLooks[static_cast<std::size_t>(rank)];
    const Color light = look.light;
    const Color bright = mix(light, colors::kWhite, 0.45f);
    const bool large = size >= 150.0f;
    const float s = seconds_;
    const float power = static_cast<float>(rank);
    const float beat = 0.5f + 0.5f * std::sin(s * (1.4f + 0.22f * power));
    const float r = size * 0.5f;

    // Behind it.
    draw.setLight(true);
    if (rank >= 2) {
        draw.glow({x - r * 0.45f, y - r * 0.45f, r * 0.9f, r * 0.9f}, light.withAlpha((0.16f + 0.05f * power) * (0.65f + 0.35f * beat) * opacity), r * (0.75f + 0.06f * power), r * 0.45f);
    }
    if (rank >= 4 && size >= 80.0f) {
        rays(draw, x, y, r * 0.2f, r * (1.10f + 0.07f * power), 8 + 2 * rank, s * 0.16f, light.withAlpha((0.16f + 0.050f * power) * opacity));
    }
    if (rank >= 6 && large) {
        rays(draw, x, y, r * 0.2f, r * (0.95f + 0.05f * power), 7 + rank, -s * 0.24f, bright.withAlpha((0.10f + 0.040f * power) * opacity));
    }
    draw.setLight(true);
    if (rank >= 7 && large) {
        seal(draw, x, y, r * 1.22f, s * 0.25f, light.withAlpha(0.50f * opacity));
    }
    if (rank >= 8 && large) {
        seal(draw, x, y, r * 1.52f, -s * 0.18f, bright.withAlpha(0.28f * opacity));
    }
    if (rank == 3 || rank == 4 || rank == 5) {
        // A ring that turns, with a bright head.
        const int dots = large ? 26 : 14;
        for (int i = 0; i < dots; ++i) {
            const float k = static_cast<float>(i) / static_cast<float>(dots);
            for (int side = 0; side < (rank == 3 ? 1 : 2); ++side) {
                const float a = s * 1.5f - k * 2.4f + static_cast<float>(side) * kTau * 0.5f;
                const float dot = size * 0.020f * (1.0f - k);
                draw.panel({x + std::cos(a) * r * 1.04f - dot, y + std::sin(a) * r * 1.04f - dot, dot * 2.0f, dot * 2.0f}, {bright.withAlpha((1.0f - k) * 0.8f * opacity), bright.withAlpha((1.0f - k) * 0.8f * opacity), {}, 0.0f, dot, 0.0f});
            }
        }
    }

    draw.setLight(false);

    // The badge. High ones move their wings and leave their own light behind.
    const float wings = rank >= 6 ? 1.0f + 0.022f * std::sin(s * 2.6f) : 1.0f;
    const float breath = 1.0f + (0.006f + 0.0016f * power) * std::sin(s * 1.8f);
    size *= rank >= 7 ? 1.12f : 1.0f;  // their wings are broad
    draw.setLight(true);
    if (rank >= 7 && large) {
        for (int i = 2; i >= 1; --i) {
            const float grow = 1.0f + 0.09f * static_cast<float>(i) * (0.6f + 0.4f * beat);
            drawBadgePicture(ui, rank, x, y, size * grow * wings, size * grow, 0.15f * opacity);
        }
    }
    draw.setLight(false);
    drawBadgePicture(ui, rank, x, y, size * wings * breath, size * breath, opacity);

    // In front of it. Light runs over the metal, more often on high ranks.
    draw.setLight(true);
    if (gpu_->badges.ready() && size >= 60.0f) {
        const float every = 4.6f - 0.36f * power;
        const float k = std::fmod(s + power * 0.7f, every) / 0.75f;
        if (k < 1.0f) {
            const float wide = size * wings * breath;
            const float cell = 0.25f;
            const float u = static_cast<float>(rank % 4) * cell;
            const float v = static_cast<float>(rank / 4) * cell;
            constexpr int kRows = 12;
            for (int row = 0; row < kRows; ++row) {
                for (int part = -2; part <= 2; ++part) {
                    // Slices next to each other that lean to the right.
                    const float at = -0.2f + 1.4f * k - 0.22f * (static_cast<float>(row) / kRows - 0.5f) + 0.035f * static_cast<float>(part);
                    const float from = std::clamp(at, 0.0f, 1.0f);
                    const float to = std::clamp(at + 0.036f, 0.0f, 1.0f);
                    if (to <= from) {
                        continue;
                    }
                    const float top = static_cast<float>(row) / kRows;
                    const float glow = 0.85f - 0.25f * std::fabs(static_cast<float>(part));
                    draw.picture({x + (from - 0.5f) * wide, y + (top - 0.5f) * size * breath, (to - from) * wide, size * breath / kRows}, u + from * cell, v + top * cell, u + to * cell, v + (top + 1.0f / kRows) * cell, Color{}.withAlpha(glow * opacity));
                }
            }
        }
    }
    const int glints = size < 80.0f ? std::min(3, rank) : 1 + rank * (large ? 2 : 1);
    for (int i = 0; i < glints; ++i) {
        const float own = s * (0.45f + 0.03f * power) + props::chance(i * 3 + rank) * 7.0f;
        const float t = own - std::floor(own);
        const int seed = i * 11 + static_cast<int>(std::floor(own)) * 5 + rank;
        const float a = props::chance(seed) * kTau;
        const float far = r * (0.20f + 0.70f * props::chance(seed + 1));
        const float big = size * (0.035f + 0.045f * props::chance(seed + 2)) * std::sin(t * 3.14159f);
        sparkle(draw, x + std::cos(a) * far, y + std::sin(a) * far * 0.9f, big, mix(bright, colors::kWhite, 0.5f).withAlpha(0.95f * opacity));
    }
    if (rank >= 5 && large) {
        // Stars on their way around it.
        const int orbs = rank - 2;
        for (int i = 0; i < orbs; ++i) {
            for (int k = 7; k >= 0; --k) {
                const float a = s * 1.15f + static_cast<float>(i) / static_cast<float>(orbs) * kTau - static_cast<float>(k) * 0.055f;
                const float dot = size * 0.017f * (1.0f - static_cast<float>(k) * 0.11f);
                const float px = x + std::cos(a) * r * 1.16f;
                const float py = y + std::sin(a) * r * 0.42f + r * 0.30f;
                const Color c = bright.withAlpha((0.9f - 0.11f * static_cast<float>(k)) * (std::sin(a) > 0.0f ? 1.0f : 0.35f) * opacity);
                draw.panel({px - dot, py - dot, dot * 2.0f, dot * 2.0f}, {c, c, {}, 0.0f, dot, 0.0f});
            }
        }
    }
    if (rank >= 6) {
        // Fire that rises from below.
        const int embers = large ? 10 + (rank - 6) * 9 : 5;
        for (int i = 0; i < embers; ++i) {
            const float t = std::fmod(s * (0.30f + 0.25f * props::chance(i * 7)) + props::chance(i * 3), 1.0f);
            const float px = x + (props::chance(i * 5) - 0.5f) * size * (1.0f - 0.25f * t) + std::sin(s * 2.0f + static_cast<float>(i)) * size * 0.03f;
            const float py = y + r * 0.95f - t * size * 1.15f;
            const float dot = size * (0.010f + 0.016f * props::chance(i * 11)) * (1.0f - t);
            draw.polygon({{px, py - dot * 2.4f}, {px + dot, py}, {px, py + dot}, {px - dot, py}}, mix(colors::kGoldLight, light, t).withAlpha(0.9f * std::sin(t * 3.14159f) * opacity));
        }
    }
    if (rank >= 7 && large) {
        const float t = std::fmod(s * 0.45f, 1.0f);
        ring(draw, x, y, r * (0.6f + 1.1f * t), 5.0f * (1.0f - t) + 0.5f, bright.withAlpha(0.55f * (1.0f - t) * opacity));
    }
    if (rank >= 8 && size >= 80.0f) {
        lightning(draw, x, y, r, s, light.withAlpha(opacity));
    }
    draw.setLight(false);
}

// Below the name of the player.
void Game::drawRankPlate(Ui& ui) {
    const Rect plate{ui.left(), 120.0f, 330.0f, 92.0f};
    const int level = levelFor(save_.points);
    const Color light = kRankLooks[static_cast<std::size_t>(rankOf(level))].light;
    ui.glass(plate, 14.0f, light.withAlpha(0.8f));
    ui.label(rankName(level), plate.x + 108.0f, plate.y + 28.0f, 27.0f, mix(light, colors::kWhite, 0.45f), Align::kLeft, Face::kTitle);
    ui.label("SEASON " + std::to_string(std::max(1, save_.season)) + "   " + std::to_string(save_.points) + " points", plate.x + 104.0f, plate.y + 54.0f, 19.0f, colors::kSoft);
    ui.progressBar({plate.x + 104.0f, plate.y + 70.0f, 196.0f, 11.0f}, progressOf(save_.points));
    drawBadge(ui, rankOf(level), plate.x + 54.0f, plate.centerY(), 92.0f);
    if (ui.touch("rank plate", plate).clicked) {
        rankShown_ = rankOf(level);
        openPopup(Popup::kRank);
    }
}

void Game::drawRank(Ui& ui) {
    UiRenderer& draw = ui.draw();
    const float width = ui.width();
    const int level = levelFor(save_.points);
    const int mine = rankOf(level);
    const Color light = kRankLooks[static_cast<std::size_t>(rankShown_)].light;
    draw.panel({-10.0f, -10.0f, width + 20.0f, ui.height() + 20.0f}, {rgb(0x0B1236), mix(rgb(0x0B1236), light, 0.22f)});
    for (int i = 0; i < 46; ++i) {
        const float x = std::fmod(props::chance(i * 3) * width + seconds_ * (3.0f + 8.0f * props::chance(i * 5)), width);
        const float beat = 0.4f + 0.6f * std::fabs(std::sin(seconds_ * (0.6f + props::chance(i * 11)) + static_cast<float>(i)));
        sparkle(draw, x, props::chance(i * 7) * ui.height(), 3.0f + 7.0f * props::chance(i * 13), mix(colors::kWhite, light, 0.4f).withAlpha(0.5f * beat));
    }
    if (ui.iconButton("rank close", Icon::kBack, {ui.left(), 26.0f, 72.0f, 64.0f})) {
        popup_ = Popup::kNone;
        return;
    }
    ui.title("RANK", ui.left() + 100.0f, 58.0f, 58.0f, colors::kGoldLight, Align::kLeft);
    const Season season = seasonOn(host_.today());
    const auto left = static_cast<int>(std::clamp<int64_t>(season.last - host_.today() + 1, 1, 999));
    ui.title("SEASON " + std::to_string(std::max(season.number, save_.season)) + ": " + season.name, ui.right() - 10.0f, 44.0f, 36.0f, colors::kWhite, Align::kRight);
    ui.label("ends in " + std::to_string(left) + (left == 1 ? " day" : " days"), ui.right() - 10.0f, 82.0f, 24.0f, colors::kSoft, Align::kRight);

    // The chosen rank in all its light. A touch on the ladder shows another one.
    const float side = std::min(620.0f, (ui.right() - ui.left()) * 0.36f);
    const float x = ui.left() + side * 0.5f;
    drawBadge(ui, rankShown_, x, 330.0f, 330.0f);
    const bool own = rankShown_ == mine;
    ui.title(own ? rankName(level) : kRankLooks[static_cast<std::size_t>(rankShown_)].name, x, 548.0f, 56.0f, mix(light, colors::kWhite, 0.4f));
    if (own) {
        ui.label(wayOf(save_.points), x, 598.0f, 27.0f, colors::kWhite, Align::kCenter, Face::kTitle);
        ui.progressBar({x - 210.0f, 620.0f, 420.0f, 20.0f}, progressOf(save_.points));
        ui.label(level + 1 < kLevels ? "Next: " + rankName(level + 1) : "You are at the top.", x, 664.0f, 24.0f, colors::kSoft, Align::kCenter);
    } else {
        const int from = pointsFor(firstLevel(rankShown_));
        ui.label("From " + std::to_string(from) + " points", x, 598.0f, 27.0f, colors::kWhite, Align::kCenter, Face::kTitle);
        const std::string entry = "Each match costs " + std::to_string(kRankLooks[static_cast<std::size_t>(rankShown_)].entry) + " points here";
        ui.label(kRankLooks[static_cast<std::size_t>(rankShown_)].entry > 0 ? entry : "No points are lost here", x, 640.0f, 24.0f, colors::kSoft, Align::kCenter);
    }
    const std::pair<const char*, int> facts[] = {{"Matches", save_.seasonMatches}, {"Wins", save_.seasonWins}, {"Knockouts", save_.seasonKills}};
    const float tile = (side - 40.0f) / 3.0f;
    for (std::size_t i = 0; i < std::size(facts); ++i) {
        const Rect r{x - side * 0.5f + 10.0f + static_cast<float>(i) * (tile + 10.0f), 706.0f, tile, 92.0f};
        ui.glass(r, 0.0f, colors::kSoft.withAlpha(0.3f));
        ui.label(std::to_string(facts[i].second), r.centerX(), r.y + 36.0f, 36.0f, colors::kWhite, Align::kCenter, Face::kTitle);
        ui.label(facts[i].first, r.centerX(), r.y + 70.0f, 20.0f, colors::kSoft, Align::kCenter);
    }
    if (!save_.past.empty()) {
        const auto& [number, best] = *save_.past.rbegin();
        ui.label("Season " + std::to_string(number) + ": " + rankName(best), x, 836.0f, 23.0f, colors::kSoft, Align::kCenter);
    }

    // The ladder.
    const float from = ui.left() + side + 24.0f;
    const float room = ui.right() - from;
    const float w = (room - 4.0f * 12.0f) / 5.0f;
    for (int i = 0; i < kRanks; ++i) {
        const Rect r{from + static_cast<float>(i % 5) * (w + 12.0f), 120.0f + static_cast<float>(i / 5) * 212.0f, w, 200.0f};
        const Color c = kRankLooks[static_cast<std::size_t>(i)].light;
        const bool on = i == rankShown_;
        draw.panel(r, {mix(kNight, c, on ? 0.34f : 0.12f).withAlpha(0.92f), kNight.withAlpha(0.92f), on ? colors::kGold : c.withAlpha(i <= mine ? 0.8f : 0.25f), on ? 4.0f : 2.0f, 8.0f, 0.0f});
        drawBadge(ui, i, r.centerX(), r.y + 82.0f, std::min(146.0f, w - 16.0f), i <= mine ? 1.0f : 0.62f);
        const char* name = kRankLooks[static_cast<std::size_t>(i)].name;
        ui.label(name, r.centerX(), r.bottom() - 26.0f, 24.0f * std::min(1.0f, (w - 16.0f) / font_.measure(Face::kTitle, 24.0f, name)), i <= mine ? colors::kWhite : colors::kSoft, Align::kCenter, Face::kTitle);
        if (i == mine) {
            const Rect you{r.right() - 58.0f, r.y + 8.0f, 50.0f, 26.0f};
            draw.panel(you, {colors::kGoldLight, rgb(0xFFAE00), {}, 0.0f, 5.0f, 0.0f});
            ui.label("YOU", you.centerX(), you.centerY(), 17.0f, colors::kInk, Align::kCenter, Face::kTitle);
        }
        if (ui.touch(std::string("rank ") + name, r).clicked) {
            rankShown_ = i;
        }
    }
    // What the season gives.
    const Rect gift{from + 4.0f * (w + 12.0f), 332.0f, w, 200.0f};
    draw.panel(gift, {rgb(0x2A4C9C).withAlpha(0.5f), kNight.withAlpha(0.92f), colors::kLine.withAlpha(0.6f), 2.0f, 8.0f, 0.0f});
    ui.label("SEASON GIFT", gift.centerX(), gift.y + 30.0f, 22.0f * std::min(1.0f, (w - 16.0f) / font_.measure(Face::kTitle, 22.0f, "SEASON GIFT")), colors::kGoldLight, Align::kCenter, Face::kTitle);
    gem(draw, gift.centerX(), gift.y + 86.0f, 62.0f);
    ui.label("+" + std::to_string(seasonDiamonds(save_.seasonBest)), gift.centerX(), gift.y + 142.0f, 34.0f, colors::kWhite, Align::kCenter, Face::kTitle);
    ui.label("at the end", gift.centerX(), gift.y + 174.0f, 19.0f, colors::kSoft, Align::kCenter);

    // Titles, once for each player.
    ui.label("TITLES", from, 572.0f, 27.0f, colors::kGoldLight, Align::kLeft, Face::kTitle);
    for (std::size_t i = 0; i < kTitles.size(); ++i) {
        const Rect r{from + static_cast<float>(i) * (w + 12.0f), 594.0f, w, 176.0f};
        const bool have = save_.hasTitle(i);
        draw.panel(r, {rgb(0x1A2658).withAlpha(0.8f), kNight.withAlpha(0.92f), have ? colors::kGold.withAlpha(0.9f) : colors::kWhite.withAlpha(0.15f), have ? 2.5f : 1.5f, 8.0f, 0.0f});
        drawBadgePicture(ui, kRanks + static_cast<int>(i), r.centerX(), r.y + 52.0f, 92.0f, 92.0f, have ? 1.0f : 0.35f);
        const Title& title = kTitles[i];
        const auto fit = [&](const char* text, float size, Face face) { return size * std::min(1.0f, (w - 14.0f) / font_.measure(face, size, text)); };
        ui.label(title.name, r.centerX(), r.y + 114.0f, fit(title.name, 22.0f, Face::kTitle), have ? colors::kWhite : colors::kSoft, Align::kCenter, Face::kTitle);
        ui.label(title.goal, r.centerX(), r.y + 137.0f, fit(title.goal, 17.0f, Face::kBody), colors::kSoft, Align::kCenter);
        if (have) {
            draw.icon(Icon::kCheck, r.centerX(), r.y + 158.0f, 22.0f, colors::kGreen);
        } else {
            gem(draw, r.centerX() - 22.0f, r.y + 158.0f, 20.0f);
            ui.label("+" + std::to_string(title.diamonds), r.centerX() - 6.0f, r.y + 158.0f, 19.0f, colors::kWhite, Align::kLeft, Face::kTitle);
        }
    }
    const float middle = from + room * 0.5f;
    ui.label("Points: a good place up to 40, each knockout 5, a win 20. Hard bots give more.", middle, 806.0f, 23.0f * std::min(1.0f, room / 860.0f), colors::kWhite, Align::kCenter);
    ui.label("Leaving a match early counts like losing it. A new season begins two ranks lower.", middle, 838.0f, 23.0f * std::min(1.0f, room / 860.0f), colors::kSoft, Align::kCenter);
}

// The part of the match result that shows the points.
void Game::drawRankChange(Ui& ui, Rect box) {
    const RankResult& r = rankResult_;
    ui.glass(box, 0.0f, kRankLooks[static_cast<std::size_t>(rankOf(r.levelAfter))].light.withAlpha(0.7f));
    // The bar runs from the old to the new points.
    const float t = smooth((seconds_ - rankTime_ - 0.4f) / 1.4f);
    const int now = r.pointsBefore + static_cast<int>(std::lround(static_cast<float>(r.pointsAfter - r.pointsBefore) * t));
    const int level = levelFor(now);
    drawBadge(ui, rankOf(level), box.x + 66.0f, box.centerY(), 112.0f);
    ui.label(rankName(level), box.x + 138.0f, box.y + 30.0f, 31.0f, colors::kWhite, Align::kLeft, Face::kTitle);
    const int change = r.pointsAfter - r.pointsBefore;
    ui.title(signedNumber(change), box.right() - 24.0f, box.y + 34.0f, 44.0f, change >= 0 ? colors::kGreen : rgb(0xFF8A7A), Align::kRight);
    ui.progressBar({box.x + 138.0f, box.y + 58.0f, box.w - 162.0f, 16.0f}, progressOf(now));
    const MatchPoints& p = r.points;
    std::string text = "Place " + signedNumber(p.place) + "   Knockouts " + signedNumber(p.kills);
    if (p.win > 0) {
        text += "   Win " + signedNumber(p.win);
    }
    if (p.bots != 0) {
        text += std::string(p.bots > 0 ? "   Hard bots " : "   Easy bots ") + signedNumber(p.bots);
    }
    if (p.entry > 0) {
        text += "   Entry -" + std::to_string(p.entry);
    }
    ui.label(text, box.x + 138.0f, box.y + 98.0f, 21.0f * std::min(1.0f, (box.w - 162.0f) / font_.measure(Face::kBody, 21.0f, text)), colors::kSoft);
}

void Game::leaveResult(Screen next) {
    afterRank_ = next;
    if (rankResult_.up() || !rankResult_.titles.empty()) {
        rankTime_ = seconds_;
        mixer_.play(Sound::kStarFall, 1.0f, 0.0f, 1.2f);
        rankFlash_ = false;
        openPopup(Popup::kRankUp);
        return;
    }
    popup_ = Popup::kNone;
    go(next);
}

void Game::drawRankUp(Ui& ui) {
    UiRenderer& draw = ui.draw();
    const RankResult& r = rankResult_;
    const float t = seconds_ - rankTime_;
    const float x = ui.width() * 0.5f;
    const float y = 350.0f;
    const int before = rankOf(r.levelBefore);
    const int after = rankOf(r.levelAfter);
    const Color light = kRankLooks[static_cast<std::size_t>(after)].light;
    const float power = static_cast<float>(after);
    constexpr float kBreak = 1.1f;
    draw.panel({-10.0f, -10.0f, ui.width() + 20.0f, ui.height() + 20.0f}, {rgb(0x070A20).withAlpha(0.94f), mix(rgb(0x070A20), light, 0.25f).withAlpha(0.94f)});
    if (t < kBreak && r.up()) {
        // The old badge shakes, and light runs into it.
        const float k = t / kBreak;
        for (int i = 0; i < 40; ++i) {
            const float a = props::chance(i * 3) * kTau;
            const float own = std::fmod(props::chance(i * 5) + k * 1.8f, 1.0f);
            const float far = 620.0f * (1.0f - own) + 60.0f;
            const Point2 p{x + std::cos(a) * far, y + std::sin(a) * far};
            draw.polygon({{p.x, p.y}, {p.x + std::cos(a) * 90.0f - std::sin(a) * 3.0f, p.y + std::sin(a) * 90.0f + std::cos(a) * 3.0f}, {p.x + std::cos(a) * 90.0f + std::sin(a) * 3.0f, p.y + std::sin(a) * 90.0f - std::cos(a) * 3.0f}},
                         mix(light, colors::kWhite, 0.4f).withAlpha(0.6f * own * k));
        }
        drawBadge(ui, before, x + std::sin(t * 70.0f) * 9.0f * k * k, y + std::cos(t * 83.0f) * 6.0f * k * k, 300.0f * (1.0f - 0.12f * k * k));
    } else {
        const float since = std::max(0.0f, r.up() ? t - kBreak : t);
        if (!rankFlash_) {
            rankFlash_ = true;
            mixer_.play(Sound::kStarLand, 0.9f);
            mixer_.play(Sound::kMatchFound);
        }
        const float open = smooth(since * 1.8f);
        rays(draw, x, y, 40.0f, (520.0f + 60.0f * power) * open, 16 + 2 * after, seconds_ * 0.12f, light.withAlpha(0.35f + 0.035f * power));
        draw.setLight(true);
        const int sparks = 30 + 9 * after;
        for (int i = 0; i < sparks; ++i) {
            const float a = props::chance(i * 3) * kTau;
            const float far = (140.0f + (380.0f + 50.0f * power) * props::chance(i * 5)) * (1.0f - std::exp(-since * 2.0f));
            const float fade = std::exp(-since * (0.7f + props::chance(i * 7)));
            sparkle(draw, x + std::cos(a) * far, y + std::sin(a) * far * 0.8f + since * since * 30.0f, 7.0f + 16.0f * props::chance(i * 11), mix(light, colors::kWhite, props::chance(i * 13)).withAlpha(fade));
        }
        for (int i = 0; i < 1 + after / 3; ++i) {
            const float k = std::clamp(since * 1.3f - 0.22f * static_cast<float>(i), 0.0f, 1.0f);
            ring(draw, x, y, 120.0f + 620.0f * k, 14.0f * (1.0f - k) + 0.5f, light.withAlpha(0.7f * (1.0f - k)));
        }
        draw.setLight(false);
        // It comes in too large and settles.
        const float bounce = 1.0f + 0.75f * std::exp(-since * 6.0f) * std::cos(since * 11.0f);
        if (r.up()) {
            drawBadge(ui, after, x, y, (330.0f + 8.0f * power) * bounce);
        } else {
            drawBadgePicture(ui, kRanks + static_cast<int>(r.titles.front()), x, y, 330.0f * bounce, 330.0f * bounce, 1.0f);
        }
        const float show = smooth(since * 2.5f - 0.4f);
        ui.title(r.up() ? "RANK UP!" : "NEW TITLE!", x, 86.0f, 66.0f, colors::kGoldLight.withAlpha(show));
        ui.title(r.up() ? rankName(r.levelAfter) : kTitles[r.titles.front()].name, x, 594.0f, 72.0f, mix(light, colors::kWhite, 0.45f).withAlpha(show));
        if (r.up() && !r.titles.empty()) {
            std::string names = r.titles.size() == 1 ? "New title: " : "New titles: ";
            for (std::size_t i = 0; i < r.titles.size(); ++i) {
                names += (i > 0 ? ", " : "") + std::string(kTitles[r.titles[i]].name);
            }
            ui.label(names, x, 646.0f, 28.0f, colors::kWhite.withAlpha(show), Align::kCenter);
        }
        if (r.coins > 0) {
            draw.icon(Icon::kCoin, x - 190.0f, 702.0f, 50.0f, colors::kGold.withAlpha(show));
            ui.title("+" + std::to_string(r.coins), x - 156.0f, 702.0f, 42.0f, colors::kGoldLight.withAlpha(show), Align::kLeft);
        }
        gem(draw, x + (r.coins > 0 ? 56.0f : -60.0f), 702.0f, 48.0f, show);
        ui.title("+" + std::to_string(r.diamonds), x + (r.coins > 0 ? 90.0f : -26.0f), 702.0f, 42.0f, rgb(0xA8ECFF).withAlpha(show), Align::kLeft);
        if (since < 0.35f) {
            const Color white = colors::kWhite.withAlpha(0.85f * (1.0f - since / 0.35f));
            draw.panel({-10.0f, -10.0f, ui.width() + 20.0f, ui.height() + 20.0f}, {white, white});
        }
        if (since > 0.7f && ui.button("rank fine", "GREAT!", {x - 170.0f, 768.0f, 340.0f, 88.0f}, colors::kGold, 40.0f)) {
            popup_ = Popup::kNone;
            go(afterRank_);
        }
        return;
    }
    if (ui.touch("rank skip", {0.0f, 0.0f, ui.width(), ui.height()}).clicked) {
        rankTime_ = seconds_ - kBreak;
    }
}

void Game::stepSeason() {
    const Season season = seasonOn(host_.today());
    if (season.number <= save_.season) {
        return;
    }
    const bool known = save_.season > 0;
    seasonEnd_ = enterSeason(&save_, season);
    store();
    if (seasonEnd_.ended) {
        mixer_.play(Sound::kMatchFound);
        openPopup(Popup::kSeasonEnd);
    } else if (known) {
        toast("Season " + std::to_string(season.number) + " begins: " + season.name);
    }
}

void Game::drawSeasonEnd(Ui& ui, Rect box) {
    const int rank = rankOf(seasonEnd_.best);
    drawBadge(ui, rank, box.x + 210.0f, box.y + 300.0f, 260.0f);
    const float x = box.x + 610.0f;
    ui.label("Your best rank", x, box.y + 146.0f, 26.0f, colors::kSoft, Align::kCenter);
    ui.title(rankName(seasonEnd_.best), x, box.y + 192.0f, 46.0f, mix(kRankLooks[static_cast<std::size_t>(rank)].light, colors::kWhite, 0.4f));
    gem(ui.draw(), x - 66.0f, box.y + 272.0f, 62.0f);
    ui.title("+" + std::to_string(seasonEnd_.diamonds), x - 24.0f, box.y + 272.0f, 54.0f, rgb(0xA8ECFF), Align::kLeft);
    const Season season = seasonOn(host_.today());
    ui.label("SEASON " + std::to_string(season.number) + ": " + season.name, x, box.y + 364.0f, 29.0f, colors::kGoldLight, Align::kCenter, Face::kTitle);
    ui.label("You begin as " + rankName(levelFor(save_.points)), x, box.y + 404.0f, 26.0f, colors::kSoft, Align::kCenter);
    if (ui.button("season go", "START SEASON " + std::to_string(season.number), {box.centerX() - 210.0f, box.bottom() - 104.0f, 420.0f, 76.0f}, colors::kGold, 34.0f)) {
        popup_ = Popup::kNone;
    }
}

}  // namespace totoyo
