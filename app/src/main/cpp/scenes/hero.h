#pragma once

#include <array>

#include "core/mat4.h"
#include "game/catalog.h"
#include "render/mesh.h"
#include "render/scene_renderer.h"
#include "scenes/gear.h"

namespace totoyo {

// Ways to change a magazine: calm, with a throw to the side, or with a spin of the weapon.
constexpr int kReloadStyles = 3;
constexpr const char* kReloadNames[kReloadStyles] = {"Classic", "Flip", "Spin"};

// Joint angles in radians. X swings forward and back, Z swings out to the side.
struct HeroPose {
    Vec3 hips{0.0f, 0.93f, 0.0f};
    float hipsLean = 0.0f;
    float spineLean = 0.0f;
    float spineTurn = 0.0f;
    float headTurn = 0.0f;
    float headNod = 0.0f;
    // Index 0 is the hero's left side, 1 is the right side.
    float armSwing[2] = {0.0f, 0.0f};
    float armOut[2] = {0.12f, 0.12f};
    float elbow[2] = {0.2f, 0.2f};
    float legSwing[2] = {0.0f, 0.0f};
    float legOut[2] = {0.05f, 0.05f};
    float knee[2] = {0.0f, 0.0f};
    float ankle[2] = {0.0f, 0.0f};  // toes up is positive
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
    float reload = 0.0f;    // 0 to 1 while the other hand changes the magazine
    int reloadStyle = 0;    // a place in kReloadNames
    int sight = 0;          // on the rifle: 0 red dot, 1 to 3 a scope
    // Hands on a steering wheel or handle bar, at these places seen from the hero's own place.
    bool gripping = false;
    Vec3 grip[2];
    bool rifleOnBack = false;
    int backGun = kDragonId;
    float draw = 0.0f;       // a bow or railgun that is charged, 0 to 1
    int pack = 0;            // level of the backpack, 0: none
    std::size_t packDesign = 0;
};

// The player's character: stiff parts moved by joints, so any pose or animation is possible.
class Hero {
public:
    static constexpr Color kSilverHair = rgb(0xEDEFFA);
    void build(const Item& outfit, const Item& blade, Color hair = kSilverHair);
    // A simple form of the same character, for the distance.
    void buildFar(const Item& outfit, Color hair);
    void destroy();
    // gear is needed only when something is held or worn.
    void draw(SceneRenderer& renderer, const Mat4& place, const HeroPose& pose,
              const GearModels* gear = nullptr) const;
    // Where the end of the barrel is in the world.
    static Vec3 muzzle(const Mat4& place, const HeroPose& pose);

private:
    enum Part { kHips, kChest, kHead, kUpperArmLeft, kUpperArmRight, kForearmLeft, kForearmRight,
                kThighLeft, kThighRight, kShinLeft, kShinRight, kFootLeft, kFootRight, kTailFrontLeft, kTailFrontRight,
                kTailBackLeft, kTailBackRight, kScarf, kHilt, kEdge, kPartCount };

    std::array<Mesh, kPartCount> parts_;
    Vec3 bladeLight_;
    bool far_ = false;
    bool coat_ = false;  // a long coat instead of a jacket with a hood
};

}  // namespace totoyo
