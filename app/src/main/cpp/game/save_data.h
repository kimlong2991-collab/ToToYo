#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>

#include "game/catalog.h"
#include "ui/control_layout.h"

namespace totoyo {

// Everything the game remembers between starts.
struct SaveData {
    int coins = 1000;
    int playerNumber = 0;                         // 0: not chosen yet
    std::array<std::size_t, kShelfCount> worn{};  // place of the item in use on each shelf
    std::set<std::string> bought;                 // like "outfit/azure"
    int teamSize = 1;                             // 1, 2 or 4
    int quality = 1;                              // 0 low, 1 medium, 2 high
    int fps = 0;                                  // 30, 60, 90, 120 or 0: as fast as the screen
    int sound = 2;                                // 0 off, 1 quiet, 2 normal
    bool music = true;                            // on the title and home screens
    int reloadStyle = 0;                          // a place in kReloadNames
    int bots = 1;                                 // 0 easy, 1 normal, 2 hard
    ControlLayout controls;
    int wins = 0;
    int lookSpeed = 1;                            // 0 slow, 1 normal, 2 fast
    bool effects = true;
    bool showFps = false;
    int64_t lastGiftDay = -1;
    bool dataOffered = false;

    std::size_t wornOn(Shelf shelf) const { return worn[static_cast<std::size_t>(shelf)]; }
    void wear(Shelf shelf, std::size_t item) { worn[static_cast<std::size_t>(shelf)] = item; }
    bool owns(Shelf shelf, std::size_t item) const;
    // Pays for the item and keeps it. Returns false, changing nothing, if there are too few coins.
    bool buy(Shelf shelf, std::size_t item);

    bool giftReady(int64_t today) const { return today > lastGiftDay; }
    void takeGift(int64_t today);

    std::string toText() const;
    // Unknown or damaged lines keep their normal value, so an old or broken file still loads.
    static SaveData fromText(const std::string& text);
};

constexpr int kDailyGift = 200;

// Writes to a second file first, so a crash or empty battery never destroys the old save.
bool writeSave(const std::string& path, const SaveData& save);
// Returns a fresh save if there is no file.
SaveData readSave(const std::string& path);

}  // namespace totoyo
