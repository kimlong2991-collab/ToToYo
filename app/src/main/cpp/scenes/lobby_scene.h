#pragma once

#include "render/mesh.h"
#include "render/scene_renderer.h"
#include "scenes/hero.h"
#include "scenes/pets.h"

namespace totoyo {

// Home: the hero and the pet on a plaza by the lake, with the temple behind them.
class LobbyScene {
public:
    void build();
    void destroy();
    // shift moves the hero sideways to make room for a panel, in half-screens.
    // turn spins the hero, in radians.
    void draw(SceneRenderer& renderer, const Hero& hero, const Pet& pet, float aspect,
              float seconds, float shift, float turn, std::size_t sky, GLuint skyTexture, const GearModels* gear = nullptr,
              std::size_t packDesign = 0, int packLevel = 0) const;

private:
    Mesh plaza_;
    Mesh rail_;
    Mesh ring_;
    Mesh garden_;
    Mesh farShore_;
    Mesh airship_;
};

}  // namespace totoyo
