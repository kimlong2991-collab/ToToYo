#pragma once

#include <array>
#include <cstdint>

#include "core/mat4.h"

namespace totoyo::character {

// The bones of a character. Children come after their parents.
enum Bone : uint8_t {
    kHips, kChest, kHead,
    kUpperArmLeft, kUpperArmRight, kForearmLeft, kForearmRight,
    kThighLeft, kThighRight, kShinLeft, kShinRight, kFootLeft, kFootRight,
    kHair0, kHair1, kHair2, kHair3,        // long hair behind
    kTail0, kTail1, kTail2, kTail3,        // the high tail from the knot
    kLockLeft0, kLockLeft1, kLockRight0, kLockRight1,
    kRibbon0, kRibbon1, kRibbon2,
    kSkirtFrontLeft0, kSkirtFrontRight0, kSkirtBackLeft0, kSkirtBackRight0,
    kSkirtFrontLeft1, kSkirtFrontRight1, kSkirtBackLeft1, kSkirtBackRight1,
    kSleeveLeft, kSleeveRight,
    kBoneCount
};

constexpr float kThighLength = 0.43f;
constexpr float kShinLength = 0.385f;  // knee to ankle
constexpr float kUpperArmLength = 0.27f;
constexpr float kHeadScale = 1.14f;
constexpr Vec3 kHairRoot{0.0f, 0.235f, -0.074f};  // these are in the space of the head
constexpr Vec3 kKnot{0.0f, 0.350f, -0.050f};
constexpr float kHairStep = 0.165f;
constexpr float kTailStep = 0.190f;
constexpr Vec3 kLockRoot{0.080f, 0.200f, 0.046f};
constexpr float kLockStep = 0.150f;
constexpr float kRibbonStep = 0.150f;
constexpr float kSkirtStep = 0.360f;

// Where every bone is while the model is built: standing, with hanging arms.
struct Rest {
    std::array<Mat4, kBoneCount> bones;    // from bone space to model space
    std::array<Mat4, kBoneCount> inverse;
};
Rest restOf(float shoulder);
// For matrices of turns, moves and even or uneven scaling.
Mat4 inverseOf(const Mat4& m);

// Soft parts follow with springs. The angles are kept here, so they move on from picture to picture.
struct Sway {
    static constexpr int kLinks = 4;
    std::array<float, kLinks> hairBack{};   // away from the back
    std::array<float, kLinks> hairSide{};
    std::array<float, kLinks> hairBackSpeed{};
    std::array<float, kLinks> hairSideSpeed{};
    std::array<float, 4> skirt{};           // lower parts: front left, front right, back left, back right
    std::array<float, 4> skirtSpeed{};
    bool alive = false;                     // false: a calm pose without springs

    // back: how much air pushes hair and cloth behind the body, side: to the left, lift: upwards.
    void update(float back, float side, float lift, const std::array<float, 4>& legs, float seconds, float step);
};

// What a face shows.
struct Expression {
    float blink = 0.0f;   // 1: closed
    float lookX = 0.0f;   // -1 to 1, to the left of the character
    float lookY = 0.0f;
    float smile = 0.35f;
    float brow = 0.0f;    // -1 angry, 1 surprised
    float open = 0.0f;    // the mouth
};
// Blinks and looks around by itself. who makes everybody different.
Expression livingFace(float seconds, int who);

}  // namespace totoyo::character
