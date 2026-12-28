#pragma once

#include <array>
#include <cstddef>

#include "core/color.h"

namespace totoyo {

enum class Shelf { kOutfit, kBlade, kPet, kSky, kPack, kDrop, kHair };
constexpr std::size_t kShelfCount = 7;

// What an item changes in the 3D world. Each shelf uses the colors in its own way.
struct Item {
    const char* id;    // written to the save file: never change it
    const char* name;
    int price;         // 0: every player owns it
    Color main;
    Color accent;
    bool needsGameData = false;
    const char* model = nullptr;  // clothes with an own body: characters/<model>.glb
};

constexpr std::array<Item, 12> kOutfits{{
    {"crimson", "Black Dragon", 0, rgb(0x211C20), rgb(0xA8202A)},
    {"azure", "Ice Guardian", 600, rgb(0xBFD0E4), rgb(0x2C6CB4)},
    {"jade", "Jade Ranger", 600, rgb(0xB4CCBC), rgb(0x2E8C68)},
    {"ink", "Shadow Hunter", 800, rgb(0x18161C), rgb(0x6A4CB0)},
    {"sakura", "Blossom Swordsman", 900, rgb(0xD4C2C4), rgb(0xD8688C)},
    {"gold", "Golden Emperor", 1200, rgb(0x7E1C1E), rgb(0xD8982C)},
    {"captain", "Sky Captain", 0, rgb(0xCDCFD6), rgb(0x3C3678)},
    {"snow", "Snow Peak Knight", 0, rgb(0xC9CFD6), rgb(0x5E8CB4)},
    {"lotus", "Violet Lotus Lord", 0, rgb(0xC2BAD4), rgb(0x5E50A4)},
    {"phoenix", "Phoenix General", 1500, rgb(0x9A1A22), rgb(0xE07A20)},
    {"mage", "Fire Warlord", 0, rgb(0x1E1A1E), rgb(0xD8401C)},
    {"angkor", "Angkor Sun Warrior", 0, rgb(0x2A2C8C), rgb(0xD8982C), false, "angkor"},
}};

// What a new player wears. It is also the first one in the list.
constexpr std::size_t kWarriorClothes = 11;

// The two characters. The clothes are for the man.
constexpr std::array<const char*, 2> kBodies{"Male", "Female"};

// The woman has one look only: her own model from characters/female.glb. Where the light of the
// clothes counts, these are hers. They also stand in when the file is missing.
constexpr std::size_t kFemaleClothes = 7;
constexpr const char* kFemaleName = "Snow Angel";

// What the skins screen tells about each piece of clothes, in the same order.
struct ClothesStory {
    const char* power;
    std::array<const char*, 3> lines;
};
constexpr std::array<ClothesStory, kOutfits.size()> kStories{{
    {"Fire of the red dragon", {"Black silk with a dragon in", "gold thread. It feels warm,", "even in the coldest wind."}},
    {"Shield of eternal ice", {"Ice armor from the deepest", "lake. No arrow has ever", "gone through it."}},
    {"Song of the jade forest", {"Green silk from a forest", "where the trees sing. As", "light as a leaf."}},
    {"Shadow of the last night", {"Dyed with ink that never", "dries. In the dark nobody", "sees who wears it."}},
    {"Wind of spring blossoms", {"Petals dance around it.", "They look soft, but they", "are sharper than steel."}},
    {"Light of the golden sun", {"Red and gold from the old", "palace. It shines at the", "first light of the day."}},
    {"Star of the high sea", {"The coat of an airship", "captain: first to jump,", "last to leave."}},
    {"Breath of the snow peak", {"White silk from a temple", "above the clouds. Snow", "never melts on it."}},
    {"Dream of the violet lotus", {"Woven at the moon lake,", "one flower for every", "night of the year."}},
    {"Wings of the phoenix", {"It burned once and came", "back more beautiful than", "it was before."}},
    {"Storm of living fire", {"Black iron from a volcano.", "The fire inside never goes", "out and never hurts him."}},
    {"Light of the sun temple", {"Gold crown, long hair and a", "naga sword. He guards the", "stone towers at sunrise."}},
}};

constexpr ClothesStory kFemaleStory{"Wings of the first snow", {"She came down with the", "first snow. Her ears hear", "every step in the grass."}};

constexpr std::array<Item, 3> kBlades{{
    {"ember", "Spirit Blade", 0, rgb(0x30161C), rgb(0xFF2E2E)},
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

// Colors of the hair: from the roots to the tips. The first one belongs to the character.
constexpr std::array<Item, 9> kHairs{{
    {"own", "Natural", 0, rgb(0x1A171C), rgb(0x1A171C)},
    {"black", "Black Silk", 0, rgb(0x17141A), rgb(0x1E1A22)},
    {"silver", "Silver Moon", 300, rgb(0xE2E4EA), rgb(0xA9BCD8)},
    {"flame", "Crimson Flame", 500, rgb(0x5A1016), rgb(0xF0502A)},
    {"ice", "Ice River", 500, rgb(0xDCE8F0), rgb(0x3E9AD8)},
    {"rose", "Rose Petal", 600, rgb(0x7A2E48), rgb(0xF2A0BC)},
    {"sun", "Golden Sun", 700, rgb(0x8A5A1C), rgb(0xF6D884)},
    {"jade", "Jade Spring", 900, rgb(0x12302A), rgb(0x54D0A0)},
    {"star", "Star River", 2000, rgb(0x2C1A6A), rgb(0x66D8FF)},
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
        case Shelf::kHair: return {kHairs.data(), kHairs.size()};
    }
    return {nullptr, 0};
}

}  // namespace totoyo
