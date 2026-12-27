#pragma once

#include <cmath>

namespace totoyo {

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }

inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float length(Vec3 a) { return std::sqrt(dot(a, a)); }
// Returns fallback for a vector too short to have a direction.
inline Vec3 normalize(Vec3 a, Vec3 fallback = {0.0f, 1.0f, 0.0f}) {
    const float size = length(a);
    return size > 1e-7f ? a * (1.0f / size) : fallback;
}
inline Vec3 mix(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }

}  // namespace totoyo
