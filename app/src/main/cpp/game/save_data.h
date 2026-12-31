#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "game/catalog.h"
#include "game/skins.h"
#include "ui/control_layout.h"

namespace totoyo {

// What a finish can be put on.
enum class SkinKind { kOutfit, kGun, kBlade, kPack, kPet, kRide };
constexpr std::size_t kSkinKinds = 6;

constexpr int kMostPoints = 99999;

// Limits of the page for sensitivity and camera.
constexpr int kLeastSense = 10;
constexpr int kMostSense = 300;
constexpr int kNearestView = 70;
constexpr int kFarthestView = 200;
constexpr int kNarrowView = 50;
constexpr int kWideView = 80;

// Everything the game remembers between starts.
struct SaveData {
    int coins = 1000;
    int diamonds = 100;                           // for special things
    int playerNumber = 0;                         // 0: not chosen yet
    std::array<std::size_t, kShelfCount> worn{kWarriorClothes};  // place of the item in use on each shelf
    bool woman = false;                           // which of the two characters
    std::size_t hers = kAngelClothes;             // what she wears; worn holds the clothes of the man
    std::set<std::string> bought;                 // like "outfit/azure"
    int teamSize = 1;                             // 1, 2 or 4
    int quality = 3;                              // 0 low, 1 medium, 2 high, 3 finds the best by itself
    int fps = 0;                                  // 30, 60, 90, 120 or 0: as fast as the screen
    int sound = 2;                                // 0 off, 1 quiet, 2 normal
    bool music = true;                            // on the title and home screens
    int aimHelp = 0;                              // 0 normal, 1: 10 percent, 2: 20 percent
    std::array<int, 6> sense{100, 100, 100, 100, 100, 100};  // turning speed in percent: free, aiming, x1-x2, x3, x4-x5, x6-x8
    int viewFar = 100;                            // distance of the camera in percent
    int viewWide = 58;                            // how wide it sees, in degrees
    int listen = 2;                               // voices in a match: 0 none, 1 the team, 2 all
    bool smartPick = false;                       // useful things are picked up by themselves
    int hold = 0;                                 // in the hands on the home screen: a place in kGuns, 0 is the blade
    int reloadStyle = 0;                          // a place in kReloadNames
    int bots = 1;                                 // 0 easy, 1 normal, 2 hard
    ControlLayout controls;
    int wins = 0;
    std::string map = "lighthouse";                // id of the island
    int offered = 0;                              // the newest download that was offered
    int lookSpeed = 1;                            // 0 slow, 1 normal, 2 fast
    bool effects = true;
    bool showFps = true;                          // with the ping, at the bottom
    int64_t lastGiftDay = -1;
    std::map<std::string, int64_t> adsUntil;  // pictures at the start that stay away until this day. "" is all of them
    std::map<std::string, std::size_t> skins;     // like "gun/1" to a place in kFinishes
    std::size_t charm = 0;                        // a place in kCharms
    int64_t lastFreeDraw = -1;
    int drawsSinceBest = 0;                       // draws without a legendary prize
    int diamondDraws = 0;                         // the same for the draw with diamonds
    int season = 0;                               // 0: has not played any yet
    int points = 0;                               // of the rank, see game/rank.h
    int seasonBest = 0;                           // the best step in this season
    int seasonMatches = 0;
    int seasonWins = 0;
    int seasonKills = 0;
    std::map<int, int> past;                      // best step of older seasons

    // Clothes: those of the character in use.
    std::size_t wornOn(Shelf shelf) const { return shelf == Shelf::kOutfit && woman ? hers : worn[static_cast<std::size_t>(shelf)]; }
    // Each character keeps its own clothes.
    void wear(Shelf shelf, std::size_t item) {
        (shelf == Shelf::kOutfit && kOutfits[item].woman ? hers : worn[static_cast<std::size_t>(shelf)]) = item;
    }
    bool owns(Shelf shelf, std::size_t item) const;
    // Pays for the item and keeps it. Returns false, changing nothing, if there are too few coins or diamonds.
    bool buy(Shelf shelf, std::size_t item);

    // Finishes belong to the player and can be put on everything.
    bool ownsFinish(std::size_t finish) const;
    bool buyFinish(std::size_t finish);
    void winFinish(std::size_t finish);
    std::size_t finishOn(SkinKind kind, std::size_t item) const;
    void setFinish(SkinKind kind, std::size_t item, std::size_t finish);
    // All weapons, blades, backpacks, pets and vehicles at once. Clothes stay as they are.
    void finishEverywhere(std::size_t finish);
    static std::size_t itemsOf(SkinKind kind);
    bool ownsCharm(std::size_t charm) const;
    bool buyCharm(std::size_t charm);
    void winCharm(std::size_t charm);
    void win(Shelf shelf, std::size_t item);
    void addCoins(int amount);
    void addDiamonds(int amount);
    bool hasTitle(std::size_t title) const;
    // False if it was there already.
    bool winTitle(std::size_t title);
    // What is worn now, for drawing.
    Skins skinsNow() const;

    bool giftReady(int64_t today) const { return today > lastGiftDay; }
    void takeGift(int64_t today);

    std::string toText() const;
    // Unknown or damaged lines keep their normal value, so an old or broken file still loads.
    static SaveData fromText(const std::string& text);
};

// How the save file and the server name a thing, like "outfit/azure".
std::string itemKey(Shelf shelf, std::size_t item);
std::string finishKey(std::size_t finish);
std::string charmKey(std::size_t charm);

constexpr int kDailyGift = 200;
constexpr int kDailyDiamonds = 5;

// Writes to a second file first, so a crash or empty battery never destroys the old save.
bool writeSave(const std::string& path, const SaveData& save);
// Returns a fresh save if there is no file.
SaveData readSave(const std::string& path);

}  // namespace totoyo
