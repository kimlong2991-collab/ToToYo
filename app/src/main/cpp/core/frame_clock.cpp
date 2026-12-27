#include "core/frame_clock.h"

#include <algorithm>

namespace totoyo {

float FrameClock::tick(int64_t nowNanos) {
    if (!started_) {
        started_ = true;
        lastNanos_ = nowNanos;
        return 0.0f;
    }
    const double elapsed = static_cast<double>(nowNanos - lastNanos_) * 1e-9;
    lastNanos_ = nowNanos;
    return static_cast<float>(std::clamp(elapsed, 0.0, static_cast<double>(kMaxStepSeconds)));
}

void FrameClock::reset() {
    started_ = false;
}

}  // namespace totoyo
