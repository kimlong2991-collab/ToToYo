// Checks the island and the player's movement without drawing anything.
#include <algorithm>
#include <cmath>
#include <deque>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <tuple>

#include "tests/check.h"
#include "ui/match_controls.h"
#include "world/player.h"
#include "world/navigation.h"
#include "world/safe_zone.h"
#include "world/vehicle.h"
#include "world/world_map.h"

using namespace totoyo;

namespace {

constexpr float kFrame = 1.0f / 60.0f;

bool insideSomething(const WorldMap& world, Vec3 feet, float height) {
    return std::any_of(world.blocks().begin(), world.blocks().end(), [&](const Block& b) {
        return feet.x > b.low.x + 0.02f && feet.x < b.high.x - 0.02f && feet.z > b.low.z + 0.02f &&
               feet.z < b.high.z - 0.02f && feet.y + height > b.low.y + 0.02f &&
               feet.y + 0.45f < b.high.y;
    });
}

void islandIsAlwaysTheSame(const WorldMap& world) {
    WorldMap other;
    other.generate();
    CHECK(other.blocks().size() == world.blocks().size());
    CHECK(other.decorations().size() == world.decorations().size());
    CHECK_NEAR(other.groundAt(12.3f, -45.6f), world.groundAt(12.3f, -45.6f));
}

void groundHasNoSteps(const WorldMap& world) {
    for (float x = -300.0f; x < 300.0f; x += 7.3f) {
        for (float z = -300.0f; z < 300.0f; z += 6.9f) {
            CHECK(std::fabs(world.groundAt(x, z) - world.groundAt(x + 0.01f, z)) < 0.05f);
            CHECK(std::fabs(world.groundAt(x, z) - world.groundAt(x, z + 0.01f)) < 0.05f);
        }
    }
    CHECK_NEAR(world.groundAt(-40.0f, 80.0f), world.cornerHeight(world.cells() / 2 - 10, world.cells() / 2 + 20));
}

void buildingsStandWell(const WorldMap& world) {
    const auto& buildings = world.buildings();
    for (std::size_t i = 0; i < buildings.size(); ++i) {
        const Building& a = buildings[i];
        const float floor = a.low.y + 1.0f;
        CHECK(floor > 1.0f);
        // The ground must not come up through the floor.
        for (const float x : {a.low.x, a.high.x}) {
            for (const float z : {a.low.z, a.high.z}) {
                CHECK(world.groundAt(x, z) < floor + 0.35f);
                CHECK(world.groundAt(x, z) > floor - 2.6f);
                if (world.groundAt(x, z) <= floor - 2.6f) {
                    std::printf("%s: house at %.0f %.0f hangs %.1f, river %.0f\n", world.plan().name.c_str(), static_cast<double>(x), static_cast<double>(z), static_cast<double>(floor - world.groundAt(x, z)), static_cast<double>(world.riverDistance(x, z)));
                }
            }
        }
        for (std::size_t k = i + 1; k < buildings.size(); ++k) {
            const Building& b = buildings[k];
            const bool apart = a.high.x < b.low.x || b.high.x < a.low.x || a.high.z < b.low.z ||
                               b.high.z < a.low.z;
            const bool temple = std::fabs(a.low.x + a.high.x - b.low.x - b.high.x) < 0.1f;
            CHECK(apart || temple);
        }
    }
}

void gardensGrow(const WorldMap& world) {
    using Kind = Decoration::Kind;
    int trees = 0;
    int tulips = 0;
    int lotus = 0;
    for (const Decoration& d : world.decorations()) {
        if (d.kind == Kind::kJacaranda || d.kind == Kind::kSakura) {
            ++trees;
            CHECK(world.groundAt(d.place.x, d.place.z) > 1.5f);
            const Vec3 petals = world.petalsAt(d.place.x, d.place.z);
            CHECK((d.kind == Kind::kJacaranda ? petals.x : petals.y) > 0.3f);
            // No trunk stands in a house.
            for (const Building& b : world.buildings()) {
                CHECK(d.place.x < b.low.x || d.place.x > b.high.x || d.place.z < b.low.z || d.place.z > b.high.z);
            }
        } else if (d.kind == Kind::kTulips) {
            ++tulips;
            CHECK(std::fabs(d.place.y - world.groundAt(d.place.x, d.place.z)) < 0.01f && d.place.y > 1.5f);
        } else if (d.kind == Kind::kLotus) {
            ++lotus;
            CHECK(d.place.y == 0.0f && world.waterDepthAt(d.place.x, d.place.z) > 0.25f);
        }
    }
    CHECK(trees > 80 && tulips > 500 && lotus > 100);
    // The new lake is deep enough to swim and has a shore on all sides.
    CHECK(world.waterDepthAt(84.0f, -62.0f) > 1.6f);
    for (int i = 0; i < 16; ++i) {
        const float a = static_cast<float>(i) * 0.3926991f;
        const float x = 84.0f + std::cos(a) * 68.0f;
        const float z = -62.0f + std::sin(a) * 68.0f;
        CHECK(world.groundAt(x, z) > 0.8f || world.riverDistance(x, z) < 34.0f);
    }
}

// Highest floor that a walking player can reach near a building, starting outside.
float climb(const WorldMap& world, const Building& building) {
    constexpr float kGrid = 0.12f;  // about one step of a sprinting player
    using Spot = std::tuple<int, int, int>;
    const float x0 = building.low.x - 5.2f;
    const float z0 = building.low.z - 5.2f;
    const auto columns = static_cast<int>((building.high.x + 5.2f - x0) / kGrid);
    const auto rows = static_cast<int>((building.high.z + 5.2f - z0) / kGrid);
    std::set<Spot> seen;
    std::deque<Vec3> open;
    float best = -100.0f;
    const auto visit = [&](Vec3 p) {
        const Spot spot{static_cast<int>(std::lround((p.x - x0) / kGrid)),
                        static_cast<int>(std::lround((p.z - z0) / kGrid)),
                        static_cast<int>(std::lround(p.y * 4.0f))};
        if (seen.insert(spot).second) {
            open.push_back(p);
            best = std::max(best, p.y);
        }
    };
    visit({x0, world.floorAt(x0, z0, 0.25f, 1000.0f), z0});
    while (!open.empty()) {
        const Vec3 at = open.front();
        open.pop_front();
        for (const auto& [dx, dz] : {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}}) {
            const int column = static_cast<int>(std::lround((at.x - x0) / kGrid)) + dx;
            const int row = static_cast<int>(std::lround((at.z - z0) / kGrid)) + dz;
            if (column < 0 || row < 0 || column > columns || row > rows) {
                continue;
            }
            const Vec3 to{x0 + static_cast<float>(column) * kGrid, at.y,
                          z0 + static_cast<float>(row) * kGrid};
            const Vec3 pushed = world.pushOut(to, Player::kRadius, 1.8f, 0.42f);
            if (std::hypot(pushed.x - to.x, pushed.z - to.z) > 0.02f) {
                continue;
            }
            const float floor = world.floorAt(to.x, to.z, Player::kRadius * 0.7f, at.y + 0.42f);
            if (world.ceilingAt(to.x, to.z, Player::kRadius * 0.7f, floor + 0.5f) < floor + 1.8f) {
                continue;
            }
            visit({to.x, floor, to.z});
        }
    }
    return best;
}

void everyHouseCanBeUsed(const WorldMap& world) {
    int withRoof = 0;
    for (const Building& building : world.buildings()) {
        const float x = (building.low.x + building.high.x) * 0.5f;
        const float z = (building.low.z + building.high.z) * 0.5f;
        const float storeys = std::round((building.high.y - building.low.y - 1.0f) / building.storey);
        const bool temple = x > 140.0f && z < -170.0f;
        const bool warehouse = std::fabs(building.high.y - building.low.y - 8.32f) < 0.1f;
        if (temple || warehouse) {
            continue;
        }
        const float reached = climb(world, building);
        const float ground = building.low.y + 1.0f;
        if (storeys > 1.5f) {
            // Up all stairs and out on the roof.
            CHECK(reached > building.high.y - 0.1f);
            ++withRoof;
        } else {
            CHECK(reached > ground - 0.05f);
        }
    }
    CHECK(withRoof >= 6);
}

Player walk(const WorldMap& world, Player player, float yaw, float seconds, bool sprint = false) {
    PlayerInput input;
    input.moveY = 1.0f;
    input.lookYaw = yaw;
    input.sprint = sprint;
    for (float t = 0.0f; t < seconds; t += kFrame) {
        player.update(world, input, kFrame);
    }
    return player;
}

void speedsAndDirectionsAreRight(const WorldMap& world) {
    Player player;
    // The square of Market Town is flat.
    player.placeOnGround(world, 20.0f, 40.0f);
    const Vec3 start = player.position();
    const Vec3 north = walk(world, player, 0.0f, 1.5f).position();
    CHECK(north.z < start.z - 5.0f && std::fabs(north.x - start.x) < 0.6f);
    const Vec3 east = walk(world, player, 3.14159265f / 2.0f, 1.5f).position();
    CHECK(east.x > start.x + 5.0f && std::fabs(east.z - start.z) < 0.6f);
    CHECK_NEAR(walk(world, player, 0.0f, 1.0f).speed(), Player::kRunSpeed);
    CHECK_NEAR(walk(world, player, 0.0f, 1.0f, true).speed(), Player::kSprintSpeed);

    PlayerInput crouch;
    crouch.crouch = true;
    player.update(world, crouch, kFrame);
    CHECK(player.stance() == Stance::kCrouch);
    CHECK(player.sliding() == 0.0f);
    {
        // Out of a sprint it slides on for a moment, faster than any crouched walk.
        Player runner;
        runner.placeOnGround(world, start.x, start.z);
        runner = walk(world, runner, 0.0f, 1.0f, true);
        runner.update(world, crouch, kFrame);
        CHECK(runner.sliding() > 0.9f && runner.stance() == Stance::kCrouch);
        const Vec3 slideStart = runner.position();
        runner = walk(world, runner, 0.0f, 0.5f);
        CHECK(length(runner.position() - slideStart) > 2.5f);
        runner = walk(world, runner, 0.0f, 0.6f);
        CHECK(runner.sliding() == 0.0f);
    }
    CHECK_NEAR(walk(world, player, 0.0f, 1.0f).speed(), 3.5f);
    PlayerInput prone;
    prone.prone = true;
    player.update(world, prone, kFrame);
    CHECK(player.stance() == Stance::kProne);
    CHECK_NEAR(walk(world, player, 0.0f, 1.0f).speed(), 1.8f);
    // Sprinting gets the player up.
    CHECK(walk(world, player, 0.0f, 1.0f, true).stance() == Stance::kStand);
}

void jumpGoesUpAndComesDown(const WorldMap& world) {
    Player player;
    player.placeOnGround(world, 20.0f, 40.0f);
    const float ground = player.position().y;
    PlayerInput jump;
    jump.jump = true;
    player.update(world, jump, kFrame);
    CHECK(player.travel() == Travel::kAir);
    float highest = 0.0f;
    for (int i = 0; i < 70; ++i) {
        player.update(world, {}, kFrame);
        highest = std::max(highest, player.position().y - ground);
    }
    CHECK(highest > 1.05f && highest < 1.4f);
    CHECK(player.travel() == Travel::kGround);
    CHECK_NEAR(player.position().y, ground);
}

void wallsStopTheFastest(const WorldMap& world) {
    // Sprint against every building from four sides. Nobody may end up inside a wall, at low
    // frame rates too.
    for (const Building& building : world.buildings()) {
        const float x = (building.low.x + building.high.x) * 0.5f;
        const float z = (building.low.z + building.high.z) * 0.5f;
        for (int side = 0; side < 4; ++side) {
            const float yaw = static_cast<float>(side) * 3.14159265f / 2.0f;
            Player player;
            player.placeOnGround(world, x - std::sin(yaw) * 14.0f, z + std::cos(yaw) * 14.0f);
            PlayerInput input;
            input.moveY = 1.0f;
            input.sprint = true;
            input.lookYaw = yaw;
            for (int i = 0; i < 60; ++i) {
                player.update(world, input, 0.05f);
                CHECK(!insideSomething(world, player.position(), player.height()));
            }
        }
    }
}

void flightAndLanding(const WorldMap& world) {
    for (int i = 0; i < 12; ++i) {
        Player player;
        player.board(Flight::across(static_cast<float>(i) / 12.0f));
        CHECK(player.travel() == Travel::kPlane);
        PlayerInput input;
        input.jump = true;
        player.update(world, input, kFrame);
        CHECK(player.travel() == Travel::kPlane);  // still over the sea
        // Every third player falls asleep and must be dropped at the end.
        const bool asleep = i % 3 == 0;
        float seconds = 0.0f;
        bool parachute = false;
        while (player.travel() != Travel::kGround && player.travel() != Travel::kSwimming &&
               seconds < 90.0f) {
            input.jump = !asleep && player.travel() == Travel::kPlane && seconds > 9.0f + static_cast<float>(i) * 0.5f;
            input.moveY = 0.4f;
            input.lookYaw = static_cast<float>(i);
            player.update(world, input, kFrame);
            parachute = parachute || player.travel() == Travel::kGliding;
            seconds += kFrame;
        }
        CHECK(parachute);
        CHECK(seconds < 60.0f);
        CHECK(!insideSomething(world, player.position(), player.height()));
    }
}

void waterCarriesAndLetsGo(const WorldMap& world) {
    // Into the river and out on the other side.
    Player player;
    const float east = 3.14159265f / 2.0f;
    bool swam = false;
    // The first free way: houses and trees stand on some.
    for (float z = 60.0f; z < 130.0f && !(swam && player.travel() == Travel::kGround); z += 5.0f) {
        player.placeOnGround(world, -100.0f, z);
        swam = false;
        for (int i = 0; i < 40 && !(swam && player.travel() == Travel::kGround); ++i) {
            player = walk(world, player, east, 1.0f);
            swam = swam || player.travel() == Travel::kSwimming;
        }
    }
    CHECK(swam);
    CHECK(player.travel() == Travel::kGround);
    CHECK(player.position().y > -Player::kSwimDepth);
    // Nobody can swim off the map.
    const Vec3 far = walk(world, player, east, 300.0f).position();
    CHECK(std::hypot(far.x, far.z) <= 401.0f);
}

void randomWalkNeverBreaks(const WorldMap& world) {
    uint32_t state = 77;
    const auto random = [&state] {
        state = state * 1664525u + 1013904223u;
        return static_cast<float>(state >> 8) / 16777216.0f;
    };
    for (const Place& place : world.places()) {
        Player player;
        player.placeOnGround(world, place.x + 6.0f, place.z + 6.0f);
        PlayerInput input;
        for (int i = 0; i < 60 * 90; ++i) {
            if (i % 25 == 0) {
                input.moveY = random() * 2.0f - 0.7f;
                input.moveX = random() * 2.0f - 1.0f;
                input.lookYaw += (random() - 0.5f) * 2.5f;
                input.sprint = random() < 0.5f;
                input.crouch = random() < 0.06f;
                input.prone = random() < 0.04f;
                input.jump = random() < 0.35f;
            } else {
                input.crouch = input.prone = input.jump = false;
            }
            player.update(world, input, kFrame);
            const Vec3 at = player.position();
            CHECK(std::isfinite(at.x + at.y + at.z));
            CHECK(at.y > world.groundAt(at.x, at.z) - 0.05f || player.travel() == Travel::kSwimming);
            if (insideSomething(world, at, player.height())) { std::printf("in %s at %.2f %.2f %.2f stance %d\n", place.name, (double)at.x, (double)at.y, (double)at.z, (int)player.stance()); }
            CHECK(!insideSomething(world, at, player.height()));
            if (failures > 20) {
                return;
            }
        }
    }
}

void cameraPathStopsAtWalls(const WorldMap& world) {
    const Building& house = world.buildings()[0];
    const float x = (house.low.x + house.high.x) * 0.5f;
    const float z = (house.low.z + house.high.z) * 0.5f;
    const float roof = house.high.y + 3.0f;
    CHECK(world.clearPath({x, roof, z}, {x, house.low.y + 1.5f, z}, 0.2f) < 0.9f);
    CHECK_NEAR(world.clearPath({x, roof + 1.0f, z}, {x, roof + 9.0f, z}, 0.2f), 1.0f);
}

void fingersWorkTogether() {
    using Type = PointerEvent::Type;
    UiRenderer renderer;  // never drawn with, so it needs no OpenGL
    const Font font;
    Ui ui(renderer, font);
    ui.begin({1600, 900, 0, 0}, {}, 0.0f);
    MatchControls controls;
    const auto frame = [&](std::vector<PointerEvent> events) {
        controls.layout({{MatchButton::kJump, 1500.0f, 560.0f, 70.0f, 0.0f},
                             {MatchButton::kRifle, 1400.0f, 60.0f, 30.0f, 130.0f}},
                        {MatchButton::kStick, 234.0f, 690.0f, 118.0f, 0.0f});
        controls.update(events, 1.0f);
    };
    frame({});
    const Point2 stick = controls.stickCenter();
    frame({{Type::kDown, 5, stick}});
    CHECK_NEAR(controls.moveY(), 0.0f);
    frame({{Type::kMove, 5, {stick.x, stick.y - 300.0f}}, {Type::kDown, 2, {1000.0f, 300.0f}}});
    CHECK_NEAR(controls.moveY(), 1.0f);
    CHECK(controls.wantsSprint() && controls.onLock() && !controls.runLocked());
    // Letting go on the lock keeps the player running. A touch on the stick ends it.
    frame({{Type::kUp, 5, {stick.x, stick.y - 300.0f}}});
    CHECK(controls.runLocked() && controls.wantsSprint());
    CHECK_NEAR(controls.moveY(), 1.0f);
    controls.release();
    CHECK(controls.runLocked());
    frame({{Type::kDown, 5, stick}});
    CHECK(!controls.runLocked());
    CHECK_NEAR(controls.moveY(), 0.0f);
    frame({{Type::kMove, 5, {stick.x, stick.y - 170.0f}}, {Type::kDown, 2, {1000.0f, 300.0f}}});
    CHECK(controls.wantsSprint() && controls.nearLock() && !controls.onLock());
    // Look with the second finger and jump with the third while the first one steers.
    frame({{Type::kMove, 2, {1040.0f, 290.0f}}, {Type::kDown, 7, {1500.0f, 560.0f}}});
    CHECK_NEAR(controls.lookX(), 40.0f);
    CHECK_NEAR(controls.lookY(), -10.0f);
    CHECK(controls.pressed(MatchButton::kJump));
    CHECK_NEAR(controls.moveY(), 1.0f);
    frame({});
    CHECK(!controls.pressed(MatchButton::kJump));
    CHECK(controls.held(MatchButton::kJump));
    CHECK_NEAR(controls.lookX(), 0.0f);
    frame({{Type::kUp, 5, {0.0f, 0.0f}}});
    CHECK_NEAR(controls.moveY(), 0.0f);
    frame({{Type::kMove, 2, {1030.0f, 290.0f}}});
    CHECK_NEAR(controls.lookX(), -10.0f);
    frame({{Type::kCancel, 0, {}}});
    CHECK(!controls.held(MatchButton::kJump));
    // A box reacts up to its corners, and not below.
    frame({{Type::kDown, 1, {1280.0f, 85.0f}}});
    CHECK(controls.pressed(MatchButton::kRifle));
    frame({{Type::kUp, 1, {}}, {Type::kDown, 3, {1400.0f, 100.0f}}});
    CHECK(!controls.pressed(MatchButton::kRifle));
}

void botsFindTheirWay(const WorldMap& world) {
    Navigation navigation(world);
    int tried = 0;
    for (const Vec3 spot : world.lootSpots()) {
        if (spot.y - world.groundAt(spot.x, spot.z) > 1.4f) {
            continue;  // upper floors are for players
        }
        ++tried;
        // A start can be inside of a wall, then another side is used.
        bool arrives = false;
        for (const Vec3 side : {Vec3{22.0f, 0.0f, 17.0f}, Vec3{-20.0f, 0.0f, 15.0f}, Vec3{11.0f, 0.0f, -23.0f}}) {
            Vec3 from = spot + side;
            from.y = navigation.floorAt(from.x, from.z);
            std::vector<Vec3> way;
            arrives = arrives || (navigation.find(from, spot, &way) && !way.empty() && std::hypot(way.back().x - spot.x, way.back().z - spot.z) < 1.2f);
        }
        if (!arrives) {
            std::printf("%s: no way to %.1f %.1f %.1f\n", world.plan().name.c_str(), static_cast<double>(spot.x), static_cast<double>(spot.y - world.groundAt(spot.x, spot.z)), static_cast<double>(spot.z));
        }
        CHECK(arrives);
    }
    CHECK(tried > 80);
    if (world.scale() > 1.0f) {
        CHECK(!navigation.isOpen(545.0f, 0.0f));
        return;
    }
    // Far goals give the first part, and the sea has no way.
    std::vector<Vec3> way;
    CHECK(navigation.find({20.0f, world.groundAt(20.0f, 40.0f), 40.0f}, {150.0f, 0.0f, -150.0f}, &way));
    CHECK(way.back().x > 40.0f && way.back().z < 20.0f);
    CHECK(!navigation.isOpen(345.0f, 0.0f));
}

// Every match has its zone somewhere else, and nobody starts outside.
void zoneIsSomewhereElse(const WorldMap& world) {
    int west = 0;
    int north = 0;
    int far = 0;
    constexpr int kMatches = 200;
    for (uint32_t seed = 1; seed <= kMatches; ++seed) {
        SafeZone zone;
        zone.start(world, seed * 7919u);
        for (int i = 0; i < 16; ++i) {
            const float a = static_cast<float>(i) * 0.3927f;
            CHECK(zone.now().outside({std::cos(a) * 400.0f * world.scale(), 0.0f, std::sin(a) * 400.0f * world.scale()}) < 0.0f);
        }
        west += zone.next().x < 0.0f ? 1 : 0;
        north += zone.next().z < 0.0f ? 1 : 0;
        far += std::hypot(zone.next().x, zone.next().z) > 100.0f * world.scale() ? 1 : 0;
    }
    std::printf("zone: %d west, %d north, %d far from the middle, of %d\n", west, north, far, kMatches);
    CHECK(west > 60 && west < 140 && north > 60 && north < 140);
    CHECK(far > 120);
}

void zoneGetsSmaller(const WorldMap& world) {
    for (uint32_t seed = 1; seed < 30; ++seed) {
        SafeZone zone;
        zone.start(world, seed);
        Circle before = zone.now();
        float seconds = 0.0f;
        while (!zone.finished() && seconds < 1000.0f) {
            // The next circle is always inside the current one.
            const float gap = std::hypot(zone.next().x - zone.now().x, zone.next().z - zone.now().z);
            CHECK(gap + zone.next().radius < zone.now().radius + 0.1f);
            zone.update(0.1f);
            seconds += 0.1f;
            CHECK(zone.now().radius <= before.radius + 1e-3f);
            before = zone.now();
        }
        CHECK(seconds > 300.0f && seconds < 520.0f);
        CHECK(zone.now().radius == 0.0f);
        CHECK(world.groundAt(zone.now().x, zone.now().z) > -0.5f);
    }
}

void waitingIslandIsReady() {
    WorldMap world;
    world.generate(WorldMap::Kind::kWaiting);
    CHECK(world.targetStands().size() == 12);
    CHECK(world.parkingPlaces().size() == 3);
    CHECK(world.lootSpots().size() >= 8);
    Player player;
    player.placeOnGround(world, 0.0f, 8.0f);
    CHECK(player.position().y > 1.0f);
    // The sea is all around.
    for (int i = 0; i < 24; ++i) {
        const float a = static_cast<float>(i) * 0.2618f;
        CHECK(world.groundAt(std::cos(a) * 95.0f, std::sin(a) * 95.0f) < 0.0f);
    }
    // The targets can be seen from the tables.
    for (const WorldMap::Stand& stand : world.targetStands()) {
        const Vec3 from{0.0f, world.groundAt(0.0f, -13.0f) + 1.5f, -13.0f};
        const Vec3 way = stand.place + Vec3{0.0f, 1.1f, 0.0f} - from;
        CHECK(!world.cast(from, normalize(way), length(way) - 0.3f).hit);
    }
}

}  // namespace

void vehiclesDrive(const WorldMap& world) {
    CHECK(world.parkingPlaces().size() > 18);
    std::vector<Vehicle> all;
    for (const WorldMap::Stand& stand : world.parkingPlaces()) {
        // Each one stands free and stays where it is.
        for (const Vehicle::Kind kind : {Vehicle::Kind::kTurtle}) {
            all.assign(1, Vehicle(kind, 0, stand.place, stand.turn));
            for (int i = 0; i < 120; ++i) {
                all[0].update(world, {}, false, kFrame, all);
            }
            CHECK(length(all[0].position() - stand.place) < 0.8f);
            CHECK(!all[0].moving());
        }
    }
    // Both reach a good speed on the road and stop again.
    for (const Vehicle::Kind kind : {Vehicle::Kind::kTurtle}) {
        float best = 0.0f;
        for (const WorldMap::Stand& stand : world.parkingPlaces()) {
            all.assign(1, Vehicle(kind, 0, stand.place, stand.turn));
            for (int i = 0; i < 300; ++i) {
                all[0].update(world, {1.0f, 0.0f, false}, true, kFrame, all);
                best = std::max(best, all[0].speed());
            }
            for (int i = 0; i < 240; ++i) {
                all[0].update(world, {0.0f, 0.0f, true}, true, kFrame, all);
            }
            // On a steep hill of a large island it may slide on.
            CHECK(std::fabs(all[0].speed()) < 1.0f || world.scale() > 1.0f);
        }
        CHECK(best > Vehicle::dataOf(kind).topSpeed * 0.80f && best < Vehicle::dataOf(kind).topSpeed * 1.25f);
    }
    // Wild driving for a long time: never inside a wall, under the ground or lost at sea.
    uint32_t state = 77;
    const auto chance = [&state] {
        state = state * 1664525u + 1013904223u;
        return static_cast<float>(state >> 8) / 16777216.0f;
    };
    all.clear();
    for (std::size_t i = 0; i < world.parkingPlaces().size(); ++i) {
        const WorldMap::Stand& stand = world.parkingPlaces()[i];
        all.emplace_back(Vehicle::Kind::kTurtle, 0, stand.place, stand.turn);
    }
    for (std::size_t me = 0; me < all.size(); ++me) {
        DriveInput input;
        float far = 0.0f;
        const Vec3 start = all[me].position();
        for (int i = 0; i < 60 * 40; ++i) {
            if (i % 40 == 0) {
                input = {chance() < 0.25f ? -1.0f : 1.0f, chance() * 2.0f - 1.0f, chance() < 0.1f};
            }
            all[me].update(world, input, true, kFrame, all);
            const Vec3 at = all[me].position();
            const float ground = std::max(world.groundAt(at.x, at.z), -1.2f);
            CHECK(std::isfinite(at.x + at.y + at.z + all[me].heading()));
            CHECK(at.y > ground - 0.9f && at.y < ground + 25.0f * world.scale());
            const Vec3 free = world.pushOut(at, 0.25f, 1.0f, 0.5f);
            CHECK(std::hypot(free.x - at.x, free.z - at.z) < 0.30f);
            CHECK(length(all[me].velocity()) < 60.0f);
            far = std::max(far, length(at - start));
        }
        if (far <= 6.0f) {
            std::printf("%s: vehicle %zu is stuck at %.1f %.1f, %.1f m\n", world.plan().name.c_str(), me, static_cast<double>(start.x), static_cast<double>(start.z), static_cast<double>(far));
        }
        CHECK(far > 6.0f);
    }
}

// The river goes from coast to coast, bridges cross it, and boats float on it.
void riverCutsTheIsland(const WorldMap& world) {
    CHECK(world.hasRiver());
    const MapPlan& plan = world.plan();
    for (std::size_t i = 1; i + 1 < plan.river.size(); ++i) {
        if (world.waterDepthAt(plan.river[i].x, plan.river[i].z) <= 2.0f) {
            std::printf("%s: the river is only %.1f deep at %.0f %.0f\n", plan.name.c_str(), static_cast<double>(world.waterDepthAt(plan.river[i].x, plan.river[i].z)), static_cast<double>(plan.river[i].x), static_cast<double>(plan.river[i].z));
        }
        CHECK(world.waterDepthAt(plan.river[i].x, plan.river[i].z) > 1.8f);
    }
    // From one bank to the other there is always water.
    for (float z = -240.0f * world.scale(); z < 240.0f * world.scale(); z += 6.0f) {
        bool wet = false;
        for (float x = -150.0f * world.scale(); x < 150.0f * world.scale() && !wet; x += 2.0f) {
            wet = world.riverDistance(x, z) < 6.0f && world.waterDepthAt(x, z) > 1.5f;
        }
        CHECK(wet);
    }
    CHECK(plan.bridges.size() >= 3);
    for (const MapPlan::Bridge& b : plan.bridges) {
        // The road goes across without a step, for people and for cars.
        float before = world.floorAt(b.x - b.half - 8.0f, b.z, 0.25f, 100.0f);
        for (float x = b.x - b.half - 8.0f; x < b.x + b.half + 8.0f; x += 0.25f) {
            const float floor = world.floorAt(x, b.z, 0.25f, before + 0.45f);
            CHECK(std::fabs(floor - before) < 0.30f);
            CHECK(!world.inTheWay({x, floor, b.z}, 0.9f, 1.8f, 0.42f));
            before = floor;
        }
        // And a boat goes below.
        CHECK(world.waterDepthAt(b.x, b.z) > 1.5f && world.ceilingAt(b.x + 4.0f, b.z, 0.5f, 0.0f) > 2.6f);
    }
    CHECK(world.boatPlaces().size() >= 6);
    // A turtle swims through the river and walks out on the other side.
    {
        bool swam = false;
        bool walked = false;
        for (const WorldMap::Stand& stand : world.boatPlaces()) {
            std::vector<Vehicle> one{Vehicle(Vehicle::Kind::kTurtle, 0, stand.place, stand.turn)};
            for (int i = 0; i < 60 * 8; ++i) {
                one[0].update(world, {1.0f, 0.0f, false}, true, kFrame, one);
                const Vec3 at = one[0].position();
                swam = swam || (world.waterDepthAt(at.x, at.z) > 1.4f && one[0].speed() > 3.0f);
                walked = walked || (world.groundAt(at.x, at.z) > 0.5f && one[0].speed() > 3.0f);
                CHECK(at.y > -0.9f);
            }
        }
        CHECK(swam && walked);
    }
    std::vector<Vehicle> boats;
    for (const WorldMap::Stand& stand : world.boatPlaces()) {
        boats.emplace_back(Vehicle::Kind::kBoat, 0, stand.place, stand.turn);
    }
    uint32_t state = 5;
    const auto chance = [&state] {
        state = state * 1664525u + 1013904223u;
        return static_cast<float>(state >> 8) / 16777216.0f;
    };
    float fastest = 0.0f;
    for (std::size_t me = 0; me < boats.size(); ++me) {
        // Alone: the ones that others left somewhere would be in the way.
        std::vector<Vehicle> alone{boats[me]};
        const Vec3 start = alone[0].position();
        float far = 0.0f;
        DriveInput input;
        for (int i = 0; i < 60 * 40; ++i) {
            if (i % 60 == 0) {
                input = {chance() < 0.15f ? -1.0f : 1.0f, chance() * 2.0f - 1.0f, false};
            }
            alone[0].update(world, input, true, kFrame, alone);
            const Vec3 at = alone[0].position();
            CHECK(std::isfinite(at.x + at.y + at.z) && std::fabs(at.y) < 0.4f);
            CHECK(world.waterDepthAt(at.x, at.z) > 0.0f);
            far = std::max(far, length(at - start));
            fastest = std::max(fastest, alone[0].speed());
        }
        if (far <= 15.0f) {
            std::printf("%s: boat %zu at %.0f %.0f comes only %.1f m far\n", plan.name.c_str(), me, static_cast<double>(start.x), static_cast<double>(start.z), static_cast<double>(far));
        }
        CHECK(far > 15.0f);
    }
    if (fastest <= 11.0f) {
        std::printf("%s: boats reach only %.1f\n", plan.name.c_str(), static_cast<double>(fastest));
    }
    CHECK(fastest > 9.0f && fastest < 20.0f);
}

// Closed doors stop people, bullets and looks. Open and broken ones do not, and the way finding ignores them.
void doorsWork(const WorldMap& world) {
    CHECK(world.doors().size() > 60);
    world.closeDoors();
    int checked = 0;
    for (std::size_t i = 0; i < world.doors().size(); ++i) {
        const Door& d = world.doors()[i];
        const Vec3 middle = (d.low + d.high) * 0.5f;
        const Vec3 across = d.high.x - d.low.x > d.high.z - d.low.z ? Vec3{0.0f, 0.0f, 1.0f} : Vec3{1.0f, 0.0f, 0.0f};
        const Vec3 from = middle - across * 0.7f;
        RayHit hit = world.cast(from, across, 1.4f);
        CHECK(hit.hit && hit.door == static_cast<int>(i));
        CHECK(world.clearPath(from, middle + across * 0.7f, 0.05f) < 1.0f);
        std::vector<uint32_t> near;
        world.doorsNear({middle.x, d.low.y, middle.z}, 0.5f, &near);
        CHECK(std::find(near.begin(), near.end(), static_cast<uint32_t>(i)) != near.end());
        if (d.other >= 0) {
            CHECK(world.doors()[static_cast<std::size_t>(d.other)].other == static_cast<int>(i));
        }
        for (const DoorState open : {DoorState::kOpen, DoorState::kBroken}) {
            world.setDoor(i, open);
            CHECK(!world.cast(from, across, 1.4f).hit);
        }
        world.setDoor(i, DoorState::kClosed);
        {
            const WorldMap::WithoutDoors open(world);
            CHECK(!world.cast(from, across, 1.4f).hit);
        }
        ++checked;
    }
    CHECK(checked > 60);
    // Ways are the same behind closed doors.
    botsFindTheirWay(world);
    for (std::size_t i = 0; i < world.doors().size(); ++i) {
        world.setDoor(i, DoorState::kOpen);
    }
}

// Every island of the update can be played like the first one.
void newIslandsWork(const std::string& folder) {
    int found = 0;
    for (const auto& entry : std::filesystem::directory_iterator(folder)) {
        if (entry.path().extension() != ".txt") {
            continue;
        }
        std::ifstream file(entry.path());
        const std::string text{std::istreambuf_iterator<char>(file), {}};
        MapPlan plan;
        CHECK(MapPlan::parse(text, &plan) && plan.id == entry.path().stem().string());
        WorldMap world;
        world.generate(WorldMap::Kind::kIsland, plan);
        CHECK(world.places().size() == plan.spots.size());
        CHECK(world.buildings().size() > 25 && world.lootSpots().size() > 150 && world.parkingPlaces().size() > 12);
        for (const Place& place : world.places()) {
            if (std::fabs(world.groundAt(place.x, place.z) - place.height) >= 1.2f) {
                std::printf("%s: %s is at %.1f\n", plan.name.c_str(), place.name, static_cast<double>(world.groundAt(place.x, place.z)));
            }
            CHECK(place.height < 0.0f ? world.waterDepthAt(place.x, place.z) > 0.5f : std::fabs(world.groundAt(place.x, place.z) - place.height) < 1.2f);
        }
        for (const Vec3& spot : world.lootSpots()) {
            CHECK(!insideSomething(world, spot, 0.2f));
        }
        // The sea is all around.
        for (int i = 0; i < 64; ++i) {
            const float a = static_cast<float>(i) * 0.09817477f;
            CHECK(world.groundAt(std::cos(a) * 400.0f * world.scale(), std::sin(a) * 400.0f * world.scale()) < -1.0f);
        }
        groundHasNoSteps(world);
        buildingsStandWell(world);
        botsFindTheirWay(world);
        riverCutsTheIsland(world);
        ++found;
    }
    CHECK(found >= 1);
}

// The large island inside the app: its haunted house and its mansions can be used from top to bottom.
void forestIsReady(const std::string& file) {
    std::ifstream in(file);
    const std::string text{std::istreambuf_iterator<char>(in), {}};
    MapPlan plan;
    CHECK(MapPlan::parse(text, &plan) && plan.id == "forest");
    WorldMap world;
    world.generate(WorldMap::Kind::kIsland, plan);
    CHECK(world.scale() > 1.5f && world.halfSize() < 1000.0f && world.landRadius() > 520.0f);
    CHECK(world.places().size() == plan.spots.size());
    CHECK(world.models().size() == 1);
    CHECK(world.decorations().size() > 3500 && world.buildings().size() > 80);
    int mansions = 0;
    for (const Building& b : world.buildings()) {
        if (b.high.y - b.low.y > 11.9f && std::max(b.high.x - b.low.x, b.high.z - b.low.z) > 27.0f) {
            // Two stairs up, a floor is four meters.
            const float top = climb(world, {b.low - Vec3{3.0f, 0.0f, 3.0f}, b.high + Vec3{3.0f, 0.0f, 3.0f}, b.wall, b.roof});
            CHECK(top > b.low.y + 7.9f && top < b.high.y - 1.0f);
            ++mansions;
        }
    }
    CHECK(mansions == 3);
    const Vec3 house = world.models()[0].place;
    const float top = climb(world, {house - Vec3{23.0f, 0.0f, 22.0f}, house + Vec3{15.5f, 0.0f, 18.0f}, {}, {}});
    std::printf("haunted house: up to %.1f m\n", static_cast<double>(top - house.y));
    CHECK(top > house.y + 19.5f && top < house.y + 21.0f);
    // Nobody who comes down on its roofs falls into them, and everybody can leave the garden.
    for (float x = -1.5f; x <= 10.0f; x += 0.7f) {
        for (float z = -8.0f; z <= 3.5f; z += 0.7f) {
            const float floor = world.floorAt(house.x + x, house.z + z, 0.25f, 1000.0f);
            CHECK(floor > house.y + 11.0f || (x > 7.0f && z > 2.0f) || (x > 7.0f && z < -7.0f) || floor < house.y + 1.2f);
        }
    }
    groundHasNoSteps(world);
    buildingsStandWell(world);
    botsFindTheirWay(world);
    vehiclesDrive(world);
    riverCutsTheIsland(world);
    doorsWork(world);
    // The plane crosses the whole island in about the same time.
    const Flight flight = Flight::across(0.3f, world.scale());
    CHECK(flight.length > 1500.0f);
    SafeZone zone;
    zone.start(world, 7);
    CHECK(zone.now().radius > 600.0f);
}

int main(int argc, char** argv) {
    WorldMap world;
    world.generate();
    CHECK(world.buildings().size() > 32);
    CHECK(world.places().size() == 9);
    islandIsAlwaysTheSame(world);
    groundHasNoSteps(world);
    buildingsStandWell(world);
    gardensGrow(world);
    everyHouseCanBeUsed(world);
    speedsAndDirectionsAreRight(world);
    jumpGoesUpAndComesDown(world);
    wallsStopTheFastest(world);
    flightAndLanding(world);
    waterCarriesAndLetsGo(world);
    randomWalkNeverBreaks(world);
    cameraPathStopsAtWalls(world);
    fingersWorkTogether();
    botsFindTheirWay(world);
    zoneGetsSmaller(world);
    zoneIsSomewhereElse(world);
    waitingIslandIsReady();
    vehiclesDrive(world);
    riverCutsTheIsland(world);
    doorsWork(world);
    if (argc > 1 && std::strcmp(argv[1], "-") != 0) {
        newIslandsWork(argv[1]);
    }
    if (argc > 2) {
        forestIsReady(argv[2]);
    }
    return finishTests("world_tests");
}
