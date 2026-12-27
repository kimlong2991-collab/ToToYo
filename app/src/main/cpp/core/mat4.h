#pragma once

#include <array>
#include <cstddef>

#include "core/vec3.h"

namespace totoyo {

// 4x4 matrix in column-major order, the layout OpenGL expects.
struct Mat4 {
    std::array<float, 16> m{};

    static Mat4 identity();
    static Mat4 translation(Vec3 offset);
    static Mat4 scaling(Vec3 factors);
    static Mat4 rotationX(float radians);
    static Mat4 rotationY(float radians);
    static Mat4 rotationZ(float radians);
    static Mat4 perspective(float verticalRadians, float aspect, float zNear, float zFar);
    static Mat4 lookAt(Vec3 eye, Vec3 target, Vec3 up);

    float at(int row, int column) const { return m[static_cast<std::size_t>(column * 4 + row)]; }
    const float* data() const { return m.data(); }

    Vec3 transformPoint(Vec3 p) const;
    Vec3 transformDirection(Vec3 d) const;
};

// a * b applies b first, then a.
Mat4 operator*(const Mat4& a, const Mat4& b);

}  // namespace totoyo
