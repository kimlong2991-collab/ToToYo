#pragma once

#include <GLES3/gl3.h>

#include <memory>
#include <string>
#include <string_view>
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
    // The same after loadGlb, which another thread can do.
    bool load(GltfModel model, SceneRenderer& renderer, bool small, std::string* error);
    void destroy();
    // How much light of the sky reaches its shade. 0 for people, more for a building.
    void setLift(float lift) { lift_ = lift; }
    bool empty() const { return parts_.empty(); }
    // True for models with the bones of the game (joints named "totoyo.hips" and so on). They move
    // with the animation of the game instead of clips.
    bool rigged() const { return rigged_; }
    // bones: all bones of the game in the world. staff: where the own weapon is, or nullptr.
    // lod 0 is the finest form.
    void drawRigged(SceneRenderer& renderer, const std::array<Mat4, kBoneCount>& bones, const Mat4* staff, const CharacterLook& look, int lod = 0) const;
    // crisp: makes fine lines of the picture sharper and higher. Not for pictures that are full of them.
    // For things with own joints, for example a turtle: joints has the place in the world for each of them.
    void drawPosed(SceneRenderer& renderer, const std::vector<Mat4>& joints, const Finish* finish, int lod, bool crisp = true) const;
    // The number of a joint in that list, or -1.
    int jointOf(std::string_view name) const;
    // Where a joint is while nothing moves, seen from the model.
    Mat4 restOf(int joint) const { return inverseOf(model_.inverse[static_cast<std::size_t>(joint)]); }
    int joints() const { return static_cast<int>(model_.joints.size()); }
    int lods() const { return model_.lods(); }
    bool hasStaff() const;
    // A sword for one hand (joint "totoyo.sword"). The place given as staff is then the one of the sword.
    bool hasSword() const { return sword_; }
    // From the middle of the chest to the arm.
    float shoulder() const { return shoulder_; }
    const GltfModel& model() const { return model_; }
    // The first picture of the file: the colors.
    GLuint colors() const { return pictures_.empty() ? 0 : pictures_[0]; }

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
        bool staff = false;
    };
    void drawParts(SceneRenderer& renderer, const std::vector<float>& rows, int lod, bool withStaff, const CharacterLook* look, bool crisp = true) const;

    GltfModel model_;
    std::vector<Part> parts_;
    std::vector<GLuint> pictures_;
    ShaderProgram program_;
    ShaderProgram depth_;
    GLuint bones_ = 0;
    GLuint white_ = 0;
    float lift_ = 0.0f;
    float grow_ = 1.0f;
    bool rigged_ = false;
    bool sword_ = false;
    float shoulder_ = 0.0f;
    bool plain_ = false;  // bones as plain numbers instead of a picture
    std::vector<int> bone_;  // for each joint its bone in the game, kBoneCount for the staff
    int head_ = -1;  // place of the head among them
};

}  // namespace totoyo::character
