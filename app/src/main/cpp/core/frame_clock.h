#pragma once

#include <cstdint>

namespace totoyo {

// Turns timestamps into a safe per-frame time step.
class FrameClock {
public:
    // Longest step one frame may simulate. Keeps the game from jumping after a stall.
    static constexpr float kMaxStepSeconds = 0.1f;

    // Returns seconds since the previous call, from 0 to kMaxStepSeconds.
    // The first call after construction or reset() returns 0.
    float tick(int64_t nowNanos);

    // Call when the game resumes, so time spent in the background is ignored.
    void reset();

private:
    int64_t lastNanos_ = 0;
    bool started_ = false;
};

}  // namespace totoyo
