#include "world/vehicle.h"

#include <algorithm>
#include <cmath>

namespace totoyo {
namespace {

constexpr float kPi = 3.14159265f;
constexpr float kGravity = 16.0f;
constexpr float kStep = 0.50f;       // legs climb over anything lower than this
constexpr float kFloats = 0.62f;     // so deep it lies in the water while it swims

float ease(float rate, float dt) {
    return 1.0f - std::exp(-rate * dt);
}

float towards(float from, float to, float most) {
    return from + std::clamp(to - from, -most, most);
}

}  // namespace

const Vehicle::Data& Vehicle::dataOf(Kind kind) {
    static constexpr Data kAll[] = {
        {"Turtle", 24.0f, 11.0f, 1.00f, 1.80f, 1.25f, 0.30f, 1.05f, 0.24f, {0.0f, 1.70f, -0.06f}},
        {"Mekong Boat", 17.0f, 7.0f, 0.78f, 3.55f, 0.55f, 0.30f, 2.60f, 0.0f, {0.0f, 0.62f, -2.05f}},
    };
    return kAll[static_cast<int>(kind)];
}

Vec3 Vehicle::forward() const {
    return {std::sin(heading_), 0.0f, -std::cos(heading_)};
}

float Vehicle::speed() const {
    return dot(velocity_, forward());
}

float Vehicle::hurry() const {
    return std::min(1.0f, std::hypot(velocity_.x, velocity_.z) / data().topSpeed);
}

Mat4 Vehicle::sway() const {
    if (kind_ == Kind::kBoat) {
        return Mat4::identity();
    }
    // Two times three legs carry it, so the back rises twice in one circle. In a run it also rocks.
    const float go = std::min(1.0f, hurry() * 5.0f);
    const float run = hurry();
    const float calm = 0.012f * std::sin(wave_ * 1.5f);
    return Mat4::translation({0.018f * go * std::sin(gait_), calm + go * (0.018f + 0.062f * run) * std::cos(2.0f * gait_ + 0.6f), 0.0f}) *
           Mat4::rotationX(-0.010f * go - 0.035f * run + (0.012f + 0.034f * run) * go * std::sin(2.0f * gait_)) * Mat4::rotationZ(0.026f * go * std::sin(gait_ + 0.4f)) * Mat4::rotationY(0.022f * go * std::sin(gait_ + 1.2f));
}

float Vehicle::takeBump() {
    const float bump = bump_;
    bump_ = 0.0f;
    return bump;
}

void Vehicle::update(const WorldMap& world, const DriveInput& input, bool driven, float stepSeconds,
                     std::vector<Vehicle>& all) {
    wave_ += stepSeconds;
    if (kind_ == Kind::kBoat) {
        if (!driven && std::hypot(velocity_.x, velocity_.z) < 0.05f) {
            // Only the waves move it.
            velocity_ = {};
            position_.y = 0.035f * std::sin(wave_ * 1.5f + position_.x);
            pitch_ = 0.012f * std::sin(wave_ * 1.1f + position_.z);
            roll_ = 0.030f * std::sin(wave_ * 1.7f + position_.x);
            return;
        }
    }
    // Parked ones cost nothing.
    if (!driven && settled_ && !moving()) {
        return;
    }
    const int steps = std::max(1, static_cast<int>(std::ceil(stepSeconds / 0.0125f - 0.01f)));
    for (int i = 0; i < steps; ++i) {
        step(world, input, driven, stepSeconds / static_cast<float>(steps), all);
    }
}

void Vehicle::mirror(const WorldMap& world, Vec3 place, float heading, float speed, float steer, float stepSeconds) {
    const Vec3 gap = place - position_;
    if (std::hypot(gap.x, gap.z) > 7.0f || std::fabs(gap.y) > 4.0f) {
        position_ = place;
        heading_ = heading;
    }
    heading_ = std::remainder(heading_ + std::remainder(heading - heading_, 2.0f * kPi) * ease(12.0f, stepSeconds), 2.0f * kPi);
    const float up = velocity_.y;
    velocity_ = forward() * speed;
    velocity_.y = onGround_ ? 0.0f : up;
    std::vector<Vehicle> nobody;
    DriveInput input;
    input.steer = steer;
    settled_ = false;
    wave_ += stepSeconds;
    step(world, input, true, std::min(stepSeconds, 0.05f), nobody);
    position_.x += (place.x - position_.x) * ease(9.0f, stepSeconds);
    position_.z += (place.z - position_.z) * ease(9.0f, stepSeconds);
    bump_ = 0.0f;
}

void Vehicle::step(const WorldMap& world, const DriveInput& input, bool driven, float dt, std::vector<Vehicle>& all) {
    if (kind_ == Kind::kBoat) {
        stepBoat(world, input, driven, dt, all);
        return;
    }
    const Data& d = data();
    const float depth = world.floorAt(position_.x, position_.z, 0.3f, position_.y + 0.5f) < 0.0f
                            ? world.waterDepthAt(position_.x, position_.z) : 0.0f;
    const float top = d.topSpeed * (depth > 0.60f ? 0.36f : depth > 0.25f ? 0.60f : 1.0f);
    const float gas = driven ? std::clamp(input.gas, -1.0f, 1.0f) : 0.0f;
    steer_ += ((driven ? std::clamp(input.steer, -1.0f, 1.0f) : 0.0f) - steer_) * ease(9.0f, dt);

    if (onGround_) {
        const Vec3 ahead = forward();
        const Vec3 right{-ahead.z, 0.0f, ahead.x};
        float along = dot(velocity_, ahead);
        float across = dot(velocity_, right);
        if (gas > 0.02f && along > -0.5f) {
            along += d.push * gas * std::max(0.0f, 1.0f - along / top) * dt;
        } else if (gas < -0.02f && along < 0.5f) {
            along += d.push * 0.6f * gas * std::max(0.0f, 1.0f + along / 6.5f) * dt;
        } else if (std::fabs(gas) > 0.02f) {
            along = towards(along, 0.0f, 24.0f * std::fabs(gas) * dt);
        }
        // Rolling and air slow it down. Nobody inside: it stops soon.
        const float drag = (gas == 0.0f ? (driven ? 1.8f : 6.0f) : 0.2f) + (std::fabs(along) > top ? 12.0f : 0.0f);
        along = towards(along, 0.0f, drag * dt);
        // Hills pull, but not on a parked one.
        if (driven || std::fabs(along) > 1.0f) {
            along -= std::sin(pitch_) * kGravity * 0.55f * dt * (std::fabs(gas) > 0.02f || std::fabs(along) > 0.4f ? 1.0f : 0.0f);
        }
        const bool slide = input.brake && driven;
        if (slide) {
            along = towards(along, 0.0f, 13.0f * dt);
        }
        across *= 1.0f - ease(slide ? 1.8f : 9.0f, dt);
        velocity_ = ahead * along + right * across;
        // Fast driving needs wider curves.
        const float bend = d.sharpest / (1.0f + along * along / 130.0f) * (slide ? 1.7f : 1.0f);
        const float turn = steer_ * bend * along;
        heading_ = std::remainder(heading_ + turn * dt, 2.0f * kPi);
        // The feet turn the way with the body.
        const Vec3 now = forward();
        const float keep = slide ? 0.55f : 1.0f;
        velocity_ = velocity_ * (1.0f - keep) + (now * along + Vec3{-now.z, 0.0f, now.x} * across) * keep;
        const float lean = std::clamp(turn * along * 0.012f, -0.13f, 0.13f);
        lean_ += (lean - lean_) * ease(7.0f, dt);
        gait_ = std::remainder(gait_ + along * dt / (d.step * (1.0f + std::fabs(along) / 7.5f)), 2.0f * kPi);
    }

    const Vec3 before = position_;
    position_.x += velocity_.x * dt;
    position_.z += velocity_.z * dt;
    const bool touched = collide(world, all);
    // Rock faces stop it. Deep water does not: it swims.
    const Vec3 normal = world.groundNormalAt(position_.x, position_.z);
    const Vec3 moved = position_ - before;
    const float ground = world.groundAt(position_.x, position_.z);
    const bool cliff = normal.y < 0.70f && dot(normal, moved) < 0.0f && ground > position_.y - 0.5f;
    const bool edge = std::hypot(position_.x, position_.z) > world.swimRadius();
    if (cliff || edge) {
        bump_ = std::max(bump_, length(velocity_) * 0.7f);
        position_.x = before.x;
        position_.z = before.z;
        velocity_ = velocity_ * -0.12f;
    }

    // Height and slope under the feet.
    const Vec3 ahead = forward();
    const Vec3 right{-ahead.z, 0.0f, ahead.x};
    const float half = d.halfWidth * 0.80f;
    const float swims = -kFloats + 0.03f * std::sin(wave_ * 1.6f);
    const auto under = [&](float z, float x) {
        const Vec3 p = position_ + ahead * z + right * x;
        return std::max(swims, world.floorAt(p.x, p.z, 0.12f, position_.y + kStep + 0.15f));
    };
    const float fl = under(d.axle, -half);
    const float fr = under(d.axle, half);
    const float bl = under(-d.axle, -half);
    const float br = under(-d.axle, half);
    const float height = (fl + fr + bl + br) * 0.25f;
    if (onGround_) {
        const float rise = height - position_.y;
        if (rise < -0.20f - 0.03f * length(velocity_)) {
            onGround_ = false;
            velocity_.y = std::clamp(climb_, 0.0f, 7.0f);
        } else {
            position_.y += rise * ease(24.0f, dt);
            climb_ += (std::sin(pitch_) * speed() - climb_) * ease(12.0f, dt);
        }
    }
    if (!onGround_) {
        velocity_.y -= kGravity * dt;
        position_.y += velocity_.y * dt;
        if (position_.y <= height) {
            position_.y = height;
            bump_ = std::max(bump_, (-velocity_.y - 5.0f) * 0.8f);
            velocity_.y = 0.0f;
            onGround_ = true;
            climb_ = 0.0f;
        }
    }
    const float limit = 0.75f;
    const float pitch = std::clamp(std::atan2((fl + fr - bl - br) * 0.5f, 2.0f * d.axle), -limit, limit);
    const float roll = std::clamp(std::atan2((fl + bl - fr - br) * 0.5f, 2.0f * half), -limit, limit);
    const float follow = onGround_ ? ease(14.0f, dt) : ease(1.2f, dt);
    pitch_ += (pitch - pitch_) * follow;
    roll_ += (roll - roll_) * follow;
    settled_ = onGround_ && !touched && std::fabs(pitch - pitch_) < 0.01f && std::fabs(roll - roll_) < 0.01f &&
               std::fabs(height - position_.y) < 0.02f && std::fabs(lean_) < 0.01f;
    if (!driven && onGround_ && length(velocity_) < 0.25f) {
        velocity_ = {};
        lean_ *= 1.0f - ease(6.0f, dt);
    }
}

// A long wooden boat with its engine at the back. It slides sideways in curves, and stops at the banks.
void Vehicle::stepBoat(const WorldMap& world, const DriveInput& input, bool driven, float dt, std::vector<Vehicle>& all) {
    const Data& d = data();
    const float gas = driven ? std::clamp(input.gas, -1.0f, 1.0f) : 0.0f;
    steer_ += ((driven ? std::clamp(input.steer, -1.0f, 1.0f) : 0.0f) - steer_) * ease(6.0f, dt);
    const Vec3 ahead = forward();
    const Vec3 right{-ahead.z, 0.0f, ahead.x};
    float along = dot(velocity_, ahead);
    float across = dot(velocity_, right);
    if (gas > 0.02f) {
        along += d.push * gas * std::max(0.0f, 1.0f - along / d.topSpeed) * dt;
    } else if (gas < -0.02f) {
        along += d.push * 0.8f * gas * std::max(0.0f, 1.0f + along / 5.0f) * dt;
    }
    // Water slows it down softly.
    along -= along * (input.brake && driven ? 1.6f : gas == 0.0f ? 0.55f : 0.04f) * dt;
    across *= 1.0f - ease(1.9f, dt);
    velocity_ = ahead * along + right * across;
    const float before = heading_;
    // The screw pushes the back to the side, so it also turns slowly from standing.
    const float push = std::clamp(std::fabs(along) / 6.0f, std::fabs(gas) > 0.1f ? 0.35f : 0.0f, 1.0f);
    const float turn = steer_ * 0.95f * push * (along < -0.4f ? -1.0f : 1.0f);
    heading_ = std::remainder(heading_ + turn * dt, 2.0f * kPi);
    const Vec3 from = position_;
    position_.x += velocity_.x * dt;
    position_.z += velocity_.z * dt;
    collide(world, all);
    // It needs some water below. The bank pushes it back to the deep and turns it along the shore.
    constexpr float kDraft = 0.50f;
    for (const float at : {d.halfLength * 0.92f, 0.0f, -d.halfLength * 0.85f}) {
        const Vec3 now = position_ + forward() * at;
        const float depth = world.waterDepthAt(now.x, now.z);
        if (depth >= kDraft) {
            continue;
        }
        const Vec3 slope = world.groundNormalAt(now.x, now.z);
        const Vec3 out = normalize({slope.x, 0.0f, slope.z}, forward() * (at > 0.0f ? -1.0f : 1.0f));
        const float into = -dot(velocity_, out);
        if (into > 0.0f) {
            bump_ = std::max(bump_, into * 0.6f);
            velocity_ = velocity_ + out * (into * 1.15f);
        }
        const float back = std::min(kDraft - depth, 0.6f) * 5.0f * dt;
        position_ = position_ + Vec3{out.x * back, 0.0f, out.z * back};
        const Vec3 bow = forward();
        const float side = out.z * bow.x - out.x * bow.z;
        heading_ = std::remainder(heading_ + std::clamp(side * at * 0.30f, -0.8f, 0.8f) * dt, 2.0f * kPi);
    }
    if (world.waterDepthAt(position_.x, position_.z) < 0.15f && world.waterDepthAt(from.x, from.z) > world.waterDepthAt(position_.x, position_.z)) {
        position_.x = from.x;
        position_.z = from.z;
        heading_ = before;
        velocity_ = velocity_ * -0.2f;
    }
    if (std::hypot(position_.x, position_.z) > world.swimRadius() + 25.0f) {
        position_.x = from.x;
        position_.z = from.z;
        velocity_ = velocity_ * -0.2f;
    }
    const float fast = std::clamp(along / d.topSpeed, -0.3f, 1.0f);
    position_.y = 0.035f * std::sin(wave_ * 1.5f + position_.x * 0.2f) + 0.10f * std::max(0.0f, fast);
    pitch_ += (0.075f * fast + 0.012f * std::sin(wave_ * 3.1f) * (1.0f + fast) - pitch_) * ease(4.0f, dt);
    roll_ += (-turn * along * 0.016f + 0.030f * std::sin(wave_ * 1.7f) - roll_) * ease(5.0f, dt);
    gait_ = std::remainder(gait_ + (std::fabs(gas) > 0.02f ? 34.0f : 9.0f) * dt, 2.0f * kPi);
    onGround_ = true;
    settled_ = false;
}

bool Vehicle::collide(const WorldMap& world, std::vector<Vehicle>& all) {
    const Data& d = data();
    const float radius = d.halfWidth * (kind_ == Kind::kTurtle ? 1.0f : 1.15f);
    const float reach = d.halfLength - radius;
    bool touched = false;
    const auto shove = [&](Vec3 push, float offset, float bounce) {
        const float size = std::hypot(push.x, push.z);
        if (size < 1e-4f) {
            return;
        }
        touched = true;
        position_.x += push.x;
        position_.z += push.z;
        const Vec3 normal{push.x / size, 0.0f, push.z / size};
        const float into = dot(velocity_, normal);
        if (into < 0.0f) {
            bump_ = std::max(bump_, -into);
            velocity_ = velocity_ - normal * (into * bounce);
        }
        // A touch at the front or back turns it along the wall.
        const Vec3 ahead = forward();
        const float side = push.z * ahead.x - push.x * ahead.z;
        heading_ += std::clamp(side * offset * 0.35f, -0.03f, 0.03f);
    };
    for (const float offset : {reach, 0.0f, -reach}) {
        const Vec3 at = position_ + forward() * offset;
        const Vec3 free = world.pushOut(at, radius, 1.25f, kStep);
        shove(free - at, offset, 1.15f);
        for (Vehicle& other : all) {
            if (&other == this || length(other.position_ - position_) > 6.0f) {
                continue;
            }
            const Data& o = other.data();
            const float otherRadius = o.halfWidth;
            for (const float far : {o.halfLength - otherRadius, 0.0f, otherRadius - o.halfLength}) {
                const Vec3 here = position_ + forward() * offset;
                Vec3 gap = here - (other.position_ + other.forward() * far);
                gap.y = 0.0f;
                const float inside = radius + otherRadius - length(gap);
                if (inside > 0.0f) {
                    const Vec3 way = normalize(gap, {1.0f, 0.0f, 0.0f});
                    const float into = -dot(velocity_, way);
                    if (into > 0.5f) {
                        // It never gets faster than what pushes it.
                        other.velocity_ = other.velocity_ - way * std::max(0.0f, into * 0.55f + dot(other.velocity_, way));
                        other.settled_ = false;
                    }
                    shove(way * inside, offset, 0.8f);
                }
            }
        }
    }
    return touched;
}

Mat4 Vehicle::matrix() const {
    // Leaning turns around the place where the feet touch the ground.
    return Mat4::translation(position_) * Mat4::rotationY(kPi - heading_) * Mat4::rotationX(-pitch_) *
           Mat4::rotationZ(roll_ + lean_);
}

Vec3 Vehicle::pushOut(Vec3 feet, float radius, float height) const {
    const Data& d = data();
    if (feet.y > position_.y + d.side + 0.4f || feet.y + height < position_.y) {
        return feet;
    }
    const Vec3 ahead = forward();
    const Vec3 right{-ahead.z, 0.0f, ahead.x};
    const Vec3 gap = feet - position_;
    const float x = dot(gap, right);
    const float z = dot(gap, ahead);
    const float overX = d.halfWidth + radius - std::fabs(x);
    const float overZ = d.halfLength + radius - std::fabs(z);
    if (overX <= 0.0f || overZ <= 0.0f) {
        return feet;
    }
    return overX < overZ ? feet + right * (x < 0.0f ? -overX : overX) : feet + ahead * (z < 0.0f ? -overZ : overZ);
}

bool Vehicle::touches(Vec3 feet, float height, float extra) const {
    const Vec3 free = pushOut(feet, extra, height);
    return free.x != feet.x || free.z != feet.z;
}

}  // namespace totoyo
