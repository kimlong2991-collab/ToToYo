#pragma once

#include <vector>

#include "core/mat4.h"
#include "core/vec3.h"
#include "world/world_map.h"

namespace totoyo {

struct DriveInput {
    float gas = 0.0f;    // -1 back to 1 forward
    float steer = 0.0f;  // -1 left to 1 right
    bool brake = false;  // hand brake, also for sliding around a corner
};

// A giant turtle or a boat that can be ridden. It knows nothing about players.
class Vehicle {
public:
    enum class Kind { kTurtle, kBoat };
    struct Data {
        const char* name;
        float topSpeed;       // meters per second
        float push;           // acceleration
        float halfWidth, halfLength;
        float side;           // height of the part that stops bullets
        float step;           // meters for each radian of the walk
        float axle;           // from the middle to the front and back feet
        float sharpest;       // turn per meter at walking speed
        Vec3 seat;            // hips of the driver: x to the left, y up, z to the front
    };
    static const Data& dataOf(Kind kind);

    Vehicle(Kind kind, int paint, Vec3 place, float heading)
        : kind_(kind), paint_(paint), position_(place), heading_(heading) {}

    // driven: somebody sits in it. Others are pushed when touched.
    void update(const WorldMap& world, const DriveInput& input, bool driven, float stepSeconds,
                std::vector<Vehicle>& all);

    // Follows what the phone of the driver says.
    void mirror(const WorldMap& world, Vec3 place, float heading, float speed, float steer, float stepSeconds);

    Kind kind() const { return kind_; }
    const Data& data() const { return dataOf(kind_); }
    int paint() const { return paint_; }
    Vec3 position() const { return position_; }  // on the ground, in the middle
    Vec3 velocity() const { return velocity_; }
    float heading() const { return heading_; }   // 0 north, growing to the east, like Player
    // Forwards is positive.
    float speed() const;
    float steer() const { return steer_; }
    // Where the legs are in their circle, or how far the screw of a boat has turned.
    float gait() const { return gait_; }
    // 0 standing, 1 as fast as it can.
    float hurry() const;
    // How the back of a turtle moves with its steps, seen from matrix(). The rider and the drawing use it.
    Mat4 sway() const;
    bool moving() const { return !onGround_ || length(velocity_) > 0.05f; }
    bool onGround() const { return onGround_; }
    // Speed of the last bump. Reading it sets it back to 0.
    float takeBump();

    // From the model, which looks along +z, to the world.
    Mat4 matrix() const;
    // Moves a standing cylinder out of the vehicle.
    Vec3 pushOut(Vec3 feet, float radius, float height) const;
    // True if the cylinder touches it, with some extra room.
    bool touches(Vec3 feet, float height, float extra) const;

private:
    void stepBoat(const WorldMap& world, const DriveInput& input, bool driven, float dt, std::vector<Vehicle>& all);
    void step(const WorldMap& world, const DriveInput& input, bool driven, float dt, std::vector<Vehicle>& all);
    bool collide(const WorldMap& world, std::vector<Vehicle>& all);
    Vec3 forward() const;

    Kind kind_;
    int paint_;
    Vec3 position_;
    Vec3 velocity_;
    float heading_;
    float steer_ = 0.0f;
    float gait_ = 0.0f;
    float pitch_ = 0.0f;
    float roll_ = 0.0f;
    float lean_ = 0.0f;
    float climb_ = 0.0f;  // upward speed of the ground below, for jumps over hills
    float bump_ = 0.0f;
    float wave_ = 0.0f;   // time of the waves below it
    bool onGround_ = true;
    bool settled_ = false;
};

}  // namespace totoyo
