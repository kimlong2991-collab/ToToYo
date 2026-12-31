#include "game/bots.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace totoyo {
namespace {

constexpr float kPi = 3.14159265f;
constexpr float kSight = 105.0f;
constexpr float kForget = 7.0f;

constexpr const char* kNames[] = {
    "Kiro",   "Sovann", "Mizu",   "Dara",  "Raiden", "Bopha", "Taro",   "Vanna", "Shin",  "Rith",
    "Akira",  "Sokha",  "Hana",   "Piseth", "Yuna",  "Ratha", "Kaze",   "Maly",  "Ren",   "Virak",
    "Sora",   "Chenda", "Jin",    "Kosal", "Miko",   "Thida", "Haru",   "Leak",  "Nami",  "Samnang",
    "Ryu",    "Kanha",  "Zen",    "Makara", "Aiko",  "Bora",  "Toshi",  "Nary",  "Kenji", "Phirun"};

float flat(Vec3 a, Vec3 b) {
    return std::hypot(a.x - b.x, a.z - b.z);
}

Vec3 lookOf(float yaw, float pitch) {
    return {std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)};
}

float yawTo(Vec3 from, Vec3 to) {
    return std::atan2(to.x - from.x, -(to.z - from.z));
}

float turned(float from, float to, float most) {
    return std::remainder(from + std::clamp(std::remainder(to - from, 2.0f * kPi), -most, most), 2.0f * kPi);
}

// How steep to throw a grenade so that it comes down at a distance. Uses the numbers of Battle.
float throwPitch(float distance, float height) {
    float best = 0.3f;
    float nearest = 1e9f;
    for (float pitch = -0.4f; pitch < 0.9f; pitch += 0.04f) {
        const float up = 15.5f * std::sin(pitch) + 4.2f;
        const float along = 15.5f * std::cos(pitch);
        const float inside = up * up - 2.0f * 14.0f * height;
        if (inside < 0.0f) {
            continue;
        }
        const float gap = std::fabs(along * (up + std::sqrt(inside)) / 14.0f - distance);
        if (gap < nearest) {
            nearest = gap;
            best = pitch;
        }
    }
    return best;
}

// How much a bot likes a gun.
float worthOf(int id) {
    const Gun& gun = gunOf(id);
    if (gun.shot == Shot::kMist || gun.shot == Shot::kSticky) {
        return 5.0f;
    }
    const float grade = 12.0f * static_cast<float>(gun.grade);
    return grade + (gun.slot == Slot::kMain ? 100.0f : gun.slot == Slot::kSide ? 62.0f : 12.0f);
}

// How far away it wants to fight with it.
float reachOf(int id) {
    const Gun& gun = gunOf(id);
    return gun.fire == Fire::kMelee ? 2.0f : gun.section == Section::kSG ? 7.0f : gun.section == Section::kSMG ? 18.0f : std::clamp(gun.range * 0.17f, 14.0f, 75.0f);
}

}  // namespace

float Bots::random() {
    state_ ^= state_ << 13;
    state_ ^= state_ >> 17;
    state_ ^= state_ << 5;
    return static_cast<float>(state_ >> 8) / 16777216.0f;
}

int Bots::alive() const {
    return static_cast<int>(std::count_if(bots_.begin(), bots_.end(), [](const Bot& b) { return b.alive; }));
}

int Bots::joined() const {
    return static_cast<int>(std::count_if(bots_.begin(), bots_.end(), [](const Bot& b) { return b.there; }));
}

int Bots::teamsAlive(bool heroAlive) const {
    std::vector<int> teams;
    if (heroAlive) {
        teams.push_back(0);
    }
    for (const Bot& bot : bots_) {
        if (bot.alive && std::find(teams.begin(), teams.end(), bot.team) == teams.end()) {
            teams.push_back(bot.team);
        }
    }
    return static_cast<int>(teams.size());
}

void Bots::gather(uint32_t seed, int teamSize, BotLevel level) {
    state_ = seed * 2654435761u | 1u;
    level_ = level;
    bots_.clear();
    bots_.resize(kCount);
    std::vector<const char*> names(std::begin(kNames), std::end(kNames));
    for (std::size_t i = names.size() - 1; i > 0; --i) {
        std::swap(names[i], names[static_cast<std::size_t>(random() * static_cast<float>(i + 1))]);
    }
    constexpr float kBase[] = {0.18f, 0.50f, 0.80f};
    for (int i = 0; i < kCount; ++i) {
        Bot& bot = bots_[static_cast<std::size_t>(i)];
        bot.name = names[static_cast<std::size_t>(i)];
        // The player is the first of team 0.
        bot.team = (i + 1) / std::max(1, teamSize);
        bot.look = static_cast<std::size_t>(random() * 997.0f);
        bot.packDesign = static_cast<std::size_t>(random() * static_cast<float>(kPacks.size()));
        bot.dropStyle = static_cast<std::size_t>(random() * static_cast<float>(kDrops.size()));
        bot.skill = std::clamp(kBase[static_cast<int>(level)] + (random() - 0.5f) * 0.40f, 0.05f, 1.0f);
        bot.clock = random() * 50.0f;
    }
}

void Bots::gather(const NetPlay& net) {
    gather(net.seed(), net.teamSize(), static_cast<BotLevel>(net.level()));
    // One more than usual, because the player can sit anywhere. The own slot is left out.
    std::vector<Bot> all(bots_.begin(), bots_.end());
    Bot last = all.front();
    last.name = "Nita";
    last.look = net.seed() % 997u;
    all.push_back(std::move(last));
    for (int slot = 0; slot < NetPlay::kSlots; ++slot) {
        if (slot == net.mySlot()) {
            continue;
        }
        Bot& bot = bots_[static_cast<std::size_t>(net.fighterOf(slot) - 1)];
        bot = all[static_cast<std::size_t>(slot)];
        bot.team = net.teamOf(slot);
        const NetPlay::Seat& seat = net.seats()[static_cast<std::size_t>(slot)];
        if (seat.human) {
            bot.name = seat.name;
            bot.human = true;
        }
        bot.remote = !net.owns(net.fighterOf(slot));
    }
}

Bot Bots::reborn(const Bot& bot) {
    Bot fresh;
    fresh.name = bot.name;
    fresh.team = bot.team;
    fresh.look = bot.look;
    fresh.packDesign = bot.packDesign;
    fresh.dropStyle = bot.dropStyle;
    fresh.skill = bot.skill;
    fresh.clock = bot.clock;
    fresh.human = bot.human;
    fresh.remote = bot.remote;
    return fresh;
}

void Bots::mirror(std::size_t i, const NetRecord& r, float stepSeconds) {
    Bot& bot = bots_[i];
    const Travel before = bot.body.travel();
    bot.body.mirror(r.place, r.velocity, r.heading, r.travel, r.stance, r.sprinting, stepSeconds);
    if (before == Travel::kPlane && r.travel != Travel::kPlane) {
        bot.motion.reset();
    }
    bot.there = r.there;
    bot.yaw = r.yaw;
    bot.pitch = r.pitch;
    bot.wounded = bot.wounded || r.health < bot.bag.health() - 1.0f;
    bot.bag.show(r.held, r.gun, r.back, r.melee, r.pack, r.health);
    bot.packDesign = static_cast<std::size_t>(r.packDesign) % kPacks.size();
    bot.driving = r.travel != Travel::kDriving ? 0 : r.onBoat ? 3 : 1;
    bot.shownAiming = r.aiming;
    bot.shownHealing = r.healing;
    bot.shownReload = r.reloading ? std::min(0.98f, bot.shownReload + stepSeconds / std::max(0.5f, bot.bag.data().reloadSeconds)) : 0.0f;
}

void Bots::noteShot(std::size_t i, bool melee, bool grenade) {
    Bot& bot = bots_[i];
    bot.sinceShot = melee || grenade ? bot.sinceShot : 0.0f;
    bot.shotSeen = bot.shotSeen || (!melee && !grenade);
    bot.punchSeen = bot.punchSeen || melee;
    bot.throwSeen = bot.throwSeen || grenade;
}

void Bots::setDown(std::size_t i) {
    Bot& bot = bots_[i];
    bot.alive = false;
    bot.sinceDown = 0.0f;
}

void Bots::layDown(std::size_t i) {
    Bot& bot = bots_[i];
    bot.dance = -1;
    bot.target = -1;
    bot.visible = false;
    bot.why = Bot::Why::kNothing;
    bot.way.clear();
    bot.needsWay = false;
    bot.helping = -1;
    bot.rescue = false;
}

void Bots::dance(std::size_t i, int style, float since, float seconds) {
    Bot& bot = bots_[i];
    if (style != bot.dance) {
        bot.dance = style;
        bot.danceTime = since;
    }
    bot.danceFor = seconds;
}

void Bots::takeOver(std::size_t i) {
    Bot& bot = bots_[i];
    bot.dance = -1;
    bot.remote = false;
    bot.why = Bot::Why::kNothing;
    bot.target = -1;
    bot.thinkIn = 0.2f * random();
    bot.checkedAt = bot.body.position();
    // What was in its bag is not known, only what could be seen.
    const Gun& gun = bot.bag.data();
    if (gun.ammo != Ammo::kNone) {
        bot.bag.take(lootOf(gun.ammo), kAmmoPiles[static_cast<std::size_t>(gun.ammo)] * 3);
        bot.bag.startReload();
    }
    bot.bag.take(Loot::kMedkit, 1);
}

void Bots::goWaiting(const Scene& scene, float secondsToJoin) {
    for (std::size_t i = 0; i < bots_.size(); ++i) {
        Bot& bot = bots_[i];
        const float angle = random() * 2.0f * kPi;
        const float r = 3.0f + 9.0f * random();
        bot.body.placeOnGround(*scene.world, std::cos(angle) * r, 4.0f + std::sin(angle) * r * 0.7f);
        bot.yaw = random() * 6.0f;
        // Some are already there.
        bot.joinIn = i < 9 ? 0.0f : secondsToJoin * (static_cast<float>(i - 8) / static_cast<float>(kCount - 9)) *
                                        (0.75f + 0.25f * random());
        bot.shooter = random() < 0.30f;
        if (bot.shooter || random() < 0.4f) {
            // Everybody shows another weapon.
            bot.bag.setEndless(true);
            const int gun = 1 + static_cast<int>(random() * static_cast<float>(kGunCount - 1));
            const bool calm = gunOf(gun).shot != Shot::kGravity && gunOf(gun).shot != Shot::kMist && gunOf(gun).blast < 4.0f;
            bot.bag.take(calm ? lootOf(gunOf(gun).slot) : Loot::kMainGun, 30, calm ? gun : kDragonId);
        }
    }
}

void Bots::boardPlane(const Scene& scene, const Flight& flight) {
    const auto& spots = scene.world->buildings();
    int team = -1;
    Vec3 teamSpot;
    std::vector<Vec3> chosen;
    for (Bot& bot : bots_) {
        bot = reborn(bot);
        bot.there = true;
        bot.body.board(flight);
        bot.yaw = bot.body.heading();
        if (bot.team != team) {
            team = bot.team;
            // A house that can be reached from the way of the plane.
            // Crowded ones are less attractive.
            for (int tries = 0; tries < 60; ++tries) {
                const Building& house = spots[static_cast<std::size_t>(random() * static_cast<float>(spots.size()))];
                const Vec3 middle = mix(house.low, house.high, 0.5f);
                const auto others = std::count_if(chosen.begin(), chosen.end(), [&](Vec3 other) {
                    return flat(other, middle) < 55.0f;
                });
                if (others > 1 && tries < 45) {
                    continue;
                }
                const Vec3 way = middle - flight.start;
                const float along = way.x * flight.direction.x + way.z * flight.direction.z;
                const float aside = flat(middle, flight.start + flight.direction * along);
                teamSpot = middle;
                if (aside < 230.0f * scene.world->scale()) {
                    break;
                }
            }
            chosen.push_back(teamSpot);
        }
        // In front of the house, not on its roof.
        bot.dropSpot = teamSpot;
        for (int tries = 0; tries < 30; ++tries) {
            const float angle = random() * 2.0f * kPi;
            const float r = 8.0f + 12.0f * random();
            const Vec3 spot = teamSpot + Vec3{std::cos(angle) * r, 0.0f, std::sin(angle) * r};
            if (scene.navigation->isOpen(spot.x, spot.z)) {
                bot.dropSpot = spot;
                break;
            }
        }
        const Vec3 way = bot.dropSpot - flight.start;
        const float along = way.x * flight.direction.x + way.z * flight.direction.z;
        bot.jumpAt = std::clamp(along - 25.0f - 60.0f * random(), flight.length * 0.5f - 300.0f * flight.scale,
                                flight.length * 0.5f + 280.0f * flight.scale);
    }
}

Bots::Enemy Bots::enemy(const Scene& scene, int number) const {
    if (number == 0) {
        const Player& hero = *scene.hero;
        const bool there = scene.heroAlive && hero.travel() != Travel::kPlane;
        return {hero.position(), hero.position() + Vec3{0.0f, hero.height() - 0.18f, 0.0f}, hero.speed(), there};
    }
    const Bot& bot = bots_[static_cast<std::size_t>(number - 1)];
    return {bot.body.position(), bot.eye(), bot.body.speed(),
            bot.stands() && bot.there && bot.body.travel() != Travel::kPlane};
}

void Bots::setGoal(Bot& bot, Vec3 goal, Bot::Why why) {
    bot.goal = goal;
    bot.why = why;
    bot.way.clear();
    bot.wayAt = 0;
    bot.needsWay = true;
    bot.stuck = 0;
}

void Bots::hear(Vec3 place, int by) {
    for (std::size_t i = 0; i < bots_.size(); ++i) {
        Bot& bot = bots_[i];
        const int me = static_cast<int>(i) + 1;
        const int team = by == 0 ? 0 : bots_[static_cast<std::size_t>(by - 1)].team;
        if (!bot.stands() || me == by || team == bot.team || bot.target >= 0 || !bot.armed()) {
            continue;
        }
        const float distance = flat(bot.body.position(), place);
        // Close shots are always noticed. It turns to them and may go there.
        if (distance < 28.0f || (distance < 90.0f && random() < 0.05f)) {
            bot.target = by;
            bot.visible = false;
            bot.seenFor = 0.0f;
            bot.lostFor = distance < 28.0f ? 0.0f : 2.0f;
            bot.lastSeen = place;
        }
    }
}

bool Bots::hurt(int number, float damage, int by, const Scene& scene) {
    Bot& bot = bots_[static_cast<std::size_t>(number - 1)];
    if (!bot.alive) {
        return false;
    }
    bot.bag.hurt(damage);
    bot.bag.stopHealing();
    bot.wounded = bot.wounded || by >= 0;
    if (bot.bag.health() > 0.0f) {
        // Now it knows where the enemy is.
        if (by >= 0 && by != number && (bot.target < 0 || !bot.visible)) {
            const Enemy other = enemy(scene, by);
            if (other.there) {
                bot.target = by;
                bot.lastSeen = other.feet;
                bot.lostFor = 0.0f;
                bot.thinkIn = std::min(bot.thinkIn, 0.25f - 0.2f * bot.skill);
            }
        }
        return false;
    }
    bot.alive = false;
    bot.sinceDown = 0.0f;
    leaveThings(bot.bag, bot.body.position(), *scene.world, *scene.battle);
    return true;
}

void Bots::leaveThings(const Inventory& bag, Vec3 feet, const WorldMap& world, Battle& battle) {
    int thing = 0;
    const auto leave = [&](Loot loot, int amount, int gun) {
        const float angle = static_cast<float>(thing++) * 1.05f + 0.4f;
        Vec3 place = feet + Vec3{std::cos(angle) * 0.25f, 0.0f, std::sin(angle) * 0.25f};
        place.y = world.floorAt(place.x, place.z, 0.05f, feet.y + 0.6f);
        battle.spill(loot, amount, place, gun);
    };
    for (const Slot slot : {Slot::kMain, Slot::kSecond, Slot::kSide, Slot::kMelee}) {
        if (bag.owns(slot) && bag.gun(slot) != kFistsId) {
            leave(lootOf(slot), bag.loaded(slot), bag.gun(slot));
        }
    }
    for (std::size_t i = 0; i < kLootCount; ++i) {
        const auto loot = static_cast<Loot>(i);
        if (!isGun(loot) && loot != Loot::kScope && loot != Loot::kBackpack && bag.count(loot) > 0) {
            leave(loot, bag.count(loot), -1);
        }
    }
    for (int kind = 0; kind <= Inventory::kBestScope; ++kind) {
        for (int i = 0; i < bag.scopes(kind); ++i) {
            leave(Loot::kScope, Inventory::amountOf(kind), -1);
        }
    }
    if (bag.packLevel() > 0) {
        leave(Loot::kBackpack, bag.packLevel(), -1);
    }
}

void Bots::lookForEnemies(const Scene& scene, std::size_t id) {
    Bot& bot = bots_[id];
    const Vec3 eye = bot.eye();
    const Vec3 look = lookOf(bot.yaw, 0.0f);
    const auto sees = [&](const Enemy& other) {
        // The chest or the head is enough.
        for (const float height : {0.72f, 1.0f}) {
            const Vec3 way = mix(other.feet, other.eye, height) - eye;
            const float distance = length(way);
            if (distance < 0.5f || !scene.world->cast(eye, way * (1.0f / distance), distance - 0.2f).hit) {
                return true;
            }
        }
        return false;
    };
    struct Seen {
        int number;
        float distance;
    };
    std::vector<Seen> near;
    for (int number = 0; number <= static_cast<int>(bots_.size()); ++number) {
        const int team = number == 0 ? 0 : bots_[static_cast<std::size_t>(number - 1)].team;
        if (number == static_cast<int>(id) + 1 || team == bot.team) {
            continue;
        }
        const Enemy other = enemy(scene, number);
        const float distance = length(other.feet - bot.body.position());
        if (!other.there || distance > kSight) {
            continue;
        }
        const Vec3 way = normalize(other.feet - bot.body.position());
        const bool ahead = way.x * look.x + way.z * look.z > 0.25f;
        // Somebody who sneaks up from behind is noticed late.
        const bool noticed = distance < (other.speed > 3.5f ? 11.0f : 3.5f);
        if (ahead || noticed || number == bot.target) {
            near.push_back({number, distance * (number == bot.target ? 0.75f : 1.0f)});
        }
    }
    std::sort(near.begin(), near.end(), [](const Seen& a, const Seen& b) { return a.distance < b.distance; });
    bot.visible = false;
    for (std::size_t i = 0; i < std::min<std::size_t>(near.size(), 3); ++i) {
        const Enemy other = enemy(scene, near[i].number);
        if (!sees(other)) {
            continue;
        }
        if (bot.target != near[i].number) {
            bot.target = near[i].number;
            bot.seenFor = 0.0f;
        }
        bot.visible = true;
        bot.lostFor = 0.0f;
        bot.lastSeen = other.feet;
        break;
    }
}

bool Bots::chooseLoot(const Scene& scene, Bot& bot, float reach) {
    const Inventory& bag = bot.bag;
    const std::vector<LootItem>& loot = scene.battle->loot();
    const Vec3 at = bot.body.position();
    int best = -1;
    float bestScore = 0.0f;
    for (std::size_t i = 0; i < loot.size(); ++i) {
        const LootItem& item = loot[i];
        const float distance = flat(item.place, at);
        if (item.taken || distance > reach || bag.room(item.loot, item.amount) == 0 ||
            std::fabs(item.place.y - scene.world->groundAt(item.place.x, item.place.z)) > 1.0f) {
            continue;
        }
        if (scene.zone != nullptr && scene.zone->now().outside(item.place) > -2.0f) {
            continue;
        }
        float worth = 0.0f;
        switch (item.loot) {
            case Loot::kMainGun:
            case Loot::kSideGun:
            case Loot::kMeleeGun: {
                // A second gun is only worth it when it is clearly better.
                const int id = item.gun < 0 ? firstGunOf(item.loot) : item.gun;
                const Slot place = bag.placeFor(item.loot);
                const float gain = worthOf(id) - (bag.owns(place) && bag.gun(place) != kFistsId ? worthOf(bag.gun(place)) : 0.0f);
                worth = gain > 8.0f ? gain : 0.0f;
                if (place == Slot::kSecond) {
                    worth *= 0.3f;  // the first one is enough for most
                }
                if (item.loot == Loot::kSideGun && bag.owns(Slot::kMain)) {
                    worth *= 0.2f;
                }
                break;
            }
            case Loot::kGrenade: worth = bag.grenades() < 2 ? 20.0f : 0.0f; break;
            case Loot::kMedkit: worth = bag.medkits() < 3 ? 38.0f : 0.0f; break;
            case Loot::kDrink: worth = bag.drinks() < 3 ? 20.0f : 0.0f; break;
            case Loot::kScope: {
                const int kind = Inventory::scopeOf(item.amount);
                worth = bag.owns(Slot::kMain) && Inventory::scopeFits(bag.gun(Slot::kMain), kind) && kind > bag.sight(Slot::kMain) ? 18.0f : 0.0f;
                break;
            }
            default: {
                const Slot slot = bag.owns(Slot::kMain) ? Slot::kMain : Slot::kSide;
                const Gun& gun = gunOf(bag.gun(slot));
                const bool fits = bag.owns(slot) && gun.ammo == ammoOf(item.loot);
                worth = fits && bag.spare(slot) < gun.magazine * 3 ? 50.0f : 0.0f;
                break;
            }
            case Loot::kBackpack: worth = 26.0f + 9.0f * static_cast<float>(item.amount); break;
        }
        const float score = worth / (6.0f + distance);
        if (score > bestScore &&
            std::find(bot.givenUp.begin(), bot.givenUp.end(), static_cast<int>(i)) == bot.givenUp.end()) {
            bestScore = score;
            best = static_cast<int>(i);
        }
    }
    if (best < 0) {
        return false;
    }
    bot.lootGoal = best;
    setGoal(bot, loot[static_cast<std::size_t>(best)].place, Bot::Why::kLoot);
    return true;
}

void Bots::hide(const Scene& scene, Bot& bot) {
    const Enemy other = enemy(scene, bot.target);
    const Vec3 at = bot.body.position();
    Vec3 best = at;
    float bestScore = -1e9f;
    for (int i = 0; i < 12; ++i) {
        const float angle = random() * 2.0f * kPi;
        const float r = 5.0f + 11.0f * random();
        const Vec3 spot{at.x + std::cos(angle) * r, 0.0f, at.z + std::sin(angle) * r};
        if (!scene.navigation->isOpen(spot.x, spot.z)) {
            continue;
        }
        const Vec3 body{spot.x, scene.navigation->floorAt(spot.x, spot.z) + 1.0f, spot.z};
        const Vec3 way = body - other.eye;
        const float distance = std::max(0.5f, length(way));
        const bool covered = scene.world->cast(other.eye, way * (1.0f / distance), distance - 0.2f).hit;
        const float score = (covered ? 20.0f : 0.0f) + (distance - length(at - other.eye)) * 0.6f - r * 0.4f;
        if (score > bestScore) {
            bestScore = score;
            best = body;
        }
    }
    setGoal(bot, best, Bot::Why::kHide);
}

void Bots::thinkWaiting(Bot& bot) {
    if (bot.why != Bot::Why::kNothing || bot.pauseFor > 0.0f) {
        return;
    }
    if (bot.shooter && random() < 0.7f) {
        // To the tables of the shooting range.
        setGoal(bot, {-10.0f + 20.0f * random(), 0.0f, -13.0f - 1.2f * random()}, Bot::Why::kWander);
        return;
    }
    const float angle = random() * 2.0f * kPi;
    const float r = 45.0f * std::sqrt(random());
    setGoal(bot, {std::cos(angle) * r, 0.0f, std::sin(angle) * r}, Bot::Why::kWander);
    bot.wantsJump = random() < 0.5f;
}

void Bots::think(const Scene& scene, std::size_t id) {
    Bot& bot = bots_[id];
    if (scene.zone == nullptr) {
        thinkWaiting(bot);
        return;
    }
    lookForEnemies(scene, id);
    const Vec3 at = bot.body.position();
    const Inventory& bag = bot.bag;
    const bool rounds = bag.hasRounds(Slot::kMain) || bag.hasRounds(Slot::kSecond) || bag.hasRounds(Slot::kSide);
    const bool canHeal = bag.medkits() + bag.drinks() > 0;

    // The zone comes first, unless somebody is shooting from close by.
    const Circle& next = scene.zone->next();
    const float outsideNow = scene.zone->now().outside(at);
    const float outsideNext = next.outside(at);
    const float time = scene.zone->shrinking() ? 0.0f : scene.zone->secondsLeft();
    const bool late = outsideNow > -4.0f || (outsideNext > 0.0f && time < outsideNext / 5.0f + 14.0f);
    if (late && !(bot.visible && flat(at, bot.lastSeen) < 22.0f && outsideNow < 0.0f)) {
        if (bot.why != Bot::Why::kZone) {
            const float distance = std::max(1.0f, std::hypot(at.x - next.x, at.z - next.z));
            const float inside = next.radius * (0.25f + 0.5f * random()) / distance;
            setGoal(bot, {next.x + (at.x - next.x) * inside + (random() - 0.5f) * next.radius * 0.5f, 0.0f,
                          next.z + (at.z - next.z) * inside + (random() - 0.5f) * next.radius * 0.5f},
                    Bot::Why::kZone);
        }
        return;
    }
    if (bot.why == Bot::Why::kZone && outsideNext < -next.radius * 0.2f) {
        bot.why = Bot::Why::kNothing;
    }

    // A friend lies on the ground: nothing is more important, except an enemy close by.
    if (bot.rescue && !(bot.visible && bot.target >= 0 && flat(at, bot.lastSeen) < 45.0f)) {
        if (bot.why != Bot::Why::kRescue || flat(bot.goal, bot.rescueAt) > 1.0f) {
            setGoal(bot, bot.rescueAt, Bot::Why::kRescue);
        }
        return;
    }
    if (bot.why == Bot::Why::kRescue && !bot.rescue) {
        bot.why = Bot::Why::kNothing;
    }

    if (bot.target >= 0) {
        const Enemy other = enemy(scene, bot.target);
        if (!other.there || bot.lostFor > kForget) {
            bot.target = -1;
        } else {
            const float distance = flat(at, bot.lastSeen);
            if (!rounds) {
                // Without a weapon: first to one, or with the fists if the enemy is very close.
                if (bot.why != Bot::Why::kLoot && !chooseLoot(scene, bot, 90.0f) && distance > 3.0f &&
                    bot.why != Bot::Why::kHide) {
                    hide(scene, bot);
                } else if (distance < 2.4f && bot.why != Bot::Why::kLoot) {
                    setGoal(bot, bot.lastSeen, Bot::Why::kChase);
                }
                return;
            }
            if (bag.health() < 45.0f + 40.0f * bot.skill && canHeal && bot.visible) {
                if (bot.why != Bot::Why::kHide) {
                    hide(scene, bot);
                }
                return;
            }
            if (bot.visible) {
                // Fighting happens in act. Only a long way to the enemy is walked.
                const float good = reachOf(bag.gun());
                if (distance > good && bot.why != Bot::Why::kChase) {
                    setGoal(bot, bot.lastSeen, Bot::Why::kChase);
                } else if (distance <= good && bot.why != Bot::Why::kHide) {
                    bot.why = Bot::Why::kNothing;
                }
                return;
            }
            if (bot.lostFor > 1.6f && bot.why == Bot::Why::kNothing && bag.health() > 90.0f) {
                setGoal(bot, bot.lastSeen, Bot::Why::kChase);
            }
            if (bot.lostFor < 3.0f || bot.why == Bot::Why::kChase) {
                return;
            }
        }
    }
    if (bot.why == Bot::Why::kChase && bot.target < 0) {
        bot.why = Bot::Why::kNothing;
    }

    // A quiet moment.
    if (bag.health() < 150.0f && canHeal && !bag.healing() && bot.why != Bot::Why::kHide) {
        bot.why = Bot::Why::kNothing;
        bot.bag.startHealing();
        return;
    }
    if (bag.healing()) {
        return;
    }
    // Teams stay together: the first one that is alive leads.
    int leader = -1;
    if (bot.team == 0 && scene.heroAlive) {
        leader = 0;
    } else {
        for (std::size_t i = 0; i < id; ++i) {
            if (bots_[i].stands() && bots_[i].team == bot.team) {
                leader = static_cast<int>(i) + 1;
                break;
            }
        }
    }
    if (leader >= 0) {
        const Enemy lead = enemy(scene, leader);
        const float distance = flat(lead.feet, at);
        if (lead.there && distance > (bot.why == Bot::Why::kFollow ? 9.0f : 26.0f)) {
            if (bot.why != Bot::Why::kFollow || flat(bot.goal, lead.feet) > 12.0f) {
                setGoal(bot, lead.feet + Vec3{(random() - 0.5f) * 8.0f, 0.0f, (random() - 0.5f) * 8.0f}, Bot::Why::kFollow);
            }
            return;
        }
        if (bot.why == Bot::Why::kFollow) {
            bot.why = Bot::Why::kNothing;
        }
    }
    if (bot.why == Bot::Why::kLoot) {
        // Somebody may have been faster.
        const LootItem& item = scene.battle->loot()[static_cast<std::size_t>(bot.lootGoal)];
        if (item.taken || bag.room(item.loot, item.amount) == 0) {
            bot.why = Bot::Why::kNothing;
        }
    }
    if (bot.why == Bot::Why::kNothing || (bot.why == Bot::Why::kWander && random() < 0.10f)) {
        if (chooseLoot(scene, bot, rounds ? 34.0f : 120.0f)) {
            return;
        }
    }
    if (bot.why == Bot::Why::kNothing) {
        // On to another place inside the next circle.
        const float angle = random() * 2.0f * kPi;
        const float r = 25.0f + 45.0f * random();
        Vec3 spot{at.x + std::cos(angle) * r, 0.0f, at.z + std::sin(angle) * r};
        if (const float out = next.outside(spot); out > -2.0f) {
            const float inside = 0.7f * random();
            spot = {next.x + (spot.x - next.x) * inside, 0.0f, next.z + (spot.z - next.z) * inside};
        }
        setGoal(bot, spot, Bot::Why::kWander);
    }
}

bool Bots::follow(const Scene& scene, Bot& bot, float step, Vec3* direction) {
    if (bot.why == Bot::Why::kNothing) {
        return false;
    }
    const Vec3 at = bot.body.position();
    const float low = scene.navigation->floorAt(at.x, at.z);
    // On a roof or in the water there is no way to search. Straight on, with jumps over edges.
    const bool above = at.y > low + 0.9f;
    const bool wet = bot.body.travel() == Travel::kSwimming;
    if (above || wet) {
        Vec3 to = bot.goal;
        if (flat(to, at) < 3.0f && above) {
            to = at + lookOf(bot.clock * 0.35f, 0.0f) * 10.0f;
        }
        *direction = normalize({to.x - at.x, 0.0f, to.z - at.z}, {1.0f, 0.0f, 0.0f});
        bot.wantsJump = bot.wantsJump || (above && std::fmod(bot.clock, 0.7f) < step);
        bot.needsWay = true;
        return true;
    }
    if (bot.needsWay) {
        const auto me = static_cast<std::size_t>(&bot - bots_.data());
        bot.askedAt = updates_;
        if (std::find(waiting_.begin(), waiting_.end(), me) == waiting_.end()) {
            waiting_.push_back(me);
        }
        auto found = Navigation::Search::kWorking;
        if (waiting_.front() == me && searchBudget_ > 0) {
            if (searchFor_ != static_cast<int>(me) || length(searchGoal_ - bot.goal) > 0.01f) {
                searchFor_ = static_cast<int>(me);
                searchGoal_ = bot.goal;
                scene.navigation->beginSearch(at, bot.goal);
            }
            found = scene.navigation->continueSearch(&searchBudget_, &bot.way);
        }
        if (found == Navigation::Search::kWorking) {
            *direction = {};
            return true;  // its turn comes soon
        }
        waiting_.erase(waiting_.begin());
        searchFor_ = -1;
        bot.needsWay = false;
        bot.wayAt = 0;
        if (found == Navigation::Search::kNone) {
            if (bot.why == Bot::Why::kLoot) {
                bot.givenUp.push_back(bot.lootGoal);
            }
            bot.why = Bot::Why::kNothing;
            return false;
        }
    }
    while (bot.wayAt < bot.way.size() && flat(bot.way[bot.wayAt], at) < 0.42f) {
        ++bot.wayAt;
    }
    if (bot.wayAt >= bot.way.size()) {
        // The end of the way. Long ways are searched piece by piece.
        const float left = flat(bot.goal, at);
        if (left > 4.0f && bot.why != Bot::Why::kHide) {
            if (++bot.stuck > 12) {
                bot.why = Bot::Why::kNothing;
                return false;
            }
            bot.needsWay = true;
            *direction = {};
            return true;
        }
        if (bot.why == Bot::Why::kLoot && left > 0.9f) {
            // The thing itself may lie closer to a wall than a body fits.
            *direction = normalize({bot.goal.x - at.x, 0.0f, bot.goal.z - at.z});
            return left > 1.3f;
        }
        return false;
    }
    const Vec3 to = bot.way[bot.wayAt];
    *direction = normalize({to.x - at.x, 0.0f, to.z - at.z}, {1.0f, 0.0f, 0.0f});
    bot.checkIn -= step;
    if (bot.checkIn <= 0.0f) {
        bot.checkIn = 0.7f;
        if (flat(bot.checkedAt, at) < 0.45f && bot.pauseFor <= 0.0f) {
            bot.wantsJump = true;
            bot.needsWay = true;
            if (++bot.stuck > 5) {
                if (bot.why == Bot::Why::kLoot) {
                    bot.givenUp.push_back(bot.lootGoal);
                }
                bot.why = Bot::Why::kNothing;
            }
        }
        bot.checkedAt = at;
    }
    return true;
}

void Bots::steerDrop(const Scene& scene, Bot& bot, PlayerInput* input) {
    // Team mates of the player jump right after the player and stay close.
    Vec3 spot = bot.dropSpot;
    const bool leads = scene.leader > 0 && scene.leader - 1 == static_cast<int>(&bot - bots_.data());
    if (bot.team == 0 && scene.heroAlive && !leads) {
        if (bot.body.travel() == Travel::kPlane) {
            input->jump = scene.hero->travel() != Travel::kPlane && random() < 0.12f;
            return;
        }
        spot = scene.hero->position() + Vec3{std::cos(bot.clock) * 6.0f, 0.0f, 5.0f};
    }
    if (bot.body.travel() == Travel::kPlane) {
        input->jump = bot.body.flight().done > bot.jumpAt;
        return;
    }
    const Vec3 at = bot.body.position();
    const float left = flat(spot, at);
    const float want = yawTo(at, spot);
    bot.yaw = turned(bot.yaw, want, 0.06f);
    input->lookYaw = bot.yaw;
    input->lookPitch = left > 60.0f ? -0.1f : -0.9f;
    input->moveY = std::clamp(left / 6.0f, 0.0f, 1.0f);
}

void Bots::aimAndFire(const Scene& scene, std::size_t id, Vec3 at, float enemySpeed, float step,
                      std::vector<SoundCue>& cues) {
    Bot& bot = bots_[id];
    const Vec3 chest = bot.chest();
    const float distance = std::max(0.5f, length(at - chest));
    // The error gets smaller the longer it looks, and grows with speed on both sides.
    const float error = (0.024f + 0.062f * (1.0f - bot.skill)) * (1.0f + 1.8f * std::exp(-bot.seenFor * 1.3f)) *
                        (1.0f + enemySpeed * 0.07f) * (bot.body.speed() > 2.0f ? 1.3f : 1.0f);
    const float own = static_cast<float>(id) * 2.1f;
    const float yaw = yawTo(chest, at) + error * std::sin(bot.clock * 2.3f + own);
    const float pitch = std::asin(std::clamp((at.y - chest.y) / distance, -1.0f, 1.0f)) +
                        error * 0.6f * std::sin(bot.clock * 3.1f + own * 1.7f);
    const float quick = (3.5f + 5.0f * bot.skill) * step;
    bot.yaw = turned(bot.yaw, yaw, quick);
    bot.pitch += std::clamp(pitch - bot.pitch, -quick, quick);

    Inventory& bag = bot.bag;
    // The best weapon that still has rounds.
    const auto useful = [&bag, distance](Slot w) {
        const Gun& gun = gunOf(bag.gun(w));
        return bag.hasRounds(w) && (gun.blast < 3.0f || distance > gun.blast + 2.0f) && gun.shot != Shot::kMist;
    };
    const Slot wanted = useful(Slot::kMain)    ? Slot::kMain
                          : useful(Slot::kSecond) ? Slot::kSecond
                          : useful(Slot::kSide) ? Slot::kSide
                                                    : Slot::kMelee;
    if (bag.current() != wanted) {
        bag.select(wanted);
    }
    const bool fists = wanted == Slot::kMelee;
    const Gun& gun = bag.data();
    const float off = std::fabs(std::remainder(yaw - bot.yaw, 2.0f * kPi));
    bot.burst -= step;
    if (bot.burst < -(0.75f - 0.45f * bot.skill) - 0.35f * random()) {
        // Short bursts for far enemies.
        bot.burst = distance > 45.0f ? 0.22f : distance > 20.0f ? 0.45f : 0.9f;
    }
    const float reaction = 0.95f - 0.60f * bot.skill;
    if (bot.seenFor < reaction || off > 0.10f || (fists && distance > bag.data().range) || (!fists && bot.burst < 0.0f)) {
        return;
    }
    // Only a few shoot at the player at the same time.
    constexpr int kMostAtHero[] = {1, 2, 4};
    if (bot.target == 0 && scene.zone != nullptr && bot.sinceShot > 1.2f) {
        if (firingAtHero_ >= kMostAtHero[static_cast<int>(level_)]) {
            return;
        }
    }
    if (!bag.fire()) {
        return;
    }
    if (gun.fire == Fire::kSingle || gun.fire == Fire::kCharge) {
        bag.pause(gun.fire == Fire::kCharge ? kChargeSeconds : 0.10f + 0.25f * (1.0f - bot.skill));
    }
    if (bot.target == 0 && bot.sinceShot > 1.2f) {
        ++firingAtHero_;
    }
    bot.sinceShot = 0.0f;
    // Arrows and grenades fall on the way, so they are aimed higher.
    float lift = 0.0f;
    if (flies(gun.shot)) {
        const float time = distance / gun.speed;
        lift = (gun.shot == Shot::kLob ? 14.0f * time * 0.5f - 2.5f : gun.shot == Shot::kArrow ? 7.0f * time * 0.5f : 1.5f * time) / gun.speed;
    }
    const Vec3 look = lookOf(bot.yaw + (random() - 0.5f) * error * 0.8f, bot.pitch + lift + (random() - 0.5f) * error * 0.8f);
    scene.battle->shoot(*scene.world, static_cast<int>(id) + 1, bag.gun(), chest, look, chest + look * 0.75f, cues);
    bot.shot = !fists;
    bot.punched = fists;
    if (!fists && gun.sound != GunSound::kBow && gun.sound != GunSound::kThrow && scene.zone != nullptr) {
        hear(chest, static_cast<int>(id) + 1);
    }
}

void Bots::act(const Scene& scene, std::size_t id, float step, std::vector<SoundCue>& cues) {
    Bot& bot = bots_[id];
    bot.clock += step;
    bot.sinceShot += step;
    bot.pauseFor = std::max(0.0f, bot.pauseFor - step);
    bot.grenadeIn -= step;
    bot.shot = bot.punched = bot.picked = bot.thrown = false;
    bot.bag.update(step);

    PlayerInput input;
    input.lookYaw = bot.yaw;
    input.lookPitch = bot.pitch;
    const Travel travel = bot.body.travel();
    if ((travel == Travel::kFalling || travel == Travel::kGliding) && !bot.started) {
        // Everybody has one rifle, the player too.
        bot.started = true;
        bot.bag.startWith(kDragonId);
    }
    if (travel == Travel::kPlane || travel == Travel::kFalling || travel == Travel::kGliding) {
        steerDrop(scene, bot, &input);
        bot.body.update(*scene.world, input, step);
        return;
    }

    bot.thinkIn -= step;
    if (bot.thinkIn <= 0.0f) {
        bot.thinkIn = 0.16f + 0.14f * random();
        think(scene, id);
    }
    bot.seenFor = bot.visible ? bot.seenFor + step : std::max(0.0f, bot.seenFor - step * 0.5f);
    bot.lostFor = bot.visible ? 0.0f : bot.lostFor + step;

    if (bot.helping >= 0) {
        // Bends down to a friend.
        input.crouch = bot.body.stance() == Stance::kStand && bot.body.speed() < 1.5f;  // not a slide
        input.face = true;
        input.lookYaw = bot.yaw = turned(bot.yaw, yawTo(bot.body.position(), bot.rescueAt), 7.0f * step);
        bot.body.update(*scene.world, input, step);
        return;
    }
    if (bot.dance >= 0) {
        bot.danceTime += step;
        bot.danceFor -= step;
        // An enemy, a wound or the zone end every dance.
        const bool calm = travel == Travel::kGround && !bot.wounded && bot.sinceShot > 0.5f && (scene.zone == nullptr || (bot.target < 0 && bot.why != Bot::Why::kZone));
        if (calm && bot.danceFor > 0.0f) {
            input.crouch = bot.body.stance() == Stance::kCrouch;
            bot.body.update(*scene.world, input, step);
            return;
        }
        bot.dance = -1;
    }

    Vec3 direction{};
    const bool walking = bot.pauseFor <= 0.0f && follow(scene, bot, step, &direction);
    const bool arrived = !walking && bot.pauseFor <= 0.0f && bot.why != Bot::Why::kNothing;
    const bool fighting = bot.target >= 0 && bot.visible && scene.zone != nullptr;
    bool sprint = false;
    bool face = false;
    if (fighting) {
        const Enemy other = enemy(scene, bot.target);
        // Good ones sometimes aim higher.
        const bool high = bot.skill > 0.6f && std::fmod(bot.clock, 5.0f) < 1.4f;
        const Vec3 at = mix(other.feet, other.eye, high ? 1.0f : 0.70f);
        const bool running = bot.why == Bot::Why::kHide || bot.why == Bot::Why::kZone ||
                             (bot.why == Bot::Why::kLoot && !bot.armed());
        const float distance = flat(other.feet, bot.body.position());
        if (!running) {
            aimAndFire(scene, id, at, other.speed, step, cues);
            face = true;
            // Side steps, sometimes low. Never into a wall.
            bot.moveIn -= step;
            if (bot.moveIn <= 0.0f) {
                bot.moveIn = 0.35f + 0.9f * random();
                bot.strafe = random() < 0.18f ? 0.0f : random() < 0.5f ? -1.0f : 1.0f;
                bot.wantsCrouch = distance > 16.0f && random() < 0.20f + 0.3f * bot.skill;
                if (distance < 14.0f && random() < 0.12f + 0.12f * bot.skill) {
                    bot.wantsJump = true;
                }
            }
            if (bot.why == Bot::Why::kNothing) {
                const Vec3 side{std::cos(bot.yaw), 0.0f, std::sin(bot.yaw)};
                const Vec3 ahead = lookOf(bot.yaw, 0.0f);
                const bool close = !bot.armed();
                direction = side * bot.strafe + ahead * (close ? 1.0f : distance < 6.0f ? -0.5f : distance > 28.0f ? 0.35f : 0.0f);
                const Vec3 next = bot.body.position() + direction * 0.9f;
                if (!scene.navigation->isOpen(next.x, next.z)) {
                    bot.strafe = -bot.strafe;
                    direction = close ? ahead : Vec3{};
                }
            }
        } else {
            sprint = true;
        }
        if (bot.bag.loaded(bot.bag.current()) == 0) {
            bot.bag.startReload();
        }
    } else if (bot.target >= 0 && scene.zone != nullptr) {
        // Keeps looking at the place where the enemy was last seen.
        const float distance = flat(bot.lastSeen, bot.body.position());
        if (bot.lostFor < 2.2f || bot.why == Bot::Why::kNothing) {
            bot.yaw = turned(bot.yaw, yawTo(bot.body.position(), bot.lastSeen), 5.0f * step);
            bot.pitch *= 0.95f;
            face = true;
        }
        if (bot.bag.grenades() > 0 && bot.grenadeIn <= 0.0f && bot.lostFor > 0.8f && bot.lostFor < 4.0f &&
            distance > 9.0f && distance < 30.0f && random() < step * 0.8f) {
            bot.grenadeIn = 9.0f;
            bot.bag.useGrenade();
            bot.thrown = true;
            bot.yaw = yawTo(bot.body.position(), bot.lastSeen);
            scene.battle->throwGrenade(static_cast<int>(id) + 1, bot.chest(),
                                       lookOf(bot.yaw, throwPitch(distance, bot.lastSeen.y - bot.chest().y)), cues);
        }
        if (bot.bag.loaded(bot.bag.current()) < bot.bag.data().magazine / 2) {
            bot.bag.startReload();
        }
        sprint = bot.why == Bot::Why::kHide || bot.why == Bot::Why::kZone;
    } else {
        sprint = bot.why == Bot::Why::kZone || bot.why == Bot::Why::kFollow || bot.why == Bot::Why::kLoot ||
                 (bot.why == Bot::Why::kRescue && flat(bot.rescueAt, bot.body.position()) > 7.0f) ||
                 (bot.why == Bot::Why::kWander && std::fmod(bot.clock, 11.0f) < 6.0f);
        if (bot.bag.data().magazine > 0 && bot.bag.loaded(bot.bag.current()) < bot.bag.data().magazine / 2) {
            bot.bag.startReload();
        }
        bot.pitch *= std::exp(-3.0f * step);
        // Looks where it goes, and a little around.
        if (length(direction) > 0.1f) {
            const float ahead = std::atan2(direction.x, -direction.z);
            bot.yaw = turned(bot.yaw, ahead + 0.35f * std::sin(bot.clock * 0.9f), 7.0f * step);
        } else {
            bot.yaw = turned(bot.yaw, bot.yaw + std::sin(bot.clock * 0.7f), 1.2f * step);
        }
    }

    if (arrived) {
        const Bot::Why why = bot.why;
        bot.why = Bot::Why::kNothing;
        if (why == Bot::Why::kLoot) {
            if (scene.battle->give(static_cast<std::size_t>(bot.lootGoal), &bot.bag) > 0) {
                bot.picked = true;
                bot.pauseFor = 0.42f;
                cues.push_back({Sound::kPickup, 0.6f, true, bot.body.position()});
            } else {
                bot.givenUp.push_back(bot.lootGoal);
            }
        } else if (why == Bot::Why::kHide) {
            bot.bag.startHealing();
            bot.wantsCrouch = true;
            bot.pauseFor = 0.8f;
        } else if (why == Bot::Why::kWander) {
            bot.pauseFor = scene.zone == nullptr ? 1.0f + 3.0f * random() : 0.3f + 1.2f * random();
        }
    }
    // Waiting island: practice at the range.
    if (scene.zone == nullptr && bot.shooter && bot.pauseFor > 0.0f && bot.body.position().z < -11.0f) {
        const std::vector<Target>& targets = scene.battle->targets();
        const Target& target = targets[(id * 7 + static_cast<std::size_t>(bot.clock * 0.25f)) % targets.size()];
        bot.seenFor = 3.0f;
        bot.target = -1;
        aimAndFire(scene, id, target.place + Vec3{0.0f, 1.05f, 0.0f}, 0.0f, step, cues);
        if (bot.bag.loaded(bot.bag.current()) == 0) {
            bot.bag.startReload();
        }
        face = true;
    }

    // Healing is a time to stand still.
    if (bot.bag.healing() && !fighting) {
        direction = {};
        bot.wantsCrouch = true;
    }
    if (bot.pauseFor > 0.0f && !fighting) {
        direction = {};
    }
    const bool crouched = bot.body.stance() == Stance::kCrouch;
    const bool low = bot.wantsCrouch && (fighting || bot.bag.healing() || bot.pauseFor > 0.0f);
    if (!low) {
        bot.wantsCrouch = false;
    }
    input.crouch = crouched != low;
    input.jump = bot.wantsJump && !crouched;
    bot.wantsJump = false;
    input.face = face;
    input.lookYaw = bot.yaw;
    if (!face && length(direction) > 0.1f) {
        // Running works best when the view is ahead.
        input.lookYaw = std::atan2(direction.x, -direction.z);
    }
    const float s = std::sin(input.lookYaw);
    const float c = std::cos(input.lookYaw);
    input.moveY = direction.x * s - direction.z * c;
    input.moveX = direction.x * c + direction.z * s;
    input.sprint = sprint && bot.bag.energy() > 5.0f && !bot.bag.healing();
    bot.body.update(*scene.world, input, step);
    if (bot.body.sprinting()) {
        bot.bag.spendEnergy(step * 4.0f);
    } else {
        bot.bag.restEnergy(step * 9.0f);
    }
    if (const float landing = bot.body.takeLandingSpeed(); landing > 12.0f && scene.zone != nullptr) {
        // A fall hurts, but it is never the end of a bot.
        hurt(static_cast<int>(id) + 1, std::clamp(bot.bag.health() - 1.0f, 0.0f, (landing - 12.0f) * 5.0f), -1, scene);
    }
}

void Bots::animate(Bot& bot, float step) {
    HeroMotion::Hands hands;
    const Slot weapon = bot.bag.current();
    hands.held = isLarge(weapon)          ? HeroPose::Held::kRifle
                 : weapon == Slot::kSide ? HeroPose::Held::kPistol
                                             : HeroPose::Held::kNothing;
    hands.aiming = hands.held != HeroPose::Held::kNothing && (bot.sinceShot < 1.0f || (bot.visible && bot.target >= 0));
    hands.gun = bot.bag.gun();
    hands.melee = bot.bag.gun(Slot::kMelee);
    hands.backGun = std::max(0, bot.bag.backGun());
    hands.pitch = bot.pitch;
    hands.reload = bot.bag.reloadProgress();
    hands.reloadStyle = static_cast<int>(bot.look) % kReloadStyles;
    hands.sight = bot.bag.sight();
    hands.rifleOnBack = bot.bag.backGun() >= 0;
    hands.pack = bot.bag.packLevel();
    hands.packDesign = bot.packDesign;
    hands.shot = bot.shot;
    hands.punch = bot.punched;
    hands.thrown = bot.thrown;
    hands.picked = bot.picked;
    hands.hurt = bot.wounded;
    bot.wounded = false;
    hands.healing = !bot.bag.healing() ? 0 : bot.bag.healingWith() == Loot::kMedkit ? 1 : 2;
    if (bot.remote) {
        hands.aiming = hands.held != HeroPose::Held::kNothing && (bot.shownAiming || bot.sinceShot < 1.0f);
        hands.healing = bot.shownHealing;
        hands.reload = bot.shownReload;
        hands.shot = std::exchange(bot.shotSeen, false);
        hands.punch = std::exchange(bot.punchSeen, false);
        hands.thrown = std::exchange(bot.throwSeen, false);
    }
    if (bot.knock.on) {
        hands.low = true;
        hands.held = HeroPose::Held::kNothing;
        hands.aiming = false;
        hands.reload = 0.0f;
        hands.healing = 0;
    } else if (bot.helping >= 0) {
        hands.healing = 1;
    }
    hands.driving = bot.driving;
    hands.dance = bot.body.stance() == Stance::kStand ? bot.dance : -1;
    hands.danced = bot.danceTime;
    hands.strafe = hands.aiming;
    bot.pose = bot.motion.update(bot.body, hands, step);
}

void Bots::update(const Scene& scene, float stepSeconds, std::vector<SoundCue>& cues) {
    ++updates_;
    searchBudget_ = 1600;
    waiting_.erase(std::remove_if(waiting_.begin(), waiting_.end(), [this](std::size_t i) {
        return i >= bots_.size() || !bots_[i].alive || !bots_[i].needsWay || updates_ - bots_[i].askedAt > 12;
    }), waiting_.end());
    if (waiting_.empty() || static_cast<int>(waiting_.front()) != searchFor_) {
        searchFor_ = -1;
    }
    firingAtHero_ = static_cast<int>(std::count_if(bots_.begin(), bots_.end(), [](const Bot& bot) {
        return bot.alive && bot.target == 0 && bot.sinceShot < 1.2f;
    }));
    const Vec3 hero = scene.watchedFrom;
    for (std::size_t i = 0; i < bots_.size(); ++i) {
        Bot& bot = bots_[i];
        if (!bot.alive) {
            bot.sinceDown += stepSeconds;
            bot.there = bot.there && bot.sinceDown < 5.0f;
            continue;
        }
        if (bot.remote) {
            // It was moved by Match::updateNet already.
            bot.sinceShot += stepSeconds;
            if (bot.dance >= 0) {
                bot.danceTime += stepSeconds;
                bot.danceFor -= stepSeconds;
                // What is seen of the body is a moment old: it may still walk when its dance begins.
                if (bot.danceFor <= 0.0f || (bot.danceTime > 0.7f && bot.body.speed() > 0.7f) || bot.shotSeen || bot.body.travel() != Travel::kGround) {
                    bot.dance = -1;
                }
            }
            if (bot.there && length(bot.body.position() - hero) < 170.0f) {
                animate(bot, stepSeconds);
            }
            continue;
        }
        if (bot.joinIn > 0.0f || !bot.there) {
            bot.joinIn -= stepSeconds;
            bot.there = bot.joinIn <= 0.0f;
            continue;
        }
        if (bot.knock.on) {
            // Kneels there and waits for friends.
            PlayerInput still;
            still.lookYaw = bot.yaw;
            still.crouch = bot.body.travel() == Travel::kGround && bot.body.stance() == Stance::kStand;
            bot.body.update(*scene.world, still, std::min(stepSeconds, 0.05f));
            if (length(bot.body.position() - hero) < 170.0f) {
                animate(bot, stepSeconds);
            }
            continue;
        }
        // Nobody sees the small steps of far bots, so they come together in fewer updates.
        const bool near = length(bot.body.position() - hero) < 150.0f;
        bot.owedTime += stepSeconds;
        if (!near && bot.owedTime < 0.049f) {
            continue;
        }
        const float step = std::min(bot.owedTime, 0.12f);
        bot.owedTime = 0.0f;
        act(scene, i, step, cues);
        if (near) {
            animate(bot, step);
        }
    }
}

}  // namespace totoyo
