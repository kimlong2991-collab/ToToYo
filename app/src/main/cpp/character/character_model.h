#pragma once

#include <GLES3/gl3.h>

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

#include "character/skeleton.h"
#include "core/color.h"
#include "render/mesh.h"

namespace totoyo::character {

// What a surface is, for the shader. Same numbers as in character_renderer.cpp.
enum class Kind : uint8_t { kCloth, kMetal, kLeather, kSkin, kFace, kHair, kGem, kSilk };

struct SkinnedVertex {
    Vec3 position;
    int8_t normal[4];     // the fourth value is the Kind
    int16_t uv[2];        // -1 to 1. Cloth: place in the embroidery, face: place in units of 10 cm, hair: place on the card
    uint8_t color[4];     // hair: direction of the strand, and how near to the tips
    uint8_t bone[4];
    uint8_t weight[4];
};

struct Weights {
    std::array<uint8_t, 4> bone{};
    std::array<float, 4> part{1.0f, 0.0f, 0.0f, 0.0f};

    static Weights one(int bone);
    // part 1 is all second.
    static Weights two(int first, int second, float part);
};

struct Point {
    Color color;
    float u = 0.0f;
    float v = 0.0f;
    Weights weights;
};

// Collects the surfaces of a character in the rest pose.
class CharacterBuilder {
public:
    explicit CharacterBuilder(const Rest& rest, float fineness = 1.0f) : rest_(rest), fineness_(fineness) {}

    using Shape = std::function<Vec3(float u, float v)>;
    using Paint = std::function<Point(float u, float v)>;

    // Shapes are given in the space of this bone, optionally moved or mirrored in it.
    void in(int bone, const Mat4& place = Mat4::identity());
    int bone() const { return bone_; }
    // A smooth surface. Seen from both sides, so nothing needs a back.
    void sheet(Kind kind, const Shape& shape, const Paint& paint, int slices, int stacks);
    void ball(Kind kind, Vec3 center, Vec3 radii, Color color, int slices, int stacks);
    void tube(Kind kind, const std::vector<Vec3>& points, const std::function<float(float)>& radius, Color color, int sides);
    // Takes over shapes of a MeshBuilder. weights gets a place in the space of the bone.
    void take(const MeshBuilder& shapes, const std::function<Weights(Vec3)>& weights = {});

    float fineness() const { return fineness_; }
    // Hair needs holes and is drawn after everything else.
    const std::vector<SkinnedVertex>& vertices(bool hair) const { return parts_[hair ? 1 : 0].vertices; }
    const std::vector<uint32_t>& indices(bool hair) const { return parts_[hair ? 1 : 0].indices; }
    void add(bool hair, const SkinnedVertex& vertex) { parts_[hair ? 1 : 0].vertices.push_back(vertex); }
    void addIndex(bool hair, uint32_t index) { parts_[hair ? 1 : 0].indices.push_back(index); }

private:
    struct Part {
        std::vector<SkinnedVertex> vertices;
        std::vector<uint32_t> indices;
    };
    int count(int wanted, int least) const;

    const Rest& rest_;
    float fineness_;
    int bone_ = 0;
    Mat4 place_ = Mat4::identity();
    std::array<Part, 2> parts_;
};

// A character on the GPU: one buffer, at most two draws, whatever the pose.
class SkinnedMesh {
public:
    SkinnedMesh() = default;
    SkinnedMesh(const SkinnedMesh&) = delete;
    SkinnedMesh& operator=(const SkinnedMesh&) = delete;
    ~SkinnedMesh() { destroy(); }

    void upload(const CharacterBuilder& builder);
    void destroy();
    // part 0: everything solid, 1: hair, 2: both.
    void draw(int part) const;
    int triangles() const { return (count_[0] + count_[1]) / 3; }
    bool empty() const { return array_ == 0; }

private:
    GLuint array_ = 0;
    GLuint buffers_[2] = {0, 0};
    std::array<GLsizei, 2> count_{};
};

}  // namespace totoyo::character
