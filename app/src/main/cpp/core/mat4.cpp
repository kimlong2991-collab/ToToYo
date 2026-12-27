#include "core/mat4.h"

#include <cmath>

namespace totoyo {

Mat4 Mat4::identity() {
    return scaling({1.0f, 1.0f, 1.0f});
}

Mat4 Mat4::translation(Vec3 offset) {
    Mat4 result = identity();
    result.m[12] = offset.x;
    result.m[13] = offset.y;
    result.m[14] = offset.z;
    return result;
}

Mat4 Mat4::scaling(Vec3 factors) {
    Mat4 result;
    result.m[0] = factors.x;
    result.m[5] = factors.y;
    result.m[10] = factors.z;
    result.m[15] = 1.0f;
    return result;
}

Mat4 Mat4::rotationX(float radians) {
    Mat4 result = identity();
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    result.m[5] = c;
    result.m[6] = s;
    result.m[9] = -s;
    result.m[10] = c;
    return result;
}

Mat4 Mat4::rotationY(float radians) {
    Mat4 result = identity();
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    result.m[0] = c;
    result.m[2] = -s;
    result.m[8] = s;
    result.m[10] = c;
    return result;
}

Mat4 Mat4::rotationZ(float radians) {
    Mat4 result = identity();
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    result.m[0] = c;
    result.m[1] = s;
    result.m[4] = -s;
    result.m[5] = c;
    return result;
}

Mat4 Mat4::perspective(float verticalRadians, float aspect, float zNear, float zFar) {
    Mat4 result;
    const float f = 1.0f / std::tan(verticalRadians * 0.5f);
    result.m[0] = f / aspect;
    result.m[5] = f;
    result.m[10] = (zFar + zNear) / (zNear - zFar);
    result.m[11] = -1.0f;
    result.m[14] = 2.0f * zFar * zNear / (zNear - zFar);
    return result;
}

Mat4 Mat4::lookAt(Vec3 eye, Vec3 target, Vec3 up) {
    const Vec3 forward = normalize(target - eye);
    const Vec3 right = normalize(cross(forward, up), {1.0f, 0.0f, 0.0f});
    const Vec3 trueUp = cross(right, forward);
    Mat4 result = identity();
    result.m[0] = right.x;
    result.m[4] = right.y;
    result.m[8] = right.z;
    result.m[1] = trueUp.x;
    result.m[5] = trueUp.y;
    result.m[9] = trueUp.z;
    result.m[2] = -forward.x;
    result.m[6] = -forward.y;
    result.m[10] = -forward.z;
    result.m[12] = -dot(right, eye);
    result.m[13] = -dot(trueUp, eye);
    result.m[14] = dot(forward, eye);
    return result;
}

Vec3 Mat4::transformPoint(Vec3 p) const {
    return transformDirection(p) + Vec3{m[12], m[13], m[14]};
}

Vec3 Mat4::transformDirection(Vec3 d) const {
    return {m[0] * d.x + m[4] * d.y + m[8] * d.z, m[1] * d.x + m[5] * d.y + m[9] * d.z,
            m[2] * d.x + m[6] * d.y + m[10] * d.z};
}

Mat4 operator*(const Mat4& a, const Mat4& b) {
    Mat4 result;
    for (int column = 0; column < 4; ++column) {
        for (int row = 0; row < 4; ++row) {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k) {
                sum += a.at(row, k) * b.at(k, column);
            }
            result.m[static_cast<std::size_t>(column * 4 + row)] = sum;
        }
    }
    return result;
}

}  // namespace totoyo
