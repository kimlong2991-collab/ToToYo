#pragma once

#include <GLES3/gl3.h>

#include <memory>
#include <string>
#include <vector>

#include "character/gltf.h"
#include "render/scene_renderer.h"

namespace totoyo::character {

// What a character does. Models from a file choose their clip by it.
enum class Action {
    kIdle, kWalk, kRun, kSprint, kJump, kFall, kLand, kCrouch, kSlide, kProne, kSwim, kRide,
    kAim, kAttack, kSwitch, kReload, kHit, kDeath, kVictory
};

// A character from a .glb file on the GPU, moved by its own clips.
class GltfCharacter {
public:
    GltfCharacter() = default;
    GltfCharacter(const GltfCharacter&) = delete;
    GltfCharacter& operator=(const GltfCharacter&) = delete;
    ~GltfCharacter() { destroy(); }

    // small halves pictures larger than 1024 pixels.
    bool load(const std::vector<uint8_t>& file, SceneRenderer& renderer, bool small, std::string* error);
    void destroy();
    bool empty() const { return parts_.empty(); }
    const GltfModel& model() const { return model_; }

    // The clip of before melts into the one of now. since is the time since the change.
    void draw(SceneRenderer& renderer, const Mat4& place, Action before, Action now, float since, float seconds, int lod) const;
    // The clip for an action, or the nearest one that the model has. -1: none.
    static int clipFor(const GltfModel& model, Action action);

private:
    struct Part {
        GLuint array = 0;
        GLuint buffers[2] = {0, 0};
        GLsizei count = 0;
        int material = -1;
        int lod = 0;
    };

    GltfModel model_;
    std::vector<Part> parts_;
    std::vector<GLuint> pictures_;
    ShaderProgram program_;
    ShaderProgram depth_;
    GLuint bones_ = 0;
    GLuint white_ = 0;
    float grow_ = 1.0f;
};

}  // namespace totoyo::character
