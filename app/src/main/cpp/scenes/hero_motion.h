#pragma once

#include "scenes/hero.h"
#include "world/player.h"

namespace totoyo {

// Chooses the hero's pose from what the player does, with soft changes in between.
class HeroMotion {
public:
    void reset() { *this = HeroMotion(); }
    const HeroPose& update(const Player& player, float stepSeconds);

private:
    HeroPose pose_;
    HeroPose from_;
    int state_ = -1;
    float sinceChange_ = 1.0f;
    float seconds_ = 0.0f;
};

}  // namespace totoyo
