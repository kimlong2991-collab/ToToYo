// Knocked down: who has friends on their feet is not out at once. The hero kneels, can only look around, and a
// red rest of health runs out. A friend who stays close for some seconds helps up again.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "game/match.h"

namespace totoyo {
namespace {

constexpr float kReach = 2.6f;    // meters, to begin
constexpr float kBreaks = 3.6f;   // further away the help ends
const Color kRed = rgb(0xE5202B);

float apart(Vec3 a, Vec3 b) { return std::hypot(a.x - b.x, a.z - b.z); }

}  // namespace

bool Match::stands(int fighter) const {
    if (fighter == 0) {
        return !eliminated_ && !knock_.on;
    }
    const Bot& bot = bots_.list()[static_cast<std::size_t>(fighter - 1)];
    return bot.alive && !bot.knock.on;
}

bool Match::lies(int fighter) const {
    return fighter == 0 ? !eliminated_ && knock_.on : knock(fighter).on && bots_.list()[static_cast<std::size_t>(fighter - 1)].alive;
}

bool Match::friendStands(int fighter) const {
    const int team = teamOf(fighter);
    for (int i = 0; i <= static_cast<int>(bots_.list().size()); ++i) {
        if (i != fighter && teamOf(i) == team && stands(i)) {
            return true;
        }
    }
    return false;
}

bool Match::mayKnock(int fighter) const {
    if (phase_ != Phase::kPlaying || teamSize_ < 2 || !stands(fighter) || !friendStands(fighter)) {
        return false;
    }
    // In the water or in the air nobody could help.
    const Travel travel = bodyOf(fighter).travel();
    return travel == Travel::kGround || travel == Travel::kAir || travel == Travel::kDriving;
}

bool Match::teamFights() const {
    const auto& list = bots_.list();
    return eliminated_ && !decided() && std::any_of(list.begin(), list.end(), [](const Bot& b) { return b.team == 0 && b.alive; });
}

int Match::helps() const {
    const auto& list = bots_.list();
    for (std::size_t i = 0; i < list.size(); ++i) {
        if (list[i].alive && list[i].knock.on && list[i].knock.helper == 0) {
            return static_cast<int>(i) + 1;
        }
    }
    return -1;
}

std::vector<Match::Mate> Match::team() const {
    const auto slot = [this](int fighter) { return net_ != nullptr ? net_->slotOf(fighter) : fighter; };
    std::vector<Mate> all{{0, slot(0), "You", kills_, !eliminated_, true}};
    for (int i = 1; i <= static_cast<int>(bots_.list().size()); ++i) {
        const Bot& bot = bots_.list()[static_cast<std::size_t>(i - 1)];
        if (bot.team == 0) {
            all.push_back({i, slot(i), bot.name, bot.kills, bot.alive, bot.human});
        }
    }
    return all;
}

std::string Match::blameOf(int by) const { return by == -2 ? "Zone" : by < 0 ? "" : nameOf(by); }

void Match::harm(int fighter, float damage, int by, int gun, int flags) {
    Bot& bot = bots_.list()[static_cast<std::size_t>(fighter - 1)];
    if (!bot.alive) {
        return;
    }
    if (damage >= bot.bag.health() && mayKnock(fighter)) {
        bot.wounded = by >= 0;
        knockDown(fighter, by, gun, flags, true);
        return;
    }
    if (bots_.hurt(fighter, damage, std::max(by, -1), scene())) {
        fallOut(fighter, by, gun, flags, true);
    }
}

void Match::knockDown(int fighter, int by, int gun, int flags, bool tell) {
    // Who lies on the ground helps nobody.
    for (int i = 0; i <= static_cast<int>(bots_.list().size()); ++i) {
        if (knockOf(i).on && knockOf(i).helper == fighter) {
            knockOf(i).helper = -1;
            knockOf(i).helped = 0.0f;
        }
    }
    Knock& k = knockOf(fighter);
    k = {};
    k.on = true;
    k.by = by;
    k.gun = std::max(0, gun);
    k.flags = flags;
    bagOf(fighter).knockDown();
    const Vec3 place = bodyOf(fighter).position() + Vec3{0.0f, 1.0f, 0.0f};
    const Icon icon = by == -2 ? Icon::kTarget : iconFor(k.gun, (flags & NetEvent::kGrenade) != 0, (flags & NetEvent::kVehicle) != 0);
    if (fighter == 0) {
        if (driving_ >= 0) {
            getOut();
        }
        if (dance_ >= 0) {
            stopDance();
        }
        Hit hit = battle_.lastHurt();
        hit.gun = k.gun;
        rememberEnder(by, hit);
        endedBy_.clear();
        aimOn_ = sprintOn_ = throwing_ = bombOn_ = helpCrouch_ = false;
        leanTo_ = 0;
        controls_.release();
        controls_.unlockRun();
        shake_ = std::max(shake_, 0.5f);
    } else {
        bots_.layDown(static_cast<std::size_t>(fighter - 1));
    }
    feed_.push_back({blameOf(by), (fighter == 0 ? "You" : nameOf(fighter)) + " (down)", icon, by == 0 ? 1 : fighter == 0 ? 2 : 0, 0.0f, (flags & NetEvent::kHead) != 0});
    cues_.push_back({Sound::kTargetDown, 0.8f, fighter != 0, place});
    if (by == 0 && teamOf(fighter) != 0) {
        battle_.confirmKnockout((flags & NetEvent::kHead) != 0);
        lastVictim_ = nameOf(fighter);
        lastKillHead_ = (flags & NetEvent::kHead) != 0;
        lastKillDown_ = true;
        sinceKill_ = 0.0f;
    }
    if (tell && net_ != nullptr) {
        NetEvent e;
        e.kind = NetEvent::kKnock;
        e.a = net_->slotOf(fighter);
        e.b = by >= 0 ? net_->slotOf(by) : by == -2 ? NetEvent::kByZone : NetEvent::kByNobody;
        e.gun = k.gun;
        e.flags = flags;
        net_->send(e);
    }
}

void Match::standUp(int fighter, int helper) {
    if (!lies(fighter)) {
        return;
    }
    knockOf(fighter) = {};
    bagOf(fighter).standUp();
    const Vec3 at = bodyOf(fighter).position();
    if (fighter == 0) {
        endedBy_.clear();
        shownHealth_ = 0.0f;
        gain_ = Inventory::kHelpedHealth;
        sinceGain_ = 0.0f;
    }
    if (fighter == 0 || helper == 0) {
        cues_.push_back({Sound::kMatchFound, 0.7f, false, {}});
    }
    for (int i = 0; i < 18; ++i) {
        const float a = random() * 6.2831853f;
        motes_.push_back({Mote::Kind::kPlus, 0, at + Vec3{std::cos(a) * 0.5f, 0.3f + 1.2f * random(), std::sin(a) * 0.5f}, {0.0f, 1.0f + 0.7f * random(), 0.0f},
                          0.06f + 0.05f * random(), 0.0f, 0.9f + 0.4f * random(), a});
    }
}

void Match::fallOut(int fighter, int by, int gun, int flags, bool tell) {
    Bot& bot = bots_.list()[static_cast<std::size_t>(fighter - 1)];
    // It counts for the one who knocked it down first.
    if (bot.knock.on) {
        by = bot.knock.by != -1 ? bot.knock.by : by;
        gun = bot.knock.gun;
        flags = bot.knock.flags;
    }
    bot.knock = {};
    if (tell && net_ != nullptr) {
        netDown(fighter, by, gun, flags);
    }
    const Vec3 place = bot.body.position() + Vec3{0.0f, 1.0f, 0.0f};
    const bool enemy = bot.team != 0;
    if (by == 0 && enemy) {
        countKnockout(bot.name, (flags & NetEvent::kHead) != 0);
        burst(place, dropStyle_, 14, 3.5f);
    } else if (by > 0 && teamOf(by) != bot.team) {
        ++bots_.list()[static_cast<std::size_t>(by - 1)].kills;
    }
    cues_.push_back({Sound::kTargetDown, 1.0f, true, place});
    feed_.push_back({blameOf(by), bot.name, by == -2 ? Icon::kTarget : iconFor(gun, (flags & NetEvent::kGrenade) != 0, (flags & NetEvent::kVehicle) != 0), by == 0 ? 1 : 0, 0.0f, (flags & NetEvent::kHead) != 0});
    fellTogether();
}

// The player is out. Friends may still win for the team.
void Match::playerOut(int by, int gun, int flags, bool tell) {
    if (finished()) {
        return;
    }
    Hit last;
    last.gun = std::max(0, gun);
    last.head = (flags & NetEvent::kHead) != 0;
    last.grenade = (flags & NetEvent::kGrenade) != 0;
    last.vehicle = (flags & NetEvent::kVehicle) != 0;
    if (knock_.on) {
        by = knock_.by != -1 ? knock_.by : by;
        last.gun = knock_.gun;
    } else {
        rememberEnder(by, last);
    }
    knock_ = {};
    endedBy_ = by > 0 ? nameOf(by) : by == -2 ? "the zone" : "";
    if (by > 0 && teamOf(by) != 0) {
        ++bots_.list()[static_cast<std::size_t>(by - 1)].kills;
    }
    feed_.push_back({by == -1 ? "Fall" : blameOf(by), "You", by == -2 ? Icon::kTarget : iconFor(last.gun, last.grenade, last.vehicle), 2, 0.0f, last.head});
    if (net_ != nullptr && tell) {
        netDown(0, by, last.gun, flags);
    }
    if (net_ != nullptr || teamSize_ > 1) {
        Bots::leaveThings(battle_.bag(), player_.position(), here(), battle_);
    }
    if (helps() >= 0) {
        askHelp(helps(), 0, false);
    }
    finish(false);
    fellTogether();
}

// Without anybody on the feet nobody can help, so the whole team is out. In a match of real players the server
// says so.
void Match::fellTogether() {
    if (net_ != nullptr) {
        return;
    }
    for (int i = 0; i <= static_cast<int>(bots_.list().size()); ++i) {
        if (!lies(i) || friendStands(i)) {
            continue;
        }
        if (i == 0) {
            playerOut(knock_.by, knock_.gun, knock_.flags, false);
        } else {
            Bot& bot = bots_.list()[static_cast<std::size_t>(i - 1)];
            Bots::leaveThings(bot.bag, bot.body.position(), here(), battle_);
            bots_.setDown(static_cast<std::size_t>(i - 1));
            fallOut(i, bot.knock.by, bot.knock.gun, bot.knock.flags, false);
        }
        return;  // it goes on inside of the call
    }
}

bool Match::canHelp(int fighter, int by) const {
    const Vec3 a = bodyOf(fighter).position();
    const Vec3 b = bodyOf(by).position();
    const Travel travel = bodyOf(by).travel();
    return lies(fighter) && stands(by) && teamOf(fighter) == teamOf(by) && travel == Travel::kGround && apart(a, b) < kBreaks && std::fabs(a.y - b.y) < 1.7f;
}

void Match::askHelp(int fighter, int by, bool on) {
    Knock& k = knockOf(fighter);
    if (net_ != nullptr) {
        // The server decides who helps, and when it is done.
        NetEvent e;
        e.kind = NetEvent::kHelp;
        e.a = net_->slotOf(fighter);
        e.b = net_->slotOf(by);
        e.flags = on ? 1 : 0;
        net_->send(e);
        k.asked = 0.7f;
        if (on) {
            return;
        }
    }
    if (on ? k.helper < 0 && canHelp(fighter, by) : k.helper == by) {
        k.helper = on ? by : -1;
        k.helped = 0.0f;
    }
}

void Match::updateKnocks(float stepSeconds) {
    helpTarget_ = -1;
    if (phase_ != Phase::kPlaying) {
        return;
    }
    float nearest = kReach;
    for (int i = 0; i <= static_cast<int>(bots_.list().size()); ++i) {
        if (!lies(i)) {
            continue;
        }
        Knock& k = knockOf(i);
        k.age += stepSeconds;
        k.asked = std::max(0.0f, k.asked - stepSeconds);
        if (k.helper >= 0) {
            k.helped += stepSeconds;
            if (!canHelp(i, k.helper)) {
                if (owned(k.helper)) {
                    askHelp(i, k.helper, false);
                }
            } else if (net_ == nullptr && k.helped >= kHelpSeconds) {
                standUp(i, k.helper);
                continue;
            }
        } else if (owned(i)) {
            // The rest runs out. While somebody helps it stands still.
            Inventory& bag = bagOf(i);
            bag.hurt(Inventory::kLowHealth / kBleedSeconds * stepSeconds);
            if (i == 0) {
                // A heart that beats slower and slower.
                const float beat = 0.9f + 0.6f * (1.0f - bag.health() / Inventory::kLowHealth);
                if (std::fmod(k.age, beat) < stepSeconds) {
                    cues_.push_back({Sound::kHurt, 0.16f, false, {}});
                }
            } else if (bag.health() <= 0.0f) {
                Bot& bot = bots_.list()[static_cast<std::size_t>(i - 1)];
                Bots::leaveThings(bag, bot.body.position(), here(), battle_);
                bots_.setDown(static_cast<std::size_t>(i - 1));
                fallOut(i, k.by, k.gun, k.flags, true);
                continue;
            }
        }
        // Of the player the end comes with the own step, see Match::update.
        if (i > 0 && teamOf(i) == 0 && (k.helper < 0 || k.helper == 0) && driving_ < 0 && canHelp(i, 0)) {
            if (const float far = apart(bodyOf(i).position(), player_.position()); far < nearest) {
                nearest = far;
                helpTarget_ = i;
            }
        }
    }
    updateRescue();
}

// Bots of this phone go to friends who lie on the ground, the nearest one for each.
void Match::updateRescue() {
    auto& list = bots_.list();
    for (Bot& bot : list) {
        bot.rescue = false;
        bot.helping = -1;
    }
    for (int i = 0; i <= static_cast<int>(list.size()); ++i) {
        if (!lies(i)) {
            continue;
        }
        const Knock& k = knock(i);
        const Vec3 at = bodyOf(i).position();
        if (k.helper > 0) {
            Bot& bot = list[static_cast<std::size_t>(k.helper - 1)];
            bot.helping = i;
            bot.rescueAt = at;
        }
        if (k.helper >= 0) {
            continue;
        }
        int best = -1;
        float nearest = 90.0f;
        for (int j = 1; j <= static_cast<int>(list.size()); ++j) {
            const Bot& bot = list[static_cast<std::size_t>(j - 1)];
            if (bot.remote || bot.human || !stands(j) || teamOf(j) != teamOf(i) || bot.rescue || bot.helping >= 0) {
                continue;
            }
            if (const float far = apart(bot.body.position(), at); far < nearest) {
                nearest = far;
                best = j;
            }
        }
        if (best < 0) {
            continue;
        }
        Bot& bot = list[static_cast<std::size_t>(best - 1)];
        bot.rescue = true;
        bot.rescueAt = at;
        const bool fights = bot.seesEnemy();
        if (nearest < kReach - 0.3f && !fights && canHelp(i, best) && k.asked <= 0.0f) {
            askHelp(i, best, true);
        }
    }
}

void Match::updateOutcome() {
    if (!eliminated_ || outcome_) {
        return;
    }
    const auto& list = bots_.list();
    const bool own = std::any_of(list.begin(), list.end(), [](const Bot& b) { return b.team == 0 && b.alive; });
    teamWon_ = net_ != nullptr ? winner_ : own && teamsAlive() == 1;
    outcome_ = teamWon_ || !own || overForAll_;
    if (!outcome_) {
        return;
    }
    if (teamWon_) {
        rank_ = 1;
        cues_.push_back({Sound::kMatchFound, 1.0f, false, {}});
        return;
    }
    int others = 0;
    for (int team = 1; team < teamsAtStart_; ++team) {
        others += std::any_of(list.begin(), list.end(), [team](const Bot& b) { return b.alive && b.team == team; }) ? 1 : 0;
    }
    rank_ = others + 1;
}

// ---------------------------------------------------------------- Real players

void Match::takeKnock(const NetEvent& e) {
    const int who = net_->fighterOf(e.a);
    const int other = e.b < NetPlay::kSlots ? net_->fighterOf(e.b) : e.b == NetEvent::kByZone ? -2 : -1;
    if (phase_ != Phase::kPlaying || (who == 0 && finished())) {
        return;
    }
    if (e.kind == NetEvent::kKnock) {
        if (stands(who)) {
            knockDown(who, other, e.gun, e.flags, false);
        }
    } else if (e.kind == NetEvent::kUp) {
        standUp(who, other);
    } else if (lies(who)) {
        Knock& k = knockOf(who);
        if (e.flags != 0) {
            k.helper = other;
            k.helped = 0.0f;
        } else if (k.helper == other) {
            k.helper = -1;
            k.helped = 0.0f;
        }
    }
}

// After a lost connection: what has changed in the meantime.
void Match::refreshKnocks() {
    for (int i = 0; i <= static_cast<int>(bots_.list().size()); ++i) {
        const auto& low = net_->low();
        const auto at = std::find_if(low.begin(), low.end(), [&](const std::pair<int, int>& l) { return l.first == net_->slotOf(i); });
        if (at == low.end()) {
            standUp(i, -1);
        } else if (stands(i)) {
            knockDown(i, at->second < NetPlay::kSlots ? net_->fighterOf(at->second) : at->second == NetEvent::kByZone ? -2 : -1, 0, 0, false);
        }
    }
}

// ---------------------------------------------------------------- What is seen

void Match::drawKnocked(Ui& ui) const {
    UiRenderer& draw = ui.draw();
    const float w = ui.width();
    const float h = ui.height();
    const float middle = w * 0.5f;
    const float part = std::clamp(battle_.bag().health() / Inventory::kLowHealth, 0.0f, 1.0f);
    const float beat = std::pow(0.5f + 0.5f * std::sin(played_ * (3.5f + 4.0f * (1.0f - part))), 3.0f);
    // The edges get darker and red with every second.
    const Color red = kRed.withAlpha(0.22f + 0.24f * (1.0f - part) + 0.16f * beat);
    draw.glow({0.0f, -60.0f, w, 60.0f}, red, 190.0f);
    draw.glow({0.0f, h, w, 60.0f}, red, 190.0f);
    draw.glow({-60.0f, 0.0f, 60.0f, h}, red, 190.0f);
    draw.glow({w, 0.0f, 60.0f, h}, red, 190.0f);

    ui.title("KNOCKED DOWN", middle, 236.0f, 58.0f, rgb(0xFF6A5A));
    const bool helped = knock_.helper >= 0;
    ui.title(helped ? nameOf(knock_.helper) + " helps you" : "Wait for a friend. You can look around.", middle, 286.0f, 28.0f, helped ? colors::kGreen : colors::kWhite);

    const Rect bar{middle - 260.0f, 806.0f, 520.0f, 30.0f};
    draw.glow(bar.grown(4.0f), kRed.withAlpha(0.35f + 0.45f * beat), 30.0f, 9.0f);
    draw.panel(bar.grown(4.0f), {Color{30, 4, 10, 220}, Color{30, 4, 10, 220}, colors::kWhite.withAlpha(0.7f), 2.0f, 8.0f, 0.0f});
    if (part > 0.01f) {
        draw.panel({bar.x, bar.y, bar.w * part, bar.h}, {rgb(0xFF6A5A), rgb(0xC01020), {}, 0.0f, 5.0f, 0.0f});
    }
    ui.title("HP", bar.x - 18.0f, bar.centerY(), 26.0f, colors::kWhite, Align::kRight);
    const int left = static_cast<int>(std::ceil(part * kBleedSeconds));
    ui.label(std::to_string(static_cast<int>(std::ceil(part * Inventory::kLowHealth))), bar.centerX(), bar.centerY(), 22.0f, colors::kWhite, Align::kCenter, Face::kTitle);
    ui.title(helped ? std::string("...") : std::to_string(left) + " s", bar.right() + 18.0f, bar.centerY(), 34.0f, rgb(0xFFB4A4), Align::kLeft);
    if (helped) {
        const float done = std::clamp(knock_.helped / kHelpSeconds, 0.0f, 1.0f);
        const Rect help{middle - 200.0f, 318.0f, 400.0f, 18.0f};
        draw.panel(help.grown(3.0f), {Color{4, 24, 14, 220}, Color{4, 24, 14, 220}, colors::kGreen, 2.0f, 9.0f, 0.0f});
        draw.panel({help.x, help.y, std::max(18.0f, help.w * done), help.h}, {rgb(0xB8FFD0), rgb(0x2EC97A), {}, 0.0f, 8.0f, 0.0f});
    }
}

// The button beside a friend on the ground, and the time that is left while helping.
void Match::drawHelping(Ui& ui) const {
    if (helpTarget_ < 0 || knock_.on || eliminated_) {
        return;
    }
    UiRenderer& draw = ui.draw();
    const Knock& k = knock(helpTarget_);
    const Rect box{ui.width() * 0.5f - 170.0f, 656.0f, 340.0f, 88.0f};
    const float beat = 0.5f + 0.5f * std::sin(played_ * 6.0f);
    const bool on = k.helper == 0;
    const bool held = controls_.held(MatchButton::kHelp);
    draw.glow(box, colors::kGreen.withAlpha(0.35f + 0.30f * beat), 26.0f, 14.0f);
    draw.panel(box, {held ? rgb(0x2E9E6B) : Color{16, 78, 52, 235}, Color{8, 40, 30, 235}, colors::kGreen, 3.5f, 14.0f, 0.0f});
    if (on) {
        const float done = std::clamp(k.helped / kHelpSeconds, 0.0f, 1.0f);
        draw.panel({box.x + 4.0f, box.y + 4.0f, std::max(24.0f, (box.w - 8.0f) * done), box.h - 8.0f}, {rgb(0x4FE08A), rgb(0x1E9A5C), {}, 0.0f, 11.0f, 0.0f});
    }
    draw.icon(Icon::kMedkit, box.x + 48.0f, box.centerY(), 54.0f, colors::kWhite);
    char text[16];
    std::snprintf(text, sizeof(text), "%.1f s", static_cast<double>(std::max(0.0f, kHelpSeconds - k.helped)));
    ui.title(on ? text : "HELP", box.x + 208.0f, box.y + 34.0f, 38.0f, colors::kWhite);
    ui.label(on ? "touch to stop" : nameOf(helpTarget_), box.x + 208.0f, box.y + 68.0f, 20.0f, rgb(0xC8FFDC), Align::kCenter);
}

}  // namespace totoyo
