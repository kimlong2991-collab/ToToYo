#pragma once

#include <cstddef>

#include "render/mesh.h"
#include "render/scene_renderer.h"

namespace totoyo {

// Index is the pet's place in kPets.
class Pet {
public:
    void build(std::size_t index);
    void destroy();
    void draw(SceneRenderer& renderer, const Mat4& place, float seconds, const Finish* finish = nullptr) const;

private:
    Mesh body_;
    Mesh head_;
    Mesh tail_;
    Vec3 neck_;
    Vec3 tailRoot_;
};

}  // namespace totoyo
