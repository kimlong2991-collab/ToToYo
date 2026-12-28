#pragma once

#include <array>
#include <cstddef>

#include "core/color.h"

namespace totoyo {

enum class Shelf { kOutfit, kBlade, kPet, kSky, kPack, kDrop };
constexpr std::size_t kShelfCount = 6;

// What an item changes in the 3D world. Each shelf uses the colors in its own way.
struct Item {
    const char* id;    // written to the save file: never change it
    const char* name;
    int price;         // 0: every player owns it
    Color main;
    Color accent;
    bool needsGameData = false;
};

constexpr std::array<Item, 7> kOutfits{{
    {"crimson", "Crimson Drake", 0, rgb(0x23232E), rgb(0xD9202C)},
    {"azure", "Azure Storm", 600, rgb(0x1D2C52), rgb(0x2FA8FF)},
    {"jade", "Jade Ranger", 600, rgb(0x1F3A32), rgb(0x3FD08A)},
    {"ink", "Shadow Ink", 800, rgb(0x16161C), rgb(0x8A5CF0)},
    {"sakura", "Sakura Bloom", 900, rgb(0xF2F0F6), rgb(0xF4709E)},
    {"gold", "Golden Dawn", 1200, rgb(0x3A2B22), rgb(0xFFB91E)},
    {"captain", "White Captain", 0, rgb(0xECEDF5), rgb(0x4A4390)},
}};

constexpr std::array<Item, 3> kBlades{{
    {"ember", "Ember Blade", 0, rgb(0x30161C), rgb(0xFF2E2E)},
    {"frost", "Frost Blade", 400, rgb(0x16243A), rgb(0x3CC8FF)},
    {"volt", "Volt Blade", 400, rgb(0x2A2412), rgb(0xFFD42E)},
}};

constexpr std::array<Item, 3> kPets{{
    {"fox", "Yuki the Fox", 0, rgb(0xF6F2F2), rgb(0xE23A3A)},
    {"panda", "Bao the Panda", 800, rgb(0xF7F4EE), rgb(0x24242C)},
    {"owl", "Hoot the Owl", 800, rgb(0x8E6A4C), rgb(0xFFC24A)},
}};

constexpr std::array<Item, 4> kSkies{{
    {"clear", "Clear Day", 0, rgb(0x2C7BE8), rgb(0xBFE6FF)},
    {"day", "Painted Day", 0, rgb(0x185CD6), rgb(0xFFFFFF), true},
    {"sunset", "Sunset Fire", 0, rgb(0x422C84), rgb(0xFFB070), true},
    {"night", "Moon Night", 0, rgb(0x080C2C), rgb(0x96A8E2), true},
}};

// Designs of the backpack. Each has a small, a medium and a large form for level 1, 2 and 3.
constexpr std::array<Item, 8> kPacks{{
    {"dragon", "Red Dragon", 0, rgb(0x1D1D25), rgb(0xE0202C)},
    {"ranger", "Forest Ranger", 0, rgb(0x5E6E38), rgb(0xC9B36A)},
    {"frost", "Frost Armor", 500, rgb(0xC9DDF2), rgb(0x2C7BE8)},
    {"volt", "Volt Runner", 600, rgb(0x20252F), rgb(0x2FB4FF)},
    {"amethyst", "Amethyst Core", 700, rgb(0x2A2438), rgb(0xB04CFF)},
    {"bunny", "Pink Bunny", 800, rgb(0xF27FB4), rgb(0xFFD3E6)},
    {"panda", "Little Panda", 800, rgb(0xF6F4F0), rgb(0x22222A)},
    {"cat", "Lucky Cat", 1000, rgb(0xF2A92E), rgb(0xD9202C)},
}};

// What the way down from the plane looks like.
constexpr std::array<Item, 5> kDrops{{
    {"star", "Star Fall", 0, rgb(0x2A2350), rgb(0xFFD23C)},
    {"comet", "Blue Comet", 400, rgb(0x14264E), rgb(0x3CC8FF)},
    {"sakura", "Sakura Storm", 500, rgb(0x4A2440), rgb(0xFF8CC0)},
    {"meteor", "Fire Meteor", 600, rgb(0x3A1712), rgb(0xFF5A24)},
    {"nova", "Violet Nova", 900, rgb(0x2A1648), rgb(0xC05CFF)},
}};

struct ItemList {
    const Item* items;
    std::size_t count;
};

constexpr ItemList itemsOn(Shelf shelf) {
    switch (shelf) {
        case Shelf::kOutfit: return {kOutfits.data(), kOutfits.size()};
        case Shelf::kBlade: return {kBlades.data(), kBlades.size()};
        case Shelf::kPet: return {kPets.data(), kPets.size()};
        case Shelf::kSky: return {kSkies.data(), kSkies.size()};
        case Shelf::kPack: return {kPacks.data(), kPacks.size()};
        case Shelf::kDrop: return {kDrops.data(), kDrops.size()};
    }
    return {nullptr, 0};
}

}  // namespace totoyo
