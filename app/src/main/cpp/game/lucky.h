#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "game/save_data.h"

namespace totoyo {

// The Lucky Draw. It costs only coins that are earned in the game, never real money.
struct Prize {
    enum class Kind { kCoins, kFinish, kCharm, kItem };
    Kind kind = Kind::kCoins;
    Shelf shelf = Shelf::kOutfit;  // only for kItem
    std::size_t item = 0;
    int price = 0;                 // in the store. For coins: how many
    Quality quality = Quality::kRare;

    const char* name() const;
    // What it is: "Outfit", "Finish"...
    const char* type() const;
};

struct Win {
    Prize prize;
    bool fresh = true;  // false: it was already there, so coins came instead
    int coins = 0;
};

class LuckyDraw {
public:
    static constexpr int kOne = 100;
    static constexpr int kTen = 900;
    // In 100 draws: rare, epic, legendary, mythic.
    static constexpr int kChances[4] = {62, 28, 8, 2};
    // At the latest after so many draws comes a legendary or mythic prize.
    static constexpr int kSure = 50;

    static const std::vector<Prize>& prizes();
    // The lists of things have changed.
    static void refresh();
    static Quality qualityOf(int price);

    explicit LuckyDraw(uint32_t seed) : state_(seed | 1u) {}
    // Gives count prizes to the player. The coins must be paid before.
    std::vector<Win> draw(SaveData* save, int count);

private:
    float random();

    uint32_t state_;
};

}  // namespace totoyo
