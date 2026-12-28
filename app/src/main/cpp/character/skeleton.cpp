#include "character/skeleton.h"

#include <algorithm>
#include <cmath>

namespace totoyo::character {

Mat4 inverseOf(const Mat4& m) {
    const Vec3 x{m.m[0], m.m[1], m.m[2]};
    const Vec3 y{m.m[4], m.m[5], m.m[6]};
    const Vec3 z{m.m[8], m.m[9], m.m[10]};
    const Vec3 t{m.m[12], m.m[13], m.m[14]};
    const Vec3 a = cross(y, z);
    const Vec3 b = cross(z, x);
    const Vec3 c = cross(x, y);
    const float size = dot(x, a);
    const float k = std::fabs(size) > 1e-12f ? 1.0f / size : 0.0f;
    Mat4 r = Mat4::identity();
    const Vec3 rows[3] = {a * k, b * k, c * k};
    for (std::size_t i = 0; i < 3; ++i) {
        r.m[i] = rows[i].x;
        r.m[4 + i] = rows[i].y;
        r.m[8 + i] = rows[i].z;
        r.m[12 + i] = -dot(rows[i], t);
    }
    return r;
}

Rest restOf(float shoulder) {
    Rest rest;
    const auto set = [&](int bone, const Mat4& m) { rest.bones[static_cast<std::size_t>(bone)] = m; };
    const auto at = [&](int bone) -> const Mat4& { return rest.bones[static_cast<std::size_t>(bone)]; };
    const auto move = [](float x, float y, float z) { return Mat4::translation({x, y, z}); };
    set(kHips, move(0.0f, 0.93f, 0.0f));
    set(kChest, move(0.0f, 0.975f, 0.0f));
    set(kHead, move(0.0f, 1.347f, 0.0f) * Mat4::scaling({kHeadScale, kHeadScale, kHeadScale}));
    for (int side = 0; side < 2; ++side) {
        const float sign = side == 0 ? 1.0f : -1.0f;
        set(kUpperArmLeft + side, move(shoulder * sign, 1.360f, 0.0f));
        set(kForearmLeft + side, move(shoulder * sign, 1.360f - kUpperArmLength, 0.0f));
        set(kSleeveLeft + side, move(shoulder * sign, 1.360f - kUpperArmLength, 0.0f));
        set(kThighLeft + side, move(0.092f * sign, 0.90f, 0.0f));
        set(kShinLeft + side, move(0.092f * sign, 0.90f - kThighLength, 0.0f));
        set(kFootLeft + side, move(0.092f * sign, 0.90f - kThighLength - kShinLength, 0.0f));
        const Vec3 lock{kLockRoot.x * sign, kLockRoot.y, kLockRoot.z};
        set(kLockLeft0 + side * 2, at(kHead) * Mat4::translation(lock));
        set(kLockLeft1 + side * 2, at(kLockLeft0 + side * 2) * move(0.0f, -kLockStep, 0.0f));
        for (int back = 0; back < 2; ++back) {
            set(kSkirtFrontLeft0 + side + back * 2, at(kHips));
            set(kSkirtFrontLeft1 + side + back * 2, at(kHips) * move(0.0f, -kSkirtStep, 0.0f));
        }
    }
    for (int i = 0; i < 4; ++i) {
        const auto k = static_cast<float>(i);
        set(kHair0 + i, at(kHead) * Mat4::translation(kHairRoot) * move(0.0f, -kHairStep * k, 0.0f));
        set(kTail0 + i, at(kHead) * Mat4::translation(kKnot) * move(0.0f, -kTailStep * k, 0.0f));
    }
    for (int i = 0; i < 3; ++i) {
        set(kRibbon0 + i, at(kHead) * Mat4::translation(kKnot) * move(0.0f, -kRibbonStep * static_cast<float>(i), -0.028f));
    }
    for (std::size_t i = 0; i < kBoneCount; ++i) {
        rest.inverse[i] = inverseOf(rest.bones[i]);
    }
    return rest;
}

void Sway::update(float back, float side, float lift, const std::array<float, 4>& legs, float seconds, float step) {
    if (!alive) {
        alive = true;
        for (std::size_t i = 0; i < kLinks; ++i) {
            hairBack[i] = back;
            hairSide[i] = side;
        }
        skirt = legs;
    }
    // Small steps keep springs calm at any frame rate.
    const int parts = std::clamp(static_cast<int>(std::ceil(step / 0.012f)), 1, 6);
    const float dt = std::min(step, 0.072f) / static_cast<float>(parts);
    const auto spring = [dt](float* angle, float* speed, float to, float hard, float calm) {
        *speed += ((to - *angle) * hard - *speed * calm) * dt;
        *angle = std::clamp(*angle + *speed * dt, -1.9f, 1.9f);
    };
    for (int part = 0; part < parts; ++part) {
        for (std::size_t i = 0; i < kLinks; ++i) {
            const auto k = static_cast<float>(i);
            const float gust = (0.05f + 0.22f * std::fabs(back)) * std::sin(seconds * (2.1f + std::fabs(back) * 6.0f) - k * 0.95f);
            // Every link hangs from the one before it and is slower.
            const float to = back * (0.62f - 0.10f * k) + lift * (0.30f + 0.30f * k) + gust * (0.35f + 0.25f * k);
            spring(&hairBack[i], &hairBackSpeed[i], to, 92.0f - 17.0f * k, 9.0f - 1.2f * k);
            spring(&hairSide[i], &hairSideSpeed[i], side * (0.45f + 0.22f * k) + 0.4f * gust * std::sin(seconds * 1.3f + k), 80.0f - 15.0f * k, 8.0f - 1.0f * k);
        }
        for (std::size_t i = 0; i < 4; ++i) {
            const float flutter = (0.03f + 0.10f * std::fabs(back)) * std::sin(seconds * (2.4f + 5.0f * std::fabs(back)) + static_cast<float>(i) * 1.7f);
            const float to = legs[i] + (i < 2 ? 0.10f : 0.55f) * back + lift * 0.5f + flutter;
            spring(&skirt[i], &skirtSpeed[i], to, 120.0f, 11.0f);
        }
    }
}

Expression livingFace(float seconds, int who) {
    Expression e;
    const auto w = static_cast<float>(who);
    // A blink every few seconds, now and then two in a row.
    const float t = seconds * 0.27f + w * 0.37f;
    const float round = std::floor(t);
    const float wild = std::sin(round * 12.9898f + w * 4.1f) * 43758.547f;
    const float chance = wild - std::floor(wild);
    const float since = (t - round) / 0.27f - chance * 1.8f;
    const auto lid = [](float s) { return s < 0.0f || s > 0.20f ? 0.0f : s < 0.07f ? s / 0.07f : 1.0f - (s - 0.07f) / 0.13f; };
    e.blink = std::max(lid(since), chance > 0.7f ? lid(since - 0.32f) : 0.0f);
    // The eyes jump to a new place and rest there.
    const float g = std::floor(seconds * 0.55f + w * 1.7f);
    const float a = std::sin(g * 78.233f + w) * 0.5f;
    const float b = std::sin(g * 39.425f + w * 2.0f) * 0.5f;
    const float soft = std::min(1.0f, (seconds * 0.55f + w * 1.7f - g) * 14.0f);
    const float g0 = g - 1.0f;
    e.lookX = (std::sin(g0 * 78.233f + w) * 0.5f) * (1.0f - soft) + a * soft;
    e.lookY = 0.5f * ((std::sin(g0 * 39.425f + w * 2.0f) * 0.5f) * (1.0f - soft) + b * soft);
    e.smile = 0.35f + 0.30f * std::sin(seconds * 0.31f + w);
    e.brow = 0.12f * std::sin(seconds * 0.23f + w * 2.0f);
    return e;
}

}  // namespace totoyo::character
