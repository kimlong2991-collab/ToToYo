#pragma once

#include <GLES3/gl3.h>

#include <array>
#include <functional>
#include <string>
#include <vector>

#include "game/inventory.h"
#include "render/scene_renderer.h"
#include "render/ui_renderer.h"
#include "game/save_data.h"
#include "scenes/gear.h"
#include "scenes/hero.h"
#include "scenes/vehicles.h"

namespace totoyo {

// Small pictures of all gear for lists and the backpack, drawn from the 3D models.
class Thumbnails {
public:
    // All things that never change. The finishes of the player come with dressUp.
    void build(SceneRenderer& renderer, const GearModels& gear, const VehicleModels& vehicles);
    // One portrait for each call, because these models are made only for the picture.
    // Returns true when all are there.
    bool buildSome(SceneRenderer& renderer, const ModelOf& modelOf);
    // Pictures that were shown large get a sharp one here, one for each call. Not in a match.
    void sharpen(SceneRenderer& renderer, const GearModels& gear, const VehicleModels& vehicles, const SaveData& save);
    // Phones with little memory get smaller pictures. Before build().
    void setSmall(bool small) { little_ = small; }
    void destroy();

    // Draws weapons, backpacks and vehicles again with the finishes that are on them.
    void dressUp(SceneRenderer& renderer, const GearModels& gear, const VehicleModels& vehicles, const SaveData& save);
    // Large pictures of one thing with every finish. hero wears the outfit.
    void showFinishes(SceneRenderer& renderer, const GearModels& gear, const VehicleModels& vehicles, const Hero& hero, SkinKind kind, std::size_t item);
    // A weapon that comes from a file is there now: everything that shows it is drawn again.
    void arrived(SceneRenderer& renderer, const GearModels& gear, const VehicleModels& vehicles, const SaveData& save, const std::string& model);
    void showCharms(SceneRenderer& renderer, const GearModels& gear);

    // One large picture of clothes (the whole hero) or of a weapon with a finish, for the pictures at the start.
    // 0 if this cannot be shown so. The caller deletes it. The first row is at the bottom.
    struct Poster {
        GLuint picture = 0;
        float shape = 1.0f;  // width by height
    };
    Poster poster(SceneRenderer& renderer, const GearModels& gear, const VehicleModels& vehicles, const ModelOf& modelOf, SkinKind kind, std::size_t item, std::size_t finish) const;

    // Fills the square with the picture. design and level are for backpacks only.
    void draw(UiRenderer& ui, Rect square, Loot loot, float opacity = 1.0f) const;
    void drawGun(UiRenderer& ui, Rect square, int gun, float opacity = 1.0f) const;
    void drawScope(UiRenderer& ui, Rect square, int level, float opacity = 1.0f) const;
    void drawPack(UiRenderer& ui, Rect square, std::size_t design, int level, float opacity = 1.0f) const;
    // Anything that can have a finish.
    void drawItem(UiRenderer& ui, Rect square, SkinKind kind, std::size_t item, float opacity = 1.0f) const;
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
    static constexpr int kCells = 18;    // per row
    static constexpr int kPixels = 176;  // of one cell
    static constexpr int kSharpColumns = 5;
    static constexpr int kSharpCells = 20;
    static constexpr int kPortraitColumns = 6;
    int sharpPixels() const { return little_ ? 320 : 448; }
    int largeWide() const { return little_ ? 440 : 600; }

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
    // Showpieces for the slides: finishes that are hard to get.
    struct Show {
        SkinKind kind;
        std::size_t item;
        std::size_t finish;
    };
    static constexpr Show kShows[] = {{SkinKind::kGun, 1, 25}, {SkinKind::kGun, 3, 15}, {SkinKind::kGun, 1, 20}, {SkinKind::kGun, 1, 16}, {SkinKind::kRide, 0, 12}};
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

    // Everything of the small sheet except portraits, with the finishes of the player.
    void paint(SceneRenderer& renderer, const Sheet& sheet, int place, int id, const GearModels& gear, const VehicleModels& vehicles, const SaveData& save) const;
    static void put(UiRenderer& ui, const Sheet& sheet, int rows, Rect square, int place, float opacity);

    // The sharp picture that is in a cell, and the last time it was shown.
    struct Sharp {
        int id = -1;
        unsigned seen = 0;
    };

    Sheet small_;
    Sheet large_;
    Sheet sharp_;
    Sheet portraits_;  // sharp ones of all clothes and hairs, which take longer to make
    int portraitRows_ = 1;
    bool little_ = false;
    mutable std::array<Sharp, kSharpCells> cells_{};
    mutable std::vector<int> wanted_;
    mutable unsigned turn_ = 1;
    int rows_ = 1;
    int largeRows_ = 1;
    int built_ = 0;
};

}  // namespace totoyo
