#pragma once

#include "render/mesh.h"
#include "render/scene_renderer.h"
#include "scenes/hero.h"

namespace totoyo {

// The hero looks over the sea to the island while others already jump. Used behind the
// loading screens and the title.
class TitleScene {
public:
    void build();
    void destroy();
    // closeUp moves the camera from the title view (0) nearer to the island (1).
    void draw(SceneRenderer& renderer, const Hero& hero, float aspect, float seconds, float closeUp,
              std::size_t sky, GLuint skyTexture) const;

private:
    Mesh cliff_;
    Mesh island_;
    Mesh crate_;
    Mesh plane_;
    Mesh jumperRed_;
    Mesh jumperGold_;
    Mesh smoke_;
};

}  // namespace totoyo
