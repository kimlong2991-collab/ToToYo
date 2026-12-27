#pragma once

#include <array>

#include "core/mat4.h"
#include "game/catalog.h"
#include "render/mesh.h"
#include "render/scene_renderer.h"

namespace totoyo {

// Joint angles in radians. X swings forward and back, Z swings out to the side.
struct HeroPose {
    Vec3 hips{0.0f, 0.93f, 0.0f};
    float hipsLean = 0.0f;
    float spineLean = 0.0f;
    float spineTurn = 0.0f;
    float headTurn = 0.0f;
    float headNod = 0.0f;
    // Index 0 is the hero's left side, 1 is the right side.
    float armSwing[2] = {0.0f, 0.0f};
    float armOut[2] = {0.12f, 0.12f};
    float elbow[2] = {0.2f, 0.2f};
    float legSwing[2] = {0.0f, 0.0f};
    float legOut[2] = {0.05f, 0.05f};
    float knee[2] = {0.0f, 0.0f};
    float breath = 0.0f;
    bool bladeInHand = true;  // otherwise it is worn on the back
};

// The player's character: stiff parts moved by joints, so any pose or animation is possible.
class Hero {
public:
    void build(const Item& outfit, const Item& blade);
    void destroy();
    void draw(SceneRenderer& renderer, const Mat4& place, const HeroPose& pose) const;

private:
    enum Part { kHips, kChest, kHead, kUpperArmLeft, kUpperArmRight, kForearmLeft, kForearmRight,
                kThighLeft, kThighRight, kShinLeft, kShinRight, kScarf, kHilt, kEdge, kPartCount };

    std::array<Mesh, kPartCount> parts_;
    Vec3 bladeLight_;
};

}  // namespace totoyo
