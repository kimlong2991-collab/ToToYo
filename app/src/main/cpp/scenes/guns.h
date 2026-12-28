#pragma once

#include "render/mesh.h"

namespace totoyo {

// Original shapes of all weapons in kGuns. Guns point along +z with the hand at the origin and the
// top at y = 0.108, where scopes sit. Close combat weapons stand along +y above the hand.
void buildGunBody(MeshBuilder& b, int id);
void buildGunMagazine(MeshBuilder& b, int id);
// Bodies that come with a finish, see Finish::body. They fit all rifles of the section AR.
void buildSpecialBody(MeshBuilder& b, int body);
void buildSpecialMagazine(MeshBuilder& b, int body);
// The one that is thrown or shot.
void arrowModel(MeshBuilder& b, const Mat4& at = Mat4::identity());
void knifeModel(MeshBuilder& b);
void rocketModel(MeshBuilder& b, const Mat4& at = Mat4::identity());

}  // namespace totoyo
