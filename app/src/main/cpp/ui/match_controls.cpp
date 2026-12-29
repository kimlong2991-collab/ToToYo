#include "ui/match_controls.h"

#include <algorithm>
#include <cmath>

namespace totoyo {

void MatchControls::layout(std::vector<Button> buttons, const Button& stick) {
    buttons_ = std::move(buttons);
    stickHome_ = {stick.x, stick.y};
    stickRadius_ = stick.radius;
    const bool steering = std::any_of(fingers_.begin(), fingers_.end(),
                                      [](const Finger& f) { return f.job == Job::kStick; });
    if (!steering) {
        stickCenter_ = stickHome_;
    }
}

void MatchControls::release() {
    fingers_.clear();
    pressed_.clear();
    moveX_ = moveY_ = lookX_ = lookY_ = 0.0f;
    farPush_ = nearLock_ = onLock_ = false;
    stickCenter_ = stickHome_;
}

void MatchControls::steer(Point2 at) {
    const float x = (at.x - stickCenter_.x) / stickRadius_;
    const float y = (stickCenter_.y - at.y) / stickRadius_;
    const float push = std::hypot(x, y);
    const float scale = push > 1.0f ? 1.0f / push : 1.0f;
    // A small dead zone, so a resting thumb does not move the player.
    moveX_ = push > 0.12f ? x * scale : 0.0f;
    moveY_ = push > 0.12f ? y * scale : 0.0f;
    farPush_ = y > 1.30f && std::fabs(x) < y;
    nearLock_ = farPush_;
    onLock_ = y > kLockAt - 0.55f && std::fabs(x) < 0.85f;
}

void MatchControls::touchDown(int id, Point2 at) {
    Finger finger;
    finger.id = id;
    finger.last = at;
    for (const Button& button : buttons_) {
        const float dx = std::fabs(at.x - button.x);
        const float dy = std::fabs(at.y - button.y);
        const bool inside = button.halfWidth > 0.0f
                                ? dx < button.halfWidth && dy < button.radius
                                : std::hypot(dx, dy) < button.radius * 1.10f;
        if (inside) {
            finger.job = Job::kButton;
            finger.button = button.id;
            pressed_.push_back(button.id);
            fingers_.push_back(finger);
            return;
        }
    }
    const bool steering = std::any_of(fingers_.begin(), fingers_.end(),
                                      [](const Finger& f) { return f.job == Job::kStick; });
    // Also around the stick, because a thumb does not land exactly.
    if (!steering && std::fabs(at.x - stickHome_.x) < stickRadius_ * 2.6f &&
        std::fabs(at.y - stickHome_.y) < stickRadius_ * 2.4f) {
        finger.job = Job::kStick;
        locked_ = false;
        // The stick comes to the thumb, unless the thumb is already on it.
        if (std::hypot(at.x - stickHome_.x, at.y - stickHome_.y) > stickRadius_) {
            stickCenter_ = at;
        }
        steer(at);
    }
    fingers_.push_back(finger);
}

void MatchControls::lift(int id) {
    const auto finger = std::find_if(fingers_.begin(), fingers_.end(),
                                     [id](const Finger& f) { return f.id == id; });
    if (finger == fingers_.end()) {
        return;
    }
    if (finger->job == Job::kStick) {
        locked_ = onLock_;
        nearLock_ = onLock_ = false;
        moveX_ = moveY_ = 0.0f;
        farPush_ = false;
        stickCenter_ = stickHome_;
    }
    fingers_.erase(finger);
}

void MatchControls::update(const std::vector<PointerEvent>& events, float unitsPerPixel) {
    pressed_.clear();
    lookX_ = lookY_ = 0.0f;
    for (const PointerEvent& event : events) {
        const Point2 at{event.pixels.x * unitsPerPixel, event.pixels.y * unitsPerPixel};
        switch (event.type) {
            case PointerEvent::Type::kDown:
                lift(event.id);
                touchDown(event.id, at);
                break;
            case PointerEvent::Type::kUp:
                lift(event.id);
                break;
            case PointerEvent::Type::kCancel:
                release();
                break;
            case PointerEvent::Type::kMove:
                for (Finger& finger : fingers_) {
                    if (finger.id != event.id) {
                        continue;
                    }
                    if (finger.job == Job::kStick) {
                        steer(at);
                    } else {
                        // Looking also works while a finger holds a button.
                        lookX_ += at.x - finger.last.x;
                        lookY_ += at.y - finger.last.y;
                    }
                    finger.last = at;
                }
                break;
        }
    }
}

bool MatchControls::pressed(MatchButton id) const {
    return std::find(pressed_.begin(), pressed_.end(), id) != pressed_.end();
}

bool MatchControls::held(MatchButton id) const {
    return std::any_of(fingers_.begin(), fingers_.end(),
                       [id](const Finger& f) { return f.job == Job::kButton && f.button == id; });
}

Point2 MatchControls::stickKnob() const {
    return {stickCenter_.x + moveX() * stickRadius_ * 0.72f,
            stickCenter_.y - moveY() * stickRadius_ * 0.72f};
}

}  // namespace totoyo
