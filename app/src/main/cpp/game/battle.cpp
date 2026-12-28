#include "game/battle.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace totoyo {
namespace {

constexpr float kPi = 3.14159265f;
constexpr float kPickupReach = 2.0f;
constexpr float kFuse = 2.6f;
constexpr float kFlySeconds = 0.42f;
constexpr float kBlast = 7.5f;
constexpr float kBlastDamage = 130.0f;
constexpr float kStreakSpeed = 420.0f;
constexpr float kStreakLength = 9.0f;

// Turns +z to the direction.
Mat4 along(Vec3 direction) {
    return Mat4::rotationY(std::atan2(direction.x, direction.z)) *
           Mat4::rotationX(-std::asin(std::clamp(direction.y, -1.0f, 1.0f)));
}

Mat4 evenly(float size) {
    return Mat4::scaling({size, size, size});
}

float segmentGap(Vec3 from, Vec3 direction, Vec3 low, Vec3 high, float* at) {
    // Nearest distance between a line and an upright piece of a post.
    float best = 1e9f;
    constexpr int kParts = 8;
    for (int i = 0; i <= kParts; ++i) {
        const Vec3 p = mix(low, high, static_cast<float>(i) / kParts);
        const float t = std::max(0.0f, dot(p - from, direction));
        const float gap = length(from + direction * t - p);
        if (gap < best) {
            best = gap;
            *at = t;
        }
    }
    return best;
}

constexpr float kSizes[kLootCount] = {1.0f, 1.6f, 1.25f, 1.15f, 2.2f, 1.15f, 1.7f, 1.0f, 1.8f};

const Mesh& modelOf(const BattleModels& models, Loot loot, int amount, std::size_t packDesign) {
    constexpr Gear kGear[kLootCount] = {Gear::kRifle, Gear::kPistol, Gear::kRifleAmmo, Gear::kPistolAmmo,
                                        Gear::kGrenade, Gear::kMedkit, Gear::kDrink, Gear::kDrink, Gear::kScope2};
    if (loot == Loot::kScope) {
        return models.gear[static_cast<Gear>(static_cast<int>(Gear::kScope2) + std::clamp(amount, 1, 3) - 1)];
    }
    return loot == Loot::kBackpack ? models.gear.backpack(packDesign, amount)
                                   : models.gear[kGear[static_cast<std::size_t>(loot)]];
}

}  // namespace

const char* lootName(Loot loot) {
    constexpr const char* kNames[kLootCount] = {"Dragon AR", "Viper Pistol", "Rifle ammo",
                                                "Pistol ammo", "Grenade", "Medkit", "Energy drink", "Backpack", "Scope"};
    return kNames[static_cast<std::size_t>(loot)];
}

std::vector<LootItem> spreadLoot(const WorldMap& world, uint32_t seed) {
    uint32_t state = seed * 2654435761u + 77u;
    const auto random = [&state] {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return static_cast<float>(state >> 8) / 16777216.0f;
    };
    struct Share {
        Loot loot;
        int amount;
        float part;
    };
    // The parts add up to 1.
    constexpr std::array<Share, kLootCount> kShares{{
        {Loot::kRifle, 30, 0.15f},
        {Loot::kPistol, 12, 0.11f},
        {Loot::kRifleAmmo, 30, 0.20f},
        {Loot::kPistolAmmo, 24, 0.09f},
        {Loot::kGrenade, 1, 0.09f},
        {Loot::kMedkit, 1, 0.10f},
        {Loot::kDrink, 2, 0.09f},
        {Loot::kBackpack, 1, 0.10f},
        {Loot::kScope, 1, 0.07f},
    }};
    std::vector<LootItem> items;
    std::size_t number = 0;
    for (const Vec3 spot : world.lootSpots()) {
        // The first places get one of each, the others are up to chance.
        std::size_t kind = number;
        if (number >= kLootCount) {
            if (random() > 0.80f) {
                continue;
            }
            float roll = random();
            for (kind = 0; kind + 1 < kLootCount && roll >= kShares[kind].part; ++kind) {
                roll -= kShares[kind].part;
            }
        }
        ++number;
        const Vec3 place = spot + Vec3{(random() - 0.5f) * 0.5f, 0.0f, (random() - 0.5f) * 0.5f};
        int amount = kShares[kind].amount;
        if (kShares[kind].loot == Loot::kBackpack || kShares[kind].loot == Loot::kScope) {
            // Better backpacks and scopes are rare. One of the best is on every map.
            const float roll = random();
            amount = number <= kLootCount || roll > 0.85f ? 3 : roll > 0.55f ? 2 : 1;
        }
        items.push_back({kShares[kind].loot, amount, place, false});
        // A weapon never lies alone.
        if (kShares[kind].loot == Loot::kRifle || kShares[kind].loot == Loot::kPistol) {
            const bool rifle = kShares[kind].loot == Loot::kRifle;
            items.push_back({rifle ? Loot::kRifleAmmo : Loot::kPistolAmmo, rifle ? 30 : 24,
                             place + Vec3{0.55f, 0.0f, 0.20f}, false});
        }
    }
    return items;
}

float Target::cast(Vec3 from, Vec3 direction, bool* head) const {
    float at = 0.0f;
    const Vec3 face = place + Vec3{0.0f, 1.66f, 0.0f};
    if (segmentGap(from, direction, face, face, &at) < 0.17f) {
        *head = true;
        return at;
    }
    *head = false;
    if (segmentGap(from, direction, place + Vec3{0.0f, 0.62f, 0.0f}, place + Vec3{0.0f, 1.28f, 0.0f},
                   &at) < 0.27f) {
        return at;
    }
    return -1.0f;
}

void BattleModels::build() {
    gear.build();
    const auto make = [](Mesh& mesh, const auto& shape) {
        MeshBuilder builder;
        shape(builder);
        mesh.upload(builder);
    };
    make(post, [](MeshBuilder& b) {
        b.material(Material::kWood);
        b.paint(rgb(0x8A6238));
        b.box({0.0f, 0.05f, 0.0f}, {0.75f, 0.10f, 0.12f});
        b.box({0.0f, 0.05f, 0.0f}, {0.12f, 0.10f, 0.75f});
        b.box({0.0f, 0.24f, 0.0f}, {0.09f, 0.34f, 0.09f});
    });
    // The board turns around y = 0, which is at the top of the post.
    make(board, [](MeshBuilder& b) {
        const auto round = [](float x, float y, float rx, float ry) {
            std::vector<Point2> points;
            for (int i = 0; i < 20; ++i) {
                const float a = static_cast<float>(i) / 20.0f * 2.0f * kPi;
                points.push_back({x + rx * std::cos(a), y + ry * std::sin(a)});
            }
            return points;
        };
        b.material(Material::kWood);
        b.paint(rgb(0xC79A62));
        b.plate({{-0.17f, 0.0f}, {0.17f, 0.0f}, {0.26f, 0.45f}, {0.31f, 0.82f}, {0.24f, 0.96f},
                 {0.10f, 1.02f}, {-0.10f, 1.02f}, {-0.24f, 0.96f}, {-0.31f, 0.82f}, {-0.26f, 0.45f}},
                0.050f);
        b.plate(round(0.0f, 1.23f, 0.155f, 0.185f), 0.050f);
        b.box({0.0f, 1.04f, 0.0f}, {0.12f, 0.10f, 0.050f});
        b.material(Material::kPlain);
        // Painted rings on both sides.
        const Color paints[] = {rgb(0xF4F1EA), rgb(0xD9202C), rgb(0xF4F1EA), rgb(0xD9202C)};
        for (int i = 0; i < 4; ++i) {
            const float r = 0.205f - 0.052f * static_cast<float>(i);
            b.paint(paints[i]);
            b.plate(round(0.0f, 0.66f, r, r), 0.054f + 0.004f * static_cast<float>(i));
        }
        b.paint(rgb(0xF4F1EA));
        b.plate(round(0.0f, 1.23f, 0.095f, 0.095f), 0.055f);
        b.paint(rgb(0xD9202C));
        b.plate(round(0.0f, 1.23f, 0.050f, 0.050f), 0.060f);
    });
    const auto ring = [&](Mesh& mesh, Color color) {
        make(mesh, [color](MeshBuilder& b) {
            constexpr int kSides = 28;
            const auto at = [](int i, float r, float y) {
                const float a = static_cast<float>(i) / kSides * 2.0f * kPi;
                return Vec3{std::cos(a) * r, y, -std::sin(a) * r};
            };
            b.paintGlowing(color);
            for (int i = 0; i < kSides; ++i) {
                b.quad(at(i, 0.34f, 0.0f), at(i, 0.40f, 0.0f), at(i + 1, 0.40f, 0.0f),
                       at(i + 1, 0.34f, 0.0f));
                b.quad(at(i, 0.0f, -0.004f), at(i, 0.30f, -0.004f), at(i + 1, 0.30f, -0.004f),
                       at(i + 1, 0.0f, -0.004f));
            }
        });
    };
    ring(ringWeapon, rgb(0xFFB52E));
    ring(ringAmmo, rgb(0x4FB4FF));
    ring(ringHelp, rgb(0x4FE08A));
    make(streak, [](MeshBuilder& b) {
        b.paintGlowing(rgb(0xFFE9A8));
        b.box({0.0f, 0.0f, 0.5f}, {1.0f, 1.0f, 1.0f});
    });
    make(flash, [](MeshBuilder& b) {
        b.paintGlowing(rgb(0xFFF3C0));
        b.ball({0.0f, 0.0f, 0.10f}, {0.055f, 0.055f, 0.16f}, 10, 8);
        b.paintGlowing(rgb(0xFFB43A));
        for (int i = 0; i < 5; ++i) {
            b.place(Mat4::rotationZ(static_cast<float>(i) * 2.0f * kPi / 5.0f) * Mat4::rotationX(-1.0f));
            b.box({0.0f, 0.0f, 0.10f}, {0.030f, 0.012f, 0.20f}, 1.0f, 1.0f);
        }
    });
    const auto ball = [&](Mesh& mesh, Color color, float glow, float lumps) {
        make(mesh, [=](MeshBuilder& b) {
            b.paint(color, glow);
            b.ball({}, {1.0f, 1.0f, 1.0f}, 16, 12, true, [lumps](Vec3 p) {
                return p * (1.0f + lumps * std::sin(p.x * 5.0f + 1.0f) * std::sin(p.y * 6.0f) *
                                       std::sin(p.z * 5.0f + 2.0f));
            });
        });
    };
    ball(spark, rgb(0xFFD873), 1.0f, 0.0f);
    ball(fire, rgb(0xFF9A2A), 1.0f, 0.22f);
    ball(smoke, rgb(0x8F8C8A), 0.25f, 0.20f);
    ball(dot, rgb(0xFFFFFF), 1.0f, 0.0f);
}

float Battle::random() {
    random_ ^= random_ << 13;
    random_ ^= random_ >> 17;
    random_ ^= random_ << 5;
    return static_cast<float>(random_ >> 8) / 16777216.0f;
}

void Battle::start(const WorldMap& world, uint32_t seed, bool practice) {
    const float botDamage = botDamage_;
    *this = Battle();
    botDamage_ = botDamage;
    practice_ = practice;
    random_ = seed | 1u;
    loot_ = spreadLoot(world, seed);
    for (const WorldMap::Stand& stand : world.targetStands()) {
        Target target;
        target.place = stand.place;
        target.turn = stand.turn;
        targets_.push_back(target);
    }
}

void Battle::hurtPlayer(float damage, std::vector<SoundCue>& cues) {
    if (damage <= 0.0f || practice_) {
        return;
    }
    bag_.hurt(damage);
    bag_.stopHealing();
    sinceHurt_ = 0.0f;
    cues.push_back({Sound::kHurt, 1.0f, false, {}});
}

void Battle::lookAround(const WorldMap& world, Vec3 feet) {
    nearby_.clear();
    const auto distance = [&](std::size_t id) {
        return std::hypot(loot_[id].place.x - feet.x, loot_[id].place.z - feet.z);
    };
    for (std::size_t id = 0; id < loot_.size(); ++id) {
        const LootItem& item = loot_[id];
        if (item.taken || std::fabs(item.place.y - feet.y) > 1.0f || distance(id) > kPickupReach) {
            continue;
        }
        // Not through a wall.
        const Vec3 up{0.0f, 0.5f, 0.0f};
        if (world.clearPath(feet + up, item.place + up, 0.02f) >= 1.0f) {
            nearby_.push_back(id);
        }
    }
    if (nearby_.size() > kMostNearby) {
        std::sort(nearby_.begin(), nearby_.end(),
                  [&](std::size_t a, std::size_t b) { return distance(a) < distance(b); });
        nearby_.resize(kMostNearby);
        // Always the same order, so rows do not change places under the finger.
        std::sort(nearby_.begin(), nearby_.end());
    }
}

void Battle::pick(std::size_t id, std::vector<SoundCue>& cues) {
    LootItem& item = loot_[id];
    const auto tell = [&](std::string text) {
        notes_.push_back({std::move(text), item.loot, 0.0f});
        if (notes_.size() > 4) {
            notes_.erase(notes_.begin());
        }
    };
    const int oldPack = item.loot == Loot::kScope ? bag_.scopeLevel() : bag_.packLevel();
    const int taken = bag_.take(item.loot, item.amount);
    if (taken == 0) {
        tell(item.loot == Loot::kBackpack                                ? "You have a better backpack"
             : item.loot == Loot::kScope                                 ? "You have a better scope"
             : item.loot == Loot::kRifle || item.loot == Loot::kPistol ? "You already have this weapon"
                                                                         : "Backpack is full");
        cues.push_back({Sound::kError, 0.8f, false, {}});
        return;
    }
    cues.push_back({Sound::kPickup, 0.9f, false, {}});
    picked_ = true;
    flying_.push_back({item.loot, item.amount, item.place, 0.0f});
    if (item.loot == Loot::kBackpack || item.loot == Loot::kScope) {
        tell(item.loot == Loot::kBackpack
                 ? "Backpack level " + std::to_string(item.amount)
                 : "Scope " + std::to_string(static_cast<int>(Inventory::kZooms[item.amount])) + "x");
        if (oldPack > 0) {
            item.amount = oldPack;  // the old one stays on the ground
        } else {
            item.taken = true;
        }
        return;
    }
    if (item.loot == Loot::kRifle || item.loot == Loot::kPistol) {
        tell(lootName(item.loot));
        item.taken = true;
        return;
    }
    tell("+" + std::to_string(taken) + " " + lootName(item.loot));
    item.amount -= taken;  // what does not fit stays on the ground
    item.taken = item.amount <= 0;
}

bool Battle::drop(const WorldMap& world, Loot loot, int amount, Vec3 feet, float heading,
                  std::vector<SoundCue>& cues) {
    const bool weapon = loot == Loot::kRifle || loot == Loot::kPistol;
    const int given = bag_.drop(loot, amount);
    if (given < 0 || (given == 0 && !weapon)) {
        return false;
    }
    cues.push_back({Sound::kThrow, 0.5f, false, {}});
    // In front of the player, each time a little beside the last one.
    const float turn = heading + (random() - 0.5f) * 1.6f;
    const Vec3 up{0.0f, 0.5f, 0.0f};
    const Vec3 way = Vec3{std::sin(turn), 0.0f, -std::cos(turn)} * (0.9f + 0.4f * random());
    const float free = world.clearPath(feet + up, feet + up + way, 0.15f);
    Vec3 place = feet + way * free;
    place.y = world.floorAt(place.x, place.z, 0.05f, feet.y + 0.5f);
    // Joins the same thing on the ground instead of making a long list.
    if (!weapon) {
        for (const std::size_t id : nearby_) {
            LootItem& item = loot_[id];
            if (!item.taken && item.loot == loot) {
                item.amount += given;
                return true;
            }
        }
    }
    loot_.push_back({loot, given, place, false});
    lookAround(world, feet);
    return true;
}

void Battle::hitTarget(std::size_t id, float damage, bool head, Vec3 place,
                       std::vector<SoundCue>& cues) {
    Target& target = targets_[id];
    target.health -= damage;
    target.shake = 1.0f;
    sinceHit_ = 0.0f;
    lastHitDown_ = target.health <= 0.0f;
    numbers_.push_back({place, damage, head, 0.0f});
    cues.push_back({head ? Sound::kHeadshot : Sound::kHitTarget, 0.9f, false, {}});
    if (lastHitDown_) {
        target.down = Target::kDownSeconds;
        ++knockedDown_;
        headshots_ += head ? 1 : 0;
        cues.push_back({Sound::kTargetDown, 1.0f, true, target.place});
    }
}

void Battle::fire(const WorldMap& world, const BattleInput& input, std::vector<SoundCue>& cues) {
    const WeaponData& weapon = bag_.data();
    if (!bag_.fire()) {
        if (input.fireNew && weapon.magazine > 0 && !bag_.reloading() && !bag_.healing() &&
            bag_.loaded(bag_.current()) == 0) {
            cues.push_back({Sound::kEmpty, 0.8f, false, {}});
        } else if (bag_.reloading() && bag_.reloadProgress() == 0.0f) {
            cues.push_back({Sound::kReloadOut, 0.9f, false, {}});
        }
        return;
    }
    const bool fists = bag_.current() == Weapon::kFists;
    Vec3 aim = input.look;
    if (!fists) {
        const float angle = random() * 2.0f * kPi;
        const float off = std::sqrt(random()) * spread_;
        const Vec3 side = normalize(cross(aim, {0.0f, 1.0f, 0.0f}), {1.0f, 0.0f, 0.0f});
        const Vec3 up = cross(side, aim);
        aim = normalize(aim + side * (std::cos(angle) * off) + up * (std::sin(angle) * off));
    }
    // The camera says what is aimed at, but the bullet starts at the player.
    const Vec3 start = input.eye + input.look * input.reach;
    const Touch seen = firstTouch(world, 0, start, aim, fists ? 4.0f : weapon.range);
    const Vec3 wanted = start + aim * seen.ray.distance;
    const Vec3 way = normalize(wanted - input.chest, input.look);
    const Touch touch = firstTouch(world, 0, input.chest, way, weapon.range);
    const Vec3 place = input.chest + way * touch.ray.distance;
    const float damage = weapon.damage * (touch.head && !fists ? kHeadshot : 1.0f);
    const auto strike = [&] {
        if (touch.target >= 0) {
            hitTarget(static_cast<std::size_t>(touch.target), damage, touch.head && !fists, place, cues);
        } else if (touch.body >= 0) {
            hitBody({0, touch.body, damage, touch.head && !fists, place, bag_.current(), false}, cues);
        } else if (touch.ray.hit) {
            cues.push_back({Sound::kHitWall, 0.45f, true, place});
        }
    };
    if (fists) {
        punched_ = true;
        strike();
        cues.push_back({Sound::kPunch, 0.8f, false, {}});
        return;
    }
    shot_ = true;
    cues.push_back({bag_.current() == Weapon::kRifle ? Sound::kRifle : Sound::kPistol, 1.0f, false, {}});
    streaks_.push_back({input.muzzle, normalize(place - input.muzzle, way), length(place - input.muzzle), 0.0f});
    puffs_.push_back({Puff::Kind::kFlash, input.muzzle, way, 1.0f, 0.0f, 0.045f, random() * 6.0f});
    strike();
    sparks(touch, place, way);
    // Aiming halves the kick.
    const float calm = (input.aiming ? 0.60f : 1.0f) * input.steady * (input.scoped ? 0.62f : 1.0f);
    kickUp_ = weapon.kickUp * calm * (0.8f + 0.4f * random());
    kickSide_ = weapon.kickSide * calm * (random() * 2.0f - 1.0f);
    bloom_ = std::min(1.0f, bloom_ + 0.16f);
}

Battle::Touch Battle::firstTouch(const WorldMap& world, int by, Vec3 from, Vec3 way, float range) const {
    Touch touch;
    touch.ray = world.cast(from, way, range);
    for (std::size_t i = 0; i < targets_.size(); ++i) {
        if (!targets_[i].standing() || length(targets_[i].place - from) > range + 2.5f) {
            continue;
        }
        bool head = false;
        const float at = targets_[i].cast(from, way, &head);
        if (at >= 0.0f && at < touch.ray.distance) {
            touch.ray.distance = at;
            touch.ray.hit = true;
            touch.target = static_cast<int>(i);
            touch.head = head;
        }
    }
    for (const Shield& shield : shields_) {
        // The line as the box sees it.
        const float c = std::cos(shield.turn);
        const float n = std::sin(shield.turn);
        const auto turned = [c, n](Vec3 v) { return Vec3{v.x * c + v.z * n, v.y, -v.x * n + v.z * c}; };
        const Vec3 start = turned(from - shield.middle);
        const Vec3 go = turned(way);
        float enter = 0.0f;
        float leave = touch.ray.distance;
        Vec3 normal{};
        for (int axis = 0; axis < 3; ++axis) {
            const float p = axis == 0 ? start.x : axis == 1 ? start.y : start.z;
            const float v = axis == 0 ? go.x : axis == 1 ? go.y : go.z;
            const float half = axis == 0 ? shield.half.x : axis == 1 ? shield.half.y : shield.half.z;
            if (std::fabs(v) < 1e-6f) {
                leave = std::fabs(p) > half ? -1.0f : leave;
                continue;
            }
            const float a = (-half - p) / v;
            const float b = (half - p) / v;
            if (std::min(a, b) > enter) {
                enter = std::min(a, b);
                const float side = v > 0.0f ? -1.0f : 1.0f;
                normal = axis == 0 ? Vec3{c * side, 0.0f, n * side} : axis == 1 ? Vec3{0.0f, side, 0.0f} : Vec3{-n * side, 0.0f, c * side};
            }
            leave = std::min(leave, std::max(a, b));
        }
        if (enter > 0.0f && enter < leave) {
            touch = {};
            touch.ray = {enter, normal, true, false};
        }
    }
    const std::size_t me = static_cast<std::size_t>(by);
    for (std::size_t i = 0; i < bodies_.size(); ++i) {
        const Body& body = bodies_[i];
        if (!body.there || i == me || body.team == bodies_[me].team || length(body.feet - from) > range + 2.5f) {
            continue;
        }
        float at = 0.0f;
        const auto closer = [&](float gap, float size, bool head) {
            if (gap < size && at > 0.0f && at < touch.ray.distance) {
                touch.ray.distance = at;
                touch.ray.hit = true;
                touch.target = -1;
                touch.body = static_cast<int>(i);
                touch.head = head;
            }
        };
        closer(segmentGap(from, way, body.head, body.head, &at), 0.17f, true);
        // From the shoulders to the knees. That also fits somebody who lies.
        const Vec3 neck = body.head + Vec3{0.0f, -0.26f, 0.0f};
        closer(segmentGap(from, way, mix(body.feet, neck, 0.22f), neck, &at), 0.25f, false);
    }
    return touch;
}

void Battle::hitBody(const Hit& hit, std::vector<SoundCue>& cues) {
    if (practice_) {
        return;
    }
    if (hit.victim == 0) {
        lastHurtBy_ = hit.by;
        lastHurt_ = hit;
        hurtPlayer(hit.damage * botDamage_, cues);
        return;
    }
    hits_.push_back(hit);
    if (hit.by == 0) {
        sinceHit_ = 0.0f;
        lastHitDown_ = false;
        damageDone_ += hit.damage;
        numbers_.push_back({hit.place, hit.damage, hit.head, 0.0f});
        cues.push_back({hit.head ? Sound::kHeadshot : Sound::kHitTarget, 0.9f, false, {}});
    }
}

std::vector<Hit> Battle::takeHits() {
    std::vector<Hit> hits;
    hits.swap(hits_);
    return hits;
}

void Battle::confirmKnockout(bool head) {
    lastHitDown_ = true;
    sinceHit_ = 0.0f;
    headshots_ += head ? 1 : 0;
}

void Battle::sparks(const Touch& touch, Vec3 place, Vec3 way) {
    if (!touch.ray.hit) {
        return;
    }
    const bool soft = touch.target >= 0 || touch.body >= 0;
    const Vec3 out = soft ? way * -1.0f : touch.ray.normal;
    puffs_.push_back({Puff::Kind::kDust, place + out * 0.05f, out * 0.6f, 0.10f, 0.0f, 0.45f, random() * 6.0f});
    for (int i = 0; i < 4; ++i) {
        const Vec3 fly{random() - 0.5f, random() * 0.8f, random() - 0.5f};
        puffs_.push_back({Puff::Kind::kSpark, place + out * 0.03f, out * 2.2f + fly * 4.0f, 0.014f, 0.0f,
                          0.18f + 0.14f * random(), 0.0f});
    }
}

bool Battle::shoot(const WorldMap& world, int by, Weapon weapon, Vec3 from, Vec3 way, Vec3 muzzle,
                   std::vector<SoundCue>& cues) {
    const WeaponData& data = kWeapons[static_cast<std::size_t>(weapon)];
    const Touch touch = firstTouch(world, by, from, way, data.range);
    const Vec3 place = from + way * touch.ray.distance;
    if (weapon == Weapon::kFists) {
        cues.push_back({Sound::kPunch, 0.8f, true, from});
    } else {
        // Shots are heard from far away.
        cues.push_back({weapon == Weapon::kRifle ? Sound::kRifle : Sound::kPistol, 2.2f, true, from});
        streaks_.push_back({muzzle, normalize(place - muzzle, way), length(place - muzzle), 0.0f});
        puffs_.push_back({Puff::Kind::kFlash, muzzle, way, 1.0f, 0.0f, 0.045f, random() * 6.0f});
        sparks(touch, place, way);
    }
    if (touch.body >= 0) {
        hitBody({by, touch.body, data.damage * (touch.head && weapon != Weapon::kFists ? kHeadshot : 1.0f),
                 touch.head, place, weapon, false}, cues);
        return true;
    }
    if (touch.target >= 0) {
        // Bots use the shooting range too, without marks for the player.
        Target& target = targets_[static_cast<std::size_t>(touch.target)];
        target.health -= data.damage;
        target.shake = 1.0f;
        if (target.health <= 0.0f) {
            target.down = Target::kDownSeconds;
        }
    }
    return false;
}

void Battle::throwGrenade(int by, Vec3 from, Vec3 look, std::vector<SoundCue>& cues) {
    grenades_.push_back({by, from + look * 0.35f, throwVelocity(look), kFuse, 0.0f});
    cues.push_back({Sound::kThrow, 0.8f, true, from});
}

int Battle::give(std::size_t id, Inventory* bag) {
    LootItem& item = loot_[id];
    if (item.taken) {
        return 0;
    }
    const int old = item.loot == Loot::kScope ? bag->scopeLevel() : bag->packLevel();
    const int taken = bag->take(item.loot, item.amount);
    if (taken == 0) {
        return 0;
    }
    if (item.loot == Loot::kBackpack || item.loot == Loot::kScope) {
        item.taken = old == 0;
        item.amount = old > 0 ? old : item.amount;
    } else if (item.loot == Loot::kRifle || item.loot == Loot::kPistol) {
        item.taken = true;
    } else {
        item.amount -= taken;
        item.taken = item.amount <= 0;
    }
    return taken;
}

Vec3 Battle::throwVelocity(Vec3 look) {
    return look * 15.5f + Vec3{0.0f, 4.2f, 0.0f};
}

bool Battle::fly(const WorldMap& world, Vec3* place, Vec3* velocity, float step) {
    velocity->y -= 14.0f * step;
    const float speed = length(*velocity);
    const float way = speed * step;
    if (way < 1e-5f) {
        return false;
    }
    const Vec3 direction = *velocity * (1.0f / speed);
    constexpr float kSize = 0.06f;
    const RayHit hit = world.cast(*place, direction, way + kSize);
    if (!hit.hit) {
        *place = *place + direction * way;
        if (place->y < -1.2f) {
            // Water slows it down until it lies on the ground.
            velocity->x *= 0.9f;
            velocity->z *= 0.9f;
        }
        return false;
    }
    *place = *place + direction * std::max(0.0f, hit.distance - kSize) + hit.normal * 0.01f;
    const float into = dot(*velocity, hit.normal);
    *velocity = (*velocity - hit.normal * (into * 1.38f)) * 0.68f;
    if (length(*velocity) < 0.8f && hit.normal.y > 0.6f) {
        *velocity = {};
    }
    return -into > 1.2f;
}

void Battle::explode(const WorldMap& world, int by, Vec3 place, const BattleInput& input,
                     std::vector<SoundCue>& cues) {
    cues.push_back({Sound::kExplosion, 1.0f, true, place});
    const Vec3 from = place + Vec3{0.0f, 0.25f, 0.0f};
    const auto damageAt = [&](Vec3 body) {
        const Vec3 way = body - from;
        const float distance = length(way);
        if (distance >= kBlast) {
            return 0.0f;
        }
        // Walls protect.
        if (distance > 0.3f && world.cast(from, way * (1.0f / distance), distance - 0.1f).hit) {
            return 0.0f;
        }
        return kBlastDamage * std::min(1.0f, 1.25f * (1.0f - distance / kBlast));
    };
    for (std::size_t i = 0; i < targets_.size(); ++i) {
        const Vec3 body = targets_[i].place + Vec3{0.0f, 1.0f, 0.0f};
        if (const float damage = damageAt(body); by == 0 && targets_[i].standing() && damage > 0.0f) {
            hitTarget(i, damage, false, body + Vec3{0.0f, 0.4f, 0.0f}, cues);
        }
    }
    const float own = damageAt(input.feet + Vec3{0.0f, 0.7f, 0.0f});
    const bool friendly = !bodies_.empty() && by > 0 && bodies_[static_cast<std::size_t>(by)].team == bodies_[0].team;
    if (own > 0.0f && !friendly && !practice_) {
        lastHurtBy_ = by;
        lastHurt_ = {by, 0, own, false, from, Weapon::kRifle, true};
        hurtPlayer(by == 0 ? own : own * botDamage_, cues);
    }
    for (std::size_t i = 1; i < bodies_.size(); ++i) {
        const Body& body = bodies_[i];
        const bool same = static_cast<int>(i) != by && body.team == bodies_[static_cast<std::size_t>(by)].team;
        if (!body.there || same) {
            continue;
        }
        const Vec3 middle = mix(body.feet, body.head, 0.5f);
        if (const float damage = damageAt(middle); damage > 0.0f) {
            hitBody({by, static_cast<int>(i), damage, false, body.head, Weapon::kRifle, true}, cues);
        }
    }

    // Smoke comes a moment later and stays behind the fire.
    for (int i = 0; i < 12; ++i) {
        const Vec3 way = normalize({random() - 0.5f, random() * 0.6f, random() - 0.5f});
        puffs_.push_back({Puff::Kind::kSmoke, from + way * 0.6f, way * 1.6f + Vec3{0.0f, 1.4f, 0.0f},
                          0.8f + 0.7f * random(), -0.10f - 0.12f * random(), 1.2f + 0.8f * random(), random() * 6.0f});
    }
    puffs_.push_back({Puff::Kind::kFlash, from, {0.0f, 1.0f, 0.0f}, 14.0f, 0.0f, 0.09f, 0.0f});
    for (int i = 0; i < 12; ++i) {
        const Vec3 way = normalize({random() - 0.5f, random() * 0.8f, random() - 0.5f});
        puffs_.push_back({Puff::Kind::kFire, from + way * 0.3f, way * (3.0f + 4.0f * random()),
                          0.65f + 0.6f * random(), 0.0f, 0.34f + 0.26f * random(), random() * 6.0f});
    }
    for (int i = 0; i < 16; ++i) {
        const Vec3 way = normalize({random() - 0.5f, random() * 0.9f, random() - 0.5f});
        puffs_.push_back({Puff::Kind::kSpark, from, way * (9.0f + 9.0f * random()), 0.045f, 0.0f,
                          0.35f + 0.35f * random(), 0.0f});
    }
}

void Battle::age(float step) {
    sinceHit_ += step;
    sinceHurt_ += step;
    for (Target& target : targets_) {
        target.shake = std::max(0.0f, target.shake - step * 3.5f);
        if (target.down > 0.0f) {
            target.down -= step;
            if (target.down <= 0.0f) {
                target.down = 0.0f;
                target.health = Target::kFullHealth;
            }
        }
    }
    for (Streak& streak : streaks_) {
        streak.flown += kStreakSpeed * step;
    }
    for (Puff& puff : puffs_) {
        puff.age += step;
        puff.place = puff.place + (puff.kind == Puff::Kind::kFlash ? Vec3{} : puff.velocity * step);
        if (puff.kind == Puff::Kind::kSpark) {
            puff.velocity.y -= 12.0f * step;
        } else {
            puff.velocity = puff.velocity * std::max(0.0f, 1.0f - 3.0f * step);
        }
    }
    for (Number& number : numbers_) {
        number.age += step;
    }
    for (Note& note : notes_) {
        note.age += step;
    }
    for (Flying& thing : flying_) {
        thing.age += step;
    }
    const auto drop = [](auto& list, const auto& over) {
        list.erase(std::remove_if(list.begin(), list.end(), over), list.end());
    };
    drop(streaks_, [](const Streak& s) { return s.flown > s.length + kStreakLength; });
    drop(puffs_, [](const Puff& p) { return p.age >= p.life; });
    drop(numbers_, [](const Number& n) { return n.age > 0.8f; });
    drop(flying_, [](const Flying& f) { return f.age > kFlySeconds; });
    drop(notes_, [](const Note& n) { return n.age > 2.6f; });
}

void Battle::update(const WorldMap& world, const BattleInput& input, float stepSeconds,
                    std::vector<SoundCue>& cues) {
    shot_ = punched_ = thrown_ = picked_ = false;
    kickUp_ = kickSide_ = 0.0f;
    // First the marks of earlier frames, so new ones are drawn from their beginning.
    age(stepSeconds);

    if (bag_.update(stepSeconds)) {
        cues.push_back({Sound::kReloadIn, 0.9f, false, {}});
    }
    if (bag_.justHealed()) {
        cues.push_back({Sound::kHeal, 0.9f, false, {}});
    }
    if (input.select >= 0 && bag_.select(static_cast<Weapon>(input.select))) {
        bag_.stopHealing();
        cues.push_back({Sound::kSwitch, 0.7f, false, {}});
    }
    if (input.reload && bag_.startReload()) {
        cues.push_back({Sound::kReloadOut, 0.9f, false, {}});
    }
    if (input.heal) {
        if (bag_.healing()) {
            bag_.stopHealing();
        } else if (bag_.startHealing()) {
            cues.push_back({Sound::kSwitch, 0.7f, false, {}});
        }
    }

    bloom_ = std::max(0.0f, bloom_ - stepSeconds * (input.fire ? 0.6f : 3.0f));
    const float moving = std::min(1.0f, input.speed / 7.0f);
    spread_ = (bag_.data().spread + (input.aiming ? 0.0f : 0.012f) + moving * 0.022f + bloom_ * 0.016f) *
              (input.aiming ? 0.55f : 1.0f) * input.steady;

    if (input.handsFree) {
        // The row that was touched belongs to the list of the last frame.
        if (input.pick >= 0 && static_cast<std::size_t>(input.pick) < nearby_.size()) {
            pick(nearby_[static_cast<std::size_t>(input.pick)], cues);
        }
        lookAround(world, input.feet);
    } else {
        nearby_.clear();
    }
    if (input.fire && input.handsFree) {
        if (input.fireNew) {
            bag_.stopHealing();
        }
        fire(world, input, cues);
    }

    arc_.clear();
    if (input.handsFree && bag_.grenades() > 0 && (input.holdGrenade || input.throwGrenade)) {
        Vec3 place = input.chest + input.look * 0.35f;
        Vec3 velocity = throwVelocity(input.look);
        if (input.throwGrenade) {
            if (bag_.useGrenade()) {
                grenades_.push_back({0, place, velocity, kFuse, 0.0f});
                thrown_ = true;
                cues.push_back({Sound::kThrow, 0.8f, false, {}});
            }
        } else {
            // Shows the way until the first touch.
            constexpr float kStep = 1.0f / 40.0f;
            for (int i = 0; i < 120; ++i) {
                if (fly(world, &place, &velocity, kStep)) {
                    arc_.push_back(place);
                    break;
                }
                if (i % 3 == 0) {
                    arc_.push_back(place);
                }
            }
        }
    }
    for (Grenade& grenade : grenades_) {
        const int steps = std::max(1, static_cast<int>(std::ceil(stepSeconds * 90.0f)));
        const float step = stepSeconds / static_cast<float>(steps);
        for (int i = 0; i < steps; ++i) {
            if (fly(world, &grenade.place, &grenade.velocity, step)) {
                cues.push_back({Sound::kBounce, 0.8f, true, grenade.place});
            }
        }
        grenade.spin += length(grenade.velocity) * stepSeconds * 1.4f;
        grenade.fuse -= stepSeconds;
        if (grenade.fuse <= 0.0f) {
            explode(world, grenade.by, grenade.place, input, cues);
        }
    }
    grenades_.erase(std::remove_if(grenades_.begin(), grenades_.end(),
                                   [](const Grenade& g) { return g.fuse <= 0.0f; }),
                    grenades_.end());
}

void Battle::draw(SceneRenderer& renderer, const BattleModels& models, Vec3 eye, float seconds,
                  std::size_t packDesign) const {
    for (std::size_t i = 0; i < loot_.size(); ++i) {
        const LootItem& item = loot_[i];
        const float distance = length(item.place - eye);
        if (item.taken || distance > 60.0f || !renderer.sees(item.place, 0.8f)) {
            continue;
        }
        const auto kind = static_cast<std::size_t>(item.loot);
        const float own = static_cast<float>(i) * 1.7f;
        const bool weapon = item.loot == Loot::kRifle || item.loot == Loot::kPistol;
        const float lift = (weapon || item.loot == Loot::kGrenade ? 0.42f : 0.22f) +
                           std::sin(seconds * 2.0f + own) * 0.04f;
        const Mesh& model = modelOf(models, item.loot, item.amount, packDesign);
        renderer.mesh(model,
                      Mat4::translation(item.place + Vec3{0.0f, lift, 0.0f}) *
                          Mat4::rotationY(seconds * 0.9f + own) *
                          Mat4::rotationZ(weapon ? 0.15f : 0.0f) * evenly(kSizes[kind]),
                      distance < 14.0f ? 0.006f : 0.0f);
    }
    for (const Target& target : targets_) {
        if (length(target.place - eye) > 180.0f || !renderer.sees(target.place, 2.5f)) {
            continue;
        }
        const Mat4 place = Mat4::translation(target.place) * Mat4::rotationY(kPi - target.turn);
        // Falls quickly, stands up slowly.
        float lean = std::sin(target.shake * 14.0f) * target.shake * 0.10f;
        if (target.down > 0.0f) {
            const float falling = std::min(1.0f, (Target::kDownSeconds - target.down) / 0.30f);
            const float rising = std::min(1.0f, target.down / 0.7f);
            lean = -1.48f * std::min(falling * falling, rising);
        }
        renderer.mesh(models.post, place, 0.010f);
        renderer.mesh(models.board, place * Mat4::translation({0.0f, 0.42f, 0.0f}) * Mat4::rotationX(lean), 0.012f);
    }
    for (const Grenade& grenade : grenades_) {
        renderer.mesh(models.gear[Gear::kGrenade],
                      Mat4::translation(grenade.place) * Mat4::rotationY(grenade.spin * 0.7f) *
                          Mat4::rotationX(grenade.spin) * evenly(1.5f),
                      0.006f);
    }
}

void Battle::drawFlying(SceneRenderer& renderer, const BattleModels& models, Vec3 chest,
                        std::size_t packDesign) const {
    for (const Flying& thing : flying_) {
        // First up from the ground, then faster and smaller to the player.
        const float t = std::min(1.0f, thing.age / kFlySeconds);
        const float way = t * t * (3.0f - 2.0f * t);
        const Vec3 at = mix(thing.from + Vec3{0.0f, 0.3f, 0.0f}, chest, way) +
                        Vec3{0.0f, 0.55f * std::sin(t * kPi), 0.0f};
        renderer.mesh(modelOf(models, thing.loot, thing.amount, packDesign),
                      Mat4::translation(at) * Mat4::rotationY(thing.age * 11.0f) *
                          evenly(kSizes[static_cast<std::size_t>(thing.loot)] * (1.0f - 0.72f * way)),
                      0.006f);
    }
}

void Battle::drawEffects(SceneRenderer& renderer, const BattleModels& models, Vec3 eye,
                         float seconds) const {
    const auto clear = [&renderer](const Mesh& mesh, const Mat4& at, float opacity) {
        renderer.clearMesh(mesh, at, opacity, false);
    };
    for (std::size_t i = 0; i < loot_.size(); ++i) {
        const LootItem& item = loot_[i];
        if (item.taken || length(item.place - eye) > 60.0f || !renderer.sees(item.place, 0.5f)) {
            continue;
        }
        const bool ammo = item.loot == Loot::kRifleAmmo || item.loot == Loot::kPistolAmmo;
        const bool help = item.loot == Loot::kMedkit || item.loot == Loot::kDrink ||
                          item.loot == Loot::kBackpack || item.loot == Loot::kScope;
        const Mesh& ring = ammo ? models.ringAmmo : help ? models.ringHelp : models.ringWeapon;
        clear(ring, Mat4::translation(item.place + Vec3{0.0f, 0.04f, 0.0f}),
              0.50f + 0.25f * std::sin(seconds * 3.0f + static_cast<float>(i) * 1.7f));
    }
    for (const Streak& streak : streaks_) {
        const float start = std::max(0.0f, streak.flown - kStreakLength);
        const float end = std::min(streak.length, streak.flown);
        if (end - start < 0.05f) {
            continue;
        }
        const Vec3 at = streak.from + streak.direction * start;
        // Stays visible far away.
        const float thick = 0.012f + 0.0009f * length(at - eye);
        clear(models.streak, Mat4::translation(at) * along(streak.direction) *
                                              Mat4::scaling({thick, thick, end - start}), 0.85f);
    }
    for (std::size_t i = 0; i < arc_.size(); ++i) {
        const bool last = i + 1 == arc_.size();
        const float size = last ? 0.12f : 0.022f + 0.0016f * length(arc_[i] - eye);
        clear(last ? models.fire : models.dot, Mat4::translation(arc_[i]) * evenly(size), 0.8f);
    }
    for (const Puff& puff : puffs_) {
        if (puff.age < 0.0f) {
            continue;
        }
        const float t = puff.age / puff.life;
        const Mat4 at = Mat4::translation(puff.place);
        const Mat4 turned = at * Mat4::rotationY(puff.turn) * Mat4::rotationX(puff.turn * 1.7f);
        switch (puff.kind) {
            case Puff::Kind::kFlash:
                clear(models.flash, at * along(puff.velocity) * Mat4::rotationZ(puff.turn) *
                                                     evenly(puff.size * (1.0f - 0.4f * t)), 1.0f - 0.5f * t);
                break;
            case Puff::Kind::kSpark:
                renderer.mesh(models.spark, at * evenly(puff.size * (1.0f - t)));
                break;
            case Puff::Kind::kDust:
                clear(models.smoke, turned * evenly(puff.size * (0.6f + 1.8f * t)), 0.65f * (1.0f - t));
                break;
            case Puff::Kind::kFire:
                clear(models.fire, turned * evenly(puff.size * (0.6f + 1.1f * t)), 1.0f - t * t);
                break;
            case Puff::Kind::kSmoke:
                clear(models.smoke, turned * evenly(puff.size * (0.7f + 1.0f * t)), 0.70f * (1.0f - t));
                break;
        }
    }
}

}  // namespace totoyo
