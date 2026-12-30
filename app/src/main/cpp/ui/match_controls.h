#pragma once

#include <vector>

#include "ui/ui.h"

namespace totoyo {

enum class MatchButton {
    kNone, kJump, kCrouch, kProne, kSprint, kAct, kPause, kMap,
    kFire, kFireLeft, kAim, kReload, kGrenade, kMedkit, kBag, kRifle, kRifle2, kPistol, kFists,
    kLeanLeft, kLeanRight, kStick,
    kDance, kChat, kMic, kListen,
    kSight0, kSight1, kSight2, kSight3, kSight4, kSight5, kSight6, kSight7,       // x1 to x8, below the lens
    kPanelClose, kRange0, kRange1, kRange2,                                       // choices of the microphone and the speaker
    kDance0, kDance1, kDance2, kDance3, kDance4, kDance5, kDance6, kDance7,       // the styles
    kFollow0, kFollow1, kFollow2,  // drop together with this friend
    kDrive, kHelp, kDoor, kZoom, kExit, kHorn, kBrake,
    kWatchBack, kWatchNext, kWatchEnd,
    kPick0, kPick1, kPick2, kPick3, kPick4, kPick5  // rows of the item list
};

// Touch controls for the match. Every finger has its own job: one can steer while another looks
// around and a third jumps.
class MatchControls {
public:
    struct Button {
        MatchButton id = MatchButton::kNone;
        float x = 0.0f;
        float y = 0.0f;
        float radius = 0.0f;
        float halfWidth = 0.0f;  // 0: round. Otherwise a box, radius is half its height.
    };

    // Places the buttons. Call before update, each frame, with the buttons in use.
    void layout(std::vector<Button> buttons, const Button& stick);
    void update(const std::vector<PointerEvent>& events, float unitsPerPixel);
    // Lifts all fingers, for example when a menu opens.
    void release();

    float moveX() const { return locked_ ? 0.0f : moveX_; }
    float moveY() const { return locked_ ? 1.0f : moveY_; }  // forward is positive
    // The stick is pushed far past its edge.
    bool wantsSprint() const { return farPush_ || locked_; }
    // The stick is pushed so far up that a lock appears above it. A finger that lets go on the lock keeps
    // the player running, until the stick is touched again.
    bool nearLock() const { return nearLock_; }
    bool onLock() const { return onLock_; }
    bool runLocked() const { return locked_; }
    void unlockRun() { locked_ = false; }
    Point2 lockCenter() const { return {stickCenter_.x, stickCenter_.y - stickRadius_ * kLockAt}; }
    // Finger movement on the free part of the screen since the last frame, in units.
    float lookX() const { return lookX_; }
    float lookY() const { return lookY_; }
    bool pressed(MatchButton id) const;  // only in the frame of the touch
    bool held(MatchButton id) const;

    const std::vector<Button>& buttons() const { return buttons_; }
    Point2 stickCenter() const { return stickCenter_; }
    Point2 stickKnob() const;
    float stickRadius() const { return stickRadius_; }

private:
    enum class Job { kStick, kLook, kButton };
    struct Finger {
        int id = 0;
        Job job = Job::kLook;
        MatchButton button = MatchButton::kNone;
        Point2 last;
    };

    void touchDown(int id, Point2 at);
    void steer(Point2 at);
    void lift(int id);

    std::vector<Button> buttons_;
    std::vector<Finger> fingers_;
    std::vector<MatchButton> pressed_;
    Point2 stickHome_{0.0f, 0.0f};
    Point2 stickCenter_{0.0f, 0.0f};
    float stickRadius_ = 118.0f;
    float moveX_ = 0.0f;
    float moveY_ = 0.0f;
    float lookX_ = 0.0f;
    float lookY_ = 0.0f;
    bool farPush_ = false;
    static constexpr float kLockAt = 2.10f;
    bool nearLock_ = false;
    bool onLock_ = false;
    bool locked_ = false;
};

}  // namespace totoyo
