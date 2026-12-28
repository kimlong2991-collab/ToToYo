#pragma once

#include <array>
#include <cstddef>

#include "game/catalog.h"
#include "game/finishes.h"
#include "game/weapons.h"
#include "render/mesh.h"
#include "render/scene_renderer.h"

namespace totoyo {

// Things that can be held, worn or found, except guns. Sights sit on a rifle that is held at the origin.
enum class Gear { kGrenade, kMedkit, kRifleAmmo, kPistolAmmo, kDrink,
                  kRedDot, kScope2, kScope4, kScope6,
                  kShellAmmo, kHeavyAmmo, kArrowAmmo, kCellAmmo, kRocketAmmo, kArrow, kKnife, kRocket, kCrate, kCount };

// Models of all gear. Weapons point along +z, the hand holds them at the origin.
class GearModels {
public:
    void build();
    const Mesh& operator[](Gear gear) const { return meshes_[static_cast<std::size_t>(gear)]; }

    // A gun from kGuns with everything on it, without its magazine, or only the magazine.
    // All parts share the place of the hand.
    const Mesh& gun(int id) const { return whole_[static_cast<std::size_t>(id)]; }
    const Mesh& gunBody(int id) const { return bodies_[static_cast<std::size_t>(id)]; }
    const Mesh& gunMagazine(int id) const { return magazines_[static_cast<std::size_t>(id)]; }
    static Vec3 muzzleOf(int id);
    // The dragon of light around a gun with such a finish. shot goes from 1 to 0 after a shot.
    static void dragon(SceneRenderer& renderer, int id, const Finish* finish, const Mat4& place, float shot = 0.0f);
    // Something small that hangs down from the origin, a place in kCharms. 0 is empty.
    const Mesh& charm(std::size_t which) const { return charms_[which]; }

    // design is a place in kPacks, level goes from 1 to 3. It stands on y = 0 and looks to +z.
    const Mesh& backpack(std::size_t design, int level) const {
        return packs_[design][static_cast<std::size_t>(level - 1)];
    }
    static constexpr float kPackHeight[] = {0.330f, 0.420f, 0.490f};
    static constexpr float kPackDepth[] = {0.150f, 0.185f, 0.220f};

    static constexpr Vec3 kRifleFront{0.0f, 0.005f, 0.33f};  // place of the other hand

private:
    std::array<Mesh, kCharms.size()> charms_;
    std::array<Mesh, kGunCount> whole_;
    std::array<Mesh, kGunCount> bodies_;
    std::array<Mesh, kGunCount> magazines_;
    std::array<Mesh, static_cast<std::size_t>(Gear::kCount)> meshes_;
    std::array<std::array<Mesh, 3>, kPacks.size()> packs_;
};

}  // namespace totoyo
