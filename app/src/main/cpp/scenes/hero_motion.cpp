#include "scenes/hero_motion.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "scenes/dances.h"

namespace totoyo {
namespace {

constexpr float kPi = 3.14159265f;
// How far below the hips one foot is.
float reachOf(const HeroPose& p, int i, float bend = 0.0f) {
    constexpr float kThigh = 0.43f;
    constexpr float kShin = 0.385f;
    // Bending lifts the thigh a little and the shin more, the foot keeps its angle to the ground.
    const float thigh = p.legSwing[i] + bend * 0.5f;
    const float knee = thigh - p.knee[i] - bend;
    const float foot = p.legSwing[i] - p.knee[i] + p.ankle[i];
    // The heel or the toes, whatever is lower.
    const float sole = 0.092f * std::cos(foot) + std::max(0.075f * std::sin(foot), -0.150f * std::sin(foot));
    return kThigh * std::cos(thigh) + kShin * std::cos(knee) + sole;
}

}  // namespace

HeroPose mixPoses(const HeroPose& a, const HeroPose& b, float t) {
    const auto blend = [t](float x, float y) { return x + (y - x) * t; };
    HeroPose p = b;
    p.hips = mix(a.hips, b.hips, t);
    p.hipsLean = blend(a.hipsLean, b.hipsLean);
    p.roll = blend(a.roll, b.roll);
    p.hipTurn = blend(a.hipTurn, b.hipTurn);
    p.sideLean = blend(a.sideLean, b.sideLean);
    p.spineLean = blend(a.spineLean, b.spineLean);
    p.spineTurn = blend(a.spineTurn, b.spineTurn);
    p.headTurn = blend(a.headTurn, b.headTurn);
    p.headNod = blend(a.headNod, b.headNod);
    for (int i = 0; i < 2; ++i) {
        p.armSwing[i] = blend(a.armSwing[i], b.armSwing[i]);
        p.armOut[i] = blend(a.armOut[i], b.armOut[i]);
        p.elbow[i] = blend(a.elbow[i], b.elbow[i]);
        p.twist[i] = blend(a.twist[i], b.twist[i]);
        p.legSwing[i] = blend(a.legSwing[i], b.legSwing[i]);
        p.legOut[i] = blend(a.legOut[i], b.legOut[i]);
        p.knee[i] = blend(a.knee[i], b.knee[i]);
        p.ankle[i] = blend(a.ankle[i], b.ankle[i]);
    }
    return p;
}

float standOn(const HeroPose& p) {
    const float most = std::max(reachOf(p, 0), reachOf(p, 1));
    return most + 0.030f;
}

namespace {

constexpr int kDrinkGear = static_cast<int>(Gear::kDrink);

// Smooth curve through eight values that repeats. at goes from 0 to 1.
float around(const float (&keys)[8], float at) {
    const float place = (at - std::floor(at)) * 8.0f;
    const int i = static_cast<int>(place) & 7;
    const float t = place - std::floor(place);
    const float p0 = keys[(i + 7) & 7];
    const float p1 = keys[i];
    const float p2 = keys[(i + 1) & 7];
    const float p3 = keys[(i + 2) & 7];
    return p1 + 0.5f * t * (p2 - p0 + t * (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3 + t * (3.0f * (p1 - p2) + p3 - p0)));
}

HeroPose standing(float seconds) {
    HeroPose p;
    // Weight goes slowly from one leg to the other.
    const float shift = std::sin(seconds * 0.55f);
    p.roll = shift * 0.018f;
    p.hips.x = shift * 0.012f;
    p.spineLean = 0.04f;
    p.sideLean = -shift * 0.022f;
    p.headTurn = std::sin(seconds * 0.6f) * 0.12f;
    for (int i = 0; i < 2; ++i) {
        const float side = i == 0 ? 1.0f : -1.0f;
        p.legOut[i] = 0.10f;
        p.legSwing[i] = i == 0 ? 0.07f : -0.03f;
        p.knee[i] = 0.07f + std::max(0.0f, shift * side) * 0.07f;
        p.ankle[i] = p.knee[i] - p.legSwing[i];
        p.armOut[i] = 0.20f;
        p.armSwing[i] = 0.05f + std::sin(seconds * 1.1f + side) * 0.02f;
        p.elbow[i] = 0.38f;
    }
    p.hips.y = standOn(p);
    return p;
}

// Meters for one step of each leg.
float strideOf(float speed) {
    // A sprint gets faster by longer leaps, not by faster legs.
    return 1.35f + 1.85f * std::clamp((speed - 1.5f) / 6.0f, 0.0f, 1.0f) + 0.28f * std::max(0.0f, speed - 7.5f);
}

// Walking and running after the joint angles of real people. phase is where the legs are in their
// circle, in radians. A step begins when the heel touches the ground.
// Legs, arms and body of a step, without the height of the hips.
HeroPose stride(float phase, float hurry) {
    constexpr float kWalkHip[8] = {0.44f, 0.27f, 0.03f, -0.20f, -0.33f, 0.06f, 0.42f, 0.52f};
    constexpr float kWalkKnee[8] = {0.07f, 0.27f, 0.14f, 0.09f, 0.42f, 1.02f, 0.80f, 0.16f};
    constexpr float kWalkAnkle[8] = {0.06f, -0.03f, 0.12f, 0.17f, -0.34f, -0.16f, 0.04f, 0.12f};
    // A long powerful step: the heel lands ahead, the back leg pushes until it is almost straight, then the
    // heel swings up behind and the knee drives forward.
    constexpr float kRunHip[8] = {0.68f, 0.38f, -0.04f, -0.48f, -0.50f, 0.26f, 1.02f, 1.12f};
    constexpr float kRunKnee[8] = {0.34f, 0.66f, 0.62f, 0.44f, 1.10f, 2.10f, 1.86f, 0.92f};
    constexpr float kRunAnkle[8] = {0.12f, 0.30f, 0.30f, -0.20f, -0.50f, -0.24f, 0.06f, 0.16f};
    const auto blend = [hurry](const float (&walk)[8], const float (&run)[8], float at) {
        const float slow = around(walk, at);
        return slow + (around(run, at) - slow) * hurry;
    };
    const float at = phase / (2.0f * kPi);
    HeroPose p;
    for (int i = 0; i < 2; ++i) {
        const float leg = at + (i == 0 ? 0.0f : 0.5f);
        const float other = leg + 0.5f;
        p.legSwing[i] = blend(kWalkHip, kRunHip, leg);
        p.knee[i] = blend(kWalkKnee, kRunKnee, leg);
        p.ankle[i] = blend(kWalkAnkle, kRunAnkle, leg);
        p.legOut[i] = 0.045f - 0.035f * hurry;
        // Each arm goes with the leg of the other side, a moment later.
        const float arm = blend(kWalkHip, kRunHip, other - 0.04f);
        p.armSwing[i] = arm * (0.80f + 0.46f * hurry) - 0.10f - 0.26f * hurry;
        // In front the fist goes to the middle, behind the elbow opens to the side.
        p.armOut[i] = 0.14f + 0.10f * hurry - arm * (0.05f + 0.22f * hurry);
        // The hand comes up to the chin in front and passes the hip behind.
        p.elbow[i] = 0.32f + 1.12f * hurry + arm * (0.26f + 0.48f * hurry);
    }
    const float turn = std::sin(phase + 0.35f);
    p.hips.x = -turn * 0.020f * (1.0f - 0.3f * hurry);
    p.roll = turn * 0.032f;
    p.sideLean = -turn * (0.044f + 0.014f * hurry);
    // The chest goes forward with every push and comes up while both feet fly.
    const float push = std::cos(phase * 2.0f - 0.9f);
    p.spineLean = 0.05f + 0.31f * hurry + (0.012f + 0.050f * hurry) * push;
    p.spineTurn = turn * (0.13f + 0.33f * hurry);
    p.hipTurn = 0.0f;
    // The eyes stay on the way.
    p.headTurn = -p.spineTurn * 0.92f;
    p.headNod = -0.24f * hurry - 0.040f * hurry * push;
    return p;
}

// The height at which the hips can stay during a whole step, for a walk (0) to a sprint (1).
float levelOf(float hurry) {
    constexpr int kLevels = 9;
    static const std::array<float, kLevels> levels = [] {
        std::array<float, kLevels> all{};
        for (int k = 0; k < kLevels; ++k) {
            float least = 9.0f;
            float sum = 0.0f;
            constexpr int kSamples = 48;
            for (int i = 0; i < kSamples; ++i) {
                const float y = standOn(stride(kPi * static_cast<float>(i) / kSamples, static_cast<float>(k) / (kLevels - 1)));
                least = std::min(least, y);
                sum += y / kSamples;
            }
            all[static_cast<std::size_t>(k)] = least + (sum - least) * 1.05f;
        }
        return all;
    }();
    const float at = std::clamp(hurry, 0.0f, 1.0f) * (kLevels - 1);
    const auto low = static_cast<std::size_t>(std::min(at, kLevels - 2.0f));
    return levels[low] + (levels[low + 1] - levels[low]) * (at - static_cast<float>(low));
}

// The hips move on a soft, small wave. A leg that would go through the ground bends its knee
// instead of lifting the whole body, so nothing jumps.
HeroPose running(float phase, float speed) {
    const float hurry = std::clamp((speed - 1.5f) / 5.0f, 0.0f, 1.0f);
    HeroPose p = stride(phase, hurry);
    p.hips.y = levelOf(hurry) + (0.008f + 0.014f * hurry) * std::cos(phase * 2.0f - 5.5f);
    for (int i = 0; i < 2; ++i) {
        const float room = p.hips.y - 0.030f;
        if (reachOf(p, i) <= room) {
            continue;
        }
        float low = 0.0f;
        float high = 1.3f;
        for (int k = 0; k < 12; ++k) {
            const float middle = (low + high) * 0.5f;
            (reachOf(p, i, middle) > room ? low : high) = middle;
        }
        p.legSwing[i] += high * 0.5f;
        p.knee[i] += high;
        p.ankle[i] += high * 0.5f;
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
        p.ankle[i] = std::clamp(p.knee[i] - p.legSwing[i] - 0.10f, -0.6f, 0.75f);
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
        p.ankle[i] = -0.9f;
        p.legSwing[i] = 0.05f;
        p.legOut[i] = 0.22f + std::max(0.0f, std::sin(side + kPi)) * 0.35f;
        p.knee[i] = 0.12f + std::max(0.0f, std::sin(side + kPi)) * 0.35f;
    }
    return p;
}

// Knocked down: on the knees, one hand on the wound, the other one on the ground.
HeroPose kneeling(float seconds) {
    const float pain = std::sin(seconds * 2.3f);
    const float breath = std::sin(seconds * 3.4f);
    HeroPose p;
    p.hips = {0.012f * pain, 0.43f, -0.06f};
    p.hipsLean = 0.22f;
    p.spineLean = 0.62f + 0.05f * breath;
    p.sideLean = 0.10f + 0.03f * pain;
    p.spineTurn = -0.14f;
    p.headNod = 0.34f + 0.07f * breath;
    p.headTurn = 0.16f * pain;
    for (int i = 0; i < 2; ++i) {
        p.legSwing[i] = i == 0 ? 0.62f : 0.42f;
        p.knee[i] = 2.10f;
        p.legOut[i] = 0.20f;
        p.ankle[i] = -0.75f;
    }
    p.armSwing[0] = 0.72f + 0.04f * breath;  // on the ground
    p.armOut[0] = 0.30f;
    p.elbow[0] = 0.24f;
    p.armSwing[1] = 0.30f;  // on the wound
    p.armOut[1] = -0.06f;
    p.elbow[1] = 1.95f + 0.05f * breath;
    return p;
}

// A jump from the push to the moment before the ground. way: 0 leaves the ground, 0.5 highest,
// 1 comes down. leap: 0 on the spot, 1 out of a run. lead: the leg in front.
HeroPose jumping(float way, float leap, int lead) {
    const auto part = [way](float from, float to) {
        const float t = std::clamp((way - from) / (to - from), 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    };
    const float tuck = part(0.04f, 0.36f) * (1.0f - part(0.52f, 0.88f));  // knees up in the middle
    const float reach = part(0.55f, 0.95f);                               // legs look for the ground
    const float push = 1.0f - part(0.0f, 0.22f);
    // On the spot: both knees come up, arms swing high and then spread to the sides.
    HeroPose still;
    still.hips.y = 0.93f;
    still.spineLean = -0.16f * push + 0.34f * tuck + 0.16f * reach;
    still.headNod = -0.22f * push - 0.16f * tuck + 0.16f * reach;
    still.spineTurn = (lead == 0 ? -0.30f : 0.30f) * tuck;
    still.headTurn = -still.spineTurn;
    for (int i = 0; i < 2; ++i) {
        const float other = i == lead ? 1.0f : 0.52f;
        still.legSwing[i] = -0.16f * push + 1.45f * tuck * other + 0.30f * reach;
        still.knee[i] = 0.06f + (i == lead ? 1.75f : 1.45f) * tuck + 0.42f * reach;
        still.ankle[i] = -0.62f * push - 0.30f * tuck + 0.06f * reach;
        still.legOut[i] = 0.07f + 0.08f * tuck + 0.05f * reach;
        still.armSwing[i] = 2.55f * push + (i == lead ? 0.25f : 1.35f) * tuck + 0.35f * reach;
        still.armOut[i] = 0.24f + 0.50f * tuck + 0.82f * reach;
        still.elbow[i] = 0.40f + 0.75f * tuck + 0.25f * reach;
    }
    // Out of a run: a long leap with one leg far ahead and the other behind.
    HeroPose far;
    far.hips.y = 0.93f;
    far.spineLean = 0.30f - 0.16f * tuck + 0.20f * reach;
    far.headNod = -0.14f;
    const int back = 1 - lead;
    far.legSwing[lead] = 1.00f + 0.42f * tuck - 0.52f * reach;
    far.knee[lead] = 1.25f * (1.0f - part(0.30f, 0.85f)) + 0.22f;
    far.ankle[lead] = -0.10f + 0.28f * reach;
    far.legSwing[back] = -0.58f - 0.30f * tuck + 0.44f * reach;
    far.knee[back] = 0.20f + 1.15f * part(0.05f, 0.45f) - 0.35f * reach;
    far.ankle[back] = -0.60f + 0.30f * reach;
    // Arms go against the legs and open for balance.
    far.armSwing[lead] = -0.80f - 0.35f * tuck + 0.40f * reach;
    far.armSwing[back] = 1.20f + 0.65f * tuck - 0.60f * reach;
    far.elbow[lead] = 1.00f - 0.30f * reach;
    far.elbow[back] = 1.35f - 0.70f * tuck - 0.40f * reach;
    far.armOut[lead] = 0.36f + 0.62f * tuck + 0.30f * reach;
    far.armOut[back] = 0.22f + 0.36f * tuck + 0.45f * reach;
    far.spineTurn = (lead == 0 ? -0.38f : 0.38f) * (1.0f - 0.6f * reach);
    far.headTurn = -far.spineTurn;
    far.roll = (lead == 0 ? 0.03f : -0.03f);
    return mixPoses(still, far, leap);
}

// A flip forward: knees to the chest, hands around the shins, then the body opens for the landing.
HeroPose flipping(float way) {
    const auto part = [way](float from, float to) {
        const float t = std::clamp((way - from) / (to - from), 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    };
    const float ball = part(0.06f, 0.34f) * (1.0f - part(0.64f, 0.90f));
    const float push = 1.0f - part(0.0f, 0.22f);
    const float open = part(0.66f, 0.96f);
    HeroPose p;
    p.hips.y = 0.93f + 0.10f * ball;
    p.spineLean = 0.16f * push + 0.86f * ball + 0.22f * open;
    p.headNod = 0.42f * ball - 0.20f * open;
    for (int i = 0; i < 2; ++i) {
        p.legSwing[i] = -0.30f * push + 1.95f * ball + (i == 0 ? 0.62f : 0.18f) * open;
        p.knee[i] = 0.20f * push + 2.15f * ball + 0.45f * open;
        p.ankle[i] = -0.50f * push - 0.35f * ball + 0.08f * open;
        p.legOut[i] = 0.06f + 0.05f * ball;
        p.armSwing[i] = 2.45f * push + 1.15f * ball + 0.25f * open;
        p.armOut[i] = 0.20f + 0.85f * open;
        p.elbow[i] = 0.35f * push + 1.15f * ball + 0.45f * open;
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
        p.ankle[i] = -0.5f;
    }
    return p;
}

// On the flying sword: one foot ahead, low and calm, the arms keep the balance.
HeroPose riding(float seconds) {
    HeroPose p;
    const float sway = std::sin(seconds * 1.7f);
    p.spineLean = 0.10f;
    p.spineTurn = -0.42f;
    p.hipTurn = 0.50f;
    p.headTurn = 0.36f;
    p.headNod = 0.10f;
    p.roll = 0.05f * sway;
    p.legSwing[0] = 0.62f;
    p.legSwing[1] = -0.34f;
    p.knee[0] = 0.72f;
    p.knee[1] = 0.44f;
    for (int i = 0; i < 2; ++i) {
        p.legOut[i] = 0.08f;
        p.ankle[i] = p.knee[i] - p.legSwing[i];
    }
    p.armSwing[0] = 0.55f + 0.05f * sway;
    p.armOut[0] = 0.55f;
    p.elbow[0] = 0.55f;
    p.armSwing[1] = -0.75f;
    p.armOut[1] = 0.62f - 0.05f * sway;
    p.elbow[1] = 0.35f;
    p.hips.y = standOn(p);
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
        p.ankle[i] = -0.7f;
    }
    return p;
}

// Hips are at the origin, which is the seat.
HeroPose sitting(int kind, float steer) {
    HeroPose p;
    p.hips = {};
    p.gripping = true;
    if (kind == 3) {
        // On the bench of a boat: the right hand holds the handle of the engine, the left one lies on the knee.
        p.spineLean = 0.06f;
        p.spineTurn = -0.12f + steer * 0.10f;
        p.headTurn = 0.10f - steer * 0.25f;
        p.grip[0] = {0.20f, 0.06f, 0.36f};
        p.grip[1] = {-0.32f - steer * 0.10f, 0.16f, 0.02f};
        for (int i = 0; i < 2; ++i) {
            p.legSwing[i] = 1.50f;
            p.legOut[i] = 0.16f;
            p.knee[i] = 1.28f;
            p.ankle[i] = 0.05f;
        }
        return p;
    }
    // On the back of a turtle: the knees over its shell, the reins in both hands.
    p.hipsLean = 0.03f;
    p.spineLean = 0.05f;
    p.headTurn = -steer * 0.28f;
    p.spineTurn = -steer * 0.10f;
    for (int i = 0; i < 2; ++i) {
        const float sign = i == 0 ? 1.0f : -1.0f;
        // The hand at the inside of the curve pulls.
        const float pull = std::max(0.0f, -sign * steer);
        p.grip[i] = {sign * (0.150f + 0.05f * pull), 0.17f, 0.39f - 0.10f * pull};
        p.legSwing[i] = 1.12f;
        p.legOut[i] = 0.62f;
        p.knee[i] = 1.02f;
        p.ankle[i] = 0.12f;
    }
    return p;
}

// Low on one leg, the other one stretched ahead.
HeroPose slidingPose(float left) {
    HeroPose p;
    p.hips = {0.0f, 0.36f, -0.10f};
    p.hipsLean = -0.42f;
    p.spineLean = -0.12f;
    p.headNod = 0.36f;
    p.roll = 0.16f;
    p.legSwing[0] = 1.62f;
    p.knee[0] = 0.16f;
    p.ankle[0] = 0.25f;
    p.legSwing[1] = 1.55f;
    p.knee[1] = 2.05f;
    p.legOut[1] = 0.45f;
    p.armSwing[0] = 0.35f;
    p.armOut[0] = 0.85f - 0.2f * left;
    p.elbow[0] = 0.35f;
    p.armSwing[1] = -0.75f;
    p.armOut[1] = 0.45f;
    p.elbow[1] = 0.45f;
    return p;
}

}  // namespace

const HeroPose& HeroMotion::update(const Player& player, const Hands& hands, float stepSeconds) {
    seconds_ += stepSeconds;
    sinceChange_ += stepSeconds;
    // Follows softly: turning the stick in a circle changes the speed all the time.
    speed_ += (player.speed() - speed_) * std::min(1.0f, stepSeconds * 12.0f);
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
        constexpr float kMostTurnsPerSecond = 3.3f;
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
            state = 10;
            target = standing(seconds_);
            break;
        case Travel::kFalling:
            state = 1;
            target = freeFall(seconds_);
            break;
        case Travel::kGliding:
            state = 2;
            target = riding(seconds_);
            break;
        case Travel::kSwimming:
            state = 3;
            target = swimming(seconds_, speed);
            break;
        case Travel::kAir:
            state = 4;
            if (state_ != 4) {
                // The leg that is in front at this moment leads the leap.
                leap_ = std::clamp((speed - 2.0f) / 3.5f, 0.0f, 1.0f);
                lead_ = std::cos(legs_) >= 0.0f ? 0 : 1;
                fall_ = 0.0f;
                // Every second jump out of a sprint is a flip, but never with a gun or while something is done.
                const bool free = hands.held == HeroPose::Held::kNothing && !hands.aiming && hands.healing == 0 && !hands.dead && player.velocity().y > 3.0f;
                flip_ = leap_ > 0.75f && free && flipNext_;
                if (leap_ > 0.75f && free) {
                    flipNext_ = !flipNext_;
                }
            }
            fall_ = std::max(fall_, -player.velocity().y);
            flip_ = flip_ && hands.held == HeroPose::Held::kNothing;
            jumpWay_ = 0.5f - player.velocity().y / (2.0f * Player::kJumpSpeed);
            target = flip_ ? flipping(jumpWay_) : jumping(jumpWay_, leap_, lead_);
            break;
        case Travel::kDriving:
            state = 9;
            target = sitting(hands.driving, hands.steer);
            break;
        case Travel::kGround:
            if (hands.low) {
                state = 11;
                target = kneeling(seconds_);
            } else if (player.sliding() > 0.0f) {
                state = 8;
                target = slidingPose(player.sliding());
            } else if (player.stance() == Stance::kCrouch) {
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
                // The knees catch the landing: fast down, slowly up again. Deeper after a high fall.
                const float since = player.sinceLanding();
                const float hard = std::clamp(0.55f + fall_ * 0.055f, 0.6f, 1.35f) * (1.0f - 0.45f * std::clamp(speed / 6.0f, 0.0f, 1.0f));
                const float dip = since < 0.09f ? std::sin(since / 0.09f * kPi * 0.5f) : since < 0.48f ? 0.5f + 0.5f * std::cos((since - 0.09f) / 0.39f * kPi) : 0.0f;
                const float d = dip * hard;
                target.hips.y -= d * 0.24f;
                for (int i = 0; i < 2; ++i) {
                    target.legSwing[i] += d * 0.66f;
                    target.knee[i] += d * 1.26f;
                    target.ankle[i] += d * 0.52f;
                    target.legOut[i] += d * 0.05f;
                    target.armOut[i] += d * 0.26f;
                    target.armSwing[i] -= d * 0.42f;
                    target.elbow[i] += d * 0.25f;
                }
                target.spineLean += d * 0.36f;
                target.headNod -= d * 0.20f;
            }
            break;
    }
    if (state != state_) {
        // The seat is another origin, so that change is at once.
        from_ = state_ < 0 || state == 9 || state_ == 9 ? target : pose_;
        state_ = state;
        sinceChange_ = 0.0f;
    }
    // The push of a jump and the first touch of the ground come fast.
    const float t = std::clamp(sinceChange_ / (state_ == 4 ? 0.09f : 0.13f), 0.0f, 1.0f);
    pose_ = mixPoses(from_, target, t * t * (3.0f - 2.0f * t));
    if (state_ == 4 && flip_) {
        // Once around. It ends well before the ground, so the feet land first.
        const float over = std::clamp((jumpWay_ - 0.10f) / 0.72f, 0.0f, 1.0f);
        turnOver_ = over * over * (3.0f - 2.0f * over) * 2.0f * kPi;
    } else if (turnOver_ > 0.0f) {
        // The ground came too early, for example on a hill: the rest of the turn goes fast.
        turnOver_ += stepSeconds * 22.0f;
        if (turnOver_ >= 2.0f * kPi) {
            turnOver_ = 0.0f;
        }
    }
    pose_.flip = std::remainder(turnOver_, 2.0f * kPi);
    pose_.breath = std::sin(seconds_ * (1.7f + std::min(speed, 7.0f) * 0.7f));
    pose_.bladeInHand = false;

    // Leans into curves and against a change of speed, like a real body has to.
    const float before = std::exp(-stepSeconds * 9.0f);
    if (stepSeconds > 1e-5f) {
        const float turned = std::remainder(player.heading() - heading_, 2.0f * kPi) / stepSeconds;
        const float faster = (speed - lastSpeed_) / stepSeconds;
        curve_ = curve_ * before + std::clamp(turned * speed * 0.0065f, -0.24f, 0.24f) * (1.0f - before);
        push_ = push_ * before + std::clamp(faster * 0.012f, -0.20f, 0.20f) * (1.0f - before);
    }
    heading_ = player.heading();
    lastSpeed_ = speed;
    if (player.travel() == Travel::kGround && player.stance() != Stance::kProne) {
        pose_.roll += curve_;
        pose_.sideLean += curve_ * 0.35f;
        pose_.spineLean += push_;
    }

    // Hands and weapon on top of what the legs do.
    const bool free = player.travel() == Travel::kGround || player.travel() == Travel::kAir;
    pose_.hipTurn = free ? hipTurn_ : 0.0f;
    const bool swims = player.travel() == Travel::kSwimming && hands.gun == kHarpoonId;
    pose_.held = free || swims ? hands.held : HeroPose::Held::kNothing;
    pose_.gun = hands.gun;
    pose_.backGun = free ? hands.backGun : hands.held == HeroPose::Held::kRifle ? hands.gun : hands.backGun;
    pose_.melee = free && hands.held == HeroPose::Held::kNothing ? hands.melee : kFistsId;
    pose_.draw = hands.draw;
    pose_.rifleOnBack = hands.rifleOnBack || (!free && !swims && hands.held == HeroPose::Held::kRifle);
    pose_.pack = player.travel() == Travel::kPlane ? 0 : hands.pack;
    pose_.packDesign = hands.packDesign;
    ready_ += ((hands.aiming ? 1.0f : 0.0f) - ready_) * std::min(1.0f, stepSeconds * 14.0f);
    // Fast guns shake quickly and a little, strong ones hit the shoulder once.
    const Gun& held = gunOf(hands.gun);
    float calm = 22.0f;
    pose_.push = 1.0f;
    switch (held.section) {
        case Section::kSMG: calm = 38.0f; pose_.push = 0.60f; break;
        case Section::kPistol: calm = 26.0f; pose_.push = 0.95f; break;
        case Section::kAR: calm = 26.0f; pose_.push = 1.10f; break;
        case Section::kLMG: calm = 24.0f; pose_.push = 1.25f; break;
        case Section::kDMR: calm = 17.0f; pose_.push = 1.80f; break;
        case Section::kSR: calm = 11.0f; pose_.push = 2.70f; break;
        case Section::kSG: calm = 12.0f; pose_.push = 3.00f; break;
        default: calm = held.damage > 60.0f ? 13.0f : 20.0f; pose_.push = held.damage > 60.0f ? 2.0f : 1.0f; break;
    }
    kick_ = hands.shot ? 1.0f : kick_ * std::exp(-stepSeconds * calm);
    sinceShot_ = hands.shot ? 0.0f : sinceShot_ + stepSeconds;
    pose_.pump = 0.0f;
    if ((held.section == Section::kSG || held.section == Section::kSR) && hands.reload <= 0.0f) {
        const float t = (sinceShot_ / held.secondsPerShot - 0.22f) / 0.48f;
        pose_.pump = t > 0.0f && t < 1.0f ? std::sin(t * kPi) : 0.0f;
    }
    pose_.ready = ready_;
    pose_.kick = kick_;
    pose_.reload = hands.reload;
    pose_.reloadStyle = hands.reloadStyle;
    pose_.sight = hands.sight;
    if (hands.reload > 0.0f && free && hands.held != HeroPose::Held::kNothing) {
        // The body turns so that both hands reach the weapon, and the eyes follow them.
        const float work = std::sin(hands.reload * kPi);
        pose_.spineTurn += (-0.42f - pose_.spineTurn) * std::min(1.0f, work * 2.0f);
        pose_.headNod += 0.16f * work;
    }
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
    if (pose_.melee != kFistsId) {
        // Ready in front of the body, also while running.
        pose_.elbow[1] = std::max(pose_.elbow[1], 0.95f);
        pose_.armOut[1] += 0.10f;
    }
    if (punch_ > 0.0f && free && pose_.melee != kFistsId) {
        // Up, then down across the body with all weight behind it.
        const float t = 1.0f - punch_;
        const float up = std::min(1.0f, t / 0.28f);
        const float down = std::clamp((t - 0.28f) / 0.30f, 0.0f, 1.0f);
        const float blend = std::min(1.0f, punch_ * 4.0f);
        const float fast = down * down * (3.0f - 2.0f * down);
        pose_.armSwing[1] += (2.55f * up - 2.05f * fast - pose_.armSwing[1]) * blend;
        pose_.elbow[1] += (0.95f - 0.75f * fast - pose_.elbow[1]) * blend;
        pose_.armOut[1] += (0.30f - 0.55f * fast - pose_.armOut[1]) * blend;
        pose_.armSwing[0] += (0.60f - 0.9f * fast - pose_.armSwing[0]) * blend;
        pose_.spineTurn += (-0.50f * up + 1.05f * fast) * blend;
        pose_.spineLean += (0.30f * fast - 0.10f * up) * blend;
    } else if (punch_ > 0.0f && free) {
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
    // Looking around a corner.
    lean_ += (hands.lean - lean_) * std::min(1.0f, stepSeconds * 21.0f);
    if (free && player.stance() != Stance::kProne) {
        pose_.sideLean += lean_ * 0.42f;
        pose_.roll += lean_ * 0.05f;
        pose_.headTurn *= 1.0f - std::fabs(lean_);
        const int outer = lean_ > 0.0f ? 1 : 0;
        pose_.legOut[outer] += std::fabs(lean_) * 0.16f;
    }

    pose_.inHand = -1;
    pose_.tip = 0.0f;
    // Bends down and reaches for something on the ground.
    pick_ = hands.picked ? 1.0f : std::max(0.0f, pick_ - stepSeconds * 2.5f);
    if (pick_ > 0.0f && free && player.stance() != Stance::kProne) {
        const float t = std::sin(std::min(1.0f, (1.0f - pick_) * 1.15f + 0.08f) * kPi);
        const float low = player.stance() == Stance::kCrouch ? 0.10f : 0.34f;
        pose_.hips.y -= low * t;
        pose_.spineLean += 0.72f * t;
        pose_.headNod -= 0.25f * t;
        for (int i = 0; i < 2; ++i) {
            const float bend = low * 2.6f * t;
            pose_.legSwing[i] += bend + (i == 0 ? 0.16f : -0.22f) * t;
            pose_.knee[i] += bend * 1.85f;
            pose_.ankle[i] = std::clamp(pose_.knee[i] - pose_.legSwing[i], -0.7f, 0.8f);
        }
        pose_.armSwing[1] += (1.05f - pose_.armSwing[1]) * t;
        pose_.elbow[1] += (0.12f - pose_.elbow[1]) * t;
        pose_.armOut[1] += (0.05f - pose_.armOut[1]) * t;
        // The weapon waits on the back.
        pose_.rifleOnBack = pose_.rifleOnBack || pose_.held == HeroPose::Held::kRifle;
        pose_.held = HeroPose::Held::kNothing;
    }
    // Medkit: both hands wind a bandage around the arm. Drink: head back and up to the mouth.
    const float heal = hands.healing != 0 && free ? 1.0f : 0.0f;
    heal_ += (heal - heal_) * std::min(1.0f, stepSeconds * 12.0f);
    if (hands.healing != 0) {
        healKind_ = hands.healing;
    }
    if (heal_ > 0.02f && free && pick_ <= 0.0f) {
        const auto set = [this](float& value, float to) { value += (to - value) * heal_; };
        const float wind = seconds_ * 9.0f;
        if (healKind_ == 1) {
            set(pose_.armSwing[0], 0.78f);
            set(pose_.armOut[0], -0.10f);
            set(pose_.elbow[0], 1.42f);
            set(pose_.armSwing[1], 0.92f + 0.16f * std::sin(wind));
            set(pose_.armOut[1], -0.28f + 0.10f * std::cos(wind));
            set(pose_.elbow[1], 1.52f + 0.22f * std::cos(wind));
            set(pose_.spineLean, 0.22f);
            set(pose_.headNod, 0.34f);
            set(pose_.headTurn, 0.22f);
        } else {
            const float sip = 0.5f + 0.5f * std::sin(seconds_ * 7.0f);
            set(pose_.armSwing[1], 1.02f);
            set(pose_.armOut[1], -0.12f);
            set(pose_.elbow[1], 2.12f);
            set(pose_.headNod, -0.32f - 0.08f * sip);
            set(pose_.spineLean, -0.08f);
            pose_.tip = heal_ * (1.35f + 0.25f * sip);
            pose_.inHand = kDrinkGear;
        }
        pose_.rifleOnBack = pose_.rifleOnBack || pose_.held == HeroPose::Held::kRifle;
        pose_.held = HeroPose::Held::kNothing;
    }

    // Another weapon: the old one goes down, the new one comes up.
    const int gun = hands.held == HeroPose::Held::kNothing ? -1 - hands.melee : hands.gun;
    if (gun != lastGun_) {
        switch_ = lastGun_ == -1 && gun < 0 ? 0.0f : 1.0f;
        lastGun_ = gun;
    }
    switch_ = std::max(0.0f, switch_ - stepSeconds * 3.4f);
    pose_.lower = switch_ * switch_ * (3.0f - 2.0f * switch_);
    if (switch_ > 0.0f && free && pose_.held == HeroPose::Held::kNothing && pose_.melee != kFistsId) {
        // Pulls it from the back over the shoulder.
        const float t = pose_.lower;
        pose_.armSwing[1] += (2.75f - pose_.armSwing[1]) * t;
        pose_.elbow[1] += (1.9f - pose_.elbow[1]) * t;
    }
    // A wound throws the upper body back for a moment.
    hit_ = hands.hurt ? 1.0f : std::max(0.0f, hit_ - stepSeconds * 3.6f);
    if (hit_ > 0.0f && free) {
        const float t = std::sin(hit_ * kPi * 0.5f) * hit_;
        pose_.spineLean -= 0.26f * t;
        pose_.spineTurn += 0.22f * t;
        pose_.headNod += 0.24f * t;
        pose_.hips.y -= 0.035f * t;
        for (int i = 0; i < 2; ++i) {
            pose_.legSwing[i] += 0.09f * t;
            pose_.knee[i] += 0.18f * t;
        }
    }
    // The winner lifts one fist, then both arms, and bounces.
    joy_ += ((hands.won && free && player.stance() == Stance::kStand ? 1.0f : 0.0f) - joy_) * std::min(1.0f, stepSeconds * 5.0f);
    if (joy_ > 0.02f && speed < 1.0f) {
        const float beat = seconds_ * 5.2f;
        const float bounce = std::max(0.0f, std::sin(beat));
        const float both = 0.5f + 0.5f * std::sin(seconds_ * 1.3f);
        const auto set = [this](float& value, float to) { value += (to - value) * joy_; };
        set(pose_.armSwing[1], 2.75f + 0.18f * std::sin(beat));
        set(pose_.armOut[1], 0.28f);
        set(pose_.elbow[1], 0.35f + 0.5f * bounce);
        set(pose_.armSwing[0], 0.35f + 2.35f * both);
        set(pose_.armOut[0], 0.42f);
        set(pose_.elbow[0], 1.10f - 0.70f * both);
        set(pose_.spineLean, -0.10f);
        set(pose_.headNod, -0.20f);
        pose_.hips.y += 0.05f * bounce * joy_;
        for (int i = 0; i < 2; ++i) {
            pose_.ankle[i] -= 0.35f * bounce * joy_;
        }
        pose_.rifleOnBack = pose_.rifleOnBack || pose_.held == HeroPose::Held::kRifle;
        pose_.held = HeroPose::Held::kNothing;
    }

    // A dance takes over the whole body, the weapon waits on the back.
    const bool dances = hands.dance >= 0 && free && player.travel() == Travel::kGround;
    dance_ += ((dances ? 1.0f : 0.0f) - dance_) * std::min(1.0f, stepSeconds * (dances ? 7.0f : 13.0f));
    if (dances) {
        danced_ = dancePose(static_cast<std::size_t>(hands.dance), hands.danced);
    } else if (dance_ < 0.02f || !free) {
        dance_ = 0.0f;
    }
    pose_.spin = 0.0f;
    pose_.dancing = dance_ > 0.1f;
    if (dance_ > 0.0f) {
        const HeroPose body = mixPoses(pose_, danced_, dance_);
        pose_.hips = body.hips;
        pose_.hipsLean = body.hipsLean;
        pose_.roll = body.roll;
        pose_.hipTurn = body.hipTurn;
        pose_.sideLean = body.sideLean;
        pose_.spineLean = body.spineLean;
        pose_.spineTurn = body.spineTurn;
        pose_.headTurn = body.headTurn;
        pose_.headNod = body.headNod;
        for (int i = 0; i < 2; ++i) {
            pose_.armSwing[i] = body.armSwing[i];
            pose_.armOut[i] = body.armOut[i];
            pose_.elbow[i] = body.elbow[i];
            pose_.twist[i] = body.twist[i];
            pose_.legSwing[i] = body.legSwing[i];
            pose_.legOut[i] = body.legOut[i];
            pose_.knee[i] = body.knee[i];
            pose_.ankle[i] = body.ankle[i];
        }
        // The shorter way back to where the body looked before.
        pose_.spin = std::remainder(danced_.spin, 2.0f * kPi) * dance_;
        pose_.rifleOnBack = pose_.rifleOnBack || pose_.held == HeroPose::Held::kRifle;
        if (hands.held == HeroPose::Held::kRifle) {
            pose_.backGun = hands.gun;
        }
        pose_.held = HeroPose::Held::kNothing;
        pose_.melee = kFistsId;
        pose_.gripping = false;
        pose_.lower = 0.0f;
    } else {
        pose_.twist[0] = pose_.twist[1] = 0.0f;
    }

    // Models from a file have clips for all of this.
    using character::Action;
    Action action = Action::kIdle;
    if (hands.dead) {
        action = Action::kDeath;
    } else if (joy_ > 0.5f) {
        action = Action::kVictory;
    } else if (hit_ > 0.4f) {
        action = Action::kHit;
    } else if (punch_ > 0.0f || throw_ > 0.0f) {
        action = Action::kAttack;
    } else if (state_ == 1) {
        action = Action::kFall;
    } else if (state_ == 3) {
        action = Action::kSwim;
    } else if (state_ == 4) {
        action = player.velocity().y > 0.0f ? Action::kJump : Action::kFall;
    } else if (state_ == 9) {
        action = Action::kRide;
    } else if (state_ == 8) {
        action = Action::kSlide;
    } else if (state_ == 5 || state_ == 11) {
        action = Action::kCrouch;
    } else if (state_ == 6) {
        action = Action::kProne;
    } else if (hands.reload > 0.0f) {
        action = Action::kReload;
    } else if (switch_ > 0.3f) {
        action = Action::kSwitch;
    } else if (speed > 0.6f) {
        action = speed > 6.2f ? Action::kSprint : speed > 2.6f ? Action::kRun : Action::kWalk;
    } else if (player.sinceLanding() < 0.25f) {
        action = Action::kLand;
    } else if (hands.aiming) {
        action = Action::kAim;
    }
    since_ += stepSeconds;
    if (action != action_) {
        before_ = action_;
        action_ = action;
        since_ = 0.0f;
    }
    pose_.action = action_;
    pose_.before = before_;
    pose_.since = since_;

    // Air pushes hair and clothes to the back, a curve to the side and a fall upwards.
    const bool drives = player.travel() == Travel::kDriving;
    const float air = drives ? std::min(1.0f, player.speed() * 0.05f) : std::min(1.0f, speed / 7.5f);
    const float rise = player.travel() == Travel::kGround || drives ? 0.0f : std::clamp(-player.velocity().y * 0.055f, -0.25f, 1.3f);
    pose_.pace = air;
    pose_.gait = legs_;
    pose_.jumping = state_ == 4;
    pose_.stepping = player.travel() == Travel::kGround && state_ == 7 ? std::min(1.0f, speed / 6.0f) : 0.0f;
    pose_.magic = 0.30f + 0.7f * dance_;
    pose_.seconds = seconds_;
    sway_.update(air * (backwards_ ? -0.25f : 1.0f), -curve_ * 1.8f, rise, skirtOf(pose_).lower, seconds_, stepSeconds);
    pose_.sway = sway_;
    pose_.face = character::livingFace(seconds_, 1);
    pose_.face.brow -= 0.7f * ready_;
    pose_.face.smile += 0.5f * std::max(joy_, dance_) - 0.5f * ready_ - 1.0f * hit_;
    pose_.face.brow -= 0.8f * hit_;
    pose_.face.blink = std::max(pose_.face.blink, hands.dead ? 1.0f : hands.low ? 0.55f : 0.75f * hit_);
    pose_.face.open = std::max(0.6f * joy_, 0.7f * hit_);
    return pose_;
}

}  // namespace totoyo
