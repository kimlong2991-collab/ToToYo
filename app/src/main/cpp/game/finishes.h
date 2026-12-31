#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "core/color.h"
#include "core/shelfful.h"

namespace totoyo {

// How a finish covers a surface. Same numbers as in render/scene_renderer.cpp.
enum class Pattern { kNone, kPaint, kCamo, kTiger, kScales, kCarbon, kMetal, kMarble, kGalaxy, kLava, kCircuit, kPetals, kIce, kPicture, kCode };

enum class Quality { kRare, kEpic, kLegendary, kMythic };

constexpr int kGunBodies = 2;  // built by scenes/guns.cpp
constexpr int kFileBody = 3;   // a model from a file

// A design that can be put on every weapon, backpack, pet, vehicle and outfit.
struct Finish {
    const char* id;  // written to the save file: never change it
    const char* name;
    Quality quality;
    int price;       // 0: every player owns it
    Pattern pattern;
    Color dark;
    Color main;
    Color light;
    float size;      // how often the pattern repeats in a meter
    float metal;     // 0 matte paint, 1 polished metal
    bool dragon = false;  // a dragon of light flies around the gun
    // Weapons get another body: 1 QBZ, 2 AK-47 (both only rifles of the section AR), 3 a model from a file. 0 keeps their own.
    int body = 0;
    // These cannot be bought. They are only in the Lucky Draw.
    bool drawOnly = false;
    int diamonds = 0;  // above 0: costs diamonds. The price then only says how rare it is
    // From the server:
    bool closed = false;  // cannot be bought or won right now
    int64_t until = 0;    // when the offer ends, in milliseconds since 1970
    int was = 0;          // the price before the sale
    const char* picture = nullptr;  // a file of the download, for the pattern kPicture
    const char* effect = nullptr;   // code of the download, see render/live_effects.h. With kCode it also paints the surface
    // For body 3. All of it can come with a download:
    const char* model = "khmerdragon";  // models/NAME.glb
    unsigned fits = 1;                  // one bit for each Section that gets this body
    bool flames = false;                // fire in the light color. models/NAME-fire.png says where it burns
    float fire[4] = {};                 // width and height of this picture in meters, then its middle: up and to the front
    constexpr bool onlyDrawn() const { return dragon || body > 0 || drawOnly; }
};

constexpr std::array<Finish, 32> kFirstFinishes{{
    {"plain", "Factory", Quality::kRare, 0, Pattern::kNone, {}, {}, {}, 1.0f, 0.0f},
    {"jungle", "Jungle Camo", Quality::kRare, 0, Pattern::kCamo, rgb(0x20281A), rgb(0x4C5A32), rgb(0x8A8458), 5.0f, 0.10f},
    {"desert", "Desert Camo", Quality::kRare, 200, Pattern::kCamo, rgb(0x5C4A34), rgb(0x9C8462), rgb(0xC9B48C), 5.0f, 0.10f},
    {"arctic", "Arctic Camo", Quality::kRare, 200, Pattern::kCamo, rgb(0x5C6872), rgb(0xA9B4BC), rgb(0xE4E8EA), 5.0f, 0.12f},
    {"carbon", "Carbon Black", Quality::kRare, 300, Pattern::kCarbon, rgb(0x0C0D10), rgb(0x2A2D33), rgb(0x8A1420), 60.0f, 0.55f},
    {"tiger", "Tiger Soul", Quality::kEpic, 500, Pattern::kTiger, rgb(0x14100E), rgb(0xC46A1C), rgb(0xE9C27A), 9.0f, 0.20f},
    {"jade", "Imperial Jade", Quality::kEpic, 600, Pattern::kMarble, rgb(0x0E4A38), rgb(0x3E9A78), rgb(0xE0C06A), 6.0f, 0.45f},
    {"ocean", "Deep Ocean", Quality::kEpic, 600, Pattern::kScales, rgb(0x08182E), rgb(0x14568A), rgb(0x58C6DA), 26.0f, 0.60f},
    {"sakura", "Falling Sakura", Quality::kEpic, 700, Pattern::kPetals, rgb(0x3A1C34), rgb(0xE9DCE2), rgb(0xE46A98), 16.0f, 0.25f},
    {"circuit", "Neon Circuit", Quality::kEpic, 700, Pattern::kCircuit, rgb(0x101319), rgb(0x252B36), rgb(0x22D8FF), 16.0f, 0.50f},
    {"dragon", "Crimson Dragon", Quality::kLegendary, 1200, Pattern::kScales, rgb(0x22060A), rgb(0x9A1420), rgb(0xF0B040), 22.0f, 0.70f},
    {"gold", "Royal Gold", Quality::kLegendary, 1500, Pattern::kMetal, rgb(0x6E4410), rgb(0xE0A030), rgb(0xFFE6A0), 8.0f, 1.0f},
    {"ice", "Frozen Heart", Quality::kLegendary, 1500, Pattern::kIce, rgb(0x1E4C78), rgb(0x8CC8E8), rgb(0xF2FBFF), 7.0f, 0.80f},
    {"lava", "Volcano", Quality::kLegendary, 1800, Pattern::kLava, rgb(0x120C0A), rgb(0x38221C), rgb(0xFF6A14), 5.0f, 0.15f},
    {"galaxy", "Star River", Quality::kMythic, 3000, Pattern::kGalaxy, rgb(0x0A0824), rgb(0x4A2A9C), rgb(0x7CE0FF), 5.0f, 0.60f},
    {"angkor", "Angkor Glory", Quality::kMythic, 3000, Pattern::kMarble, rgb(0x2A0E12), rgb(0x7E1A24), rgb(0xFFC858), 9.0f, 0.75f},
    {"redlight", "Fire Dragon Light", Quality::kMythic, 4000, Pattern::kLava, rgb(0x16060A), rgb(0x5A0E16), rgb(0xFF4A1C), 6.0f, 0.55f, true},
    {"bluelight", "Ice Dragon Light", Quality::kMythic, 4000, Pattern::kScales, rgb(0x061228), rgb(0x0E4A96), rgb(0x48C8FF), 24.0f, 0.75f, true},
    {"goldlight", "Gold Dragon Light", Quality::kMythic, 4000, Pattern::kScales, rgb(0x2A1406), rgb(0xA86A14), rgb(0xFFC83C), 24.0f, 0.85f, true},
    {"lotusqbz", "QBZ Moon Lotus", Quality::kMythic, 4500, Pattern::kPetals, rgb(0x2A1C54), rgb(0xE6E2F4), rgb(0xA06CF0), 16.0f, 0.45f, false, 1},
    {"nagaak", "AK-47 Golden Naga", Quality::kMythic, 4500, Pattern::kScales, rgb(0x04201A), rgb(0x0E6A50), rgb(0xF0C050), 24.0f, 0.80f, true, 2},
    {"emberkbach", "Ember Kbach", Quality::kLegendary, 1500, Pattern::kCircuit, rgb(0x240A06), rgb(0x7A1C12), rgb(0xFFB03C), 11.0f, 0.60f, false, 0, false, 180},
    {"moonsilk", "Moon Lotus Silk", Quality::kLegendary, 1500, Pattern::kPetals, rgb(0x101E4A), rgb(0xBFD0F4), rgb(0x7A8CFF), 12.0f, 0.55f, false, 0, false, 200},
    {"sunroyal", "Royal Sun", Quality::kMythic, 3000, Pattern::kScales, rgb(0x6A2C04), rgb(0xE8A41C), rgb(0xFFF2A8), 18.0f, 0.90f, false, 0, false, 320},
    {"voidnaga", "Void Naga", Quality::kMythic, 3000, Pattern::kGalaxy, rgb(0x0C0420), rgb(0x5A1CB4), rgb(0xE08CFF), 7.0f, 0.65f, false, 0, false, 320},
    {"khmerdragon", "Khmer Dragon Royal Angkor", Quality::kMythic, 6000, Pattern::kScales, rgb(0x0A1238), rgb(0xE0A030), rgb(0x2E9BFF), 24.0f, 0.90f, false, kFileBody},
    // Simple two-color gun skins: only from the Lucky Draw and the Lucky Wheel.
    {"duoredblack", "Red Black", Quality::kRare, 200, Pattern::kPaint, rgb(0x141416), rgb(0xC8202A), rgb(0xC8202A), 1.0f, 0.2f, false, 0, true},
    {"duobluewhite", "Blue White", Quality::kRare, 200, Pattern::kPaint, rgb(0xEEF0F4), rgb(0x1E5AC8), rgb(0x1E5AC8), 1.0f, 0.2f, false, 0, true},
    {"duogoldblack", "Gold Black", Quality::kRare, 200, Pattern::kPaint, rgb(0x141416), rgb(0xE0A030), rgb(0xE0A030), 1.0f, 0.2f, false, 0, true},
    {"duogreenblack", "Green Black", Quality::kRare, 200, Pattern::kPaint, rgb(0x141416), rgb(0x2E8C46), rgb(0x2E8C46), 1.0f, 0.2f, false, 0, true},
    {"duopinkwhite", "Pink White", Quality::kRare, 200, Pattern::kPaint, rgb(0xF4EEF0), rgb(0xE86AA0), rgb(0xE86AA0), 1.0f, 0.2f, false, 0, true},
    {"duopurpleblack", "Purple Black", Quality::kRare, 200, Pattern::kPaint, rgb(0x141416), rgb(0x6A32B4), rgb(0x6A32B4), 1.0f, 0.2f, false, 0, true},
}};
// Downloads can add more, see game/content.h.
inline Shelfful<Finish> kFinishes{kFirstFinishes};

// Guns wear only the factory look, a two-color skin, or the royal Khmer dragon (AK-47 only, place 1).
inline bool suitsGun(const Finish& finish, std::size_t gun) {
    const std::string_view id(finish.id);
    return id == "plain" || id.substr(0, 3) == "duo" || (id == "khmerdragon" && gun == 1);
}

// The same for things that are no guns: the royal dragon never goes on them.
inline bool suitsOthers(const Finish& finish) { return std::string_view(finish.id) != "khmerdragon"; }

struct QualityLook {
    const char* name;
    Color color;
};
constexpr std::array<QualityLook, 4> kQualities{{
    {"Rare", rgb(0x4A8FE0)}, {"Epic", rgb(0xA24AE0)}, {"Legendary", rgb(0xE0488C)}, {"Mythic", rgb(0xE8782A)}}};

// Small things that hang from a weapon.
struct Charm {
    const char* id;  // written to the save file: never change it
    const char* name;
    Quality quality;
    int price;
    bool closed = false;
    int64_t until = 0;
    int was = 0;
    int diamonds = 0;
};
constexpr std::array<Charm, 7> kFirstCharms{{
    {"none", "No ornament", Quality::kRare, 0},
    {"star", "Lucky Star", Quality::kRare, 0},
    {"bell", "Temple Bell", Quality::kRare, 150},
    {"lantern", "Festival Lantern", Quality::kEpic, 300},
    {"fish", "Golden Carp", Quality::kEpic, 400},
    {"lotus", "Pink Lotus", Quality::kLegendary, 700},
    {"moon", "Moon Jade", Quality::kLegendary, 900},
}};
inline Shelfful<Charm> kCharms{kFirstCharms};

}  // namespace totoyo
