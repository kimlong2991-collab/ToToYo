#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "audio/sounds.h"
#include "game/battle.h"
#include "game/inventory.h"
#include "scenes/hero_motion.h"
#include "world/navigation.h"
#include "world/player.h"
#include "world/safe_zone.h"
#include "world/world_map.h"

namespace totoyo {

enum class BotLevel { kEasy, kNormal, kHard };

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
    HeroMotion motion;
    HeroPose pose;
    bool alive = true;
    bool there = false;      // can be seen and hit
    bool wounded = false;    // true until the next picture
    float sinceDown = 0.0f;  // seconds since it lost all health
    int kills = 0;
    float yaw = 0.0f;        // where it looks and aims
    float pitch = 0.0f;

    Vec3 eye() const { return body.position() + Vec3{0.0f, body.height() - 0.18f, 0.0f}; }
    Vec3 chest() const {
        return body.position() + Vec3{0.0f, body.stance() == Stance::kStand    ? 1.42f
                                            : body.stance() == Stance::kCrouch ? 1.00f
                                                                               : 0.38f, 0.0f};
    }
    // Fired a moment ago, so others can hear where it is.
    bool loud() const { return sinceShot < 1.8f; }
    bool armed() const { return bag.owns(Slot::kMain) || bag.owns(Slot::kSide); }
    // Runs so that others can hear the steps.
    bool loudSteps() const { return body.travel() == Travel::kGround && body.speed() > 3.2f && body.stance() == Stance::kStand; }

private:
    friend class Bots;

    enum class Why { kNothing, kLoot, kZone, kWander, kHide, kChase, kFollow };
    // Way to walk.
    Why why = Why::kNothing;
    Vec3 goal;
    std::vector<Vec3> way;
    std::size_t wayAt = 0;
    bool needsWay = false;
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
        bool heroAlive = true;
    };

    // Chooses names, looks, teams and skills.
    void gather(uint32_t seed, int teamSize, BotLevel level);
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

    std::vector<Bot> bots_;
    BotLevel level_ = BotLevel::kNormal;
    uint32_t state_ = 1;
    int searches_ = 0;       // ways that may still be searched in this frame
    int firingAtHero_ = 0;   // bots that shot at the player a moment ago
};

}  // namespace totoyo
