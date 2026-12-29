#pragma once

#include <array>

#include "render/mesh.h"
#include "render/scene_renderer.h"
#include "world/vehicle.h"

namespace totoyo {

// Models of the car, the motorcycle and the boat, all original designs.
class VehicleModels {
public:
    static constexpr int kPaints = 4;
    void build();
    void draw(SceneRenderer& renderer, const Vehicle& vehicle, const Finish* finish = nullptr) const;
    // The same at another place, for the lobby and for pictures.
    void drawAt(SceneRenderer& renderer, const Vehicle& vehicle, const Mat4& place, const Finish* finish) const;
    // The wind shield. Call after everything solid.
    void drawGlass(SceneRenderer& renderer, const Vehicle& vehicle) const;

private:
    std::array<Mesh, kPaints> carBody_;
    std::array<Mesh, kPaints> bikeBody_;
    std::array<Mesh, kPaints> bikeFront_;
    std::array<Mesh, kPaints> boat_;
    Mesh boatTail_;   // engine and the long shaft, turns with the steering
    Mesh boatScrew_;
    Mesh carWheel_;
    Mesh carSteering_;
    Mesh carGlass_;
    Mesh bikeWheel_;
};

}  // namespace totoyo
