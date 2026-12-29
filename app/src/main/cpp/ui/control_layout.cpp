#include "ui/control_layout.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace totoyo {

const std::array<ControlLayout::Control, ControlLayout::kCount> ControlLayout::kControls{{
    {MatchButton::kStick, "stick", "Joystick", Icon::kRun, false, true, 210.0f, 210.0f, 118.0f},
    {MatchButton::kFire, "fire", "Fire", Icon::kBullet, true, false, 262.0f, 606.0f, 92.0f},
    {MatchButton::kFireLeft, "fire2", "Left fire", Icon::kBullet, false, false, 372.0f, 424.0f, 58.0f},
    {MatchButton::kAim, "aim", "Aim", Icon::kAim, true, false, 80.0f, 470.0f, 60.0f},
    {MatchButton::kJump, "jump", "Jump", Icon::kJump, true, false, 74.0f, 620.0f, 62.0f},
    {MatchButton::kCrouch, "crouch", "Crouch", Icon::kCrouch, true, false, 92.0f, 780.0f, 62.0f},
    {MatchButton::kProne, "prone", "Lie down", Icon::kProne, true, false, 254.0f, 812.0f, 56.0f},
    {MatchButton::kReload, "reload", "Reload", Icon::kReload, true, false, 436.0f, 560.0f, 50.0f},
    {MatchButton::kGrenade, "grenade", "Grenade", Icon::kGrenade, true, false, 420.0f, 742.0f, 56.0f},
    {MatchButton::kSprint, "sprint", "Sprint", Icon::kRun, false, false, 210.0f, 478.0f, 58.0f},
    {MatchButton::kLeanLeft, "lean1", "Lean left", Icon::kLeanLeft, false, false, 178.0f, 344.0f, 46.0f},
    {MatchButton::kLeanRight, "lean2", "Lean right", Icon::kLeanRight, false, false, 284.0f, 344.0f, 46.0f},
    {MatchButton::kBag, "bag", "Backpack", Icon::kBag, false, false, 62.0f, 336.0f, 50.0f},
    {MatchButton::kMedkit, "heal", "Heal", Icon::kMedkit, false, false, 62.0f, 458.0f, 50.0f},
    {MatchButton::kZoom, "zoom", "Change scope", Icon::kScope, true, false, 190.0f, 440.0f, 44.0f},
    {MatchButton::kDrive, "drive", "Ride", Icon::kTurtle, true, false, 590.0f, 650.0f, 62.0f},
    {MatchButton::kDoor, "door", "Open door", Icon::kDoor, true, false, 590.0f, 500.0f, 56.0f},
    {MatchButton::kAct, "act", "Jump out", Icon::kStar, true, false, 420.0f, 392.0f, 84.0f},
    {MatchButton::kChat, "chat", "Messages", Icon::kChat, false, false, 412.0f, 768.0f, 33.0f},
    {MatchButton::kDance, "dance", "Dance", Icon::kDance, false, false, 486.0f, 768.0f, 33.0f},
    {MatchButton::kMic, "mic", "Microphone", Icon::kMic, false, false, 412.0f, 846.0f, 33.0f},
    {MatchButton::kListen, "listen", "Voices", Icon::kSpeaker, false, false, 486.0f, 846.0f, 33.0f},
    {MatchButton::kPause, "pause", "Pause", Icon::kPause, false, false, 300.0f, 52.0f, 38.0f},
}};

std::size_t ControlLayout::indexOf(MatchButton id) {
    for (std::size_t i = 0; i < kCount; ++i) {
        if (kControls[i].id == id) {
            return i;
        }
    }
    return 0;
}

MatchControls::Button ControlLayout::place(const Ui& ui, MatchButton id) const {
    const std::size_t i = indexOf(id);
    const Control& control = kControls[i];
    const Change& change = changes_[i];
    const float radius = control.radius * change.scale;
    const float x = (control.fromRight ? ui.right() - control.x : ui.left() + control.x) + change.x;
    const float y = (control.fromBottom ? ui.height() - control.y : control.y) + change.y;
    return {id, std::clamp(x, radius * 0.8f, ui.width() - radius * 0.8f),
            std::clamp(y, radius * 0.8f, ui.height() - radius * 0.8f), radius, 0.0f};
}

void ControlLayout::move(const Ui& ui, std::size_t i, float x, float y) {
    Change& change = changes_[i];
    const MatchControls::Button before = place(ui, kControls[i].id);
    change.x += x;
    change.y += y;
    // At the edge the finger may go on, but the place does not run away with it.
    const MatchControls::Button after = place(ui, kControls[i].id);
    change.x += (after.x - before.x) - x;
    change.y += (after.y - before.y) - y;
}

void ControlLayout::setScale(std::size_t i, float scale) {
    changes_[i].scale = std::clamp(scale, kLeastScale, kMostScale);
}

void ControlLayout::setOpacity(std::size_t i, float opacity) {
    changes_[i].opacity = std::clamp(opacity, kLeastOpacity, 1.0f);
}

void ControlLayout::setOpacityOfAll(float opacity) {
    for (std::size_t i = 0; i < kCount; ++i) {
        setOpacity(i, opacity);
    }
}

std::string ControlLayout::toText() const {
    std::string text;
    for (std::size_t i = 0; i < kCount; ++i) {
        const Change& change = changes_[i];
        if (!change.isNormal()) {
            char line[96];
            std::snprintf(line, sizeof(line), "control=%s %.1f %.1f %.2f %.2f\n", kControls[i].key,
                          static_cast<double>(change.x), static_cast<double>(change.y),
                          static_cast<double>(change.scale), static_cast<double>(change.opacity));
            text += line;
        }
    }
    return text;
}

void ControlLayout::readLine(const std::string& value) {
    char key[16] = "";
    Change change;
    if (std::sscanf(value.c_str(), "%15s %f %f %f %f", key, &change.x, &change.y, &change.scale,
                    &change.opacity) != 5 ||
        !std::isfinite(change.x + change.y + change.scale + change.opacity)) {
        return;
    }
    for (std::size_t i = 0; i < kCount; ++i) {
        if (kControls[i].key == std::string(key)) {
            changes_[i].x = std::clamp(change.x, -3000.0f, 3000.0f);
            changes_[i].y = std::clamp(change.y, -3000.0f, 3000.0f);
            setScale(i, change.scale);
            setOpacity(i, change.opacity);
        }
    }
}

}  // namespace totoyo
