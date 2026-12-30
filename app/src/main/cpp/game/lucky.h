#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "game/save_data.h"

namespace totoyo {

// The Lucky Draw. It costs only coins or diamonds that are earned in the game, never real money.
struct Prize {
    enum class Kind { kCoins, kFinish, kCharm, kItem, kDiamonds };
    Kind kind = Kind::kCoins;
    Shelf shelf = Shelf::kOutfit;  // only for kItem
    std::size_t item = 0;
    int price = 0;                 // in the store. For coins: how many
    Quality quality = Quality::kRare;
    int diamonds = 0;              // above 0: only the draw with diamonds has it

    const char* name() const;
    // What it is: "Outfit", "Finish"...
    const char* type() const;
};

struct Win {
    Prize prize;
    bool fresh = true;  // false: it was already there, so coins came instead
    int coins = 0;
};

// What a draw costs and gives right now.
struct DrawRules {
    bool on = true;
    int one = 0;
    int ten = 0;
    int sure = 1;
    int chances[4] = {0, 0, 0, 0};
    int64_t until = 0;
};

class LuckyDraw {
public:
    static constexpr int kOne = 100;
    static constexpr int kTen = 900;
    // In 100 draws: rare, epic, legendary, mythic.
    static constexpr int kChances[4] = {62, 28, 8, 2};
    // At the latest after so many draws comes a legendary or mythic prize.
    static constexpr int kSure = 50;
    // The draw with diamonds: nothing rare, and things for diamonds are in it.
    static constexpr int kGemOne = 40;
    static constexpr int kGemTen = 360;
    static constexpr int kGemChances[4] = {0, 60, 30, 10};
    static constexpr int kGemSure = 10;

    static const std::vector<Prize>& prizes();
    // The lists of things have changed.
    static void refresh();
    static Quality qualityOf(int price);
    static DrawRules rules(bool gems);

    explicit LuckyDraw(uint32_t seed) : state_(seed | 1u) {}
    // Gives count prizes to the player. The price must be paid before.
    std::vector<Win> draw(SaveData* save, int count, bool gems = false);

private:
    float random();

    uint32_t state_;
};

}  // namespace totoyo
