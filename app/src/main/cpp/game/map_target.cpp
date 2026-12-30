// The target on the map: set by a touch, seen in the world, on both maps and on the compass, also by the own team.
// The way down to it can be flown by itself. The colors of the zone are here too.
#include <algorithm>
#include <cmath>

#include "game/match.h"

namespace totoyo {
namespace {

constexpr float kPi = 3.14159265f;
constexpr float kReached = 9.0f;  // meters
constexpr std::array<Color, Match::kMarks> kMarkColors{rgb(0xFFD23C), rgb(0x4FE0FF), rgb(0xFF86D0), rgb(0x9CFF6A)};

float flat(Vec3 a, Vec3 b) { return std::hypot(a.x - b.x, a.z - b.z); }

// A pin. Its point is at the place.
void pin(UiRenderer& draw, float x, float y, float size, Color color) {
    const float r = size * 0.5f;
    const float top = y - size * 1.42f;
    draw.polygon({{x - r * 0.80f - 2.0f, top + r * 1.25f}, {x + r * 0.80f + 2.0f, top + r * 1.25f}, {x, y + 3.0f}}, colors::kInk);
    draw.panel({x - r - 2.0f, top - 2.0f, size + 4.0f, size + 4.0f}, {colors::kInk, colors::kInk, {}, 0.0f, r + 2.0f, 0.0f});
    draw.polygon({{x - r * 0.80f, top + r * 1.25f}, {x + r * 0.80f, top + r * 1.25f}, {x, y}}, color);
    draw.panel({x - r, top, size, size}, {mix(color, colors::kWhite, 0.35f), color, {}, 0.0f, r, 0.0f});
    draw.panel({x - r * 0.40f, top + r * 0.60f, r * 0.80f, r * 0.80f}, {colors::kInk, colors::kInk, {}, 0.0f, r * 0.40f, 0.0f});
}

// Small steps from one place to another.
void dots(UiRenderer& draw, Point2 a, Point2 b, float from, Color color, const std::function<bool(Point2)>& inside) {
    const float length = std::hypot(b.x - a.x, b.y - a.y);
    for (float t = 16.0f + from; t < length - 12.0f; t += 15.0f) {
        const Point2 p{a.x + (b.x - a.x) * t / length, a.y + (b.y - a.y) * t / length};
        if (inside(p)) {
            draw.panel({p.x - 3.0f, p.y - 3.0f, 6.0f, 6.0f}, {color, color, {}, 0.0f, 3.0f, 0.0f});
        }
    }
}

}  // namespace

ZoneColors Match::zoneColors() const {
    if (zone_.shrinking()) {
        return {rgb(0xFF7A2E), rgb(0xFF3A10), 0};
    }
    if (zone_.step() >= 4) {
        return {rgb(0xFF3B6E), rgb(0xF0103C), 1};
    }
    return {rgb(0xB37BFF), rgb(0xA62CF0), 2};
}

// Paints what is outside of the zone. edge: how far the map goes from its middle in a direction.
void Match::shadeOutside(UiRenderer& draw, Point2 middle, Point2 zone, float radius, const std::function<float(float)>& edge) const {
    const Color color = zoneColors().fill.withAlpha(0.42f + (zone_.shrinking() ? 0.08f * std::sin(played_ * 5.0f) : 0.0f));
    constexpr int kSlices = 72;
    const float dx = zone.x - middle.x;
    const float dy = zone.y - middle.y;
    const float c = dx * dx + dy * dy - radius * radius;
    struct Ray {
        Point2 way;
        float far = 0.0f;
        float in = 0.0f;  // the part from in to out is safe
        float out = 0.0f;
        bool hits = false;
    };
    const auto ray = [&](int i) {
        const float a = static_cast<float>(i) / kSlices * 2.0f * kPi;
        Ray r;
        r.way = {std::cos(a), std::sin(a)};
        r.far = edge(a);
        const float b = r.way.x * dx + r.way.y * dy;
        const float d = b * b - c;
        if (d > 0.0f && b + std::sqrt(d) > 0.0f) {
            r.hits = true;
            r.in = std::clamp(b - std::sqrt(d), 0.0f, r.far);
            r.out = std::clamp(b + std::sqrt(d), 0.0f, r.far);
        } else {
            // Where the circle would be touched, so that slices beside it end in a point.
            r.in = r.out = std::clamp(b, 0.0f, r.far);
        }
        return r;
    };
    const auto at = [&](const Ray& r, float far) { return Point2{middle.x + r.way.x * far, middle.y + r.way.y * far}; };
    Ray before = ray(0);
    for (int i = 1; i <= kSlices; ++i) {
        const Ray now = ray(i);
        if (!before.hits && !now.hits) {
            draw.polygon({middle, at(before, before.far), at(now, now.far)}, color);
        } else {
            if (before.out < before.far || now.out < now.far) {
                draw.polygon({at(before, before.out), at(before, before.far), at(now, now.far), at(now, now.out)}, color);
            }
            if (before.in > 0.0f || now.in > 0.0f) {
                draw.polygon({middle, at(before, before.in), at(now, now.in)}, color);
            }
        }
        before = now;
    }
}

std::size_t Match::ownMark() const { return net_ != nullptr ? static_cast<std::size_t>(net_->slotOf(0) % teamSize_) % kMarks : 0; }
const Match::Mark& Match::target() const { return marks_[ownMark()]; }
Color Match::markColor(std::size_t i) const { return kMarkColors[i % kMarks]; }

float Match::mapReach() const { return 380.0f * island_.scale(); }

bool Match::mayTarget() const { return phase_ == Phase::kPlaying && !finished(); }
bool Match::mayFly() const {
    return mayTarget() && (player_.travel() == Travel::kPlane || player_.travel() == Travel::kFalling || player_.travel() == Travel::kGliding);
}

void Match::setTarget(float x, float z) {
    if (!mayTarget()) {
        return;
    }
    // Not out on the sea, where nobody can go.
    const float far = std::hypot(x, z);
    const float most = 372.0f * island_.scale();
    const float k = far > most ? most / far : 1.0f;
    Mark& mark = marks_[ownMark()];
    mark = {true, {x * k, std::max(0.0f, island_.groundAt(x * k, z * k)), z * k}, played_};
    tellTarget();
}

void Match::clearTarget() {
    if (marks_[ownMark()].on) {
        marks_[ownMark()].on = false;
        autoFly_ = false;
        tellTarget();
    }
}

void Match::tellTarget() {
    if (net_ != nullptr && teamSize_ > 1) {
        NetEvent e;
        e.kind = NetEvent::kMark;
        e.a = net_->slotOf(0);
        e.flags = target().on ? 1 : 0;
        e.place = target().place;
        net_->send(e);
    }
}

void Match::takeTarget(const NetEvent& e) {
    if (net_ != nullptr && e.a != net_->slotOf(0) && e.a / teamSize_ == net_->slotOf(0) / teamSize_) {
        const Vec3 at{e.place.x, std::max(0.0f, island_.groundAt(e.place.x, e.place.z)), e.place.z};
        marks_[static_cast<std::size_t>(e.a % teamSize_) % kMarks] = {e.flags != 0, at, played_};
        if (e.flags != 0) {
            cues_.push_back({Sound::kConfirm, 0.6f, false, {}});
        }
    }
}

// A house that can still be reached from here, another one with every touch.
void Match::randomTarget() {
    const auto& houses = island_.buildings();
    if (!mayTarget() || houses.empty()) {
        return;
    }
    // Not the dice of the match: they have to fall the same way on every phone.
    luck_ = luck_ * 1664525u + 1013904223u + static_cast<uint32_t>(played_ * 977.0f) + seed_;
    const auto dice = [this] {
        luck_ ^= luck_ << 13;
        luck_ ^= luck_ >> 17;
        luck_ ^= luck_ << 5;
        return static_cast<float>(luck_ >> 8) / 16777216.0f;
    };
    luck_ |= 1u;
    const Flight& flight = player_.flight();
    const bool aboard = player_.travel() == Travel::kPlane;
    const float reach = aboard ? 260.0f * island_.scale() : glideReach();
    Vec3 best = player_.position();
    for (int tries = 0; tries < 90; ++tries) {
        const auto& house = houses[std::min(houses.size() - 1, static_cast<std::size_t>(dice() * static_cast<float>(houses.size())))];
        const float a = dice() * 2.0f * kPi;
        const float r = 9.0f + 12.0f * dice();
        const Vec3 at = mix(house.low, house.high, 0.5f) + Vec3{std::cos(a) * r, 0.0f, std::sin(a) * r};
        if (!islandWays_.isOpen(at.x, at.z)) {
            continue;
        }
        best = at;
        const Vec3 way = at - flight.start;
        const float along = way.x * flight.direction.x + way.z * flight.direction.z;
        const bool good = aboard ? along > flight.done + 10.0f && flat(at, flight.start + flight.direction * along) < reach : flat(at, player_.position()) < reach;
        if (good && (!target().on || flat(at, target().place) > 60.0f)) {
            break;
        }
    }
    setTarget(best.x, best.z);
    if (mayFly()) {
        flyAlone(true);
    }
}

// How far the player gets from up here if the sword comes at once.
float Match::glideReach() const { return std::max(0.0f, player_.position().y - 8.0f) / 9.0f * 16.0f * 0.85f; }

void Match::flyToTarget(PlayerInput* input) {
    if (!autoFly_) {
        return;
    }
    const Vec3 to = target().place;
    if (!mayFly() || !target().on || (player_.travel() != Travel::kPlane && std::hypot(input->moveX, input->moveY) > 0.25f)) {
        autoFly_ = false;  // landed, or the player steers again
        return;
    }
    if (player_.travel() == Travel::kPlane) {
        const Flight& flight = player_.flight();
        const Vec3 way = to - flight.start;
        const float along = way.x * flight.direction.x + way.z * flight.direction.z;
        input->jump = input->jump || (canJumpOut() && flight.done > along - 12.0f);
        return;
    }
    steerTo(to, input);
}

// In the air: over land to this place and down there.
void Match::steerTo(Vec3 to, PlayerInput* input) {
    const Vec3 at = player_.position();
    const float left = flat(at, to);
    const float want = std::atan2(to.x - at.x, -(to.z - at.z));
    const float turn = std::remainder(want - yaw_, 2.0f * kPi);
    if (left > 4.0f && controls_.lookX() == 0.0f) {
        yaw_ += turn * 0.08f;
    }
    input->lookYaw = left > 1.0f ? want : yaw_;
    input->moveX = 0.0f;
    input->moveY = std::clamp(left / 5.0f, 0.0f, 1.0f);
    // Far away: the sword comes early and carries further than a fall. Right above it: down fast.
    const float high = std::max(0.0f, at.y - to.y);
    const bool falling = player_.travel() == Travel::kFalling;
    const float byFall = std::max(0.0f, high - 48.0f) / 30.0f * 17.0f + 48.0f / 9.0f * 16.0f;
    input->jump = input->jump || (falling && left > byFall * 0.85f);
    input->lookPitch = left > high * (falling ? 0.5f : 1.3f) ? 0.0f : -0.9f;
}

void Match::updateTargets() {
    if (target().on && (onFeet() || driving_ >= 0) && flat(player_.position(), target().place) < kReached) {
        clearTarget();
        cues_.push_back({Sound::kConfirm, 0.7f, false, {}});
    }
}

// Lines of light over the targets.
void Match::drawTargets(SceneRenderer& renderer) const {
    for (std::size_t i = 0; i < kMarks; ++i) {
        const Mark& mark = marks_[i];
        const float far = flat(mark.place, drawnFrom().eye);
        if (mark.on && !finished() && far > 5.0f) {
            // Far away it gets wider, so that it can be seen at all.
            renderer.beam(mark.place, 46.0f + far * 0.08f, 0.35f + far * 0.004f, markColor(i).toVec3(), 0.55f + 0.12f * std::sin(played_ * 3.0f));
        }
    }
}

void Match::drawTargetSigns(Ui& ui, const SceneRenderer& renderer) const {
    if (phase_ != Phase::kPlaying || finished()) {
        return;
    }
    const float middle = ui.width() * 0.5f;
    for (std::size_t i = 0; i < kMarks; ++i) {
        const Mark& mark = marks_[i];
        if (!mark.on) {
            continue;
        }
        const Color color = markColor(i);
        // On the compass. At the edge it tells which way to turn.
        const Vec3 way = mark.place - player_.position();
        const float half = compassHalf(ui);
        const float gap = std::remainder(std::atan2(way.x, -way.z) - yaw_, 2.0f * kPi) * 180.0f / kPi;
        const float cx = middle + std::clamp(gap * 6.2f, -half + 14.0f, half - 14.0f);
        pin(ui.draw(), cx, 70.0f, 20.0f, color);
        // And where it is.
        float x = 0.0f;
        float y = 0.0f;
        const float far = std::hypot(way.x, way.z);
        if (far < 6.0f || lensOpen() || !renderer.project(mark.place + Vec3{0.0f, 2.0f, 0.0f}, &x, &y) || x < 0.02f || x > 0.98f || y < 0.0f || y > 1.0f) {
            continue;
        }
        const float drop = std::exp(-(played_ - mark.since) * 7.0f) * 60.0f;
        const float px = x * ui.width();
        const float py = std::max(290.0f, y * ui.height()) - drop;
        pin(ui.draw(), px, py, 30.0f, color);
        ui.title(std::to_string(static_cast<int>(far)) + " m", px, py + 18.0f, 21.0f, color);
    }
    if (mayFly() && player_.travel() != Travel::kGliding && follow_ < 0) {
        // Below the lines that tell how to steer.
        const char* text = autoFly_ ? "Flying to your target by itself" : target().on ? "Open the map to fly there by itself" : "Open the map to choose where to land";
        const float y = player_.travel() == Travel::kPlane ? 188.0f : 236.0f;
        ui.title(text, middle, y, 24.0f, autoFly_ ? rgb(0x7CFFB2) : colors::kGoldLight);
    }
}

void Match::drawMapTargets(Ui& ui, const std::function<Point2(float, float)>& on, const std::function<bool(Point2)>& inside, float size) const {
    for (std::size_t i = kMarks; i-- > 0;) {
        const Mark& mark = marks_[i];
        if (!mark.on || finished()) {
            continue;
        }
        const Point2 p = on(mark.place.x, mark.place.z);
        const Color color = markColor(i);
        if (i == ownMark()) {
            dots(ui.draw(), on(player_.position().x, player_.position().z), p, std::fmod(played_ * 22.0f, 15.0f), color, inside);
        }
        if (inside(p)) {
            pin(ui.draw(), p.x, p.y, size, color);
        }
    }
}

// Touches and buttons of the large map. Returns true when it should close.
bool Match::useMap(Ui& ui, Rect rect) {
    const float x = rect.right() + 26.0f;
    const float w = std::min(300.0f, ui.right() - x - 12.0f);
    bool close = false;
    float y = rect.y + 6.0f;
    if (ui.button("map close", "CLOSE", {x, y, w, 66.0f}, colors::kLine, 27.0f)) {
        close = true;
    }
    y += 92.0f;
    if (mayTarget()) {
        if (mayFly()) {
            if (ui.goldButton("map random", "RANDOM PLACE", {x, y, w, 74.0f}, Icon::kStar, 25.0f)) {
                randomTarget();
            }
            y += 88.0f;
            if (target().on && ui.button("map fly", autoFly_ ? "FLY BY MYSELF" : "FLY THERE", {x, y, w, 66.0f}, autoFly_ ? rgb(0x7CFFB2) : colors::kGold, 25.0f)) {
                flyAlone(!autoFly_);
            }
            y += target().on ? 80.0f : 0.0f;
        }
        if (target().on) {
            if (ui.button("map clear", "TAKE AWAY", {x, y, w, 66.0f}, colors::kRed, 25.0f)) {
                clearTarget();
            }
            y += 84.0f;
            ui.label("Target: " + std::to_string(static_cast<int>(flat(player_.position(), target().place))) + " m", x + 4.0f, y + 8.0f, 25.0f, markColor(ownMark()));
            y += 38.0f;
        } else {
            ui.label("Touch the map to", x + 4.0f, y + 8.0f, 23.0f, colors::kSoft);
            ui.label("set your target.", x + 4.0f, y + 38.0f, 23.0f, colors::kSoft);
            y += 72.0f;
        }
        // What the colors say.
        y = std::max(y + 10.0f, rect.bottom() - 116.0f);
        const ZoneColors zone = zoneColors();
        const std::pair<Color, const char*> lines[] = {{zone.line, "Zone now"}, {kSafeColor, "Next safe zone"}, {zone.fill, "Danger"}};
        for (const auto& [color, name] : lines) {
            ui.draw().panel({x + 4.0f, y, 22.0f, 22.0f}, {color, color, colors::kWhite.withAlpha(0.5f), 1.5f, 5.0f, 0.0f});
            ui.label(name, x + 38.0f, y + 11.0f, 22.0f, colors::kWhite);
            y += 36.0f;
        }
    }
    const Ui::Touch map = ui.touch("map place", rect);
    if (map.clicked && mayTarget() && ui.fingerWay() < 30.0f) {
        const float shown = mapReach();
        const float px = (ui.finger().x - rect.centerX()) / (rect.w * 0.5f) * shown;
        const float pz = (ui.finger().y - rect.centerY()) / (rect.h * 0.5f) * shown;
        // The same place again takes it away.
        if (target().on && std::hypot(px - target().place.x, pz - target().place.z) < shown * 0.035f) {
            clearTarget();
        } else {
            const bool flies = autoFly_;
            setTarget(px, pz);
            autoFly_ = flies;
        }
        cues_.push_back({Sound::kClick, 0.8f, false, {}});
    } else if (map.clicked && !mayTarget()) {
        close = true;
    }
    // Beside the map.
    return ui.touch("map beside", {0.0f, 0.0f, ui.width(), ui.height()}).clicked || close;
}

}  // namespace totoyo
