#pragma once

#include <cmath>

#include "core/vec3.h"
#include "world/world_map.h"

namespace totoyo {

struct PlayerInput {
    // Stick: x to the right, y forward, each from -1 to 1, seen from the camera.
    float moveX = 0.0f;
    float moveY = 0.0f;
    float lookYaw = 0.0f;    // where the camera looks: 0 north, growing to the east
    float lookPitch = 0.0f;  // up is positive
    bool sprint = false;
    bool jump = false;    // also leaves the ship and calls the flying sword
    bool crouch = false;  // changes between crouching and standing
    bool prone = false;   // changes between lying and standing
    bool face = false;    // the body looks where the camera looks, for shooting
    float slow = 1.0f;    // part of the normal speed, for aiming and healing
};

enum class Travel { kPlane, kFalling, kGliding, kGround, kAir, kSwimming, kDriving };
enum class Stance { kStand, kCrouch, kProne };

// The sailing ship that crosses the island once.
struct Flight {
    Vec3 start;
    Vec3 direction;  // length 1, level
    float length = 0.0f;
    float done = 0.0f;
    float scale = 1.0f;

    static constexpr float kHeight = 300.0f;
    static constexpr float kSpeed = 42.0f;
    // direction picks one of the ways across the island, from 0 to 1.
    // aside: how far it passes beside the middle, from -1 to 1.
    static Flight across(float direction, float scale = 1.0f, float aside = 0.0f);
    Vec3 position() const { return start + direction * done; }
    bool overIsland() const;
};

// Moves the player: sky ship, free fall, flying sword, walking, jumping and swimming.
class Player {
public:
    void board(const Flight& flight);
    void placeOnGround(const WorldMap& world, float x, float z);
    // Sits in a vehicle, which then says where the player is.
    void ride(Vec3 seat, float heading, Vec3 velocity);
    void leave(const WorldMap& world, Vec3 place);
    // Moves the player sideways, out of something that is not part of the world.
    void pushTo(Vec3 place) { position_.x = place.x; position_.z = place.z; }
    void update(const WorldMap& world, const PlayerInput& input, float stepSeconds);
    // Shows somebody who is moved by another phone.
    void mirror(Vec3 place, Vec3 velocity, float heading, Travel travel, Stance stance, bool sprinting, float stepSeconds);
    // The ship is this many seconds on its way already.
    void flyAhead(float seconds) { flight_.done += seconds * Flight::kSpeed * flight_.scale; position_ = flight_.position(); }

    Vec3 position() const { return position_; }  // at the feet
    Vec3 velocity() const { return velocity_; }
    // Seconds since the flying sword came, and since it left after the landing (large: long ago).
    float sinceOpened() const { return sinceOpened_; }
    float sinceFolded() const { return sinceFolded_; }
    Vec3 foldedAt() const { return foldedAt_; }
    float foldedHeading() const { return foldedHeading_; }
    float heading() const { return heading_; }   // where the body faces, like lookYaw
    Travel travel() const { return travel_; }
    Stance stance() const { return stance_; }
    float speed() const { return std::hypot(velocity_.x, velocity_.z); }
    // Meters walked or crawled, so the legs match the ground.
    float walked() const { return walked_; }
    float height() const;
    float heightOverGround(const WorldMap& world) const;
    const Flight& flight() const { return flight_; }
    // Crouching during a sprint slides on. 1 at the start, 0 when it is over.
    float sliding() const { return slide_ / kSlideSeconds; }
    bool sprinting() const { return sprinting_; }
    // Seconds since the feet touched the ground after a jump or landing.
    float sinceLanding() const { return sinceLanding_; }
    // Speed of the last landing in meters per second. Reading it sets it back to 0.
    float takeLandingSpeed();
    // Direction of the steps, seen from where the body looks. 0 is forwards.
    float stepDirection() const;

    static constexpr float kRadius = 0.36f;
    static constexpr float kRunSpeed = 6.7f;
    static constexpr float kSprintSpeed = 10.2f;
    static constexpr float kJumpSpeed = 6.7f;
    static constexpr float kSwimDepth = 1.25f;
    static constexpr float kSlideSeconds = 0.75f;

private:
    void updateAir(const WorldMap& world, const PlayerInput& input, float step);
    void updateFeet(const WorldMap& world, const PlayerInput& input, float step);
    void moveSideways(const WorldMap& world, float step, float stepHeight);
    void tryStance(const WorldMap& world, Stance stance);
    static float heightOf(Stance stance);

    Flight flight_;
    Vec3 position_;
    Vec3 velocity_;
    float heading_ = 0.0f;
    float walked_ = 0.0f;
    float sinceLanding_ = 10.0f;
    float landingSpeed_ = 0.0f;
    void stepSword(float step);

    Travel travel_ = Travel::kGround;
    float sinceOpened_ = 0.0f;
    float sinceFolded_ = 1.0e6f;
    Vec3 foldedAt_;
    float foldedHeading_ = 0.0f;
    Stance stance_ = Stance::kStand;
    bool sprinting_ = false;
    float slide_ = 0.0f;
    Vec3 slideWay_;
};

}  // namespace totoyo
