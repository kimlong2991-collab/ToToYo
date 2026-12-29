#pragma once

#include <array>

#include "render/mesh.h"
#include "render/scene_renderer.h"
#include "world/world_map.h"

namespace totoyo {

// Leaves of doors in four looks, and what hangs in the frame after one was broken.
class DoorModels {
public:
    static constexpr std::size_t kStyles = 4;
    void build();
    // open goes from 0 (closed) to 1.
    void draw(SceneRenderer& renderer, const Door& door, DoorState state, float open) const;

private:
    // One wide and one high. The hinge is at x = 0, the thickness is real.
    std::array<Mesh, kStyles> leaves_;
    std::array<Mesh, kStyles> rests_;
};

}  // namespace totoyo
