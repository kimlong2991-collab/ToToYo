#pragma once

#include "render/mesh.h"

namespace totoyo::props {

// Things of a village in Cambodia, all original models.

// Tiled roof of a house on stilts. The origin is in the middle at the height of the eaves. The
// ridge goes along x, with a second gable to the front (+z).
void khmerRoof(MeshBuilder& b, const Mat4& place, bool simple);
// Half sizes of the roof and its height, so solid parts can follow it.
constexpr float kRoofHalfX = 5.5f;
constexpr float kRoofHalfZ = 4.6f;
constexpr float kRoofRise = 2.7f;

// Tall palm with a round crown of fans.
void sugarPalm(MeshBuilder& b, const Mat4& place, float height, int seed);
void sugarPalmFar(MeshBuilder& b, const Mat4& place, float height);
void bananaPlant(MeshBuilder& b, const Mat4& place, float height, int seed);
// Big clay jar for rain water, some with a plant in it.
void waterJar(MeshBuilder& b, const Mat4& place, float size, int seed);
void hayStack(MeshBuilder& b, const Mat4& place, float size);

}  // namespace totoyo::props
