#pragma once

#include <cmath>
#include <cstdint>

#include "world/world_map.h"

namespace totoyo {

struct Circle {
    float x = 0.0f;
    float z = 0.0f;
    float radius = 0.0f;

    // How far a place is outside. 0 or less is inside.
    float outside(Vec3 place) const { return std::hypot(place.x - x, place.z - z) - radius; }
};

// The area that is safe. It gets smaller step by step, always to a circle inside the last one.
class SafeZone {
public:
    void start(const WorldMap& world, uint32_t seed);
    void update(float stepSeconds);

    const Circle& now() const { return now_; }
    const Circle& next() const { return next_; }
    bool shrinking() const { return shrinking_; }
    float secondsLeft() const { return left_; }  // until it starts or stops to shrink
    bool finished() const { return step_ >= kSteps; }
    int step() const { return step_; }
    // Health lost per second outside.
    float damage() const;

    static constexpr int kSteps = 7;

private:
    void chooseNext();
    float grow() const;
    float timeGrow() const;
    float random();

    const WorldMap* world_ = nullptr;
    Circle from_;
    Circle now_;
    Circle next_;
    float left_ = 0.0f;
    int step_ = 0;
    bool shrinking_ = false;
    uint32_t state_ = 1;
};

}  // namespace totoyo
