#pragma once

#include "game/catalog.h"
#include "render/mesh.h"

// The parts of a character. Each one is built around its joint.
namespace totoyo::body {

constexpr float kThigh = 0.43f;
constexpr float kShin = 0.385f;  // knee to ankle
constexpr float kUpperArm = 0.27f;

struct Style {
    enum class Clothes { kRobe, kCoat };
    Clothes clothes = Clothes::kRobe;
    bool woman = false;
    Color hair = rgb(0x1A171C);
    Color tips = rgb(0x1A171C);  // the long hair ends in this color
    Color cloth;
    Color accent;
    Color inner = rgb(0xE8E4DC);  // the layer below
    Color trim = rgb(0xC9A050);   // gold or silver
    int detail = 2;               // 1 for others, who are never seen from very close
};
// The look of an outfit from the catalog.
Style styleOf(const Item& outfit, const Item* hair = nullptr);

void head(MeshBuilder& b, const Style& s);
// Hair that hangs down behind. It starts at kHairRoot in the space of the head.
constexpr Vec3 kHairRoot{0.0f, 0.235f, -0.070f};
void longHair(MeshBuilder& b, const Style& s);
void ribbon(MeshBuilder& b, const Style& s);
void chest(MeshBuilder& b, const Style& s);
void hips(MeshBuilder& b, const Style& s);
// The left side. mirror is the place to use, turned over for the right side.
void upperArm(MeshBuilder& b, const Style& s, const Mat4& mirror);
void forearm(MeshBuilder& b, const Style& s, const Mat4& mirror);
void thigh(MeshBuilder& b, const Style& s);
void shin(MeshBuilder& b, const Style& s);
void foot(MeshBuilder& b, const Style& s, const Mat4& mirror);
// Part of the skirt below the belt, between two angles. 0 is the front, positive is left.
void skirt(MeshBuilder& b, const Style& s, float from, float to, float length);

}  // namespace totoyo::body
