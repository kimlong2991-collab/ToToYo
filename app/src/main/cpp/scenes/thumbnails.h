#pragma once

#include <GLES3/gl3.h>

#include "game/inventory.h"
#include "render/scene_renderer.h"
#include "render/ui_renderer.h"
#include "scenes/gear.h"

namespace totoyo {

// Small pictures of all gear for lists and the backpack, drawn once from the 3D models.
class Thumbnails {
public:
    void build(SceneRenderer& renderer, const GearModels& gear);
    void destroy();

    // Fills the square with the picture. design and level are for backpacks only.
    void draw(UiRenderer& ui, Rect square, Loot loot, float opacity = 1.0f) const;
    void drawGun(UiRenderer& ui, Rect square, int gun, float opacity = 1.0f) const;
    void drawScope(UiRenderer& ui, Rect square, int level, float opacity = 1.0f) const;
    void drawPack(UiRenderer& ui, Rect square, std::size_t design, int level, float opacity = 1.0f) const;

private:
    static constexpr int kCells = 9;     // per row and column
    static constexpr int kPixels = 176;  // of one cell

    void cell(UiRenderer& ui, Rect square, int id, float opacity) const;

    GLuint picture_ = 0;
};

}  // namespace totoyo
