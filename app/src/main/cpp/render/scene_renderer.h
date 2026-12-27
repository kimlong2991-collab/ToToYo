#pragma once

#include "core/mat4.h"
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

// Draws the 3D world in cel-shaded anime style with ink outlines.
class SceneRenderer {
public:
    bool create();
    void destroy();

    void begin(const Camera& camera, const Environment& environment, float aspect, float seconds);
    // False if a ball is completely outside the picture.
    bool sees(Vec3 center, float radius) const;
    // skyTexture 0 draws the built-in sky. Otherwise it is a painted sky.
    void sky(GLuint skyTexture);
    void water(float height);
    void mesh(const Mesh& mesh, const Mat4& model, float outlineWidth = 0.0f);
    // Soft light around a mesh, drawn over the scene.
    void halo(const Mesh& mesh, const Mat4& model, Vec3 color, float width);
    // Dark round spot under a character.
    void groundShadow(Vec3 center, float radius, Vec3 normal = {0.0f, 1.0f, 0.0f});

private:
    void useCamera(const ShaderProgram& program) const;

    ShaderProgram skyProgram_;
    ShaderProgram waterProgram_;
    ShaderProgram toonProgram_;
    ShaderProgram outlineProgram_;
    ShaderProgram shadowProgram_;
    GLuint emptyArray_ = 0;
    Mesh waterMesh_;

    Camera camera_;
    Environment environment_;
    Mat4 viewProjection_;
    Vec3 forward_;
    Vec3 right_;
    Vec3 up_;
    float tanY_ = 1.0f;
    float aspect_ = 1.0f;
    float seconds_ = 0.0f;
};

}  // namespace totoyo
