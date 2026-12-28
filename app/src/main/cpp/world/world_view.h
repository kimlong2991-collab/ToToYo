#pragma once

#include <GLES3/gl3.h>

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
    float progress() const { return static_cast<float>(next_) / (kPieces * kPieces); }
    void destroy();

    // zoom: how much a scope enlarges. Things far away then need more detail.
    void draw(SceneRenderer& renderer, Vec3 eye, float zoom = 1.0f) const;
    // Window panes nearby. Call after everything solid and the sky.
    void drawGlass(SceneRenderer& renderer, Vec3 eye) const;
    const GroundPictures& ground() const { return ground_; }
    // Picture of the whole island from above, north up. It covers the full map size.
    GLuint mapPicture() const { return mapPicture_; }

private:
    static constexpr int kCellsPerPiece = 16;
    static constexpr int kPieces = WorldMap::kCells / kCellsPerPiece;
    static constexpr float kPieceSize = WorldMap::kCell * kCellsPerPiece;

    struct Piece {
        Mesh ground;
        Mesh groundFar;
        Mesh things;
        Mesh thingsFar;
        Mesh glass;
        Mesh flowers;
        Mesh flowersFar;
        Vec3 center;
        float radius = 0.0f;
    };

    void buildPiece(const WorldMap& world, int column, int row);
    void buildMapPicture(const WorldMap& world);
    void buildGroundPictures(const WorldMap& world);
    void buildMountains(const MapPlan& plan);

    std::vector<Piece> pieces_;
    int next_ = 0;
    GLuint mapPicture_ = 0;
    GroundPictures ground_;
    Mesh mountains_;
};

}  // namespace totoyo
