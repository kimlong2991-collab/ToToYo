#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <utility>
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
    int gun = -1;  // which gun, a place in kGuns
    int id = -1;   // the same on all phones, -1: new
    bool left = false;  // the player of this phone put it there, so it is not picked up by itself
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

// Somebody who can be hit.
struct Body {
    Vec3 feet;
    Vec3 head;          // middle of the head
    int team = 0;
    bool there = false;
};

// Damage that one fighter did to another.
struct Hit {
    int by = 0;
    int victim = 0;
    float damage = 0.0f;
    bool head = false;
    Vec3 place;
    int gun = kDragonId;
    bool grenade = false;
    bool vehicle = false;
};

// A box that stops bullets, for vehicles. turn is the way it faces, like Player::heading.
struct Shield {
    Vec3 middle;
    Vec3 half;
    float turn = 0.0f;
};

struct BattleModels {
    GearModels gear;
    Mesh board;
    Mesh post;
    Mesh ringWeapon;
    Mesh ringAmmo;
    Mesh ringHelp;
    std::array<Mesh, kTintCount> streaks;
    std::array<Mesh, kTintCount> glows;
    Mesh hole;    // middle of a gravity field
    Mesh mist;
    std::array<Mesh, 3> flames;  // fire at the end of a barrel, never twice the same
    Mesh haze;                   // thin smoke of powder
    Mesh brass;                  // an empty case
    Mesh scar;                   // the mark of a bullet: a chrome ring around the hole
    Mesh round;                  // a bullet of chrome
    Mesh shock;                  // ring of air in front of a strong gun
    Mesh splinter;               // a piece of glass
    Mesh rubble;
    Mesh plank;
    Mesh burn;                   // soot on the ground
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
    bool scoped = false;
    bool reload = false;
    bool heal = false;
    bool holdGrenade = false;
    bool throwGrenade = false;
    float throwPower = 0.65f;  // 0 drops it before the feet, 1 throws as far as possible
    int select = -1;       // a Slot
    int pick = -1;         // a place in nearby()
    bool smartPick = false;  // useful things nearby come into the bag by themselves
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
    // In practice, on the waiting island, nobody can be hurt.
    void start(const WorldMap& world, uint32_t seed, bool practice = false);
    // Everybody leaves the ship with a Dragon AR in the hands.
    static constexpr int kDropRounds = 120;  // the loaded ones and the ones in the bag
    void giveDropGun();
    // In a match of real players each phone decides only about its own fighters. Others can shoot here too, but it
    // is just a picture: their phones say who was hit.
    void setOwned(std::vector<char> owned) { owned_ = std::move(owned); }
    // What the own fighters did since the last call, for the other phones.
    struct Deed {
        int by = 0;
        int gun = -1;  // -1: a grenade
        Vec3 from;
        Vec3 way;
        float power = 1.0f;  // of a throw
    };
    std::vector<Deed> takeDeeds() { return std::exchange(deeds_, {}); }
    // Places in loot() that changed.
    std::vector<std::size_t> takeLootChanges() { return std::exchange(lootChanges_, {}); }
    LootItem& lootAt(std::size_t place) { return loot_[place]; }
    // Something on the ground is now like this, says another phone.
    void setLoot(const LootItem& item);
    // Boxes of players who were knocked out. Things beside them are inside: seen in the list, not on the ground.
    void addBox(Vec3 place) { boxes_.push_back(place); }
    void removeBox(Vec3 place);
    bool inBox(Vec3 box) const;
    // Damage that another phone tells.
    void hurtBy(const Hit& hit, std::vector<SoundCue>& cues);
    // Results that the match needs are in the functions below.
    void update(const WorldMap& world, const BattleInput& input, float stepSeconds,
                std::vector<SoundCue>& cues);
    void draw(SceneRenderer& renderer, const BattleModels& models, Vec3 eye, float seconds,
              std::size_t packDesign) const;
    void drawFire(SceneRenderer& renderer) const;
    // Things on their way to the player, whose chest is given.
    void drawFlying(SceneRenderer& renderer, const BattleModels& models, Vec3 chest,
                    std::size_t packDesign) const;
    // Light, smoke and marks. Call after the sky.
    void drawEffects(SceneRenderer& renderer, const BattleModels& models, Vec3 eye, float seconds) const;

    // Everybody in the match by number, 0 is the player. Set them before each update.
    std::vector<Body>& bodies() { return bodies_; }
    const std::vector<Body>& bodies() const { return bodies_; }
    std::vector<Shield>& shields() { return shields_; }
    // Damage that did not come from a weapon.
    void addHit(const Hit& hit, std::vector<SoundCue>& cues) { hitBody(hit, cues); }
    // A shot or blow of a bot with a gun from kGuns. Returns true if it hit somebody at once.
    bool shoot(const WorldMap& world, int by, int gun, Vec3 from, Vec3 way, Vec3 muzzle,
               std::vector<SoundCue>& cues);
    void throwGrenade(int by, Vec3 from, Vec3 look, std::vector<SoundCue>& cues, float power = kUsualThrow);
    static constexpr float kUsualThrow = 0.65f;
    // For every pane of the map 1 if it is broken.
    const std::vector<uint8_t>& brokenGlass() const { return broken_; }
    std::size_t panesBroken() const { return panesBroken_; }
    // Shots, blows and explosions that met a door since the last call.
    struct DoorHit {
        int door = 0;
        int by = 0;
        float damage = 0.0f;
        Vec3 way;
    };
    std::vector<DoorHit> takeDoorHits() { return std::exchange(doorHits_, {}); }
    // Boards fly away from a door.
    void burstDoor(const Door& door, Vec3 way, std::vector<SoundCue>& cues);
    // White water behind a boat.
    void foam(Vec3 place, Vec3 way, float size);
    // Sand from heavy feet.
    void dust(Vec3 place, Vec3 way, float size);
    // Somebody jumps through a window.
    void touchGlass(const WorldMap& world, Vec3 place, float radius, Vec3 way, std::vector<SoundCue>& cues);
    // How strong the ground shakes where the player is, from explosions of this frame.
    float shake() const { return shake_; }
    // Where a grenade in the hand would come down, in meters from the player. 0: nothing is in the hand.
    float throwReach() const { return throwReach_; }
    // Takes something from the ground into a bag. Returns how much was taken.
    int give(std::size_t id, Inventory* bag);
    void spill(Loot loot, int amount, Vec3 place, int gun = -1) {
        loot_.push_back({loot, amount, place, false, gun});
        lootChanges_.push_back(loot_.size() - 1);
    }
    // Something that stays at a place for some seconds: pulls enemies together or heals friends.
    struct Field {
        bool heals = false;
        int by = 0;
        int gun = 0;
        Vec3 place;
        float left = 0.0f;
        float tick = 0.0f;
    };
    static constexpr float kFieldSeconds = 4.5f;
    const std::vector<Field>& fields() const { return fields_; }
    // Health for bots since the last call: who and how much.
    std::vector<std::pair<int, float>> takeHeals();
    // 0 to 1 while a bow or railgun is charged.
    float charge() const { return std::min(1.0f, charge_ / kChargeSeconds); }
    // Cases and marks of bullets, for tests.
    std::size_t casesOut() const { return cases_.size(); }
    std::size_t scarsLeft() const { return scars_.size(); }
    std::size_t thingsInTheAir() const { return projectiles_.size(); }
    // Damage to bots since the last call. Damage to the player is done at once.
    std::vector<Hit> takeHits();
    // Marks for the player when a shot was the last one.
    void confirmKnockout(bool head);
    // Where the last damage to the player came from.
    int lastHurtBy() const { return lastHurtBy_; }
    const Hit& lastHurt() const { return lastHurt_; }
    // Part of the damage that bots do to the player.
    void setBotDamage(float part) { botDamage_ = part; }
    float botDamage() const { return botDamage_; }

    Inventory& bag() { return bag_; }
    const Inventory& bag() const { return bag_; }
    const std::vector<LootItem>& loot() const { return loot_; }
    const std::vector<Target>& targets() const { return targets_; }

    // Things within reach of the player, as places in loot(). They stay there until picked.
    static constexpr std::size_t kMostNearby = 6;
    const std::vector<std::size_t>& nearby() const { return nearby_; }
    // Is this ammo for a gun that is carried? 2: for the one in the hands, 1: for another one, 0: no.
    int fits(Loot loot, int amount = 0) const;
    // Rounds or a scope that none of the carried guns can use. Never without any gun.
    bool useless(Loot loot, int amount) const;
    // Something that a player would surely take: ammo for the own guns, a first gun, a better bag, things to heal.
    bool wanted(const LootItem& item) const;
    // Puts something from the bag on the ground. Returns false if there was nothing.
    bool drop(const WorldMap& world, Loot loot, int amount, Vec3 feet, float heading,
              std::vector<SoundCue>& cues);

    bool shot() const { return shot_; }
    bool punched() const { return punched_; }
    bool thrown() const { return thrown_; }
    bool picked() const { return picked_; }
    float damageDone() const { return damageDone_; }
    // Push of the last shot on the camera, in radians.
    float kickUp() const { return kickUp_; }
    float kickSide() const { return kickSide_; }
    // Half the width of the crosshair gap, as an angle.
    float spread() const { return spread_; }
    int knockedDown() const { return knockedDown_; }
    // Part of the damage that would arrive where the player aims, 0 when there is no enemy.
    float aimsAt() const { return aimsAt_; }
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
        Loot loot = Loot::kMainGun;
        float age = 0.0f;
    };
    const std::vector<Note>& notes() const { return notes_; }

private:
    bool owned(int by) const { return owned_.empty() || (by >= 0 && static_cast<std::size_t>(by) < owned_.size() && owned_[static_cast<std::size_t>(by)] != 0); }

    struct Grenade {
        int by = 0;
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
        Tint tint = Tint::kGold;
        bool beam = false;  // all of it at once, for a moment
        float age = 0.0f;
        float speed = 560.0f;
        float tail = 9.0f;  // meters of light behind the bullet
        float thick = 1.0f;
        float bullet = 0.0f;  // size of the bullet itself
        bool wake = false;    // leaves a line of thin smoke
    };
    // Something that flies from the ground to the player.
    struct Flying {
        Loot loot = Loot::kMainGun;
        int amount = 1;
        Vec3 from;
        float age = 0.0f;
        int gun = -1;
    };
    // An arrow, a rocket, a ball of light.
    struct Projectile {
        int by = 0;
        int gun = 0;
        Vec3 place;
        Vec3 velocity;
        float damage = 0.0f;
        float age = 0.0f;
        float life = 3.0f;
        float puffIn = 0.0f;
        int bounces = 0;
        bool stuck = false;
        bool done = false;
    };
    struct Touch {
        RayHit ray;
        int target = -1;
        int body = -1;
        bool head = false;
    };
    Touch firstTouch(const WorldMap& world, int by, Vec3 from, Vec3 way, float range) const;
    void hitBody(const Hit& hit, std::vector<SoundCue>& cues);
    void sparks(const Touch& touch, Vec3 place, Vec3 way);

    struct Puff {
        enum class Kind { kDust, kSpark, kFire, kSmoke, kFlash, kGlow, kHaze, kChip, kShock,
                          kBlast, kRing, kEmber, kGlass, kRubble, kPlank };
        Kind kind = Kind::kDust;
        Vec3 place;
        Vec3 velocity;
        float size = 0.1f;
        float age = 0.0f;
        float life = 0.3f;
        float turn = 0.0f;
        Tint tint = Tint::kGold;
        float heat = 0.0f;   // of fire at its beginning
        float shade = 0.3f;  // brightness of smoke
    };

    // Empty cases that fly out of the weapon, fall and lie on the ground for a while.
    struct Case {
        Vec3 place;
        Vec3 velocity;
        float turn = 0.0f;
        float spin = 0.0f;
        float size = 1.0f;
        float age = 0.0f;
        bool red = false;  // shells of shotguns
        bool lies = false;
    };
    struct Scar {
        Vec3 place;
        Vec3 normal;
        float turn = 0.0f;
        float size = 1.0f;
        float age = 0.0f;
        bool burnt = false;  // the ground after an explosion
    };

    float aimsAt_ = 0.0f;
    static Vec3 throwVelocity(Vec3 look, float power);
    void shatter(const WorldMap& world, uint32_t pane, Vec3 way, std::vector<SoundCue>& cues);
    // Breaks the glass on a straight way.
    void smash(const WorldMap& world, Vec3 from, Vec3 way, float range, std::vector<SoundCue>& cues);
    // Moves one step. Returns true if it touched something hard.
    static bool fly(const WorldMap& world, Vec3* place, Vec3* velocity, float step);

    float random();
    void lookAround(const WorldMap& world, Vec3 feet);
    void pick(std::size_t id, std::vector<SoundCue>& cues);
    void useGun(const WorldMap& world, const BattleInput& input, float step, std::vector<SoundCue>& cues);
    void fire(const WorldMap& world, const BattleInput& input, float power, std::vector<SoundCue>& cues);
    // Everything that leaves a gun, for the player and for bots.
    bool launch(const WorldMap& world, int by, int gun, Vec3 from, Vec3 way, Vec3 muzzle, float power,
                std::vector<SoundCue>& cues);
    void strike(int by, int gun, const Touch& touch, float damage, Vec3 place, std::vector<SoundCue>& cues);
    void moveProjectiles(const WorldMap& world, const BattleInput& input, float step, std::vector<SoundCue>& cues);
    void land(const WorldMap& world, Projectile& thing, const Touch& touch, const BattleInput& input, std::vector<SoundCue>& cues);
    void updateFields(const WorldMap& world, float step, std::vector<SoundCue>& cues);
    // The nearest enemy that a petal or snake can follow. Returns false if there is none.
    bool prey(const WorldMap& world, const Projectile& thing, Vec3* place) const;
    void glow(Vec3 place, Vec3 velocity, float size, float life, Tint tint);
    void burstOfLight(Vec3 place, Tint tint, int count, float speed);
    void hitTarget(std::size_t id, float damage, bool head, Vec3 place, std::vector<SoundCue>& cues);
    // gun 0 is a grenade.
    void explode(const WorldMap& world, int by, int gun, Vec3 place, const BattleInput& input, float radius, float damage,
                 std::vector<SoundCue>& cues);
    void age(const WorldMap& world, float step);

    std::vector<char> owned_;
    std::vector<Deed> deeds_;
    std::vector<std::size_t> lootChanges_;
    Inventory bag_;
    std::vector<LootItem> loot_;
    std::size_t firstLoot_ = 0;  // how many things there were at the start
    std::vector<Vec3> boxes_;
    bool boxed(std::size_t item) const;
    std::vector<std::size_t> nearby_;
    float smartWait_ = 0.0f;
    std::vector<Target> targets_;
    std::vector<Body> bodies_;
    std::vector<Hit> hits_;
    std::vector<Shield> shields_;
    std::vector<Flying> flying_;
    Hit lastHurt_;
    std::vector<Projectile> projectiles_;
    std::vector<Field> fields_;
    std::vector<std::pair<int, float>> heals_;
    std::vector<Grenade> grenades_;
    std::vector<Streak> streaks_;
    std::vector<Puff> puffs_;
    std::vector<Case> cases_;
    std::vector<Scar> scars_;
    std::vector<Number> numbers_;
    std::vector<Note> notes_;
    std::vector<Vec3> arc_;  // way of a grenade that is about to be thrown
    std::vector<uint8_t> broken_;
    std::vector<DoorHit> doorHits_;
    std::vector<uint32_t> doorsFound_;  // keeps its memory
    std::vector<WorldMap::PaneHit> paneHits_;  // keeps its memory
    std::size_t panesBroken_ = 0;
    float shake_ = 0.0f;
    float throwReach_ = 0.0f;
    uint32_t random_ = 1;
    float charge_ = 0.0f;
    float pending_ = 0.0f;  // a touch waits for a moment until the gun is ready
    int burst_ = 0;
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
    bool picked_ = false;
    bool practice_ = false;
    float botDamage_ = 0.6f;
    float damageDone_ = 0.0f;
    int lastHurtBy_ = -1;
};

const char* lootName(Loot loot, int gun = -1);
Sound soundOf(const Gun& gun);

}  // namespace totoyo
