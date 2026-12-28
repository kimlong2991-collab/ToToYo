#pragma once

#include <functional>

#include "core/mat4.h"
#include "game/finishes.h"
#include "render/mesh.h"
#include "render/shader_program.h"

namespace totoyo {

struct Camera {
    Vec3 eye{0.0f, 1.5f, 5.0f};
    Vec3 target{};
    float verticalDegrees = 40.0f;
    // Moves the picture sideways and up without turning the camera, in half-screens.
    float shiftX = 0.0f;
    float shiftY = 0.0f;
};

// Light and colors of the world.
struct Environment {
    Vec3 skyTop;
    Vec3 skyLow;
    Vec3 cloud;
    Vec3 sunDirection;  // points towards the sun
    Vec3 light;         // multiplies surfaces in the light
    Vec3 shadow;        // multiplies surfaces in the shade
    Vec3 waterDeep;
    Vec3 waterShine;
    float fogStart = 60.0f;
    float fogEnd = 420.0f;
};

// Pictures of the island for the shaders. Both cover the same square of the world.
struct GroundPictures {
    GLuint height = 0;        // red: height in meters
    GLuint cover = 0;         // color of the ground, alpha: how much grass grows
    float halfSize = 1.0f;
    float heightCells = 1.0f;  // cells per side of the height picture
};

// Draws the 3D world like a photo: real light, sun shadows, relief, shine and haze.
//
// A frame goes: begin, shadows, startPicture, then everything visible.
class SceneRenderer {
public:
    bool create();
    void destroy();

    // 0 low (no shadows), 1 medium, 2 high.
    void setQuality(int quality);
    int quality() const { return quality_; }

    void begin(const Camera& camera, const Environment& environment, float aspect, float seconds);
    // Draws what throws shadows within radius of center, as seen from the sun.
    void shadows(Vec3 center, float radius, const std::function<void()>& drawThings);
    void startPicture();

    // False if a ball is completely outside the picture (or outside the shadow area).
    bool sees(Vec3 center, float radius) const;
    bool drawingShadows() const { return drawingShadows_; }

    // skyTexture 0 draws the built-in sky. Otherwise it is a painted sky.
    void sky(GLuint skyTexture);
    // With ground pictures the water knows its depth and gets foam at the beach.
    void water(float height, const GroundPictures* ground = nullptr);
    void mesh(const Mesh& mesh, const Mat4& model);
    // Everything drawn after this gets the finish, until it is called with nullptr. With a number
    // of a Material only these surfaces get it.
    void finish(const Finish* finish, int material = 0);
    // Until turned off, everything is drawn upside down below the height, as a reflection.
    void mirror(bool on, float height = 0.0f);
    // A mesh that lets the picture behind it through. opacity 1 is solid.
    // Things that fly in the air, like smoke, are drawn last and do not hide each other: solid false.
    void clearMesh(const Mesh& mesh, const Mat4& model, float opacity, bool solid = true);
    // Soft light around a mesh, drawn over the scene.
    void halo(const Mesh& mesh, const Mat4& model, Vec3 color, float width);
    // Dark round spot under a character.
    void groundShadow(Vec3 center, float radius, Vec3 normal = {0.0f, 1.0f, 0.0f});

    // Grass blades around the camera that move in the wind.
    void grass(const GroundPictures& ground, float range);

    // Place on the screen from 0 to 1, y down. Returns false if it is behind the camera.
    bool project(Vec3 world, float* x, float* y) const;

private:
    struct ShadowMap {
        GLuint buffer = 0;
        GLuint depth = 0;
        int size = 0;
    };

    void useCamera(const ShaderProgram& program) const;
    void useLight(const ShaderProgram& program) const;
    void useSurface(const Mat4& model, float opacity, bool holes) const;
    void buildGrassPatch();
    Mat4 mirrored(const Mat4& model) const;

    ShaderProgram skyProgram_;
    ShaderProgram waterProgram_;
    ShaderProgram surfaceProgram_;
    ShaderProgram solidProgram_;
    ShaderProgram solidDepthProgram_;
    ShaderProgram haloProgram_;
    ShaderProgram spotProgram_;
    ShaderProgram depthProgram_;
    ShaderProgram grassProgram_;
    GLuint emptyArray_ = 0;
    GLuint noise_ = 0;
    GLuint leaves_ = 0;
    GLuint grassArray_ = 0;
    GLuint grassBlades_ = 0;
    GLuint grassPlaces_ = 0;
    GLsizei grassVertices_ = 0;
    Mesh waterMesh_;
    ShadowMap shadowMap_;

    Camera camera_;
    Environment environment_;
    Mat4 viewProjection_;
    Mat4 shadowMatrix_;
    Vec3 forward_;
    Vec3 right_;
    Vec3 up_;
    Vec3 shadowCenter_;
    float shadowRadius_ = 0.0f;
    float tanY_ = 1.0f;
    float aspect_ = 1.0f;
    float seconds_ = 0.0f;
    float mirrorHeight_ = 0.0f;
    const Finish* finish_ = nullptr;
    int finishOn_ = 0;
    int quality_ = 1;
    bool drawingShadows_ = false;
    bool haveShadows_ = false;
    bool mirror_ = false;
};

}  // namespace totoyo
