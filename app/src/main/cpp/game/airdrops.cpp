#include "game/airdrops.h"

#include <cmath>
#include <utility>

namespace totoyo {

float Airdrops::random() {
    state_ ^= state_ << 13;
    state_ ^= state_ >> 17;
    state_ ^= state_ << 5;
    return static_cast<float>(state_ >> 8) / 16777216.0f;
}

Vec3 Airdrops::Drop::position() const {
    const float left = std::max(0.0f, 1.0f - clock / kFallSeconds);
    return place - way * (left * 400.0f);
}

void Airdrops::start(uint32_t seed) {
    *this = Airdrops();
    state_ = seed * 1181783497u | 1u;
    for (std::size_t i = 1; i < kGunCount; ++i) {
        if (kGuns[i].grade == Grade::kLegendary) {
            best_.push_back(static_cast<int>(i));
        }
    }
    for (std::size_t i = best_.size(); i > 1; --i) {
        std::swap(best_[i - 1], best_[static_cast<std::size_t>(random() * static_cast<float>(i))]);
    }
    next_ = 50.0f + 12.0f * random();
}

bool Airdrops::choosePlace(const WorldMap& world, const SafeZone& zone, Vec3* place) {
    const Circle& circle = zone.next();
    for (int tries = 0; tries < 60; ++tries) {
        const float a = random() * 6.2831853f;
        const float r = std::min(230.0f, circle.radius * 0.85f) * std::sqrt(random());
        const float x = circle.x + std::cos(a) * r;
        const float z = circle.z + std::sin(a) * r;
        const float ground = world.groundAt(x, z);
        if (ground < 1.5f || world.groundNormalAt(x, z).y < 0.95f || world.floorAt(x, z, 1.2f, 1000.0f) > ground + 0.4f) {
            continue;
        }
        const Vec3 at{x, ground, z};
        const Vec3 free = world.pushOut(at, 1.5f, 2.0f, 0.3f);
        if (std::hypot(free.x - x, free.z - z) < 0.01f) {
            *place = at;
            return true;
        }
    }
    return false;
}

std::vector<LootItem> Airdrops::fill() {
    std::vector<LootItem> items;
    const auto gun = [&](int id) {
        const Gun& g = gunOf(id);
        items.push_back({lootOf(g.slot), g.magazine, {}, false, id});
        if (g.ammo != Ammo::kNone) {
            items.push_back({lootOf(g.ammo), kAmmoPiles[static_cast<std::size_t>(g.ammo)] * 3, {}, false});
        }
    };
    gun(best_[drops_.size() % best_.size()]);
    std::vector<int> epic;
    for (std::size_t i = 1; i < kGunCount; ++i) {
        if (kGuns[i].grade == Grade::kEpic) {
            epic.push_back(static_cast<int>(i));
        }
    }
    gun(epic[static_cast<std::size_t>(random() * static_cast<float>(epic.size()))]);
    items.push_back({Loot::kMedkit, 2, {}, false});
    items.push_back({Loot::kGrenade, 2, {}, false});
    const bool pack = random() < 0.5f;
    items.push_back({pack ? Loot::kBackpack : Loot::kScope, pack ? 3 : 5 + static_cast<int>(random() * 2.99f), {}, false});
    return items;
}

Airdrops::News Airdrops::update(const WorldMap& world, const SafeZone& zone, Vec3 hero, Battle& battle, float step,
                                std::vector<SoundCue>& cues, std::size_t* which, bool mayOpen) {
    News news = News::kNone;
    next_ -= step;
    if (next_ <= 0.0f && drops_.size() < kMost && zone.next().radius > 12.0f) {
        next_ = 62.0f + 16.0f * random();
        Drop drop;
        if (choosePlace(world, zone, &drop.place)) {
            const float a = random() * 6.2831853f;
            drop.way = normalize({std::cos(a) * 1.05f, -1.0f, std::sin(a) * 1.05f});
            drop.items = fill();
            drops_.push_back(drop);
            *which = drops_.size() - 1;
            news = News::kStarted;
        }
    }
    for (std::size_t i = 0; i < drops_.size(); ++i) {
        Drop& drop = drops_[i];
        const bool before = drop.landed();
        const float heard = kFallSeconds - 3.2f;
        if (drop.clock < heard && drop.clock + step >= heard) {
            cues.push_back({Sound::kStarFall, 3.5f, true, drop.place});
        }
        drop.clock += step;
        if (!before && drop.landed()) {
            cues.push_back({Sound::kStarLand, 3.0f, true, drop.place});
            *which = i;
            news = News::kLanded;
        }
        if (!drop.landed() || drop.opened()) {
            continue;
        }
        if (length(hero - drop.place) < 2.7f || (mayOpen && drop.clock > kFallSeconds + kOpenSeconds)) {
            drop.openedAt = drop.clock;
            const auto count = static_cast<float>(drop.items.size());
            for (std::size_t k = 0; k < drop.items.size(); ++k) {
                const float a = static_cast<float>(k) / count * 6.2831853f;
                Vec3 at = drop.place + Vec3{std::cos(a) * 1.75f, 0.0f, std::sin(a) * 1.75f};
                at.y = world.floorAt(at.x, at.z, 0.05f, drop.place.y + 0.8f);
                battle.spill(drop.items[k].loot, drop.items[k].amount, at, drop.items[k].gun);
            }
            cues.push_back({Sound::kMatchFound, 0.8f, true, drop.place});
            *which = i;
            news = News::kOpened;
        }
    }
    return news;
}

}  // namespace totoyo
