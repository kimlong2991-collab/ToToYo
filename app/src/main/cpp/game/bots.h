#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "audio/sounds.h"
#include "game/battle.h"
#include "game/inventory.h"
#include "game/net_play.h"
#include "scenes/hero_motion.h"
#include "world/navigation.h"
#include "world/player.h"
#include "world/safe_zone.h"
#include "world/world_map.h"

namespace totoyo {

enum class BotLevel { kEasy, kNormal, kHard };

// Knocked down by somebody. Friends can help until the health has run out.
struct Knock {
    bool on = false;
    int by = -1;       // a fighter, -1 nobody, -2 the zone
    int gun = 0;
    int flags = 0;     // see NetEvent
    int helper = -1;   // the fighter who helps now
    float helped = 0.0f;  // seconds
    float age = 0.0f;
    float asked = 0.0f;   // until the server is asked again
};
constexpr float kHelpSeconds = 5.0f;    // HELP_TIME of the server
constexpr float kBleedSeconds = 45.0f;  // until the health of somebody who lies there is gone

// One fighter that plays by itself. It uses the same body, bag and weapons as the player.
struct Bot {
    std::string name;
    int team = 0;
    std::size_t look = 0;        // clothes and hair, see BotLooks in match.cpp
    std::size_t packDesign = 0;
    std::size_t dropStyle = 0;
    float skill = 0.5f;          // 0 to 1

    Player body;
    Inventory bag;
    bool started = false;  // has got the first weapon
    HeroMotion motion;
    HeroPose pose;
    bool alive = true;
    bool there = false;      // can be seen and hit
    bool wounded = false;    // true until the next picture
    float sinceDown = 0.0f;  // seconds since it lost all health
    int kills = 0;
    Knock knock;
    bool stands() const { return alive && !knock.on; }
    int helping = -1;        // bends over this fighter
    bool rescue = false;     // a friend lies at rescueAt
    Vec3 rescueAt;
    float yaw = 0.0f;        // where it looks and aims
    float pitch = 0.0f;
    bool human = false;      // a real player somewhere else
    bool remote = false;     // another phone moves it
    int dance = -1;          // a place in kDances
    float danceTime = 0.0f;  // seconds since it began
    float danceFor = 0.0f;   // seconds that are left
    int danceTold = -1;      // what the other phones know
    float danceTell = 0.0f;  // seconds until they hear it again
    int driving = 0;         // 1 a car, 2 a motorcycle, 3 a boat

    Vec3 eye() const { return body.position() + Vec3{0.0f, body.height() - 0.18f, 0.0f}; }
    Vec3 chest() const {
        return body.position() + Vec3{0.0f, body.stance() == Stance::kStand    ? 1.42f
                                            : body.stance() == Stance::kCrouch ? 1.00f
                                                                               : 0.38f, 0.0f};
    }
    // Fired a moment ago, so others can hear where it is.
    bool loud() const { return sinceShot < 1.8f; }
    bool armed() const { return bag.owns(Slot::kMain) || bag.owns(Slot::kSecond) || bag.owns(Slot::kSide); }
    bool seesEnemy() const { return visible && target >= 0; }
    // Runs so that others can hear the steps.
    bool loudSteps() const { return body.travel() == Travel::kGround && body.speed() > 3.2f && body.stance() == Stance::kStand; }

private:
    friend class Bots;

    enum class Why { kNothing, kLoot, kZone, kWander, kHide, kChase, kFollow, kRescue };
    // Way to walk.
    Why why = Why::kNothing;
    Vec3 goal;
    std::vector<Vec3> way;
    std::size_t wayAt = 0;
    bool needsWay = false;
    int askedAt = 0;         // the update in which it last asked for a way
    int lootGoal = -1;
    std::vector<int> givenUp;  // loot that could not be reached
    Vec3 checkedAt;
    float checkIn = 1.0f;
    int stuck = 0;
    float pauseFor = 0.0f;  // stands still, for example while bending down
    // Enemies.
    int target = -1;
    bool visible = false;
    float seenFor = 0.0f;
    float lostFor = 0.0f;
    Vec3 lastSeen;
    float strafe = 0.0f;
    float moveIn = 0.0f;
    float burst = 0.0f;  // above 0: seconds left to fire, below: to wait
    float sinceShot = 10.0f;
    float grenadeIn = 0.0f;
    // Jump out of the plane.
    float jumpAt = 0.0f;
    Vec3 dropSpot;
    // Waiting island.
    float joinIn = 0.0f;
    bool shooter = false;

    float thinkIn = 0.0f;
    float owedTime = 0.0f;
    float clock = 0.0f;
    bool wantsCrouch = false;
    bool wantsJump = false;
    bool shot = false;
    bool punched = false;
    bool picked = false;
    bool thrown = false;
    // Seen from another phone.
    bool shownAiming = false;
    int shownHealing = 0;
    float shownReload = 0.0f;
    bool shotSeen = false;
    bool punchSeen = false;
    bool throwSeen = false;
};

// All bots of a match. The player is fighter number 0, bot i is number i + 1.
class Bots {
public:
    static constexpr int kCount = 31;

    // What the bots know about the match around them.
    struct Scene {
        const WorldMap* world = nullptr;
        Navigation* navigation = nullptr;
        Battle* battle = nullptr;
        const SafeZone* zone = nullptr;  // none on the waiting island
        const Player* hero = nullptr;
        Vec3 watchedFrom;  // where the camera follows somebody. Bots around it move finely.
        bool heroAlive = true;
        int leader = -1;  // the bot that the player follows on the way down
    };

    // Chooses names, looks, teams and skills.
    void gather(uint32_t seed, int teamSize, BotLevel level);
    // The same for a match of real players: all phones get the same bots in the same slots.
    void gather(const NetPlay& net);
    // Bot number i is where another phone says, or falls back into the hands of this one.
    void mirror(std::size_t i, const NetRecord& record, float stepSeconds);
    void takeOver(std::size_t i);
    // Another phone fired with it.
    void noteShot(std::size_t i, bool melee, bool grenade);
    void setDown(std::size_t i);
    // Knocked down: forgets what it wanted.
    void layDown(std::size_t i);
    // style -1 ends it. The same style again only makes it longer.
    void dance(std::size_t i, int style, float since, float seconds);
    // Lets everything that somebody carried fall to the ground.
    static void leaveThings(const Inventory& bag, Vec3 feet, const WorldMap& world, Battle& battle);
    // They come to the waiting island one after another.
    void goWaiting(const Scene& scene, float secondsToJoin);
    void boardPlane(const Scene& scene, const Flight& flight);
    void update(const Scene& scene, float stepSeconds, std::vector<SoundCue>& cues);

    // Takes health. Returns true if that was the end for the bot, which then drops its things.
    bool hurt(int number, float damage, int by, const Scene& scene);
    // A shot at a place, made by a fighter. Bots nearby notice it.
    void hear(Vec3 place, int by);

    std::vector<Bot>& list() { return bots_; }
    const std::vector<Bot>& list() const { return bots_; }
    int alive() const;
    int joined() const;
    // Teams that still have somebody. The player counts if alive.
    int teamsAlive(bool heroAlive) const;

private:
    float random();
    void think(const Scene& scene, std::size_t id);
    void thinkWaiting(Bot& bot);
    void lookForEnemies(const Scene& scene, std::size_t id);
    bool chooseLoot(const Scene& scene, Bot& bot, float reach);
    void hide(const Scene& scene, Bot& bot);
    void setGoal(Bot& bot, Vec3 goal, Bot::Why why);
    void act(const Scene& scene, std::size_t id, float step, std::vector<SoundCue>& cues);
    // Turns the way into stick movement. Returns false when it has arrived or has no way.
    bool follow(const Scene& scene, Bot& bot, float step, Vec3* direction);
    void aimAndFire(const Scene& scene, std::size_t id, Vec3 at, float enemySpeed, float step,
                    std::vector<SoundCue>& cues);
    void steerDrop(const Scene& scene, Bot& bot, PlayerInput* input);
    void animate(Bot& bot, float step);

    struct Enemy {
        Vec3 feet;
        Vec3 eye;
        float speed = 0.0f;
        bool there = false;
    };
    Enemy enemy(const Scene& scene, int number) const;

    // A new match keeps only who they are.
    static Bot reborn(const Bot& bot);

    std::vector<Bot> bots_;
    BotLevel level_ = BotLevel::kNormal;
    uint32_t state_ = 1;
    // Bots that wait for a way, first come first served. One search is spread over some pictures.
    std::vector<std::size_t> waiting_;
    int searchFor_ = -1;      // whose way is searched now
    Vec3 searchGoal_;
    int searchBudget_ = 0;    // places that can still be looked at in this picture
    int updates_ = 0;
    int firingAtHero_ = 0;   // bots that shot at the player a moment ago
};

}  // namespace totoyo
