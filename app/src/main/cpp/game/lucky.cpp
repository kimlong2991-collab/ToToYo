#include "game/lucky.h"

#include <algorithm>

namespace totoyo {

const char* Prize::name() const {
    switch (kind) {
        case Kind::kCoins: return "150 coins";
        case Kind::kDiamonds: return "Diamonds";
        case Kind::kFinish: return kFinishes[item].name;
        case Kind::kCharm: return kCharms[item].name;
        case Kind::kItem: break;
    }
    return itemsOn(shelf).items[item].name;
}

const char* Prize::type() const {
    constexpr const char* kShelves[kShelfCount] = {"Clothes (Male)", "Blade", "Pet", "Sky", "Backpack", "Drop style", "Hair (Male)"};
    switch (kind) {
        case Kind::kCoins: return "Coins";
        case Kind::kDiamonds: return "For special things";
        case Kind::kFinish: return "Gun skin";
        case Kind::kCharm: return "Ornament";
        case Kind::kItem: break;
    }
    if (shelf == Shelf::kOutfit && kOutfits[item].woman) {
        return "Clothes (Female)";
    }
    return kShelves[static_cast<std::size_t>(shelf)];
}

DrawRules LuckyDraw::rules(bool gems) {
    DrawRules r{true, gems ? kGemOne : kOne, gems ? kGemTen : kTen, gems ? kGemSure : kSure, {}, 0};
    std::copy_n(gems ? kGemChances : kChances, 4, r.chances);
    return r;
}

Quality LuckyDraw::qualityOf(int price) {
    return price <= 300 ? Quality::kRare : price <= 800 ? Quality::kEpic : price <= 1500 ? Quality::kLegendary : Quality::kMythic;
}

namespace {

std::vector<Prize>& allPrizes() {
    static std::vector<Prize> all;
    return all;
}

}  // namespace

void LuckyDraw::refresh() { allPrizes().clear(); }

const std::vector<Prize>& LuckyDraw::prizes() {
    std::vector<Prize>& list = allPrizes();
    if (list.empty()) {
        list.push_back({Prize::Kind::kCoins, Shelf::kOutfit, 0, 150, Quality::kRare});
        for (std::size_t i = 0; i < kFinishes.size(); ++i) {
            if (suitsGun(kFinishes[i], 1) && kFinishes[i].price > 0 && !kFinishes[i].closed) {
                list.push_back({Prize::Kind::kFinish, Shelf::kOutfit, i, kFinishes[i].price, kFinishes[i].quality, kFinishes[i].diamonds});
            }
        }
        for (std::size_t i = 0; i < kCharms.size(); ++i) {
            if (kCharms[i].price > 0 && !kCharms[i].closed) {
                list.push_back({Prize::Kind::kCharm, Shelf::kOutfit, i, kCharms[i].price, kCharms[i].quality});
            }
        }
        for (std::size_t s = 0; s < kShelfCount; ++s) {
            const auto shelf = static_cast<Shelf>(s);
            if (shelf == Shelf::kPet) {
                continue;  // there are no pets any more
            }
            for (std::size_t i = 0; i < itemsOn(shelf).count; ++i) {
                const int price = itemsOn(shelf).items[i].price;
                if (price > 0 && !itemsOn(shelf).items[i].closed) {
                    list.push_back({Prize::Kind::kItem, shelf, i, price, qualityOf(price), itemsOn(shelf).items[i].diamonds});
                }
            }
        }
    }
    return list;
}

float LuckyDraw::random() {
    state_ ^= state_ << 13;
    state_ ^= state_ >> 17;
    state_ ^= state_ << 5;
    return static_cast<float>(state_ >> 8) / 16777216.0f;
}

std::vector<Win> LuckyDraw::draw(SaveData* save, int count, bool gems) {
    const int(&chances)[4] = gems ? kGemChances : kChances;
    const int sure = gems ? kGemSure : kSure;
    int& since = gems ? save->diamondDraws : save->drawsSinceBest;
    std::vector<Win> wins;
    for (int i = 0; i < count; ++i) {
        float dice = random() * 100.0f;
        if (since >= sure - 1) {
            // Only the best two are left, with the same chances between them.
            dice = 100.0f - random() * static_cast<float>(chances[2] + chances[3]);
        }
        int quality = 0;
        for (float edge = static_cast<float>(chances[0]); quality < 3 && dice >= edge; edge += static_cast<float>(chances[quality])) {
            ++quality;
        }
        since = quality >= 2 ? 0 : since + 1;
        std::vector<Prize> fitting;
        for (const Prize& prize : prizes()) {
            // Never the same thing twice in one row of draws.
            const bool twice = std::any_of(wins.begin(), wins.end(), [&](const Win& other) {
                return other.prize.kind == prize.kind && other.prize.shelf == prize.shelf && other.prize.item == prize.item && prize.kind != Prize::Kind::kCoins;
            });
            if (static_cast<int>(prize.quality) == quality && !twice && (gems || prize.diamonds == 0)) {
                fitting.push_back(prize);
            }
        }
        Win win;
        win.prize = fitting[std::min(fitting.size() - 1, static_cast<std::size_t>(random() * static_cast<float>(fitting.size())))];
        const Prize& prize = win.prize;
        switch (prize.kind) {
            case Prize::Kind::kCoins: win.coins = prize.price; break;
            case Prize::Kind::kDiamonds: break;  // only the server gives them
            case Prize::Kind::kFinish:
                win.fresh = !save->ownsFinish(prize.item);
                save->winFinish(prize.item);
                break;
            case Prize::Kind::kCharm:
                win.fresh = !save->ownsCharm(prize.item);
                save->winCharm(prize.item);
                break;
            case Prize::Kind::kItem:
                win.fresh = !save->owns(prize.shelf, prize.item);
                save->win(prize.shelf, prize.item);
                break;
        }
        if (!win.fresh) {
            win.coins = std::max(20, prize.price / 5);
        }
        save->addCoins(win.coins);
        wins.push_back(win);
    }
    return wins;
}

}  // namespace totoyo
