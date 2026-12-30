#include "world/player.h"

#include <algorithm>
#include <cmath>

namespace totoyo {
namespace {

constexpr float kPi = 3.14159265f;
constexpr float kGravity = 18.0f;
constexpr float kStepHeight = 0.42f;
constexpr float kSwordHeight = 48.0f;  // the flying sword comes by itself this far above the ground

float turnTowards(float from, float to, float most) {
    const float difference = std::remainder(to - from, 2.0f * kPi);
    return std::remainder(from + std::clamp(difference, -most, most), 2.0f * kPi);
}

Vec3 towards(Vec3 from, Vec3 to, float most) {
    const Vec3 gap = to - from;
    const float size = length(gap);
    return size <= most ? to : from + gap * (most / size);
}

}  // namespace

Flight Flight::across(float direction, float scale, float aside) {
    const float angle = direction * 2.0f * kPi;
    // A little beside the middle, so every flight sees other places.
    const float beside = (std::sin(direction * 40.0f) * 30.0f + aside * 150.0f) * scale;
    const float kReach = 520.0f * scale;
    Flight flight;
    flight.direction = {std::sin(angle), 0.0f, -std::cos(angle)};
    const Vec3 side{-flight.direction.z, 0.0f, flight.direction.x};
    flight.start = flight.direction * -kReach + side * beside + Vec3{0.0f, kHeight, 0.0f};
    flight.length = kReach * 2.0f;
    flight.scale = scale;
    return flight;
}

bool Flight::overIsland() const {
    const Vec3 at = position();
    return std::hypot(at.x, at.z) < 330.0f * scale;
}

float Player::heightOf(Stance stance) {
    switch (stance) {
        case Stance::kCrouch: return 1.25f;
        case Stance::kProne: return 0.60f;
        default: return 1.80f;
    }
}

float Player::height() const {
    return heightOf(stance_);
}

float Player::heightOverGround(const WorldMap& world) const {
    return position_.y -
           std::max(0.0f, world.floorAt(position_.x, position_.z, kRadius * 0.7f, position_.y + 0.1f));
}

float Player::takeLandingSpeed() {
    const float speed = landingSpeed_;
    landingSpeed_ = 0.0f;
    return speed;
}

float Player::stepDirection() const {
    if (speed() < 0.2f) {
        return 0.0f;
    }
    return std::remainder(std::atan2(velocity_.x, -velocity_.z) - heading_, 2.0f * kPi);
}

void Player::mirror(Vec3 place, Vec3 velocity, float heading, Travel travel, Stance stance, bool sprinting, float stepSeconds) {
    const float way = std::hypot(place.x - position_.x, place.z - position_.z);
    if (travel == Travel::kGround && way < 3.0f) {
        walked_ += way;
    }
    if (travel == Travel::kPlane) {
        const Vec3 far = place - flight_.start;
        flight_.done = far.x * flight_.direction.x + far.z * flight_.direction.z;
    }
    sinceLanding_ = travel == Travel::kGround && travel_ != Travel::kGround ? 0.0f : sinceLanding_ + stepSeconds;
    position_ = place;
    velocity_ = velocity;
    heading_ = heading;
    travel_ = travel;
    stance_ = stance;
    sprinting_ = sprinting;
    slide_ = 0.0f;
    stepSword(stepSeconds);
}

void Player::stepSword(float step) {
    if (travel_ == Travel::kGliding) {
        sinceOpened_ += step;
        sinceFolded_ = 0.0f;
        foldedAt_ = position_;
        foldedHeading_ = heading_;
    } else {
        sinceOpened_ = 0.0f;
        sinceFolded_ += step;
    }
}

void Player::board(const Flight& flight) {
    *this = Player();
    flight_ = flight;
    travel_ = Travel::kPlane;
    position_ = flight.position();
    velocity_ = flight.direction * (Flight::kSpeed * flight.scale);
    heading_ = std::atan2(flight.direction.x, -flight.direction.z);
}

void Player::placeOnGround(const WorldMap& world, float x, float z) {
    *this = Player();
    position_ = {x, world.floorAt(x, z, kRadius * 0.7f, 1000.0f), z};
}

void Player::ride(Vec3 seat, float heading, Vec3 velocity) {
    position_ = seat;
    heading_ = heading;
    velocity_ = velocity;
    travel_ = Travel::kDriving;
    stance_ = Stance::kStand;
    sprinting_ = false;
    slide_ = 0.0f;
}

void Player::leave(const WorldMap& world, Vec3 place) {
    position_ = place;
    velocity_ = {velocity_.x * 0.25f, 0.0f, velocity_.z * 0.25f};
    const float floor = world.floorAt(place.x, place.z, kRadius * 0.7f, place.y + 0.5f);
    travel_ = Travel::kAir;
    if (floor > place.y - 0.3f) {
        position_.y = floor;
        travel_ = Travel::kGround;
    }
    if (position_.y < -kSwimDepth) {
        position_.y = -kSwimDepth;
        travel_ = Travel::kSwimming;
    }
}

void Player::update(const WorldMap& world, const PlayerInput& input, float stepSeconds) {
    // Short steps, so nothing is fast enough to pass through a wall.
    const int steps = std::max(1, static_cast<int>(std::ceil(stepSeconds / 0.0167f - 0.01f)));
    const float step = stepSeconds / static_cast<float>(steps);
    PlayerInput now = input;
    for (int i = 0; i < steps; ++i) {
        sinceLanding_ += step;
        flight_.done = std::min(flight_.done + Flight::kSpeed * flight_.scale * step, flight_.length);
        if (travel_ == Travel::kPlane) {
            position_ = flight_.position();
            const bool entered = flight_.done > flight_.length * 0.5f || flight_.overIsland();
            const bool leaving = flight_.done > flight_.length * 0.5f && !flight_.overIsland();
            if ((now.jump && entered) || leaving) {
                travel_ = Travel::kFalling;
                position_ = position_ + Vec3{0.0f, -9.0f, 0.0f};
            }
        } else if (travel_ == Travel::kDriving) {
            break;
        } else if (travel_ == Travel::kFalling || travel_ == Travel::kGliding) {
            updateAir(world, now, step);
        } else {
            updateFeet(world, now, step);
        }
        now.jump = now.crouch = now.prone = false;
    }
    stepSword(stepSeconds);
}

void Player::updateAir(const WorldMap& world, const PlayerInput& input, float step) {
    const Vec3 forward{std::sin(input.lookYaw), 0.0f, -std::cos(input.lookYaw)};
    const Vec3 right{std::cos(input.lookYaw), 0.0f, std::sin(input.lookYaw)};
    const bool falling = travel_ == Travel::kFalling;
    if (falling && (input.jump || heightOverGround(world) < kSwordHeight)) {
        travel_ = Travel::kGliding;
    }
    // Looking down dives, looking up slows the fall.
    const float dive = std::clamp(-input.lookPitch, -0.6f, 1.2f);
    const float across = falling ? 17.0f : 16.0f;
    const Vec3 wanted = (forward * input.moveY + right * input.moveX) * across +
                        Vec3{0.0f, falling ? -(30.0f + 14.0f * dive) : -(9.0f + 5.0f * dive), 0.0f};
    velocity_ = towards(velocity_, wanted, (falling ? 26.0f : 34.0f) * step);
    heading_ = turnTowards(heading_, input.lookYaw, 3.0f * step);
    position_ = position_ + velocity_ * step;

    // The edge of the map holds the player back.
    const float distance = std::hypot(position_.x, position_.z);
    const float kEdge = world.swimRadius() + 40.0f;
    if (distance > kEdge) {
        position_.x *= kEdge / distance;
        position_.z *= kEdge / distance;
    }
    const Vec3 pushed = world.pushOut(position_, kRadius, heightOf(Stance::kStand), 1.0f);
    position_.x = pushed.x;
    position_.z = pushed.z;
    const float floor = world.floorAt(position_.x, position_.z, kRadius * 0.7f, position_.y + 1.0f);
    if (position_.y <= std::max(floor, -kSwimDepth)) {
        position_.y = std::max(floor, -kSwimDepth);
        travel_ = floor < -kSwimDepth ? Travel::kSwimming : Travel::kGround;
        velocity_ = {velocity_.x * 0.3f, 0.0f, velocity_.z * 0.3f};
        sinceLanding_ = 0.0f;
    }
}

void Player::tryStance(const WorldMap& world, Stance stance) {
    // Getting up needs room above.
    if (heightOf(stance) > height() &&
        world.ceilingAt(position_.x, position_.z, kRadius * 0.9f, position_.y + 0.3f) <
            position_.y + heightOf(stance)) {
        return;
    }
    stance_ = stance;
}

void Player::moveSideways(const WorldMap& world, float step, float stepHeight) {
    const Vec3 before = position_;
    position_.x += velocity_.x * step;
    position_.z += velocity_.z * step;
    const Vec3 pushed = world.pushOut(position_, kRadius, height(), stepHeight);
    position_.x = pushed.x;
    position_.z = pushed.z;

    // Rock faces are too steep to walk up.
    const Vec3 normal = world.groundNormalAt(position_.x, position_.z);
    const float ground = world.groundAt(position_.x, position_.z);
    const Vec3 moved = position_ - before;
    if (normal.y < 0.62f && dot(normal, {moved.x, 0.0f, moved.z}) < 0.0f &&
        ground > position_.y - 0.5f && ground > world.groundAt(before.x, before.z)) {
        position_ = before;
    }
    const float kEdge = world.swimRadius();
    const float distance = std::hypot(position_.x, position_.z);
    if (distance > kEdge) {
        position_.x *= kEdge / distance;
        position_.z *= kEdge / distance;
    }
}

void Player::updateFeet(const WorldMap& world, const PlayerInput& input, float step) {
    if (travel_ == Travel::kGround) {
        if (input.crouch && sprinting_ && speed() > 5.5f) {
            slide_ = kSlideSeconds;
            slideWay_ = normalize({velocity_.x, 0.0f, velocity_.z});
            tryStance(world, Stance::kCrouch);
        } else if (input.crouch) {
            slide_ = 0.0f;
            tryStance(world, stance_ == Stance::kCrouch ? Stance::kStand : Stance::kCrouch);
        } else if (input.prone) {
            slide_ = 0.0f;
            tryStance(world, stance_ == Stance::kProne ? Stance::kStand : Stance::kProne);
        }
    }

    const Vec3 forward{std::sin(input.lookYaw), 0.0f, -std::cos(input.lookYaw)};
    const Vec3 right{std::cos(input.lookYaw), 0.0f, std::sin(input.lookYaw)};
    Vec3 wish = forward * input.moveY + right * input.moveX;
    const float push = std::min(length(wish), 1.0f);
    wish = push > 0.05f ? normalize(wish) : Vec3{};

    // Sprinting works forwards only, and stands the player up.
    sprinting_ = input.sprint && push > 0.6f && input.moveY > 0.4f && travel_ != Travel::kSwimming;
    if (sprinting_ && slide_ <= 0.0f && travel_ == Travel::kGround && stance_ != Stance::kStand) {
        tryStance(world, Stance::kStand);
    }
    sprinting_ = sprinting_ && stance_ == Stance::kStand;
    float top = sprinting_ ? kSprintSpeed : 1.7f + (kRunSpeed - 1.7f) * push;
    if (travel_ == Travel::kSwimming) {
        top = 3.7f;
    } else if (stance_ == Stance::kCrouch) {
        top = 3.5f;
    } else if (stance_ == Stance::kProne) {
        top = 1.8f;
    }
    Vec3 wanted = push > 0.05f ? wish * (top * input.slow) : Vec3{};
    slide_ = travel_ == Travel::kGround && stance_ == Stance::kCrouch ? std::max(0.0f, slide_ - step) : 0.0f;
    if (slide_ > 0.0f) {
        // Fast at first, then the ground slows it down. The stick bends the way a little.
        const float t = slide_ / kSlideSeconds;
        slideWay_ = normalize(slideWay_ + wish * (1.4f * step), slideWay_);
        wanted = slideWay_ * (4.2f + 7.6f * t);
        sprinting_ = false;
    }
    const Vec3 flat = towards({velocity_.x, 0.0f, velocity_.z}, wanted,
                              (travel_ == Travel::kAir ? 13.0f : 62.0f) * step);
    velocity_ = {flat.x, velocity_.y, flat.z};
    if (input.face) {
        heading_ = turnTowards(heading_, input.lookYaw, 22.0f * step);
    } else if (slide_ > 0.0f) {
        heading_ = turnTowards(heading_, std::atan2(slideWay_.x, -slideWay_.z), 14.0f * step);
    } else if (push > 0.05f) {
        heading_ = turnTowards(heading_, std::atan2(wish.x, -wish.z),
                               (stance_ == Stance::kProne ? 5.0f : 18.0f) * step);
    }

    const Vec3 before = position_;
    if (travel_ == Travel::kSwimming) {
        velocity_.y = 0.0f;
        position_.y = -kSwimDepth;
        moveSideways(world, step, 1.6f);  // high enough to climb onto the pier and the beach
        const float floor =
            world.floorAt(position_.x, position_.z, kRadius * 0.7f, position_.y + 1.6f);
        if (floor > -kSwimDepth + 0.1f && (floor < 0.4f || push > 0.05f)) {
            position_.y = floor;
            travel_ = Travel::kGround;
        }
    } else if (travel_ == Travel::kGround) {
        moveSideways(world, step, kStepHeight);
        const float floor =
            world.floorAt(position_.x, position_.z, kRadius * 0.7f, position_.y + kStepHeight);
        if (input.jump) {
            if (stance_ != Stance::kStand) {
                tryStance(world, Stance::kStand);
            } else {
                velocity_.y = kJumpSpeed;
                travel_ = Travel::kAir;
            }
        } else if (floor < position_.y - 0.5f) {
            velocity_.y = 0.0f;
            travel_ = Travel::kAir;
        }
        if (travel_ == Travel::kGround) {
            position_.y = floor;
            velocity_.y = 0.0f;
        }
    }
    if (travel_ == Travel::kAir) {
        velocity_.y = std::max(velocity_.y - kGravity * step, -45.0f);
        position_.y += velocity_.y * step;
        moveSideways(world, step, 0.25f);
        const float ceiling =
            world.ceilingAt(position_.x, position_.z, kRadius * 0.7f, before.y + height() - 0.05f);
        if (position_.y + height() > ceiling) {
            position_.y = ceiling - height();
            velocity_.y = std::min(velocity_.y, 0.0f);
        }
        const float floor =
            world.floorAt(position_.x, position_.z, kRadius * 0.7f, before.y + 0.25f);
        if (velocity_.y <= 0.0f && position_.y <= floor) {
            position_.y = floor;
            landingSpeed_ = -velocity_.y;
            velocity_.y = 0.0f;
            travel_ = Travel::kGround;
            sinceLanding_ = 0.0f;
        } else {
            // A fast jump up a steep hill slides over the ground, never through it.
            position_.y = std::max(position_.y, world.groundAt(position_.x, position_.z));
        }
    }
    if (position_.y < -kSwimDepth && travel_ != Travel::kSwimming) {
        position_.y = -kSwimDepth;
        velocity_.y = 0.0f;
        travel_ = Travel::kSwimming;
        stance_ = Stance::kStand;
    }
    walked_ += std::hypot(position_.x - before.x, position_.z - before.z);
}

}  // namespace totoyo
