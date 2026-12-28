#pragma once

#include <GLES3/gl3.h>

#include <cstdint>
#include <vector>

#include "core/mat4.h"
#include "render/shader_program.h"

namespace totoyo {

// One small light that flies in the air.
struct Spark {
    enum class Shape : uint8_t { kEmber, kSnow, kShard, kPetal, kStar };
    Vec3 at;
    float size = 0.03f;   // in meters
    Vec3 color{1.0f, 1.0f, 1.0f};
    float light = 1.0f;   // 0 invisible, 1 full
    float turn = 0.0f;
    float shape = 0.0f;   // a Shape as a number, as the shader wants it
};

// Light of magic and energy. Everything is added over the picture without any mesh.
class Effects {
public:
    bool create();
    void destroy();
    void camera(const Mat4& viewProjection, Vec3 eye, float pixelsPerRadian) {
        viewProjection_ = viewProjection;
        eye_ = eye;
        pixels_ = pixelsPerRadian;
    }

    // All sparks together are one draw.
    void sparks(const std::vector<Spark>& list);
    // A turning ring of signs on the ground.
    void circle(Vec3 center, float radius, Vec3 color, float seconds, float light);
    // Two ribbons of light that rise around a body.
    void swirl(Vec3 foot, float height, float radius, Vec3 color, float seconds, float light);

private:
    ShaderProgram sparkProgram_;
    ShaderProgram circleProgram_;
    ShaderProgram swirlProgram_;
    GLuint array_ = 0;
    GLuint buffer_ = 0;
    GLuint empty_ = 0;
    Mat4 viewProjection_;
    Vec3 eye_;
    float pixels_ = 700.0f;
};

}  // namespace totoyo
