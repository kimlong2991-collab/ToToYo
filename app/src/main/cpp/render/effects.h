#pragma once

#include <GLES3/gl3.h>

#include <cstdint>
#include <vector>

#include "core/mat4.h"
#include "render/shader_program.h"

namespace totoyo {

// One small light that flies in the air.
struct Spark {
    enum class Shape : uint8_t { kEmber, kSnow, kShard, kPetal, kStar, kStreak };  // a streak is a spark that flies fast
    Vec3 at;
    float size = 0.03f;   // in meters
    Vec3 color{1.0f, 1.0f, 1.0f};
    float light = 1.0f;   // 0 invisible, 1 full
    float turn = 0.0f;
    float shape = 0.0f;   // a Shape as a number, as the shader wants it
};

// A ball of fire or smoke: a flat picture that always looks at the camera and is painted by the shader.
struct Cloud {
    Vec3 at;
    float size = 1.0f;    // half the width, in meters
    float heat = 0.0f;    // 1 white hot, 0.4 dark red, 0 only smoke
    float cover = 1.0f;   // how much it hides
    float seed = 0.0f;
    float shade = 0.3f;   // brightness of the smoke: 0 black, 1 light dust
    Vec3 color{1.0f, 1.0f, 1.0f};  // of the smoke or the energy
    float energy = 0.0f;  // 0: fire and smoke. 1: only light, white hot inside and in the color outside
    Vec3 tail;            // a flame: how far it is pulled, and to which side
    float flow = 0.0f;    // how fast it runs along the tail
};

// A dragon of light that winds around something long, like a gun.
struct DragonLight {
    Mat4 place;            // of the gun. The dragon flies along its z axis
    float back = 0.0f;     // where the tail and the head are
    float front = 1.0f;
    float radius = 0.08f;  // how far from the axis
    float size = 1.0f;
    float turns = 2.2f;
    Vec3 color{1.0f, 0.3f, 0.1f};
    float light = 1.0f;    // 0 invisible, 1 full
};

// Flames painted around something flat, like a gun: the alpha of a picture says where they are.
struct FlameLight {
    Mat4 place;            // of the gun. Its picture lies in the plane x = 0, u goes to -z and v goes down
    GLuint picture = 0;
    float wide = 1.0f;     // of the whole picture in meters
    float high = 1.0f;
    Vec3 middle;           // of the picture
    float apart = 0.012f;  // how far the flames are from the plane, on both sides
    Vec3 color{0.05f, 0.35f, 1.0f};
    Vec3 inner{0.04f, 0.32f, 0.60f};  // the brighter middle of a flame, and its hottest lines
    Vec3 core{0.35f, 0.50f, 0.45f};
    float light = 1.0f;
    float power = 0.0f;    // 1 right after a shot: they burn higher
    // Nothing burns in this part of the picture: u and v of the upper left, u and v of the lower right.
    float bare[4] = {2.0f, 2.0f, 2.0f, 2.0f};
};

// Light of magic and energy. Everything is added over the picture without any mesh.
class Effects {
public:
    bool create();
    // The shapes of small lights. Effects from the admin page use the same ones.
    static const char* sparkFragment();
    void destroy();
    void camera(const Mat4& viewProjection, Vec3 eye, float pixelsPerRadian) {
        viewProjection_ = viewProjection;
        eye_ = eye;
        pixels_ = pixelsPerRadian;
    }

    float pixels() const { return pixels_; }

    // All sparks together are one draw.
    void sparks(const std::vector<Spark>& list);
    // Sorted from far to near by itself.
    void clouds(std::vector<Cloud>& list, Vec3 right, Vec3 up, Vec3 sun, Vec3 light, float seconds);
    // A turning ring of signs on the ground.
    void circle(Vec3 center, float radius, Vec3 color, float seconds, float light);
    // Two ribbons of light that rise around a body.
    void swirl(Vec3 foot, float height, float radius, Vec3 color, float seconds, float light);

    // A pillar of light that stands on the foot and always looks at the camera.
    void beam(Vec3 foot, float height, float radius, Vec3 color, float seconds, float light);

    // alpha: also covers the alpha of the picture, for pictures with a clear ground.
    void dragon(const DragonLight& dragon, float seconds, bool alpha);
    void flames(const FlameLight& flames, float seconds, bool alpha);

private:
    void buildDragon();

    ShaderProgram dragonProgram_;
    GLuint dragonArray_ = 0;
    GLuint dragonBuffers_[2] = {0, 0};
    GLsizei dragonIndices_ = 0;
    ShaderProgram sparkProgram_;
    ShaderProgram circleProgram_;
    ShaderProgram cloudProgram_;
    GLuint cloudArray_ = 0;
    GLuint cloudBuffer_ = 0;
    ShaderProgram swirlProgram_;
    ShaderProgram beamProgram_;
    ShaderProgram flameProgram_;
    GLuint array_ = 0;
    GLuint buffer_ = 0;
    GLuint empty_ = 0;
    Mat4 viewProjection_;
    Vec3 eye_;
    float pixels_ = 700.0f;
};

}  // namespace totoyo
