#pragma once

#include <cstdint>
#include <vector>

#include "audio/sounds.h"
#include "game/battle.h"
#include "world/safe_zone.h"
#include "world/world_map.h"

namespace totoyo {

// Stars that fall from the sky and leave a crate with the best weapons.
class Airdrops {
public:
    static constexpr float kFallSeconds = 7.0f;
    static constexpr float kOpenSeconds = 14.0f;  // after landing it opens by itself
    static constexpr int kMost = 6;

    struct Drop {
        Vec3 place;             // where it lands
        Vec3 way;               // direction of the fall
        float clock = 0.0f;     // seconds since it was seen
        float openedAt = -1.0f;
        std::vector<LootItem> items;

        bool landed() const { return clock >= kFallSeconds; }
        bool opened() const { return openedAt >= 0.0f; }
        // Where the star is now.
        Vec3 position() const;
    };
    enum class News { kNone, kStarted, kLanded, kOpened };

    void start(uint32_t seed);
    // Tells what happened in this step, and to which drop.
    // mayOpen: a crate that nobody opens may open by itself here. With other people only one phone does that.
    News update(const WorldMap& world, const SafeZone& zone, Vec3 hero, Battle& battle, float step,
                std::vector<SoundCue>& cues, std::size_t* which, bool mayOpen = true);
    // Its things come from the phone that opened it.
    void openedByOther(std::size_t which) {
        if (which < drops_.size() && !drops_[which].opened()) {
            drops_[which].openedAt = drops_[which].clock;
        }
    }
    const std::vector<Drop>& list() const { return drops_; }
    // Lets the next one fall at once, for tests.
    void hurry() { next_ = 0.0f; }

private:
    float random();
    bool choosePlace(const WorldMap& world, const SafeZone& zone, Vec3* place);
    std::vector<LootItem> fill();

    std::vector<Drop> drops_;
    std::vector<int> best_;  // guns that lie nowhere else, in a mixed order
    float next_ = 60.0f;
    uint32_t state_ = 1;
};

}  // namespace totoyo
