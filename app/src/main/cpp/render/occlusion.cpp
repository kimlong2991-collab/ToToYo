#include "render/occlusion.h"

#include <algorithm>
#include <cmath>

namespace totoyo {
namespace {

constexpr float kClose = 0.25f;  // the camera sees nothing nearer than this

float part(const Vec3& v, int axis) { return axis == 0 ? v.x : axis == 1 ? v.y : v.z; }

}  // namespace

void Occlusion::begin(const View& view) {
    view_ = view;
    if (walls_) {
        near_.fill(0.0f);
        walls_ = false;
    }
}

float Occlusion::worth(Vec3 low, Vec3 high) const {
    const Vec3 size = high - low;
    const Vec3 to = (low + high) * 0.5f - view_.eye;
    const Vec3 nearest{std::clamp(view_.eye.x, low.x, high.x), std::clamp(view_.eye.y, low.y, high.y),
                       std::clamp(view_.eye.z, low.z, high.z)};
    if (dot(to, view_.forward) < -length(size) * 0.5f) {
        return 0.0f;
    }
    const Vec3 way = nearest - view_.eye;
    const float far = std::max(0.3f, length(way));
    const float area = size.y * size.z * std::fabs(way.x) + size.x * size.z * std::fabs(way.y) + size.x * size.y * std::fabs(way.z);
    return area / (far * far * far);
}

void Occlusion::add(Vec3 low, Vec3 high) {
    constexpr float kSkin = 0.02f;
    const Vec3 eye = view_.eye;
    if (eye.x > low.x - kSkin && eye.x < high.x + kSkin && eye.y > low.y - kSkin && eye.y < high.y + kSkin &&
        eye.z > low.z - kSkin && eye.z < high.z + kSkin) {
        return;
    }
    for (int axis = 0; axis < 3; ++axis) {
        if (part(eye, axis) < part(low, axis)) {
            face(axis, part(low, axis), low, high);
        } else if (part(eye, axis) > part(high, axis)) {
            face(axis, part(high, axis), low, high);
        }
    }
}

void Occlusion::face(int axis, float plane, Vec3 low, Vec3 high) {
    // Corners as seen from the camera: right, up and depth.
    Vec3 ring[8];
    int count = 0;
    for (int i = 0; i < 4; ++i) {
        const bool a = i == 1 || i == 2;
        const bool b = i >= 2;
        const Vec3 corner = axis == 0   ? Vec3{plane, a ? high.y : low.y, b ? high.z : low.z}
                            : axis == 1 ? Vec3{a ? high.x : low.x, plane, b ? high.z : low.z}
                                        : Vec3{a ? high.x : low.x, b ? high.y : low.y, plane};
        const Vec3 to = corner - view_.eye;
        ring[count++] = {dot(to, view_.right), dot(to, view_.up), dot(to, view_.forward)};
    }
    // Cut away what is behind the camera.
    Vec3 cut[8];
    int left = 0;
    for (int i = 0; i < count; ++i) {
        const Vec3 a = ring[i];
        const Vec3 b = ring[(i + 1) % count];
        if (a.z >= kClose) {
            cut[left++] = a;
        }
        if ((a.z >= kClose) != (b.z >= kClose)) {
            cut[left++] = mix(a, b, (kClose - a.z) / (b.z - a.z));
        }
    }
    if (left < 3) {
        return;
    }
    float x[8];
    float y[8];
    float top = 1e9f;
    float bottom = -1e9f;
    for (int i = 0; i < left; ++i) {
        x[i] = (cut[i].x / (cut[i].z * view_.tanX) + view_.shiftX + 1.0f) * 0.5f * kWidth;
        y[i] = (cut[i].y / (cut[i].z * view_.tanY) + view_.shiftY + 1.0f) * 0.5f * kHeight;
        top = std::min(top, y[i]);
        bottom = std::max(bottom, y[i]);
    }
    const int firstRow = std::max(0, static_cast<int>(std::ceil(std::max(top, -1.0f) - 0.5f)));
    const int lastRow = std::min(kHeight - 1, static_cast<int>(std::floor(std::min(bottom, kHeight + 1.0f) - 0.5f)));
    // On a flat wall 1 / depth changes evenly over the picture.
    const float away = 1.0f / (plane - part(view_.eye, axis));
    const float stepX = part(view_.right, axis) * view_.tanX * 2.0f / kWidth * away;
    const float stepY = part(view_.up, axis) * view_.tanY * 2.0f / kHeight * away;
    const float corner = (part(view_.forward, axis) + part(view_.right, axis) * view_.tanX * (0.5f * 2.0f / kWidth - 1.0f - view_.shiftX) +
                          part(view_.up, axis) * view_.tanY * (0.5f * 2.0f / kHeight - 1.0f - view_.shiftY)) *
                         away;
    for (int row = firstRow; row <= lastRow; ++row) {
        const float middle = static_cast<float>(row) + 0.5f;
        float from = 1e9f;
        float to = -1e9f;
        for (int i = 0; i < left; ++i) {
            const int next = (i + 1) % left;
            if ((y[i] <= middle) == (y[next] <= middle)) {
                continue;
            }
            const float at = x[i] + (x[next] - x[i]) * (middle - y[i]) / (y[next] - y[i]);
            from = std::min(from, at);
            to = std::max(to, at);
        }
        if (from > to) {
            continue;
        }
        const int first = std::max(0, static_cast<int>(std::ceil(std::max(from, -1.0f) - 0.5f)));
        const int last = std::min(kWidth, static_cast<int>(std::ceil(std::min(to, kWidth + 1.0f) - 0.5f)));
        float* line = &near_[static_cast<std::size_t>(row * kWidth)];
        const float start = corner + stepY * static_cast<float>(row);
        for (int column = first; column < last; ++column) {
            line[column] = std::max(line[column], start + stepX * static_cast<float>(column));
        }
        walls_ = true;
    }
}

bool Occlusion::visible(Vec3 low, Vec3 high) const {
    // The box in the directions of the camera, without looking at each corner.
    const Vec3 half = (high - low) * 0.5f;
    const Vec3 to = low + half - view_.eye;
    const auto reach = [&](const Vec3& way) { return std::fabs(way.x) * half.x + std::fabs(way.y) * half.y + std::fabs(way.z) * half.z; };
    const float depth = dot(to, view_.forward);
    const float deep = reach(view_.forward);
    if (depth + deep < kClose) {
        return false;
    }
    const float nearest = depth - deep;
    if (nearest < kClose) {
        // Around or beside the camera. Only a coarse look at the sides.
        const Vec3 rightSide = view_.right - view_.forward * (view_.tanX * (1.0f + std::fabs(view_.shiftX)));
        const Vec3 leftSide = view_.right * -1.0f - view_.forward * (view_.tanX * (1.0f + std::fabs(view_.shiftX)));
        return dot(to, rightSide) - reach(rightSide) < 0.0f && dot(to, leftSide) - reach(leftSide) < 0.0f;
    }
    float x0 = 1e9f;
    float x1 = -1e9f;
    float y0 = 1e9f;
    float y1 = -1e9f;
    for (int i = 0; i < 8; ++i) {
        const Vec3 corner = to + Vec3{(i & 1) != 0 ? half.x : -half.x, (i & 2) != 0 ? half.y : -half.y, (i & 4) != 0 ? half.z : -half.z};
        const float over = 1.0f / dot(corner, view_.forward);
        const float x = dot(corner, view_.right) * over;
        const float y = dot(corner, view_.up) * over;
        x0 = std::min(x0, x);
        x1 = std::max(x1, x);
        y0 = std::min(y0, y);
        y1 = std::max(y1, y);
    }
    const auto column = [&](float x) { return (x / view_.tanX + view_.shiftX + 1.0f) * 0.5f * kWidth; };
    const auto line = [&](float y) { return (y / view_.tanY + view_.shiftY + 1.0f) * 0.5f * kHeight; };
    x0 = column(x0);
    x1 = column(x1);
    y0 = line(y0);
    y1 = line(y1);
    if (x1 < 0.0f || y1 < 0.0f || x0 > kWidth || y0 > kHeight) {
        return false;
    }
    if (!walls_) {
        return true;
    }
    // One step more on every side, because the picture is coarse.
    const int first = std::max(0, static_cast<int>(x0) - 1);
    const int last = std::min(kWidth - 1, static_cast<int>(std::min(x1, kWidth + 1.0f)) + 1);
    const int firstRow = std::max(0, static_cast<int>(y0) - 1);
    const int lastRow = std::min(kHeight - 1, static_cast<int>(std::min(y1, kHeight + 1.0f)) + 1);
    const float thing = 1.02f / nearest;
    for (int row = firstRow; row <= lastRow; ++row) {
        const float* walls = &near_[static_cast<std::size_t>(row * kWidth)];
        for (int c = first; c <= last; ++c) {
            if (walls[c] < thing) {
                return true;
            }
        }
    }
    return false;
}

}  // namespace totoyo
