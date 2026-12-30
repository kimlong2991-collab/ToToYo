// What happens after a knockout: who did it, and watching the others.
#include <algorithm>
#include <cmath>

#include "game/match.h"

namespace totoyo {
namespace {

constexpr float kPi = 3.14159265f;
constexpr float kStay = 1.7f;     // seconds with somebody who was just knocked out
constexpr float kEnding = 3.2f;   // seconds with the winner

float turnTo(float from, float to, float part) {
    return std::remainder(from + std::remainder(to - from, 2.0f * kPi) * part, 2.0f * kPi);
}

}  // namespace

const Bot* Match::watched() const {
    return watched_ > 0 ? &bots_.list()[static_cast<std::size_t>(watched_ - 1)] : nullptr;
}

bool Match::decided() const { return overForAll_ || teamsAlive() <= 1; }

bool Match::mayWatch(int fighter) const {
    const auto& list = bots_.list();
    const auto useful = [](const Bot& bot) { return bot.alive && bot.there; };
    if (fighter < 1 || fighter > static_cast<int>(list.size()) || !useful(list[static_cast<std::size_t>(fighter - 1)])) {
        return false;
    }
    // As long as the own team fights, only the team can be watched. Otherwise a player who is out could tell
    // friends where the enemies are.
    if (list[static_cast<std::size_t>(fighter - 1)].team != 0) {
        return std::none_of(list.begin(), list.end(), [](const Bot& bot) { return bot.team == 0 && bot.alive; });
    }
    return true;
}

bool Match::canWatch() const {
    if (!eliminated_ || decided()) {
        return false;
    }
    for (int i = 1; i <= static_cast<int>(bots_.list().size()); ++i) {
        if (mayWatch(i)) {
            return true;
        }
    }
    return false;
}

void Match::rememberEnder(int by, const Hit& hit) {
    ender_ = {};
    if (by < 1 || by > static_cast<int>(bots_.list().size())) {
        return;
    }
    const Bot& bot = bots_.list()[static_cast<std::size_t>(by - 1)];
    ender_.fighter = by;
    ender_.name = bot.name;
    ender_.gun = hit.gun;
    ender_.grenade = hit.grenade;
    ender_.vehicle = hit.vehicle;
    ender_.head = hit.head;
    ender_.far = length(bot.body.position() - player_.position());
    ender_.health = std::clamp(bot.bag.health(), 0.0f, Inventory::kFullHealth);
    ender_.kills = bot.kills;
}

void Match::goWatching(int fighter) {
    watched_ = fighter;
    orbit_ = 0.0f;
    watchedDown_ = 0.0f;
    cameraNew_ = true;
    const Bot& bot = *watched();
    yaw_ = bot.yaw;
    pitch_ = -0.12f;
    cameraReach_ = 3.0f;
    controls_.release();
}

void Match::watch() {
    if (!canWatch()) {
        return;
    }
    if (mayWatch(ender_.fighter)) {
        goWatching(ender_.fighter);
    } else {
        watchNext(1);
    }
}

bool Match::watchFriends() {
    if (watchedOnce_ || !teamFights() || !canWatch()) {
        return false;
    }
    watchedOnce_ = true;
    watchNext(1);
    return watching();
}

void Match::watchNext(int step) {
    const int count = static_cast<int>(bots_.list().size());
    int at = std::max(0, watched_ - 1);
    if (watched_ < 1) {
        at = step > 0 ? count - 1 : 0;
    }
    for (int i = 0; i < count; ++i) {
        at = (at + step + count) % count;
        if (mayWatch(at + 1)) {
            goWatching(at + 1);
            return;
        }
    }
}

void Match::stopWatching() {
    watched_ = 0;
    ending_ = 0.0f;
    controls_.release();
}

// The team of the player is out. The others play on, with or without somebody watching.
void Match::updateWatching(float stepSeconds) {
    if (!watching()) {
        // The camera turns to the one who did it.
        if (mayWatch(ender_.fighter)) {
            const Vec3 way = bots_.list()[static_cast<std::size_t>(ender_.fighter - 1)].body.position() - player_.position();
            yaw_ = turnTo(yaw_, std::atan2(way.x, -way.z), 1.0f - std::exp(-stepSeconds * 3.0f));
        }
        return;
    }
    if (controls_.pressed(MatchButton::kWatchEnd)) {
        stopWatching();
        return;
    }
    if (decided() || (outcome_ && !told_)) {
        // The result of the team comes next.
        ending_ += stepSeconds;
        if (ending_ > kEnding) {
            stopWatching();
            return;
        }
    }
    if (controls_.pressed(MatchButton::kWatchNext)) {
        watchNext(1);
    } else if (controls_.pressed(MatchButton::kWatchBack)) {
        watchNext(-1);
    }
    const Bot& bot = *watched();
    if (!bot.alive || !bot.there) {
        watchedDown_ += stepSeconds;
        if (watchedDown_ > kStay) {
            // Most of the time the nearest one has won this fight.
            int best = 0;
            float nearest = 1e9f;
            for (int i = 1; i <= static_cast<int>(bots_.list().size()); ++i) {
                const float far = length(bots_.list()[static_cast<std::size_t>(i - 1)].body.position() - bot.body.position());
                if (mayWatch(i) && far < nearest) {
                    nearest = far;
                    best = i;
                }
            }
            if (best > 0) {
                goWatching(best);
            } else {
                stopWatching();
            }
        }
    }
}

// Behind the one who is watched. A finger looks around, after a moment the camera comes back.
void Match::updateWatchCamera(float stepSeconds) {
    const Bot& bot = *watched();
    float reach = 3.5f;
    float height = bot.body.stance() == Stance::kProne ? 1.2f : bot.body.stance() == Stance::kCrouch ? 1.6f : 2.0f;
    switch (bot.body.travel()) {
        case Travel::kPlane: reach = 38.0f; height = 7.0f; break;
        case Travel::kFalling: reach = 6.0f; height = 1.1f; break;
        case Travel::kGliding: reach = 5.2f; height = 1.9f; break;
        case Travel::kDriving: reach = 5.6f; height = 2.3f; break;
        default: break;
    }
    if (!bot.alive) {
        reach = 4.6f;
        height = 1.3f;
    }
    const bool turned = controls_.lookX() != 0.0f || controls_.lookY() != 0.0f;
    sinceLook_ = turned ? 0.0f : sinceLook_ + stepSeconds;
    orbit_ = std::remainder(orbit_ + controls_.lookX() * 0.0042f, 2.0f * kPi);
    pitch_ = std::clamp(pitch_ - controls_.lookY() * 0.0034f, -1.2f, 0.7f);
    const float back = 1.0f - std::exp(-stepSeconds * 3.0f);
    if (sinceLook_ > 2.2f) {
        orbit_ -= orbit_ * back;
        pitch_ += (std::clamp(bot.pitch * 0.7f - 0.10f, -0.7f, 0.5f) - pitch_) * back;
    }
    const float ease = cameraNew_ ? 1.0f : 1.0f - std::exp(-stepSeconds * 7.0f);
    if (bot.alive) {
        watchYaw_ = turnTo(watchYaw_, bot.yaw, ease);
    }
    yaw_ = std::remainder(watchYaw_ + orbit_, 2.0f * kPi);
    pivotHeight_ += (height - pivotHeight_) * ease;
    camera_.verticalDegrees = 58.0f;
    // Steps up and down stairs are softened.
    Vec3 feet = bot.body.position();
    const bool jumped = cameraNew_ || std::fabs(feet.y - shownY_) > 1.6f;
    shownY_ = jumped ? feet.y : shownY_ + (feet.y - shownY_) * (1.0f - std::exp(-stepSeconds * 14.0f));
    feet.y = shownY_;

    constexpr float kBall = 0.20f;
    Vec3 pivot = feet + Vec3{0.0f, pivotHeight_, 0.0f};
    const bool nearThings = bot.body.travel() != Travel::kPlane;
    if (bot.body.travel() == Travel::kGround || bot.body.travel() == Travel::kAir) {
        pivot.y = std::min(pivot.y, std::max(feet.y + 0.6f, here().ceilingAt(feet.x, feet.z, 0.25f, feet.y + 1.2f) - kBall - 0.03f));
    }
    const Vec3 look{std::sin(yaw_) * std::cos(pitch_), std::sin(pitch_), -std::cos(yaw_) * std::cos(pitch_)};
    const float free = nearThings ? reach * here().clearPath(pivot, pivot - look * reach, kBall) : reach;
    cameraReach_ = cameraNew_ || free < cameraReach_ ? free : cameraReach_ + (free - cameraReach_) * (1.0f - std::exp(-stepSeconds * 6.0f));
    camera_.eye = pivot - look * cameraReach_;
    camera_.eye.y = std::max(camera_.eye.y, 0.45f);
    camera_.target = camera_.eye + look * 10.0f;
    cameraNew_ = false;
}

std::vector<MatchControls::Button> Match::watchButtons(const Ui& ui) {
    const float middle = ui.width() * 0.5f;
    return {{MatchButton::kWatchBack, middle - 330.0f, 826.0f, 52.0f, 0.0f},
            {MatchButton::kWatchNext, middle + 330.0f, 826.0f, 52.0f, 0.0f},
            {MatchButton::kWatchEnd, ui.right() - 118.0f, 52.0f, 38.0f, 104.0f}};
}

void Match::drawWatching(Ui& ui, const MatchModels& models) const {
    const Bot& bot = *watched();
    UiRenderer& draw = ui.draw();
    const float middle = ui.width() * 0.5f;
    const Color dark{9, 16, 44, 205};
    const Rect card{middle - 262.0f, 764.0f, 524.0f, 124.0f};
    draw.glow(card, Color{0, 4, 20, 120}, 26.0f, 10.0f);
    draw.panel(card, {dark, dark, (bot.team == 0 ? colors::kGreen : colors::kLine).withAlpha(0.9f), 2.5f, 10.0f, 0.0f});
    const bool ender = watched_ == ender_.fighter;
    ui.label(bot.team == 0 && bot.knock.on ? "YOUR FRIEND IS DOWN" : bot.team == 0 ? "WATCHING YOUR TEAM" : ender ? "WATCHING WHO KNOCKED YOU OUT" : "WATCHING", card.x + 22.0f, card.y + 22.0f, 17.0f,
             ender ? rgb(0xFF9A80) : colors::kSoft);
    ui.label(bot.name, card.x + 22.0f, card.y + 54.0f, 34.0f, colors::kWhite, Align::kLeft, Face::kTitle);
    const int gun = bot.bag.gun();
    models.pictures.drawGun(draw, {card.right() - 176.0f, card.y + 2.0f, 92.0f, 92.0f}, gun);
    ui.label(gunOf(gun).name, card.right() - 130.0f, card.y + 104.0f, 17.0f, colors::kSoft, Align::kCenter);
    draw.art(Art::kKnockout, card.right() - 58.0f, card.y + 40.0f, 46.0f);
    ui.label(std::to_string(bot.kills), card.right() - 58.0f, card.y + 84.0f, 30.0f, colors::kWhite, Align::kCenter, Face::kTitle);
    const float health = bot.alive ? std::clamp(bot.bag.health() / (bot.knock.on ? Inventory::kLowHealth : Inventory::kFullHealth), 0.0f, 1.0f) : 0.0f;
    const Rect bar{card.x + 22.0f, card.y + 86.0f, 308.0f, 18.0f};
    draw.panel(bar.grown(2.5f), {Color{0, 0, 0, 170}, Color{0, 0, 0, 170}, colors::kWhite.withAlpha(0.5f), 1.5f, 5.0f, 0.0f});
    if (health > 0.01f) {
        const bool weak = health < 0.3f || bot.knock.on;
        draw.panel({bar.x, bar.y, bar.w * health, bar.h}, {weak ? rgb(0xFF8A70) : rgb(0xF4FFF6), weak ? rgb(0xE5202B) : rgb(0x7FE6A2), {}, 0.0f, 3.5f, 0.0f});
    }
    ui.label(bot.alive && bot.knock.on ? "WAITS FOR HELP" : bot.alive ? std::to_string(static_cast<int>(std::ceil(bot.bag.health()))) + " / " + std::to_string(static_cast<int>(Inventory::kFullHealth)) : "KNOCKED OUT",
             bar.centerX(), bar.centerY(), 16.0f, health > 0.5f ? colors::kInk : colors::kWhite, Align::kCenter, Face::kTitle);

    for (const MatchControls::Button& button : controls_.buttons()) {
        const bool held = controls_.held(button.id);
        const Color fill = held ? Color{70, 110, 190, 220} : dark;
        if (button.id == MatchButton::kWatchEnd) {
            const Rect box{button.x - button.halfWidth, button.y - button.radius, button.halfWidth * 2.0f, button.radius * 2.0f};
            draw.panel(box, {fill, fill, colors::kWhite.withAlpha(0.6f), 2.5f, 9.0f, 0.0f});
            draw.icon(Icon::kExit, box.x + 42.0f, box.centerY(), 40.0f, colors::kWhite);
            ui.title("STOP", box.x + 126.0f, box.centerY(), 30.0f, colors::kWhite);
        } else if (button.id == MatchButton::kWatchBack || button.id == MatchButton::kWatchNext) {
            const float r = button.radius;
            const float way = button.id == MatchButton::kWatchNext ? 1.0f : -1.0f;
            draw.panel({button.x - r, button.y - r, r * 2.0f, r * 2.0f}, {fill, fill, colors::kWhite.withAlpha(0.6f), 3.0f, r, 0.0f});
            const Point2 a{button.x + way * 20.0f, button.y};
            const Point2 b{button.x - way * 12.0f, button.y - 22.0f};
            const Point2 c{button.x - way * 12.0f, button.y + 22.0f};
            if (way > 0.0f) {
                draw.polygon({a, c, b}, colors::kGoldLight);
            } else {
                draw.polygon({a, b, c}, colors::kGoldLight);
            }
        }
    }
    if (decided()) {
        const auto& list = bots_.list();
        const auto last = std::find_if(list.begin(), list.end(), [](const Bot& b) { return b.alive; });
        ui.title(teamWon_ ? "YOUR TEAM WINS!" : last != list.end() ? last->name + " WINS!" : "The match is over", middle, 250.0f, 60.0f, colors::kGoldLight);
    }
}

// Right after the knockout, until the result is shown.
void Match::drawEnder(Ui& ui) const {
    const float alpha = std::clamp(sinceFinished_ * 4.0f, 0.0f, 1.0f);
    ui.title("KNOCKED OUT", ui.width() * 0.5f, 250.0f, 62.0f, rgb(0xFF7A66).withAlpha(alpha));
    if (ender_.fighter > 0) {
        ui.title("by " + ender_.name, ui.width() * 0.5f, 312.0f, 38.0f, colors::kWhite.withAlpha(alpha));
    }
}

}  // namespace totoyo
