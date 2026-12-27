#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "audio/sounds.h"
#include "game/inventory.h"
#include "render/mesh.h"
#include "render/scene_renderer.h"
#include "scenes/gear.h"
#include "world/world_map.h"

namespace totoyo {

struct LootItem {
    Loot loot = Loot::kRifleAmmo;
    int amount = 1;  // pieces. Weapons: what is loaded. Backpacks: the level.
    Vec3 place;
    bool taken = false;
};

// Same seed, same loot. Every weapon lies somewhere on every map.
std::vector<LootItem> spreadLoot(const WorldMap& world, uint32_t seed);

// Wooden figure to shoot at. It falls over, then stands up again.
struct Target {
    static constexpr float kFullHealth = 100.0f;
    static constexpr float kDownSeconds = 6.0f;

    Vec3 place;
    float turn = 0.0f;
    float health = kFullHealth;
    float down = 0.0f;  // seconds until it stands up
    float shake = 0.0f;

    bool standing() const { return down <= 0.0f; }
    // Distance to the first touch of the line, or a negative number.
    float cast(Vec3 from, Vec3 direction, bool* head) const;
};

struct BattleModels {
    GearModels gear;
    Mesh board;
    Mesh post;
    Mesh ringWeapon;
    Mesh ringAmmo;
    Mesh ringHelp;
    Mesh streak;
    Mesh flash;
    Mesh spark;
    Mesh fire;
    Mesh smoke;
    Mesh dot;

    void build();
};

struct BattleInput {
    // What the player does.
    bool fire = false;
    bool fireNew = false;  // only in the frame of the touch
    bool aiming = false;
    bool reload = false;
    bool heal = false;
    bool holdGrenade = false;
    bool throwGrenade = false;
    int select = -1;       // a Weapon
    int pick = -1;         // a place in nearby()
    // Where the player is.
    bool handsFree = true;  // not swimming or in the air under a parachute
    Vec3 feet;
    Vec3 chest;
    Vec3 muzzle;
    Vec3 eye;    // camera
    Vec3 look;   // direction of the camera
    float reach = 0.0f;   // distance from the camera to the player
    float speed = 0.0f;
    float steady = 1.0f;  // smaller when crouching or lying
};

// Weapons, loot, targets, grenades and everything that flies around because of them.
class Battle {
public:
    void start(const WorldMap& world, uint32_t seed);
    // Results that the match needs are in the functions below.
    void update(const WorldMap& world, const BattleInput& input, float stepSeconds,
                std::vector<SoundCue>& cues);
    void draw(SceneRenderer& renderer, const BattleModels& models, Vec3 eye, float seconds,
              std::size_t packDesign) const;
    // Light, smoke and marks. Call after the sky.
    void drawEffects(SceneRenderer& renderer, const BattleModels& models, Vec3 eye, float seconds) const;

    Inventory& bag() { return bag_; }
    const Inventory& bag() const { return bag_; }
    const std::vector<LootItem>& loot() const { return loot_; }
    const std::vector<Target>& targets() const { return targets_; }

    // Things within reach of the player, as places in loot(). They stay there until picked.
    static constexpr std::size_t kMostNearby = 6;
    const std::vector<std::size_t>& nearby() const { return nearby_; }
    // Puts something from the bag on the ground. Returns false if there was nothing.
    bool drop(const WorldMap& world, Loot loot, int amount, Vec3 feet, float heading,
              std::vector<SoundCue>& cues);

    bool shot() const { return shot_; }
    bool punched() const { return punched_; }
    bool thrown() const { return thrown_; }
    // Push of the last shot on the camera, in radians.
    float kickUp() const { return kickUp_; }
    float kickSide() const { return kickSide_; }
    // Half the width of the crosshair gap, as an angle.
    float spread() const { return spread_; }
    int knockedDown() const { return knockedDown_; }
    int headshots() const { return headshots_; }
    void hurtPlayer(float damage, std::vector<SoundCue>& cues);
    float sinceHurt() const { return sinceHurt_; }

    // Short marks for the screen.
    struct Number {
        Vec3 place;
        float damage = 0.0f;
        bool head = false;
        float age = 0.0f;
    };
    const std::vector<Number>& numbers() const { return numbers_; }
    float sinceHit() const { return sinceHit_; }
    bool lastHitDown() const { return lastHitDown_; }
    struct Note {
        std::string text;
        Loot loot = Loot::kRifle;
        float age = 0.0f;
    };
    const std::vector<Note>& notes() const { return notes_; }

private:
    struct Grenade {
        Vec3 place;
        Vec3 velocity;
        float fuse = 0.0f;
        float spin = 0.0f;
    };
    struct Streak {
        Vec3 from;
        Vec3 direction;
        float length = 0.0f;
        float flown = 0.0f;
    };
    struct Puff {
        enum class Kind { kDust, kSpark, kFire, kSmoke, kFlash };
        Kind kind = Kind::kDust;
        Vec3 place;
        Vec3 velocity;
        float size = 0.1f;
        float age = 0.0f;
        float life = 0.3f;
        float turn = 0.0f;
    };

    static Vec3 throwVelocity(Vec3 look);
    // Moves one step. Returns true if it touched something hard.
    static bool fly(const WorldMap& world, Vec3* place, Vec3* velocity, float step);

    float random();
    void lookAround(const WorldMap& world, Vec3 feet);
    void pick(std::size_t id, std::vector<SoundCue>& cues);
    void fire(const WorldMap& world, const BattleInput& input, std::vector<SoundCue>& cues);
    void hitTarget(std::size_t id, float damage, bool head, Vec3 place, std::vector<SoundCue>& cues);
    void explode(const WorldMap& world, Vec3 place, const BattleInput& input,
                 std::vector<SoundCue>& cues);
    void age(float step);

    Inventory bag_;
    std::vector<LootItem> loot_;
    std::vector<std::size_t> nearby_;
    std::vector<Target> targets_;
    std::vector<Grenade> grenades_;
    std::vector<Streak> streaks_;
    std::vector<Puff> puffs_;
    std::vector<Number> numbers_;
    std::vector<Note> notes_;
    std::vector<Vec3> arc_;  // way of a grenade that is about to be thrown
    uint32_t random_ = 1;
    float bloom_ = 0.0f;
    float spread_ = 0.0f;
    float kickUp_ = 0.0f;
    float kickSide_ = 0.0f;
    float sinceHit_ = 10.0f;
    float sinceHurt_ = 10.0f;
    int knockedDown_ = 0;
    int headshots_ = 0;
    bool lastHitDown_ = false;
    bool shot_ = false;
    bool punched_ = false;
    bool thrown_ = false;
};

const char* lootName(Loot loot);

}  // namespace totoyo
