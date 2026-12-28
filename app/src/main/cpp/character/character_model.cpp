#include "character/character_model.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace totoyo::character {
namespace {

constexpr float kPi = 3.14159265f;

int8_t toByte(float value) { return static_cast<int8_t>(std::lround(std::clamp(value, -1.0f, 1.0f) * 127.0f)); }

Kind kindOf(int8_t material) {
    switch (static_cast<Material>(material)) {
        case Material::kMetal: return Kind::kMetal;
        case Material::kFloor: return Kind::kLeather;
        case Material::kSkin: return Kind::kSkin;
        default: return Kind::kCloth;
    }
}

}  // namespace

Weights Weights::one(int bone) {
    Weights w;
    w.bone[0] = static_cast<uint8_t>(bone);
    return w;
}

Weights Weights::two(int first, int second, float part) {
    Weights w;
    w.bone = {static_cast<uint8_t>(first), static_cast<uint8_t>(second), 0, 0};
    part = std::clamp(part, 0.0f, 1.0f);
    w.part = {1.0f - part, part, 0.0f, 0.0f};
    return w;
}

void CharacterBuilder::in(int bone, const Mat4& place) {
    bone_ = bone;
    place_ = rest_.bones[static_cast<std::size_t>(bone)] * place;
}

int CharacterBuilder::count(int wanted, int least) const {
    return std::max(std::min(wanted, least), static_cast<int>(static_cast<float>(wanted) * fineness_ + 0.5f));
}

void CharacterBuilder::sheet(Kind kind, const Shape& shape, const Paint& paint, int slices, int stacks) {
    slices = count(slices, 3);
    stacks = count(stacks, 3);
    const bool hair = kind == Kind::kHair;
    Part& part = parts_[hair ? 1 : 0];
    constexpr float kStep = 0.004f;
    const auto base = static_cast<uint32_t>(part.vertices.size());
    for (int j = 0; j <= stacks; ++j) {
        for (int i = 0; i <= slices; ++i) {
            const float u = static_cast<float>(i) / static_cast<float>(slices);
            const float v = static_cast<float>(j) / static_cast<float>(stacks);
            const Vec3 alongU = place_.transformDirection(shape(std::min(u + kStep, 1.0f), v) - shape(std::max(u - kStep, 0.0f), v));
            const Vec3 alongV = place_.transformDirection(shape(u, std::min(v + kStep, 1.0f)) - shape(u, std::max(v - kStep, 0.0f)));
            const Vec3 normal = normalize(cross(alongU * 100.0f, alongV * 100.0f), {0.0f, 0.0f, 1.0f});
            const Point point = paint(u, v);
            SkinnedVertex vertex{};
            vertex.position = place_.transformPoint(shape(u, v));
            vertex.normal[0] = toByte(normal.x);
            vertex.normal[1] = toByte(normal.y);
            vertex.normal[2] = toByte(normal.z);
            vertex.normal[3] = static_cast<int8_t>(kind);
            vertex.uv[0] = static_cast<int16_t>(std::lround(std::clamp(point.u, -1.0f, 1.0f) * 32767.0f));
            vertex.uv[1] = static_cast<int16_t>(std::lround(std::clamp(point.v, -1.0f, 1.0f) * 32767.0f));
            if (hair) {
                const Vec3 along = normalize(alongV, {0.0f, -1.0f, 0.0f});
                vertex.color[0] = static_cast<uint8_t>((along.x * 0.5f + 0.5f) * 255.0f);
                vertex.color[1] = static_cast<uint8_t>((along.y * 0.5f + 0.5f) * 255.0f);
                vertex.color[2] = static_cast<uint8_t>((along.z * 0.5f + 0.5f) * 255.0f);
                vertex.color[3] = point.color.a;
            } else {
                vertex.color[0] = point.color.r;
                vertex.color[1] = point.color.g;
                vertex.color[2] = point.color.b;
                vertex.color[3] = point.color.a;
            }
            float sum = 0.0f;
            for (const float w : point.weights.part) {
                sum += w;
            }
            int left = 255;
            for (std::size_t k = 0; k < 4; ++k) {
                vertex.bone[k] = point.weights.bone[k];
                const int share = std::min(left, static_cast<int>(std::lround(point.weights.part[k] / sum * 255.0f)));
                vertex.weight[k] = static_cast<uint8_t>(share);
                left -= share;
            }
            vertex.weight[0] = static_cast<uint8_t>(vertex.weight[0] + left);
            part.vertices.push_back(vertex);
        }
    }
    const auto row = static_cast<uint32_t>(slices + 1);
    for (uint32_t j = 0; j < static_cast<uint32_t>(stacks); ++j) {
        for (uint32_t i = 0; i < static_cast<uint32_t>(slices); ++i) {
            const uint32_t a = base + j * row + i;
            const auto triangle = [&](uint32_t p, uint32_t q, uint32_t r) {
                const Vec3 pq = part.vertices[q].position - part.vertices[p].position;
                const Vec3 pr = part.vertices[r].position - part.vertices[p].position;
                const Vec3 face = cross(pq, pr);
                if (length(face) < 1e-12f) {
                    return;  // a pole has no area
                }
                const int8_t* n = part.vertices[p].normal;
                const bool turned = dot(face, {static_cast<float>(n[0]), static_cast<float>(n[1]), static_cast<float>(n[2])}) < 0.0f;
                part.indices.insert(part.indices.end(), {p, turned ? r : q, turned ? q : r});
            };
            triangle(a, a + 1, a + row + 1);
            triangle(a, a + row + 1, a + row);
        }
    }
}

void CharacterBuilder::ball(Kind kind, Vec3 center, Vec3 radii, Color color, int slices, int stacks) {
    const Weights weights = Weights::one(bone_);
    sheet(kind, [&](float u, float v) {
        const float a = u * 2.0f * kPi;
        const float d = 0.012f + v * (kPi - 0.024f);
        return center + Vec3{std::sin(a) * std::sin(d) * radii.x, -std::cos(d) * radii.y, std::cos(a) * std::sin(d) * radii.z};
    }, [&](float, float) { return Point{color, 0.0f, 0.0f, weights}; }, slices, stacks);
}

void CharacterBuilder::tube(Kind kind, const std::vector<Vec3>& points, const std::function<float(float)>& radius, Color color, int sides) {
    const auto spans = static_cast<float>(points.size() - 1);
    const auto on = [&](float v) {
        const float t = std::clamp(v, 0.0f, 1.0f) * spans;
        const auto i = std::min(static_cast<std::size_t>(t), points.size() - 2);
        return mix(points[i], points[i + 1], t - static_cast<float>(i));
    };
    const Weights weights = Weights::one(bone_);
    sheet(kind, [&](float u, float v) {
        const Vec3 along = normalize(on(v + 0.03f) - on(v - 0.03f), {0.0f, 1.0f, 0.0f});
        const Vec3 side = normalize(cross(along, std::fabs(along.y) < 0.9f ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f}));
        const Vec3 up = cross(side, along);
        const float a = -u * 2.0f * kPi;
        return on(v) + (side * std::cos(a) + up * std::sin(a)) * radius(v);
    }, [&](float u, float v) { return Point{color, u * 0.10f + 0.10f, kind == Kind::kHair ? -0.30f * v : 0.0f, weights}; }, sides, static_cast<int>(points.size()) * 2);
}

void CharacterBuilder::take(const MeshBuilder& shapes, const std::function<Weights(Vec3)>& weights) {
    Part& part = parts_[0];
    const auto base = static_cast<uint32_t>(part.vertices.size());
    const Weights own = Weights::one(bone_);
    for (const MeshVertex& from : shapes.vertices()) {
        SkinnedVertex vertex{};
        vertex.position = place_.transformPoint(from.position);
        const Vec3 n = normalize(place_.transformDirection({static_cast<float>(from.normal[0]), static_cast<float>(from.normal[1]), static_cast<float>(from.normal[2])}));
        vertex.normal[0] = toByte(n.x);
        vertex.normal[1] = toByte(n.y);
        vertex.normal[2] = toByte(n.z);
        vertex.normal[3] = static_cast<int8_t>(kindOf(from.normal[3]));
        vertex.color[0] = from.color.r;
        vertex.color[1] = from.color.g;
        vertex.color[2] = from.color.b;
        vertex.color[3] = 0;
        const Weights w = weights ? weights(from.position) : own;
        int left = 255;
        for (std::size_t k = 0; k < 4; ++k) {
            vertex.bone[k] = w.bone[k];
            const int share = std::min(left, static_cast<int>(std::lround(w.part[k] * 255.0f)));
            vertex.weight[k] = static_cast<uint8_t>(share);
            left -= share;
        }
        vertex.weight[0] = static_cast<uint8_t>(vertex.weight[0] + left);
        part.vertices.push_back(vertex);
    }
    for (const uint32_t index : shapes.indices()) {
        part.indices.push_back(base + index);
    }
}

void SkinnedMesh::upload(const CharacterBuilder& builder) {
    destroy();
    std::vector<SkinnedVertex> vertices = builder.vertices(false);
    std::vector<uint32_t> indices = builder.indices(false);
    const auto base = static_cast<uint32_t>(vertices.size());
    count_ = {static_cast<GLsizei>(indices.size()), static_cast<GLsizei>(builder.indices(true).size())};
    vertices.insert(vertices.end(), builder.vertices(true).begin(), builder.vertices(true).end());
    for (const uint32_t index : builder.indices(true)) {
        indices.push_back(base + index);
    }
    glGenVertexArrays(1, &array_);
    glGenBuffers(2, buffers_);
    glBindVertexArray(array_);
    glBindBuffer(GL_ARRAY_BUFFER, buffers_[0]);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(SkinnedVertex)), vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffers_[1]);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(indices.size() * sizeof(uint32_t)), indices.data(), GL_STATIC_DRAW);
    const auto place = [](std::size_t offset) { return reinterpret_cast<const void*>(offset); };
    constexpr GLsizei kSize = sizeof(SkinnedVertex);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, kSize, place(offsetof(SkinnedVertex, position)));
    glVertexAttribPointer(1, 4, GL_BYTE, GL_FALSE, kSize, place(offsetof(SkinnedVertex, normal)));
    glVertexAttribPointer(2, 2, GL_SHORT, GL_TRUE, kSize, place(offsetof(SkinnedVertex, uv)));
    glVertexAttribPointer(3, 4, GL_UNSIGNED_BYTE, GL_TRUE, kSize, place(offsetof(SkinnedVertex, color)));
    glVertexAttribIPointer(4, 4, GL_UNSIGNED_BYTE, kSize, place(offsetof(SkinnedVertex, bone)));
    glVertexAttribPointer(5, 4, GL_UNSIGNED_BYTE, GL_TRUE, kSize, place(offsetof(SkinnedVertex, weight)));
    for (GLuint i = 0; i < 6; ++i) {
        glEnableVertexAttribArray(i);
    }
    glBindVertexArray(0);
}

void SkinnedMesh::destroy() {
    if (array_ != 0) {
        glDeleteBuffers(2, buffers_);
        glDeleteVertexArrays(1, &array_);
    }
    array_ = 0;
    count_ = {};
}

void SkinnedMesh::draw(int part) const {
    const GLsizei from = part == 1 ? count_[0] : 0;
    const GLsizei count = part == 0 ? count_[0] : part == 1 ? count_[1] : count_[0] + count_[1];
    if (count == 0) {
        return;
    }
    glBindVertexArray(array_);
    glDrawElements(GL_TRIANGLES, count, GL_UNSIGNED_INT, reinterpret_cast<const void*>(static_cast<std::size_t>(from) * sizeof(uint32_t)));
}

}  // namespace totoyo::character
