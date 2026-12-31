#include "game/match.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>

#include "scenes/props.h"

namespace totoyo {
namespace {

constexpr float kPi = 3.14159265f;
constexpr float kMiniMapReach = 95.0f;  // meters from the middle to the edge
constexpr float kRadarSeconds = 2.4f;   // for one turn
constexpr float kBlipSeconds = 2.6f;

Vec3 lookDirection(float yaw, float pitch) {
    return {std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)};
}

// The hero model looks along +z. This turns it to a heading.
Mat4 facing(float heading) {
    return Mat4::rotationY(kPi - heading);
}

void arrow(UiRenderer& draw, float x, float y, float heading, float size, Color color) {
    const float c = std::cos(heading);
    const float s = std::sin(heading);
    const auto at = [&](float px, float py) {
        return Point2{x + (px * c - py * s) * size, y + (px * s + py * c) * size};
    };
    draw.polygon({at(0.0f, -1.25f), at(0.98f, 1.10f), at(0.0f, 0.62f), at(-0.98f, 1.10f)},
                 colors::kInk);
    draw.polygon({at(0.0f, -1.0f), at(0.74f, 0.84f), at(0.0f, 0.44f), at(-0.74f, 0.84f)}, color);
}

// Rows with things to pick up, right of the crosshair.
Rect nearbyRow(const Ui& ui, int row) {
    const float left = std::max(ui.width() * 0.5f + 66.0f, ui.right() - 812.0f);
    return {left, 262.0f + 62.0f * static_cast<float>(row), ui.right() - 508.0f - left, 56.0f};
}

// Half the width of the compass. Smaller on short screens, where the corners need the space.

// Two large guns on top, pistol and blade side by side below them.
Rect weaponBox(const Ui& ui, std::size_t weapon) {
    constexpr float kWidth = 344.0f;
    const float left = ui.right() - kWidth - 2.0f;
    constexpr float kHalf = kWidth * 0.5f - 3.0f;
    return weapon < 2    ? Rect{left, 10.0f + 88.0f * static_cast<float>(weapon), kWidth, 83.0f}
           : weapon == 2 ? Rect{left, 186.0f, kHalf, 70.0f}
                         : Rect{left + kHalf + 6.0f, 186.0f, kHalf, 70.0f};
}

// A circle of the zone on a map, only where inside allows it.
void circleLine(UiRenderer& draw, Point2 middle, float radius, float width, Color color,
                const std::function<bool(Point2)>& inside) {
    const int sides = std::clamp(static_cast<int>(radius * 0.5f), 32, 120);
    const auto at = [&](int i, float r) {
        const float a = static_cast<float>(i) / static_cast<float>(sides) * 2.0f * kPi;
        return Point2{middle.x + std::cos(a) * r, middle.y + std::sin(a) * r};
    };
    for (int i = 0; i < sides; ++i) {
        if (inside(at(i, radius)) && inside(at(i + 1, radius))) {
            draw.polygon({at(i, radius - width), at(i, radius), at(i + 1, radius), at(i + 1, radius - width)}, color);
        }
    }
}

}  // namespace

namespace {
constexpr std::array<const char*, MatchModels::kLooks> kClothes{"crimson", "angel", "captain", "firemage", "angkor", "angel", "snow", "firemage"};
Icon vehicleIcon(Vehicle::Kind kind) {
    return kind == Vehicle::Kind::kBoat ? Icon::kBoat : Icon::kTurtle;
}

}  // namespace

std::size_t MatchModels::lookFor(const std::string& outfit) {
    const auto exact = std::find(kClothes.begin(), kClothes.end(), outfit);
    if (exact != kClothes.end()) {
        return static_cast<std::size_t>(exact - kClothes.begin());
    }
    const std::size_t at = kOutfits.find(outfit.c_str());
    if (at >= kOutfits.size()) {
        return 0;
    }
    // Other colors of the same figure.
    const Item& item = kOutfits[at];
    for (std::size_t i = 0; i < kLooks; ++i) {
        const std::size_t other = kOutfits.find(kClothes[i]);
        if (item.model != nullptr && other < kOutfits.size() && kOutfits[other].model != nullptr && std::string_view(kOutfits[other].model) == item.model) {
            return i;
        }
    }
    return item.woman ? 1 : at % 2 == 0 ? 0 : 2;
}

void MatchModels::build(const ModelOf& modelOf) {
    ship.build();
    magic.build();
    battle.build();
    vehicles.build();
    doors.build();
    for (std::size_t i = 0; i < kLooks; ++i) {
        // Men in different clothes and hair colors, and women.
        const Item& outfit = kOutfits[std::min(kOutfits.find(kClothes[i]), kOutfits.size() - 1)];
        constexpr std::size_t kHair[] = {0, 0, 2, 5, 1, 3, 0, 1};
        fighters[i].build(outfit, kBlades[i % kBlades.size()], 1, &kHairs[kHair[i % std::size(kHair)]]);
        farFighters[i].buildFar(outfit);
        const auto model = modelOf(outfit);
        fighters[i].useModel(model);
        farFighters[i].useModel(model);
    }
    const auto make = [](Mesh& mesh, const auto& shape) {
        MeshBuilder builder;
        shape(builder);
        mesh.upload(builder);
    };
    // A curtain of light: bright at the ground, with lines that run around it.
    constexpr Color kWalls[][2] = {{rgb(0xFF6A1E), rgb(0xFFC04A)}, {rgb(0xF02A5C), rgb(0xFF9AB8)}, {rgb(0x8A4BFF), rgb(0x7CE0FF)}};
    for (std::size_t w = 0; w < walls.size(); ++w) {
        make(walls[w], [&, w](MeshBuilder& b) {
            constexpr int kSides = 72;
            constexpr float kSteps[] = {0.0f, 0.10f, 0.115f, 0.24f, 0.25f, 0.46f, 0.468f, 0.97f, 1.0f};
            const auto at = [](int k, float y) {
                const float a = static_cast<float>(k) / kSides * 2.0f * kPi;
                return Vec3{std::cos(a), y, -std::sin(a)};
            };
            for (std::size_t s = 0; s + 1 < std::size(kSteps); ++s) {
                b.paintGlowing(s % 2 == 1 ? kWalls[w][1] : kWalls[w][0]);
                for (int k = 0; k < kSides; ++k) {
                    // Seen from both sides.
                    b.quad(at(k, kSteps[s]), at(k + 1, kSteps[s]), at(k + 1, kSteps[s + 1]), at(k, kSteps[s + 1]));
                    b.quad(at(k + 1, kSteps[s]), at(k, kSteps[s]), at(k, kSteps[s + 1]), at(k + 1, kSteps[s + 1]));
                }
            }
        });
    }
}

float Match::compassHalf(const Ui& ui) {
    return std::min(330.0f, ui.width() * 0.5f - ui.left() - 486.0f);
}

float Match::random() {
    state_ ^= state_ << 13;
    state_ ^= state_ >> 17;
    state_ ^= state_ << 5;
    return static_cast<float>(state_ >> 8) / 16777216.0f;
}

std::string Match::nameOf(int fighter) const {
    return fighter == 0 ? "You" : fighter < 0 ? "" : bots_.list()[static_cast<std::size_t>(fighter - 1)].name;
}

Bots::Scene Match::scene() {
    Bots::Scene scene;
    const bool waiting = phase_ == Phase::kWaiting;
    scene.world = &here();
    scene.navigation = waiting ? &waitingWays_ : &islandWays_;
    scene.battle = &battle_;
    scene.zone = waiting ? nullptr : &zone_;
    scene.hero = &player_;
    scene.heroAlive = stands(0);
    scene.leader = follow_;
    scene.watchedFrom = seen().position();
    return scene;
}

void Match::start(uint32_t seed, int teamSize, BotLevel level) {
    teamSize_ = teamSize;
    level_ = level;
    begin(seed, nullptr);
}

void Match::begin(uint32_t seed, NetPlay* net) {
    net_ = net;
    if (net != nullptr) {
        teamSize_ = net->teamSize();
        level_ = static_cast<BotLevel>(net->level());
    }
    netCars_.clear();
    marks_ = {};
    autoFly_ = false;
    follow_ = -1;
    followed_ = {-1, -1, -1, -1};
    phase_ = Phase::kWaiting;
    seed_ = seed;
    state_ = seed * 747796405u | 1u;
    waitLeft_ = kWaitSeconds;
    flash_ = 1.0f;
    played_ = sinceFinished_ = 0.0f;
    kills_ = rank_ = 0;
    won_ = eliminated_ = teamWon_ = outcome_ = told_ = watchedOnce_ = false;
    knock_ = {};
    helpTarget_ = -1;
    helpCrouch_ = lastKillDown_ = false;
    endedBy_.clear();
    ender_ = {};
    watched_ = 0;
    ending_ = 0.0f;
    overForAll_ = false;
    motes_.clear();
    farewells_.clear();
    wasAlive_.clear();
    feed_.clear();
    motion_.reset();
    controls_.release();
    cues_.clear();
    constexpr float kDamage[] = {0.35f, 0.52f, 0.80f};
    battle_.setBotDamage(kDamage[static_cast<int>(level_)]);
    battle_.start(waiting_, seed, true);
    parkVehicles();
    player_.placeOnGround(waiting_, 0.0f, 8.0f);
    if (net_ != nullptr) {
        // Not all in one place.
        const float a = static_cast<float>(net_->mySlot()) * 2.399963f;
        player_.placeOnGround(waiting_, std::cos(a) * 5.0f, 8.0f + std::sin(a) * 4.0f);
        bots_.gather(*net_);
    } else {
        bots_.gather(seed, teamSize_, level_);
    }
    teamsAtStart_ = bots_.teamsAlive(true);
    bots_.goWaiting(scene(), kWaitSeconds * 0.62f);
    botTravel_.assign(bots_.list().size(), Travel::kGround);
    aim_ = lean_ = 0.0f;
    leanTo_ = 0;
    sinceShot_ = sinceGain_ = 10.0f;
    climbed_ = jolt_ = 0.0f;
    shownHealth_ = Inventory::kFullHealth;
    stepsHeard_ = 0;
    lastTravel_ = Travel::kGround;
    aimOn_ = throwing_ = bombOn_ = tired_ = sprintOn_ = false;
    shake_ = 0.0f;
    controls_.unlockRun();
    countdown_ = 0;
    sinceKill_ = 100.0f;
    panel_ = Panel::kNone;
    dance_ = -1;
    if (talk_ != nullptr) {
        talk_->begin(net);
    }
    yaw_ = 0.0f;
    pitch_ = -0.12f;
    camera_.verticalDegrees = 55.0f;
    cameraNew_ = true;
    placeName_.clear();
    placeShown_ = 0.0f;
}

void Match::beginFlight() {
    dance_ = -1;
    panel_ = Panel::kNone;
    phase_ = Phase::kPlaying;
    flash_ = 1.0f;
    const Flight flight = Flight::across(static_cast<float>(seed_ % 1000) / 1000.0f, island_.scale(), static_cast<float>(seed_ / 1000 % 201) / 100.0f - 1.0f);
    battle_.start(island_, seed_);
    netCars_.clear();
    // The same cars at the same places on every phone.
    state_ = seed_ * 747796405u | 1u;
    parkVehicles();
    zone_.start(island_, seed_);
    marks_ = {};
    autoFly_ = false;
    follow_ = -1;
    followed_ = {-1, -1, -1, -1};
    inZone_ = true;
    outside_ = 0.0f;
    player_.board(flight);
    bots_.boardPlane(scene(), flight);
    if (net_ != nullptr) {
        worldClock_ = 0.0;
        setOwners();
        // Somebody who loaded for a long time finds the plane further on its way.
        const auto late = static_cast<float>(std::clamp(net_->clock(), 0.0, 24.0));
        if (late > 0.5f) {
            player_.flyAhead(late);
            for (Bot& bot : bots_.list()) {
                bot.body.flyAhead(bot.remote ? 0.0f : late);
            }
        }
    }
    botTravel_.assign(bots_.list().size(), Travel::kPlane);
    motes_.clear();
    farewells_.clear();
    wasAlive_.clear();
    motion_.reset();
    aim_ = lean_ = 0.0f;
    leanTo_ = 0;
    shownHealth_ = Inventory::kFullHealth;
    lastTravel_ = Travel::kPlane;
    started_ = false;
    aimOn_ = throwing_ = bombOn_ = tired_ = sprintOn_ = false;
    shake_ = 0.0f;
    controls_.unlockRun();
    // A little from the side, so that the whole ship is seen.
    yaw_ = std::remainder(player_.heading() + 0.55f, 2.0f * kPi);
    pitch_ = -0.16f;
    cameraNew_ = true;
    placeName_.clear();
    placeShown_ = 0.0f;
}

void Match::parkVehicles() {
    vehicles_.clear();
    driving_ = nearVehicle_ = -1;
    blips_.clear();
    noises_.fill({});
    airdrops_.start(seed_);
    newsShown_ = 0.0f;
    lag_ = {};
    dip_ = 0.0f;
    const auto& places = here().parkingPlaces();
    for (std::size_t i = 0; i < places.size(); ++i) {
        vehicles_.emplace_back(Vehicle::Kind::kTurtle, phase_ == Phase::kWaiting ? static_cast<int>(i) : static_cast<int>(random() * static_cast<float>(VehicleModels::kPaints)),
                               places[i].place, places[i].turn);
    }
    const auto& boats = here().boatPlaces();
    for (std::size_t i = 0; i < boats.size(); ++i) {
        vehicles_.emplace_back(Vehicle::Kind::kBoat, static_cast<int>(i), boats[i].place, boats[i].turn);
    }
    closeDoors();
}

void Match::closeDoors() {
    here().closeDoors();
    doorTurn_.assign(here().doors().size(), 0.0f);
    doorHealth_.assign(here().doors().size(), 120.0f);
    nearDoor_ = -1;
}

void Match::changeDoor(std::size_t id, DoorState state, Vec3 way, bool tell) {
    const DoorState now = here().doorState(id);
    if (now == state || now == DoorState::kBroken) {
        return;
    }
    const Door& door = here().doors()[id];
    here().setDoor(id, state);
    if (state == DoorState::kBroken) {
        battle_.burstDoor(door, way, cues_);
    } else if (door.other < 0 || static_cast<int>(id) < door.other || here().doorState(static_cast<std::size_t>(door.other)) != state) {
        // Both leaves together are one sound.
        cues_.push_back({state == DoorState::kOpen ? Sound::kDoorOpen : Sound::kDoorClose, 0.9f, true, (door.low + door.high) * 0.5f, 14.0f});
    }
    if (tell && net_ != nullptr && phase_ == Phase::kPlaying) {
        NetEvent e;
        e.kind = NetEvent::kDoor;
        e.id = static_cast<int>(id);
        e.flags = static_cast<int>(state);
        net_->send(e);
    }
}

// The button: both leaves open, or both close if nobody stands between them.
void Match::useDoor() {
    const auto id = static_cast<std::size_t>(nearDoor_);
    const Door& door = here().doors()[id];
    const DoorState to = here().doorState(id) == DoorState::kClosed ? DoorState::kOpen : DoorState::kClosed;
    const auto blocks = [&](const Door& d, Vec3 feet) {
        const float dx = std::max({d.low.x - feet.x, 0.0f, feet.x - d.high.x});
        const float dz = std::max({d.low.z - feet.z, 0.0f, feet.z - d.high.z});
        return std::hypot(dx, dz) < Player::kRadius + 0.05f && std::fabs(feet.y - d.low.y) < 2.0f;
    };
    for (const int leaf : {nearDoor_, door.other}) {
        if (leaf < 0) {
            continue;
        }
        const Door& d = here().doors()[static_cast<std::size_t>(leaf)];
        bool busy = to == DoorState::kClosed && blocks(d, player_.position());
        for (const Bot& bot : bots_.list()) {
            busy = busy || (to == DoorState::kClosed && bot.alive && bot.there && blocks(d, bot.body.position()));
        }
        if (!busy) {
            changeDoor(static_cast<std::size_t>(leaf), to, {}, true);
        }
    }
}

void Match::updateDoors(float stepSeconds) {
    const WorldMap& world = here();
    const float ease = 1.0f - std::exp(-stepSeconds * 9.0f);
    for (std::size_t i = 0; i < doorTurn_.size(); ++i) {
        doorTurn_[i] += ((world.doorState(i) == DoorState::kClosed ? 0.0f : 1.0f) - doorTurn_[i]) * ease;
    }
    // Shots and explosions.
    for (const Battle::DoorHit& hit : battle_.takeDoorHits()) {
        const auto id = static_cast<std::size_t>(hit.door);
        if (id >= doorHealth_.size() || world.doorState(id) == DoorState::kBroken) {
            continue;
        }
        doorHealth_[id] -= hit.damage;
        // With real players the phone of the one who shot decides.
        if (doorHealth_[id] <= 0.0f && (net_ == nullptr || net_->owns(hit.by))) {
            changeDoor(id, DoorState::kBroken, hit.way, true);
        }
    }
    // Bots open what is in their way.
    for (std::size_t i = 0; i < bots_.list().size(); ++i) {
        const Bot& bot = bots_.list()[i];
        if (!bot.alive || !bot.there || bot.remote || bot.body.travel() != Travel::kGround) {
            continue;
        }
        world.doorsNear(bot.body.position(), 0.95f, &doorsFound_);
        for (const uint32_t id : doorsFound_) {
            if (world.doorState(id) == DoorState::kClosed) {
                changeDoor(id, DoorState::kOpen, {}, true);
            }
        }
    }
    // The nearest one for the button.
    nearDoor_ = -1;
    if (!eliminated_ && onFeet() && driving_ < 0) {
        const Vec3 at = player_.position();
        world.doorsNear(at, 2.3f, &doorsFound_);
        float best = 1e9f;
        for (const uint32_t id : doorsFound_) {
            const Door& door = world.doors()[id];
            const Vec3 to = (door.low + door.high) * 0.5f - at;
            const float far = std::hypot(to.x, to.z);
            const float ahead = (to.x * std::sin(yaw_) - to.z * std::cos(yaw_)) / std::max(0.1f, far);
            if (world.doorState(id) != DoorState::kBroken && (ahead > 0.15f || far < 1.0f) && far < best) {
                best = far;
                nearDoor_ = static_cast<int>(id);
            }
        }
    }
}

void Match::enter(std::size_t vehicle) {
    driving_ = static_cast<int>(vehicle);
    nearVehicle_ = -1;
    aimOn_ = sprintOn_ = throwing_ = bombOn_ = false;
    controls_.unlockRun();
    leanTo_ = 0;
    battle_.bag().stopHealing();
    sinceLook_ = 10.0f;
    cues_.push_back({Sound::kSwitch, 1.0f, false, {}});
}

void Match::getOut() {
    const Vehicle& vehicle = vehicles_[static_cast<std::size_t>(driving_)];
    const Vehicle::Data& d = vehicle.data();
    const bool boat = vehicle.kind() == Vehicle::Kind::kBoat;
    const float speed = boat ? 0.0f : std::fabs(vehicle.speed());
    const float out = d.halfWidth + Player::kRadius + 0.12f;
    const float behind = d.halfLength + Player::kRadius + 0.12f;
    // Left, right, behind, in front: the first free place. On top if there is none.
    Vec3 place = vehicle.position() + Vec3{0.0f, d.side + 0.6f, 0.0f};
    for (const Vec3 way : {Vec3{out, 0.0f, 0.0f}, Vec3{-out, 0.0f, 0.0f}, Vec3{0.0f, 0.0f, -behind}, Vec3{0.0f, 0.0f, behind}}) {
        Vec3 to = vehicle.position() + facing(vehicle.heading()).transformDirection(way);
        const float floor = here().floorAt(to.x, to.z, Player::kRadius * 0.7f, to.y + 0.9f);
        to.y = std::max(floor, -Player::kSwimDepth);
        const Vec3 free = here().pushOut(to, Player::kRadius, 1.8f, 0.3f);
        const Vec3 middle = vehicle.position() + Vec3{0.0f, 1.2f, 0.0f};
        if (std::hypot(free.x - to.x, free.z - to.z) < 0.02f && std::fabs(to.y - vehicle.position().y) < (boat ? 2.2f : 1.2f) &&
            here().clearPath(middle, to + Vec3{0.0f, 1.0f, 0.0f}, 0.15f) >= 1.0f) {
            place = to;
            break;
        }
    }
    player_.leave(here(), place);
    driving_ = -1;
    cues_.push_back({Sound::kSwitch, 0.8f, false, {}});
    // Jumping out at speed hurts.
    if (speed > 9.0f) {
        battle_.hurtPlayer((speed - 9.0f) * 4.0f, cues_);
    }
}

float Match::engineVolume() const {
    return driving_ < 0 || finished() ? 0.0f : (onBoat() ? 0.55f : 0.0f) + (onBoat() ? 0.45f : 1.0f) * std::min(1.0f, std::fabs(driving()->speed()) / (onBoat() ? 16.0f : 7.0f));
}

float Match::enginePitch() const {
    if (driving_ < 0 || onBoat()) {
        return 1.0f;
    }
    // The steps come faster in a run.
    const float speed = std::fabs(driving()->speed());
    return std::max(0.35f, speed / (1.0f + speed / 7.5f) / 3.6f);
}

void Match::updateVehicles(float stepSeconds) {
    const bool driver = driving_ >= 0;
    foamIn_ -= stepSeconds;
    const bool foams = foamIn_ <= 0.0f;
    foamIn_ = foams ? 0.055f : foamIn_;
    std::vector<Shield>& shields = battle_.shields();
    shields.clear();
    nearVehicle_ = -1;
    float nearest = 1.9f;
    for (std::size_t i = 0; i < vehicles_.size(); ++i) {
        Vehicle& vehicle = vehicles_[i];
        const bool mine = static_cast<int>(i) == driving_;
        DriveInput input;
        if (mine && !finished()) {
            // Pushing the stick to the side also drives, so one thumb is enough.
            const float push = std::min(1.0f, std::hypot(controls_.moveX(), controls_.moveY()));
            input.gas = controls_.moveY() < -0.35f ? controls_.moveY() : push > 0.1f ? std::max(controls_.moveY(), push * 0.6f) : 0.0f;
            input.steer = controls_.moveX() * (controls_.moveY() < -0.35f ? 0.8f : 1.0f);
            input.brake = controls_.held(MatchButton::kBrake) || controls_.pressed(MatchButton::kBrake);
        }
        if (!mine && drivenByOther(i)) {
            const NetCar& car = netCars_[i];
            const auto age = static_cast<float>(std::clamp(net_->clock() - car.time, 0.0, 0.4));
            const Vec3 ahead{std::sin(car.heading), 0.0f, -std::cos(car.heading)};
            vehicle.mirror(here(), car.place + ahead * (car.speed * age), car.heading, car.speed, car.steer, stepSeconds);
        } else {
            vehicle.update(here(), input, mine, stepSeconds, vehicles_);
        }
        if (vehicle.kind() == Vehicle::Kind::kBoat && foams && std::fabs(vehicle.speed()) > 2.0f && length(vehicle.position() - camera_.eye) < 90.0f) {
            // White water at the screw and at both sides of the bow.
            const float fast = std::min(1.0f, std::fabs(vehicle.speed()) / 15.0f);
            const Mat4 place = vehicle.matrix();
            const Vec3 way = vehicle.velocity() * 0.25f;
            battle_.foam(place.transformPoint({-0.3f, 0.0f, -5.2f}), way, 0.45f + 0.45f * fast);
            if (fast > 0.35f) {
                for (const float side : {-1.0f, 1.0f}) {
                    battle_.foam(place.transformPoint({side * 0.75f, 0.0f, 1.6f}), way + place.transformDirection({side * 1.6f, 0.0f, 0.0f}), 0.18f + 0.22f * fast);
                }
            }
        }
        if (vehicle.kind() == Vehicle::Kind::kTurtle && foams && std::fabs(vehicle.speed()) > 1.5f && length(vehicle.position() - camera_.eye) < 70.0f) {
            // Every foot that comes down throws up dust, or water.
            const float fast = std::min(1.0f, std::fabs(vehicle.speed()) / 18.0f);
            const Mat4 place = vehicle.matrix();
            const Vec3 at = vehicle.position();
            const bool wet = here().waterDepthAt(at.x, at.z) > 0.12f && at.y < 0.3f;
            const int down = static_cast<int>(vehicle.gait() / kPi * 3.0f + 3.0f) % 6;
            const Vec3 foot = place.transformPoint({(down % 2 == 0 ? 0.95f : -0.95f), 0.05f, (static_cast<float>(down / 2) - 1.0f) * -1.15f});
            if (wet) {
                battle_.foam({foot.x, 0.02f, foot.z}, vehicle.velocity() * 0.30f, 0.30f + 0.45f * fast);
            } else if (vehicle.onGround()) {
                battle_.dust(foot, vehicle.velocity() * 0.10f, 0.22f + 0.55f * fast);
            }
        }
        const float bump = vehicle.takeBump();
        if (bump > 3.5f) {
            cues_.push_back({Sound::kCrash, std::min(1.0f, bump / 14.0f), !mine, vehicle.position()});
            if (mine && bump > 15.0f) {
                battle_.hurtPlayer((bump - 15.0f) * 4.5f, cues_);
            }
        }
        const Vehicle::Data& d = vehicle.data();
        const Vec3 at = vehicle.position();
        shields.push_back({at + Vec3{0.0f, d.side * 0.5f + 0.12f, 0.0f}, {d.halfWidth * 0.92f, d.side * 0.5f - 0.10f, d.halfLength * 0.96f},
                           vehicle.heading()});
        const bool swims = vehicle.kind() == Vehicle::Kind::kBoat && player_.travel() == Travel::kSwimming;
        if (!driver && !drivenByOther(i) && ((onFeet() && player_.stance() != Stance::kProne) || swims)) {
            const float far = std::hypot(player_.position().x - at.x, player_.position().z - at.z) - d.halfLength;
            if (far < nearest && std::fabs(player_.position().y - at.y) < (vehicle.kind() == Vehicle::Kind::kBoat ? 2.6f : 1.6f)) {
                nearest = far;
                nearVehicle_ = static_cast<int>(i);
            }
        }
    }
    // Crates that fell from the sky are hard too.
    for (const Airdrops::Drop& drop : airdrops_.list()) {
        if (!drop.landed() || phase_ != Phase::kPlaying) {
            continue;
        }
        shields.push_back({drop.place + Vec3{0.0f, 0.65f, 0.0f}, {0.62f, 0.62f, 0.62f}, -drop.place.x * 0.7f});
        const auto keepAway = [&](Player& body) {
            const Vec3 gap = body.position() - drop.place;
            const float far = std::hypot(gap.x, gap.z);
            constexpr float kNear = 1.12f;
            if (far < kNear && std::fabs(gap.y) < 1.3f && (body.travel() == Travel::kGround || body.travel() == Travel::kAir)) {
                const Vec3 out = far > 0.01f ? Vec3{gap.x / far, 0.0f, gap.z / far} : Vec3{1.0f, 0.0f, 0.0f};
                body.pushTo(here().pushOut(drop.place + Vec3{out.x * kNear, gap.y, out.z * kNear}, Player::kRadius, body.height(), 0.42f));
            }
        };
        keepAway(player_);
        for (Bot& bot : bots_.list()) {
            if (bot.alive && bot.there && !bot.remote) {
                keepAway(bot.body);
            }
        }
    }
    for (float& wait : runOver_) {
        wait = std::max(0.0f, wait - stepSeconds);
    }
    // Nobody walks through metal.
    auto& list = bots_.list();
    for (std::size_t i = 0; i < vehicles_.size(); ++i) {
        const Vehicle& vehicle = vehicles_[i];
        const bool mine = static_cast<int>(i) == driving_;
        const auto keepOut = [&](Player& body) {
            const Vec3 feet = body.position();
            const Vec3 free = vehicle.pushOut(feet, Player::kRadius, body.height());
            if (free.x != feet.x || free.z != feet.z) {
                body.pushTo(here().pushOut(free, Player::kRadius, body.height(), 0.42f));
            }
        };
        if (!mine && !driver && (onFeet() || player_.travel() == Travel::kSwimming)) {
            keepOut(player_);
        }
        for (std::size_t k = 0; k < list.size(); ++k) {
            Bot& bot = list[k];
            const Travel travel = bot.body.travel();
            if (!bot.alive || !bot.there || (travel != Travel::kGround && travel != Travel::kAir) ||
                length(bot.body.position() - vehicle.position()) > 6.0f) {
                continue;
            }
            const float speed = length(vehicle.velocity());
            if (mine && speed > 5.0f && bot.team != 0 && runOver_[k + 1] <= 0.0f && phase_ == Phase::kPlaying &&
                vehicle.touches(bot.body.position(), bot.body.height(), Player::kRadius + 0.10f)) {
                runOver_[k + 1] = 0.8f;
                Hit hit;
                hit.victim = static_cast<int>(k) + 1;
                hit.damage = speed * 9.5f;
                hit.place = bot.body.position() + Vec3{0.0f, 1.2f, 0.0f};
                hit.vehicle = true;
                battle_.addHit(hit, cues_);
                cues_.push_back({Sound::kCrash, 0.5f, false, {}});
            }
            if (!bot.remote) {
                keepOut(bot.body);
            }
        }
    }
    if (driver) {
        const Vehicle& vehicle = vehicles_[static_cast<std::size_t>(driving_)];
        const Vehicle::Data& d = vehicle.data();
        // Seen from the seat the feet are below the hips.
        const Vec3 seat = vehicle.matrix().transformPoint({d.seat.x, d.seat.y - 0.80f, d.seat.z});
        player_.ride(seat, vehicle.heading(), vehicle.velocity());
    }
}

void Match::updateAirdrops(float stepSeconds) {
    newsShown_ = std::max(0.0f, newsShown_ - stepSeconds);
    std::size_t which = 0;
    const Vec3 hero = finished() || player_.travel() == Travel::kPlane ? Vec3{0.0f, 9000.0f, 0.0f} : player_.position();
    Airdrops::News news = Airdrops::News::kNone;
    if (net_ == nullptr) {
        news = airdrops_.update(island_, zone_, hero, battle_, stepSeconds, cues_, &which);
    }
    // The clock of the server moves the zone and the stars.
    for (float left = net_ != nullptr ? std::min(worldSteps(), 400.0f) : 0.0f; left > 0.5f; left -= 1.0f) {
        worldClock_ += 0.05;
        const bool wasShrinking = zone_.shrinking();
        zone_.update(0.05f);
        if (zone_.shrinking() && !wasShrinking) {
            cues_.push_back({Sound::kError, 0.7f, false, {}});
        }
        std::size_t now = 0;
        const Airdrops::News step = airdrops_.update(island_, zone_, hero, battle_, 0.05f, cues_, &now, net_->hosting());
        if (step != Airdrops::News::kNone) {
            news = step;
            which = now;
        }
        if (step == Airdrops::News::kOpened) {
            NetEvent e;
            e.kind = NetEvent::kOpen;
            e.a = static_cast<int>(now);
            net_->send(e);
        }
    }
    // Sparks along the way of falling stars.
    for (const Airdrops::Drop& drop : airdrops_.list()) {
        if (!drop.landed() && length(drop.position() - camera_.eye) < 420.0f && random() < stepSeconds * 40.0f) {
            const Vec3 at = drop.position();
            motes_.push_back({Mote::Kind::kStar, 0, at + Vec3{random() * 3.0f - 1.5f, random() * 3.0f, random() * 3.0f - 1.5f}, drop.way * 6.0f,
                              0.35f + 0.45f * random(), 0.0f, 1.2f + 0.8f * random(), random() * 6.0f});
        }
    }
    if (news == Airdrops::News::kNone) {
        return;
    }
    const Vec3 at = airdrops_.list()[which].place;
    if (news == Airdrops::News::kStarted) {
        news_ = "A star is falling! Follow the red sign.";
        newsShown_ = 5.0f;
        return;
    }
    const bool landed = news == Airdrops::News::kLanded;
    burst(at + Vec3{0.0f, 0.8f, 0.0f}, 0, landed ? 70 : 30, landed ? 15.0f : 6.0f);
    burst(at + Vec3{0.0f, 0.8f, 0.0f}, 3, landed ? 24 : 0, 10.0f);
    for (int i = 0; i < (landed ? 3 : 1); ++i) {
        const float delay = 0.16f * static_cast<float>(i);
        motes_.push_back({Mote::Kind::kWave, 0, at + Vec3{0.0f, 0.15f + 0.05f * static_cast<float>(i), 0.0f}, {}, landed ? 13.0f - 3.0f * static_cast<float>(i) : 4.0f, -delay,
                          0.95f, 0.0f});
    }
    if (landed) {
        news_ = "The star has landed. Go and open it!";
        newsShown_ = 4.0f;
        if (length(at - camera_.eye) < 60.0f) {
            dip_ = 1.0f;
            flash_ = std::max(flash_, 0.35f * (1.0f - length(at - camera_.eye) / 60.0f));
        }
    }
}

void Match::updateNoises(float stepSeconds) {
    const Vec3 at = player_.position();
    const auto& list = bots_.list();
    for (std::size_t i = 0; i < list.size() && i < noises_.size(); ++i) {
        const Bot& bot = list[i];
        Noise& noise = noises_[i];
        noise.shot += stepSeconds;
        noise.step += stepSeconds;
        if (!bot.alive || !bot.there || bot.team == 0 || player_.travel() == Travel::kPlane) {
            continue;
        }
        const float far = length(bot.body.position() - at);
        if (bot.loud() && far < 170.0f) {
            noise.shot = std::min(noise.shot, 0.0f);
            noise.place = bot.body.position();
        }
        if (bot.loudSteps() && far < 38.0f) {
            noise.step = 0.0f;
            noise.place = bot.body.position();
        }
    }
}

std::size_t Match::compassMarks() const {
    return static_cast<std::size_t>(std::count_if(noises_.begin(), noises_.end(), [](const Noise& n) {
        return n.shot < kNoiseSeconds || n.step < kNoiseSeconds;
    }));
}

void Match::updateRadar(float stepSeconds) {
    for (Blip& blip : blips_) {
        blip.age += stepSeconds;
    }
    blips_.erase(std::remove_if(blips_.begin(), blips_.end(), [](const Blip& b) { return b.age > kBlipSeconds; }), blips_.end());
    const float turned = stepSeconds / kRadarSeconds * 2.0f * kPi;
    const float before = radarTurn_;
    radarTurn_ = std::fmod(radarTurn_ + turned, 2.0f * kPi);
    if (player_.travel() == Travel::kPlane || finished()) {
        return;
    }
    // The line finds enemies that make noise: everybody who shoots, and runners nearby.
    const Vec3 at = player_.position();
    for (const Bot& bot : bots_.list()) {
        if (!bot.alive || !bot.there || bot.team == 0) {
            continue;
        }
        const Vec3 gap = bot.body.position() - at;
        const float far = std::hypot(gap.x, gap.z);
        const bool shot = bot.loud() && far < 170.0f;
        const bool steps = far < 48.0f && bot.loudSteps();
        const float angle = std::fmod(std::atan2(gap.x, -gap.z) + 2.0f * kPi, 2.0f * kPi);
        if ((shot || steps) && std::fmod(angle - before + 4.0f * kPi, 2.0f * kPi) < turned) {
            blips_.push_back({bot.body.position(), shot, 0.0f});
        }
    }
}

bool Match::scoped() const {
    return aimOn_ && aim_ > 0.55f && isLarge(battle_.bag().current()) && battle_.bag().sight() != Inventory::kNoSight;
}

float Match::sightZoom() const {
    return scoped() ? Inventory::kZooms[battle_.bag().sight()] : 1.0f;
}

float Match::zoom() const {
    return throughLens_ ? sightZoom() : 1.0f;
}

void Match::finish(bool won) {
    if (finished()) {
        return;
    }
    won_ = won;
    eliminated_ = !won;
    sinceFinished_ = 0.0f;
    if (eliminated_ && phase_ == Phase::kPlaying && player_.travel() != Travel::kPlane) {
        sayFarewell(0, player_.position(), player_.heading(), kDrops[dropStyle_ % kDrops.size()].accent);
    }
    aimOn_ = sprintOn_ = throwing_ = bombOn_ = false;
    controls_.unlockRun();
    leanTo_ = 0;
    if (won) {
        if (knock_.on) {
            knock_ = {};
            battle_.bag().standUp();
        }
        rank_ = 1;
        cues_.push_back({Sound::kMatchFound, 1.0f, false, {}});
        for (std::size_t i = 0; i < kDrops.size(); ++i) {
            burst(player_.position() + Vec3{0.0f, 1.2f, 0.0f}, i, 16, 6.0f);
        }
        return;
    }
    // Everybody else who is still there is ahead.
    int others = 0;
    for (int team = 1; team < teamsAtStart_; ++team) {
        const auto& list = bots_.list();
        others += std::any_of(list.begin(), list.end(), [team](const Bot& b) { return b.alive && b.team == team; }) ? 1 : 0;
    }
    rank_ = others + 1;
}

Icon Match::iconFor(int gun, bool grenade, bool vehicle) {
    return vehicle                                      ? Icon::kTurtle
           : grenade                                    ? Icon::kGrenade
           : gun == kFistsId                            ? Icon::kFist
           : gunOf(gun).section == Section::kMelee      ? Icon::kSword
           : gunOf(gun).section == Section::kPistol     ? Icon::kPistol
           : gunOf(gun).section == Section::kSpecial || gunOf(gun).section == Section::kThrow ? Icon::kStar
                                                        : Icon::kRifle;
}

// A bot of this phone was hit.
void Match::takeHit(const Hit& hit, float part) {
    harm(hit.victim, hit.damage * part, hit.by, hit.gun, (hit.head ? NetEvent::kHead : 0) | (hit.grenade ? NetEvent::kGrenade : 0) | (hit.vehicle ? NetEvent::kVehicle : 0));
}

void Match::countKnockout(const std::string& victim, bool head) {
    ++kills_;
    battle_.confirmKnockout(head);
    lastVictim_ = victim;
    lastKillHead_ = head;
    lastKillDown_ = false;
    sinceKill_ = 0.0f;
}

void Match::applyHits() {
    for (const Hit& hit : battle_.takeHits()) {
        const Bot& victim = bots_.list()[static_cast<std::size_t>(hit.victim - 1)];
        if (victim.remote) {
            if (victim.alive) {
                sendHit(hit);
            }
            continue;
        }
        // Fights between bots take a little longer.
        takeHit(hit, hit.by == 0 ? 1.0f : 0.6f);
    }
    while (feed_.size() > 4) {
        feed_.erase(feed_.begin());
    }
}

void Match::updateFighters(float stepSeconds) {
    // Everybody who can be hit, for this frame.
    std::vector<Body>& bodies = battle_.bodies();
    bodies.resize(bots_.list().size() + 1);
    const Vec3 at = player_.position();
    const Vec3 side{std::cos(yaw_), 0.0f, std::sin(yaw_)};
    const Vec3 ahead{std::sin(player_.heading()), 0.0f, -std::cos(player_.heading())};
    if (player_.stance() == Stance::kProne) {
        bodies[0] = {at - ahead * 0.5f, at + ahead * 0.7f + Vec3{0.0f, 0.38f, 0.0f}, 0, true};
    } else {
        bodies[0] = {at, at + side * (lean_ * 0.34f) + Vec3{0.0f, player_.height() - 0.13f, 0.0f}, 0, true};
    }
    bodies[0].there = !finished() && player_.travel() != Travel::kPlane;
    const auto& list = bots_.list();
    for (std::size_t i = 0; i < list.size(); ++i) {
        const Bot& bot = list[i];
        bodies[i + 1] = {bot.body.position(), bot.eye() + Vec3{0.0f, 0.05f, 0.0f}, bot.team,
                         bot.alive && bot.there && bot.body.travel() != Travel::kPlane};
    }
    // Fields of strange weapons.
    for (const Battle::Field& field : battle_.fields()) {
        const float reach = gunOf(field.gun).blast;
        const int team = bodies[static_cast<std::size_t>(field.by)].team;
        for (Bot& bot : bots_.list()) {
            const Vec3 gap = field.place - bot.body.position();
            const float far = std::hypot(gap.x, gap.z);
            if (field.heals || !bot.alive || !bot.there || bot.remote || bot.team == team || far > reach || far < 0.5f || std::fabs(gap.y) > reach ||
                (bot.body.travel() != Travel::kGround && bot.body.travel() != Travel::kAir)) {
                continue;
            }
            const float way = std::min(far, 5.2f * stepSeconds);
            const Vec3 to = bot.body.position() + Vec3{gap.x / far * way, 0.0f, gap.z / far * way};
            bot.body.pushTo(here().pushOut(to, Player::kRadius, bot.body.height(), 0.42f));
        }
    }
    for (const auto& [who, health] : battle_.takeHeals()) {
        if (bots_.list()[static_cast<std::size_t>(who - 1)].remote) {
            NetEvent e;
            e.kind = NetEvent::kHeal;
            e.a = net_->slotOf(who);
            e.damage = health;
            net_->send(e);
            continue;
        }
        bots_.list()[static_cast<std::size_t>(who - 1)].bag.heal(health);
    }
    bots_.update(scene(), stepSeconds, cues_);
}

void Match::updateZone(float stepSeconds) {
    played_ += finished() ? 0.0f : stepSeconds;
    const bool wasShrinking = zone_.shrinking();
    if (net_ == nullptr) {
        zone_.update(stepSeconds);
    }
    if (zone_.shrinking() && !wasShrinking) {
        cues_.push_back({Sound::kError, 0.7f, false, {}});
    }
    if (finished()) {
        return;
    }
    const bool landed = onFeet() || player_.travel() == Travel::kSwimming;
    inZone_ = zone_.now().outside(player_.position()) <= 0.0f;
    if (landed && !inZone_) {
        outside_ += stepSeconds;
        if (outside_ >= 1.0f) {
            outside_ -= 1.0f;
            battle_.hurtPlayer(zone_.damage(), cues_);
            if (battle_.bag().health() <= 0.0f) {
                endedBy_ = "the zone";
            }
        }
    } else {
        outside_ = 0.0f;
    }
    auto& list = bots_.list();
    for (std::size_t i = 0; i < list.size(); ++i) {
        const Bot& bot = list[i];
        if (bot.alive && !bot.remote && bot.body.travel() != Travel::kPlane && zone_.now().outside(bot.body.position()) > 0.0f) {
            harm(static_cast<int>(i) + 1, zone_.damage() * stepSeconds, -2, 0, 0);
        }
    }
}

void Match::burst(Vec3 place, std::size_t style, int count, float speed) {
    for (int i = 0; i < count; ++i) {
        const float a = random() * 2.0f * kPi;
        const Vec3 way{std::cos(a), 0.25f + 0.9f * random(), std::sin(a)};
        motes_.push_back({Mote::Kind::kStar, style, place, way * (speed * (0.5f + 0.6f * random())),
                          0.07f + 0.09f * random(), 0.0f, 0.6f + 0.6f * random(), random() * 6.0f});
    }
}

void Match::trail(const Player& body, std::size_t style, Travel before, float amount, float stepSeconds) {
    const Vec3 at = body.position();
    const Travel now = body.travel();
    if (now == Travel::kFalling || now == Travel::kGliding) {
        // A shower of stars that stays in the air behind the fall.
        const float rate = (now == Travel::kFalling ? 46.0f : 12.0f) * amount * stepSeconds;
        for (float left = rate; left > 0.0f; left -= 1.0f) {
            if (random() > left) {
                continue;
            }
            const float a = random() * 2.0f * kPi;
            const float r = 0.5f + 1.0f * random();
            motes_.push_back({Mote::Kind::kStar, style,
                              at + Vec3{std::cos(a) * r, 0.8f + 1.4f * random(), std::sin(a) * r},
                              body.velocity() * 0.35f + Vec3{std::cos(a), 0.6f, std::sin(a)} * 1.2f,
                              0.08f + 0.12f * random(), 0.0f, 0.7f + 0.9f * random(), random() * 6.0f});
        }
    }
    const bool opened = before == Travel::kFalling && now == Travel::kGliding;
    const bool landed = before == Travel::kGliding && now != Travel::kGliding;
    if (opened || landed) {
        burst(at + Vec3{0.0f, opened ? 1.5f : 0.3f, 0.0f}, style, static_cast<int>(34.0f * amount), opened ? 7.0f : 5.5f);
        motes_.push_back({Mote::Kind::kWave, style, at + Vec3{0.0f, opened ? 1.0f : 0.12f, 0.0f}, {}, 5.5f, 0.0f, 0.7f, 0.0f});
        motes_.push_back({Mote::Kind::kWave, style, at + Vec3{0.0f, opened ? 1.0f : 0.14f, 0.0f}, {}, 3.4f, -0.12f, 0.7f, 0.0f});
    }
}

void Match::updateMotes(float stepSeconds) {
    for (Mote& mote : motes_) {
        mote.age += stepSeconds;
        mote.place = mote.place + mote.velocity * stepSeconds;
        mote.velocity = mote.velocity * std::exp(-1.6f * stepSeconds);
        mote.velocity.y -= mote.kind == Mote::Kind::kStar ? 1.6f * stepSeconds : 0.0f;
        mote.turn += 2.6f * stepSeconds;
    }
    motes_.erase(std::remove_if(motes_.begin(), motes_.end(), [](const Mote& m) { return m.age >= m.life; }), motes_.end());
    constexpr std::size_t kMost = 420;
    if (motes_.size() > kMost) {
        motes_.erase(motes_.begin(), motes_.begin() + static_cast<std::ptrdiff_t>(motes_.size() - kMost));
    }
    // Green light while healing, and a lot of it when it is done.
    const Inventory& bag = battle_.bag();
    int plus = 0;
    if (bag.healing() && random() < 11.0f * stepSeconds) {
        plus = 1;
    }
    if (bag.justHealed()) {
        plus = 16;
    }
    for (int i = 0; i < plus; ++i) {
        const float a = random() * 2.0f * kPi;
        const float r = 0.35f + 0.25f * random();
        motes_.push_back({Mote::Kind::kPlus, 0, player_.position() + Vec3{std::cos(a) * r, 0.3f + 1.0f * random(), std::sin(a) * r},
                          {0.0f, 0.9f + 0.7f * random(), 0.0f}, 0.05f + 0.05f * random(), 0.0f, 0.8f + 0.4f * random(), a});
    }
    sinceKill_ += stepSeconds;
    for (Feed& line : feed_) {
        line.age += stepSeconds;
    }
    feed_.erase(std::remove_if(feed_.begin(), feed_.end(), [](const Feed& f) { return f.age > 6.0f; }), feed_.end());
    flash_ = std::max(0.0f, flash_ - stepSeconds * 1.6f);

    // The bar follows the real health a little later, so a change can be seen.
    sinceGain_ += stepSeconds;
    shownHealth_ += (bag.health() - shownHealth_) * std::min(1.0f, stepSeconds * 5.0f);
}

bool Match::onFeet() const {
    return player_.travel() == Travel::kGround || player_.travel() == Travel::kAir;
}

bool Match::armsFree() const {
    return !knock_.on && (onFeet() || (player_.travel() == Travel::kSwimming && battle_.bag().gun() == kHarpoonId));
}

float Match::natureVolume() const {
    const float high = seen().heightOverGround(here());
    return std::clamp(1.0f - high / 45.0f, 0.0f, 1.0f) * (driving() != nullptr ? 0.35f : 1.0f);
}

float Match::riverVolume() const {
    if (!here().hasRiver()) {
        return 0.0f;
    }
    const Vec3 at = seen().position();
    const float far = std::max(0.0f, here().riverDistance(at.x, at.z) - here().riverWidth() * 0.5f) + std::max(0.0f, at.y - 4.0f);
    return std::clamp(1.0f - far / 34.0f, 0.0f, 1.0f);
}

float Match::windVolume() const {
    switch (player_.travel()) {
        case Travel::kFalling: return 1.0f;
        case Travel::kGliding: return 0.40f;
        case Travel::kPlane: return 0.30f;
        default: return std::clamp((-player_.velocity().y - 6.0f) / 16.0f, 0.0f, 0.8f);
    }
}

void Match::hear(Vec3 place, float reach, float* volume, float* side) const {
    const Vec3 way = place - camera_.eye;
    const float distance = length(way);
    *volume = 1.0f / (1.0f + distance * distance / (reach * reach));
    const Vec3 right{std::cos(yaw_), 0.0f, std::sin(yaw_)};
    *side = distance > 0.5f ? 0.75f * dot(way, right) / distance : 0.0f;
}

bool Match::canJumpOut() const {
    return player_.travel() == Travel::kPlane && player_.flight().overIsland();
}

void Match::update(Ui& ui, const std::vector<PointerEvent>& events, float unitsPerPixel,
                   bool active, float lookSpeed, float stepSeconds) {
    using Button = MatchControls::Button;
    const float left = ui.left();
    std::vector<Button> buttons = {{MatchButton::kMap, left + 128.0f, 138.0f, 122.0f, 0.0f},
                                   layout_.place(ui, MatchButton::kPause)};
    const Inventory& bag = battle_.bag();
    // While driving, other jobs take the places of buttons that are not needed.
    const auto instead = [&](MatchButton id, MatchButton of) {
        Button button = layout_.place(ui, of);
        button.id = id;
        return button;
    };
    if (driving_ >= 0) {
        buttons.push_back(instead(MatchButton::kBrake, MatchButton::kFire));
        buttons.push_back(instead(MatchButton::kHorn, MatchButton::kAim));
        buttons.push_back(instead(MatchButton::kExit, MatchButton::kJump));
    } else if (canJumpOut() || player_.travel() == Travel::kFalling) {
        buttons.push_back(layout_.place(ui, MatchButton::kAct));
    } else if (onFeet()) {
        // The big fire button first: where buttons touch, it wins.
        for (const MatchButton id :
             {MatchButton::kFire, MatchButton::kFireLeft, MatchButton::kAim, MatchButton::kJump, MatchButton::kCrouch,
              MatchButton::kProne, MatchButton::kReload, MatchButton::kSprint, MatchButton::kLeanLeft,
              MatchButton::kLeanRight, MatchButton::kBag, MatchButton::kMedkit}) {
            buttons.push_back(layout_.place(ui, id));
        }
        if (nearVehicle_ >= 0) {
            buttons.push_back(layout_.place(ui, MatchButton::kDrive));
        }
        if (nearDoor_ >= 0) {
            buttons.push_back(layout_.place(ui, MatchButton::kDoor));
        }
        if (aimOn_ && bag.sightCount() > 1) {
            buttons.push_back(layout_.place(ui, MatchButton::kZoom));
        }
        if (scoped() && bag.sightCount() > 1) {
            for (int i = 0; i <= Inventory::kBestScope; ++i) {
                if (!bag.canSight(i)) {
                    continue;
                }
                const Rect box = sightBox(ui, i);
                buttons.push_back({static_cast<MatchButton>(static_cast<int>(MatchButton::kSight0) + i), box.centerX(), box.centerY(), box.h * 0.5f, box.w * 0.5f});
            }
        }
        if (bag.grenades() > 0) {
            buttons.push_back(layout_.place(ui, MatchButton::kGrenade));
        }
        constexpr MatchButton kSlots[] = {MatchButton::kRifle, MatchButton::kRifle2, MatchButton::kPistol, MatchButton::kFists};
        for (std::size_t i = 0; i < kSlotCount; ++i) {
            const Rect box = weaponBox(ui, i);
            buttons.push_back({kSlots[i], box.centerX(), box.centerY(), box.h * 0.5f, box.w * 0.5f});
        }
        for (std::size_t i = 0; i < battle_.nearby().size(); ++i) {
            const Rect row = nearbyRow(ui, static_cast<int>(i));
            buttons.push_back({static_cast<MatchButton>(static_cast<int>(MatchButton::kPick0) + static_cast<int>(i)),
                               row.centerX(), row.centerY(), row.h * 0.5f + 3.0f, row.w * 0.5f});
        }
    } else if (player_.travel() == Travel::kSwimming) {
        // The harpoon also works in the water, and it can be chosen there.
        if (armsFree()) {
            buttons.push_back(layout_.place(ui, MatchButton::kFire));
            buttons.push_back(layout_.place(ui, MatchButton::kReload));
        }
        if (nearVehicle_ >= 0) {
            buttons.push_back(layout_.place(ui, MatchButton::kDrive));
        }
        for (std::size_t i = 0; i < 2; ++i) {
            const Rect box = weaponBox(ui, i);
            buttons.push_back({i == 0 ? MatchButton::kRifle : MatchButton::kRifle2, box.centerX(), box.centerY(), box.h * 0.5f, box.w * 0.5f});
        }
    }
    if (mayFollow()) {
        const std::vector<int> friends = followable();
        for (std::size_t i = 0; i < friends.size(); ++i) {
            const Rect row = followRow(ui, i);
            buttons.insert(buttons.begin(), {static_cast<MatchButton>(static_cast<int>(MatchButton::kFollow0) + static_cast<int>(i)), row.centerX(), row.centerY(), row.h * 0.5f, row.w * 0.5f});
        }
    }
    if (helpTarget_ >= 0 && !knock_.on) {
        // First in the list: nothing else gets this touch.
        buttons.insert(buttons.begin(), {MatchButton::kHelp, ui.width() * 0.5f, 700.0f, 44.0f, 170.0f});
    }
    MatchControls::Button stick = layout_.place(ui, MatchButton::kStick);
    if (knock_.on) {
        // Only looking around is left.
        buttons = {{MatchButton::kMap, left + 128.0f, 138.0f, 122.0f, 0.0f}, layout_.place(ui, MatchButton::kPause)};
        stick.x = -9000.0f;
    }
    if (watching()) {
        buttons = watchButtons(ui);
        stick.x = -9000.0f;  // the whole screen looks around
    }
    if (talk_ != nullptr && (!eliminated_ || watching())) {
        addTalkButtons(ui, &buttons);
    }
    controls_.layout(std::move(buttons), stick);
    cues_.clear();
    if (!active) {
        controls_.release();
        throwing_ = false;
        // Other people do not wait behind a menu.
        if (net_ == nullptr) {
            return;
        }
    } else {
        controls_.update(events, unitsPerPixel);
    }
    panelTime_ += stepSeconds;
    pressTalkButtons();
    if (net_ != nullptr) {
        updateNet(stepSeconds);
    }
    if (phase_ == Phase::kWaiting) {
        waitLeft_ = net_ != nullptr ? static_cast<float>(-net_->clock()) : waitLeft_ - stepSeconds;
        // The last five seconds are heard.
        const int left = static_cast<int>(std::ceil(waitLeft_));
        if (left != countdown_ && left > 0 && left <= 5) {
            cues_.push_back({left == 1 ? Sound::kConfirm : Sound::kClick, 1.0f, false, {}});
        }
        countdown_ = left;
        if (net_ != nullptr ? net_->begun() : waitLeft_ <= 0.0f) {
            controls_.release();
            beginFlight();
            updateCamera(stepSeconds);
            return;
        }
    } else {
        updateZone(stepSeconds);
        updateAirdrops(stepSeconds);
        updateNoises(stepSeconds);
    }
    updateMotes(stepSeconds);
    updateFarewells(stepSeconds);
    updateFighters(stepSeconds);
    updateKnocks(stepSeconds);
    updateDances(stepSeconds);
    for (std::size_t i = 0; i < bots_.list().size(); ++i) {
        const Bot& bot = bots_.list()[i];
        const float far = length(bot.body.position() - camera_.eye);
        if (bot.alive && far < 160.0f) {
            trail(bot.body, bot.dropStyle, botTravel_[i], far < 60.0f ? 0.4f : 0.15f, stepSeconds);
        }
        botTravel_[i] = bot.body.travel();
    }
    if (finished()) {
        sinceFinished_ += stepSeconds;
    }
    updateRadar(stepSeconds);
    updateDoors(stepSeconds);
    updateOutcome();
    if (eliminated_) {
        // Lies still while the others play on.
        if (!watching()) {
            controls_.release();
        }
        updateWatching(stepSeconds);
        updateVehicles(stepSeconds);
        updateBattle(stepSeconds);
        applyHits();
        if (net_ != nullptr) {
            sendNet(stepSeconds);
        } else {
            battle_.takeDeeds();
            battle_.takeLootChanges();
        }
        updateCamera(stepSeconds);
        return;
    }

    // Aiming moves slower, for small corrections.
    // The more a scope enlarges, the slower.
    const int sense = !aimOn_ ? 0 : !scoped() ? 1 : bag.sight() < 2 ? 2 : bag.sight() < 3 ? 3 : bag.sight() < 5 ? 4 : 5;
    const float turn = lookSpeed * sense_[static_cast<std::size_t>(sense)] * (scoped() ? 0.62f / std::pow(sightZoom(), 0.75f) : 1.0f - 0.52f * aim_);
    sinceLook_ = controls_.lookX() != 0.0f || controls_.lookY() != 0.0f ? 0.0f : sinceLook_ + stepSeconds;
    yaw_ = std::remainder(yaw_ + controls_.lookX() * 0.0042f * turn, 2.0f * kPi);
    pitch_ = std::clamp(pitch_ - controls_.lookY() * 0.0034f * turn, -1.25f, 0.95f);
    helpAim(stepSeconds);

    for (int i = 0; i <= Inventory::kBestScope; ++i) {
        if (controls_.pressed(static_cast<MatchButton>(static_cast<int>(MatchButton::kSight0) + i))) {
            battle_.bag().setSight(i);
            cues_.push_back({Sound::kSwitch, 0.7f, false, {}});
        }
    }
    if (controls_.pressed(MatchButton::kZoom)) {
        battle_.bag().nextSight();
        cues_.push_back({Sound::kSwitch, 0.7f, false, {}});
    }
    if (driving_ >= 0) {
        if (controls_.pressed(MatchButton::kHorn)) {
            cues_.push_back({Sound::kHorn, 1.0f, false, {}});
        }
        if (controls_.pressed(MatchButton::kExit) || (vehicles_[static_cast<std::size_t>(driving_)].position().y < -1.03f)) {
            getOut();
        }
    } else if (nearVehicle_ >= 0 && controls_.pressed(MatchButton::kDrive)) {
        enter(static_cast<std::size_t>(nearVehicle_));
    }

    if (nearDoor_ >= 0 && controls_.pressed(MatchButton::kDoor)) {
        useDoor();
    }

    PlayerInput input;
    input.moveX = controls_.moveX();
    input.moveY = controls_.moveY();
    input.lookYaw = yaw_;
    input.lookPitch = pitch_;
    if (controls_.pressed(MatchButton::kSprint)) {
        sprintOn_ = !sprintOn_;
        aimOn_ = false;
    }
    // Stopping or lying down ends the sprint.
    if (input.moveY < 0.2f && player_.speed() > 0.5f) {
        sprintOn_ = false;
    }
    if (controls_.pressed(MatchButton::kLeanLeft)) {
        leanTo_ = leanTo_ == -1 ? 0 : -1;
    }
    if (controls_.pressed(MatchButton::kLeanRight)) {
        leanTo_ = leanTo_ == 1 ? 0 : 1;
    }
    input.jump = controls_.pressed(MatchButton::kJump) || controls_.pressed(MatchButton::kAct);
    input.crouch = controls_.pressed(MatchButton::kCrouch);
    input.prone = controls_.pressed(MatchButton::kProne);
    const bool firing = controls_.held(MatchButton::kFire) || controls_.held(MatchButton::kFireLeft);
    if (knock_.on) {
        aimOn_ = sprintOn_ = false;
        controls_.unlockRun();
        input.crouch = player_.travel() == Travel::kGround && player_.stance() == Stance::kStand;
    } else if (const int low = helps(); low >= 0) {
        // Down to the friend. Everything else ends the help.
        if (std::fabs(input.moveX) + std::fabs(input.moveY) > 0.25f || controls_.wantsSprint() || input.jump || input.prone || input.crouch || firing ||
            controls_.pressed(MatchButton::kAim) || controls_.pressed(MatchButton::kHelp) || controls_.pressed(MatchButton::kMedkit) || controls_.pressed(MatchButton::kGrenade)) {
            askHelp(low, 0, false);
        } else if (player_.stance() == Stance::kStand && player_.travel() == Travel::kGround && player_.speed() < 1.5f) {
            input.crouch = helpCrouch_ = true;
        }
    } else if (helpTarget_ >= 0 && controls_.pressed(MatchButton::kHelp)) {
        askHelp(helpTarget_, 0, true);
        cues_.push_back({Sound::kConfirm, 0.7f, false, {}});
    } else if (helpCrouch_) {
        // Up again when it is done.
        input.crouch = input.crouch || player_.stance() == Stance::kCrouch;
        helpCrouch_ = false;
    }
    if (dance_ >= 0) {
        // Everything else is more important than dancing.
        const bool busy = std::fabs(input.moveX) + std::fabs(input.moveY) > 0.15f || input.jump || input.crouch || input.prone || firing ||
                          controls_.pressed(MatchButton::kAim) || controls_.pressed(MatchButton::kReload) || controls_.pressed(MatchButton::kMedkit) ||
                          controls_.pressed(MatchButton::kGrenade) || controls_.wantsSprint() || !mayDance() || battle_.sinceHurt() <= 0.1f;
        if (busy) {
            stopDance();
            input.lookYaw = yaw_;
            input.lookPitch = pitch_;
        } else if (standUp_) {
            // Up from the ground first.
            input.crouch = player_.stance() == Stance::kCrouch;
            input.prone = player_.stance() == Stance::kProne;
        }
        standUp_ = false;
    }
    if (input.crouch || input.prone || firing) {
        sprintOn_ = false;
    }
    if (input.prone || driving_ >= 0 || player_.travel() == Travel::kGliding || player_.travel() == Travel::kFalling) {
        controls_.unlockRun();
    }
    if (controls_.pressed(MatchButton::kAim)) {
        aimOn_ = !aimOn_;
        sprintOn_ = false;
    }
    aimOn_ = aimOn_ && onFeet() && bag.current() != Slot::kMelee && !bag.healing();
    input.sprint = (sprintOn_ || controls_.wantsSprint()) && !tired_ && !firing && !aimOn_ && !bag.healing();
    input.face = firing || aimOn_ || throwing_ || sinceShot_ < 0.7f;
    // Leaning ends with everything that needs both feet.
    if (input.sprint || input.jump || !onFeet() || player_.stance() == Stance::kProne) {
        leanTo_ = 0;
    }
    lean_ += (static_cast<float>(leanTo_) - lean_) * std::min(1.0f, stepSeconds * 21.0f);
    input.face = input.face || leanTo_ != 0;
    input.slow = (bag.healing() ? 0.40f : aimOn_ || leanTo_ != 0 ? 0.62f : 1.0f) * bag.data().walk;
    if (battle_.charge() > 0.0f) {
        input.slow *= 0.75f;
        input.face = true;
    }
    const bool wasOnGround = player_.travel() == Travel::kGround;
    const bool slid = player_.sliding() > 0.0f;
    if (mayFollow()) {
        const std::vector<int> friends = followable();
        for (std::size_t i = 0; i < friends.size(); ++i) {
            if (controls_.pressed(static_cast<MatchButton>(static_cast<int>(MatchButton::kFollow0) + static_cast<int>(i)))) {
                follow(friends[i] == follow_ ? -1 : friends[i]);
                cues_.push_back({Sound::kConfirm, 0.7f, false, {}});
            }
        }
    }
    flyWithFriend(&input);
    flyToTarget(&input);
    if (driving_ < 0) {
        player_.update(here(), input, stepSeconds);
    }
    updateTargets();
    updateVehicles(stepSeconds);
    // Steps and small stones move the feet up and down at once. What is seen follows softly, and
    // still stays exactly on a long slope.
    const float feetY = player_.position().y;
    if (wasOnGround && player_.travel() == Travel::kGround && std::fabs(feetY - shownY_) < 0.6f) {
        const float t = std::exp(-stepSeconds * 20.0f);
        const float guess = shownY_ + shownRise_ * stepSeconds;
        const float off = feetY - guess;
        shownY_ = guess + off * (1.0f - t * t);
        shownRise_ = std::clamp(shownRise_ + off * (1.0f - t) * (1.0f - t) / std::max(stepSeconds, 0.001f), -5.0f, 5.0f);
    } else {
        shownY_ = feetY;
        shownRise_ = 0.0f;
    }
    if (!slid && player_.sliding() > 0.0f) {
        cues_.push_back({Sound::kSlide, 0.9f, false, {}});
    }

    // Running uses energy. Empty, it needs a moment to come back.
    if (player_.sprinting()) {
        tired_ = !battle_.bag().spendEnergy(stepSeconds * 5.5f);
    } else {
        battle_.bag().restEnergy(stepSeconds * 9.0f);
        tired_ = tired_ && bag.energy() < 20.0f;
    }

    // Sounds of the body.
    const Travel travel = player_.travel();
    trail(player_, dropStyle_, lastTravel_, 1.0f, stepSeconds);
    if (!started_ && phase_ == Phase::kPlaying && travel != Travel::kPlane) {
        started_ = true;
        battle_.bag().startWith(startGun_);
        news_ = std::string(battle_.bag().data().name) + " with " + std::to_string(Inventory::kStartRounds) + " bullets is yours!";
        newsShown_ = 4.0f;
        cues_.push_back({Sound::kReloadIn, 0.9f, false, {}});
    }
    if (travel != lastTravel_) {
        if (travel == Travel::kGliding) {
            cues_.push_back({Sound::kParachute, 1.0f, false, {}});
        } else if (travel == Travel::kSwimming) {
            cues_.push_back({Sound::kStepWater, 1.0f, false, {}});
        } else if (travel == Travel::kAir && input.jump) {
            cues_.push_back({Sound::kJump, 0.6f, false, {}});
        } else if (travel == Travel::kGround && lastTravel_ != Travel::kSwimming && lastTravel_ != Travel::kDriving) {
            dip_ = 1.0f;
            cues_.push_back({Sound::kLand, 0.8f, false, {}});
        }
        lastTravel_ = travel;
    }
    // Falls from more than one floor hurt.
    if (const float landing = player_.takeLandingSpeed(); landing > 12.0f) {
        battle_.hurtPlayer((landing - 12.0f) * 9.0f, cues_);
    }
    const float healthBefore = bag.health();
    updateBattle(stepSeconds);
    if (bag.health() > healthBefore) {
        gain_ = bag.health() - healthBefore;
        sinceGain_ = 0.0f;
    }
    if (phase_ == Phase::kPlaying && battle_.shot()) {
        bots_.hear(player_.position(), 0);
    }
    applyHits();

    HeroMotion::Hands hands;
    hands.held = isLarge(bag.current())         ? HeroPose::Held::kRifle
                 : bag.current() == Slot::kSide ? HeroPose::Held::kPistol
                                                    : HeroPose::Held::kNothing;
    if (bombOn_) {
        hands.held = HeroPose::Held::kNothing;
    }
    hands.aiming = hands.held != HeroPose::Held::kNothing && !player_.sprinting() &&
                   (firing || aimOn_ || sinceShot_ < 0.7f || battle_.charge() > 0.0f);
    hands.gun = bag.gun();
    hands.melee = bag.gun(Slot::kMelee);
    hands.backGun = std::max(0, bag.backGun());
    hands.draw = battle_.charge();
    hands.pitch = pitch_;
    hands.reload = bag.reloadProgress();
    hands.reloadStyle = reloadStyle_;
    hands.sight = bag.sight();
    if (const Vehicle* vehicle = driving()) {
        hands.driving = vehicle->kind() == Vehicle::Kind::kBoat ? 3 : 1;
        hands.steer = vehicle->steer();
    }
    hands.rifleOnBack = bag.backGun() >= 0;
    hands.pack = bag.packLevel();
    hands.packDesign = packDesign_;
    hands.strafe = input.face;
    hands.lean = static_cast<float>(leanTo_);
    hands.picked = battle_.picked();
    hands.healing = !bag.healing() ? 0 : bag.healingWith() == Loot::kMedkit ? 1 : 2;
    hands.punch = battle_.punched();
    hands.shot = battle_.shot();
    hands.thrown = battle_.thrown();
    hands.hurt = battle_.sinceHurt() <= stepSeconds;
    hands.won = won_;
    hands.dead = eliminated_;
    if (knock_.on) {
        hands.low = true;
        hands.held = HeroPose::Held::kNothing;
        hands.aiming = false;
        hands.reload = 0.0f;
        hands.healing = 0;
    } else if (helps() >= 0) {
        hands.healing = 1;
    }
    hands.dance = player_.stance() == Stance::kStand ? dance_ : -1;
    hands.danced = danceTime_;
    pose_ = motion_.update(player_, hands, stepSeconds);

    if (motion_.steps() != stepsHeard_) {
        stepsHeard_ = motion_.steps();
        if (travel == Travel::kGround) {
            const Vec3 at = player_.position();
            const float ground = here().groundAt(at.x, at.z);
            const bool hard = at.y > ground + 0.03f;
            const float loud = player_.stance() == Stance::kStand ? 0.30f + 0.045f * player_.speed() : 0.16f;
            cues_.push_back({at.y < -0.02f ? Sound::kStepWater : hard ? Sound::kStepHard : Sound::kStepGrass,
                             loud, false, {}});
        }
    }
    if (phase_ == Phase::kPlaying && !finished()) {
        if (bag.health() <= 0.0f) {
            const Hit& last = battle_.lastHurt();
            const int by = endedBy_ == "the zone" ? -2 : battle_.lastHurtBy() > 0 && battle_.sinceHurt() < 0.35f ? battle_.lastHurtBy() : -1;
            const int flags = (last.head ? NetEvent::kHead : 0) | (last.grenade ? NetEvent::kGrenade : 0) | (last.vehicle ? NetEvent::kVehicle : 0);
            if (mayKnock(0)) {
                knockDown(0, by, last.gun, flags, true);
            } else {
                playerOut(by, last.gun, flags, true);
            }
        } else if (net_ != nullptr ? winner_ : bots_.teamsAlive(true) == 1) {
            finish(true);
        }
    }

    // Shows the name of a place when the player comes to it.
    placeShown_ = std::max(0.0f, placeShown_ - stepSeconds);
    if (player_.travel() != Travel::kPlane && player_.travel() != Travel::kFalling) {
        const Vec3 at = player_.position();
        std::string near;
        for (const Place& place : here().places()) {
            if (std::hypot(at.x - place.x, at.z - place.z) < place.radius * 1.15f) {
                near = place.name;
            }
        }
        if (near != placeName_) {
            placeName_ = near;
            placeShown_ = near.empty() || phase_ == Phase::kWaiting ? 0.0f : 3.2f;
        }
    }
    if (net_ != nullptr) {
        sendNet(stepSeconds);
    } else {
        battle_.takeDeeds();
        battle_.takeLootChanges();
    }
    updateCamera(stepSeconds);
}

// Steps of others nearby, and glass that somebody jumps through.
void Match::hearSteps() {
    const auto& list = bots_.list();
    botSteps_.resize(list.size(), 0);
    const Vec3 ear = seen().position();
    for (std::size_t i = 0; i < list.size(); ++i) {
        const Bot& bot = list[i];
        const Vec3 at = bot.body.position();
        const float far = length(at - ear);
        if (!bot.alive || !bot.there || far > 60.0f) {
            continue;
        }
        if (bot.body.travel() == Travel::kAir || at.y - here().groundAt(at.x, at.z) > 0.9f) {
            battle_.touchGlass(here(), at + Vec3{0.0f, 1.0f, 0.0f}, 0.42f, bot.body.velocity(), cues_);
        }
        const int steps = bot.motion.steps();
        if (steps != botSteps_[i] && far < 32.0f && bot.body.travel() == Travel::kGround && bot.body.stance() == Stance::kStand && static_cast<int>(i) + 1 != watched_) {
            const bool hard = at.y > here().groundAt(at.x, at.z) + 0.03f;
            cues_.push_back({at.y < -0.02f ? Sound::kStepWater : hard ? Sound::kStepHard : Sound::kStepGrass, 0.25f + 0.06f * bot.body.speed(), true, at, 9.0f});
        }
        botSteps_[i] = steps;
    }
    if (!eliminated_ && player_.travel() != Travel::kPlane && player_.travel() != Travel::kDriving) {
        battle_.touchGlass(here(), player_.position() + Vec3{0.0f, 1.0f, 0.0f}, 0.42f, player_.velocity(), cues_);
    }
}

void Match::updateBattle(float stepSeconds) {
    const Inventory& bag = battle_.bag();
    BattleInput input;
    const bool alive = !eliminated_ && !knock_.on;
    input.fire = alive && (controls_.held(MatchButton::kFire) || controls_.held(MatchButton::kFireLeft));
    input.fireNew = alive && (controls_.pressed(MatchButton::kFire) || controls_.pressed(MatchButton::kFireLeft));
    // A tap can start and end within one frame.
    input.fire = input.fire || input.fireNew;
    input.aiming = aimOn_;
    input.scoped = scoped();
    input.reload = controls_.pressed(MatchButton::kReload);
    input.heal = controls_.pressed(MatchButton::kMedkit);
    // The grenade button takes one into the hand or puts it back. Then fire throws it: a short touch drops it
    // near, a long one throws it far.
    if (alive && controls_.pressed(MatchButton::kGrenade)) {
        bombOn_ = !bombOn_ && bag.grenades() > 0;
        bombPower_ = 0.0f;
        throwing_ = false;
        cues_.push_back({Sound::kSwitch, 0.7f, false, {}});
    }
    if (!alive || bag.grenades() == 0 || !armsFree()) {
        bombOn_ = throwing_ = false;
    }
    if (bombOn_) {
        constexpr float kFullThrow = 1.15f;  // seconds until it goes as far as possible
        const bool holding = input.fire;
        bombPower_ = holding && throwing_ ? std::min(1.0f, bombPower_ + stepSeconds / kFullThrow) : holding ? 0.10f : bombPower_;
        input.holdGrenade = holding;
        input.throwGrenade = throwing_ && !holding;
        input.throwPower = bombPower_;
        throwing_ = holding;
        input.fire = input.fireNew = input.reload = false;
    }
    constexpr MatchButton kSlots[] = {MatchButton::kRifle, MatchButton::kRifle2, MatchButton::kPistol, MatchButton::kFists};
    for (int i = 0; i < static_cast<int>(kSlotCount); ++i) {
        if (controls_.pressed(kSlots[i])) {
            // Touching the weapon in the hands reloads it.
            if (static_cast<int>(bag.current()) == i) {
                input.reload = true;
            } else {
                input.select = i;
            }
            bombOn_ = throwing_ = false;
        }
    }
    for (int i = 0; i < static_cast<int>(Battle::kMostNearby); ++i) {
        if (controls_.pressed(static_cast<MatchButton>(static_cast<int>(MatchButton::kPick0) + i))) {
            input.pick = i;
        }
    }
    input.handsFree = armsFree() && alive;
    input.smartPick = smartPick_ && alive && phase_ == Phase::kPlaying;
    input.feet = player_.position();
    const float shoulder = player_.stance() == Stance::kStand    ? 1.42f
                           : player_.stance() == Stance::kCrouch ? 1.00f
                                                                 : 0.38f;
    const Vec3 side{std::cos(yaw_), 0.0f, std::sin(yaw_)};
    input.chest = input.feet + Vec3{0.0f, shoulder, 0.0f} + side * (lean_ * 0.32f);
    HeroPose pose = pose_;
    pose.aimPitch = pitch_;
    input.look = lookDirection(yaw_, pitch_);
    if (pose.held == HeroPose::Held::kNothing) {
        input.muzzle = input.chest + input.look * 0.6f;
    } else {
        input.muzzle = Hero::muzzle(Mat4::translation(input.feet) * facing(yaw_), pose);
    }
    if (scoped()) {
        // The end of the barrel as the shooter sees it: right below a sight, and out of the picture of a scope.
        const Vec3 right{std::cos(yaw_), 0.0f, std::sin(yaw_)};
        input.muzzle = lens_.eye + input.look * (0.35f + GearModels::muzzleOf(battle_.bag().gun()).z) - cross(right, input.look) * (sightZoom() > 1.5f ? 0.20f : 0.10f);
    }
    // Through a scope the bullet goes where its middle points.
    input.eye = scoped() ? lens_.eye : camera_.eye;
    input.reach = scoped() ? 0.0f : cameraReach_;
    input.speed = player_.speed();
    input.steady = player_.stance() == Stance::kStand ? 1.0f : player_.stance() == Stance::kCrouch ? 0.72f : 0.50f;
    battle_.update(here(), input, stepSeconds, cues_);
    const float full = std::min(1.0f, static_cast<float>(bag.used()) / static_cast<float>(std::max(1, bag.space())));
    bagPulse_ = battle_.picked() ? 1.0f : std::max(0.0f, bagPulse_ - stepSeconds * 1.8f);
    bagShown_ += (full - bagShown_) * (1.0f - std::exp(-stepSeconds * 7.0f));
    shake_ = std::max(shake_ * std::exp(-stepSeconds * 4.2f), battle_.shake());
    hearSteps();

    sinceShot_ = battle_.shot() || battle_.punched() || battle_.thrown() ? 0.0f : sinceShot_ + stepSeconds;
    pitch_ = std::clamp(pitch_ + battle_.kickUp(), -1.25f, 0.95f);
    // After the last shot the view comes back most of the way, quickly.
    const Gun& held = battle_.bag().data();
    climbed_ = std::min(climbed_ + battle_.kickUp() * 0.65f, 0.16f);
    if (sinceShot_ > std::min(0.12f, held.secondsPerShot * 1.3f)) {
        const float back = climbed_ * (1.0f - std::exp(-stepSeconds * 9.0f));
        pitch_ = std::clamp(pitch_ - back, -1.25f, 0.95f);
        climbed_ -= back;
    }
    jolt_ *= std::exp(-stepSeconds * 13.0f);
    if (battle_.shot()) {
        jolt_ = held.section == Section::kSG ? 1.0f : held.section == Section::kSR ? 0.9f : held.section == Section::kDMR ? 0.45f : held.section == Section::kSMG ? 0.10f : 0.16f;
    }
    yaw_ = std::remainder(yaw_ + battle_.kickSide(), 2.0f * kPi);
}

// While shooting or aiming, the view goes a small part of the way to an enemy who is already near the middle.
// It never goes all the way: the player still has to aim.
void Match::helpAim(float stepSeconds) {
    const bool works = aimHelp_ > 0 && !eliminated_ && armsFree() && !bombOn_ && battle_.bag().current() != Slot::kMelee &&
                       (aimOn_ || controls_.held(MatchButton::kFire) || controls_.held(MatchButton::kFireLeft));
    if (!works) {
        helpYaw_ = helpPitch_ = 0.0f;  // the view stays where it is
        return;
    }
    const float share = aimHelp_ > 1 ? 0.20f : 0.10f;
    // Where the player alone would look.
    const float yaw = yaw_ - helpYaw_;
    const float pitch = pitch_ - helpPitch_;
    const float reach = std::min(battle_.bag().data().range, 160.0f);
    float best = 0.11f / std::max(1.0f, sightZoom() * 0.7f);  // about six degrees around the middle
    float toYaw = 0.0f, toPitch = 0.0f;
    for (const Bot& bot : bots_.list()) {
        if (!bot.alive || !bot.there || bot.team == 0) {
            continue;
        }
        const Vec3 chest = bot.chest() - Vec3{0.0f, 0.12f, 0.0f};
        const Vec3 way = chest - (scoped() ? lens_ : camera_).eye;
        const float far = length(way);
        if (far > reach || far < 1.0f) {
            continue;
        }
        const float sideways = std::remainder(std::atan2(way.x, -way.z) - yaw, 2.0f * kPi);
        const float up = std::asin(std::clamp(way.y / far, -1.0f, 1.0f)) - pitch;
        const float off = std::hypot(sideways * std::cos(pitch), up);
        // Nobody is felt through a wall.
        if (off < best && here().clearPath(player_.position() + Vec3{0.0f, 1.4f, 0.0f}, chest, 0.02f) >= 0.98f) {
            best = off;
            toYaw = sideways * share;
            toPitch = up * share;
        }
    }
    const float ease = 1.0f - std::exp(-stepSeconds * 10.0f);
    const float turnBy = (toYaw - helpYaw_) * ease;
    const float liftBy = (toPitch - helpPitch_) * ease;
    helpYaw_ += turnBy;
    helpPitch_ += liftBy;
    yaw_ = std::remainder(yaw_ + turnBy, 2.0f * kPi);
    pitch_ = std::clamp(pitch_ + liftBy, -1.25f, 0.95f);
}

void Match::updateCamera(float stepSeconds) {
    if (watching()) {
        updateWatchCamera(stepSeconds);
        return;
    }
    // Close behind and above the shoulders: the hero stands low in the picture, and the way
    // ahead is free.
    float reach = 2.15f;
    float height = 1.93f;
    float shoulder = 0.34f;
    switch (player_.travel()) {
        case Travel::kPlane: reach = 38.0f; height = 7.0f; shoulder = 0.0f; break;
        case Travel::kFalling: reach = 6.0f; height = 1.1f; shoulder = 0.0f; break;
        case Travel::kGliding: reach = 5.2f; height = 1.9f; shoulder = 0.0f; break;
        case Travel::kSwimming: reach = 3.0f; height = 1.70f; break;
        case Travel::kDriving:
            reach = onBoat() ? 5.4f : 6.9f;
            height = onBoat() ? 2.75f : 1.75f;
            shoulder = 0.0f;
            break;
        default:
            if (player_.stance() == Stance::kCrouch) {
                height = 1.42f;
                reach = 2.05f;
            } else if (player_.stance() == Stance::kProne) {
                height = 0.86f;
                reach = 2.5f;
            }
            break;
    }
    const float ease = cameraNew_ ? 1.0f : 1.0f - std::exp(-stepSeconds * 9.0f);
    aim_ += ((aimOn_ ? 1.0f : 0.0f) - aim_) * (cameraNew_ ? 1.0f : 1.0f - std::exp(-stepSeconds * 14.0f));
    // With a backpack on, the camera needs to go further to the side.
    const bool loadedBack = battle_.bag().packLevel() > 0;
    reach += ((loadedBack ? 1.95f : 1.65f) - reach) * aim_;
    shoulder += (loadedBack ? 0.30f : 0.20f) * aim_;
    height -= 0.16f * aim_;
    shoulder += 0.55f * lean_;
    if (dance_ >= 0) {
        // Further away and low, so the whole dancer and the light are seen.
        reach = 3.7f;
        height = 1.28f;
        shoulder = 0.0f;
    }
    if (eliminated_) {
        height = 1.1f;
        reach = 5.5f;
    } else if (knock_.on) {
        height = 1.25f;
        reach = 3.3f;
        shoulder = 0.0f;
    }
    if (dance_ < 0 && !eliminated_ && player_.travel() != Travel::kPlane) {
        reach *= viewFar_;  // from the settings
    }
    pivotHeight_ += (height - pivotHeight_) * ease;
    // A wider view makes speed feel faster.
    const float speed = player_.speed();
    const float wide = player_.travel() == Travel::kDriving                               ? 58.0f + 0.45f * std::min(speed, 28.0f)
                       : player_.travel() == Travel::kFalling || player_.sliding() > 0.0f ? 64.0f
                       : player_.sprinting()                                              ? 63.0f
                                                                                          : viewWide_;
    const bool through = scoped();
    const float zoomed = through ? sightZoom() > 1.5f ? 56.0f : 44.0f
                         : isLarge(battle_.bag().current()) ? 32.0f
                                                                     : 40.0f;
    camera_.verticalDegrees += (wide + (zoomed - wide) * aim_ + 3.2f * jolt_ - camera_.verticalDegrees) *
                               (aimOn_ ? ease : ease * 0.6f);

    // Behind a vehicle the camera turns by itself when no finger moves it.
    if (const Vehicle* vehicle = driving(); vehicle != nullptr && sinceLook_ > 0.7f && std::fabs(vehicle->speed()) > 2.0f) {
        const float follow = 1.0f - std::exp(-stepSeconds * 3.2f);
        const float to = vehicle->speed() > 0.0f ? vehicle->heading() : vehicle->heading() + kPi;
        yaw_ = std::remainder(yaw_ + std::remainder(to - yaw_, 2.0f * kPi) * follow, 2.0f * kPi);
        pitch_ += (-0.13f - pitch_) * follow;
    }

    // The camera walks around to see the face of the dancer, until a finger takes it.
    if (dance_ >= 0 && !danceLook_ && danceTime_ < 1.6f) {
        const float follow = 1.0f - std::exp(-stepSeconds * 4.5f);
        yaw_ = std::remainder(yaw_ + std::remainder(player_.heading() + kPi - 0.30f - yaw_, 2.0f * kPi) * follow, 2.0f * kPi);
        pitch_ += (-0.06f - pitch_) * follow;
    }

    const Vec3 look = lookDirection(yaw_, pitch_);
    const Vec3 side{std::cos(yaw_), 0.0f, std::sin(yaw_)};
    const Vec3 feet = onFeet() ? Vec3{player_.position().x, shownY_, player_.position().z} : player_.position();
    if (through) {
        // The eye is at the scope.
        const float eye = player_.stance() == Stance::kStand ? 1.60f : player_.stance() == Stance::kCrouch ? 1.12f : 0.46f;
        const Vec3 middle = feet + Vec3{0.0f, eye, 0.0f};
        const Vec3 wanted = middle + side * (0.10f + lean_ * 0.36f);
        lens_.eye = mix(middle, wanted, here().clearPath(middle, wanted, 0.12f));
        lens_.target = lens_.eye + look * 10.0f;
        // x4 is exactly four times as large as the view without aiming.
        const float to = 2.0f * std::atan(std::tan(29.0f * kPi / 180.0f) * lensRadius() / 450.0f / sightZoom()) * 180.0f / kPi;
        lens_.verticalDegrees = lensOpen_ <= 0.0f ? to : lens_.verticalDegrees + (to - lens_.verticalDegrees) * (1.0f - std::exp(-stepSeconds * 18.0f));
    }
    const bool leaves = !through && lensOpen_ > 0.0f;
    lensOpen_ = through ? std::min(1.0f, lensOpen_ + stepSeconds * 6.0f) : 0.0f;
    const float turnedX = std::remainder(yaw_ - lensYaw_, 2.0f * kPi) / std::max(0.004f, stepSeconds);
    const float turnedY = (pitch_ - lensPitch_) / std::max(0.004f, stepSeconds);
    lensYaw_ = yaw_;
    lensPitch_ = pitch_;
    const float strong = 22.0f * std::sqrt(sightZoom());
    const float follow = 1.0f - std::exp(-stepSeconds * 10.0f);
    lensSwing_.x += (std::clamp(-turnedX * strong, -24.0f, 24.0f) - lensSwing_.x) * follow;
    lensSwing_.y += (std::clamp(turnedY * strong, -24.0f, 24.0f) - lensSwing_.y) * follow;

    // The body starts and stops a little before the camera does. Only landing moves it down: running
    // stays calm.
    const bool walks = onFeet();
    const Vec3 behind = walks ? Vec3{player_.velocity().x, 0.0f, player_.velocity().z} * (-0.030f * (1.0f - aim_)) : Vec3{};
    lag_ = lag_ + (behind - lag_) * (1.0f - std::exp(-stepSeconds * 5.0f));
    dip_ *= std::exp(-stepSeconds * 7.5f);
    Vec3 pivot = feet + Vec3{0.0f, pivotHeight_ - 0.11f * dip_, 0.0f};
    constexpr float kBall = 0.20f;
    const bool nearThings = player_.travel() != Travel::kPlane;
    if (walks) {
        // Low rooms.
        const float ceiling = here().ceilingAt(feet.x, feet.z, 0.25f, feet.y + 1.2f);
        pivot.y = std::min(pivot.y, std::max(feet.y + 0.6f, ceiling - kBall - 0.03f));
        const Vec3 later = pivot + lag_;
        pivot = mix(pivot, later, here().clearPath(pivot, later, kBall));
    }
    // First to the shoulder, then back. Walls stop both, so the camera never sees through one.
    Vec3 over = pivot + side * shoulder;
    if (nearThings && shoulder != 0.0f) {
        over = mix(pivot, over, here().clearPath(pivot, over, kBall));
    }
    const Vec3 wanted = over - look * reach;
    const float free = nearThings ? reach * here().clearPath(over, wanted, kBall) : reach;
    // Coming closer is instant, moving away is soft.
    cameraReach_ = cameraNew_ || free < cameraReach_
                       ? free
                       : cameraReach_ + (free - cameraReach_) * (1.0f - std::exp(-stepSeconds * 6.0f));
    camera_.eye = over - look * cameraReach_;
    camera_.eye.y = std::max(camera_.eye.y, 0.45f);  // stays above the sea
    if (through) {
        // Aiming is seen with the eyes of the hero, behind the sight.
        cameraReach_ = 0.3f;
        camera_.eye = lens_.eye;
    } else if (leaves) {
        cameraReach_ = std::min(free, 1.2f);
        camera_.eye = over - look * cameraReach_;
    }
    camera_.target = camera_.eye + look * 10.0f;
    if (shake_ > 0.01f) {
        // The ground trembles after an explosion.
        const float t = played_ + static_cast<float>(stepsHeard_);
        const float s = shake_ * shake_;
        camera_.target = camera_.target + side * (s * 0.55f * std::sin(t * 61.0f)) + Vec3{0.0f, s * 0.65f * std::sin(t * 73.0f + 1.0f), 0.0f};
    }
    cameraNew_ = false;
}

// The weapon in front of the eye while it aims through a sight.
void Match::drawOwnGun(SceneRenderer& renderer, const MatchModels& models) const {
    const int id = battle_.bag().gun();
    const GearModels& gear = models.battle.gear;
    const bool open = sightZoom() < 1.5f;
    const Vec3 look = normalize(camera_.target - camera_.eye);
    const Vec3 right = normalize(cross(look, {0.0f, 1.0f, 0.0f}), {1.0f, 0.0f, 0.0f});
    const Vec3 up = cross(right, look);
    // Everything is three times as large and three times as far away. That looks the same, and nothing is cut
    // off right before the eye.
    constexpr float kLarge = 3.0f;
    Mat4 place = Mat4::identity();
    const Vec3 columns[] = {right * -kLarge, up * kLarge, look * kLarge, camera_.eye};
    for (std::size_t c = 0; c < 4; ++c) {
        place.m[c * 4] = columns[c].x;
        place.m[c * 4 + 1] = columns[c].y;
        place.m[c * 4 + 2] = columns[c].z;
    }
    const float rise = 1.0f - lensOpen_;
    // The machine gun has a high front sight, so the open sight stands higher on it.
    const float lift = id == 6 ? 0.036f : 0.0f;
    const float breath = std::sin(pose_.breath * 1.3f) * 0.0006f;
    const float busy = battle_.bag().reloading() ? 0.075f : 0.0f;
    const Vec3 sight{-lensSwing_.x * 0.00012f, -lensSwing_.y * 0.00012f - rise * rise * 0.10f - busy + breath, (open ? 0.235f : 0.20f) - pose_.kick * 0.030f};
    place = place * Mat4::translation(sight) * Mat4::rotationX(-pose_.kick * 0.020f) *
            Mat4::translation({0.0f, open ? -0.158f - lift : -0.112f - lensRadius() * 0.00030f, 0.0f});
    const Finish* finish = skins_.guns[static_cast<std::size_t>(id)];
    // Always in front of the world, also close to a wall.
    glDepthRangef(0.0f, 0.05f);
    renderer.finish(GearModels::paintOf(id, finish));
    if (GearModels::fromFile(id, finish)) {
        // Its own sight would stand in the way of the eye.
        gear.drawFile(renderer, finish, place, battle_.bag().reloading() ? nullptr : &place, nullptr, false, 0, 0.6f, pose_.kick);
    } else if (const Gun& gun = gunOf(id); gun.magazine > 0 && gun.ammo != Ammo::kNone) {
        renderer.mesh(gear.gunBody(id, finish), place);
        if (!battle_.bag().reloading()) {
            renderer.mesh(gear.gunMagazine(id, finish), place);
        }
    } else {
        renderer.mesh(gear.gun(id, finish), place);
    }
    renderer.finish(nullptr);
    if (open) {
        renderer.mesh(gear[Gear::kHolo], place * Mat4::translation({0.0f, lift, 0.0f}));
    }
    glDepthRangef(0.0f, 1.0f);
}

void Match::draw(SceneRenderer& renderer, const MatchModels& models, const Hero& hero,
                 float aspect, float seconds, std::size_t sky, GLuint skyTexture, bool lens) const {
    throughLens_ = lens;
    Environment environment = props::environmentFor(sky);
    environment.fogStart = 120.0f;
    environment.fogEnd = 1100.0f * std::max(1.0f, here().scale() * 0.85f);
    renderer.begin(drawnFrom(), environment, aspect, seconds);

    const WorldView& view = phase_ == Phase::kWaiting ? models.waiting : models.world;
    view.hideBehindWalls(renderer, drawnFrom().eye);

    const Vec3 at = player_.position();
    const bool flying = player_.travel() == Travel::kPlane;
    const auto drawPlayer = [&] {
        if (flying) {
            const Mat4 ship = Mat4::translation(at) * facing(player_.heading());
            models.ship.draw(renderer, ship, seconds);
            hero.draw(renderer, SkyShip::deck(ship, seconds), pose_, &models.battle.gear, &skins_, true);
        } else if (((cameraReach_ > 0.75f && !lens) || renderer.drawingShadows()) && !(eliminated_ && sinceFinished_ > MagicModels::kBodySeconds)) {
            hero.draw(renderer, playerPlace(), pose_, &models.battle.gear, &skins_, true);
        }
        drawSword(renderer, models, player_, 0, seconds, false);
    };
    const auto drawHouse = [&] {
        for (const Landmark& mark : here().models()) {
            const float far = length(mark.place - drawnFrom().eye) / zoom();
            if (!models.haunted.empty() && renderer.sees(mark.place + Vec3{0.0f, 28.0f, 0.0f}, mark.radius) && !(renderer.drawingShadows() && far > 190.0f)) {
                constexpr float kFine[] = {14.0f, 25.0f, 42.0f};
                const float size = models.haunted.model().height / 1.78f * mark.scale;  // the loader makes everything as high as a hero
                models.haunted.draw(renderer, Mat4::translation(mark.place) * Mat4::rotationY(mark.turn) * Mat4::scaling({size, size, size}), character::Action::kIdle,
                                    character::Action::kIdle, 1.0f, seconds, renderer.drawingShadows() || far > kFine[renderer.quality()] ? 1 : 0);
            }
        }
    };
    const auto drawOthers = [&] {
        drawFighters(renderer, models, seconds);
        drawAirdrops(renderer, models, true);
        if (const Flight& flight = player_.flight(); phase_ == Phase::kPlaying && !flying && flight.length > 0.0f && flight.done < flight.length && !renderer.drawingShadows()) {
            const Vec3 ship = flight.position();
            if (const float far = length(ship - drawnFrom().eye); far < 900.0f && renderer.sees(ship, 24.0f)) {
                models.ship.draw(renderer, Mat4::translation(ship) * facing(std::atan2(flight.direction.x, -flight.direction.z)), seconds, far < 60.0f ? 0 : far < 250.0f ? 1 : 2);
            }
        }
        for (const Vehicle& vehicle : vehicles_) {
            const float far = length(vehicle.position() - drawnFrom().eye) / zoom();
            if (far < 260.0f && !(renderer.drawingShadows() && far > 60.0f) && renderer.seesThing(vehicle.position() + Vec3{0.0f, 0.9f, 0.0f}, vehicle.kind() == Vehicle::Kind::kBoat ? 5.0f : 2.6f)) {
                // Only the own vehicle carries the finish of the player.
                const Finish* finish = &vehicle == driving() && vehicle.kind() != Vehicle::Kind::kBoat ? skins_.rides[0] : nullptr;
                models.vehicles.draw(renderer, vehicle, finish, far);
            }
        }
        const float doorsSeen = (renderer.drawingShadows() ? 24.0f : renderer.quality() == 0 ? 55.0f : 95.0f) * zoom();
        for (std::size_t i = 0; i < doorTurn_.size(); ++i) {
            const Door& door = here().doors()[i];
            if (length(door.hinge - drawnFrom().eye) < doorsSeen && renderer.sees(door.hinge + Vec3{0.0f, 1.2f, 0.0f}, 2.6f) && renderer.seesThing(door.hinge + Vec3{0.0f, 1.2f, 0.0f}, 2.2f)) {
                models.doors.draw(renderer, door, here().doorState(i), doorTurn_[i]);
            }
        }
        if (phase_ == Phase::kWaiting) {
            // The ship that will take everybody waits in the air.
            models.ship.draw(renderer, waitingShip(), seconds);
        }
        drawFarewells(renderer, models, false);
    };
    // Shadows cover what is near in front of the camera. High up they cover much more.
    const float high = std::max(0.0f, seen().heightOverGround(here()));
    // In steps, so that kept shadows can be used for a while.
    const float radius = high < 3.0f ? 26.0f : std::min(170.0f, 26.0f * std::pow(1.3f, std::ceil(std::log(1.0f + high * 0.042f) / std::log(1.3f))));
    const Vec3 ahead{std::sin(yaw_), 0.0f, -std::cos(yaw_)};
    const Vec3 center = seen().position() + ahead * (radius * 0.62f) + Vec3{0.0f, -high * 0.8f, 0.0f};
    if (lens) {
        renderer.keepShadows();  // those of the picture before
    } else {
        renderer.shadows(center, radius, view.version(), [&] {
            drawHouse();
            view.draw(renderer, renderer.shadowFocus(), 1.0f);
        }, [&] {
            drawPlayer();
            drawOthers();
            battle_.draw(renderer, models.battle, drawnFrom().eye, seconds, packDesign_);
        });
    }
    renderer.startPicture();
    if (!lens && scoped() && !eliminated_) {
        drawOwnGun(renderer, models);
    }
    drawPlayer();
    drawOthers();
    battle_.draw(renderer, models.battle, drawnFrom().eye, seconds, packDesign_);
    battle_.drawFlying(renderer, models.battle, at + Vec3{0.0f, 1.1f, 0.0f}, packDesign_);
    view.draw(renderer, drawnFrom().eye, zoom());
    drawHouse();  // after its rooms, which hide most of it from the inside
    if (high < 30.0f) {
        constexpr float kGrassRange[] = {0.0f, 26.0f, 42.0f};
        if (renderer.quality() > 0) {
            renderer.grass(view.ground(), kGrassRange[renderer.quality()]);
        }
    }
    renderer.water(0.0f, &view.ground());
    renderer.sky(skyTexture);
    drawShotLights(renderer);
    drawPetals(renderer);
    if (renderer.quality() == 0) {
        // Without real shadows, vehicles need a dark spot too.
        for (const Vehicle& vehicle : vehicles_) {
            if (vehicle.kind() != Vehicle::Kind::kBoat && vehicle.onGround() && length(vehicle.position() - drawnFrom().eye) < 70.0f) {
                renderer.groundShadow(vehicle.position() + Vec3{0.0f, 0.05f, 0.0f}, vehicle.data().halfLength * 0.85f,
                                      here().groundNormalAt(vehicle.position().x, vehicle.position().z));
            }
        }
    }
    if (player_.travel() == Travel::kGround || player_.travel() == Travel::kAir) {
        const float floor = here().floorAt(at.x, at.z, 0.2f, at.y + 0.3f);
        const float spot = player_.stance() == Stance::kProne ? 0.85f : 0.52f;
        // On open ground the spot leans with the slope.
        const bool open = floor - here().groundAt(at.x, at.z) < 0.02f;
        const Vec3 normal = open ? here().groundNormalAt(at.x, at.z) : Vec3{0.0f, 1.0f, 0.0f};
        renderer.groundShadow({at.x, floor + 0.04f, at.z}, spot, normal);
    }
    view.drawGlass(renderer, drawnFrom().eye, battle_.brokenGlass());
    if (phase_ == Phase::kPlaying) {
        drawAirdrops(renderer, models, false);
        drawZone(renderer, models, seconds);
        drawTargets(renderer);
        drawFarewells(renderer, models, true);
    }
    drawDances(renderer);
    if (flying) {
        models.ship.drawMagic(renderer, Mat4::translation(at) * facing(player_.heading()), seconds);
    } else if (phase_ == Phase::kWaiting) {
        models.ship.drawMagic(renderer, waitingShip(), seconds);
    } else if (const Flight& flight = player_.flight(); flight.length > 0.0f && flight.done < flight.length && length(flight.position() - drawnFrom().eye) < 700.0f) {
        // Everybody who jumped sees it sail on.
        models.ship.drawMagic(renderer, Mat4::translation(flight.position()) * facing(std::atan2(flight.direction.x, -flight.direction.z)), seconds);
    }
    drawSword(renderer, models, player_, 0, seconds, true);
    for (const Bot& bot : bots_.list()) {
        if (bot.alive && bot.there && bot.body.travel() == Travel::kGliding && length(bot.body.position() - drawnFrom().eye) < 120.0f) {
            drawSword(renderer, models, bot.body, bot.look + 1, seconds + bot.skill * 9.0f, true);
        }
    }
    // After the windows, so smoke covers them.
    battle_.drawFire(renderer);
    drawComet(renderer, player_, dropStyle_, seconds);
    for (const Bot& bot : bots_.list()) {
        if (bot.alive && bot.there) {
            drawComet(renderer, bot.body, bot.dropStyle, seconds + bot.skill * 9.0f);
        }
    }
    drawMotes(renderer);
    renderer.drawSparks();
    battle_.drawEffects(renderer, models.battle, drawnFrom().eye, seconds);
    throughLens_ = false;
}

// A weapon with a skin of a high quality shoots light in the colors of the skin. The kick of the
// weapon fades by itself, so it is also the age of the light.
// Petals sail down around the camera below flowering trees. Everything follows from the time.
void Match::drawPetals(SceneRenderer& renderer) const {
    const Vec3 middle = drawnFrom().eye + normalize(drawnFrom().target - drawnFrom().eye) * 6.0f;
    const Vec3 lying = here().petalsAt(middle.x, middle.z);
    const float amount = std::min(1.0f, lying.x + lying.y);
    if (amount < 0.05f || renderer.quality() == 0) {
        return;
    }
    const float ground = here().groundAt(middle.x, middle.z);
    const int count = static_cast<int>(amount * (renderer.quality() == 1 ? 26.0f : 48.0f));
    const auto own = [](int i, float k) {
        const float v = std::sin(static_cast<float>(i) * 12.9898f + k * 78.233f) * 43758.547f;
        return v - std::floor(v);
    };
    constexpr float kRoom = 16.0f;
    for (int i = 0; i < count; ++i) {
        const float t = renderer.seconds();
        const float fall = t * (0.09f + 0.05f * own(i, 1.0f)) + own(i, 2.0f);
        const float down = fall - std::floor(fall);
        // Their places repeat every few meters, so they stay where they are while the camera moves.
        const auto wrap = [](float at, float around) { return around + std::remainder(at - around, kRoom); };
        Spark s;
        s.at.x = wrap(own(i, 3.0f) * kRoom + t * 0.35f + 0.5f * std::sin(t * 0.9f + static_cast<float>(i)), middle.x);
        s.at.z = wrap(own(i, 4.0f) * kRoom + 0.5f * std::cos(t * 0.7f + static_cast<float>(i) * 1.7f), middle.z);
        s.at.y = ground + 6.0f * (1.0f - down);
        s.color = own(i, 5.0f) * amount < lying.x ? Vec3{0.62f, 0.48f, 1.0f} : Vec3{1.0f, 0.56f, 0.78f};
        s.shape = static_cast<float>(Spark::Shape::kPetal);
        s.size = 0.11f + 0.06f * own(i, 6.0f);
        s.turn = t * (own(i, 7.0f) - 0.5f) * 5.0f + static_cast<float>(i);
        s.light = 0.85f * std::min(1.0f, std::sin(down * 3.14159f) * 4.0f);
        renderer.spark(s);
    }
}

void Match::drawShotLights(SceneRenderer& renderer) const {
    const Finish* finish = pose_.held == HeroPose::Held::kNothing ? nullptr : skins_.guns[static_cast<std::size_t>(pose_.gun)];
    if (finish == nullptr || finish->quality < Quality::kEpic || pose_.kick < 0.04f || cameraReach_ <= 0.75f) {
        return;
    }
    const float left = pose_.kick;
    const Vec3 light = finish->light.toVec3();
    const Mat4 place = playerPlace();
    const Vec3 muzzle = Hero::muzzle(place, pose_);
    const float yaw = player_.heading();
    const Vec3 way{std::sin(yaw) * std::cos(pose_.aimPitch), std::sin(pose_.aimPitch), -std::cos(yaw) * std::cos(pose_.aimPitch)};
    Spark flash;
    flash.at = muzzle + way * 0.08f;
    flash.color = light;
    flash.shape = static_cast<float>(Spark::Shape::kEmber);
    flash.size = 0.55f + 0.35f * left;
    flash.light = left;
    flash.turn = left * 3.0f;
    renderer.spark(flash);
    const int count = 8 + 5 * static_cast<int>(finish->quality);
    for (int i = 0; i < count; ++i) {
        const float a = static_cast<float>(i) * 2.399963f;
        const float far = (1.0f - left) * (0.35f + 0.25f * static_cast<float>(i % 4));
        Spark s;
        s.at = muzzle + way * (0.1f + far * 1.6f) + Vec3{std::sin(a), std::cos(a), std::sin(a * 1.7f)} * (far * 0.42f);
        s.color = i % 3 == 0 ? Vec3{1.0f, 1.0f, 1.0f} : light;
        s.shape = static_cast<float>(Spark::Shape::kStreak);
        s.size = 0.12f + 0.06f * static_cast<float>(i % 3);
        s.turn = renderer.turnOf(way * 1.6f + Vec3{std::sin(a), std::cos(a), std::sin(a * 1.7f)} * 0.42f);
        s.light = left;
        renderer.spark(s);
        // The way of the bullet.
        Spark trail = s;
        trail.at = muzzle + way * (1.2f + 1.9f * static_cast<float>(i));
        trail.shape = static_cast<float>(Spark::Shape::kEmber);
        trail.size = 0.10f;
        trail.light = left * left * 0.8f;
        renderer.spark(trail);
    }
}

void Match::drawFighters(SceneRenderer& renderer, const MatchModels& models, float seconds) const {
    // The nearest ones in full detail. A crowd gets fewer shadows, so that the picture stays smooth.
    constexpr float kFine[] = {13.0f, 24.0f, 34.0f};
    constexpr std::size_t kMostFine[] = {2, 5, 7};
    const auto quality = static_cast<std::size_t>(renderer.quality());
    static thread_local std::vector<float> around;
    around.clear();
    int crowd = 0;
    for (const Bot& bot : bots_.list()) {
        if (!bot.there || !(bot.alive || bot.sinceDown < MagicModels::kBodySeconds)) {
            continue;
        }
        const float far = length(bot.body.position() - drawnFrom().eye) / zoom();
        crowd += far < 45.0f ? 1 : 0;
        if (far < kFine[quality] && renderer.seesThing(bot.body.position() + Vec3{0.0f, 1.0f, 0.0f}, 1.5f)) {
            around.push_back(far);
        }
    }
    float fineTo = kFine[quality];
    if (around.size() > kMostFine[quality]) {
        std::nth_element(around.begin(), around.begin() + static_cast<std::ptrdiff_t>(kMostFine[quality]), around.end());
        fineTo = around[kMostFine[quality]];
    }
    const float shadowTo = crowd > 9 ? 24.0f : 42.0f;
    for (const Bot& bot : bots_.list()) {
        const Travel travel = bot.body.travel();
        if (!bot.there || travel == Travel::kPlane) {
            continue;
        }
        const Vec3 at = bot.body.position();
        const float far = length(at - drawnFrom().eye) / zoom();
        if (far > 330.0f || (renderer.drawingShadows() && far > shadowTo) ||
            !renderer.seesThing(at + Vec3{0.0f, 1.0f, 0.0f}, travel == Travel::kGliding ? 9.0f : 1.5f)) {
            continue;
        }
        Mat4 place = Mat4::translation(at + Vec3{0.0f, travel == Travel::kDriving ? 0.80f : 0.0f, 0.0f}) * facing(bot.body.heading());
        if (travel == Travel::kDriving) {
            // On the back of a turtle everybody goes up and down with its steps.
            for (const Vehicle& vehicle : vehicles_) {
                if (length(vehicle.position() + Vec3{0.0f, vehicle.data().seat.y - 0.8f, 0.0f} - at) < 1.2f && vehicle.kind() == Vehicle::Kind::kTurtle) {
                    place = vehicle.matrix() * vehicle.sway() * Mat4::translation(vehicle.data().seat);
                    break;
                }
            }
        }
        if (!bot.alive) {
            if (bot.sinceDown > MagicModels::kBodySeconds) {
                continue;  // only the box is still there
            }
            place = place * MagicModels::leaving(bot.sinceDown);
        }
        const bool close = far < (renderer.drawingShadows() ? std::min(5.0f, fineTo) : fineTo);
        const std::size_t look = bot.look % MatchModels::kLooks;
        (close ? models.fighters : models.farFighters)[look].draw(renderer, place, bot.pose,
                                                                  far < (renderer.drawingShadows() ? 30.0f : 90.0f) ? &models.battle.gear : nullptr);
        drawSword(renderer, models, bot.body, bot.look + 1, seconds + bot.skill * 9.0f, false);
    }
}

// Between stars and island everybody stands on a sword of light.
void Match::drawSword(SceneRenderer& renderer, const MatchModels& models, const Player& body, std::size_t look, float seconds, bool light) const {
    constexpr float kLeaves = 1.1f;
    const Vec3 side{std::cos(body.heading()), 0.0f, std::sin(body.heading())};
    const Vec3 forward{std::sin(body.heading()), 0.0f, -std::cos(body.heading())};
    if (body.travel() == Travel::kGliding) {
        // It comes from behind, turns around its own axis and stops under the feet.
        const float come = std::min(1.0f, body.sinceOpened() / 0.45f);
        const float left = (1.0f - come) * (1.0f - come);
        if (light) {
            models.magic.drawSwordLight(renderer, body.position(), forward * (5.0f + 0.25f * body.speed()) + Vec3{0.0f, body.velocity().y * 0.22f, 0.0f}, look, seconds, come);
            if (const float open = body.sinceOpened(); open < 0.9f) {
                renderer.magicCircle(body.position() + Vec3{0.0f, -0.1f, 0.0f}, 0.6f + 3.2f * open, MagicModels::swordColor(look), 1.4f * (1.0f - open / 0.9f));
            }
            return;
        }
        const float roll = std::clamp(-dot(side, body.velocity()) * 0.030f, -0.40f, 0.40f) + 0.05f * std::sin(seconds * 1.7f);
        const float pitch = std::clamp(0.10f + dot(forward, body.velocity()) * 0.006f, -0.10f, 0.30f);
        models.magic.drawSword(renderer, Mat4::translation(body.position() - forward * (9.0f * left) + Vec3{0.0f, -1.6f * left, 0.0f}) * facing(body.heading()) * Mat4::rotationZ(roll + 9.0f * left) * Mat4::rotationX(pitch),
                               look, 1.0f);
    } else if (!light && body.sinceFolded() < kLeaves && body.travel() != Travel::kPlane && !renderer.drawingShadows()) {
        // After the landing it flies on, up into the sky.
        const float t = body.sinceFolded() / kLeaves;
        const Vec3 way{std::sin(body.foldedHeading()), 0.0f, -std::cos(body.foldedHeading())};
        const float size = 1.0f - std::max(0.0f, t - 0.6f) / 0.4f;
        models.magic.drawSword(renderer, Mat4::translation(body.foldedAt() + way * (1.0f * t + 26.0f * t * t) + Vec3{0.0f, 0.25f + 22.0f * t * t * t, 0.0f}) * facing(body.foldedHeading()) *
                                             Mat4::rotationX(-1.1f * std::min(1.0f, t * 1.6f)) * Mat4::rotationZ(10.0f * t * t), look, size);
    }
}

void Match::sayFarewell(int fighter, Vec3 place, float heading, Color color) {
    Farewell f;
    f.fighter = fighter;
    // The box stands on the ground, or swims.
    f.place = {place.x, std::max(-0.22f, here().floorAt(place.x, place.z, 0.25f, place.y + 0.6f)), place.z};
    f.turn = heading + 0.5f;
    f.color = color.toVec3();
    farewells_.push_back(f);
    cues_.push_back({Sound::kTeleport, 0.9f, true, place + Vec3{0.0f, 1.0f, 0.0f}, 16.0f});
    battle_.addBox(f.place);
}

void Match::updateFarewells(float stepSeconds) {
    if (phase_ != Phase::kPlaying) {
        return;
    }
    const auto& list = bots_.list();
    wasAlive_.resize(list.size(), 1);
    for (std::size_t i = 0; i < list.size(); ++i) {
        const Bot& bot = list[i];
        if (wasAlive_[i] != 0 && !bot.alive && bot.body.travel() != Travel::kPlane) {
            const bool own = sinceKill_ < 0.3f && lastVictim_ == bot.name;
            sayFarewell(static_cast<int>(i) + 1, bot.body.position(), bot.body.heading(), kDrops[(own ? dropStyle_ : bot.dropStyle) % kDrops.size()].accent);
        }
        wasAlive_[i] = bot.alive ? 1 : 0;
    }
    boxesIn_ -= stepSeconds;
    const bool look = boxesIn_ <= 0.0f;
    boxesIn_ = look ? 0.4f : boxesIn_;
    for (Farewell& f : farewells_) {
        f.age += stepSeconds;
        if (!f.landed && f.age > MagicModels::kBoxFrom + 0.26f) {
            f.landed = true;
            cues_.push_back({Sound::kBoxLand, 0.8f, true, f.place, 12.0f});
        }
        if (look && !f.empty && f.age > 4.0f) {
            f.empty = !battle_.inBox(f.place);
        }
        f.gone += f.empty ? stepSeconds / 0.9f : 0.0f;
    }
    for (std::size_t i = 0; i < farewells_.size();) {
        if (farewells_[i].gone >= 1.0f) {
            battle_.removeBox(farewells_[i].place);
            farewells_.erase(farewells_.begin() + static_cast<std::ptrdiff_t>(i));
        } else {
            ++i;
        }
    }
}

void Match::drawFarewells(SceneRenderer& renderer, const MatchModels& models, bool light) const {
    for (const Farewell& f : farewells_) {
        const float far = length(f.place - drawnFrom().eye) / zoom();
        if (light) {
            if (far < 500.0f && renderer.sees(f.place + Vec3{0.0f, 20.0f, 0.0f}, 34.0f)) {
                models.magic.drawLeaving(renderer, f.place, f.color, f.age, f.gone, far);
            }
        } else if (far < (renderer.drawingShadows() ? 30.0f : 140.0f) && renderer.seesThing(f.place + Vec3{0.0f, 0.6f, 0.0f}, 1.2f)) {
            models.magic.drawBox(renderer, f.place, f.turn, f.age, f.gone);
        }
    }
}

// Over the grass, a little beside the middle.
Mat4 Match::waitingShip() const {
    return Mat4::translation({29.0f, waiting_.groundAt(29.0f, 24.0f) + 11.0f, 24.0f}) * Mat4::rotationY(-0.6f);
}

void Match::drawComet(SceneRenderer& renderer, const Player& body, std::size_t style,
                      float seconds) const {
    if (body.travel() != Travel::kFalling) {
        return;
    }
    const Vec3 at = body.position() + Vec3{0.0f, 0.95f, 0.0f};
    const float far = length(at - drawnFrom().eye);
    if (far > 420.0f) {
        return;
    }
    // The air in front of the body burns, like in front of a real meteor, and streams away behind it.
    const Vec3 back = normalize(body.velocity(), {0.0f, -1.0f, 0.0f}) * -1.0f;
    const Vec3 side = normalize(cross(back, {0.31f, 0.2f, 0.93f}), {1.0f, 0.0f, 0.0f});
    const Vec3 other = cross(side, back);
    const Vec3 color = kDrops[std::min(style, kDrops.size() - 1)].accent.toVec3();
    const float grow = 1.0f + std::max(0.0f, far - 25.0f) * 0.016f;
    const bool less = renderer.quality() == 0;
    const int flames = far > 120.0f ? 4 : far > 45.0f ? 7 : less ? 9 : 20;
    for (int i = 0; i < flames; ++i) {
        const float life = seconds * 1.9f + static_cast<float>(i) / static_cast<float>(flames);
        const float t = life - std::floor(life);
        const float own = props::chance(i * 13 + static_cast<int>(std::floor(life)) % 613);
        const float a = own * 6.2831853f + t * 1.5f;
        const float wild = (0.10f + 0.55f * t * t) * grow;
        Cloud c;
        c.at = at + back * ((0.55f + 7.5f * t * t + 1.2f * t) * grow) + (side * std::sin(a) + other * std::cos(a)) * wild;
        c.size = (0.62f - 0.10f * t + 0.45f * t * t) * grow * (0.8f + 0.4f * own);
        c.heat = 1.0f - 0.75f * t;
        c.cover = std::min(1.0f, t * 9.0f) * (1.0f - t) * 0.90f;
        c.seed = own * 5.0f + static_cast<float>(i) * 0.21f;
        c.color = color;
        c.energy = 1.0f;
        c.tail = back * ((0.9f + 2.2f * t) * grow);
        c.flow = 3.4f;
        renderer.cloud(c);
    }
    if (far < 120.0f) {
        // Thin smoke stays behind.
        for (int i = 0; i < (less ? 4 : 9); ++i) {
            const float life = seconds * 0.55f + static_cast<float>(i) / (less ? 4.0f : 9.0f);
            const float t = life - std::floor(life);
            const float a = static_cast<float>(i) * 2.4f;
            Cloud c;
            c.at = at + back * ((4.5f + 15.0f * t) * grow) + (side * std::sin(a) + other * std::cos(a)) * (0.25f + 0.9f * t);
            c.size = (0.45f + 1.25f * t) * grow;
            c.cover = 0.24f * std::sin(t * kPi);
            c.seed = static_cast<float>(i) * 0.37f + std::floor(life) * 0.19f;
            c.shade = 0.45f;
            c.color = mix({1.0f, 1.0f, 1.0f}, color, 0.25f);
            c.tail = back * 1.2f;
            renderer.cloud(c);
        }
        // Glowing grains are torn off.
        const float turn = renderer.turnOf(back * -1.0f);
        for (int i = 0; i < (less ? 10 : 30); ++i) {
            const float life = seconds * (1.1f + 0.6f * props::chance(i)) + props::chance(i + 70);
            const float t = life - std::floor(life);
            const float a = static_cast<float>(i) * 2.399963f + std::floor(life);
            const float r = 0.25f + (0.4f + 1.1f * props::chance(i + 140)) * t;
            Spark s;
            s.at = at + back * ((0.2f + 11.0f * t) * grow) + (side * std::sin(a) + other * std::cos(a)) * r;
            s.color = mix({1.0f, 0.97f, 0.90f}, color, std::min(1.0f, t * 2.5f));
            s.shape = static_cast<float>(Spark::Shape::kStreak);
            s.size = (0.45f - 0.25f * t) * (0.6f + 0.6f * props::chance(i + 210));
            s.light = (1.0f - t) * std::min(1.0f, t * 12.0f);
            s.turn = turn;
            renderer.spark(s);
        }
    }
}

void Match::drawAirdrops(SceneRenderer& renderer, const MatchModels& models, bool solid) const {
    if (phase_ != Phase::kPlaying) {
        return;
    }
    for (const Airdrops::Drop& drop : airdrops_.list()) {
        const Vec3 at = drop.position();
        const float far = length(at - drawnFrom().eye);
        const float turn = drop.place.x * 0.7f;
        if (solid) {
            if (drop.landed() && far < 260.0f && renderer.sees(at + Vec3{0.0f, 0.8f, 0.0f}, 1.5f)) {
                // Sinks a little into the ground, and shakes when it opens.
                const float since = drop.opened() ? drop.clock - drop.openedAt : 1.0f;
                const float shake = since < 0.35f ? std::sin(since * 60.0f) * 0.05f * (1.0f - since / 0.35f) : 0.0f;
                renderer.mesh(models.battle.gear[Gear::kCrate], Mat4::translation(at + Vec3{0.0f, -0.08f, 0.0f}) * Mat4::rotationY(turn) * Mat4::rotationZ(0.06f + shake));
            }
            continue;
        }
        const bool less = renderer.quality() == 0;
        if (!drop.landed()) {
            // A burning meteor with a long tail of fire and smoke. It is seen from the whole island.
            const float grow = 1.0f + far * 0.012f;
            const Vec3 back = normalize(drop.way, {0.0f, -1.0f, 0.0f}) * -1.0f;
            const Vec3 side = normalize(cross(back, {0.31f, 0.2f, 0.93f}), {1.0f, 0.0f, 0.0f});
            const Vec3 other = cross(side, back);
            const int flames = less ? 10 : 20;
            for (int i = 0; i < flames; ++i) {
                const float life = drop.clock * 1.5f + static_cast<float>(i) / static_cast<float>(flames);
                const float t = life - std::floor(life);
                const float own = props::chance(i * 17 + static_cast<int>(std::floor(life)) % 509);
                const float a = own * 6.2831853f;
                const bool smoke = i % 4 == 3;
                Cloud c;
                c.at = at + back * (((smoke ? 9.0f : 0.0f) + 26.0f * t * t + 2.0f * t) * grow) + (side * std::sin(a) + other * std::cos(a)) * ((0.3f + 1.9f * t) * grow);
                c.size = (1.5f + (smoke ? 2.8f : 1.1f) * t) * grow;
                c.heat = smoke ? 0.0f : 1.05f - 0.95f * t;
                c.cover = std::min(1.0f, t * 9.0f) * (1.0f - t) * (smoke ? 0.40f : 0.95f);
                c.seed = own * 5.0f + static_cast<float>(i) * 0.21f;
                c.shade = 0.28f;
                c.tail = back * ((2.5f + 5.0f * t) * grow);
                c.flow = smoke ? 0.6f : 2.8f;
                renderer.cloud(c);
            }
            // The place where it will land.
            renderer.magicCircle(drop.place + Vec3{0.0f, 0.12f, 0.0f}, 2.6f, {1.0f, 0.70f, 0.24f}, 0.9f);
            continue;
        }
        const float since = drop.clock - Airdrops::kFallSeconds;
        if (far < 420.0f) {
            // A pillar of light that gets thinner with time.
            renderer.beam(at, 62.0f, (0.55f + 1.8f * std::exp(-since * 0.5f)) * (1.0f + far * 0.004f), {1.0f, 0.74f, 0.30f}, 0.45f + 0.9f * std::exp(-since * 0.4f));
        }
        const float smoke = drop.opened() ? std::max(0.0f, 1.0f - (drop.clock - drop.openedAt) / 40.0f) : 1.0f;
        const int puffs = less ? 10 : 22;
        for (int i = 0; i < puffs && smoke > 0.0f && far < 420.0f; ++i) {
            const float life = drop.clock * 0.15f + static_cast<float>(i) / static_cast<float>(puffs);
            const float t = life - std::floor(life);
            if (since < t / 0.15f) {
                continue;  // has not started yet
            }
            // Red signal smoke. The wind takes it along higher up.
            const auto k = static_cast<float>(i);
            Cloud c;
            c.at = at + Vec3{1.6f * std::sin(k * 1.9f) * t + 6.0f * t * t, 0.9f + 13.5f * t, 1.6f * std::cos(k * 2.7f) * t - 2.0f * t * t};
            c.size = (0.42f + 2.7f * t) * (0.85f + 0.3f * std::sin(k * 2.4f));
            c.cover = 0.62f * std::min(1.0f, t * 9.0f + 0.2f) * (1.0f - t * t) * smoke;
            c.seed = k * 0.37f + drop.clock * 0.03f;
            c.shade = 0.80f;
            c.color = {0.95f, 0.20f, 0.20f};
            renderer.cloud(c);
        }
    }
}

void Match::drawMotes(SceneRenderer& renderer) const {
    for (const Mote& mote : motes_) {
        if (mote.age < 0.0f || !renderer.sees(mote.place, mote.size * 1.5f)) {
            continue;
        }
        const float t = mote.age / mote.life;
        const Vec3 color = kDrops[std::min(mote.style, kDrops.size() - 1)].accent.toVec3();
        if (mote.kind == Mote::Kind::kWave) {
            // The pressure of the landing: light and dust run outwards.
            const float r = mote.size * (1.0f - (1.0f - t) * (1.0f - t));
            const int parts = renderer.quality() == 0 ? 7 : 13;
            for (int i = 0; i < parts; ++i) {
                const float a = (static_cast<float>(i) + 0.6f * props::chance(i + 5)) / static_cast<float>(parts) * 2.0f * kPi;
                const bool dust = i % 3 != 0;
                Cloud c;
                c.at = mote.place + Vec3{std::sin(a) * r, 0.12f + 0.25f * t, std::cos(a) * r};
                c.size = mote.size * (0.10f + 0.16f * t) * (0.8f + 0.5f * props::chance(i + 40));
                c.heat = dust ? 0.0f : 0.75f * (1.0f - t);
                c.cover = (dust ? 0.42f : 0.60f) * (1.0f - t) * std::min(1.0f, 0.3f + t * 6.0f);
                c.seed = static_cast<float>(i) * 0.29f + t * 0.2f;
                c.shade = 0.66f;
                c.color = dust ? mix({1.0f, 1.0f, 1.0f}, color, 0.25f * (1.0f - t)) : color;
                c.energy = dust ? 0.0f : 1.0f;
                c.tail = Vec3{std::sin(a), 0.0f, std::cos(a)} * (mote.size * -0.10f);
                renderer.cloud(c);
            }
            continue;
        }
        const float grow = std::min(1.0f, t * 6.0f) * (1.0f - t * t);
        if (mote.kind == Mote::Kind::kPlus) {
            // Healing: warm green light that rises like breath, with a few bright grains.
            Cloud c;
            c.at = mote.place;
            c.size = mote.size * 1.4f;
            c.heat = 0.52f;
            c.cover = 0.42f * grow;
            c.seed = mote.turn;
            c.color = {0.30f, 1.0f, 0.55f};
            c.energy = 1.0f;
            c.tail = {0.0f, mote.size * 3.6f, 0.0f};
            c.flow = 1.2f;
            renderer.cloud(c);
            Spark s;
            s.at = mote.place + Vec3{0.05f * std::sin(mote.age * 5.0f + mote.turn), mote.size * 2.0f, 0.05f * std::cos(mote.age * 4.0f + mote.turn)};
            s.color = {0.55f, 1.0f, 0.70f};
            s.size = mote.size * 0.75f;
            s.light = grow;
            renderer.spark(s);
            continue;
        }
        // A grain of fire. While it is fast, it is seen as a line.
        const float speed = length(mote.velocity);
        const bool fast = speed > 1.3f;
        Spark s;
        s.at = mote.place;
        s.color = mix({1.0f, 0.97f, 0.90f}, color, std::min(1.0f, 0.25f + t * 2.0f));
        s.shape = static_cast<float>(fast ? Spark::Shape::kStreak : Spark::Shape::kEmber);
        s.size = mote.size * (fast ? 1.1f + 0.35f * std::min(speed, 7.0f) : 0.9f);
        s.light = grow * (0.75f + 0.25f * std::sin(mote.age * 27.0f + mote.turn * 7.0f));
        s.turn = renderer.turnOf(mote.velocity);
        renderer.spark(s);
    }
}

void Match::drawZone(SceneRenderer& renderer, const MatchModels& models, float seconds) const {
    const Circle& zone = zone_.now();
    if (zone.radius < 0.5f) {
        return;
    }
    const float edge = std::fabs(zone.outside(drawnFrom().eye));
    // Clearest close to it.
    const float opacity = 0.24f + 0.26f * std::exp(-edge / 60.0f) + 0.02f * std::sin(seconds * 2.0f);
    renderer.clearMesh(models.walls[zoneColors().wall], Mat4::translation({zone.x, -6.0f, zone.z}) * Mat4::scaling({zone.radius, 130.0f, zone.radius}),
                       opacity, false);
}

void Match::drop(Loot loot, int amount) {
    battle_.drop(here(), loot, amount, player_.position(), player_.heading(), cues_);
}

Mat4 Match::playerPlace() const {
    const Vec3 at = onFeet() ? Vec3{player_.position().x, shownY_, player_.position().z} : player_.position();
    if (const Vehicle* vehicle = driving(); vehicle != nullptr && !eliminated_) {
        return vehicle->matrix() * vehicle->sway() * Mat4::translation(vehicle->data().seat);
    }
    if (eliminated_) {
        // Flies away as light. What follows is only seen by the others.
        return Mat4::translation(at) * facing(player_.heading()) * MagicModels::leaving(std::min(sinceFinished_, MagicModels::kBodySeconds));
    }
    if (player_.travel() != Travel::kGround || player_.stance() != Stance::kProne) {
        return Mat4::translation(at) * facing(player_.heading());
    }
    // Lying on a slope follows the ground.
    const Vec3 ahead{std::sin(player_.heading()), 0.0f, -std::cos(player_.heading())};
    const float limit = at.y + 0.6f;
    const float front = here().floorAt(at.x + ahead.x * 0.7f, at.z + ahead.z * 0.7f, 0.1f, limit);
    const float back = here().floorAt(at.x - ahead.x * 0.7f, at.z - ahead.z * 0.7f, 0.1f, limit);
    return Mat4::translation({at.x, (front + back) * 0.5f, at.z}) * facing(player_.heading()) *
           Mat4::rotationX(-std::atan2(front - back, 1.4f));
}

void Match::drawCompass(Ui& ui) const {
    const float middle = ui.width() * 0.5f;
    const float kHalf = compassHalf(ui);
    constexpr float kUnitsPerDegree = 6.2f;
    PanelStyle style{Color{9, 16, 44, 150}, Color{9, 16, 44, 70}};
    style.radius = 6.0f;
    ui.draw().panel({middle - kHalf, 14.0f, kHalf * 2.0f, 58.0f}, style);
    const float degrees = yaw_ * 180.0f / kPi;
    constexpr const char* kNames[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    for (int mark = 0; mark < 24; ++mark) {
        const float gap = std::remainder(static_cast<float>(mark) * 15.0f - degrees, 360.0f);
        const float x = middle + gap * kUnitsPerDegree;
        const float edge = std::fabs(gap * kUnitsPerDegree) / kHalf;
        if (edge > 0.93f) {
            continue;
        }
        const float alpha = 1.0f - edge * edge * 0.8f;
        const bool named = mark % 3 == 0;
        ui.draw().panel({x - 1.25f, 18.0f, 2.5f, named ? 13.0f : 8.0f},
                        {colors::kWhite.withAlpha(alpha), colors::kWhite.withAlpha(alpha)});
        char number[8];
        std::snprintf(number, sizeof(number), "%d", mark * 15);
        const Color color = mark == 0 ? rgb(0xFF8A80) : colors::kWhite;
        ui.label(named ? kNames[mark / 3] : number, x, 48.0f, named ? 28.0f : 19.0f,
                 color.withAlpha(alpha), Align::kCenter);
    }
    // Falling stars and their crates. At the edge the sign tells which way to turn.
    for (const Airdrops::Drop& drop : airdrops_.list()) {
        if (phase_ != Phase::kPlaying || (drop.opened() && drop.clock - drop.openedAt > 25.0f)) {
            continue;
        }
        const Vec3 way = drop.position() - player_.position();
        const float gap = std::remainder(std::atan2(way.x, -way.z) - yaw_, 2.0f * kPi) * 180.0f / kPi;
        const float x = middle + std::clamp(gap * kUnitsPerDegree, -kHalf + 22.0f, kHalf - 22.0f);
        const float size = drop.landed() ? 30.0f : 34.0f + 6.0f * std::sin(drop.clock * 9.0f);
        ui.draw().panel({x - 20.0f, 23.0f, 40.0f, 40.0f}, {rgb(0xC22A2E), rgb(0x8E1620), colors::kGold, 2.0f, 20.0f, 0.0f});
        ui.draw().icon(drop.landed() ? Icon::kAirdrop : Icon::kStar, x, 43.0f, size * 0.85f, drop.landed() ? colors::kWhite : colors::kGoldLight);
    }
    ui.draw().polygon({{middle - 9.0f, 4.0f}, {middle + 9.0f, 4.0f}, {middle, 18.0f}},
                      colors::kGoldLight);
}

void Match::drawNoises(Ui& ui) const {
    if (phase_ != Phase::kPlaying || !(onFeet() || driving_ >= 0 || player_.travel() == Travel::kSwimming)) {
        return;
    }
    UiRenderer& draw = ui.draw();
    const float middle = ui.width() * 0.5f;
    const float half = compassHalf(ui);
    constexpr float kUnitsPerDegree = 6.2f;
    const Vec3 at = player_.position();
    // One mark for each direction, the newest wins.
    struct Mark {
        float x = 0.0f;
        bool shot = false;
        float age = 0.0f;
        int behind = 0;  // -1 left rear, 1 right rear
    };
    std::vector<Mark> marks;
    for (const Noise& noise : noises_) {
        for (const bool shot : {true, false}) {
            const float age = shot ? noise.shot : noise.step;
            if (age >= kNoiseSeconds) {
                continue;
            }
            const float angle = std::atan2(noise.place.x - at.x, -(noise.place.z - at.z));
            const float gap = std::remainder(angle - yaw_, 2.0f * kPi) * 180.0f / kPi;
            Mark mark;
            mark.behind = std::fabs(gap) * kUnitsPerDegree > half - 24.0f ? (gap < 0.0f ? -1 : 1) : 0;
            mark.x = middle + (mark.behind != 0 ? static_cast<float>(mark.behind) * (half - 24.0f) : gap * kUnitsPerDegree);
            mark.shot = shot;
            mark.age = age;
            const auto same = std::find_if(marks.begin(), marks.end(), [&](const Mark& m) { return std::fabs(m.x - mark.x) < 48.0f; });
            if (same == marks.end()) {
                marks.push_back(mark);
            } else if (mark.shot && !same->shot) {
                *same = mark;
            } else if (mark.shot == same->shot) {
                same->age = std::min(same->age, mark.age);
            }
        }
    }
    for (const int side : {-1, 1}) {
        const bool heard = std::any_of(marks.begin(), marks.end(), [side](const Mark& m) { return m.behind == side; });
        const Rect box{middle + static_cast<float>(side) * (half + 76.0f) - 70.0f, 78.0f, 140.0f, 32.0f};
        const Color back = heard ? Color{232, 130, 26, 235} : Color{9, 16, 44, 110};
        draw.panel(box, {back, back, {}, 0.0f, 5.0f, 0.0f});
        ui.label(side < 0 ? "LEFT REAR" : "RIGHT REAR", box.centerX(), box.centerY(), 20.0f, colors::kWhite.withAlpha(heard ? 1.0f : 0.55f), Align::kCenter, Face::kTitle);
    }
    for (const Mark& mark : marks) {
        const float alpha = std::min(1.0f, (kNoiseSeconds - mark.age) * 2.2f);
        const float pop = 1.0f + 0.10f * std::sin(played_ * 14.0f) * (mark.shot ? 1.0f : 0.5f);
        const float w = 27.0f * pop;
        const Rect box{mark.x - w, 95.0f - 20.0f * pop, w * 2.0f, 40.0f * pop};
        const Color fill = (mark.shot ? rgb(0xE5402B) : rgb(0xF0921E)).withAlpha(alpha);
        draw.polygon({{mark.x - 7.0f, 77.0f}, {mark.x, 70.0f}, {mark.x + 7.0f, 77.0f}}, fill);
        draw.panel(box, {fill, fill, colors::kWhite.withAlpha(alpha * 0.8f), 1.5f, 4.0f, 0.0f});
        draw.icon(mark.shot ? Icon::kRifle : Icon::kFootsteps, box.centerX(), box.centerY(), mark.shot ? 44.0f : 33.0f, colors::kWhite.withAlpha(alpha));
    }
}

void Match::drawDropMarks(Ui& ui, const SceneRenderer& renderer) const {
    if (phase_ != Phase::kPlaying) {
        return;
    }
    for (const Airdrops::Drop& drop : airdrops_.list()) {
        if (drop.opened() && drop.clock - drop.openedAt > 25.0f) {
            continue;
        }
        float x = 0.0f;
        float y = 0.0f;
        const Vec3 at = drop.position() + Vec3{0.0f, 2.4f, 0.0f};
        const float far = length(drop.place - player_.position());
        if (far < 6.0f || !renderer.project(at, &x, &y) || x < 0.02f || x > 0.98f || y < 0.0f || y > 1.0f) {
            continue;
        }
        const float px = x * ui.width();
        const float py = std::max(250.0f, y * ui.height());
        ui.draw().icon(Icon::kAirdrop, px, py, 40.0f, colors::kGoldLight);
        ui.title(std::to_string(static_cast<int>(far)) + " m", px, py + 32.0f, 22.0f, colors::kWhite);
    }
    if (newsShown_ > 0.0f && !finished()) {
        const float alpha = std::min(1.0f, newsShown_ * 2.0f);
        const float width = ui.font().measure(Face::kTitle, 30.0f, news_) + 110.0f;
        const Rect box{ui.width() * 0.5f - width * 0.5f, 246.0f, width, 54.0f};
        const Color back = Color{70, 44, 6, 255}.withAlpha(alpha * 0.80f);
        ui.draw().panel(box, {back, back, colors::kGold.withAlpha(alpha), 2.5f, 10.0f, 0.0f});
        ui.draw().icon(Icon::kStar, box.x + 38.0f, box.centerY(), 38.0f, colors::kGoldLight.withAlpha(alpha));
        ui.label(news_, box.x + 70.0f, box.centerY(), 30.0f, colors::kWhite.withAlpha(alpha), Align::kLeft, Face::kTitle);
    }
}

void Match::drawMiniMap(Ui& ui, GLuint mapPicture) const {
    const float x = ui.left() + 128.0f;
    constexpr float kY = 138.0f;
    constexpr float kRadius = 118.0f;
    const Vec3 at = seen().position();
    const float reach = seen().travel() == Travel::kPlane || seen().travel() == Travel::kFalling
                            ? kMiniMapReach * 2.4f
                            : kMiniMapReach;
    const float kFull = here().halfSize() * 2.0f;
    ui.draw().setPicture(mapPicture);
    ui.draw().pictureCircle(x, kY, kRadius, at.x / kFull + 0.5f, at.z / kFull + 0.5f, reach / kFull);
    const Rect ring{x - kRadius - 3.0f, kY - kRadius - 3.0f, kRadius * 2.0f + 6.0f, kRadius * 2.0f + 6.0f};
    ui.draw().panel(ring, {{0, 0, 0, 0}, {0, 0, 0, 0}, colors::kInk, 9.0f, kRadius + 3.0f, 0.0f});
    ui.draw().panel(ring.grown(-2.0f), {{0, 0, 0, 0}, {0, 0, 0, 0}, colors::kLine, 3.5f, kRadius + 1.0f, 0.0f});
    for (const Place& place : here().places()) {
        const float dx = (place.x - at.x) / reach * kRadius;
        const float dy = (place.z - at.z) / reach * kRadius;
        if (std::hypot(dx, dy) < kRadius - 12.0f) {
            ui.draw().panel({x + dx - 5.0f, kY + dy - 5.0f, 10.0f, 10.0f},
                            {colors::kGold, colors::kGold, colors::kInk, 2.0f, 5.0f, 0.0f});
        }
    }
    if (phase_ == Phase::kPlaying) {
        const auto inside = [x](Point2 p) { return std::hypot(p.x - x, p.y - kY) < kRadius - 2.0f; };
        const auto on = [&](const Circle& c) {
            return Point2{x + (c.x - at.x) / reach * kRadius, kY + (c.z - at.z) / reach * kRadius};
        };
        const float scale = kRadius / reach;
        shadeOutside(ui.draw(), {x, kY}, on(zone_.now()), zone_.now().radius * scale, [](float) { return kRadius - 3.0f; });
        circleLine(ui.draw(), on(zone_.now()), zone_.now().radius * scale, 3.5f, zoneColors().line, inside);
        circleLine(ui.draw(), on(zone_.next()), zone_.next().radius * scale, 3.0f, kSafeColor, inside);
        for (const Bot& bot : bots_.list()) {
            const Vec3 other = bot.body.position();
            const Point2 p{x + (other.x - at.x) * scale, kY + (other.z - at.z) * scale};
            if (bot.team == 0 && bot.alive && inside(p)) {
                ui.draw().panel({p.x - 6.0f, p.y - 6.0f, 12.0f, 12.0f}, {colors::kGreen, colors::kGreen, colors::kInk, 2.0f, 6.0f, 0.0f});
            }
        }
    }
    if (!watching()) {
        drawRadar(ui, x, kY, kRadius, reach);
    }
    if (phase_ == Phase::kPlaying) {
        // A target that is too far for this map stays at its edge.
        const auto on = [&](float px, float pz) {
            const float dx = (px - at.x) / reach * kRadius;
            const float dy = (pz - at.z) / reach * kRadius;
            const float k = std::min(1.0f, (kRadius - 10.0f) / std::max(1.0f, std::hypot(dx, dy)));
            return Point2{x + dx * k, kY + dy * k};
        };
        drawMapTargets(ui, on, [x](Point2 p) { return std::hypot(p.x - x, p.y - kY) < kRadius; }, 20.0f);
    }
    arrow(ui.draw(), x, kY, yaw_, 14.0f, colors::kGoldLight);
    ui.title("N", x, kY - kRadius + 14.0f, 22.0f, colors::kWhite);
}

void Match::drawRadar(Ui& ui, float x, float y, float radius, float reach) const {
    UiRenderer& draw = ui.draw();
    const Vec3 at = player_.position();
    const auto on = [&](float angle, float r) { return Point2{x + std::sin(angle) * r, y - std::cos(angle) * r}; };
    // Rings, and a line of light with a fading tail behind it.
    const auto everywhere = [](Point2) { return true; };
    for (const float part : {0.34f, 0.67f}) {
        circleLine(draw, {x, y}, radius * part, 1.5f, rgb(0x7CFFB2).withAlpha(0.22f), everywhere);
    }
    constexpr int kSlices = 14;
    constexpr float kSlice = 0.065f;
    for (int i = 0; i < kSlices; ++i) {
        const float a = radarTurn_ - static_cast<float>(i) * kSlice;
        const float light = 1.0f - static_cast<float>(i) / kSlices;
        draw.polygon({{x, y}, on(a - kSlice, radius - 3.0f), on(a, radius - 3.0f)}, rgb(0x5CFF9E).withAlpha(0.34f * light * light));
    }
    draw.polygon({on(radarTurn_ + kPi * 0.5f, 1.2f), on(radarTurn_ - kPi * 0.5f, 1.2f), on(radarTurn_ - 0.010f, radius - 3.0f),
                  on(radarTurn_ + 0.010f, radius - 3.0f)}, rgb(0xC8FFDD).withAlpha(0.85f));
    // Vehicles that nobody uses.
    for (std::size_t i = 0; i < vehicles_.size(); ++i) {
        const float dx = (vehicles_[i].position().x - at.x) / reach * radius;
        const float dy = (vehicles_[i].position().z - at.z) / reach * radius;
        if (static_cast<int>(i) != driving_ && std::hypot(dx, dy) < radius - 13.0f) {
            draw.icon(vehicleIcon(vehicles_[i].kind()), x + dx, y + dy, 21.0f, colors::kWhite);
        }
    }
    for (const Airdrops::Drop& drop : airdrops_.list()) {
        if (phase_ != Phase::kPlaying || (drop.opened() && drop.clock - drop.openedAt > 40.0f)) {
            continue;
        }
        const Vec3 gap = drop.place - at;
        const float far = std::min(radius - 14.0f, std::hypot(gap.x, gap.z) / reach * radius);
        const Point2 p = on(std::atan2(gap.x, -gap.z), far);
        draw.panel({p.x - 13.0f, p.y - 13.0f, 26.0f, 26.0f}, {rgb(0xC22A2E), rgb(0xC22A2E), colors::kGold, 2.0f, 13.0f, 0.0f});
        draw.icon(Icon::kAirdrop, p.x, p.y, 18.0f, colors::kWhite);
    }
    for (const Blip& blip : blips_) {
        const float left = 1.0f - blip.age / kBlipSeconds;
        const Vec3 gap = blip.place - at;
        const float far = std::hypot(gap.x, gap.z) / reach * radius;
        const float angle = std::atan2(gap.x, -gap.z);
        const Color red = rgb(0xFF4030).withAlpha(std::min(1.0f, left * 1.6f));
        if (far > radius - 10.0f) {
            // Too far for this map: a mark at the edge shows the direction.
            draw.polygon({on(angle, radius - 4.0f), on(angle - 0.10f, radius - 20.0f), on(angle + 0.10f, radius - 20.0f)}, red);
            continue;
        }
        const Point2 p = on(angle, far);
        const float ring = 6.0f + 20.0f * std::min(1.0f, blip.age / 0.7f);
        circleLine(draw, p, ring, 2.0f, red.withAlpha(std::max(0.0f, 1.0f - blip.age / 0.7f)), everywhere);
        const float size = blip.shot ? 7.5f : 5.5f;
        draw.panel({p.x - size, p.y - size, size * 2.0f, size * 2.0f}, {red, red, colors::kInk.withAlpha(left), 1.5f, size, 0.0f});
    }
}

void Match::drawSpeed(Ui& ui) const {
    const Vehicle& vehicle = *driving();
    const float middle = ui.width() * 0.5f;
    const float speed = std::fabs(vehicle.speed());
    // Low and small, so the vehicle stays visible.
    const std::string number = std::to_string(static_cast<int>(speed * 3.6f + 0.5f));
    ui.title(number, middle - 6.0f, 782.0f, 54.0f, colors::kWhite, Align::kRight);
    ui.title("km/h", middle + 6.0f, 790.0f, 27.0f, colors::kSoft, Align::kLeft);
}

void Match::drawMap(Ui& ui, Rect rect, const MatchModels& models) const {
    // The edge of the full picture is only sea, so the map shows the part with the island.
    const bool waiting = phase_ == Phase::kWaiting;
    const float kShown = waiting ? 105.0f : mapReach();
    const float kInset = 0.5f - kShown / (here().halfSize() * 2.0f);
    ui.draw().setPicture((waiting ? models.waiting : models.world).mapPicture());
    ui.draw().picture(rect, kInset, kInset, 1.0f - kInset, 1.0f - kInset);
    ui.draw().panel(rect, {{0, 0, 0, 0}, {0, 0, 0, 0}, colors::kLine, 3.0f, 0.0f, 0.0f});
    const auto on = [&](float x, float z) {
        return Point2{rect.centerX() + x / kShown * rect.w * 0.5f,
                      rect.centerY() + z / kShown * rect.h * 0.5f};
    };
    for (const Place& place : here().places()) {
        const Point2 p = on(place.x, place.z);
        ui.title(place.name, p.x, p.y - 26.0f, 24.0f, colors::kWhite);
        ui.draw().panel({p.x - 6.0f, p.y - 6.0f, 12.0f, 12.0f},
                        {colors::kGold, colors::kGold, colors::kInk, 2.0f, 6.0f, 0.0f});
    }
    if (here().hasRiver()) {
        const auto& flow = here().plan().river;
        const MapPlan::Point at = flow[flow.size() * 3 / 4];
        const Point2 p = on(at.x, at.z);
        ui.title(here().plan().riverName, p.x, p.y, 21.0f, rgb(0x9FDCFF));
    }
    if (!waiting) {
        const auto inside = [&rect](Point2 q) { return rect.contains(q); };
        const float scale = rect.w * 0.5f / kShown;
        shadeOutside(ui.draw(), {rect.centerX(), rect.centerY()}, on(zone_.now().x, zone_.now().z), zone_.now().radius * scale,
                     [&rect](float a) { return rect.w * 0.5f / std::max(std::fabs(std::cos(a)), std::fabs(std::sin(a))); });
        circleLine(ui.draw(), on(zone_.now().x, zone_.now().z), zone_.now().radius * scale, 4.5f, zoneColors().line, inside);
        circleLine(ui.draw(), on(zone_.next().x, zone_.next().z), zone_.next().radius * scale, 4.0f, kSafeColor, inside);
        for (const Bot& bot : bots_.list()) {
            if (bot.team == 0 && bot.alive) {
                const Point2 q = on(bot.body.position().x, bot.body.position().z);
                ui.draw().panel({q.x - 7.0f, q.y - 7.0f, 14.0f, 14.0f}, {colors::kGreen, colors::kGreen, colors::kInk, 2.0f, 7.0f, 0.0f});
            }
        }
        if (player_.travel() == Travel::kPlane) {
            // The way of the plane.
            const Flight& flight = player_.flight();
            for (float t = 0.0f; t < flight.length; t += 26.0f) {
                const Vec3 q = flight.start + flight.direction * t;
                const Point2 dot = on(q.x, q.z);
                if (inside(dot)) {
                    ui.draw().panel({dot.x - 3.0f, dot.y - 3.0f, 6.0f, 6.0f}, {colors::kWhite, colors::kWhite, {}, 0.0f, 3.0f, 0.0f});
                }
            }
        }
    }
    for (std::size_t i = 0; i < vehicles_.size(); ++i) {
        if (static_cast<int>(i) != driving_) {
            const Point2 q = on(vehicles_[i].position().x, vehicles_[i].position().z);
            ui.draw().icon(vehicleIcon(vehicles_[i].kind()), q.x, q.y, 24.0f, colors::kWhite);
        }
    }
    for (const Airdrops::Drop& drop : airdrops_.list()) {
        if (!waiting && (!drop.opened() || drop.clock - drop.openedAt < 40.0f)) {
            const Point2 q = on(drop.place.x, drop.place.z);
            ui.draw().panel({q.x - 19.0f, q.y - 19.0f, 38.0f, 38.0f}, {rgb(0xC22A2E), rgb(0xC22A2E), colors::kGold, 2.5f, 19.0f, 0.0f});
            ui.draw().icon(Icon::kAirdrop, q.x, q.y, 26.0f, colors::kWhite);
        }
    }
    for (const Blip& blip : blips_) {
        const Point2 q = on(blip.place.x, blip.place.z);
        const Color red = rgb(0xFF4030).withAlpha(1.0f - blip.age / kBlipSeconds);
        ui.draw().panel({q.x - 7.0f, q.y - 7.0f, 14.0f, 14.0f}, {red, red, {}, 0.0f, 7.0f, 0.0f});
    }
    if (!waiting) {
        drawMapTargets(ui, on, [&rect](Point2 q) { return rect.contains(q); }, 30.0f);
    }
    const Vec3 at = player_.position();
    const Point2 p = on(std::clamp(at.x, -kShown, kShown), std::clamp(at.z, -kShown, kShown));
    arrow(ui.draw(), p.x, p.y, yaw_, 17.0f, rgb(0xFF5A4A));
}

// Every kind of gun has its own cross. It opens with every shot and shows how far shots can miss.
void Match::drawGunCross(Ui& ui, float x, float y) const {
    UiRenderer& draw = ui.draw();
    const Gun& gun = battle_.bag().data();
    const float perRadian = ui.height() * 0.5f / std::tan(camera_.verticalDegrees * kPi / 360.0f);
    const float jump = std::exp(-sinceShot_ * (gun.section == Section::kSMG ? 26.0f : 15.0f));
    // Red: an enemy, and the gun is strong there. Orange: an enemy, but too far for this gun.
    const float power = battle_.aimsAt();
    const Color color = power <= 0.0f ? colors::kWhite : power > 0.75f ? rgb(0xFF4636) : rgb(0xFFB03A);
    const Color ink = colors::kInk.withAlpha(0.55f);
    const Color dot = power > 0.75f ? color : rgb(0xFF5A4A);
    const auto line = [&](Rect rect) {
        draw.panel(rect.grown(1.4f), {ink, ink, {}, 0.0f, 1.5f, 0.0f});
        draw.panel(rect, {color, color, {}, 0.0f, 1.0f, 0.0f});
    };
    const auto point = [&](float size, Color c) {
        draw.panel({x - size * 0.5f - 1.3f, y - size * 0.5f - 1.3f, size + 2.6f, size + 2.6f}, {ink, ink, {}, 0.0f, size * 0.5f + 1.3f, 0.0f});
        draw.panel({x - size * 0.5f, y - size * 0.5f, size, size}, {c, c, {}, 0.0f, size * 0.5f, 0.0f});
    };
    // Part of a ring. Angles from the right, down is positive.
    const auto arc = [&](float radius, float width, float middle, float half) {
        const auto piece = [&](float inner, float outer, float reach, Color c) {
            constexpr int kParts = 10;
            for (int i = 0; i < kParts; ++i) {
                const float a = middle - reach + 2.0f * reach * static_cast<float>(i) / kParts;
                const float b = middle - reach + 2.0f * reach * static_cast<float>(i + 1) / kParts;
                draw.polygon({{x + std::cos(a) * inner, y + std::sin(a) * inner}, {x + std::cos(a) * outer, y + std::sin(a) * outer},
                              {x + std::cos(b) * outer, y + std::sin(b) * outer}, {x + std::cos(b) * inner, y + std::sin(b) * inner}}, c);
            }
        };
        piece(radius - 1.4f, radius + width + 1.4f, half + 1.4f / radius, ink);
        piece(radius, radius + width, half, color);
    };
    const float gap = 7.0f + battle_.spread() * perRadian;
    const auto sides = [&](float from, float longer, float thick, bool top) {
        line({x - from - longer, y - thick * 0.5f, longer, thick});
        line({x + from, y - thick * 0.5f, longer, thick});
        line({x - thick * 0.5f, y + from, thick, longer});
        if (top) {
            line({x - thick * 0.5f, y - from - longer, thick, longer});
        }
    };
    if (gun.section == Section::kSG) {
        // Large brackets around the place that the pellets cover: ( . )
        const float radius = gun.spread * perRadian + 6.0f + 26.0f * jump;
        arc(radius, 4.5f, 0.0f, 0.88f);
        arc(radius, 4.5f, kPi, 0.88f);
        line({x - 1.5f, y - radius - 4.0f, 3.0f, 9.0f});
        line({x - 1.5f, y + radius - 5.0f, 3.0f, 9.0f});
        point(6.0f, dot);
        return;
    }
    switch (gun.shot) {
        case Shot::kBullet:
        case Shot::kPierce: break;
        case Shot::kBeam:
        case Shot::kChain:
            for (int i = 0; i < 3; ++i) {
                arc(gap + 9.0f + 5.0f * jump, 3.0f, -kPi * 0.5f + static_cast<float>(i) * kPi * 2.0f / 3.0f, 0.62f);
            }
            point(5.0f, dot);
            return;
        case Shot::kArrow:
        case Shot::kKnife: {
            // An arrow head, with marks below for far enemies.
            const float from = 5.0f + 8.0f * jump;
            for (const float side : {-1.0f, 1.0f}) {
                draw.polygon({{x, y}, {x + side * 13.0f, y + 15.0f}, {x + side * 13.0f, y + 21.0f}, {x, y + 6.0f}}, ink);
                draw.polygon({{x, y + 1.0f}, {x + side * 11.5f, y + 15.0f}, {x + side * 11.5f, y + 19.0f}, {x, y + 5.0f}}, color);
                line({x + (side > 0.0f ? 20.0f + from : -36.0f - from), y - 1.5f, 16.0f, 3.0f});
            }
            for (int i = 0; i < 2; ++i) {
                const float half = 7.0f - 2.5f * static_cast<float>(i);
                line({x - half, y + 32.0f + 14.0f * static_cast<float>(i), half * 2.0f, 2.5f});
            }
            return;
        }
        default:
            // Things that explode or spread light: a ring as large as the danger.
            for (int i = 0; i < 4; ++i) {
                arc(26.0f + 10.0f * jump, 3.0f, kPi * (0.25f + 0.5f * static_cast<float>(i)), 0.48f);
            }
            line({x - 1.5f, y + 36.0f, 3.0f, 14.0f});
            line({x - 7.0f, y + 56.0f, 14.0f, 2.5f});
            point(5.0f, dot);
            return;
    }
    switch (gun.section) {
        case Section::kSMG:
            // Small and round, it trembles with the fast shots.
            for (int i = 0; i < 4; ++i) {
                arc(gap + 4.0f + 7.0f * jump, 3.5f, kPi * 0.5f * static_cast<float>(i), 0.42f);
            }
            point(4.0f, dot);
            break;
        case Section::kSR:
            // Without the scope only a hint: this gun wants to be aimed.
            sides(gap + 14.0f + 30.0f * jump, 26.0f, 2.0f, false);
            point(5.0f, dot);
            break;
        case Section::kDMR:
            sides(gap + 5.0f + 18.0f * jump, 12.0f, 2.2f, true);
            for (const float side : {-1.0f, 1.0f}) {
                line({x + side * (gap + 21.0f + 18.0f * jump) - 1.1f, y - 5.0f, 2.2f, 10.0f});
            }
            point(4.0f, dot);
            break;
        case Section::kLMG:
            // Thick, open above.
            sides(gap + 5.0f + 10.0f * jump, 20.0f, 4.5f, false);
            arc(gap + 14.0f + 10.0f * jump, 3.0f, kPi * 0.25f, 0.28f);
            arc(gap + 14.0f + 10.0f * jump, 3.0f, kPi * 0.75f, 0.28f);
            point(5.0f, dot);
            break;
        case Section::kPistol:
            sides(gap + 1.0f + 9.0f * jump, 9.0f, 3.5f, false);
            point(5.0f, dot);
            break;
        default:
            sides(gap + 9.0f * jump, 17.0f, 3.0f, true);
            point(4.0f, dot);
            break;
    }
}

void Match::drawCrosshair(Ui& ui) const {
    const float x = ui.width() * 0.5f;
    const float y = ui.height() * 0.5f;
    const Inventory& bag = battle_.bag();
    UiRenderer& draw = ui.draw();
    if (scoped()) {
        // The scope has its own cross.
    } else if (bag.current() == Slot::kMelee) {
        draw.panel({x - 4.0f, y - 4.0f, 8.0f, 8.0f},
                   {colors::kWhite, colors::kWhite, colors::kInk.withAlpha(0.6f), 1.5f, 4.0f, 0.0f});
    } else {
        drawGunCross(ui, x, y);
    }
    if (const float charge = battle_.charge(); charge > 0.0f) {
        const Color color = charge >= 1.0f ? colors::kGold : colors::kWhite;
        const int parts = static_cast<int>(charge * 36.0f);
        for (int i = 0; i < parts; ++i) {
            const auto point = [&](int k, float radius) {
                const float a = static_cast<float>(k) / 36.0f * 2.0f * kPi;
                return Point2{x + std::sin(a) * radius, y - std::cos(a) * radius};
            };
            draw.polygon({point(i, 40.0f), point(i, 46.0f), point(i + 1, 46.0f), point(i + 1, 40.0f)}, color);
        }
    }
    // Four strokes for a hit, red when the target goes down.
    if (const float left = 1.0f - battle_.sinceHit() / 0.24f; left > 0.0f) {
        const Color color = (battle_.lastHitDown() ? rgb(0xFF4A3A) : colors::kWhite).withAlpha(left);
        for (int i = 0; i < 4; ++i) {
            const float sx = i % 2 == 0 ? 1.0f : -1.0f;
            const float sy = i < 2 ? 1.0f : -1.0f;
            const auto at = [&](float along, float across) {
                return Point2{x + sx * (along + across), y + sy * (along - across)};
            };
            // Strong hits have strong marks.
            const float big = battle_.numbers().empty() || battle_.numbers().back().damage < 100.0f ? 1.0f : 1.7f;
            draw.polygon({at(13.0f * big, -1.6f * big), at(13.0f * big, 1.6f * big), at(29.0f * big, 1.6f * big), at(29.0f * big, -1.6f * big)}, color);
        }
    }
    const bool heals = bag.healing();
    if (heals || bag.reloading()) {
        // Beside the hero, not on him.
        const Rect bar{x + 36.0f, y + 62.0f, 220.0f, 16.0f};
        ui.title(heals ? "Healing" : "Reloading", bar.centerX(), y + 42.0f, 25.0f, colors::kWhite);
        ui.progressBar(bar, heals ? bag.healProgress() : bag.reloadProgress());
    } else if (bag.data().magazine > 0 && bag.loaded(bag.current()) == 0) {
        ui.title(bag.spare(bag.current()) > 0 ? "Reload" : "No ammo", x, y + 104.0f, 30.0f, rgb(0xFF7A6A));
    }
}

void Match::drawHits(Ui& ui, const SceneRenderer& renderer) const {
    for (const Battle::Number& number : battle_.numbers()) {
        float x = 0.0f;
        float y = 0.0f;
        if (!renderer.project(number.place + Vec3{0.0f, 0.25f + number.age * 0.7f, 0.0f}, &x, &y)) {
            continue;
        }
        const float alpha = std::min(1.0f, (0.8f - number.age) * 4.0f);
        TextStyle style;
        style.face = Face::kTitle;
        const bool strong = number.damage >= 100.0f;
        style.size = (strong ? 64.0f : number.head ? 46.0f : 36.0f) * (1.0f + 0.5f * std::max(0.0f, 1.0f - number.age * 9.0f));
        style.align = Align::kCenter;
        style.color = (strong ? rgb(0xFF6A3A) : number.head ? colors::kGoldLight : colors::kWhite).withAlpha(alpha);
        style.outline = colors::kInk.withAlpha(alpha);
        style.outlineWidth = 3.5f;
        ui.draw().text(std::to_string(static_cast<int>(number.damage + 0.5f)), x * ui.width() + 34.0f,
                       y * ui.height(), style);
    }
    // What was picked up, newest at the bottom.
    float y = ui.height() * 0.5f + (sinceKill_ < 2.6f ? 248.0f : 190.0f);
    for (auto note = battle_.notes().rbegin(); note != battle_.notes().rend(); ++note) {
        const float alpha = std::min(1.0f, (2.6f - note->age) * 2.5f);
        constexpr Icon kIcons[kLootCount] = {Icon::kRifle, Icon::kPistol, Icon::kBullet, Icon::kBullet,
                                             Icon::kGrenade, Icon::kMedkit, Icon::kCan, Icon::kBag, Icon::kScope,
                                             Icon::kSword, Icon::kBullet, Icon::kBullet, Icon::kBullet, Icon::kBullet, Icon::kBullet};
        const float width = ui.font().measure(Face::kBody, 25.0f, note->text) + 74.0f;
        const Rect box{ui.width() * 0.5f - width * 0.5f, y - 20.0f, width, 40.0f};
        const Color back = Color{9, 16, 44, 255}.withAlpha(alpha * 0.62f);
        ui.draw().panel(box, {back, back, {}, 0.0f, 6.0f, 0.0f});
        ui.draw().icon(kIcons[static_cast<std::size_t>(note->loot)], box.x + 28.0f, y, 28.0f,
                       colors::kGoldLight.withAlpha(alpha));
        ui.label(note->text, box.x + 54.0f, y, 25.0f, colors::kWhite.withAlpha(alpha));
        y += 46.0f;
    }
}

void Match::drawWeapons(Ui& ui, const Thumbnails& pictures) const {
    const Inventory& bag = battle_.bag();
    UiRenderer& draw = ui.draw();
    for (std::size_t i = 0; i < kSlotCount; ++i) {
        const auto slot = static_cast<Slot>(i);
        const Rect box = weaponBox(ui, i);
        const bool on = bag.current() == slot;
        if (on) {
            draw.glow(box, colors::kLine.withAlpha(0.55f), 12.0f, 6.0f);
        }
        draw.panel(box, {on ? Color{30, 58, 124, 225} : Color{14, 26, 66, 175},
                         on ? Color{14, 30, 78, 225} : Color{9, 16, 44, 175},
                         on ? colors::kLine.withAlpha(1.0f) : colors::kWhite.withAlpha(0.22f), on ? 3.0f : 2.0f,
                         6.0f, 0.0f});
        // The corner shows how rare it is.
        constexpr Color kGrades[] = {rgb(0xC9D4E8), rgb(0x4FB4FF), rgb(0xD25CFF), rgb(0xFFB52E)};
        const Color corner = bag.owns(slot) ? kGrades[static_cast<int>(gunOf(bag.gun(slot)).grade)] : colors::kWhite.withAlpha(0.30f);
        draw.polygon({{box.right() - 22.0f, box.y}, {box.right(), box.y}, {box.right(), box.y + 22.0f}}, corner);
    }
    // All pictures together, because every change between pictures and boxes costs time.
    for (std::size_t i = 0; i < kSlotCount; ++i) {
        const auto slot = static_cast<Slot>(i);
        const Rect box = weaponBox(ui, i);
        if (bag.owns(slot) && bag.gun(slot) != kFistsId) {
            const bool bow = gunOf(bag.gun(slot)).shot == Shot::kArrow && gunOf(bag.gun(slot)).fire == Fire::kCharge;
            const float size = !isLarge(slot) ? 74.0f : bow ? 78.0f : 164.0f;
            const Rect square{isLarge(slot) ? box.right() - size - (bow ? 44.0f : 6.0f) : box.right() - size - 4.0f,
                              isLarge(slot) ? box.y + 36.0f - size * 0.5f : box.y + 32.0f - size * 0.5f, size, size};
            pictures.drawGun(draw, square, bag.gun(slot));
        }
    }
    for (std::size_t i = 0; i < kSlotCount; ++i) {
        const auto slot = static_cast<Slot>(i);
        const Rect box = weaponBox(ui, i);
        const bool on = bag.current() == slot;
        const Color faint = colors::kWhite.withAlpha(0.25f);
        if (!bag.owns(slot)) {
            const bool large = isLarge(slot);
            draw.icon(large ? Icon::kRifle : Icon::kPistol, large ? box.right() - 92.0f : box.right() - 42.0f, box.centerY(), large ? 136.0f : 58.0f, faint);
            ui.label("Empty", box.x + (large ? 54.0f : 44.0f), box.centerY(), large ? 27.0f : 21.0f, faint, Align::kCenter);
            continue;
        }
        const Gun& gun = gunOf(bag.gun(slot));
        if (gun.magazine == 0) {
            if (bag.gun(slot) == kFistsId) {
                draw.icon(Icon::kFist, box.right() - 46.0f, box.centerY(), 54.0f, colors::kWhite);
                draw.icon(Icon::kInfinity, box.x + 34.0f, box.centerY(), 34.0f, colors::kWhite);
            } else {
                ui.label(gun.name, box.x + 10.0f, box.bottom() - 14.0f, 17.0f, colors::kWhite, Align::kLeft, Face::kTitle);
            }
            continue;
        }
        const auto rounds = [&](float x, float y, float size, float spareSize) {
            const std::string loaded = std::to_string(bag.loaded(slot));
            const bool few = bag.loaded(slot) <= gun.magazine / 5;
            ui.label(loaded, x, y, size, few ? rgb(0xFF7A6A) : colors::kWhite, Align::kLeft, Face::kTitle);
            if (gun.ammo != Ammo::kNone) {
                ui.label("/" + std::to_string(bag.spare(slot)), x + ui.font().measure(Face::kTitle, size, loaded) + 7.0f, y + size * 0.13f, spareSize,
                         colors::kWhite, Align::kLeft, Face::kTitle);
            }
        };
        const auto bar = [&](Rect rect) {
            const float part = static_cast<float>(bag.loaded(slot)) / static_cast<float>(gun.magazine);
            const Color back = colors::kWhite.withAlpha(0.22f);
            draw.panel(rect, {back, back, {}, 0.0f, 2.0f, 0.0f});
            if (part > 0.0f) {
                draw.panel({rect.x, rect.y, rect.w * std::min(1.0f, part), rect.h}, {colors::kWhite, colors::kWhite, {}, 0.0f, 2.0f, 0.0f});
            }
        };
        if (isLarge(slot)) {
            rounds(box.x + 14.0f, box.y + 27.0f, 38.0f, 23.0f);
            const bool quick = on && bag.canReload();
            ui.label(quick ? "Quick Reload" : bag.reloading() && on ? "Reloading..." : gun.name, box.x + 15.0f, box.y + 57.0f, 20.0f,
                     quick ? colors::kGoldLight : colors::kWhite, Align::kLeft, Face::kTitle);
            bar({box.x + 14.0f, box.bottom() - 11.0f, box.w - 28.0f, 5.0f});
            if (const int sight = bag.sight(slot); sight != Inventory::kNoSight) {
                // The scope that is on it.
                const Rect tag{box.right() - 50.0f, box.bottom() - 40.0f, 42.0f, 24.0f};
                draw.panel(tag, {Color{8, 14, 38, 225}, Color{8, 14, 38, 225}, colors::kGold.withAlpha(0.8f), 1.5f, 6.0f, 0.0f});
                ui.label("x" + std::to_string(sight + 1), tag.centerX(), tag.centerY(), 18.0f, colors::kGoldLight, Align::kCenter, Face::kTitle);
            }
        } else {
            rounds(box.x + 12.0f, box.y + 31.0f, 27.0f, 18.0f);
            bar({box.x + 10.0f, box.bottom() - 10.0f, box.w - 20.0f, 4.0f});
        }
    }
}

void Match::drawNearby(Ui& ui, const Thumbnails& pictures) const {
    const std::vector<std::size_t>& nearby = battle_.nearby();
    if (nearby.empty()) {
        return;
    }
    const Rect first = nearbyRow(ui, 0);
    ui.title("Tap to pick up", first.x + 8.0f, first.y - 20.0f, 23.0f, colors::kWhite, Align::kLeft);
    const Inventory& bag = battle_.bag();
    for (std::size_t i = 0; i < nearby.size(); ++i) {
        const LootItem& item = battle_.loot()[nearby[i]];
        const Rect row = nearbyRow(ui, static_cast<int>(i));
        const bool held = controls_.held(static_cast<MatchButton>(static_cast<int>(MatchButton::kPick0) + static_cast<int>(i)));
        const bool fits = bag.room(item.loot, item.amount, item.gun) > 0;
        const Color fill = held ? Color{70, 110, 190, 230} : Color{12, 22, 58, 200};
        // Rounds for the gun in the hands are green, for the other guns blue.
        if (battle_.useless(item.loot, item.amount)) {
            const Color red = rgb(0xFF4A44);
            ui.draw().panel(row, {mix(fill, red, 0.26f).withAlpha(0.84f), mix(fill, red, 0.10f).withAlpha(0.80f), red.withAlpha(0.75f), 2.5f, 7.0f, 0.0f});
            ui.draw().panel({row.x + 2.0f, row.y + 6.0f, 5.0f, row.h - 12.0f}, {red, red, {}, 0.0f, 2.5f, 0.0f});
            continue;
        }
        const int mine = battle_.fits(item.loot, item.amount);
        if (mine > 0) {
            const Color tone = mine == 2 ? rgb(0x3CE07A) : rgb(0x3FA8FF);
            const float beat = mine == 2 && fits ? 0.5f + 0.5f * std::sin(played_ * 5.0f) : 0.0f;
            if (beat > 0.0f) {
                ui.draw().glow(row, tone.withAlpha(0.16f + 0.16f * beat), 14.0f, 7.0f);
            }
            ui.draw().panel(row, {mix(fill, tone, 0.34f).withAlpha(0.88f), mix(fill, tone, 0.10f).withAlpha(0.84f), tone.withAlpha(fits ? 0.95f : 0.40f), 2.5f, 7.0f, 0.0f});
            ui.draw().panel({row.x + 2.0f, row.y + 6.0f, 5.0f, row.h - 12.0f}, {tone, tone, {}, 0.0f, 2.5f, 0.0f});
            continue;
        }
        ui.draw().panel(row, {fill, fill, fits ? colors::kLine.withAlpha(0.65f) : colors::kWhite.withAlpha(0.18f),
                              2.0f, 7.0f, 0.0f});
    }
    // All pictures together, because every change between pictures and boxes costs time.
    for (std::size_t i = 0; i < nearby.size(); ++i) {
        const LootItem& item = battle_.loot()[nearby[i]];
        const Rect row = nearbyRow(ui, static_cast<int>(i));
        const Rect square{row.x + 4.0f, row.y + 1.0f, 54.0f, 54.0f};
        const float opacity = battle_.useless(item.loot, item.amount) ? 0.38f : bag.room(item.loot, item.amount, item.gun) > 0 ? 1.0f : 0.45f;
        if (item.loot == Loot::kBackpack) {
            pictures.drawPack(ui.draw(), square, packDesign_, item.amount, opacity);
        } else if (isGun(item.loot)) {
            pictures.drawGun(ui.draw(), square, item.gun < 0 ? firstGunOf(item.loot) : item.gun, opacity);
        } else if (item.loot == Loot::kScope) {
            pictures.drawScope(ui.draw(), square, item.amount, opacity);
        } else {
            pictures.draw(ui.draw(), square, item.loot, opacity);
        }
    }
    for (std::size_t i = 0; i < nearby.size(); ++i) {
        const LootItem& item = battle_.loot()[nearby[i]];
        const Rect row = nearbyRow(ui, static_cast<int>(i));
        const bool weapon = isGun(item.loot);
        const bool scope = item.loot == Loot::kScope;
        const bool pack = item.loot == Loot::kBackpack;
        const bool fits = bag.room(item.loot, item.amount, item.gun) > 0;
        const int mine = battle_.fits(item.loot, item.amount);
        const bool useless = battle_.useless(item.loot, item.amount);
        if (useless) {
            drawNoSign(ui.draw(), row.x + 46.0f, row.bottom() - 14.0f, 11.0f);
        }
        const Color ink = useless ? rgb(0xFFB4AE) : !fits ? colors::kSoft.withAlpha(0.65f) : mine == 2 ? rgb(0xA8FFC8) : mine == 1 ? rgb(0xBFE2FF) : colors::kWhite;
        std::string right;
        if (!fits) {
            right = weapon ? "Owned" : pack ? "Worse" : scope ? "Have 2" : "Full";
        } else if (pack) {
            right = "Lv." + std::to_string(item.amount);
        } else if (scope) {
            right = "x" + std::to_string(Inventory::scopeOf(item.amount) + 1);
        } else if (!weapon) {
            right = "x" + std::to_string(item.amount);
        }
        float free = row.w - 74.0f;
        if (!right.empty()) {
            ui.label(right, row.right() - 14.0f, row.centerY(), 23.0f, fits ? colors::kGoldLight : rgb(0xFF8A80),
                     Align::kRight);
            free -= ui.font().measure(Face::kBody, 23.0f, right) + 14.0f;
        }
        const float width = ui.font().measure(Face::kBody, 24.0f, lootName(item.loot, item.gun));
        ui.label(lootName(item.loot, item.gun), row.x + 64.0f, row.centerY(), 24.0f * std::min(1.0f, free / width), ink);
    }
}

void Match::drawHealth(Ui& ui) const {
    const Inventory& bag = battle_.bag();
    const float middle = ui.width() * 0.5f;
    UiRenderer& draw = ui.draw();
    const auto bar = [&](const char* name, float size, Rect rect, float part, Color high, Color low) {
        draw.panel(rect.grown(3.0f), {Color{9, 16, 44, 190}, Color{9, 16, 44, 190},
                                      colors::kWhite.withAlpha(0.55f), 2.0f, 6.0f, 0.0f});
        const float width = rect.w * std::clamp(part, 0.0f, 1.0f);
        if (width > 3.0f) {
            draw.panel({rect.x, rect.y, width, rect.h}, {high, low, {}, 0.0f, 3.5f, 0.0f});
        }
        ui.title(name, rect.x - 16.0f, rect.centerY(), size, colors::kWhite, Align::kRight);
    };
    const float health = bag.health() / Inventory::kFullHealth;
    const float shown = shownHealth_ / Inventory::kFullHealth;
    const bool weak = health < 0.30f;
    const Rect rect{middle - 210.0f, 822.0f, 420.0f, 24.0f};
    if (sinceGain_ < 1.4f) {
        // Healed: green light around the bar and the number that was added.
        const float left = 1.0f - sinceGain_ / 1.4f;
        draw.glow(rect.grown(4.0f), colors::kGreen.withAlpha(0.85f * left), 34.0f, 8.0f);
        const float up = 40.0f * (1.0f - left * left);
        ui.title("+" + std::to_string(static_cast<int>(gain_ + 0.5f)) + " HP", rect.centerX(), rect.y - 30.0f - up,
                 44.0f + 14.0f * std::max(0.0f, 1.0f - sinceGain_ * 6.0f), colors::kGreen.withAlpha(std::min(1.0f, left * 2.0f)));
    }
    // The change is seen as a second color: green was added, red was lost.
    bar("HP", 25.0f, rect, std::max(health, shown), rgb(health > shown ? 0x4FE08A : 0xFF5A4A),
        rgb(health > shown ? 0x22B36B : 0xC01822));
    bar("HP", 25.0f, rect, std::min(health, shown), weak ? rgb(0xFF8A70) : rgb(0xF4FFF6), weak ? rgb(0xE5202B) : rgb(0x7FE6A2));
    bar("EP", 19.0f, {middle - 210.0f, 858.0f, 420.0f, 11.0f}, bag.energy() / Inventory::kFullEnergy,
        rgb(0xFFE36B), rgb(0xFFAE00));
    char text[24];
    std::snprintf(text, sizeof(text), "%d / %d", static_cast<int>(std::ceil(bag.health())),
                  static_cast<int>(Inventory::kFullHealth));
    ui.label(text, rect.centerX(), rect.centerY(), 20.0f, weak ? colors::kWhite : colors::kInk, Align::kCenter);

    // Red edges after damage.
    if (const float left = 1.0f - battle_.sinceHurt() / 0.7f; left > 0.0f) {
        const float w = ui.width();
        const float h = ui.height();
        const Color red = rgb(0xE5202B).withAlpha(0.45f * left);
        draw.glow({0.0f, -40.0f, w, 40.0f}, red, 130.0f);
        draw.glow({0.0f, h, w, 40.0f}, red, 130.0f);
        draw.glow({-40.0f, 0.0f, 40.0f, h}, red, 130.0f);
        draw.glow({w, 0.0f, 40.0f, h}, red, 130.0f);
        // Where it came from.
        const int by = battle_.lastHurtBy();
        if (by > 0 && battle_.sinceHurt() < 0.7f) {
            const Vec3 to = bots_.list()[static_cast<std::size_t>(by - 1)].body.position() - player_.position();
            const float a = std::atan2(to.x, -to.z) - yaw_;
            const auto at = [&](float turn, float radius) {
                return Point2{w * 0.5f + std::sin(a + turn) * radius, h * 0.5f - std::cos(a + turn) * radius};
            };
            for (int i = -4; i < 4; ++i) {
                const float t0 = static_cast<float>(i) * 0.07f;
                const float t1 = t0 + 0.07f;
                draw.polygon({at(t0, 168.0f), at(t0, 186.0f), at(t1, 186.0f), at(t1, 168.0f)},
                             rgb(0xFF3A2A).withAlpha(left * (1.0f - std::fabs(t0 + 0.035f) * 2.4f)));
            }
        }
    }
    if (phase_ == Phase::kPlaying && !inZone_ && !finished()) {
        const Color blue = rgb(0x2C7BE8).withAlpha(0.30f);
        draw.glow({-40.0f, 0.0f, 40.0f, ui.height()}, blue, 200.0f);
        draw.glow({ui.width(), 0.0f, 40.0f, ui.height()}, blue, 200.0f);
    }
}

void Match::drawStatus(Ui& ui) const {
    const float middle = ui.width() * 0.5f;
    const float half = compassHalf(ui);
    UiRenderer& draw = ui.draw();
    const auto pill = [&](float x, Icon icon, int number, Color color, const char* name) {
        const Rect box{x, 14.0f, 132.0f, 58.0f};
        draw.panel(box, {Color{9, 16, 44, 160}, Color{9, 16, 44, 160}, {}, 0.0f, 6.0f, 0.0f});
        if (icon != Icon::kCount) {
            draw.icon(icon, box.x + 28.0f, box.centerY(), 34.0f, color);
        }
        ui.label(std::to_string(number), box.x + 82.0f, box.y + 24.0f, 32.0f, colors::kWhite, Align::kCenter, Face::kTitle);
        ui.label(name, box.x + 82.0f, box.y + 47.0f, 15.0f, colors::kSoft, Align::kCenter);
    };
    if (phase_ == Phase::kWaiting) {
        pill(middle + half + 10.0f, Icon::kTarget, battle_.knockedDown(), rgb(0xFF7A6A), "TARGETS");
        drawWaiting(ui);
        return;
    }
    pill(middle - half - 142.0f, Icon::kPerson, fightersAlive(), colors::kGreen, "ALIVE");
    pill(middle + half + 10.0f, Icon::kCount, kills_, colors::kWhite, "KILLS");
    // It jumps when the number goes up.
    draw.art(Art::kKnockout, middle + half + 39.0f, 42.0f, 50.0f * (1.0f + 0.35f * std::exp(-sinceKill_ * 6.0f)));
    if (player_.travel() == Travel::kPlane) {
        return;
    }
    const int left = std::max(0, static_cast<int>(std::ceil(zone_.secondsLeft())));
    char text[64];
    std::snprintf(text, sizeof(text), "%s %d:%02d", zone_.shrinking() ? "Zone is closing" : "Zone closes in", left / 60, left % 60);
    const Color color = zone_.shrinking() ? rgb(0xFF8A70) : colors::kWhite;
    const float width = ui.font().measure(Face::kBody, 23.0f, text) + 40.0f;
    if (!zone_.finished() && !lensOpen()) {
        // Marks for noises are right below the compass.
        const float top = onFeet() || driving_ >= 0 ? 122.0f : 78.0f;
        draw.panel({middle - width * 0.5f, top, width, 36.0f}, {Color{9, 16, 44, 150}, Color{9, 16, 44, 150}, {}, 0.0f, 6.0f, 0.0f});
        ui.label(text, middle, top + 18.0f, 23.0f, color, Align::kCenter);
    }
    if (!inZone_ && onFeet() && !eliminated_) {
        const float far = zone_.now().outside(player_.position());
        std::snprintf(text, sizeof(text), "You are outside! %d m to the zone", static_cast<int>(far + 1.0f));
        ui.title(text, middle, 326.0f, 34.0f, rgb(0xFF7A6A));
    }
}

// While all are on the waiting island: the time that is left, and who is here.
void Match::drawWaiting(Ui& ui) const {
    UiRenderer& draw = ui.draw();
    const float middle = ui.width() * 0.5f;
    const int left = std::max(0, static_cast<int>(std::ceil(waitLeft_)));
    const int here = bots_.joined() + 1;
    const int all = Bots::kCount + 1;
    const Rect box{middle - 190.0f, 82.0f, 380.0f, 104.0f};
    const Color back = Color{9, 16, 44, 175};
    draw.panel(box, {back, Color{9, 16, 44, 120}, colors::kWhite.withAlpha(0.20f), 1.5f, 8.0f, 0.0f});
    ui.label(left > 0 ? "MATCH STARTS IN" : "GET READY", box.x + 22.0f, 108.0f, 21.0f, colors::kSoft, Align::kLeft, Face::kTitle);
    char text[16];
    std::snprintf(text, sizeof(text), "%02d:%02d", left / 60, left % 60);
    ui.label(text, box.right() - 22.0f, 112.0f, 42.0f, left <= 5 ? rgb(0xFF7A5A) : colors::kGoldLight, Align::kRight, Face::kTitle);
    // One small light for every place in the match.
    const float step = (box.w - 44.0f) / static_cast<float>(all);
    const int people = net_ != nullptr ? net_->humans() : 1;
    for (int i = 0; i < all; ++i) {
        const Color c = i < people ? rgb(0x6CF08E) : i < here ? colors::kGoldLight : colors::kWhite.withAlpha(0.20f);
        draw.panel({box.x + 22.0f + step * static_cast<float>(i), 138.0f, step - 3.0f, 9.0f}, {c, c, {}, 0.0f, 2.0f, 0.0f});
    }
    draw.icon(Icon::kPerson, box.x + 32.0f, 166.0f, 22.0f, colors::kWhite);
    ui.label("Players " + std::to_string(here) + " / " + std::to_string(all), box.x + 50.0f, 166.0f, 21.0f, colors::kWhite);
    ui.label(net_ == nullptr ? std::string(here < all ? "Waiting..." : "All here") : std::to_string(people) + (people == 1 ? " real player" : " real players"), box.right() - 22.0f, 166.0f, 21.0f,
             net_ == nullptr ? colors::kSoft : rgb(0x6CF08E), Align::kRight);
    if (left >= 1 && left <= 5) {
        // The last seconds, large. Every number falls onto the screen.
        const float in = static_cast<float>(left) - waitLeft_;
        const float size = 150.0f * (1.0f + 0.9f * std::exp(-in * 11.0f));
        const float alpha = std::clamp(in * 9.0f, 0.0f, 1.0f) * std::clamp((1.0f - in) * 4.0f, 0.0f, 1.0f);
        ui.title(std::to_string(left), middle, 300.0f, size, colors::kGoldLight.withAlpha(alpha));
    }
}

// The sign for a knockout of the player: it falls into the picture, shines, and goes.
void Match::drawKnockout(Ui& ui) const {
    constexpr float kShown = 2.6f;
    if (sinceKill_ >= kShown) {
        return;
    }
    UiRenderer& draw = ui.draw();
    const float t = sinceKill_;
    const float alpha = std::clamp(t * 10.0f, 0.0f, 1.0f) * std::clamp((kShown - t) * 3.0f, 0.0f, 1.0f);
    const float x = ui.width() * 0.5f;
    const float y = 566.0f;
    const Color fire = lastKillHead_ ? rgb(0xFFB020) : rgb(0xFF3A2A);
    draw.setLight(true);
    draw.glow({x - 14.0f, y - 14.0f, 28.0f, 28.0f}, fire.withAlpha(alpha * (0.30f + 0.5f * std::exp(-t * 5.0f))), 90.0f, 14.0f);
    // Two streaks of light run to the sides.
    const float run = 1.0f - std::exp(-t * 7.0f);
    for (const float side : {-1.0f, 1.0f}) {
        const float from = x + side * 52.0f;
        const float to = from + side * 190.0f * run;
        const Color none = fire.withAlpha(0.0f);
        const Color full = fire.withAlpha(alpha * 0.75f);
        draw.quad({{from, y - 2.5f}, {to, y - 0.5f}, {to, y + 0.5f}, {from, y + 2.5f}}, {full, none, none, full});
    }
    draw.setLight(false);
    draw.art(lastKillHead_ ? Art::kHeadshot : Art::kKnockout, x, y, 104.0f * (1.0f + 1.1f * std::exp(-t * 13.0f)), alpha);
    ui.title((lastKillDown_ ? "You knocked down  " : lastKillHead_ ? "Headshot!  " : "You knocked out  ") + lastVictim_, x, y + 64.0f, 25.0f, colors::kWhite.withAlpha(alpha));
    ui.title(lastKillDown_ ? std::string("Friends can still help") : std::to_string(kills_) + (kills_ == 1 ? " KILL" : " KILLS"), x, y + 94.0f, 30.0f, mix(fire, colors::kWhite, 0.25f).withAlpha(alpha));
}

// The ping itself is at the bottom of the screen, see Game::drawNetLine.
void Match::drawConnection(Ui& ui) const {
    if (net_ != nullptr && !open_ && !finished()) {
        ui.title("Connection lost. Trying again...", ui.width() * 0.5f, 286.0f, 34.0f, rgb(0xFF8A70));
    }
}

void Match::drawFeed(Ui& ui) const {
    float y = 284.0f;
    for (const Feed& line : feed_) {
        const float alpha = std::min(1.0f, (6.0f - line.age) * 2.0f);
        const float size = 22.0f;
        const float byWidth = ui.font().measure(Face::kBody, size, line.by);
        const float width = byWidth + ui.font().measure(Face::kBody, size, line.victim) + 126.0f;
        const Rect box{ui.right() - width - 4.0f, y - 16.0f, width, 32.0f};
        const Color back = (line.mine == 1 ? Color{120, 84, 10, 255} : line.mine == 2 ? Color{120, 20, 24, 255} : Color{9, 16, 44, 255})
                               .withAlpha(alpha * 0.66f);
        ui.draw().panel(box, {back, back, {}, 0.0f, 5.0f, 0.0f});
        ui.label(line.by, box.x + 14.0f, y, size, (line.mine == 1 ? colors::kGoldLight : colors::kWhite).withAlpha(alpha));
        ui.draw().icon(line.icon, box.x + byWidth + 42.0f, y, 32.0f, colors::kSoft.withAlpha(alpha));
        ui.draw().art(line.head ? Art::kHeadshot : Art::kKnockout, box.x + byWidth + 82.0f, y, 40.0f, alpha);
        ui.label(line.victim, box.right() - 14.0f, y, size, (line.mine == 2 ? colors::kGoldLight : colors::kWhite).withAlpha(alpha),
                 Align::kRight);
        y += 37.0f;
    }
}

void Match::drawTeam(Ui& ui, const SceneRenderer& renderer) const {
    for (const Bot& bot : bots_.list()) {
        if (bot.team != 0 || !bot.alive || !bot.there || &bot == watched() || bot.body.travel() == Travel::kPlane) {
            continue;
        }
        float x = 0.0f;
        float y = 0.0f;
        if (!renderer.project(bot.body.position() + Vec3{0.0f, 2.15f, 0.0f}, &x, &y)) {
            continue;
        }
        const float far = length(bot.body.position() - seen().position());
        if (bot.knock.on) {
            // Seen from far: somebody needs help, and how long there is time.
            const float left = std::clamp(bot.bag.health() / Inventory::kLowHealth, 0.0f, 1.0f);
            const float beat = 0.5f + 0.5f * std::sin(played_ * 8.0f);
            const float cx = x * ui.width();
            const float cy = y * ui.height();
            const Rect sign{cx - 22.0f, cy - 66.0f, 44.0f, 44.0f};
            ui.draw().glow(sign, rgb(0xFF2A2A).withAlpha(0.35f + 0.35f * beat), 22.0f, 22.0f);
            ui.draw().panel(sign, {rgb(0xF04040), rgb(0xA81020), colors::kWhite, 2.5f, 22.0f, 0.0f});
            ui.draw().icon(Icon::kMedkit, cx, cy - 44.0f, 30.0f, colors::kWhite);
            ui.draw().panel({cx - 46.0f, cy + 14.0f, 92.0f, 8.0f}, {Color{0, 0, 0, 170}, Color{0, 0, 0, 170}, {}, 0.0f, 4.0f, 0.0f});
            ui.draw().panel({cx - 45.0f, cy + 15.0f, 90.0f * left, 6.0f}, {rgb(0xFF6A5A), rgb(0xE5202B), {}, 0.0f, 3.0f, 0.0f});
            ui.title(bot.name + "  " + std::to_string(static_cast<int>(far)) + " m", cx, cy, 22.0f, rgb(0xFF8A7A));
            continue;
        }
        ui.title(bot.name + "  " + std::to_string(static_cast<int>(far)) + " m", x * ui.width(), y * ui.height(), 22.0f, colors::kGreen);
        if (net_ != nullptr && talk_ != nullptr && talk_->speaks(net_->slotOf(static_cast<int>(&bot - bots_.list().data()) + 1))) {
            ui.draw().icon(Icon::kSpeaker, x * ui.width(), y * ui.height() - 32.0f, 34.0f, colors::kGreen);
        }
    }
}

// Above the stick: a lock that keeps the player running.
void Match::drawRunLock(Ui& ui) const {
    const bool locked = controls_.runLocked();
    if ((!locked && !controls_.nearLock()) || (!onFeet() && player_.travel() != Travel::kSwimming)) {
        return;
    }
    UiRenderer& draw = ui.draw();
    const Point2 at = controls_.lockCenter();
    const float r = controls_.stickRadius();
    const bool on = locked || controls_.onLock();
    const float beat = 0.5f + 0.5f * std::sin(played_ * 7.0f);
    const Color light = on ? colors::kGoldLight : colors::kWhite;
    if (!on) {
        // Arrows from the stick up to the lock.
        for (int i = 0; i < 3; ++i) {
            const float y = at.y + r * (0.95f - 0.24f * static_cast<float>(i));
            const float run = std::fmod(played_ * 3.0f + static_cast<float>(i) * -0.33f + 3.0f, 1.0f);
            const Color c = light.withAlpha(0.35f + 0.55f * (1.0f - run));
            draw.polygon({{at.x, y - 9.0f}, {at.x - 17.0f, y + 6.0f}, {at.x - 17.0f, y + 14.0f}, {at.x, y - 1.0f}}, c);
            draw.polygon({{at.x, y - 9.0f}, {at.x, y - 1.0f}, {at.x + 17.0f, y + 14.0f}, {at.x + 17.0f, y + 6.0f}}, c);
        }
    }
    const float k = r * (on ? 0.50f : 0.44f);
    const Rect circle{at.x - k, at.y - k, k * 2.0f, k * 2.0f};
    if (on) {
        draw.glow(circle, colors::kGold.withAlpha(0.35f + 0.25f * beat), 26.0f, k);
    }
    const Color fill = on ? Color{120, 84, 10, 215} : Color{9, 16, 44, 180};
    draw.panel(circle, {fill, fill, light, on ? 4.0f : 3.0f, k, 0.0f});
    draw.icon(locked ? Icon::kRun : Icon::kLock, at.x, at.y, k * 1.2f, light);
    if (on) {
        ui.title(locked ? "RUN LOCKED" : "LET GO TO LOCK", at.x, at.y + k + 20.0f, 21.0f, light);
    }
    if (locked) {
        draw.icon(Icon::kLock, at.x + k * 0.75f, at.y + k * 0.70f, k * 0.72f, colors::kGoldLight);
        ui.label("touch the stick to stop", controls_.stickCenter().x, controls_.stickCenter().y + r + 18.0f, 19.0f, colors::kWhite, Align::kCenter);
    }
}

// Around the fire button: how far the grenade will go.
void Match::drawBombPower(Ui& ui) const {
    if (!bombOn_) {
        return;
    }
    UiRenderer& draw = ui.draw();
    for (const MatchControls::Button& button : controls_.buttons()) {
        if (button.id != MatchButton::kFire) {
            continue;
        }
        const float r = button.radius + 13.0f;
        constexpr int kParts = 40;
        const float part = throwing_ ? bombPower_ : 0.0f;
        for (int i = 0; i < kParts; ++i) {
            const float a = (static_cast<float>(i) + 0.08f) / kParts * 2.0f * kPi;
            const float b = (static_cast<float>(i) + 0.92f) / kParts * 2.0f * kPi;
            const bool full = static_cast<float>(i) < part * kParts;
            const float t = static_cast<float>(i) / kParts;
            const Color color = full ? mix(rgb(0x7CFF9E), rgb(0xFF4A2A), t) : Color{9, 16, 44, 130};
            const auto on = [&](float angle, float radius) { return Point2{button.x + std::sin(angle) * radius, button.y - std::cos(angle) * radius}; };
            draw.quad({on(a, r - 6.0f), on(b, r - 6.0f), on(b, r + 6.0f), on(a, r + 6.0f)}, {color, color, color, color});
        }
        if (throwing_ && battle_.throwReach() > 0.0f) {
            ui.title(std::to_string(static_cast<int>(battle_.throwReach() + 0.5f)) + " m", button.x, button.y - r - 30.0f, 34.0f, colors::kGoldLight);
        } else {
            ui.title("HOLD: THROW FAR", button.x, button.y - r - 24.0f, 21.0f, colors::kWhite);
        }
    }
}

// Next to the small map: how the own team is doing.
void Match::drawTeamList(Ui& ui) const {
    if (teamSize_ < 2) {
        return;
    }
    UiRenderer& draw = ui.draw();
    const float x = ui.left() + 262.0f;
    float y = 98.0f;
    int there = eliminated_ ? 0 : 1;
    int all = 1;
    for (const Bot& bot : bots_.list()) {
        all += bot.team == 0 ? 1 : 0;
        there += bot.team == 0 && bot.alive ? 1 : 0;
    }
    ui.title((teamSize_ == 2 ? "DUO " : "SQUAD ") + std::to_string(there) + "/" + std::to_string(all), x + 2.0f, y, 21.0f, there == all ? colors::kGreen : colors::kGoldLight, Align::kLeft);
    y += 18.0f;
    int number = 1;
    const auto row = [&](const std::string& name, float health, bool alive, const Knock& knock) {
        constexpr Color kNumbers[] = {{255, 196, 48, 255}, {79, 224, 138, 255}, {88, 188, 255, 255}, {255, 122, 176, 255}};
        const Rect box{x, y, 206.0f, 36.0f};
        const Color back{9, 16, 44, 150};
        draw.panel(box, {back, back, {}, 0.0f, 5.0f, 0.0f});
        const Color color = alive ? kNumbers[(number - 1) % 4] : colors::kSoft.withAlpha(0.5f);
        draw.panel({box.x + 6.0f, box.y + 7.0f, 22.0f, 22.0f}, {color, color, {}, 0.0f, 11.0f, 0.0f});
        ui.label(std::to_string(number), box.x + 17.0f, box.y + 18.0f, 17.0f, colors::kInk, Align::kCenter, Face::kTitle);
        const float size = 18.0f * std::min(1.0f, 160.0f / std::max(1.0f, ui.font().measure(Face::kBody, 18.0f, name)));
        ui.label(name, box.x + 36.0f, box.y + 13.0f, size, alive ? colors::kWhite : colors::kSoft.withAlpha(0.6f));
        const Rect bar{box.x + 36.0f, box.y + 25.0f, 160.0f, 6.0f};
        draw.panel(bar, {Color{0, 0, 0, 150}, Color{0, 0, 0, 150}, {}, 0.0f, 3.0f, 0.0f});
        const float part = alive ? std::clamp(health / (knock.on ? Inventory::kLowHealth : Inventory::kFullHealth), 0.0f, 1.0f) : 0.0f;
        if (alive && knock.on) {
            ui.label(knock.helper >= 0 ? "HELP" : "DOWN", box.right() - 8.0f, box.y + 13.0f, 15.0f, knock.helper >= 0 ? colors::kGreen : rgb(0xFF8A7A), Align::kRight, Face::kTitle);
        }
        if (part > 0.02f) {
            const Color full = part < 0.3f || knock.on ? rgb(0xFF5A4A) : rgb(0x7FE6A2);
            draw.panel({bar.x, bar.y, bar.w * part, bar.h}, {full, full, {}, 0.0f, 3.0f, 0.0f});
        }
        ++number;
        y += 40.0f;
    };
    row("You", battle_.bag().health(), !eliminated_, knock_);
    for (const Bot& bot : bots_.list()) {
        if (bot.team == 0) {
            row(bot.name, bot.bag.health(), bot.alive, bot.knock);
        }
    }
}

void Match::drawBagBar(Ui& ui, Rect bar, float textSize, float opacity) const {
    UiRenderer& draw = ui.draw();
    const float part = std::clamp(bagShown_, 0.0f, 1.0f);
    const bool full = part > 0.965f;
    // Green, then gold, then red.
    const Color calm = rgb(0x3CE07A), busy = rgb(0xFFC23C), hot = rgb(0xFF3B3B);
    const Color tone = full ? hot : part < 0.60f ? mix(calm, busy, part / 0.60f * 0.55f) : mix(mix(calm, busy, 0.55f), rgb(0xFF7A2E), (part - 0.60f) / 0.365f);
    const float beat = 0.5f + 0.5f * std::sin(played_ * 7.0f);
    const float round = bar.h * 0.5f;
    if (full || bagPulse_ > 0.0f) {
        draw.glow(bar, tone.withAlpha(opacity * (full ? 0.25f + 0.45f * beat : 0.55f * bagPulse_)), 14.0f, round);
    }
    draw.panel(bar.grown(2.0f), {Color{6, 10, 28, 255}.withAlpha(0.80f * opacity), Color{6, 10, 28, 255}.withAlpha(0.80f * opacity),
                                 mix(colors::kWhite, tone, full ? 1.0f : 0.35f).withAlpha((full ? 0.6f + 0.4f * beat : 0.55f) * opacity), 1.5f, round + 2.0f, 0.0f});
    const float width = std::max(part > 0.004f ? bar.h : 0.0f, bar.w * part);
    if (width > 0.0f) {
        draw.panel({bar.x, bar.y, width, bar.h}, {mix(tone, colors::kWhite, 0.38f + 0.4f * bagPulse_).withAlpha(opacity), tone.withAlpha(opacity), {}, 0.0f, round, 0.0f});
        // A light runs along it.
        const float run = std::fmod(played_ * 0.55f, 1.6f);
        const float wide = std::min(bar.h * 1.3f, width);
        const float at = bar.x + (width - wide) * run;
        if (run < 1.0f && width > bar.h * 1.5f) {
            draw.panel({at, bar.y + bar.h * 0.14f, wide, bar.h * 0.34f}, {colors::kWhite.withAlpha(0.55f * opacity), colors::kWhite.withAlpha(0.15f * opacity), {}, 0.0f, bar.h * 0.17f, 0.0f});
        }
    }
    TextStyle style;
    style.face = Face::kTitle;
    style.size = textSize;
    style.align = Align::kCenter;
    style.color = (full ? mix(colors::kWhite, rgb(0xFFD0C8), beat) : colors::kWhite).withAlpha(opacity);
    style.outline = colors::kInk.withAlpha(opacity);
    style.outlineWidth = 0.10f;
    draw.text(full ? "FULL" : std::to_string(static_cast<int>(part * 100.0f + 0.5f)) + "%", bar.centerX(), bar.centerY(), style);
}

void Match::drawControls(Ui& ui, const SceneRenderer& renderer, const MatchModels& models) const {
    if (flash_ > 0.0f) {
        const Color white = colors::kWhite.withAlpha(flash_);
        ui.draw().panel({-10.0f, -10.0f, ui.width() + 20.0f, ui.height() + 20.0f}, {white, white});
    }
    drawFeed(ui);
    if (eliminated_) {
        if (watching()) {
            drawTeam(ui, renderer);
            drawTeamList(ui);
            drawStatus(ui);
            drawMiniMap(ui, models.world.mapPicture());
            drawWatching(ui, models);
            drawTalk(ui);
        } else {
            drawEnder(ui);
        }
        return;
    }
    if (scoped()) {
        drawScope(ui);
    }
    drawTeam(ui, renderer);
    drawTeamList(ui);
    drawStatus(ui);
    if (scoped()) {
        drawSights(ui);
    }
    if (armsFree()) {
        drawCrosshair(ui);
        drawHits(ui, renderer);
        drawWeapons(ui, models.pictures);
        drawNearby(ui, models.pictures);
    }
    if (driving_ >= 0) {
        drawSpeed(ui);
        drawHits(ui, renderer);
    }
    if (knock_.on) {
        drawKnocked(ui);
    } else if (onFeet() || player_.travel() == Travel::kSwimming || driving_ >= 0) {
        drawHealth(ui);
    }
    drawCompass(ui);
    drawNoises(ui);
    drawKnockout(ui);
    drawConnection(ui);
    drawDropMarks(ui, renderer);
    drawTargetSigns(ui, renderer);
    drawMiniMap(ui, (phase_ == Phase::kWaiting ? models.waiting : models.world).mapPicture());
    UiRenderer& draw = ui.draw();

    drawHelping(ui);
    const bool steers = player_.travel() != Travel::kPlane && !knock_.on;
    if (steers) {
        const Point2 center = controls_.stickCenter();
        const float r = controls_.stickRadius();
        const float opacity = layout_.opacity(MatchButton::kStick);
        const Color back = Color{9, 16, 44, 255}.withAlpha(0.35f * opacity);
        draw.panel({center.x - r, center.y - r, r * 2.0f, r * 2.0f},
                   {back, back, colors::kWhite.withAlpha(0.55f * opacity), 3.0f, r, 0.0f});
        const Point2 knob = controls_.stickKnob();
        const Color color = colors::kWhite.withAlpha((player_.sprinting() ? 1.0f : 0.85f) * opacity);
        const float k = r * 0.373f;
        draw.panel({knob.x - k, knob.y - k, k * 2.0f, k * 2.0f}, {color, color, {}, 0.0f, k, 0.0f});
    }

    const Inventory& bag = battle_.bag();
    for (const MatchControls::Button& button : controls_.buttons()) {
        int count = -1;       // small number at the button
        bool useful = true;
        float iconSize = 1.18f;
        Icon icon = Icon::kPause;
        bool on = false;
        switch (button.id) {
            case MatchButton::kNone:
            case MatchButton::kWatchBack:
            case MatchButton::kWatchNext:
            case MatchButton::kWatchEnd:
            case MatchButton::kFollow0:        // drawn with the name of the friend
            case MatchButton::kFollow1:
            case MatchButton::kFollow2:
            case MatchButton::kHelp:           // drawn with the time that it takes
            case MatchButton::kMap: continue;  // the small map is its own button
            case MatchButton::kPause: icon = Icon::kPause; break;
            case MatchButton::kJump: icon = Icon::kJump; break;
            case MatchButton::kCrouch:
                icon = Icon::kCrouch;
                on = player_.stance() == Stance::kCrouch;
                break;
            case MatchButton::kProne:
                icon = Icon::kProne;
                on = player_.stance() == Stance::kProne;
                break;
            case MatchButton::kSprint:
                if (controls_.nearLock() || controls_.runLocked()) {
                    continue;  // the lock is there now
                }
                icon = Icon::kRun;
                on = sprintOn_ || controls_.wantsSprint();
                break;
            case MatchButton::kAct: icon = player_.travel() == Travel::kPlane ? Icon::kStar : Icon::kSword; on = true; break;
            case MatchButton::kDrive:
                icon = nearVehicle_ >= 0 ? vehicleIcon(vehicles_[static_cast<std::size_t>(nearVehicle_)].kind()) : Icon::kTurtle;
                on = true;
                break;
            case MatchButton::kDoor:
                icon = Icon::kDoor;
                on = true;
                break;
            case MatchButton::kExit: icon = Icon::kExit; break;
            case MatchButton::kHorn: icon = Icon::kHorn; break;
            case MatchButton::kBrake: break;  // a word instead of a picture
            case MatchButton::kZoom: icon = Icon::kScope; on = bag.sight() > 0; break;
            case MatchButton::kRifle:
            case MatchButton::kRifle2:
            case MatchButton::kPistol:
            case MatchButton::kFists: continue;  // drawn with their ammo
            case MatchButton::kStick:
            case MatchButton::kPick0:
            case MatchButton::kPick1:
            case MatchButton::kPick2:
            case MatchButton::kPick3:
            case MatchButton::kPick4:
            case MatchButton::kPick5: continue;  // drawn as a list
            case MatchButton::kSight0:
            case MatchButton::kSight1:
            case MatchButton::kSight2:
            case MatchButton::kSight3:
            case MatchButton::kSight4:
            case MatchButton::kSight5:
            case MatchButton::kSight6:
            case MatchButton::kSight7: continue;  // drawn with the lens
            case MatchButton::kDance:
            case MatchButton::kChat:
            case MatchButton::kMic:
            case MatchButton::kListen:
            case MatchButton::kPanelClose:
            case MatchButton::kRange0:
            case MatchButton::kRange1:
            case MatchButton::kRange2:
            case MatchButton::kDance0:
            case MatchButton::kDance1:
            case MatchButton::kDance2:
            case MatchButton::kDance3:
            case MatchButton::kDance4:
            case MatchButton::kDance5:
            case MatchButton::kDance6:
            case MatchButton::kDance7: continue;  // drawTalk draws them
            case MatchButton::kFire:
            case MatchButton::kFireLeft:
                icon = bag.fists() ? Icon::kFist : bag.current() == Slot::kMelee ? Icon::kSword : Icon::kBullet;
                iconSize = 1.0f;
                if (bombOn_) {
                    icon = Icon::kGrenade;
                    iconSize = 1.15f;
                    on = true;
                }
                break;
            case MatchButton::kAim:
                icon = Icon::kAim;
                on = aimOn_;
                useful = bag.current() != Slot::kMelee;
                break;
            case MatchButton::kReload:
                icon = Icon::kReload;
                useful = bag.canReload();
                break;
            case MatchButton::kGrenade:
                icon = Icon::kGrenade;
                on = bombOn_;
                count = bag.grenades();
                break;
            case MatchButton::kMedkit:
                // Shows what a touch would use.
                icon = bag.medkits() > 0 || bag.drinks() == 0 ? Icon::kMedkit : Icon::kCan;
                count = bag.medkits() > 0 ? bag.medkits() : bag.drinks();
                on = bag.healing();
                useful = on || bag.canHeal(Loot::kMedkit) || bag.canHeal(Loot::kDrink);
                break;
            case MatchButton::kBag: icon = Icon::kBag; break;
            case MatchButton::kLeanLeft:
                icon = Icon::kLeanLeft;
                on = leanTo_ == -1;
                break;
            case MatchButton::kLeanRight:
                icon = Icon::kLeanRight;
                on = leanTo_ == 1;
                break;
        }
        // Buttons for driving look like the ones whose places they take.
        const MatchButton like = button.id == MatchButton::kBrake  ? MatchButton::kFire
                                 : button.id == MatchButton::kHorn ? MatchButton::kAim
                                 : button.id == MatchButton::kExit ? MatchButton::kJump
                                                                   : button.id;
        const float opacity = layout_.opacity(like);
        const auto faded = [opacity](Color color) {
            return color.withAlpha(static_cast<float>(color.a) / 255.0f * opacity);
        };
        const float r = button.radius;
        const Rect circle{button.x - r, button.y - r, r * 2.0f, r * 2.0f};
        const bool held = controls_.held(button.id);
        if (on) {
            draw.glow(circle, faded(colors::kGold.withAlpha(0.45f)), 22.0f, r);
        }
        const Color fill = faded(held ? Color{70, 110, 190, 210} : Color{9, 16, 44, 150});
        draw.panel(circle, {fill, fill, faded(on ? colors::kGold : colors::kWhite.withAlpha(0.60f)),
                            on ? 5.0f : 3.0f, r, 0.0f});
        if (button.id == MatchButton::kBrake) {
            ui.label("BRAKE", button.x, button.y, r * 0.40f, faded(colors::kWhite), Align::kCenter, Face::kTitle);
        } else {
            draw.icon(icon, button.x, button.y, r * iconSize,
                  faded((on ? colors::kGoldLight : colors::kWhite).withAlpha(useful ? 1.0f : 0.35f)));
        }
        if (count >= 0) {
            const Rect badge{button.x + r * 0.45f, button.y + r * 0.35f, 36.0f, 32.0f};
            draw.panel(badge, {colors::kInk, colors::kInk, colors::kWhite.withAlpha(0.6f), 2.0f, 8.0f, 0.0f});
            ui.label(std::to_string(count), badge.centerX(), badge.centerY(), 23.0f,
                     count > 0 ? colors::kGoldLight : colors::kSoft, Align::kCenter);
        }
        if (button.id == MatchButton::kBag) {
            drawBagBar(ui, {button.x - r * 1.05f, button.y + r * 0.72f, r * 2.1f, std::max(13.0f, r * 0.34f)}, std::max(13.0f, r * 0.36f), opacity);
        }
        if (button.id == MatchButton::kDrive) {
            ui.title(nearVehicle_ >= 0 && vehicles_[static_cast<std::size_t>(nearVehicle_)].kind() == Vehicle::Kind::kBoat ? "BOAT" : "RIDE", button.x, button.y + r + 20.0f, 28.0f, colors::kGoldLight);
        }
        if (button.id == MatchButton::kDoor && nearDoor_ >= 0) {
            ui.title(here().doorState(static_cast<std::size_t>(nearDoor_)) == DoorState::kClosed ? "OPEN" : "CLOSE", button.x, button.y - r - 16.0f, 26.0f, colors::kGoldLight);
        }
        if (button.id == MatchButton::kZoom) {
            ui.title("x" + std::to_string(bag.sight() + 1), button.x, button.y - r - 14.0f, 26.0f, colors::kGoldLight);
        }
        if (button.id == MatchButton::kAct) {
            ui.title(player_.travel() == Travel::kPlane ? "JUMP" : "SWORD", button.x, button.y + r + 26.0f,
                     36.0f, colors::kGoldLight);
        }
    }

    drawRunLock(ui);
    drawBombPower(ui);
    drawFollow(ui);
    const float middle = ui.width() * 0.5f;
    if (player_.travel() == Travel::kPlane) {
        ui.title(canJumpOut() ? "Tap the star to jump from the ship" : "The ship sails to the island...", middle,
                 150.0f, 34.0f, colors::kWhite);
    } else if (player_.travel() == Travel::kFalling || player_.travel() == Travel::kGliding) {
        char text[48];
        std::snprintf(text, sizeof(text), "%d m", static_cast<int>(player_.heightOverGround(here()) + 0.5f));
        ui.title(text, middle, 150.0f, 50.0f, colors::kGoldLight);
        ui.title(player_.travel() == Travel::kFalling ? "Steer with the stick. Look down to dive. Tap for your flying sword."
                                                      : "Steer with the stick to choose where to land.",
                 middle, 200.0f, 26.0f, colors::kWhite);
    } else if (placeShown_ > 0.0f && !scoped() && !knock_.on) {
        const float alpha = std::min({1.0f, placeShown_, (3.2f - placeShown_) * 4.0f});
        TextStyle style;
        style.face = Face::kTitle;
        style.size = 58.0f;
        style.align = Align::kCenter;
        style.color = colors::kWhite.withAlpha(alpha);
        style.outline = colors::kInk.withAlpha(alpha);
        style.outlineWidth = 5.0f;
        draw.text(placeName_, middle, 204.0f, style);
    }
    drawTalk(ui);
}

}  // namespace totoyo
