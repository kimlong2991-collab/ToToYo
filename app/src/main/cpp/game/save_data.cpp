#include "game/save_data.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace totoyo {
namespace {

constexpr std::array<const char*, kShelfCount> kShelfNames{"outfit", "blade", "pet", "sky", "pack", "drop"};
constexpr int kMostCoins = 9999999;

std::string itemKey(Shelf shelf, std::size_t item) {
    return std::string(kShelfNames[static_cast<std::size_t>(shelf)]) + "/" +
           itemsOn(shelf).items[item].id;
}

bool isKnownItem(const std::string& key) {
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

}  // namespace

bool SaveData::owns(Shelf shelf, std::size_t item) const {
    return itemsOn(shelf).items[item].price == 0 || bought.count(itemKey(shelf, item)) > 0;
}

bool SaveData::buy(Shelf shelf, std::size_t item) {
    if (owns(shelf, item)) {
        return true;
    }
    const int price = itemsOn(shelf).items[item].price;
    if (coins < price) {
        return false;
    }
    coins -= price;
    bought.insert(itemKey(shelf, item));
    return true;
}

void SaveData::takeGift(int64_t today) {
    if (giftReady(today)) {
        coins = std::min(coins + kDailyGift, kMostCoins);
        lastGiftDay = today;
    }
}

std::string SaveData::toText() const {
    std::ostringstream out;
    out << "version=1\n"
        << "coins=" << coins << "\n"
        << "player=" << playerNumber << "\n"
        << "team=" << teamSize << "\n"
        << "quality=" << quality << "\n"
        << "frameRate=" << fps << "\n"
        << "lookSpeed=" << lookSpeed << "\n"
        << "bots=" << bots << "\n"
        << "music=" << (music ? 1 : 0) << "\n"
        << "reload=" << reloadStyle << "\n"
        << "wins=" << wins << "\n"
        << "sound=" << sound << "\n"
        << "effects=" << (effects ? 1 : 0) << "\n"
        << "showFps=" << (showFps ? 1 : 0) << "\n"
        << "giftDay=" << lastGiftDay << "\n"
        << "dataOffered=" << (dataOffered ? 1 : 0) << "\n";
    out << controls.toText();
    for (const std::string& key : bought) {
        out << "own=" << key << "\n";
    }
    for (std::size_t shelf = 0; shelf < kShelfCount; ++shelf) {
        out << "wear=" << itemKey(static_cast<Shelf>(shelf), worn[shelf]) << "\n";
    }
    return out.str();
}

SaveData SaveData::fromText(const std::string& text) {
    SaveData save;
    std::istringstream lines(text);
    std::string line;
    std::set<std::string> wear;
    while (std::getline(lines, line)) {
        const std::size_t split = line.find('=');
        if (split == std::string::npos) {
            continue;
        }
        const std::string key = line.substr(0, split);
        const std::string value = line.substr(split + 1);
        if (key == "own") {
            if (isKnownItem(value)) {
                save.bought.insert(value);
            }
            continue;
        }
        if (key == "control") {
            save.controls.readLine(value);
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
        } else if (key == "player") {
            save.playerNumber = limited(0, 99999);
        } else if (key == "team" && (number == 1 || number == 2 || number == 4)) {
            save.teamSize = limited(1, 4);
        } else if (key == "quality") {
            save.quality = limited(0, 2);
        } else if (key == "frameRate" && (number == 0 || number == 30 || number == 60 ||
                                          number == 90 || number == 120)) {
            save.fps = limited(0, 120);
        } else if (key == "music") {
            save.music = limited(0, 1) == 1;
        } else if (key == "reload") {
            save.reloadStyle = limited(0, 2);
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
        } else if (key == "showFps") {
            save.showFps = number != 0;
        } else if (key == "giftDay") {
            save.lastGiftDay = number;
        } else if (key == "dataOffered") {
            save.dataOffered = number != 0;
        }
    }
    // Only items the player owns can be worn.
    for (std::size_t shelf = 0; shelf < kShelfCount; ++shelf) {
        const auto name = static_cast<Shelf>(shelf);
        for (std::size_t i = 0; i < itemsOn(name).count; ++i) {
            if (wear.count(itemKey(name, i)) > 0 && save.owns(name, i)) {
                save.worn[shelf] = i;
            }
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
