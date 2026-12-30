#include "world/safe_zone.h"

#include <algorithm>
#include <cmath>

namespace totoyo {
namespace {

struct Step {
    float wait;
    float shrink;
    float radius;
    float damage;
};
constexpr Step kPlan[SafeZone::kSteps] = {
    {80.0f, 45.0f, 210.0f, 1.0f}, {45.0f, 35.0f, 125.0f, 2.0f}, {35.0f, 30.0f, 70.0f, 4.0f},
    {30.0f, 25.0f, 36.0f, 6.0f},  {22.0f, 20.0f, 16.0f, 9.0f},  {16.0f, 15.0f, 6.0f, 12.0f},
    {10.0f, 12.0f, 0.0f, 15.0f},
};

}  // namespace

// On a large island the first circles are larger too, and all have a little more time.
float SafeZone::grow() const {
    const float more = world_ != nullptr ? world_->scale() - 1.0f : 0.0f;
    return 1.0f + more * std::max(0.0f, 1.0f - static_cast<float>(step_) / 4.0f);
}

float SafeZone::timeGrow() const { return world_ != nullptr ? 0.5f + 0.5f * world_->scale() : 1.0f; }

float SafeZone::random() {
    state_ ^= state_ << 13;
    state_ ^= state_ >> 17;
    state_ ^= state_ << 5;
    return static_cast<float>(state_ >> 8) / 16777216.0f;
}

void SafeZone::start(const WorldMap& world, uint32_t seed) {
    world_ = &world;
    state_ = seed * 2654435761u | 1u;
    step_ = 0;
    shrinking_ = false;
    // Every match begins at another place, but the whole island is inside at first.
    const float angle = random() * 6.2831853f;
    const float aside = 120.0f * std::sqrt(random()) * world.scale();
    now_ = from_ = {std::cos(angle) * aside, std::sin(angle) * aside, 430.0f * world.scale() + aside};
    left_ = kPlan[0].wait * timeGrow();
    chooseNext();
}

void SafeZone::chooseNext() {
    const float radius = kPlan[step_].radius * grow();
    next_ = {now_.x, now_.z, radius};
    float best = -1e9f;
    for (int i = 0; i < 24; ++i) {
        const float angle = random() * 6.2831853f;
        // The first circle can be anywhere on the island, also half over the sea. Later ones are anywhere in the last.
        const bool first = step_ == 0;
        const float reach = (first ? 235.0f * world_->scale() : std::max(0.0f, now_.radius - radius) * 0.97f) * std::sqrt(random());
        Circle circle{(first ? 0.0f : now_.x) + std::cos(angle) * reach, (first ? 0.0f : now_.z) + std::sin(angle) * reach, radius};
        const float over = std::hypot(circle.x - now_.x, circle.z - now_.z) - (now_.radius - radius) * 0.99f;
        if (over > 0.0f) {
            continue;  // never outside of the zone that is there
        }
        // The middle is on dry, flat land.
        const float ground = world_->groundAt(circle.x, circle.z);
        const float flat = world_->groundNormalAt(circle.x, circle.z).y;
        const float score = (ground > 1.5f ? 10.0f : ground) + flat * 3.0f + random();
        if (score > best) {
            best = score;
            next_ = circle;
        }
        if (ground > 1.5f && flat > 0.90f) {
            break;  // good enough: looking for the very best place would always end at the same ones
        }
    }
}

void SafeZone::update(float stepSeconds) {
    if (world_ == nullptr || finished()) {
        return;
    }
    left_ -= stepSeconds;
    if (shrinking_) {
        const float t = std::clamp(1.0f - left_ / (kPlan[step_].shrink * timeGrow()), 0.0f, 1.0f);
        now_ = {from_.x + (next_.x - from_.x) * t, from_.z + (next_.z - from_.z) * t,
                from_.radius + (next_.radius - from_.radius) * t};
    }
    if (left_ > 0.0f) {
        return;
    }
    if (!shrinking_) {
        shrinking_ = true;
        from_ = now_;
        left_ = kPlan[step_].shrink * timeGrow();
        return;
    }
    shrinking_ = false;
    now_ = next_;
    ++step_;
    if (!finished()) {
        left_ = kPlan[step_].wait * timeGrow();
        chooseNext();
    }
}

float SafeZone::damage() const {
    return kPlan[std::min(step_, kSteps - 1)].damage;
}

}  // namespace totoyo
