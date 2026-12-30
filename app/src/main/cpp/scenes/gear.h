#pragma once

#include <array>
#include <cstddef>
#include <memory>

#include "game/catalog.h"
#include "game/finishes.h"
#include "game/weapons.h"
#include "render/mesh.h"
#include "render/scene_renderer.h"

namespace totoyo {

namespace character {
class GltfCharacter;
}

// Things that can be held, worn or found, except guns. Sights sit on a rifle that is held at the origin.
enum class Gear { kGrenade, kMedkit, kRifleAmmo, kPistolAmmo, kDrink,
                  kRedDot, kScope2, kScope3, kScope4, kScope5, kScope6, kScope7, kScope8,
                  kShellAmmo, kHeavyAmmo, kArrowAmmo, kCellAmmo, kRocketAmmo, kArrow, kKnife, kRocket, kCrate, kHolo, kCount };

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
    // The same with a finish on it, which may bring another body.
    static int bodyOf(int id, const Finish* finish) {
        const int body = finish != nullptr && gunOf(id).section == Section::kAR ? finish->body : 0;
        return body == kRoyalBody && !royalThere_ ? 0 : body;
    }
    // The painted rifle comes from a file. Without it the finish is only paint.
    void useRoyal(std::shared_ptr<const character::GltfCharacter> model);
    static bool royal(int id, const Finish* finish) { return bodyOf(id, finish) == kRoyalBody; }
    // Its parts, each at an own place. nullptr: not drawn. spare: a second magazine that falls.
    // lod 0 is the finest. burn: how strong the blue flames are, shot goes from 1 to 0 after a shot.
    void drawRoyal(SceneRenderer& renderer, const Mat4& place, const Mat4* magazine, const Mat4* spare, bool sight, int lod, float burn, float shot) const;
    const Mesh& gun(int id, const Finish* finish) const { return special(whole_, specials_[0], id, finish); }
    const Mesh& gunBody(int id, const Finish* finish) const { return special(bodies_, specials_[1], id, finish); }
    const Mesh& gunMagazine(int id, const Finish* finish) const { return special(magazines_, specials_[2], id, finish); }
    // Another body has its own colors, so nothing is painted over it.
    static const Finish* paintOf(int id, const Finish* finish) { return bodyOf(id, finish) > 0 ? nullptr : finish; }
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
    using Specials = std::array<Mesh, kGunBodies>;
    static const Mesh& special(const std::array<Mesh, kGunCount>& own, const Specials& others, int id, const Finish* finish) {
        const int body = bodyOf(id, finish);
        return body > 0 && body <= kGunBodies ? others[static_cast<std::size_t>(body - 1)] : own[static_cast<std::size_t>(id)];
    }

    static inline bool royalThere_ = false;
    std::shared_ptr<const character::GltfCharacter> royal_;
    std::array<Specials, 3> specials_;  // whole, without magazine, only the magazine
    std::array<Mesh, kFirstCharms.size()> charms_;
    std::array<Mesh, kGunCount> whole_;
    std::array<Mesh, kGunCount> bodies_;
    std::array<Mesh, kGunCount> magazines_;
    std::array<Mesh, static_cast<std::size_t>(Gear::kCount)> meshes_;
    std::array<std::array<Mesh, 3>, Shelfful<Item>::kMost> packs_;
};

}  // namespace totoyo
