// Weapons, loot, grenades and sound, without a screen.
//   battle_tests assets_folder
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "character/gltf.h"
#include "scenes/gear.h"
#include "scenes/guns.h"
#include "audio/mixer.h"
#include "game/airdrops.h"
#include "game/battle.h"
#include "game/bots.h"
#include "scenes/hero_motion.h"
#include "tests/check.h"
#include "world/player.h"

using namespace totoyo;

namespace {

void raysAgreeWithTheWorld(const WorldMap& world) {
    const RayHit down = world.cast({20.0f, 60.0f, 75.0f}, {0.0f, -1.0f, 0.0f}, 100.0f);
    CHECK(down.hit);
    CHECK(std::fabs(60.0f - down.distance - world.floorAt(20.0f, 75.0f, 0.01f, 60.0f)) < 0.05f);
    CHECK(!world.cast({20.0f, 60.0f, 75.0f}, {0.0f, 1.0f, 0.0f}, 300.0f).hit);
    // Straight at the middle of every house: the wall or something before it stops the ray.
    for (const auto& house : world.buildings()) {
        const Vec3 middle = mix(house.low, house.high, 0.5f);
        const Vec3 from = middle + Vec3{0.0f, 80.0f, 0.0f};
        const RayHit roof = world.cast(from, {0.0f, -1.0f, 0.0f}, 200.0f);
        CHECK(roof.hit && !roof.ground);
    }
    // A ray never ends below the ground.
    uint32_t state = 9;
    const auto random = [&state] {
        state = state * 1664525u + 1013904223u;
        return static_cast<float>(state >> 8) / 16777216.0f;
    };
    for (int i = 0; i < 4000; ++i) {
        const float x = (random() - 0.5f) * 500.0f;
        const float z = (random() - 0.5f) * 500.0f;
        const Vec3 from{x, world.floorAt(x, z, 0.1f, 200.0f) + 1.5f, z};
        const Vec3 way = normalize({random() - 0.5f, (random() - 0.6f) * 0.5f, random() - 0.5f});
        const RayHit hit = world.cast(from, way, 250.0f);
        const Vec3 end = from + way * hit.distance;
        CHECK(hit.distance >= 0.0f && hit.distance <= 250.01f);
        CHECK(end.y > world.groundAt(end.x, end.z) - 0.15f);
        if (hit.hit) {
            CHECK(std::fabs(length(hit.normal) - 1.0f) < 0.01f);
        }
    }
}

void lootIsFairAndReachable(const WorldMap& world) {
    const std::vector<LootItem> items = spreadLoot(world, 5);
    CHECK(items.size() > 420);
    std::set<Loot> kinds;
    for (const LootItem& item : items) {
        kinds.insert(item.loot);
        // It lies on a floor and a player fits there.
        const float floor = world.floorAt(item.place.x, item.place.z, 0.05f, item.place.y + 0.4f);
        CHECK(std::fabs(floor - item.place.y) < 0.30f);
        const Vec3 pushed = world.pushOut(item.place, Player::kRadius, 1.2f, 0.42f);
        CHECK(std::hypot(pushed.x - item.place.x, pushed.z - item.place.z) < 1.2f);
    }
    CHECK(kinds.size() == kLootCount);
    const std::vector<LootItem> same = spreadLoot(world, 5);
    CHECK(same.size() == items.size() && same.back().loot == items.back().loot);
}

// The weapon that everybody has after the jump.
void firstWeapon() {
    for (int id = 0; id < static_cast<int>(kGunCount); ++id) {
        Inventory bag;
        bag.startWith(id);
        const Gun& gun = bag.data();
        CHECK(bag.current() == Slot::kMain && gun.section == Section::kAR && gun.grade != Grade::kLegendary);
        CHECK(bag.gun() == (Inventory::startsWith(id) ? id : kDragonId));
        CHECK(bag.loaded(Slot::kMain) == gun.magazine && bag.spare(Slot::kMain) == 120 && bag.used() < bag.space());
        // Only once.
        bag.startWith(kDragonId);
        CHECK(bag.spare(Slot::kMain) == 120 && bag.count(Loot::kMainGun) == 1);
    }
}

void bagHasLimits() {
    Inventory bag;
    CHECK(bag.current() == Slot::kMelee);
    CHECK(!bag.select(Slot::kMain));
    CHECK(bag.space() == Inventory::kSpace[0] && bag.used() == 0);
    CHECK(bag.take(Loot::kMainGun, 30) == 1);
    CHECK(bag.current() == Slot::kMain && bag.loaded(Slot::kMain) == 30);
    CHECK(bag.take(Loot::kMainGun, 30) == 0);
    CHECK(bag.take(Loot::kSideGun, 5) == 1 && bag.loaded(Slot::kSide) == 5);
    CHECK(bag.current() == Slot::kMain);  // the better one stays in the hands
    // Only as much as the space allows, and better backpacks hold more.
    CHECK(bag.take(Loot::kRifleAmmo, 300) == Inventory::kSpace[0]);
    CHECK(bag.room(Loot::kRifleAmmo, 30) == 0 && bag.room(Loot::kDrink, 1) == 0);
    int before = bag.space();
    for (int level = 1; level <= 3; ++level) {
        CHECK(bag.take(Loot::kBackpack, level) == 1);
        CHECK(bag.packLevel() == level && bag.space() > before);
        before = bag.space();
        CHECK(bag.room(Loot::kBackpack, level) == 0);
    }
    CHECK(bag.take(Loot::kBackpack, 1) == 0);
    CHECK(bag.take(Loot::kRifleAmmo, 1000) == 170 && bag.used() == bag.space());
    CHECK(bag.drop(Loot::kRifleAmmo, 100) == 100 && bag.spare(Slot::kMain) == 270);
    CHECK(bag.take(Loot::kGrenade, 9) == 9);
    // Dropping a weapon keeps its rounds in it, so there is no free ammo.
    bag.update(1.0f);
    CHECK(bag.fire());
    CHECK(bag.drop(Loot::kMainGun, 1) == 29);
    CHECK(!bag.owns(Slot::kMain) && bag.current() == Slot::kSide);
    CHECK(bag.drop(Loot::kMainGun, 1) == -1);
    CHECK(bag.take(Loot::kMainGun, 29) == 1 && bag.loaded(Slot::kMain) == 29);

    // Two large guns and a pistol. A third large one takes the place of the one in the hands.
    Inventory three;
    CHECK(three.take(Loot::kMainGun, 30, 1) == 1 && three.take(Loot::kMainGun, 5, 3) == 1 && three.take(Loot::kSideGun, 12) == 1);
    CHECK(three.gun(Slot::kMain) == 1 && three.gun(Slot::kSecond) == 3 && three.count(Loot::kMainGun) == 2 && three.current() == Slot::kMain);
    CHECK(three.room(Loot::kMainGun, 1, 3) == 0 && three.backGun() == 3);
    CHECK(three.select(Slot::kSecond) && three.backGun() == 1 && three.placeFor(Loot::kMainGun) == Slot::kSecond);
    CHECK(three.take(Loot::kMainGun, 20, 13) == 1 && three.gun(Slot::kSecond) == 13 && three.gun(Slot::kMain) == 1);
    CHECK(three.drop(Loot::kMainGun, 1) == 20 && !three.owns(Slot::kSecond) && three.current() == Slot::kMain);
    CHECK(three.drop(Loot::kMainGun, 1) == 30 && three.current() == Slot::kSide && three.count(Loot::kMainGun) == 0);
    three.show(Slot::kSecond, 5, 6, 0, 2, 80.0f);
    CHECK(three.gun() == 5 && three.backGun() == 6 && three.packLevel() == 2 && three.health() == 80.0f);
    three.show(Slot::kSide, 8, -1, 0, 0, 10.0f);
    CHECK(three.gun() == 8 && three.backGun() == -1);

    Inventory hurt;
    CHECK(hurt.take(Loot::kMedkit, 1) == 1 && hurt.take(Loot::kDrink, 2) == 2);
    CHECK(!hurt.startHealing());
    hurt.hurt(150.0f);
    CHECK(hurt.startHealing() && hurt.healingWith() == Loot::kMedkit);
    CHECK(!hurt.fire());
    const auto wait = [&hurt](float seconds) {
        for (float t = 0.0f; t < seconds; t += 0.05f) {
            hurt.update(0.05f);
        }
    };
    wait(Inventory::kMedkitSeconds + 0.1f);
    CHECK_NEAR(hurt.health(), 125.0f);
    CHECK(hurt.medkits() == 0);
    hurt.spendEnergy(60.0f);
    CHECK(hurt.startHealing() && hurt.healingWith() == Loot::kDrink);
    wait(Inventory::kDrinkSeconds + 0.1f);
    CHECK_NEAR(hurt.health(), 150.0f);
    CHECK_NEAR(hurt.energy(), Inventory::kFullEnergy);
    CHECK(hurt.drinks() == 1);
}

void weaponsFireEquallyFast() {
    for (const int fps : {30, 60, 90, 120, 144}) {
        Inventory bag;
        bag.take(Loot::kMainGun, 30);
        const float step = 1.0f / static_cast<float>(fps);
        for (int i = 0; i < fps; ++i) {
            bag.update(step);
        }
        int shots = 0;
        for (int i = 0; i < fps * 2; ++i) {
            bag.update(step);
            shots += bag.fire() ? 1 : 0;
        }
        CHECK(shots >= 19 && shots <= 20);
    }
    // Empty, then reload.
    Inventory bag;
    bag.take(Loot::kSideGun, 12);
    bag.take(Loot::kPistolAmmo, 5);
    int shots = 0;
    for (int i = 0; i < 60 * 8; ++i) {
        bag.update(1.0f / 60.0f);
        shots += bag.fire() ? 1 : 0;
    }
    CHECK(shots == 17);
    CHECK(bag.loaded(Slot::kSide) == 0 && bag.spare(Slot::kSide) == 0);
}

// Pressing fire during a reload shoots with what is left. An empty weapon has to finish first.
void fireStopsReload(const WorldMap& world) {
    for (const int left : {12, 0}) {
        Battle battle;
        battle.start(world, 3);
        battle.bag().take(Loot::kMainGun, left);
        battle.bag().take(Loot::kRifleAmmo, 60);
        std::vector<SoundCue> cues;
        BattleInput input;
        input.feet = {0.0f, 60.0f, 0.0f};
        input.eye = input.chest = input.muzzle = {0.0f, 61.4f, 0.0f};
        input.look = {0.0f, 0.0f, -1.0f};
        const auto run = [&](int frames) {
            for (int i = 0; i < frames; ++i) {
                battle.update(world, input, 1.0f / 60.0f, cues);
                input.reload = input.fireNew = false;
            }
        };
        run(60);
        input.reload = true;
        run(20);
        CHECK(battle.bag().reloading());
        input.fire = input.fireNew = true;
        run(3);
        input.fire = false;
        CHECK(battle.bag().reloading() == (left == 0));
        CHECK(battle.bag().loaded(Slot::kMain) == (left > 0 ? left - 1 : 0));
        CHECK(battle.bag().spare(Slot::kMain) == 60);
        run(240);
        CHECK(battle.bag().loaded(Slot::kMain) == (left > 0 ? left - 1 : 30));
    }
}

BattleInput standAt(const WorldMap& world, const Target& target, float distance, float height) {
    BattleInput input;
    const float x = target.place.x + std::sin(target.turn) * distance;
    const float z = target.place.z - std::cos(target.turn) * distance;
    input.feet = {x, world.floorAt(x, z, 0.2f, 200.0f), z};
    input.chest = input.feet + Vec3{0.0f, 1.42f, 0.0f};
    input.muzzle = input.chest;
    input.eye = input.chest;
    input.look = normalize(target.place + Vec3{0.0f, height, 0.0f} - input.chest);
    input.steady = 0.0f;  // no spread
    return input;
}

void shotsHitTargets(const WorldMap& world) {
    Battle battle;
    battle.start(world, 3);
    battle.bag().take(Loot::kMainGun, 30);
    std::vector<SoundCue> cues;
    int tried = 0;
    for (std::size_t i = 0; i < battle.targets().size() && tried < 6; ++i) {
        BattleInput input = standAt(world, battle.targets()[i], 6.0f, 1.0f);
        const float free = length(battle.targets()[i].place + Vec3{0.0f, 1.0f, 0.0f} - input.chest);
        if (world.cast(input.chest, input.look, free).hit) {
            continue;
        }
        ++tried;
        const int before = battle.knockedDown();
        for (int k = 0; k < 40; ++k) {
            battle.update(world, input, 1.0f / 60.0f, cues);
        }
        input.fire = input.fireNew = true;
        for (int k = 0; k < 30 && battle.targets()[i].standing(); ++k) {
            battle.update(world, input, 1.0f / 60.0f, cues);
        }
        CHECK(battle.knockedDown() == before + 1);
        input.fire = input.fireNew = false;
        for (int k = 0; k < 60 * 7; ++k) {
            battle.update(world, input, 1.0f / 60.0f, cues);
        }
        CHECK(battle.targets()[i].standing());
        battle.bag().take(Loot::kRifleAmmo, 30);
        input.reload = true;
        battle.update(world, input, 1.0f / 60.0f, cues);
        input.reload = false;
        for (int k = 0; k < 150; ++k) {
            battle.update(world, input, 1.0f / 60.0f, cues);
        }
        CHECK(battle.bag().loaded(Slot::kMain) == 30);
    }
    CHECK(tried == 6);
    // On the head two hits are enough.
    bool head = false;
    const Target& target = battle.targets()[0];
    const BattleInput input = standAt(world, target, 6.0f, 1.66f);
    CHECK(target.cast(input.chest, input.look, &head) > 0.0f && head);
    CHECK(gunOf(kDragonId).damage * kHeadshot * 2.0f > Target::kFullHealth);
}

// The shotgun needs one shot from close by and is weak far away. A rifle stays strong.
void distanceMatters() {
    CHECK(powerAt(gunOf(5), 3.0f) == 1.0f && powerAt(gunOf(5), 30.0f) < 0.2f);
    CHECK(powerAt(gunOf(2), 20.0f) == 1.0f && powerAt(gunOf(2), 80.0f) < 0.5f);
    CHECK(powerAt(gunOf(kDragonId), 100.0f) == 1.0f && powerAt(gunOf(3), 500.0f) == 1.0f);
    CHECK(gunOf(2).secondsPerShot < gunOf(kDragonId).secondsPerShot && gunOf(2).damage < gunOf(kDragonId).damage);
    WorldMap world;
    world.generate(WorldMap::Kind::kWaiting);
    const auto shootAt = [&world](int id, float far) {
        Battle battle;
        battle.start(world, 3);
        std::vector<Body>& bodies = battle.bodies();
        const Vec3 feet{0.0f, 80.0f, 0.0f};
        const Vec3 other = feet + Vec3{0.0f, 0.0f, -far};
        bodies.resize(2);
        bodies[0] = {feet, feet + Vec3{0.0f, 1.7f, 0.0f}, 0, true};
        bodies[1] = {other, other + Vec3{0.0f, 1.7f, 0.0f}, 1, true};
        std::vector<SoundCue> cues;
        float sum = 0.0f;
        constexpr int kShots = 60;
        for (int i = 0; i < kShots; ++i) {
            battle.shoot(world, 0, id, feet + Vec3{0.0f, 1.05f, 0.0f}, {0.0f, 0.0f, -1.0f}, feet + Vec3{0.0f, 1.05f, -0.5f}, cues);
            for (const Hit& hit : battle.takeHits()) {
                sum += hit.damage;
            }
        }
        return sum / kShots;
    };
    std::printf("shotgun: %.0f at 3 m, %.0f at 6 m, %.0f at 15 m, %.0f at 28 m\n", static_cast<double>(shootAt(5, 3.0f)), static_cast<double>(shootAt(5, 6.0f)),
                static_cast<double>(shootAt(5, 15.0f)), static_cast<double>(shootAt(5, 28.0f)));
    CHECK(shootAt(5, 3.0f) > Inventory::kFullHealth);
    CHECK(shootAt(5, 15.0f) < Inventory::kFullHealth * 0.4f && shootAt(5, 28.0f) < 12.0f);
    CHECK(std::fabs(shootAt(kDragonId, 28.0f) - gunOf(kDragonId).damage) < 0.1f);
}

void wallsStopBullets(const WorldMap& world) {
    // A shot straight into the ground hits no target.
    Battle battle;
    battle.start(world, 3);
    battle.bag().take(Loot::kMainGun, 30);
    std::vector<SoundCue> cues;
    BattleInput input = standAt(world, battle.targets()[0], 4.0f, 1.0f);
    input.look = {0.0f, -1.0f, 0.0f};
    input.fire = input.fireNew = true;
    for (int k = 0; k < 60; ++k) {
        battle.update(world, input, 1.0f / 60.0f, cues);
    }
    CHECK(battle.knockedDown() == 0);
    CHECK(std::any_of(cues.begin(), cues.end(), [](const SoundCue& c) { return c.sound == Sound::kHitWall; }));
}

void grenadesExplodeOnce(const WorldMap& world) {
    for (const float step : {1.0f / 30.0f, 1.0f / 144.0f}) {
        Battle battle;
        battle.start(world, 3);
        battle.bag().take(Loot::kGrenade, 1);
        std::vector<SoundCue> cues;
        BattleInput input = standAt(world, battle.targets()[0], 6.0f, 1.0f);
        input.look = {0.0f, -1.0f, 0.0f};
        input.holdGrenade = true;
        battle.update(world, input, step, cues);
        CHECK(battle.bag().grenades() == 1);
        input.holdGrenade = false;
        input.throwGrenade = true;
        battle.update(world, input, step, cues);
        CHECK(battle.thrown() && battle.bag().grenades() == 0);
        input.throwGrenade = false;
        for (float t = 0.0f; t < 4.0f; t += step) {
            battle.update(world, input, step, cues);
        }
        CHECK(std::count_if(cues.begin(), cues.end(),
                            [](const SoundCue& c) { return c.sound == Sound::kExplosion; }) == 1);
        // It lay at the player's own feet.
        CHECK(battle.bag().health() < 120.0f);
    }
}

// The longer the finger waits, the farther the grenade flies.
void powerThrowsFarther(const WorldMap& range) {
    float before = 0.0f;
    for (const float power : {0.0f, 0.35f, 0.65f, 1.0f}) {
        Battle battle;
        battle.start(range, 5);
        std::vector<SoundCue> cues;
        BattleInput input;
        input.feet = {0.0f, range.floorAt(0.0f, 20.0f, 0.3f, 50.0f), 20.0f};
        input.eye = input.feet + Vec3{0.0f, 1.55f, 0.0f};
        input.chest = input.feet + Vec3{0.0f, 1.25f, 0.0f};
        input.look = normalize({0.0f, 0.05f, -1.0f});
        battle.bag().take(Loot::kGrenade, 1);
        input.throwPower = power;
        input.holdGrenade = true;
        battle.update(range, input, 1.0f / 60.0f, cues);
        const float reach = battle.throwReach();
        CHECK(reach > before + 2.0f);
        before = reach;
        input.holdGrenade = false;
        input.throwGrenade = true;
        battle.update(range, input, 1.0f / 60.0f, cues);
        CHECK(battle.bag().grenades() == 0);
        const auto deeds = battle.takeDeeds();
        CHECK(!deeds.empty() && deeds.back().gun == -1);
        if (!deeds.empty()) {
            CHECK_NEAR(deeds.back().power, power);
        }
    }
    CHECK(before > 20.0f && before < 60.0f);
}

// Shots at a door are told to the match, and an explosion hits all doors near it.
void shotsMeetDoors(const WorldMap& world) {
    world.closeDoors();
    Battle battle;
    battle.start(world, 5);
    std::vector<SoundCue> cues;
    const Door& d = world.doors()[0];
    const Vec3 middle = (d.low + d.high) * 0.5f;
    const Vec3 way = d.high.x - d.low.x > d.high.z - d.low.z ? Vec3{0.0f, 0.0f, 1.0f} : Vec3{1.0f, 0.0f, 0.0f};
    battle.shoot(world, 1, 1, middle - way * 0.6f, way, middle - way * 0.6f, cues);
    auto hits = battle.takeDoorHits();
    CHECK(hits.size() == 1 && hits[0].door == 0 && hits[0].damage > 10.0f && hits[0].by == 1);
    battle.burstDoor(d, way, cues);
    CHECK(std::any_of(cues.begin(), cues.end(), [](const SoundCue& c) { return c.sound == Sound::kDoorBreak; }));
    for (std::size_t i = 0; i < world.doors().size(); ++i) {
        world.setDoor(i, DoorState::kOpen);
    }
    battle.shoot(world, 1, 1, middle - way * 0.6f, way, middle - way * 0.6f, cues);
    hits = battle.takeDoorHits();
    CHECK(std::none_of(hits.begin(), hits.end(), [](const Battle::DoorHit& h) { return h.door == 0; }));
}

// A bullet breaks the pane on its way, once, and an explosion breaks all around it.
void glassBreaks(const WorldMap& world) {
    CHECK(!world.panes().empty());
    Battle battle;
    battle.start(world, 5);
    CHECK(battle.brokenGlass().size() == world.panes().size() && battle.panesBroken() == 0);
    std::vector<SoundCue> cues;
    const auto count = [&cues](Sound sound) {
        return std::count_if(cues.begin(), cues.end(), [sound](const SoundCue& c) { return c.sound == sound; });
    };
    int hit = 0;
    int tried = 0;
    for (std::size_t i = 0; i < world.panes().size() && tried < 40; i += world.panes().size() / 40 + 1) {
        const Block& pane = world.panes()[i];
        const Vec3 middle = (pane.low + pane.high) * 0.5f;
        const Vec3 size = pane.high - pane.low;
        const Vec3 way = size.x < size.z ? Vec3{1.0f, 0.0f, 0.0f} : Vec3{0.0f, 0.0f, 1.0f};
        ++tried;
        cues.clear();
        battle.shoot(world, 1, 1, middle - way * 0.6f, way, middle - way * 0.6f, cues);
        hit += battle.brokenGlass()[i] != 0 && count(Sound::kGlass) >= 1 ? 1 : 0;
        cues.clear();
        battle.shoot(world, 1, 1, middle - way * 0.6f, way, middle - way * 0.6f, cues);
        CHECK(count(Sound::kGlass) == 0 || battle.brokenGlass()[i] == 0);
    }
    CHECK(hit > tried * 8 / 10);
    battle.start(world, 6);
    CHECK(battle.panesBroken() == 0);
    battle.touchGlass(world, (world.panes()[0].low + world.panes()[0].high) * 0.5f, 0.4f, {1.0f, 0.0f, 0.0f}, cues);
    CHECK(battle.panesBroken() >= 1 && battle.brokenGlass()[0] != 0);
}

void lootWaitsForAChoice(const WorldMap& world) {
    Battle battle;
    battle.start(world, 8);
    std::vector<SoundCue> cues;
    BattleInput input;
    CHECK(battle.loot()[0].loot == Loot::kMainGun);
    input.feet = battle.loot()[0].place;
    input.chest = input.feet + Vec3{0.0f, 1.4f, 0.0f};
    for (int i = 0; i < 60; ++i) {
        battle.update(world, input, 1.0f / 60.0f, cues);
    }
    // Standing on it is not enough.
    CHECK(!battle.bag().owns(Slot::kMain));
    CHECK(battle.nearby().size() >= 2 && battle.nearby()[0] == 0 && battle.nearby()[1] == 1);
    input.pick = 1;
    battle.update(world, input, 1.0f / 60.0f, cues);
    CHECK(battle.bag().spare(Slot::kMain) == 30 && battle.loot()[1].taken);
    CHECK(!battle.bag().owns(Slot::kMain));
    input.pick = 0;
    battle.update(world, input, 1.0f / 60.0f, cues);
    CHECK(battle.bag().owns(Slot::kMain) && battle.loot()[0].taken);
    CHECK(!battle.notes().empty());
    input.pick = 5;  // a row that is gone
    battle.update(world, input, 1.0f / 60.0f, cues);

    // Dropped things lie near the player and can be picked up again.
    CHECK(battle.drop(world, Loot::kRifleAmmo, 20, input.feet, 0.3f, cues));
    CHECK(battle.bag().spare(Slot::kMain) == 10);
    input.pick = -1;
    battle.update(world, input, 1.0f / 60.0f, cues);
    CHECK(!battle.nearby().empty());
    const LootItem dropped = battle.loot()[battle.nearby().back()];
    CHECK(dropped.loot == Loot::kRifleAmmo && dropped.amount == 20);
    CHECK(length(dropped.place - input.feet) < 1.6f);
    CHECK(!battle.drop(world, Loot::kMedkit, 1, input.feet, 0.3f, cues));
    // A full bag takes only a part, the rest stays.
    battle.bag().take(Loot::kRifleAmmo, 180);
    input.pick = static_cast<int>(battle.nearby().size()) - 1;
    battle.update(world, input, 1.0f / 60.0f, cues);
    CHECK(battle.bag().used() == battle.bag().space());
    CHECK(battle.loot()[battle.nearby().back()].amount == 10);
}

void smartPickTakesWhatHelps(const WorldMap& world) {
    Battle battle;
    battle.start(world, 8);
    std::vector<SoundCue> cues;
    BattleInput input;
    input.feet = battle.loot()[0].place;
    input.chest = input.feet + Vec3{0.0f, 1.4f, 0.0f};
    input.smartPick = true;
    CHECK(battle.fits(Loot::kRifleAmmo) == 0);
    const auto wait = [&](float seconds) {
        for (int i = 0; i < static_cast<int>(seconds * 60.0f); ++i) {
            battle.update(world, input, 1.0f / 60.0f, cues);
        }
    };
    wait(2.0f);
    // The gun, then the rounds for it.
    CHECK(battle.bag().owns(Slot::kMain) && battle.loot()[0].taken);
    CHECK(battle.bag().spare(Slot::kMain) >= 30 && battle.fits(lootOf(gunOf(battle.bag().gun(Slot::kMain)).ammo)) >= 1);
    battle.bag().select(Slot::kMain);
    CHECK(battle.fits(lootOf(battle.bag().data().ammo)) == 2 && battle.fits(Loot::kMedkit) == 0);
    // What the player puts down stays there.
    const Loot rounds = lootOf(battle.bag().data().ammo);
    CHECK(battle.drop(world, rounds, 10, input.feet, 0.3f, cues));
    const int now = battle.bag().spare(Slot::kMain);
    wait(2.0f);
    CHECK(battle.bag().spare(Slot::kMain) == now);
    // Other rounds and more than enough are not wanted.
    LootItem other;
    other.loot = rounds == Loot::kRocketAmmo ? Loot::kArrowAmmo : Loot::kRocketAmmo;
    CHECK(!battle.wanted(other));
    other.loot = Loot::kBackpack;
    other.amount = 2;
    CHECK(battle.wanted(other));
    battle.bag().take(Loot::kBackpack, 3);
    CHECK(!battle.wanted(other));
}

void legsStayCalm(const WorldMap& world) {
    // Long after the start, the stick goes round and round, like in a video from a player.
    for (const int fps : {60, 120, 144}) {
        const float step = 1.0f / static_cast<float>(fps);
        Player player;
        player.placeOnGround(world, 20.0f, 40.0f);
        HeroMotion motion;
        PlayerInput input;
        const auto run = [&](float seconds, float circles, bool face, float* most) {
            float before = 0.0f;
            bool first = true;
            const int steps = motion.steps();
            for (float t = 0.0f; t < seconds; t += step) {
                const float a = t * circles * 6.2831853f;
                const float push = 0.75f + 0.25f * std::sin(t * 9.0f);
                input.moveX = std::sin(a) * push;
                input.moveY = std::cos(a) * push;
                input.face = face;
                player.update(world, input, step);
                HeroMotion::Hands hands;
                hands.strafe = face;
                const HeroPose& pose = motion.update(player, hands, step);
                if (!first) {
                    *most = std::max(*most, std::fabs(pose.legSwing[0] - before) / step);
                }
                before = pose.legSwing[0];
                first = false;
            }
            return motion.steps() - steps;
        };
        float most = 0.0f;
        run(30.0f, 0.10f, false, &most);
        most = 0.0f;
        const int steps = run(6.0f, 1.3f, false, &most);
        CHECK(most < 26.0f);              // radians per second
        CHECK(steps > 6 && steps < 36);  // at most six steps per second
        most = 0.0f;
        run(6.0f, 1.3f, true, &most);
        CHECK(most < 36.0f);
    }
}

// The body glides while running: only a soft wave, and never a jump between two pictures.
void runningIsSmooth(const WorldMap& range) {
    for (const bool sprint : {false, true}) {
        Player player;
        player.placeOnGround(range, 0.0f, 20.0f);
        HeroMotion motion;
        PlayerInput input;
        input.moveY = 1.0f;
        input.sprint = sprint;
        float low = 9.0f;
        float high = -9.0f;
        float last = 0.0f;
        float knee[2] = {0.0f, 0.0f};
        for (int k = 0; k < 220; ++k) {
            player.update(range, input, 1.0f / 60.0f);
            const HeroPose& pose = motion.update(player, {}, 1.0f / 60.0f);
            const float y = pose.hips.y;
            if (k > 80) {
                for (int i = 0; i < 2; ++i) {
                    CHECK(std::fabs(pose.knee[i] - knee[i]) < 0.48f);  // no leg snaps straight
                }
                low = std::min(low, y);
                high = std::max(high, y);
                CHECK(std::fabs(y - last) < 0.012f);
            }
            last = y;
            knee[0] = pose.knee[0];
            knee[1] = pose.knee[1];
        }
        CHECK(player.speed() > 4.0f && high - low < 0.045f);
    }
}

// The jump is a real movement: knees come up, nothing jumps between two pictures, and the landing is soft.
void jumpingFlows(const WorldMap& range) {
    for (const bool running : {false, true}) {
        Player player;
        player.placeOnGround(range, 0.0f, 20.0f);
        HeroMotion motion;
        PlayerInput input;
        input.moveY = running ? 1.0f : 0.0f;
        input.sprint = running;
        HeroPose before;
        for (int k = 0; k < 90; ++k) {
            player.update(range, input, 1.0f / 60.0f);
            before = motion.update(player, {}, 1.0f / 60.0f);
        }
        const float standing = before.hips.y;
        float knees = 0.0f;
        float lowest = 9.0f;
        for (int k = 0; k < 120; ++k) {
            input.jump = k == 0;
            player.update(range, input, 1.0f / 60.0f);
            const HeroPose now = motion.update(player, {}, 1.0f / 60.0f);
            for (int i = 0; i < 2; ++i) {
                CHECK(std::fabs(now.legSwing[i] - before.legSwing[i]) < 0.42f);
                CHECK(std::fabs(now.knee[i] - before.knee[i]) < 0.55f);
            }
            CHECK(std::fabs(now.hips.y - before.hips.y) < 0.09f);
            if (player.travel() == Travel::kAir) {
                knees = std::max(knees, std::min(now.knee[0], now.knee[1]));
            } else {
                lowest = std::min(lowest, now.hips.y);
            }
            before = now;
        }
        CHECK(running || knees > 0.8f);
        CHECK(lowest < standing - 0.05f);
        CHECK(std::fabs(before.hips.y - standing) < 0.06f);
    }
}

// The woman in the app: three forms, only bones that the game knows, and light enough for a phone.
void snowAngelIsComplete(const std::string& assets) {
    std::ifstream stream(assets + "/characters/female.glb", std::ios::binary);
    const std::vector<uint8_t> file{std::istreambuf_iterator<char>(stream), {}};
    character::GltfModel model;
    std::string error;
    CHECK(character::loadGlb(file, &model, &error));
    CHECK(model.joints.size() == 21 && model.lods() == 3);
    CHECK(model.height > 1.6f && model.height < 1.85f);
    std::array<std::size_t, 3> triangles{};
    for (const character::GltfPart& part : model.parts) {
        triangles[static_cast<std::size_t>(part.lod)] += part.indices.size() / 3;
        CHECK(!part.staff);
        for (const auto& vertex : part.vertices) {
            for (const auto bone : vertex.bone) {
                CHECK(bone < model.joints.size());
            }
        }
    }
    CHECK(triangles[0] > 20000 && triangles[0] < 40000 && triangles[1] < 10000 && triangles[2] < 3200);
}

void warriorIsComplete(const std::string& assets) {
    std::ifstream stream(assets + "/characters/angkor.glb", std::ios::binary);
    const std::vector<uint8_t> file{std::istreambuf_iterator<char>(stream), {}};
    character::GltfModel model;
    std::string error;
    CHECK(character::loadGlb(file, &model, &error));
    CHECK(model.joints.size() == 24 && model.lods() == 3);
    std::array<std::size_t, 3> body{};
    std::array<std::size_t, 3> sword{};
    for (const character::GltfPart& part : model.parts) {
        (part.staff ? sword : body)[static_cast<std::size_t>(part.lod)] += part.indices.size() / 3;
    }
    CHECK(body[0] < 45000 && body[1] < 12000 && body[2] < 3500);
    CHECK(sword[0] > 1000 && sword[1] > 0 && sword[2] > 0);
}

// Every second jump out of a sprint turns once around and ends upright. Never with a gun.
void flipsLandOnTheFeet() {
    WorldMap world;
    world.generate();
    for (const bool armed : {false, true}) {
        Player player;
        player.placeOnGround(world, 24.0f, 64.0f);
        HeroMotion motion;
        HeroMotion::Hands hands;
        hands.held = armed ? HeroPose::Held::kRifle : HeroPose::Held::kNothing;
        PlayerInput input;
        input.moveY = 1.0f;
        input.sprint = true;
        int flips = 0;
        float before = 0.0f;
        for (int k = 0; k < 420; ++k) {
            input.jump = k == 60 || k == 180 || k == 300;
            player.update(world, input, 1.0f / 60.0f);
            const HeroPose& pose = motion.update(player, hands, 1.0f / 60.0f);
            // No frame jumps.
            CHECK(std::fabs(std::remainder(pose.flip - before, 6.2831853f)) < 0.45f);
            flips += before > 2.0f && pose.flip < -2.0f ? 1 : 0;
            before = pose.flip;
            if (k == 59 || k == 179 || k == 299 || k == 419) {
                CHECK(pose.flip == 0.0f);
            }
        }
        CHECK(flips == (armed ? 0 : 1));
    }
}

// Guns with another body point the same way and are as long as before.
void specialGunsFit() {
    for (int body = 1; body <= kGunBodies; ++body) {
        MeshBuilder whole;
        buildSpecialBody(whole, body);
        buildSpecialMagazine(whole, body);
        float front = -9.0f;
        float back = 9.0f;
        float side = 0.0f;
        for (const MeshVertex& v : whole.vertices()) {
            front = std::max(front, v.position.z);
            back = std::min(back, v.position.z);
            side = std::max(side, std::fabs(v.position.x));
        }
        CHECK(std::fabs(front - gunOf(kDragonId).muzzle) < 0.02f && back < -0.30f && back > -0.42f && side < 0.05f);
    }
    for (const Finish& finish : kFinishes) {
        // The painted one needs its file, which is not here.
        const int body = finish.body == kFileBody || !suitsGun(finish, kDragonId) ? 0 : finish.body;
        CHECK(GearModels::bodyOf(kDragonId, &finish) == body);
        CHECK(GearModels::bodyOf(kViperId, &finish) == 0);
        CHECK((GearModels::paintOf(kDragonId, &finish) == nullptr) == (body > 0 || !suitsGun(finish, kDragonId)));
    }
}

void mixerIsCleanAndCalm(const std::string& assets) {
    std::ifstream stream(assets + "/sounds.bin", std::ios::binary);
    std::vector<uint8_t> file{std::istreambuf_iterator<char>(stream), {}};
    Mixer mixer;
    std::vector<float> out(48000 * 2);
    mixer.play(Sound::kRifle);  // without sounds nothing happens
    mixer.render(out.data(), 480, 48000);
    CHECK(std::all_of(out.begin(), out.end(), [](float s) { return s == 0.0f; }));
    std::vector<uint8_t> damaged(file.begin(), file.begin() + static_cast<long>(file.size() / 2));
    CHECK(!mixer.load(damaged));
    CHECK(!mixer.load({}));
    CHECK(mixer.load(file));
    {
        // A file of a newer or older version: the sounds that both know still play.
        const uint32_t half = 4;
        std::vector<uint8_t> few(file.begin(), file.begin() + 12);
        std::memcpy(few.data() + 8, &half, 4);
        std::size_t bytes = 0;
        for (std::size_t i = 0; i < half; ++i) {
            uint32_t length = 0;
            std::memcpy(&length, file.data() + 12 + i * 8, 4);
            bytes += length * 2;
        }
        few.insert(few.end(), file.begin() + 12, file.begin() + 12 + half * 8);
        const auto body = file.begin() + 12 + static_cast<long>(kSoundCount * 8);
        few.insert(few.end(), body, body + static_cast<long>(bytes));
        Mixer older;
        CHECK(older.load(few));
        older.play(Sound::kGlass);  // is not in it
        older.render(out.data(), 480, 48000);
        CHECK(std::all_of(out.begin(), out.begin() + 960, [](float s) { return s == 0.0f; }));
        older.play(Sound::kClick);
        older.render(out.data(), 4800, 48000);
        CHECK(std::any_of(out.begin(), out.end(), [](float s) { return std::fabs(s) > 0.05f; }));
        std::fill(out.begin(), out.end(), 0.0f);
    }

    const auto loudest = [&](int from, int to, int side) {
        float most = 0.0f;
        for (int i = from; i < to; ++i) {
            most = std::max(most, std::fabs(out[static_cast<std::size_t>(i * 2 + side)]));
        }
        return most;
    };
    mixer.render(out.data(), 4800, 48000);
    CHECK(loudest(0, 4800, 0) == 0.0f);
    // From the right side.
    mixer.play(Sound::kRifle, 1.0f, 1.0f);
    mixer.render(out.data(), 48000, 48000);
    CHECK(loudest(0, 48000, 1) > 0.4f);
    CHECK(loudest(0, 48000, 0) < 0.01f);
    const auto sharpness = [&] {
        float most = 0.0f;
        for (int i = 1; i < 4800; ++i) {
            most = std::max(most, std::fabs(out[static_cast<std::size_t>(i * 2 + 1)] - out[static_cast<std::size_t>(i * 2 - 1)]));
        }
        return most;
    };
    const float close = sharpness();
    mixer.render(out.data(), 48000, 48000);
    // From far away it is dull: the sharp beginning is gone.
    mixer.play(Sound::kRifle, 1.0f, 1.0f, 1.0f, 0.1f);
    mixer.render(out.data(), 48000, 48000);
    CHECK(loudest(0, 48000, 1) > 0.05f && sharpness() < close * 0.5f);
    mixer.render(out.data(), 48000, 48000);
    // It ends by itself.
    mixer.render(out.data(), 4800, 48000);
    CHECK(loudest(0, 4800, 1) == 0.0f);
    // Far too much at once stays within the limits.
    for (int i = 0; i < 400; ++i) {
        mixer.play(Sound::kExplosion);
    }
    mixer.render(out.data(), 48000, 44100);
    CHECK(loudest(0, 48000, 0) <= 1.0f);
    mixer.render(out.data(), 48000, 44100);
    // A loop goes on without jumps, and stops softly.
    mixer.repeat(Sound::kTurtleWalk, 0.5f, 1.8f);
    mixer.repeat(Sound::kTurtleWalk, 0.0f, 1.0f);
    mixer.repeat(Sound::kPlane, 1.0f);
    for (int k = 0; k < 8; ++k) {
        mixer.render(out.data(), 48000, 48000);
        CHECK(loudest(24000, 48000, 0) > 0.2f);
        float jump = 0.0f;
        for (int i = 1; i < 48000; ++i) {
            jump = std::max(jump, std::fabs(out[static_cast<std::size_t>(i * 2)] -
                                            out[static_cast<std::size_t>(i * 2 - 2)]));
        }
        CHECK(jump < 0.15f);
    }
    mixer.repeat(Sound::kPlane, 0.0f);
    mixer.render(out.data(), 48000, 48000);
    mixer.render(out.data(), 48000, 48000);
    mixer.render(out.data(), 4800, 48000);
    CHECK(loudest(0, 4800, 0) == 0.0f);
    // Sound off.
    mixer.setVolume(0.0f);
    mixer.render(out.data(), 24000, 48000);
    mixer.play(Sound::kRifle);
    mixer.render(out.data(), 24000, 48000);
    CHECK(loudest(0, 24000, 0) < 0.001f);
}

void scopesAndShields(const WorldMap& world) {
    constexpr int kNone = Inventory::kNoSight;
    Inventory bag;
    CHECK(bag.sight() == kNone);
    CHECK(bag.take(Loot::kScope, 2) == 1 && bag.sight() == kNone);  // it needs a gun
    CHECK(bag.take(Loot::kMainGun, 30) == 1 && bag.sight() == 2 && bag.sightCount() == 1);
    // x1 has to be found too. It does not take the place of a better one.
    bag.setSight(0);
    CHECK(bag.sight() == 2 && bag.take(Loot::kScope, Inventory::kOpenScope) == 1 && bag.sight() == 2);
    bag.nextSight();
    CHECK(bag.sight() == 0 && bag.scopes(2) == 1 && bag.scopesOnGuns(2) == 0 && bag.scopesOnGuns(0) == 1);
    bag.nextSight();
    CHECK(bag.sight() == 2);
    // x8 does not fit on a rifle, an SMG takes x3 at most.
    CHECK(bag.take(Loot::kScope, 7) == 1 && !bag.canSight(7) && bag.sight() == 2 && !bag.mount(Slot::kMain, 7));
    CHECK(Inventory::kZooms[7] == 8.0f && mostSight(3) == 7 && mostSight(2) == 2 && mostSight(5) == 0);
    // A rifle takes x4 at most.
    CHECK(bag.take(Loot::kScope, 5) == 1 && bag.sight() == 2 && !bag.canSight(5));
    // The second gun, a sniper rifle, takes the x8 from the bag. What is on the first one can move over.
    CHECK(bag.take(Loot::kMainGun, 5, 3) == 1 && bag.sight(Slot::kSecond) == 7 && bag.sight(Slot::kMain) == 2);
    CHECK(bag.mount(Slot::kSecond, 2) && bag.sight(Slot::kMain) == kNone && bag.scopes(7) == 1 && bag.scopes(2) == 1);
    bag.unmount(Slot::kSecond);
    CHECK(bag.sight(Slot::kSecond) == 3);  // the one that is built in
    // A gun that is dropped leaves its scope here.
    CHECK(bag.mount(Slot::kSecond, 7) && bag.dropGun(Slot::kSecond) >= 0 && bag.scopes(7) == 1 && bag.scopesOnGuns(7) == 0);
    // Dropping scopes, and two of a kind at most.
    CHECK(bag.count(Loot::kScope) == 4 && bag.drop(Loot::kScope, 7) == 7 && bag.drop(Loot::kScope, 7) == 0);
    CHECK(bag.drop(Loot::kScope, Inventory::kOpenScope) == Inventory::kOpenScope && bag.count(Loot::kScope) == 2);
    CHECK(bag.take(Loot::kScope, 5) == 1 && bag.take(Loot::kScope, 5) == 0);
    Inventory fast;
    CHECK(fast.take(Loot::kMainGun, 30, 2) == 1 && fast.take(Loot::kScope, 7) == 1 && fast.sight() == kNone && fast.take(Loot::kScope, 1) == 1 && fast.sight() == 1);
    CHECK(bag.used() == 0);

    // A vehicle between two fighters stops the bullet, whichever way it stands.
    Battle battle;
    battle.start(world, 3);
    const Vec3 from{20.0f, 60.0f, 40.0f};
    const Vec3 way{0.0f, 0.0f, -1.0f};
    std::vector<Body>& bodies = battle.bodies();
    bodies.resize(3);
    bodies[1] = {from + Vec3{0.0f, -1.5f, 0.0f}, from + Vec3{0.0f, 0.2f, 0.0f}, 1, true};
    bodies[2] = {from + way * 20.0f + Vec3{0.0f, -1.2f, 0.0f}, from + way * 20.0f + Vec3{0.0f, 0.5f, 0.0f}, 2, true};
    std::vector<SoundCue> cues;
    CHECK(battle.shoot(world, 1, kDragonId, from, way, from, cues));
    CHECK(battle.takeHits().size() == 1);
    for (const float turn : {0.0f, 0.7f, 1.57f, 3.0f}) {
        battle.shields() = {{from + way * 10.0f, {1.0f, 0.5f, 2.0f}, turn}};
        CHECK(!battle.shoot(world, 1, kDragonId, from, way, from, cues));
        // Beside it the way is free.
        battle.shields() = {{from + way * 10.0f + Vec3{3.0f, 0.0f, 0.0f}, {1.0f, 0.5f, 2.0f}, turn}};
        CHECK(battle.shoot(world, 1, kDragonId, from, way, from, cues));
    }
}

// Each of the 40 weapons is picked up, used on an enemy, and must do what it promises.
void everyWeaponWorks(const WorldMap& world) {
    std::set<std::string> names;
    std::set<std::string> categories;
    std::set<Section> sections;
    // An open place without anything within reach.
    const Vec3 up{0.0f, 60.0f, 0.0f};
    for (int id = 1; id < static_cast<int>(kGunCount); ++id) {
        const Gun& gun = gunOf(id);
        names.insert(gun.name);
        categories.insert(gun.category);
        sections.insert(gun.section);
        const bool heals = gun.shot == Shot::kMist;
        Battle battle;
        battle.start(world, 3);
        battle.bag().setEndless(true);
        const Loot loot = lootOf(gun.slot);
        CHECK(battle.bag().take(loot, gun.magazine, id) == 1);
        CHECK(battle.bag().gun(gun.slot) == id);
        battle.bag().select(gun.slot);
        BattleInput input;
        input.feet = Vec3{20.0f, 0.0f, 75.0f} + (flies(gun.shot) ? Vec3{0.0f, world.floorAt(20.0f, 75.0f, 0.1f, 200.0f), 0.0f} : up);
        input.chest = input.muzzle = input.eye = input.feet + Vec3{0.0f, 1.42f, 0.0f};
        input.steady = 0.0f;
        const float far = std::min(gun.slot == Slot::kMelee ? 1.4f : 9.0f, gun.range * 0.7f);
        const Vec3 way{0.0f, 0.0f, -1.0f};
        Vec3 feet = input.feet + way * far;
        if (flies(gun.shot)) {
            feet.y = world.floorAt(feet.x, feet.z, 0.1f, 200.0f);
        }
        std::vector<Body>& bodies = battle.bodies();
        bodies.resize(2);
        bodies[0] = {input.feet, input.feet + Vec3{0.0f, 1.7f, 0.0f}, 0, true};
        bodies[1] = {feet, feet + Vec3{0.0f, 1.7f, 0.0f}, heals ? 0 : 1, true};
        std::vector<SoundCue> cues;
        float damage = 0.0f;
        float healed = 0.0f;
        bool right = true;
        bool pulls = false;
        for (int tries = 0; tries < 4 && damage + healed == 0.0f; ++tries) {
            input.look = normalize(feet + Vec3{0.0f, (heals ? 0.0f : 1.0f) + 0.35f * static_cast<float>(tries), 0.0f} - input.chest);
            for (int k = 0; k < 60 * 6; ++k) {
                input.fire = k > 40 && k % 60 > 10;
                input.fireNew = k > 40 && k % 60 == 11;
                battle.update(world, input, 1.0f / 60.0f, cues);
                for (const Hit& hit : battle.takeHits()) {
                    damage += hit.damage;
                    right &= hit.gun == id && hit.victim == 1 && hit.by == 0;
                }
                for (const auto& [who, health] : battle.takeHeals()) {
                    healed += health;
                }
                for (const Battle::Field& field : battle.fields()) {
                    pulls |= !field.heals && field.gun == id;
                }
            }
        }
        if (heals ? healed <= 0.0f : damage <= 0.0f || !right) {
            std::fprintf(stderr, "%s: damage %.1f, healed %.1f\n", gun.name, damage, healed);
        }
        CHECK(right);
        CHECK(heals ? healed > 0.0f && damage == 0.0f : damage > 0.0f);
        CHECK(pulls == (gun.shot == Shot::kGravity));
        // Nothing keeps flying forever.
        input.fire = input.fireNew = false;
        for (int k = 0; k < 60 * 12; ++k) {
            battle.update(world, input, 1.0f / 60.0f, cues);
        }
        CHECK(battle.thingsInTheAir() == 0 && battle.fields().empty());
    }
    CHECK(names.size() == 40 && categories.size() == 40 && sections.size() == kSectionCount);
}

void gunsAreSwapped(const WorldMap& world) {
    Battle battle;
    battle.start(world, 9);
    battle.bag().take(Loot::kMainGun, 20, 1);
    battle.bag().take(Loot::kMainGun, 20, 2);  // both places are full
    const Vec3 feet = battle.loot()[0].place;
    battle.spill(Loot::kMainGun, 3, feet, 3);
    std::vector<SoundCue> cues;
    BattleInput input;
    input.feet = feet;
    input.chest = input.eye = input.muzzle = feet + Vec3{0.0f, 1.4f, 0.0f};
    input.look = {0.0f, 0.0f, -1.0f};
    battle.update(world, input, 0.016f, cues);
    for (std::size_t i = 0; i < battle.nearby().size(); ++i) {
        const LootItem& item = battle.loot()[battle.nearby()[i]];
        if (item.gun == 3 && item.amount == 3) {
            input.pick = static_cast<int>(i);
        }
    }
    CHECK(input.pick >= 0);
    battle.update(world, input, 0.016f, cues);
    CHECK(battle.bag().gun(Slot::kMain) == 3 && battle.bag().loaded(Slot::kMain) == 3);
    // The old one lies on the ground with its rounds.
    CHECK(std::any_of(battle.loot().begin(), battle.loot().end(), [&](const LootItem& item) {
        return !item.taken && item.gun == 1 && item.amount == 20 && length(item.place - feet) < 3.0f;
    }));
}

void gunsLeaveMarks(const WorldMap& world) {
    Battle battle;
    battle.start(world, 5);
    // Straight down into the ground.
    const Vec3 feet{20.0f, world.floorAt(20.0f, 75.0f, 0.1f, 200.0f), 75.0f};
    const Vec3 hands = feet + Vec3{0.0f, 1.4f, 0.0f};
    std::vector<SoundCue> cues;
    for (int i = 0; i < 100; ++i) {
        battle.shoot(world, 0, kDragonId, hands, normalize({0.4f, -1.0f, 0.1f}), hands, cues);
    }
    CHECK(battle.casesOut() > 50 && battle.casesOut() <= 90);
    CHECK(battle.scarsLeft() > 50 && battle.scarsLeft() <= 90);
    BattleInput input;
    input.feet = feet;
    input.chest = input.eye = input.muzzle = hands;
    input.look = {0.0f, 0.0f, -1.0f};
    for (int k = 0; k < 60 * 18; ++k) {
        battle.update(world, input, 1.0f / 60.0f, cues);
    }
    CHECK(battle.casesOut() == 0 && battle.scarsLeft() == 0);
}

void starsBringTheBest(const WorldMap& world) {
    std::set<int> seen;
    for (uint32_t seed = 1; seed <= 12; ++seed) {
        Battle battle;
        battle.start(world, seed);
        for (const LootItem& item : battle.loot()) {
            CHECK(!isGun(item.loot) || gunOf(item.gun).grade != Grade::kLegendary);
        }
        SafeZone zone;
        zone.start(world, seed);
        Airdrops drops;
        drops.start(seed);
        std::vector<SoundCue> cues;
        int started = 0;
        int landed = 0;
        int opened = 0;
        const std::size_t before = battle.loot().size();
        const Vec3 nowhere{0.0f, 9000.0f, 0.0f};
        for (int k = 0; k < 60 * 200; ++k) {
            std::size_t which = 99;
            // The hero comes to the first one as soon as it lies there.
            const bool there = !drops.list().empty() && drops.list()[0].landed();
            const Airdrops::News news = drops.update(world, zone, there ? drops.list()[0].place : nowhere, battle, 1.0f / 60.0f, cues, &which);
            started += news == Airdrops::News::kStarted ? 1 : 0;
            landed += news == Airdrops::News::kLanded ? 1 : 0;
            opened += news == Airdrops::News::kOpened ? 1 : 0;
            CHECK(news == Airdrops::News::kNone || which < drops.list().size());
        }
        CHECK(started >= 2 && landed >= 2 && opened >= 1);
        CHECK(battle.loot().size() >= before + 6);
        for (std::size_t i = before; i < battle.loot().size(); ++i) {
            const LootItem& item = battle.loot()[i];
            CHECK(std::fabs(item.place.y - world.floorAt(item.place.x, item.place.z, 0.1f, item.place.y + 0.3f)) < 0.3f);
            if (isGun(item.loot)) {
                CHECK(gunOf(item.gun).grade >= Grade::kEpic);
                seen.insert(item.gun);
            }
        }
        CHECK(std::any_of(cues.begin(), cues.end(), [](const SoundCue& c) { return c.sound == Sound::kStarLand; }));
    }
    CHECK(seen.size() >= 6);
}

void botsPlayWholeMatches(const WorldMap& world) {
    for (const int teamSize : {1, 4}) {
        Navigation navigation(world);
        Bots bots;
        Battle battle;
        SafeZone zone;
        Player hero;
        const Flight flight = Flight::across(0.37f);
        hero.board(flight);
        bots.gather(77, teamSize, BotLevel::kNormal);
        CHECK(bots.list().size() == 31);
        battle.start(world, 5);
        zone.start(world, 5);
        const Bots::Scene scene{&world, &navigation, &battle, &zone, &hero, false};
        bots.boardPlane(scene, flight);
        std::vector<SoundCue> cues;
        constexpr float kStep = 1.0f / 30.0f;
        int armedAtTwoMinutes = 0;
        int knockouts = 0;
        float seconds = 0.0f;
        for (; seconds < 600.0f && bots.teamsAlive(false) > 1; seconds += kStep) {
            std::vector<Body>& bodies = battle.bodies();
            bodies.resize(32);
            for (std::size_t i = 0; i < 31; ++i) {
                const Bot& bot = bots.list()[i];
                bodies[i + 1] = {bot.body.position(), bot.eye(), bot.team, bot.alive && bot.body.travel() != Travel::kPlane};
                // Nobody falls through the world or walks out of it.
                const Vec3 at = bot.body.position();
                CHECK(at.y > -Player::kSwimDepth - 0.01f && at.y > world.groundAt(at.x, at.z) - 0.6f);
                CHECK(bot.bag.used() <= bot.bag.space());
            }
            cues.clear();
            bots.update(scene, kStep, cues);
            BattleInput input;
            input.handsFree = false;
            input.feet = {0.0f, -500.0f, 0.0f};
            battle.update(world, input, kStep, cues);
            zone.update(kStep);
            for (const Hit& hit : battle.takeHits()) {
                CHECK(hit.grenade || hit.by != hit.victim);  // only an own grenade can hurt
                const auto& list = bots.list();
                if (!hit.grenade) {
                    CHECK(list[static_cast<std::size_t>(hit.by - 1)].team != list[static_cast<std::size_t>(hit.victim - 1)].team);
                }
                knockouts += bots.hurt(hit.victim, hit.damage * 0.6f, hit.by, scene) ? 1 : 0;
            }
            for (int number = 1; number <= 31; ++number) {
                const Bot& bot = bots.list()[static_cast<std::size_t>(number - 1)];
                if (bot.alive && bot.body.travel() != Travel::kPlane && zone.now().outside(bot.body.position()) > 0.0f) {
                    bots.hurt(number, zone.damage() * kStep, -1, scene);
                }
            }
            if (seconds < 120.0f && seconds + kStep >= 120.0f) {
                armedAtTwoMinutes = static_cast<int>(std::count_if(bots.list().begin(), bots.list().end(),
                                                                   [](const Bot& b) { return b.alive && b.armed(); }));
            }
        }
        CHECK(seconds > 120.0f && seconds < 500.0f);  // not too short, and it always ends
        CHECK(armedAtTwoMinutes * 3 > bots.alive());
        CHECK(knockouts > 12);
    }
}

}  // namespace

int main(int argc, char** argv) {
    WorldMap world;
    world.generate();
    WorldMap range;  // the waiting island has the targets
    range.generate(WorldMap::Kind::kWaiting);
    raysAgreeWithTheWorld(world);
    lootIsFairAndReachable(world);
    bagHasLimits();
    firstWeapon();
    weaponsFireEquallyFast();
    fireStopsReload(world);
    shotsHitTargets(range);
    distanceMatters();
    wallsStopBullets(range);
    grenadesExplodeOnce(range);
    powerThrowsFarther(range);
    glassBreaks(world);
    shotsMeetDoors(world);
    lootWaitsForAChoice(world);
    smartPickTakesWhatHelps(world);
    legsStayCalm(world);
    runningIsSmooth(range);
    jumpingFlows(range);
    scopesAndShields(world);
    everyWeaponWorks(world);
    gunsAreSwapped(world);
    gunsLeaveMarks(world);
    starsBringTheBest(world);
    botsPlayWholeMatches(world);
    flipsLandOnTheFeet();
    specialGunsFit();
    if (argc > 1) {  // the folder with the game data
        snowAngelIsComplete(argv[1]);
        warriorIsComplete(argv[1]);
        mixerIsCleanAndCalm(argv[1]);
    }
    return finishTests("battle_tests");
}
