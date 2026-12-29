#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include "character/character_model.h"
#include "game/catalog.h"
#include "render/effects.h"

// The pieces of a character. Each function adds one of them to the builder.
namespace totoyo::character {

// Rows of the embroidery picture.
enum class Art { kDragon, kWaves, kLotus, kPanel, kBand };

struct Style {
    enum class Clothes { kRobe, kCoat };
    Clothes clothes = Clothes::kRobe;
    bool woman = false;
    bool armored = false;             // plates over the chest and larger shoulders
    bool warlord = false;             // plates of black iron and an open skirt that leaves the legs free
    bool bare = false;                // a gown that leaves the shoulders free
    Art art = Art::kWaves;            // on the hem
    Color hair = rgb(0x1A171C);
    Color tips = rgb(0x1A171C);
    Color cloth;
    Color accent;
    Color inner = rgb(0xF2EFEA);      // the layer below
    Color trim = rgb(0xE0B45A);       // gold or silver
    Color iris = rgb(0x7A4FC0);
    Color gem = rgb(0x4AA8FF);
    Color energy = rgb(0xFF2E2E);     // the light of the first sword
    Spark::Shape magic = Spark::Shape::kStar;  // what flies around these clothes
    bool ownHead = false;             // the head comes from a file: only the neck is made
    float shoulder() const { return woman ? 0.158f : 0.202f; }
    int detail = 2;                   // 2 player, 1 others, 0 far away
};
// The look of a character in clothes from the catalog, with another hair color if it is given.
Style styleOf(const Item& outfit, const Item* hair, bool woman);

Color skinOf(const Style& style);
// A place above the skull. around 0 is the front, down 0 the crown, lift in meters.
Vec3 skullAt(float around, float down, float lift);
void addHead(CharacterBuilder& b, const Style& style);     // character_face.cpp
void addHair(CharacterBuilder& b, const Style& style);     // character_hair.cpp
void addClothes(CharacterBuilder& b, const Style& style);  // character_clothing.cpp

// Place of a row of the embroidery picture. down goes from the upper edge (0) to the lower edge (1).
float artRow(Art art, float down);

// Small helpers for all parts.
inline float bell(float x, float width) { return std::exp(-(x * x) / (2.0f * width * width)); }
inline float ramp(float from, float to, float at) {
    const float t = std::clamp((at - from) / (to - from), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
inline float wildOf(int i) {
    const float v = std::sin(static_cast<float>(i) * 12.9898f) * 43758.547f;
    return v - std::floor(v) - 0.5f;
}
// A soft curve through all points.
Vec3 along(const std::vector<Vec3>& points, float v);

}  // namespace totoyo::character
