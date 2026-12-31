#pragma once

#include <array>
#include <functional>
#include <memory>

#include "character/character_parts.h"
#include "character/gltf_character.h"
#include "core/mat4.h"
#include "game/catalog.h"
#include "game/skins.h"
#include "render/mesh.h"
#include "render/scene_renderer.h"
#include "scenes/gear.h"

namespace totoyo {

// Finds the model of clothes with an own body, or nullptr.
using ModelOf = std::function<std::shared_ptr<const character::GltfCharacter>(const Item& clothes)>;

// Ways to change a magazine: calm, with a throw to the side, or with a spin of the weapon.
constexpr int kReloadStyles = 3;
constexpr const char* kReloadNames[kReloadStyles] = {"Classic", "Flip", "Spin"};

// Joint angles in radians. X swings forward and back, Z swings out to the side.
struct HeroPose {
    Vec3 hips{0.0f, 0.93f, 0.0f};
    float hipsLean = 0.0f;
    float flip = 0.0f;       // the whole body turns over forward, -pi to pi
    float spineLean = 0.0f;
    float spineTurn = 0.0f;
    float headTurn = 0.0f;
    float headNod = 0.0f;
    // Index 0 is the hero's left side, 1 is the right side.
    float armSwing[2] = {0.0f, 0.0f};
    float armOut[2] = {0.12f, 0.12f};
    float elbow[2] = {0.2f, 0.2f};
    float twist[2] = {0.0f, 0.0f};  // turns the upper arm around itself: the elbow then bends to the outside
    float legSwing[2] = {0.0f, 0.0f};
    float legOut[2] = {0.05f, 0.05f};
    float knee[2] = {0.0f, 0.0f};
    float ankle[2] = {0.0f, 0.0f};  // toes up is positive
    bool dancing = false;   // nothing is in the hands
    float spin = 0.0f;      // the whole body turns around on the spot, for dances
    float roll = 0.0f;      // the whole body leans into a curve, to the right is positive
    float sideLean = 0.0f;  // only the upper body leans, to look around a corner
    float tip = 0.0f;       // turns it towards the mouth
    int inHand = -1;        // a Gear that the right hand holds, for example a drink
    float breath = 0.0f;
    bool bladeInHand = true;  // otherwise it is worn on the back

    // Legs and hips turn this far from where the body looks, to walk sideways.
    float hipTurn = 0.0f;
    // Weapon in both hands. The arms then follow the weapon.
    enum class Held { kNothing, kRifle, kPistol };
    Held held = Held::kNothing;
    int gun = kDragonId;     // which one, a place in kGuns
    int melee = kFistsId;    // close combat weapon in the right hand
    float ready = 0.0f;     // 0 carried in front of the body, 1 aimed
    float aimPitch = 0.0f;  // up is positive
    float kick = 0.0f;      // recoil, 0 to 1
    float push = 1.0f;      // how strong this gun kicks
    float pump = 0.0f;      // 0 to 1 and back while the next shell or cartridge is brought in
    float reload = 0.0f;    // 0 to 1 while the other hand changes the magazine
    int reloadStyle = 0;    // a place in kReloadNames
    int sight = 0;          // on the rifle: -1 none, 0 the open sight, 1 to 7 a scope
    // Hands on a steering wheel or handle bar, at these places seen from the hero's own place.
    bool gripping = false;
    Vec3 grip[2];
    bool rifleOnBack = false;
    int backGun = kDragonId;
    float draw = 0.0f;       // a bow or railgun that is charged, 0 to 1
    int pack = 0;            // level of the backpack, 0: none
    std::size_t packDesign = 0;
    float seconds = 0.0f;    // for the wind in hair and clothes
    float magic = 0.0f;      // how much energy flies around the hero, 0 to 1
    float pace = 0.0f;       // 0 standing, 1 a fast run: how much air goes by
    character::Sway sway;
    character::Expression face;
    float gait = 0.0f;       // where the legs are in their circle, in radians
    bool jumping = false;    // in the air after a jump, not in the big fall from the plane
    float stepping = 0.0f;   // 0 standing, 1 running: how much the weapon swings with the steps
    float lower = 0.0f;      // the weapon goes down while it is changed, 0 to 1
    character::Action action = character::Action::kIdle;  // for models from a file
    character::Action before = character::Action::kIdle;
    float since = 1.0f;      // seconds since the action changed
};
// Angles of the skirt: upper and lower half of front left, front right, back left, back right.
// Positive is to the back.
struct SkirtAngles {
    std::array<float, 4> upper;
    std::array<float, 4> lower;
};
SkirtAngles skirtOf(const HeroPose& pose);

// The sword that is carried while no gun is in the hands. The hand holds it at the origin.
class BladeModel {
public:
    // energy is the light of the hero. The first sword takes it over.
    void build(const Item& blade, Color energy = rgb(0xFF2E2E));
    void destroy();
    void draw(SceneRenderer& renderer, const Mat4& place, const Finish* finish) const;

private:
    Mesh hilt_;
    Mesh edge_;
    Vec3 light_;
};

// A character in clothes: one skin over moving bones, so any pose or animation is possible.
class Hero {
public:
    // The clothes choose the character. detail 2 is for the player, 1 for others.
    void build(const Item& outfit, const Item& blade, int detail = 2, const Item* hair = nullptr);
    // A simple form of the same character, for the distance.
    void buildFar(const Item& outfit);
    // Uses a model from a .glb file instead of the built-in one, until the next build.
    void useModel(std::shared_ptr<const character::GltfCharacter> model);
    // The head of all men without an own model. Build them again after a change.
    static void useHead(std::shared_ptr<const character::GltfCharacter> head);
    void destroy();
    // gear is needed only when something is held or worn. inMatch: seen from some steps away, with lighter forms.
    void draw(SceneRenderer& renderer, const Mat4& place, const HeroPose& pose,
              const GearModels* gear = nullptr, const Skins* skins = nullptr, bool inMatch = false) const;
    // The blade alone, without the hero.
    void drawBlade(SceneRenderer& renderer, const Mat4& place, const Finish* finish) const;
    // Where the end of the barrel is in the world.
    static Vec3 muzzle(const Mat4& place, const HeroPose& pose);

    // Light of the energy of this hero, for effects.
    Vec3 energy() const { return energy_; }
    int triangles() const { return mesh_.triangles(); }

private:
    void buildBody(const character::Style& style, float fineness);

    character::SkinnedMesh mesh_;
    character::SkinnedMesh shade_;  // a simple form for the shadow of the own hero
    character::SkinnedMesh light_;  // and one for matches
    std::shared_ptr<const character::GltfCharacter> file_;
    std::shared_ptr<const character::GltfCharacter> head_;
    bool firstBlade_ = true;  // a hero with a staff carries it instead of the first sword
    character::Rest rest_;
    character::CharacterLook look_;
    BladeModel blade_;
    // Both hands on the staff. Moves the arms and tells where the staff is.
    Mat4 holdStaff(const Mat4& place, const Mat4& chest, const HeroPose& pose, std::array<Mat4, character::kBoneCount>& bones) const;
    void staffFire(SceneRenderer& renderer, const Mat4& staff, const HeroPose& pose) const;
    // Lights that rise around the body and along the weapon.
    void magic(SceneRenderer& renderer, const Mat4& place, const HeroPose& pose, const Skins& skins, const Mat4* weapon, float reach, const Finish* finish) const;

    Vec3 energy_{1.0f, 0.2f, 0.2f};
    Spark::Shape magic_ = Spark::Shape::kStar;
    float shoulder_ = 0.190f;
    int detail_ = 2;
};

}  // namespace totoyo
