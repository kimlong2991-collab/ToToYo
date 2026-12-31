#include "game/save_data.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <sstream>

#include "game/rank.h"

namespace totoyo {
namespace {

constexpr std::array<const char*, kShelfCount> kShelfNames{"outfit", "blade", "pet", "sky", "pack", "drop", "hair"};
constexpr int kMostCoins = 9999999;

}  // namespace

std::string itemKey(Shelf shelf, std::size_t item) {
    return std::string(kShelfNames[static_cast<std::size_t>(shelf)]) + "/" +
           itemsOn(shelf).items[item].id;
}

std::string finishKey(std::size_t finish) { return std::string("finish/") + kFinishes[finish].id; }
std::string charmKey(std::size_t charm) { return std::string("charm/") + kCharms[charm].id; }

namespace {

constexpr std::array<const char*, kSkinKinds> kSkinNames{"outfit", "gun", "blade", "pack", "pet", "ride"};

// The shelf of a kind, if its things are on one.
bool shelfOf(SkinKind kind, Shelf* shelf) {
    switch (kind) {
        case SkinKind::kOutfit: *shelf = Shelf::kOutfit; return true;
        case SkinKind::kBlade: *shelf = Shelf::kBlade; return true;
        case SkinKind::kPack: *shelf = Shelf::kPack; return true;
        case SkinKind::kPet: *shelf = Shelf::kPet; return true;
        default: return false;
    }
}

std::string skinKey(SkinKind kind, std::size_t item) {
    Shelf shelf{};
    return std::string(kSkinNames[static_cast<std::size_t>(kind)]) + "/" +
           (shelfOf(kind, &shelf) ? std::string(itemsOn(shelf).items[item].id) : std::to_string(item));
}

bool isKnownItem(const std::string& key) {
    for (std::size_t i = 0; i < kFinishes.size(); ++i) {
        if (finishKey(i) == key) {
            return true;
        }
    }
    for (std::size_t i = 0; i < kCharms.size(); ++i) {
        if (charmKey(i) == key) {
            return true;
        }
    }
    for (std::size_t shelf = 0; shelf < kShelfCount; ++shelf) {
        const auto name = static_cast<Shelf>(shelf);
        for (std::size_t i = 0; i < itemsOn(name).count; ++i) {
            if (itemKey(name, i) == key) {
                return true;
            }
        }
    }
    return false;
}

// Takes the price in the right money. Nothing changes if there is too little.
bool pay(SaveData* save, int price, int diamonds) {
    int& money = diamonds > 0 ? save->diamonds : save->coins;
    const int cost = diamonds > 0 ? diamonds : price;
    if (money < cost) {
        return false;
    }
    money -= cost;
    return true;
}

}  // namespace

bool SaveData::owns(Shelf shelf, std::size_t item) const {
    return itemsOn(shelf).items[item].price == 0 || bought.count(itemKey(shelf, item)) > 0;
}

bool SaveData::buy(Shelf shelf, std::size_t item) {
    if (owns(shelf, item)) {
        return true;
    }
    if (!pay(this, itemsOn(shelf).items[item].price, itemsOn(shelf).items[item].diamonds)) {
        return false;
    }
    bought.insert(itemKey(shelf, item));
    return true;
}

bool SaveData::ownsFinish(std::size_t finish) const {
    return kFinishes[finish].price == 0 || bought.count(finishKey(finish)) > 0;
}

bool SaveData::buyFinish(std::size_t finish) {
    if (ownsFinish(finish)) {
        return true;
    }
    if (kFinishes[finish].onlyDrawn() || !pay(this, kFinishes[finish].price, kFinishes[finish].diamonds)) {
        return false;
    }
    bought.insert(finishKey(finish));
    return true;
}

void SaveData::winFinish(std::size_t finish) { bought.insert(finishKey(finish)); }

void SaveData::winCharm(std::size_t which) { bought.insert(charmKey(which)); }

void SaveData::win(Shelf shelf, std::size_t item) { bought.insert(itemKey(shelf, item)); }

void SaveData::addCoins(int amount) { coins = std::clamp(coins + amount, 0, kMostCoins); }

void SaveData::addDiamonds(int amount) { diamonds = std::clamp(diamonds + amount, 0, kMostCoins); }

bool SaveData::hasTitle(std::size_t title) const { return bought.count(std::string("title/") + kTitles[title].id) > 0; }

bool SaveData::winTitle(std::size_t title) { return bought.insert(std::string("title/") + kTitles[title].id).second; }

bool SaveData::ownsCharm(std::size_t which) const {
    return kCharms[which].price == 0 || bought.count(charmKey(which)) > 0;
}

bool SaveData::buyCharm(std::size_t which) {
    if (ownsCharm(which)) {
        return true;
    }
    if (coins < kCharms[which].price) {
        return false;
    }
    coins -= kCharms[which].price;
    bought.insert(charmKey(which));
    return true;
}

std::size_t SaveData::itemsOf(SkinKind kind) {
    Shelf shelf{};
    return shelfOf(kind, &shelf) ? itemsOn(shelf).count : kind == SkinKind::kGun ? kGunCount : 1;
}

std::size_t SaveData::finishOn(SkinKind kind, std::size_t item) const {
    const auto found = skins.find(skinKey(kind, item));
    if (found == skins.end() || (kind != SkinKind::kGun && found->second < kFinishes.size() && !suitsOthers(kFinishes[found->second]))) {
        return 0;  // also repairs what was saved before
    }
    return found->second;
}

void SaveData::setFinish(SkinKind kind, std::size_t item, std::size_t finish) {
    if (finish == 0) {
        skins.erase(skinKey(kind, item));
    } else {
        skins[skinKey(kind, item)] = finish;
    }
}

void SaveData::finishEverywhere(std::size_t finish) {
    for (std::size_t k = 0; k < kSkinKinds; ++k) {
        const auto kind = static_cast<SkinKind>(k);
        for (std::size_t i = kind == SkinKind::kGun ? 1 : 0; i < itemsOf(kind) && kind != SkinKind::kOutfit; ++i) {
            if (finish >= kFinishes.size() || (kind == SkinKind::kGun ? suitsGun(kFinishes[finish], i) : suitsOthers(kFinishes[finish]))) {
                setFinish(kind, i, finish);
            }
        }
    }
}

Skins SaveData::skinsNow() const {
    Skins now;
    const auto on = [this](SkinKind kind, std::size_t item) {
        const std::size_t finish = finishOn(kind, item);
        return finish == 0 ? nullptr : &kFinishes[finish];
    };
    for (std::size_t i = 1; i < kGunCount; ++i) {
        now.guns[i] = on(SkinKind::kGun, i);
        if (now.guns[i] != nullptr && !suitsGun(*now.guns[i], i)) {
            now.guns[i] = nullptr;
        }
    }
    now.outfit = on(SkinKind::kOutfit, wornOn(Shelf::kOutfit));
    if (now.outfit == nullptr && kOutfits[wornOn(Shelf::kOutfit)].dress != nullptr) {
        const std::size_t own = kFinishes.find(kOutfits[wornOn(Shelf::kOutfit)].dress);
        now.outfit = own < kFinishes.size() ? &kFinishes[own] : nullptr;
    }
    now.blade = on(SkinKind::kBlade, wornOn(Shelf::kBlade));
    now.pack = on(SkinKind::kPack, wornOn(Shelf::kPack));
    now.pet = on(SkinKind::kPet, wornOn(Shelf::kPet));
    now.rides = {on(SkinKind::kRide, 0)};
    now.charm = charm;
    return now;
}

void SaveData::takeGift(int64_t today) {
    if (giftReady(today)) {
        coins = std::min(coins + kDailyGift, kMostCoins);
        addDiamonds(kDailyDiamonds);
        lastGiftDay = today;
    }
}

std::string SaveData::toText() const {
    std::ostringstream out;
    out << "version=1\n"
        << "coins=" << coins << "\n"
        << "diamonds=" << diamonds << "\n"
        << "player=" << playerNumber << "\n"
        << "body=" << (woman ? 1 : 0) << "\n"
        << "warrior=1\n"
        << "team=" << teamSize << "\n"
        << "graphics=" << quality << "\n"
        << "frameRate=" << fps << "\n"
        << "lookSpeed=" << lookSpeed << "\n"
        << "bots=" << bots << "\n"
        << "music=" << (music ? 1 : 0) << "\n"
        << "reload=" << reloadStyle << "\n"
        << "hold=" << hold << "\n"
        << "aimHelp=" << aimHelp << "\n"
        << "sense=" << sense[0] << ' ' << sense[1] << ' ' << sense[2] << ' ' << sense[3] << ' ' << sense[4] << ' ' << sense[5] << "\n"
        << "viewFar=" << viewFar << "\n"
        << "viewWide=" << viewWide << "\n"
        << "listen=" << listen << "\n"
        << "smartPick=" << (smartPick ? 1 : 0) << "\n"
        << "wins=" << wins << "\n"
        << "sound=" << sound << "\n"
        << "effects=" << (effects ? 1 : 0) << "\n"
        << "netLine=" << (showFps ? 1 : 0) << "\n"
        << "giftDay=" << lastGiftDay << "\n"
        << "freeDraw=" << lastFreeDraw << "\n"
        << "sinceBest=" << drawsSinceBest << "\n"
        << "diamondDraws=" << diamondDraws << "\n"
        << "season=" << season << "\n"
        << "points=" << points << "\n"
        << "seasonBest=" << seasonBest << "\n"
        << "seasonMatches=" << seasonMatches << "\n"
        << "seasonWins=" << seasonWins << "\n"
        << "seasonKills=" << seasonKills << "\n"
        << "map=" << map << "\n"
        << "offered=" << offered << "\n";
    for (const auto& [id, day] : adsUntil) {
        out << "ad=" << id << ":" << day << "\n";
    }
    out << controls.toText();
    for (const auto& [number, best] : past) {
        out << "past=" << number << ":" << best << "\n";
    }
    for (const std::string& key : bought) {
        out << "own=" << key << "\n";
    }
    for (const auto& [key, finish] : skins) {
        out << "skin=" << key << ":" << kFinishes[finish].id << "\n";
    }
    out << "charm=" << kCharms[charm].id << "\n";
    for (std::size_t shelf = 0; shelf < kShelfCount; ++shelf) {
        out << "wear=" << itemKey(static_cast<Shelf>(shelf), worn[shelf]) << "\n";
    }
    out << "wear=" << itemKey(Shelf::kOutfit, hers) << "\n";
    return out.str();
}

SaveData SaveData::fromText(const std::string& text) {
    SaveData save;
    std::istringstream lines(text);
    std::string line;
    std::set<std::string> wear;
    std::set<std::string> skinned;
    std::string charmId;
    bool bodyKnown = false;
    bool warriorKnown = false;
    while (std::getline(lines, line)) {
        const std::size_t split = line.find('=');
        if (split == std::string::npos) {
            continue;
        }
        const std::string key = line.substr(0, split);
        const std::string value = line.substr(split + 1);
        if (key == "own") {
            // Things from a download stay with the player, also while the download is missing.
            if (isKnownItem(value) || (value.size() < 64 && value.find('/') != std::string::npos && save.bought.size() < 1000)) {
                save.bought.insert(value);
            }
            continue;
        }
        if (key == "control") {
            save.controls.readLine(value);
            continue;
        }
        if (key == "skin") {
            skinned.insert(value);
            continue;
        }
        if (key == "map") {
            // An island that is not there any more is replaced when a match begins.
            save.map = value.substr(0, 24);
            continue;
        }
        if (key == "ad") {
            const std::size_t colon = value.rfind(':');
            if (colon != std::string::npos && colon <= 24 && save.adsUntil.size() < 40) {
                save.adsUntil[value.substr(0, colon)] = std::strtoll(value.c_str() + colon + 1, nullptr, 10);
            }
            continue;
        }
        if (key == "charm") {
            charmId = value;
            continue;
        }
        if (key == "past") {
            int older = 0;
            int best = 0;
            if (std::sscanf(value.c_str(), "%d:%d", &older, &best) == 2 && older > 0 && older < 100000 && save.past.size() < 60) {
                save.past[older] = std::clamp(best, 0, kLevels - 1);
            }
            continue;
        }
        if (key == "wear") {
            wear.insert(value);
            continue;
        }
        long long number = 0;
        if (std::sscanf(value.c_str(), "%lld", &number) != 1) {
            continue;
        }
        const auto limited = [number](long long low, long long high) {
            return static_cast<int>(std::clamp(number, low, high));
        };
        if (key == "coins") {
            save.coins = limited(0, kMostCoins);
        } else if (key == "diamonds") {
            save.diamonds = limited(0, kMostCoins);
        } else if (key == "hold") {
            save.hold = limited(0, static_cast<int>(kGunCount) - 1);
        } else if (key == "diamondDraws") {
            save.diamondDraws = limited(0, 1000);
        } else if (key == "season") {
            save.season = limited(0, 100000);
        } else if (key == "points") {
            save.points = limited(0, kMostPoints);
        } else if (key == "seasonBest") {
            save.seasonBest = limited(0, kLevels - 1);
        } else if (key == "seasonMatches") {
            save.seasonMatches = limited(0, 1000000);
        } else if (key == "seasonWins") {
            save.seasonWins = limited(0, 1000000);
        } else if (key == "seasonKills") {
            save.seasonKills = limited(0, 10000000);
        } else if (key == "player") {
            save.playerNumber = limited(0, 99999);
        } else if (key == "body") {
            save.woman = number != 0;
            bodyKnown = true;
        } else if (key == "warrior") {
            warriorKnown = true;
        } else if (key == "team" && (number == 1 || number == 2 || number == 4)) {
            save.teamSize = limited(1, 4);
        } else if (key == "graphics") {
            save.quality = limited(0, 3);
        } else if (key == "frameRate" && (number == 0 || number == 30 || number == 60 ||
                                          number == 90 || number == 120)) {
            save.fps = limited(0, 120);
        } else if (key == "music") {
            save.music = limited(0, 1) == 1;
        } else if (key == "reload") {
            save.reloadStyle = limited(0, 2);
        } else if (key == "aimHelp") {
            save.aimHelp = limited(0, 2);
        } else if (key == "sense") {
            std::istringstream numbers(value);
            for (int& s : save.sense) {
                int read = 100;
                if (numbers >> read) {
                    s = std::clamp(read, kLeastSense, kMostSense);
                }
            }
        } else if (key == "viewFar") {
            save.viewFar = limited(kNearestView, kFarthestView);
        } else if (key == "viewWide") {
            save.viewWide = limited(kNarrowView, kWideView);
        } else if (key == "listen") {
            save.listen = limited(0, 2);
        } else if (key == "smartPick") {
            save.smartPick = number != 0;
        } else if (key == "bots") {
            save.bots = limited(0, 2);
        } else if (key == "wins") {
            save.wins = limited(0, 1000000);
        } else if (key == "sound") {
            save.sound = limited(0, 2);
        } else if (key == "lookSpeed") {
            save.lookSpeed = limited(0, 2);
        } else if (key == "effects") {
            save.effects = number != 0;
        } else if (key == "netLine") {
            save.showFps = number != 0;
        } else if (key == "giftDay") {
            save.lastGiftDay = number;
        } else if (key == "freeDraw") {
            save.lastFreeDraw = number;
        } else if (key == "sinceBest") {
            save.drawsSinceBest = limited(0, 1000);
        } else if (key == "offered") {
            save.offered = limited(0, 1000000);
        }
    }
    save.seasonBest = std::max(save.seasonBest, levelFor(save.points));
    // Only items the player owns can be worn.
    for (std::size_t shelf = 0; shelf < kShelfCount; ++shelf) {
        const auto name = static_cast<Shelf>(shelf);
        for (std::size_t i = 0; i < itemsOn(name).count; ++i) {
            if (wear.count(itemKey(name, i)) > 0 && save.owns(name, i)) {
                save.wear(name, i);
            }
        }
    }
    if (!bodyKnown) {
        // Before 0.11.0 every outfit was its own hero. Whoever wore one of these keeps playing a woman.
        for (const char* id : {"outfit/jade", "outfit/sakura", "outfit/lotus", "outfit/phoenix", "outfit/mage"}) {
            save.woman = save.woman || itemKey(Shelf::kOutfit, save.worn[0]) == id;
        }
    }
    if (!warriorKnown && itemKey(Shelf::kOutfit, save.worn[0]) == "outfit/mage") {
        // Before 0.13.0 this was a robe. The man gets the clothes of a warrior once; the player can change back.
        save.wear(Shelf::kOutfit, kWarriorClothes);
    }
    for (std::size_t k = 0; k < kSkinKinds; ++k) {
        const auto kind = static_cast<SkinKind>(k);
        for (std::size_t i = 0; i < itemsOf(kind); ++i) {
            for (std::size_t f = 1; f < kFinishes.size(); ++f) {
                if (skinned.count(skinKey(kind, i) + ":" + kFinishes[f].id) > 0 && save.ownsFinish(f)) {
                    save.setFinish(kind, i, f);
                }
            }
        }
    }
    for (std::size_t i = 0; i < kCharms.size(); ++i) {
        if (charmId == kCharms[i].id && save.ownsCharm(i)) {
            save.charm = i;
        }
    }
    return save;
}

bool writeSave(const std::string& path, const SaveData& save) {
    const std::string next = path + ".new";
    {
        std::ofstream file(next, std::ios::binary | std::ios::trunc);
        file << save.toText();
        file.flush();
        if (!file) {
            return false;
        }
    }
    return std::rename(next.c_str(), path.c_str()) == 0;
}

SaveData readSave(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    std::ostringstream text;
    text << file.rdbuf();
    return SaveData::fromText(text.str());
}

}  // namespace totoyo
