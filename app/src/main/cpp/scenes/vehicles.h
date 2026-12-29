#pragma once

#include <array>
#include <memory>

#include "character/gltf_character.h"
#include "render/mesh.h"
#include "render/scene_renderer.h"
#include "world/vehicle.h"

namespace totoyo {

// The turtle, which comes from a file and moves by itself, and the boat.
class VehicleModels {
public:
    static constexpr int kPaints = 4;
    void build();
    void useTurtle(std::shared_ptr<const character::GltfCharacter> turtle);
    // far: meters to the camera.
    void draw(SceneRenderer& renderer, const Vehicle& vehicle, const Finish* finish, float far) const;
    // The same at another place in its finest form, for the lobby and for pictures.
    void drawAt(SceneRenderer& renderer, const Vehicle& vehicle, const Mat4& place, const Finish* finish) const;

private:
    void drawAt(SceneRenderer& renderer, const Vehicle& vehicle, const Mat4& place, const Finish* finish, const Mat4& ground, int lod) const;
    void drawTurtle(SceneRenderer& renderer, const Vehicle& vehicle, const Mat4& body, const Mat4& ground, const Finish* finish, int lod) const;

    std::shared_ptr<const character::GltfCharacter> turtle_;
    std::array<Mesh, kPaints> boat_;
    Mesh boatTail_;   // engine and the long shaft, turns with the steering
    Mesh boatScrew_;
    Mesh simple_;
};

}  // namespace totoyo
