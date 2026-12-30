#pragma once

#include <algorithm>

namespace totoyo {

// Finds the best graphics a phone can draw smoothly. It watches how long frames take and
// changes the sharpness first, then the level of detail. On a fast screen (90, 120, 144 pictures per second) a phone
// that cannot keep up even then gets half the speed: 60 even pictures look smoother than 70 to 110 that come and go.
class QualityGovernor {
public:
    // 0 low, 1 medium, 2 high.
    int level() const { return level_; }
    // Part of the full picture size, 0.55 to 1.
    float scale() const { return scale_; }
    // The pictures per second to aim for now. fastest is what the player and the screen allow.
    int pace(int fastest) const { return steady_ ? steadyOf(fastest) : fastest; }
    static int steadyOf(int fastest) { return fastest < 90 ? fastest : std::max(60, fastest / 2); }
    // The player chose the level of detail. Then only the sharpness follows the phone: a heavy place is drawn a little
    // softer instead of slower. -1: everything is found by itself.
    void hold(int level) {
        if (level == held_) {
            return;
        }
        held_ = level;
        steady_ = false;
        good_ = 0.0f;
        slow_ = 0;
        if (level >= 0) {
            level_ = level;
            scale_ = kHeld[level];
        }
    }
    // Another choice in the settings: try the full speed again.
    void forgetPace() {
        steady_ = false;
        pacePatience_ = 45.0f;
    }

    // frameSeconds is the real time since the last frame, targetSeconds what the player wants.
    // Returns true when something changed.
    bool update(float frameSeconds, float fastestSeconds) {
        const int fastest = static_cast<int>(1.0f / fastestSeconds + 0.5f);
        const float targetSeconds = 1.0f / static_cast<float>(pace(fastest));
        if (frameSeconds <= 0.0f || frameSeconds > 0.4f) {
            return false;  // the app was paused or something loaded
        }
        settle_ = std::max(0.0f, settle_ - frameSeconds);
        sinceRaise_ += frameSeconds;
        sincePace_ += frameSeconds;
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
            if (held_ < 0 && !steady_ && steadyOf(fastest) < fastest && level_ <= 1 && scale_ < 0.66f && average > targetSeconds * 1.18f) {
                // Less sharp or less detail would not help enough. Even pictures do.
                if (sincePace_ < 15.0f) {
                    pacePatience_ = std::min(600.0f, pacePatience_ * 2.5f);
                }
                steady_ = true;
                sincePace_ = 0.0f;
                scale_ = 0.75f;
                patience_ = 4.0f;
                settle_ = 0.5f;
                return true;
            }
            if (sinceRaise_ < 9.0f) {
                // The last step up was too much. Wait longer before the next try.
                patience_ = std::min(240.0f, patience_ * 2.5f);
            }
            return lower(average / targetSeconds);
        }
        slow_ = 0;
        good_ += 0.75f;
        if (steady_ && level_ == 2 && scale_ > 0.99f && sincePace_ > pacePatience_) {
            // Everything is easy here. Maybe the full speed works now.
            steady_ = false;
            sincePace_ = 0.0f;
            settle_ = 0.5f;
            good_ = 0.0f;
            return true;
        }
        if (good_ < patience_) {
            return false;
        }
        good_ = 0.0f;
        return raise();
    }

private:
    bool lower(float times) {
        const float step = times > 1.5f ? 0.20f : 0.10f;
        if (scale_ > kLeast[level_] + 0.01f) {
            scale_ = std::max(kLeast[level_], scale_ - step);
        } else if (level_ > 0 && held_ < 0) {
            --level_;
            scale_ = kFull[level_] - 0.05f;
        } else {
            return false;
        }
        settle_ = 0.35f;
        return true;
    }

    bool raise() {
        const float full = held_ >= 0 ? kHeld[level_] : kFull[level_];
        if (scale_ < full - 0.01f) {
            scale_ = std::min(full, scale_ + 0.10f);
        } else if (level_ < 2 && held_ < 0) {
            ++level_;
            scale_ = 0.75f;
        } else {
            return false;
        }
        settle_ = 0.35f;
        sinceRaise_ = 0.0f;
        return true;
    }

    // A sharp picture with less detail looks better than a blurred one with all of it.
    static constexpr float kLeast[3] = {0.55f, 0.60f, 0.72f};
    static constexpr float kFull[3] = {0.80f, 0.90f, 1.0f};
    static constexpr float kHeld[3] = {0.65f, 0.85f, 1.0f};
    int held_ = -1;
    int level_ = 1;
    float scale_ = 0.80f;
    float time_ = 0.0f;
    float good_ = 0.0f;
    float patience_ = 4.0f;
    float settle_ = 1.0f;
    float sinceRaise_ = 100.0f;
    bool steady_ = false;
    float sincePace_ = 100.0f;
    float pacePatience_ = 45.0f;
    int frames_ = 0;
    int slow_ = 0;
};

}  // namespace totoyo
