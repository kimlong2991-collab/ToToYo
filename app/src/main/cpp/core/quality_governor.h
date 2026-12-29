#pragma once

#include <algorithm>

namespace totoyo {

// Finds the best graphics a phone can draw smoothly. It watches how long frames take and
// changes the sharpness first, then the level of detail.
class QualityGovernor {
public:
    // 0 low, 1 medium, 2 high.
    int level() const { return level_; }
    // Part of the full picture size, 0.55 to 1.
    float scale() const { return scale_; }

    // frameSeconds is the real time since the last frame, targetSeconds what the player wants.
    // Returns true when something changed.
    bool update(float frameSeconds, float targetSeconds) {
        if (frameSeconds <= 0.0f || frameSeconds > 0.4f) {
            return false;  // the app was paused or something loaded
        }
        settle_ = std::max(0.0f, settle_ - frameSeconds);
        sinceRaise_ += frameSeconds;
        if (settle_ > 0.0f) {
            return false;
        }
        time_ += frameSeconds;
        ++frames_;
        const float average = time_ / static_cast<float>(frames_);
        // A heavy place, such as the door of a house, is answered at once.
        const bool heavy = frames_ >= 5 && time_ >= 0.25f && average > targetSeconds * 1.6f;
        if (time_ < 0.75f && !heavy) {
            return false;
        }
        time_ = 0.0f;
        frames_ = 0;
        if (average > targetSeconds * 1.12f) {
            good_ = 0.0f;
            if (++slow_ < 2 && average < targetSeconds * 1.6f) {
                return false;  // one slow moment is not enough
            }
            slow_ = 0;
            if (sinceRaise_ < 9.0f) {
                // The last step up was too much. Wait longer before the next try.
                patience_ = std::min(240.0f, patience_ * 2.5f);
            }
            return lower(average / targetSeconds);
        }
        slow_ = 0;
        good_ += 0.75f;
        if (good_ < patience_) {
            return false;
        }
        good_ = 0.0f;
        return raise();
    }

private:
    bool lower(float times) {
        const float step = times > 1.5f ? 0.20f : 0.10f;
        if (scale_ > kLeast + 0.01f) {
            scale_ = std::max(kLeast, scale_ - step);
        } else if (level_ > 0) {
            --level_;
            scale_ = 0.75f;
        } else {
            return false;
        }
        settle_ = 0.35f;
        return true;
    }

    bool raise() {
        if (scale_ < kFull[level_] - 0.01f) {
            scale_ = std::min(kFull[level_], scale_ + 0.10f);
        } else if (level_ < 2) {
            ++level_;
            scale_ = 0.75f;
        } else {
            return false;
        }
        settle_ = 0.35f;
        sinceRaise_ = 0.0f;
        return true;
    }

    static constexpr float kLeast = 0.55f;
    static constexpr float kFull[3] = {0.80f, 0.90f, 1.0f};
    int level_ = 1;
    float scale_ = 0.80f;
    float time_ = 0.0f;
    float good_ = 0.0f;
    float patience_ = 4.0f;
    float settle_ = 1.0f;
    float sinceRaise_ = 100.0f;
    int frames_ = 0;
    int slow_ = 0;
};

}  // namespace totoyo
