#pragma once

#include <algorithm>
#include <cstdint>

#include "core/vec3.h"

namespace totoyo {

// 8-bit color. In 3D meshes, a is not opacity but how much the surface glows by itself.
struct Color {
    uint8_t r = 255;
    uint8_t g = 255;
    uint8_t b = 255;
    uint8_t a = 255;

    Color withAlpha(float alpha) const {
        return {r, g, b, static_cast<uint8_t>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f + 0.5f)};
    }
    Vec3 toVec3() const {
        return {static_cast<float>(r) / 255.0f, static_cast<float>(g) / 255.0f,
                static_cast<float>(b) / 255.0f};
    }
};

// rgb(0xFFC61A) is an opaque color.
constexpr Color rgb(uint32_t hex) {
    return {static_cast<uint8_t>(hex >> 16), static_cast<uint8_t>(hex >> 8),
            static_cast<uint8_t>(hex), 255};
}

inline Color mix(Color a, Color b, float t) {
    const auto channel = [t](uint8_t from, uint8_t to) {
        return static_cast<uint8_t>(static_cast<float>(from) +
                                    (static_cast<float>(to) - static_cast<float>(from)) * t + 0.5f);
    };
    return {channel(a.r, b.r), channel(a.g, b.g), channel(a.b, b.b), channel(a.a, b.a)};
}

}  // namespace totoyo
