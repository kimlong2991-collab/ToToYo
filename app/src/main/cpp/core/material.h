#pragma once

#include <cstdint>

namespace totoyo {

// What a surface is made of. The shader gives each one its own fine detail and shine.
// Same numbers as in scene_renderer.cpp.
enum class Material : int8_t {
    kPlain, kGround, kStone, kWood, kLeaves, kCloth, kMetal, kSkin, kPlaster, kHair, kFloor, kBark
};

}  // namespace totoyo
