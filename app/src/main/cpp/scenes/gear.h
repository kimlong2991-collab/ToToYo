#pragma once

#include <array>
#include <cstddef>

#include "game/catalog.h"
#include "render/mesh.h"

namespace totoyo {

// Things that can be held, worn or found, and the parts of the rifle. All parts share one origin.
enum class Gear { kRifle, kPistol, kGrenade, kMedkit, kRifleAmmo, kPistolAmmo, kDrink,
                  kRifleBody, kRifleMagazine, kPistolMagazine, kRedDot, kScope2, kScope4, kScope6, kCount };

// Models of all gear. Weapons point along +z, the hand holds them at the origin.
class GearModels {
public:
    void build();
    const Mesh& operator[](Gear gear) const { return meshes_[static_cast<std::size_t>(gear)]; }

    // design is a place in kPacks, level goes from 1 to 3. It stands on y = 0 and looks to +z.
    const Mesh& backpack(std::size_t design, int level) const {
        return packs_[design][static_cast<std::size_t>(level - 1)];
    }
    static constexpr float kPackHeight[] = {0.330f, 0.420f, 0.490f};
    static constexpr float kPackDepth[] = {0.150f, 0.185f, 0.220f};

    static constexpr Vec3 kRifleMuzzle{0.0f, 0.055f, 0.66f};
    static constexpr Vec3 kPistolMuzzle{0.0f, 0.050f, 0.20f};
    static constexpr Vec3 kRifleFront{0.0f, 0.005f, 0.33f};  // place of the other hand

private:
    std::array<Mesh, static_cast<std::size_t>(Gear::kCount)> meshes_;
    std::array<std::array<Mesh, 3>, kPacks.size()> packs_;
};

}  // namespace totoyo
