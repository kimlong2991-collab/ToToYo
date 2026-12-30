#pragma once

#include <array>
#include <cstddef>

namespace totoyo {

// Places for weapons: two large ones, a small one, and one for close fights.
enum class Slot { kMain, kSecond, kSide, kMelee };
constexpr std::size_t kSlotCount = 4;
constexpr bool isLarge(Slot slot) { return slot == Slot::kMain || slot == Slot::kSecond; }

enum class Ammo { kLight, kRifle, kShell, kHeavy, kArrow, kCell, kRocket, kNone };
constexpr std::size_t kAmmoCount = 7;

// The ten sections of the armory.
enum class Section { kAR, kSMG, kSR, kDMR, kSG, kLMG, kPistol, kMelee, kSpecial, kThrow };
constexpr std::size_t kSectionCount = 10;
constexpr const char* kSectionNames[kSectionCount] = {"AR", "SMG", "SR", "DMR", "SG", "LMG", "PISTOL", "MELEE", "SPECIAL", "THROW"};

enum class Fire {
    kAuto,    // as long as the finger is down
    kSingle,  // one shot for each touch
    kBurst,   // three shots for each touch
    kCharge,  // hold, then let go
    kMelee
};
enum class Shot {
    kBullet, kBeam, kChain, kPierce,  // arrive at once
    kArrow, kKnife, kShell, kLob, kRocket, kPlasma, kDisc, kSpirit, kFirework, kSticky, kGravity, kMist
};
constexpr bool flies(Shot shot) { return shot >= Shot::kArrow; }

// Colors of light: shots, trails and flashes.
enum class Tint { kGold, kBlue, kRed, kViolet, kPink, kGreen, kOrange, kWhite };
constexpr std::size_t kTintCount = 8;

enum class GunSound { kRifle, kPistol, kSmg, kShotgun, kSniper, kHeavy, kEnergy, kPlasma, kBow, kLauncher, kSwing, kThrow };
enum class Grade { kCommon, kRare, kEpic, kLegendary };  // the last ones come only with the airdrop

struct Gun {
    const char* name;
    const char* category;
    Section section;
    Slot slot;
    Ammo ammo;
    float damage;          // of one hit
    float secondsPerShot;
    int magazine;          // 0: needs no ammo
    float reloadSeconds;
    float range;           // meters
    float spread;          // radians, aimed and standing still
    float kickUp;          // radians per shot
    float kickSide;
    Fire fire = Fire::kAuto;
    Shot shot = Shot::kBullet;
    Grade grade = Grade::kCommon;
    Tint tint = Tint::kGold;
    GunSound sound = GunSound::kRifle;
    int pellets = 1;
    float speed = 0.0f;       // of things that fly
    float blast = 0.0f;       // meters around the hit
    float recharge = 0.0f;    // seconds until one round comes back by itself
    int sight = 0;            // scope that is already on it
    float walk = 1.0f;        // part of the normal speed while it is in the hands
    float muzzle = 0.66f;     // length in front of the hand
    const char* text = "";
};

// Place 0 are the fists. The others are in the order of the weapon list.
constexpr int kFistsId = 0;
constexpr int kDragonId = 1;
constexpr int kViperId = 8;
constexpr int kDualId = 37;
constexpr int kHarpoonId = 38;
constexpr int kTripodId = 39;
constexpr std::size_t kGunCount = 41;

constexpr std::array<Gun, kGunCount> kGuns{{
    {"Fists", "Fists", Section::kMelee, Slot::kMelee, Ammo::kNone, 18, 0.48f, 0, 0, 1.9f, 0, 0, 0,
     Fire::kMelee, Shot::kBullet, Grade::kCommon, Tint::kGold, GunSound::kSwing, 1, 0, 0, 0, 0, 1.0f, 0.2f, "Always with you."},
    {"Dragon AR", "Assault Rifle", Section::kAR, Slot::kMain, Ammo::kRifle, 34, 0.105f, 30, 2.1f, 340, 0.0035f, 0.0135f, 0.0060f,
     Fire::kAuto, Shot::kBullet, Grade::kCommon, Tint::kGold, GunSound::kRifle, 1, 0, 0, 0, 0, 1.0f, 0.66f, "Strong and far. Good at every distance."},
    {"Hornet SMG", "Submachine Gun", Section::kSMG, Slot::kMain, Ammo::kLight, 19, 0.056f, 40, 1.5f, 110, 0.0090f, 0.0070f, 0.0055f,
     Fire::kAuto, Shot::kBullet, Grade::kCommon, Tint::kGold, GunSound::kSmg, 1, 0, 0, 0, 0, 1.06f, 0.46f, "Fastest shots. Best below 25 m."},
    {"Snow Eagle", "Sniper Rifle", Section::kSR, Slot::kMain, Ammo::kHeavy, 128, 1.45f, 5, 2.9f, 600, 0.0004f, 0.0600f, 0.0100f,
     Fire::kSingle, Shot::kBullet, Grade::kEpic, Tint::kWhite, GunSound::kSniper, 1, 0, 0, 0, 3, 0.94f, 0.98f, "Scope 4x is already on it."},
    {"Falcon DMR", "Designated Marksman Rifle", Section::kDMR, Slot::kMain, Ammo::kHeavy, 58, 0.30f, 12, 2.3f, 450, 0.0011f, 0.0260f, 0.0070f,
     Fire::kSingle, Shot::kBullet, Grade::kRare, Tint::kGold, GunSound::kSniper, 1, 0, 0, 0, 1, 1.0f, 0.82f, "One tap, one exact shot."},
    {"Thunder Shotgun", "Shotgun", Section::kSG, Slot::kMain, Ammo::kShell, 30, 0.80f, 6, 2.4f, 32, 0.0750f, 0.0600f, 0.0120f,
     Fire::kSingle, Shot::kBullet, Grade::kCommon, Tint::kOrange, GunSound::kShotgun, 9, 0, 0, 0, 0, 1.0f, 0.62f, "One hit from very close. Weak far away."},
    {"Bear LMG", "Light Machine Gun", Section::kLMG, Slot::kMain, Ammo::kRifle, 29, 0.088f, 80, 4.4f, 320, 0.0065f, 0.0110f, 0.0085f,
     Fire::kAuto, Shot::kBullet, Grade::kRare, Tint::kGold, GunSound::kRifle, 1, 0, 0, 0, 0, 0.88f, 0.78f, "80 rounds before a reload."},
    {"Iron Storm", "Machine Gun", Section::kLMG, Slot::kMain, Ammo::kRifle, 21, 0.050f, 150, 5.6f, 260, 0.0130f, 0.0065f, 0.0070f,
     Fire::kAuto, Shot::kBullet, Grade::kEpic, Tint::kOrange, GunSound::kSmg, 1, 0, 0, 0, 0, 0.70f, 0.74f, "Six barrels. Heavy to carry."},
    {"Viper Pistol", "Pistol", Section::kPistol, Slot::kSide, Ammo::kLight, 23, 0.190f, 12, 1.4f, 130, 0.0060f, 0.0170f, 0.0070f,
     Fire::kAuto, Shot::kBullet, Grade::kCommon, Tint::kGold, GunSound::kPistol, 1, 0, 0, 0, 0, 1.04f, 0.20f, "Light and exact."},
    {"Red Moon Revolver", "Revolver", Section::kPistol, Slot::kSide, Ammo::kHeavy, 64, 0.46f, 6, 2.0f, 160, 0.0040f, 0.0480f, 0.0120f,
     Fire::kSingle, Shot::kBullet, Grade::kRare, Tint::kRed, GunSound::kHeavy, 1, 0, 0, 0, 0, 1.0f, 0.25f, "Six strong shots."},
    {"Long Viper", "Marksman Pistol", Section::kPistol, Slot::kSide, Ammo::kHeavy, 49, 0.36f, 8, 1.7f, 260, 0.0016f, 0.0280f, 0.0060f,
     Fire::kSingle, Shot::kBullet, Grade::kRare, Tint::kBlue, GunSound::kPistol, 1, 0, 0, 0, 0, 1.0f, 0.34f, "A small gun for far away."},
    {"Old Hunter", "Bolt-Action Rifle", Section::kSR, Slot::kMain, Ammo::kHeavy, 94, 1.10f, 5, 2.4f, 420, 0.0009f, 0.0460f, 0.0090f,
     Fire::kSingle, Shot::kBullet, Grade::kCommon, Tint::kGold, GunSound::kSniper, 1, 0, 0, 0, 0, 1.0f, 0.92f, "Old wood, strong shot."},
    {"Ranger S", "Semi-Automatic Rifle", Section::kDMR, Slot::kMain, Ammo::kRifle, 42, 0.20f, 15, 2.0f, 360, 0.0018f, 0.0190f, 0.0060f,
     Fire::kSingle, Shot::kBullet, Grade::kCommon, Tint::kGold, GunSound::kRifle, 1, 0, 0, 0, 0, 1.0f, 0.76f, "Fast tapping, exact shots."},
    {"Tiger BR", "Battle Rifle", Section::kAR, Slot::kMain, Ammo::kRifle, 45, 0.135f, 20, 2.3f, 380, 0.0030f, 0.0185f, 0.0080f,
     Fire::kAuto, Shot::kBullet, Grade::kRare, Tint::kOrange, GunSound::kHeavy, 1, 0, 0, 0, 0, 0.97f, 0.76f, "Slower, but the hardest AR."},
    {"Swift Carbine", "Carbine", Section::kAR, Slot::kMain, Ammo::kRifle, 26, 0.085f, 30, 1.7f, 220, 0.0050f, 0.0100f, 0.0055f,
     Fire::kAuto, Shot::kBullet, Grade::kCommon, Tint::kGold, GunSound::kRifle, 1, 0, 0, 0, 0, 1.06f, 0.52f, "Short, light and quick."},
    {"Shadow TR", "Tactical Rifle", Section::kAR, Slot::kMain, Ammo::kRifle, 33, 0.062f, 30, 2.0f, 340, 0.0022f, 0.0105f, 0.0040f,
     Fire::kBurst, Shot::kBullet, Grade::kRare, Tint::kViolet, GunSound::kSmg, 1, 0, 0, 0, 0, 1.0f, 0.68f, "Three shots for every tap."},
    {"Elephant Cannon", "Heavy Weapon", Section::kSpecial, Slot::kMain, Ammo::kRocket, 120, 1.30f, 4, 3.4f, 300, 0.0060f, 0.0700f, 0.0100f,
     Fire::kSingle, Shot::kShell, Grade::kEpic, Tint::kOrange, GunSound::kHeavy, 1, 95, 3.6f, 0, 0, 0.78f, 0.72f, "Big shells that explode."},
    {"Frog Launcher", "Grenade Launcher", Section::kSpecial, Slot::kMain, Ammo::kRocket, 100, 0.70f, 6, 3.2f, 200, 0.0060f, 0.0360f, 0.0080f,
     Fire::kSingle, Shot::kLob, Grade::kRare, Tint::kGreen, GunSound::kLauncher, 1, 30, 5.6f, 0, 0, 0.90f, 0.50f, "Shoots over walls."},
    {"Naga Rocket", "Rocket Launcher", Section::kSpecial, Slot::kMain, Ammo::kRocket, 185, 0.90f, 1, 3.0f, 400, 0.0020f, 0.0600f, 0.0100f,
     Fire::kSingle, Shot::kRocket, Grade::kEpic, Tint::kOrange, GunSound::kLauncher, 1, 46, 7.5f, 0, 0, 0.80f, 0.66f, "Stay away from the wall!"},
    {"Sticky Star", "Explosive Weapon", Section::kThrow, Slot::kSide, Ammo::kNone, 140, 0.60f, 3, 0, 90, 0, 0, 0,
     Fire::kSingle, Shot::kSticky, Grade::kRare, Tint::kGold, GunSound::kThrow, 1, 17, 5.5f, 9.0f, 0, 1.0f, 0.15f, "Sticks, then explodes."},
    {"Iron Bat", "Melee Weapon", Section::kMelee, Slot::kMelee, Ammo::kNone, 46, 0.60f, 0, 0, 2.5f, 0, 0, 0,
     Fire::kMelee, Shot::kBullet, Grade::kCommon, Tint::kWhite, GunSound::kSwing, 1, 0, 0, 0, 0, 1.03f, 0.2f, "Better than fists."},
    {"Moon Katana", "Sword", Section::kMelee, Slot::kMelee, Ammo::kNone, 60, 0.50f, 0, 0, 2.9f, 0, 0, 0,
     Fire::kMelee, Shot::kBullet, Grade::kEpic, Tint::kBlue, GunSound::kSwing, 1, 0, 0, 0, 0, 1.08f, 0.2f, "Long and very sharp."},
    {"Night Dagger", "Dagger", Section::kMelee, Slot::kMelee, Ammo::kNone, 34, 0.26f, 0, 0, 2.1f, 0, 0, 0,
     Fire::kMelee, Shot::kBullet, Grade::kRare, Tint::kViolet, GunSound::kSwing, 1, 0, 0, 0, 0, 1.12f, 0.2f, "Fast. You run faster too."},
    {"Forest Axe", "Axe", Section::kMelee, Slot::kMelee, Ammo::kNone, 88, 0.95f, 0, 0, 2.6f, 0, 0, 0,
     Fire::kMelee, Shot::kBullet, Grade::kRare, Tint::kWhite, GunSound::kSwing, 1, 0, 0, 0, 0, 0.98f, 0.2f, "Slow but heavy."},
    {"Hunter Bow", "Bow", Section::kSpecial, Slot::kMain, Ammo::kArrow, 98, 0.45f, 1, 0.5f, 250, 0.0010f, 0.0080f, 0,
     Fire::kCharge, Shot::kArrow, Grade::kCommon, Tint::kWhite, GunSound::kBow, 1, 72, 0, 0, 0, 1.04f, 0.42f, "Hold to pull, let go to shoot. Quiet."},
    {"Storm Crossbow", "Crossbow", Section::kSpecial, Slot::kMain, Ammo::kArrow, 112, 0.40f, 1, 1.5f, 300, 0.0010f, 0.0180f, 0,
     Fire::kSingle, Shot::kArrow, Grade::kRare, Tint::kWhite, GunSound::kBow, 1, 92, 0, 0, 1, 1.0f, 0.50f, "Quiet and very strong."},
    {"Wind Knives", "Throwing Weapon", Section::kThrow, Slot::kSide, Ammo::kNone, 56, 0.30f, 6, 0, 120, 0.0030f, 0, 0,
     Fire::kSingle, Shot::kKnife, Grade::kCommon, Tint::kWhite, GunSound::kThrow, 1, 40, 0, 2.2f, 0, 1.08f, 0.15f, "They come back by themselves."},
    {"Volt Rifle", "Energy Weapon", Section::kSpecial, Slot::kMain, Ammo::kCell, 24, 0.120f, 40, 2.0f, 200, 0.0040f, 0.0070f, 0.0040f,
     Fire::kAuto, Shot::kChain, Grade::kEpic, Tint::kBlue, GunSound::kEnergy, 1, 0, 0, 0, 0, 1.0f, 0.62f, "Lightning jumps to a second enemy."},
    {"Ruby Laser", "Laser Weapon", Section::kSpecial, Slot::kMain, Ammo::kCell, 9, 0.050f, 100, 2.4f, 300, 0, 0.0008f, 0,
     Fire::kAuto, Shot::kBeam, Grade::kEpic, Tint::kRed, GunSound::kEnergy, 1, 0, 0, 0, 0, 0.95f, 0.70f, "Always exactly where you aim."},
    {"Comet Plasma", "Plasma Weapon", Section::kSpecial, Slot::kMain, Ammo::kCell, 44, 0.24f, 24, 2.2f, 250, 0.0040f, 0.0120f, 0.0050f,
     Fire::kAuto, Shot::kPlasma, Grade::kEpic, Tint::kViolet, GunSound::kPlasma, 1, 62, 2.2f, 0, 0, 0.98f, 0.60f, "Balls of light that burst."},
    {"Meteor Rail", "Railgun", Section::kSpecial, Slot::kMain, Ammo::kCell, 155, 0.60f, 4, 2.8f, 700, 0, 0.0500f, 0,
     Fire::kCharge, Shot::kPierce, Grade::kLegendary, Tint::kBlue, GunSound::kSniper, 1, 0, 0, 0, 3, 0.85f, 0.95f, "Goes through many enemies."},
    {"Orbit Blaster", "Sci-Fi Weapon", Section::kSpecial, Slot::kMain, Ammo::kCell, 46, 0.28f, 18, 2.0f, 180, 0.0030f, 0.0100f, 0.0040f,
     Fire::kAuto, Shot::kDisc, Grade::kEpic, Tint::kGreen, GunSound::kPlasma, 1, 42, 0, 0, 0, 1.0f, 0.55f, "Discs jump off the walls."},
    {"Sakura Spirit", "Anime Special Weapon", Section::kSpecial, Slot::kMain, Ammo::kCell, 17, 0.75f, 10, 2.2f, 120, 0.0900f, 0.0120f, 0,
     Fire::kAuto, Shot::kSpirit, Grade::kLegendary, Tint::kPink, GunSound::kEnergy, 6, 30, 0, 0, 0, 1.02f, 0.50f, "Petals that follow enemies."},
    {"Naga Staff", "Mythical Weapon", Section::kSpecial, Slot::kMain, Ammo::kCell, 48, 0.95f, 8, 2.4f, 160, 0.1300f, 0.0140f, 0,
     Fire::kAuto, Shot::kSpirit, Grade::kLegendary, Tint::kGreen, GunSound::kPlasma, 3, 26, 1.8f, 0, 0, 1.0f, 0.85f, "Three water snakes hunt enemies."},
    {"Golden Dragon", "Legendary Weapon", Section::kAR, Slot::kMain, Ammo::kRifle, 37, 0.092f, 45, 1.8f, 360, 0.0024f, 0.0090f, 0.0040f,
     Fire::kAuto, Shot::kBullet, Grade::kLegendary, Tint::kGold, GunSound::kRifle, 1, 0, 0, 0, 1, 1.03f, 0.70f, "The best rifle on the island."},
    {"New Year Firework", "Event Exclusive Weapon", Section::kSpecial, Slot::kMain, Ammo::kRocket, 105, 0.80f, 5, 2.8f, 250, 0.0060f, 0.0250f, 0.0060f,
     Fire::kSingle, Shot::kFirework, Grade::kEpic, Tint::kPink, GunSound::kLauncher, 1, 38, 5.0f, 0, 0, 0.98f, 0.56f, "A party for you, not for them."},
    {"Gravity X", "Experimental Weapon", Section::kSpecial, Slot::kMain, Ammo::kCell, 34, 1.60f, 3, 3.0f, 160, 0.0020f, 0.0300f, 0,
     Fire::kSingle, Shot::kGravity, Grade::kLegendary, Tint::kViolet, GunSound::kPlasma, 1, 30, 6.0f, 0, 0, 0.90f, 0.58f, "Pulls enemies into one point."},
    {"Twin Vipers", "Dual-Wield Weapon", Section::kPistol, Slot::kSide, Ammo::kLight, 21, 0.090f, 24, 2.0f, 100, 0.0130f, 0.0110f, 0.0090f,
     Fire::kAuto, Shot::kBullet, Grade::kEpic, Tint::kGold, GunSound::kPistol, 1, 0, 0, 0, 0, 1.05f, 0.20f, "One in each hand."},
    {"Shark Harpoon", "Underwater Weapon", Section::kSpecial, Slot::kMain, Ammo::kArrow, 108, 0.40f, 1, 1.6f, 120, 0.0020f, 0.0160f, 0,
     Fire::kSingle, Shot::kArrow, Grade::kRare, Tint::kBlue, GunSound::kBow, 1, 60, 0, 0, 0, 1.0f, 0.72f, "Also shoots while you swim."},
    {"Tripod MG", "Mounted Weapon", Section::kLMG, Slot::kMain, Ammo::kRifle, 35, 0.075f, 100, 5.0f, 400, 0.0024f, 0.0060f, 0.0040f,
     Fire::kAuto, Shot::kBullet, Grade::kEpic, Tint::kOrange, GunSound::kHeavy, 1, 0, 0, 0, 0, 0.60f, 0.92f, "Crouch or lie down to put it up."},
    {"Medic Mist", "Support Weapon", Section::kSpecial, Slot::kMain, Ammo::kCell, 16, 1.20f, 3, 2.6f, 80, 0.0020f, 0.0160f, 0,
     Fire::kSingle, Shot::kMist, Grade::kRare, Tint::kGreen, GunSound::kLauncher, 1, 20, 4.0f, 0, 0, 1.0f, 0.50f, "Green mist heals you and your team."},
}};

constexpr const Gun& gunOf(int id) { return kGuns[static_cast<std::size_t>(id)]; }
// Has a rail for scopes.
constexpr bool takesScope(int id) {
    const Gun& gun = gunOf(id);
    const bool special = id == 27 || id == 28 || id == 29 || id == 30 || id == 25;
    return gun.slot == Slot::kMain && id != 7 && (special || (gun.section != Section::kSpecial && gun.section != Section::kSG));
}
// The strongest scope that fits, a place in Inventory::kZooms: 2 is x3 for fast close guns, 5 is x6 for rifles
// and 7 is x8 for guns that hit far away.
constexpr int mostSight(int id) {
    const Gun& gun = gunOf(id);
    return !takesScope(id) ? 0 : gun.section == Section::kSMG ? 2 : gun.section == Section::kSR || gun.section == Section::kDMR ? 7 : gun.section == Section::kAR || gun.section == Section::kLMG ? 5 : 3;
}
// How much of its damage a bullet still has after so many meters. Full up to the first number, then less and less
// until the second one. Close weapons are only strong when they are close.
struct Reach {
    float full;
    float weak;
    float least;  // part that is left
};
constexpr Reach reachOfGun(const Gun& gun) {
    if (gun.shot != Shot::kBullet) {
        return {10000.0f, 10001.0f, 1.0f};
    }
    switch (gun.section) {
        case Section::kSG: return {7.0f, 22.0f, 0.12f};
        case Section::kSMG: return {25.0f, 70.0f, 0.45f};
        case Section::kPistol: return {28.0f, 90.0f, 0.55f};
        case Section::kLMG: return {80.0f, 240.0f, 0.70f};
        case Section::kAR: return {110.0f, 300.0f, 0.78f};
        default: return {10000.0f, 10001.0f, 1.0f};
    }
}
constexpr float powerAt(const Gun& gun, float meters) {
    const Reach r = reachOfGun(gun);
    return meters <= r.full ? 1.0f : meters >= r.weak ? r.least : 1.0f + (r.least - 1.0f) * (meters - r.full) / (r.weak - r.full);
}
constexpr float kHeadshot = 2.2f;
constexpr float kPelletHeadshot = 1.25f;  // so many at once are strong enough
constexpr float kChargeSeconds = 0.65f;

}  // namespace totoyo
