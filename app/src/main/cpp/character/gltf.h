#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/mat4.h"

// Reads characters made in Blender or another 3D program: glTF 2.0 in one .glb file, with skin,
// bones, clips, PBR materials and PNG pictures inside.
namespace totoyo::character {

struct Quaternion {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 1.0f;
};
Quaternion slerp(Quaternion a, Quaternion b, float t);

struct GltfPicture {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> rgba;  // the upper row comes first
};
// 8 or 16 bits per channel, all color types, not interlaced.
bool decodePng(const uint8_t* data, std::size_t size, GltfPicture* out);

struct GltfVertex {
    Vec3 position;
    Vec3 normal{0.0f, 1.0f, 0.0f};
    float tangent[4] = {1.0f, 0.0f, 0.0f, 1.0f};
    float u = 0.0f;
    float v = 0.0f;
    uint16_t bone[4] = {0, 0, 0, 0};
    float weight[4] = {1.0f, 0.0f, 0.0f, 0.0f};
};

struct GltfMaterial {
    std::array<float, 4> color{1.0f, 1.0f, 1.0f, 1.0f};
    float metal = 1.0f;
    float rough = 1.0f;
    Vec3 glow;
    int colorPicture = -1;
    int normalPicture = -1;
    int metalRoughPicture = -1;
    int glowPicture = -1;
    float cutoff = 0.0f;  // above 0: holes where alpha is lower
    bool twoSided = false;
    bool bareHead = false;  // nothing on the head is part of the clothes
};

struct GltfPart {
    int material = -1;
    int lod = 0;  // from a name that ends with _LOD1 or _LOD2
    bool staff = false;  // a weapon of its own, from a name with "Staff" or "Weapon"
    std::vector<GltfVertex> vertices;
    std::vector<uint32_t> indices;
};

struct GltfModel {
    struct Node {
        std::string name;
        int parent = -1;
        Vec3 move;
        Quaternion turn;
        Vec3 grow{1.0f, 1.0f, 1.0f};
    };
    struct Channel {
        enum class Path { kMove, kTurn, kGrow };
        int node = 0;
        Path path = Path::kMove;
        bool steps = false;   // jumps from key to key
        bool cubic = false;
        std::vector<float> times;
        std::vector<float> values;
    };
    struct Clip {
        std::string name;
        float length = 0.0f;
        std::vector<Channel> channels;
    };
    std::vector<Node> nodes;     // parents come before their children
    std::vector<int> joints;     // nodes that move the skin
    std::vector<Mat4> inverse;   // for each joint
    std::vector<GltfPart> parts;
    std::vector<GltfMaterial> materials;
    std::vector<GltfPicture> pictures;
    std::vector<Clip> clips;
    float height = 0.0f;         // in meters

    // The clip whose name contains one of the words, or -1. Large and small letters are the same.
    int clip(std::initializer_list<std::string_view> words) const;
    // Matrices of all joints. The second clip is mixed in with share, -1: none.
    void pose(int first, float firstSeconds, int second, float secondSeconds, float share, std::vector<Mat4>* out) const;
    int lods() const;
};

// False with a reason in error if the file is damaged or uses something unknown.
bool loadGlb(const std::vector<uint8_t>& file, GltfModel* out, std::string* error);

}  // namespace totoyo::character
