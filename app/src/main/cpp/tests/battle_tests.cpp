// Weapons, loot, grenades and sound, without a screen.
//   battle_tests assets_folder
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "audio/mixer.h"
#include "game/battle.h"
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
    CHECK(items.size() > 80);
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
    CHECK(world.targetStands().size() > 20);
}

void bagHasLimits() {
    Inventory bag;
    CHECK(bag.current() == Weapon::kFists);
    CHECK(!bag.select(Weapon::kRifle));
    CHECK(bag.take(Loot::kRifle, 1) == 1);
    CHECK(bag.current() == Weapon::kRifle && bag.loaded(Weapon::kRifle) == 30);
    CHECK(bag.take(Loot::kRifle, 1) == 0);
    CHECK(bag.take(Loot::kPistol, 1) == 1);
    CHECK(bag.current() == Weapon::kRifle);  // the better one stays in the hands
    CHECK(bag.take(Loot::kRifleAmmo, 100) == 100);
    CHECK(bag.take(Loot::kRifleAmmo, 100) == 20);
    CHECK(!bag.wants(Loot::kRifleAmmo, 30));
    CHECK(bag.take(Loot::kBackpack, 1) == 1);
    CHECK(bag.wants(Loot::kRifleAmmo, 30));
    CHECK(bag.take(Loot::kGrenade, 9) == 5);
    // Medkit: only when hurt, takes time, damage interrupts nothing by itself.
    CHECK(bag.take(Loot::kMedkit, 1) == 1);
    CHECK(!bag.startHealing());
    bag.hurt(150.0f);
    CHECK(bag.startHealing());
    CHECK(!bag.fire());
    for (float t = 0.0f; t < Inventory::kMedkitSeconds + 0.1f; t += 0.05f) {
        bag.update(0.05f);
    }
    CHECK_NEAR(bag.health(), 125.0f);
    CHECK(bag.medkits() == 0);
}

void weaponsFireEquallyFast() {
    for (const int fps : {30, 60, 90, 120, 144}) {
        Inventory bag;
        bag.take(Loot::kRifle, 1);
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
    bag.take(Loot::kPistol, 1);
    bag.take(Loot::kPistolAmmo, 5);
    int shots = 0;
    for (int i = 0; i < 60 * 8; ++i) {
        bag.update(1.0f / 60.0f);
        shots += bag.fire() ? 1 : 0;
    }
    CHECK(shots == 17);
    CHECK(bag.loaded(Weapon::kPistol) == 0 && bag.spare(Weapon::kPistol) == 0);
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
    battle.bag().take(Loot::kRifle, 1);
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
        CHECK(battle.bag().loaded(Weapon::kRifle) == 30);
    }
    CHECK(tried == 6);
    // On the head two hits are enough.
    bool head = false;
    const Target& target = battle.targets()[0];
    const BattleInput input = standAt(world, target, 6.0f, 1.66f);
    CHECK(target.cast(input.chest, input.look, &head) > 0.0f && head);
    CHECK(kWeapons[0].damage * kHeadshot * 2.0f > Target::kFullHealth);
}

void wallsStopBullets(const WorldMap& world) {
    // A shot straight into the ground hits no target.
    Battle battle;
    battle.start(world, 3);
    battle.bag().take(Loot::kRifle, 1);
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

void walkingOverLootTakesIt(const WorldMap& world) {
    Battle battle;
    battle.start(world, 8);
    std::vector<SoundCue> cues;
    BattleInput input;
    CHECK(battle.loot()[0].loot == Loot::kRifle);
    input.feet = battle.loot()[0].place;
    input.chest = input.feet + Vec3{0.0f, 1.4f, 0.0f};
    battle.update(world, input, 1.0f / 60.0f, cues);
    CHECK(battle.bag().owns(Weapon::kRifle));
    CHECK(battle.bag().spare(Weapon::kRifle) == 30);
    CHECK(battle.loot()[0].taken);
    CHECK(!battle.notes().empty());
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

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "Usage: battle_tests assets_folder\n");
        return 1;
    }
    WorldMap world;
    world.generate();
    raysAgreeWithTheWorld(world);
    lootIsFairAndReachable(world);
    bagHasLimits();
    weaponsFireEquallyFast();
    shotsHitTargets(world);
    wallsStopBullets(world);
    grenadesExplodeOnce(world);
    walkingOverLootTakesIt(world);
    mixerIsCleanAndCalm(argv[1]);
    return finishTests("battle_tests");
}
