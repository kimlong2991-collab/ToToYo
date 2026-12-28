#pragma once

#include <GLES3/gl3.h>

#include <functional>

#include "game/inventory.h"
#include "render/scene_renderer.h"
#include "render/ui_renderer.h"
#include "game/save_data.h"
#include "scenes/gear.h"
#include "scenes/hero.h"
#include "scenes/pets.h"
#include "scenes/vehicles.h"

namespace totoyo {

// Small pictures of all gear for lists and the backpack, drawn from the 3D models.
class Thumbnails {
public:
    // All things that never change. The finishes of the player come with dressUp.
    void build(SceneRenderer& renderer, const GearModels& gear, const VehicleModels& vehicles);
    // One portrait or pet for each call, because these models are made only for the picture.
    // Returns true when all are there.
    // woman: her model, or nullptr for the built-in one.
    bool buildSome(SceneRenderer& renderer, const std::shared_ptr<const character::GltfCharacter>& woman = nullptr, const std::shared_ptr<const character::GltfCharacter>& warrior = nullptr);
    void destroy();

    // Draws weapons, backpacks, pets and vehicles again with the finishes that are on them.
    void dressUp(SceneRenderer& renderer, const GearModels& gear, const VehicleModels& vehicles, const SaveData& save);
    // Large pictures of one thing with every finish. hero wears the outfit.
    void showFinishes(SceneRenderer& renderer, const GearModels& gear, const VehicleModels& vehicles, const Hero& hero, SkinKind kind, std::size_t item);
    void showCharms(SceneRenderer& renderer, const GearModels& gear);

    // Fills the square with the picture. design and level are for backpacks only.
    void draw(UiRenderer& ui, Rect square, Loot loot, float opacity = 1.0f) const;
    void drawGun(UiRenderer& ui, Rect square, int gun, float opacity = 1.0f) const;
    void drawScope(UiRenderer& ui, Rect square, int level, float opacity = 1.0f) const;
    void drawPack(UiRenderer& ui, Rect square, std::size_t design, int level, float opacity = 1.0f) const;
    // Anything that can have a finish.
    void drawItem(UiRenderer& ui, Rect square, SkinKind kind, std::size_t item, float opacity = 1.0f) const;
    void drawWoman(UiRenderer& ui, Rect square, float opacity = 1.0f) const;
    // Showpieces for the event slides, 0 to 4.
    void drawFeature(UiRenderer& ui, Rect square, int which, float opacity = 1.0f) const;
    // A rifle with this finish, this ornament, a portrait with this hair.
    void drawFinish(UiRenderer& ui, Rect square, std::size_t finish, float opacity = 1.0f) const;
    void drawCharm(UiRenderer& ui, Rect square, std::size_t charm, float opacity = 1.0f) const;
    void drawHair(UiRenderer& ui, Rect square, std::size_t hair, float opacity = 1.0f) const;
    bool ready() const { return small_.picture != 0; }
    // From showFinishes or showCharms. The picture is twice as wide as it is high.
    void drawLarge(UiRenderer& ui, Rect rect, std::size_t which) const;

private:
    static constexpr int kCells = 13;    // per row and column
    static constexpr int kPixels = 176;  // of one cell
    static constexpr int kLargeWide = 440;
    static constexpr int kLargeHigh = 220;
    static constexpr int kLargeRows = 6;

    struct Sheet {
        GLuint picture = 0;
        int width = 0;   // of one cell
        int height = 0;
        int columns = 0;
    };
    struct Look {
        Vec3 middle;
        float size = 1.0f;  // half of what is visible, from the bottom to the top
        float turn = 0.0f;
        float nod = 0.0f;
    };
    using Model = std::function<void(const Mat4& place)>;

    static Look lookOfGun(int id);
    static Look lookOf(SkinKind kind, std::size_t item);
    static void makeSheet(Sheet* sheet, int width, int height, int columns, int rows);
    // Draws a model into one place of a sheet.
    static void render(SceneRenderer& renderer, const Sheet& sheet, int id, const Look& look, const Model& model);
    void cell(UiRenderer& ui, Rect square, int id, float opacity) const;
    // Draws a weapon, backpack or vehicle with a finish.
    static void model(SceneRenderer& renderer, const GearModels& gear, const VehicleModels& vehicles, SkinKind kind, std::size_t item,
                      const Finish* finish, const Mat4& place);

    Sheet small_;
    Sheet large_;
    int built_ = 0;
};

}  // namespace totoyo
