#pragma once

#include <GLES3/gl3.h>

#include <utility>
#include <vector>

#include "render/mesh.h"
#include "render/scene_renderer.h"
#include "world/world_map.h"

namespace totoyo {

// Draws a WorldMap. The island is cut into square pieces: only visible ones are drawn, and
// distant ones use simple shapes.
class WorldView {
public:
    // Builds a few pieces per call, so a loading bar can move. Returns true when all are done.
    bool buildSome(const WorldMap& world, int pieces);
    float progress() const { return static_cast<float>(next_) / static_cast<float>(side_ * side_); }
    void destroy();
    // Another number for every world that was built.
    unsigned version() const { return version_; }

    // Gives the walls around the eye to the renderer, so that things behind them are left out.
    // Call after SceneRenderer::begin().
    void hideBehindWalls(SceneRenderer& renderer, Vec3 eye) const;
    // zoom: how much a scope enlarges. Things far away then need more detail.
    void draw(SceneRenderer& renderer, Vec3 eye, float zoom = 1.0f) const;
    // Window panes nearby. Call after everything solid and the sky.
    // broken: for every pane of the map 1 if it is gone. May be empty.
    void drawGlass(SceneRenderer& renderer, Vec3 eye, const std::vector<uint8_t>& broken) const;
    const GroundPictures& ground() const { return ground_; }
    // Picture of the whole island from above, north up. It covers the full map size.
    GLuint mapPicture() const { return mapPicture_; }

private:
    int side_ = 15;  // pieces per side
    static constexpr int kCellsPerPiece = 16;
    static constexpr int kFields = 4;  // of trees on each side of a piece
    static constexpr float kPieceSize = WorldMap::kCell * kCellsPerPiece;

    struct Wall {
        Vec3 low;
        Vec3 high;
    };
    struct Piece {
        Mesh ground;
        Mesh groundFar;
        Mesh things;
        Mesh thingsFar;
        Mesh trees;     // with rocks and bushes. Every field of 16 meters changes its form by itself
        Mesh treesFar;
        Mesh glass;
        Mesh splinters;  // what is left in the frame of a broken pane
        struct Pane {
            uint32_t id = 0;
            GLsizei first = 0, count = 0;            // in glass
            GLsizei firstLeft = 0, countLeft = 0;    // in splinters
        };
        std::vector<Pane> panes;
        Mesh flowers;
        Mesh flowersFar;
        Vec3 center;
        float radius = 0.0f;
        Vec3 low;
        Vec3 high;
        std::vector<Wall> walls;
    };

    void buildPiece(const WorldMap& world, int column, int row);
    void buildMapPicture(const WorldMap& world);
    void buildGroundPictures(const WorldMap& world);
    void buildMountains(const MapPlan& plan);

    std::vector<Piece> pieces_;
    int next_ = 0;
    unsigned version_ = 0;
    // Work lists. They keep their memory from picture to picture.
    mutable std::vector<std::pair<float, const Wall*>> walls_;
    mutable std::vector<std::pair<float, const Piece*>> order_;
    mutable std::vector<std::pair<GLsizei, GLsizei>> ranges_;
    mutable std::vector<std::pair<GLsizei, GLsizei>> splinters_;
    GLuint mapPicture_ = 0;
    GroundPictures ground_;
    std::vector<float> heights_;
    Mesh mountains_;
};

}  // namespace totoyo
