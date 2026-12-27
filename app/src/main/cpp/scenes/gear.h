#pragma once

#include <array>
#include <cstddef>

#include "render/mesh.h"

namespace totoyo {

// Things that can be held, worn or found.
enum class Gear { kRifle, kPistol, kGrenade, kMedkit, kRifleAmmo, kPistolAmmo, kBackpack, kCount };

// Models of all gear. Weapons point along +z, the hand holds them at the origin.
class GearModels {
public:
    void build();
    const Mesh& operator[](Gear gear) const { return meshes_[static_cast<std::size_t>(gear)]; }

    static constexpr Vec3 kRifleMuzzle{0.0f, 0.055f, 0.66f};
    static constexpr Vec3 kPistolMuzzle{0.0f, 0.050f, 0.20f};
    static constexpr Vec3 kRifleFront{0.0f, 0.005f, 0.33f};  // place of the other hand

private:
    std::array<Mesh, static_cast<std::size_t>(Gear::kCount)> meshes_;
};

}  // namespace totoyo
