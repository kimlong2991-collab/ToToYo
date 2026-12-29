#pragma once

#include <array>
#include <vector>

#include "core/mat4.h"

namespace totoyo {

// Knows what is hidden behind walls, so it does not have to be drawn at all.
//
// Big solid boxes near the camera are painted into a very small depth picture on the CPU. A thing
// is hidden when everything in its part of that picture is nearer than the thing. This needs
// nothing from the graphics chip, so the answer is there at once and nothing pops up late.
class Occlusion {
public:
    static constexpr int kWidth = 256;
    static constexpr int kHeight = 116;

    struct View {
        Vec3 eye;
        Vec3 forward;
        Vec3 right;
        Vec3 up;
        float tanX = 1.0f;  // half the picture at 1 meter
        float tanY = 1.0f;
        float shiftX = 0.0f;
        float shiftY = 0.0f;
    };

    // Forgets all walls. Until some are added only the edges of the picture hide things.
    void begin(const View& view);
    // A solid box. Boxes around the eye hide nothing.
    void add(Vec3 low, Vec3 high);
    // False if nothing of the box can be seen.
    bool visible(Vec3 low, Vec3 high) const;
    // How much of the picture the box fills, about. For choosing the best walls.
    float worth(Vec3 low, Vec3 high) const;

private:
    void face(int axis, float plane, Vec3 low, Vec3 high);

    View view_;
    bool walls_ = false;
    // 1 / depth of the nearest wall. 0 is the open sky.
    std::array<float, static_cast<std::size_t>(kWidth * kHeight)> near_{};
};

}  // namespace totoyo
