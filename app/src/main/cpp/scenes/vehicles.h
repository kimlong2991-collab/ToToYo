#pragma once

#include <array>

#include "render/mesh.h"
#include "render/scene_renderer.h"
#include "world/vehicle.h"

namespace totoyo {

// Models of the car and the motorcycle, both original designs.
class VehicleModels {
public:
    static constexpr int kPaints = 4;
    void build();
    void draw(SceneRenderer& renderer, const Vehicle& vehicle) const;
    // The wind shield. Call after everything solid.
    void drawGlass(SceneRenderer& renderer, const Vehicle& vehicle) const;

private:
    std::array<Mesh, kPaints> carBody_;
    std::array<Mesh, kPaints> bikeBody_;
    std::array<Mesh, kPaints> bikeFront_;
    Mesh carWheel_;
    Mesh carSteering_;
    Mesh carGlass_;
    Mesh bikeWheel_;
};

}  // namespace totoyo
