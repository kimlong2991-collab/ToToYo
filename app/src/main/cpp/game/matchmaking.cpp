#include "game/matchmaking.h"

#include <algorithm>

namespace totoyo {

void Matchmaking::start(uint32_t seed) {
    searching_ = true;
    found_ = 1;
    waited_ = 0.0f;
    nextGroup_ = 0.8f;
    state_ = seed | 1u;
}

uint32_t Matchmaking::random() {
    state_ ^= state_ << 13;
    state_ ^= state_ >> 17;
    state_ ^= state_ << 5;
    return state_;
}

bool Matchmaking::update(float stepSeconds) {
    if (!searching_) {
        return false;
    }
    waited_ += stepSeconds;
    nextGroup_ -= stepSeconds;
    if (nextGroup_ > 0.0f) {
        return false;
    }
    found_ = std::min(found_ + 1 + static_cast<int>(random() % 5), kPlayers);
    nextGroup_ = 0.25f + static_cast<float>(random() % 50) * 0.01f;
    if (found_ < kPlayers) {
        return false;
    }
    searching_ = false;
    return true;
}

}  // namespace totoyo
