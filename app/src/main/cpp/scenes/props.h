#pragma once

#include <cstddef>

#include "core/mat4.h"
#include "render/mesh.h"
#include "render/scene_renderer.h"

namespace totoyo::props {

// Each function adds one thing to a mesh at the given place.
void palm(MeshBuilder& b, const Mat4& place, float height, float bend);
void blossomTree(MeshBuilder& b, const Mat4& place, float height);
void pine(MeshBuilder& b, const Mat4& place, float height);
void bush(MeshBuilder& b, const Mat4& place, float size, int seed);
// Any tree seen from far away. crownHeight is where its middle is, from 0 to 1.
void farTree(MeshBuilder& b, const Mat4& place, float height, float crownHeight, float radius, Color leaves,
             int seed);
void rock(MeshBuilder& b, const Mat4& place, Vec3 radii, Color color, int seed);
void grassTuft(MeshBuilder& b, const Mat4& place, float height, Color color, int seed);
void supplyCrate(MeshBuilder& b, const Mat4& place);
void temple(MeshBuilder& b, const Mat4& place);
void airship(MeshBuilder& b);
void plane(MeshBuilder& b);
void lighthouse(MeshBuilder& b, const Mat4& place, float unit);
void mast(MeshBuilder& b, const Mat4& place);
// Light tree for the match, where hundreds are visible at once.
void roundTree(MeshBuilder& b, const Mat4& place, float height, Color leaves, int seed);
// Canopy 4 wide. The jumper's shoulders are at a height of 0.75.
void parachute(MeshBuilder& b, Color canopy);
void paratrooper(MeshBuilder& b, Color canopy);

// Repeatable value from 0 to 1.
float chance(int seed);

// Light and colors for a sky, by its place in kSkies.
Environment environmentFor(std::size_t sky);

}  // namespace totoyo::props
