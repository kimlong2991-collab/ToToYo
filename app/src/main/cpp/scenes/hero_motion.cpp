#include "scenes/hero_motion.h"

#include <algorithm>
#include <cmath>

namespace totoyo {
namespace {

constexpr float kPi = 3.14159265f;

HeroPose mixPoses(const HeroPose& a, const HeroPose& b, float t) {
    const auto blend = [t](float x, float y) { return x + (y - x) * t; };
    HeroPose p = b;
    p.hips = mix(a.hips, b.hips, t);
    p.hipsLean = blend(a.hipsLean, b.hipsLean);
    p.spineLean = blend(a.spineLean, b.spineLean);
    p.spineTurn = blend(a.spineTurn, b.spineTurn);
    p.headTurn = blend(a.headTurn, b.headTurn);
    p.headNod = blend(a.headNod, b.headNod);
    for (int i = 0; i < 2; ++i) {
        p.armSwing[i] = blend(a.armSwing[i], b.armSwing[i]);
        p.armOut[i] = blend(a.armOut[i], b.armOut[i]);
        p.elbow[i] = blend(a.elbow[i], b.elbow[i]);
        p.legSwing[i] = blend(a.legSwing[i], b.legSwing[i]);
        p.legOut[i] = blend(a.legOut[i], b.legOut[i]);
        p.knee[i] = blend(a.knee[i], b.knee[i]);
    }
    return p;
}

HeroPose standing(float seconds) {
    HeroPose p;
    p.hips.y = 0.925f;
    p.spineLean = 0.04f;
    p.headTurn = std::sin(seconds * 0.6f) * 0.12f;
    for (int i = 0; i < 2; ++i) {
        p.legOut[i] = 0.10f;
        p.armOut[i] = 0.20f;
        p.elbow[i] = 0.35f;
    }
    return p;
}

// Meters for one step of each leg.
float strideOf(float speed) {
    return 1.7f + 1.9f * std::clamp((speed - 1.5f) / 5.5f, 0.0f, 1.0f);
}

// Walking and running. phase is where the legs are in their circle, in radians.
HeroPose running(float phase, float speed) {
    const float hurry = std::clamp((speed - 1.5f) / 5.5f, 0.0f, 1.0f);
    HeroPose p;
    p.hips.y = 0.905f - 0.035f * hurry + std::fabs(std::sin(phase)) * 0.045f * hurry;
    p.spineLean = 0.06f + 0.28f * hurry;
    p.headNod = -0.18f * hurry;
    p.spineTurn = std::sin(phase) * 0.18f;
    p.headTurn = -p.spineTurn;
    for (int i = 0; i < 2; ++i) {
        const float leg = phase + (i == 0 ? 0.0f : kPi);
        p.legSwing[i] = std::sin(leg) * (0.42f + 0.48f * hurry) + 0.12f * hurry;
        p.knee[i] = 0.12f + std::max(0.0f, std::cos(leg)) * (0.75f + 0.85f * hurry);
        p.legOut[i] = 0.03f;
        p.armSwing[i] = -std::sin(leg) * (0.38f + 0.62f * hurry);
        p.armOut[i] = 0.14f;
        p.elbow[i] = 0.40f + 1.15f * hurry;
    }
    return p;
}

HeroPose crouching(float phase, float speed) {
    const float moving = std::clamp(speed / 1.5f, 0.0f, 1.0f);
    HeroPose p;
    p.hips.y = 0.60f;
    p.hipsLean = 0.10f;
    p.spineLean = 0.48f;
    p.headNod = -0.42f;
    for (int i = 0; i < 2; ++i) {
        const float leg = phase + (i == 0 ? 0.0f : kPi);
        const float still = i == 0 ? 0.25f : -0.20f;
        p.legSwing[i] = 0.98f + (std::sin(leg) * 0.42f * moving + still * (1.0f - moving));
        p.knee[i] = 1.72f + std::max(0.0f, std::cos(leg)) * 0.35f * moving;
        p.legOut[i] = 0.16f;
        p.armSwing[i] = 0.35f - std::sin(leg) * 0.30f * moving;
        p.armOut[i] = 0.22f;
        p.elbow[i] = 1.15f;
    }
    return p;
}

HeroPose lying(float phase) {
    HeroPose p;
    p.hips = {0.0f, 0.17f, -0.10f};
    p.hipsLean = 1.50f;
    p.spineLean = -0.22f;
    p.headNod = -0.95f;
    p.spineTurn = std::sin(phase) * 0.10f;
    for (int i = 0; i < 2; ++i) {
        const float side = phase + (i == 0 ? 0.0f : kPi);
        p.armSwing[i] = 2.45f + std::sin(side) * 0.35f;
        p.armOut[i] = 0.45f;
        p.elbow[i] = 0.95f + std::cos(side) * 0.35f;
        p.legSwing[i] = 0.05f;
        p.legOut[i] = 0.22f + std::max(0.0f, std::sin(side + kPi)) * 0.35f;
        p.knee[i] = 0.12f + std::max(0.0f, std::sin(side + kPi)) * 0.35f;
    }
    return p;
}

HeroPose jumping(float upSpeed) {
    const float up = std::clamp(upSpeed / 5.0f, -1.0f, 1.0f);
    HeroPose p;
    p.hips.y = 0.93f;
    p.spineLean = 0.16f;
    p.legSwing[0] = 0.75f + 0.25f * up;
    p.knee[0] = 1.05f;
    p.legSwing[1] = -0.05f;
    p.knee[1] = 0.55f + 0.3f * up;
    for (int i = 0; i < 2; ++i) {
        p.armOut[i] = 0.75f - 0.25f * up;
        p.armSwing[i] = i == 0 ? -0.35f : 0.45f;
        p.elbow[i] = 0.75f;
    }
    return p;
}

HeroPose freeFall(float seconds) {
    HeroPose p;
    p.hips.y = 0.95f;
    p.hipsLean = 1.32f;
    p.spineLean = -0.28f;
    p.headNod = -0.55f;
    for (int i = 0; i < 2; ++i) {
        const float flutter = std::sin(seconds * 13.0f + static_cast<float>(i) * 1.9f) * 0.05f;
        p.armOut[i] = 1.45f + flutter;
        p.armSwing[i] = 0.30f;
        p.elbow[i] = 0.95f + flutter;
        p.legOut[i] = 0.34f + flutter;
        p.legSwing[i] = -0.18f;
        p.knee[i] = 0.62f + flutter * 2.0f;
    }
    return p;
}

HeroPose hanging(float seconds) {
    HeroPose p;
    const float swing = std::sin(seconds * 1.6f) * 0.10f;
    p.headNod = 0.22f;
    for (int i = 0; i < 2; ++i) {
        p.armSwing[i] = 2.75f;
        p.armOut[i] = 0.16f;
        p.elbow[i] = 0.42f;
        p.legSwing[i] = swing + (i == 0 ? 0.20f : 0.02f);
        p.legOut[i] = 0.10f;
        p.knee[i] = 0.32f - swing;
    }
    return p;
}

HeroPose swimming(float seconds, float speed) {
    const float effort = std::clamp(speed / 2.0f, 0.25f, 1.0f);
    const float phase = seconds * (2.2f + 2.4f * effort);
    HeroPose p;
    p.hips.y = Player::kSwimDepth - 0.16f + std::sin(phase) * 0.02f;
    p.hipsLean = 0.75f + 0.62f * effort;
    p.spineLean = -0.10f;
    p.headNod = -0.45f - 0.45f * effort;
    p.spineTurn = std::sin(phase) * 0.28f * effort;
    for (int i = 0; i < 2; ++i) {
        const float side = phase + (i == 0 ? 0.0f : kPi);
        // Full circles at speed, small paddling when still.
        p.armSwing[i] = effort > 0.6f ? 1.6f + std::sin(side) * 1.5f : 0.9f + std::sin(side) * 0.4f;
        p.armOut[i] = 0.25f + 0.25f * std::cos(side);
        p.elbow[i] = 0.35f;
        p.legSwing[i] = std::sin(seconds * 9.0f + (i == 0 ? 0.0f : kPi)) * 0.24f;
        p.knee[i] = 0.25f;
    }
    return p;
}

}  // namespace

const HeroPose& HeroMotion::update(const Player& player, const Hands& hands, float stepSeconds) {
    seconds_ += stepSeconds;
    sinceChange_ += stepSeconds;
    // Follows softly: turning the stick in a circle changes the speed all the time.
    speed_ += (player.speed() - speed_) * std::min(1.0f, stepSeconds * 9.0f);
    const float speed = speed_;
    // Sideways steps turn the hips. Backwards steps run the legs in reverse.
    // That is only for aiming. Otherwise the body itself turns to where it runs.
    const float direction = hands.strafe ? player.stepDirection() : 0.0f;
    backwards_ = std::fabs(direction) > (backwards_ ? 1.30f : 1.85f);
    const float turn = backwards_ ? std::remainder(direction - kPi, 2.0f * kPi) : direction;
    hipTurn_ += (-turn - hipTurn_) * std::min(1.0f, stepSeconds * 12.0f);
    // The legs go on from where they are by the way of this frame. Calculating them from the whole
    // way since the start would make them jump with every small change of speed.
    const float way = std::max(0.0f, player.walked() - walked_);
    walked_ = player.walked();
    if (player.travel() == Travel::kGround) {
        const float stride = player.stance() == Stance::kStand    ? strideOf(speed)
                             : player.stance() == Stance::kCrouch ? 1.3f
                                                                  : 1.0f;
        // Nobody moves the legs faster than this, whatever happens.
        constexpr float kMostTurnsPerSecond = 2.3f;
        const float turns = std::min(way / stride, kMostTurnsPerSecond * stepSeconds);
        legs_ += turns * 2.0f * kPi * (backwards_ ? -1.0f : 1.0f);
        half_ += turns * 2.0f;
        if (half_ >= 1.0f) {
            half_ -= std::floor(half_);
            ++steps_;
        }
        legs_ = std::remainder(legs_, 2.0f * kPi);
    }

    int state = 0;
    HeroPose target;
    switch (player.travel()) {
        case Travel::kPlane:
        case Travel::kFalling:
            state = 1;
            target = freeFall(seconds_);
            break;
        case Travel::kGliding:
            state = 2;
            target = hanging(seconds_);
            break;
        case Travel::kSwimming:
            state = 3;
            target = swimming(seconds_, speed);
            break;
        case Travel::kAir:
            state = 4;
            target = jumping(player.velocity().y);
            break;
        case Travel::kGround:
            if (player.stance() == Stance::kCrouch) {
                state = 5;
                target = crouching(legs_, speed);
            } else if (player.stance() == Stance::kProne) {
                state = 6;
                target = lying(legs_);
            } else {
                // Standing melts into walking, so there is no jump between them.
                state = 7;
                target = mixPoses(standing(seconds_), running(legs_, speed),
                                  std::clamp(speed / 1.4f, 0.0f, 1.0f));
                // Knees give way for a moment after a landing.
                const float dip = std::max(0.0f, 1.0f - player.sinceLanding() / 0.28f);
                target.hips.y -= dip * 0.17f;
                for (int i = 0; i < 2; ++i) {
                    target.legSwing[i] += dip * 0.55f;
                    target.knee[i] += dip * 1.05f;
                }
                target.spineLean += dip * 0.25f;
            }
            break;
    }
    if (state != state_) {
        from_ = state_ < 0 ? target : pose_;
        state_ = state;
        sinceChange_ = 0.0f;
    }
    const float t = std::clamp(sinceChange_ / 0.22f, 0.0f, 1.0f);
    pose_ = mixPoses(from_, target, t * t * (3.0f - 2.0f * t));
    pose_.breath = std::sin(seconds_ * (1.7f + std::min(speed, 7.0f) * 0.7f));
    pose_.bladeInHand = false;

    // Hands and weapon on top of what the legs do.
    const bool free = player.travel() == Travel::kGround || player.travel() == Travel::kAir;
    pose_.hipTurn = free ? hipTurn_ : 0.0f;
    pose_.held = free ? hands.held : HeroPose::Held::kNothing;
    pose_.rifleOnBack = hands.rifleOnBack || (!free && hands.held == HeroPose::Held::kRifle);
    pose_.pack = player.travel() == Travel::kPlane ? 0 : hands.pack;
    pose_.packDesign = hands.packDesign;
    ready_ += ((hands.aiming ? 1.0f : 0.0f) - ready_) * std::min(1.0f, stepSeconds * 14.0f);
    kick_ = hands.shot ? 1.0f : kick_ * std::exp(-stepSeconds * 16.0f);
    pose_.ready = ready_;
    pose_.kick = kick_;
    pose_.reload = hands.reload;
    pose_.aimPitch = hands.pitch;
    if (hands.punch) {
        punch_ = 1.0f;
        leftPunch_ = !leftPunch_;
    }
    punch_ = std::max(0.0f, punch_ - stepSeconds * 3.2f);
    throw_ = hands.thrown ? 1.0f : std::max(0.0f, throw_ - stepSeconds * 2.4f);
    if (pose_.held != HeroPose::Held::kNothing) {
        // The upper body follows the aim and stays calm while the legs run.
        pose_.spineTurn *= 1.0f - 0.7f * ready_;
        const float lean = player.stance() == Stance::kProne ? 0.0f : ready_;
        pose_.spineLean += lean * (0.08f - hands.pitch * 0.45f - pose_.spineLean * 0.45f);
        pose_.headNod += ready_ * (-hands.pitch * 0.45f);
        pose_.headTurn *= 1.0f - ready_;
    }
    if (punch_ > 0.0f && free) {
        const float t = std::sin(punch_ * kPi);
        const int side = leftPunch_ ? 0 : 1;
        pose_.armSwing[side] += (1.50f - pose_.armSwing[side]) * t;
        pose_.elbow[side] += (0.10f - pose_.elbow[side]) * t;
        pose_.armSwing[1 - side] += (0.75f - pose_.armSwing[1 - side]) * t;
        pose_.elbow[1 - side] += (2.0f - pose_.elbow[1 - side]) * t;
        pose_.spineTurn += (leftPunch_ ? -0.45f : 0.45f) * t;
    }
    if (throw_ > 0.0f && free) {
        // Over the shoulder and forward.
        pose_.armSwing[1] = 0.6f + 2.4f * throw_;
        pose_.elbow[1] = 0.25f + 1.2f * throw_;
        pose_.spineTurn += 0.35f * std::sin(throw_ * kPi);
        pose_.held = HeroPose::Held::kNothing;
        pose_.rifleOnBack = pose_.rifleOnBack || hands.held == HeroPose::Held::kRifle;
    }
    return pose_;
}

}  // namespace totoyo
