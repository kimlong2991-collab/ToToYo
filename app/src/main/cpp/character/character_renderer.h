#pragma once

#include <GLES3/gl3.h>

#include <functional>

#include "character/character_model.h"
#include "game/finishes.h"
#include "render/shader_program.h"
#include "render/textures.h"

namespace totoyo::character {

// Colors and state of one character for the shaders.
struct CharacterLook {
    Vec3 hair{0.09f, 0.08f, 0.10f};
    Vec3 tips{0.09f, 0.08f, 0.10f};
    Vec3 thread{0.85f, 0.65f, 0.30f};
    Vec3 iris{0.45f, 0.25f, 0.70f};
    Vec3 lips{0.78f, 0.27f, 0.33f};
    Vec3 mark{0.60f, 0.20f, 0.70f};
    float dyed = 0.0f;         // 1: a head from a file takes the color of the hair
    Vec3 aura{};               // light around the edge, black: none
    bool woman = false;
    Expression face;
    const Finish* finish = nullptr;  // on the clothes
};

// Draws skinned characters. The bones are moved on the GPU, so the CPU sends one list of matrices.
class CharacterRenderer {
public:
    // light is the shared shader code of the scene, finish that of the finishes.
    bool create(const char* light, const char* finish);
    void destroy();

    using Setup = std::function<void(const ShaderProgram&)>;
    // New camera or light: everything shared is sent again with the next draw.
    void newPicture() { ++picture_; }
    void draw(const SkinnedMesh& mesh, const std::array<Mat4, kBoneCount>& bones, const CharacterLook& look,
              const Setup& setup, float seconds, bool simple);
    void drawShadow(const SkinnedMesh& mesh, const std::array<Mat4, kBoneCount>& bones, const Mat4& shadowView);

private:
    void sendBones(const ShaderProgram& program, const std::array<Mat4, kBoneCount>& bones);

    ShaderProgram solid_;
    ShaderProgram hair_;
    ShaderProgram simple_;
    ShaderProgram depth_;
    unsigned picture_ = 1;
    std::array<unsigned, 3> sent_{};
};

}  // namespace totoyo::character
