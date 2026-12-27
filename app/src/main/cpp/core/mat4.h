#pragma once

#include <array>
#include <cstddef>

namespace totoyo {

// 4x4 matrix in column-major order, the layout OpenGL expects.
struct Mat4 {
    std::array<float, 16> m{};

    static Mat4 identity();
    static Mat4 orthographic(float left, float right, float bottom, float top, float zNear,
                             float zFar);
    static Mat4 rotationZ(float radians);

    float at(int row, int column) const { return m[static_cast<std::size_t>(column * 4 + row)]; }
    const float* data() const { return m.data(); }
};

// a * b applies b first, then a.
Mat4 operator*(const Mat4& a, const Mat4& b);

}  // namespace totoyo
