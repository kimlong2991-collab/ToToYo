// The way down together with a friend of the team.
#include <algorithm>
#include <cmath>

#include "game/match.h"

namespace totoyo {

bool Match::mayFollow() const { return teamSize_ > 1 && !eliminated_ && !knock_.on && mayFly(); }

// Friends who are still in the match.
std::vector<int> Match::followable() const {
    std::vector<int> all;
    for (const Mate& mate : team()) {
        if (mate.fighter > 0 && mate.alive && all.size() < 3 && !knock(mate.fighter).on) {
            all.push_back(mate.fighter);
        }
    }
    return all;
}

// Straight, or through another friend.
bool Match::followsMe(int fighter) const {
    if (net_ == nullptr) {
        return false;
    }
    const int own = net_->slotOf(0);
    int slot = net_->slotOf(fighter);
    for (int steps = 0; steps < 4 && slot >= 0 && slot / teamSize_ == own / teamSize_; ++steps) {
        slot = followed_[static_cast<std::size_t>(slot % teamSize_) % followed_.size()];
        if (slot == own) {
            return true;
        }
    }
    return false;
}

void Match::follow(int fighter) {
    if (fighter > 0 && (!mayFollow() || followsMe(fighter))) {
        return;  // somebody has to know the way
    }
    const int next = fighter > 0 ? fighter : -1;
    if (next == follow_) {
        return;
    }
    follow_ = next;
    autoFly_ = autoFly_ && follow_ < 0;
    tellFollow();
}

void Match::tellFollow() {
    if (net_ != nullptr) {
        NetEvent e;
        e.kind = NetEvent::kFollow;
        e.a = net_->slotOf(0);
        e.b = follow_ > 0 ? net_->slotOf(follow_) : e.a;
        net_->send(e);
    }
}

void Match::takeFollow(const NetEvent& e) {
    if (net_ == nullptr || e.a == net_->slotOf(0) || e.a / teamSize_ != net_->slotOf(0) / teamSize_ || e.b / teamSize_ != e.a / teamSize_) {
        return;
    }
    followed_[static_cast<std::size_t>(e.a % teamSize_) % followed_.size()] = e.b == e.a ? -1 : e.b;
    breakCircle();
}

// Two friends can choose each other at the same moment. Then the one with the lowest seat leads, on every phone the same.
void Match::breakCircle() {
    if (follow_ < 0 || !followsMe(follow_)) {
        return;
    }
    const int own = net_->slotOf(0);
    int lowest = own;
    int slot = net_->slotOf(follow_);
    for (int steps = 0; steps < 4 && slot >= 0 && slot != own; ++steps) {
        lowest = std::min(lowest, slot);
        slot = followed_[static_cast<std::size_t>(slot % teamSize_) % followed_.size()];
    }
    if (lowest == own) {
        follow(-1);
    }
}

void Match::flyWithFriend(PlayerInput* input) {
    if (follow_ < 0) {
        return;
    }
    const auto friends = followable();
    const bool there = std::find(friends.begin(), friends.end(), follow_) != friends.end();
    const bool aboard = player_.travel() == Travel::kPlane;
    if (!mayFollow() || !there || (!aboard && std::hypot(input->moveX, input->moveY) > 0.25f)) {
        follow(-1);  // landed, alone, or the player steers again
        return;
    }
    const Player& leader = bots_.list()[static_cast<std::size_t>(follow_ - 1)].body;
    const Travel his = leader.travel();
    if (aboard) {
        if (his != Travel::kPlane) {
            input->jump = input->jump || canJumpOut();
        } else if (input->jump) {
            follow(-1);  // jumps alone
        }
        return;
    }
    // Beside him, everybody at an own side.
    const int own = net_ != nullptr ? net_->slotOf(0) % teamSize_ : 0;
    const float side = own % 2 == 0 ? 2.6f : -2.6f;
    const float back = own < 2 ? 1.6f : 3.8f;
    const float h = leader.heading();
    const Vec3 to = leader.position() + Vec3{std::cos(h) * side - std::sin(h) * back, 0.0f, std::sin(h) * side + std::cos(h) * back};
    if (his != Travel::kFalling && his != Travel::kGliding) {
        if (his == Travel::kPlane) {
            input->lookPitch = 0.6f;  // still on the ship: falls slowly until he comes
        } else {
            steerTo(to, input);  // down already: to him, by the best way
        }
        return;
    }
    const Vec3 at = player_.position();
    const float left = std::hypot(to.x - at.x, to.z - at.z);
    const float above = at.y - to.y;
    const float want = std::atan2(to.x - at.x, -(to.z - at.z));
    if (controls_.lookX() == 0.0f) {
        // The view turns to where he flies.
        yaw_ += std::remainder((left > 12.0f ? want : h) - yaw_, 6.2831853f) * 0.05f;
    }
    input->lookYaw = left > 0.6f ? want : h;
    input->moveX = 0.0f;
    // What he does himself, and a little more until the gap is closed.
    const float pace = std::hypot(leader.velocity().x, leader.velocity().z) / 16.0f;
    input->moveY = std::clamp(left > 0.6f ? left / 7.0f + pace * 0.9f : pace, 0.0f, 1.0f);
    // Higher than he is: dives after him. Lower: waits.
    input->lookPitch = std::clamp(-above / 10.0f, -1.2f, 0.6f);
    // His sword is out: the own one too, once on his height. Far away it comes at once, because it carries further.
    input->jump = input->jump || (player_.travel() == Travel::kFalling && his == Travel::kGliding && (above < 7.0f || left > above * 0.8f));
}

// ---------------------------------------------------------------- On the screen

Rect Match::followRow(Ui& ui, std::size_t i) { return {ui.left() + 14.0f, 322.0f + 62.0f * static_cast<float>(i), 292.0f, 56.0f}; }

void Match::drawFollow(Ui& ui) const {
    if (!mayFollow()) {
        return;
    }
    UiRenderer& draw = ui.draw();
    const std::vector<int> friends = followable();
    if (!friends.empty()) {
        const Rect first = followRow(ui, 0);
        ui.title("DROP TOGETHER", first.x + 6.0f, first.y - 20.0f, 22.0f, colors::kGoldLight, Align::kLeft);
    }
    std::string with;
    for (std::size_t i = 0; i < friends.size(); ++i) {
        const Rect r = followRow(ui, i);
        const std::string name = nameOf(friends[i]);
        const bool on = friends[i] == follow_;
        const bool mine = followsMe(friends[i]);
        const Color green = rgb(0x7CFFB2);
        const Color edge = on ? green : mine ? colors::kGoldLight : colors::kWhite.withAlpha(0.5f);
        const Color back = on ? Color{16, 84, 58, 205} : Color{9, 16, 44, 175};
        draw.panel(r, {back, back, edge, 2.0f, 12.0f, 0.0f});
        const std::string word = on ? "STOP" : mine ? "FOLLOWS YOU" : "FOLLOW";
        const float wide = ui.font().measure(Face::kTitle, mine && !on ? 17.0f : 22.0f, word);
        const float room = r.w - wide - 42.0f;
        const float size = 22.0f * std::min(1.0f, room / std::max(1.0f, ui.font().measure(Face::kBody, 22.0f, name)));
        ui.label(name, r.x + 14.0f, r.centerY(), size, colors::kWhite);
        ui.label(word, r.right() - 14.0f, r.centerY(), mine && !on ? 17.0f : 22.0f, on ? green : colors::kGoldLight, Align::kRight, Face::kTitle);
        with = on ? name : with;
    }
    if (!with.empty()) {
        const bool aboard = player_.travel() == Travel::kPlane;
        ui.title(aboard ? "You jump together with " + with : "Flying with " + with + ". Move the stick to fly by yourself", ui.width() * 0.5f, aboard ? 188.0f : 236.0f, 24.0f, rgb(0x7CFFB2));
    }
}

}  // namespace totoyo
