#pragma once

#include <array>
#include <cstddef>
#include <functional>
#include <map>
#include <memory>
#include <string>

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
    ~GearModels() { forgetFiles(0); }
    void build();
    const Mesh& operator[](Gear gear) const { return meshes_[static_cast<std::size_t>(gear)]; }

    // A gun from kGuns with everything on it, without its magazine, or only the magazine.
    // All parts share the place of the hand.
    const Mesh& gun(int id) const { return whole_[static_cast<std::size_t>(id)]; }
    const Mesh& gunBody(int id) const { return bodies_[static_cast<std::size_t>(id)]; }
    const Mesh& gunMagazine(int id) const { return magazines_[static_cast<std::size_t>(id)]; }
    // The same with a finish on it, which may bring another body.
    static int bodyOf(int id, const Finish* finish) {
        if (finish == nullptr || finish->body == 0 || !suitsGun(*finish, static_cast<std::size_t>(id))) {
            return 0;
        }
        const Section section = gunOf(id).section;
        if (finish->body == kFileBody) {
            return (finish->fits >> static_cast<unsigned>(section) & 1u) != 0 && section < Section::kMelee && there(finish->model) ? kFileBody : 0;
        }
        return section == Section::kAR ? finish->body : 0;
    }
    // Weapons from files. The game loads them when somebody wants to see one. Until then the finish is only paint.
    // fire: a picture whose alpha says where flames are, or 0. GearModels deletes it later.
    void useFile(const std::string& name, std::shared_ptr<const character::GltfCharacter> model, GLuint fire);
    // The name of a file that is needed now, or empty. It is given only once.
    static std::string wanted();
    // Forgets what nobody has seen for this many seconds, until only so many are left.
    void forgetFiles(std::size_t most, float quiet = 0.0f);
    static void tick(float seconds) { clock_ = seconds; }
    std::size_t files() const { return files_.size(); }
    static bool fromFile(int id, const Finish* finish) { return bodyOf(id, finish) == kFileBody; }
    // A weapon that shows this finish best.
    static int shownOn(const Finish* finish);
    // False: a sight of the game goes on it.
    static bool ownSight(const Finish* finish);
    // Its parts, each at an own place. nullptr: not drawn. spare: a second magazine that falls.
    // lod 0 is the finest. burn: how strong its flames are, shot goes from 1 to 0 after a shot.
    void drawFile(SceneRenderer& renderer, const Finish* finish, const Mat4& place, const Mat4* magazine, const Mat4* spare, bool sight, int lod, float burn, float shot) const;
    const Mesh& gun(int id, const Finish* finish) const { return special(whole_, specials_[0], id, finish); }
    const Mesh& gunBody(int id, const Finish* finish) const { return special(bodies_, specials_[1], id, finish); }
    const Mesh& gunMagazine(int id, const Finish* finish) const { return special(magazines_, specials_[2], id, finish); }
    // Another body has its own colors, so nothing is painted over it.
    static const Finish* paintOf(int id, const Finish* finish) {
        return bodyOf(id, finish) > 0 || (finish != nullptr && !suitsGun(*finish, static_cast<std::size_t>(id))) ? nullptr : finish;
    }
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

    struct File {
        std::shared_ptr<const character::GltfCharacter> model;
        GLuint fire = 0;
        int body = 0, magazine = -1, sight = -1;  // joints
    };
    static bool there(const char* name);
    // What is known about files in all places: 1 it is there, 2 with an own sight, 4 it was asked for, 8 it cannot be used, 16 somebody waits.
    struct Known {
        unsigned state = 0;
        float seen = 0.0f;
    };
    static inline std::map<std::string, Known, std::less<>> known_;
    static inline float clock_ = 1.0e9f;
    std::map<std::string, File, std::less<>> files_;
    std::array<Specials, 3> specials_;  // whole, without magazine, only the magazine
    std::array<Mesh, kFirstCharms.size()> charms_;
    std::array<Mesh, kGunCount> whole_;
    std::array<Mesh, kGunCount> bodies_;
    std::array<Mesh, kGunCount> magazines_;
    std::array<Mesh, static_cast<std::size_t>(Gear::kCount)> meshes_;
    std::array<std::array<Mesh, 3>, Shelfful<Item>::kMost> packs_;
};

}  // namespace totoyo
