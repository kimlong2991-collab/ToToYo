#include "scenes/khmer.h"

#include <cmath>
#include <vector>

#include "scenes/props.h"

namespace totoyo::props {
namespace {

constexpr float kPi = 3.14159265f;
const Color kTile = rgb(0xD9572B);
const Color kTileDark = rgb(0xB8401F);
const Color kWhite = rgb(0xEDE6D8);
const Color kRedWood = rgb(0x7A3626);

// Rows of tiles from the eave (y0, z0) up to the ridge (y1, z1), between two x.
void slope(MeshBuilder& b, const Mat4& place, float x0, float x1, float z0, float y0, float z1, float y1, int rows) {
    const float length = std::hypot(z1 - z0, y1 - y0);
    const float angle = std::atan2(y1 - y0, std::fabs(z1 - z0)) * (z1 < z0 ? 1.0f : -1.0f);
    const float deep = length / static_cast<float>(rows);
    for (int i = 0; i < rows; ++i) {
        const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(rows);
        b.place(place * Mat4::translation({(x0 + x1) * 0.5f, y0 + (y1 - y0) * t, z0 + (z1 - z0) * t}) * Mat4::rotationX(angle));
        b.paint(i % 2 == 0 ? kTile : mix(kTile, kTileDark, 0.55f));
        b.box({}, {x1 - x0, 0.09f, deep * 1.10f});
        // Round ends of the tiles.
        b.paint(mix(kTile, kTileDark, 0.85f));
        const int tiles = static_cast<int>((x1 - x0) / 0.42f);
        for (int k = 0; k < tiles; ++k) {
            const float x = -(x1 - x0) * 0.5f + (static_cast<float>(k) + 0.5f + (i % 2 == 0 ? 0.0f : 0.25f)) * (x1 - x0) / static_cast<float>(tiles);
            b.box({x, 0.052f, 0.0f}, {0.030f, 0.030f, deep * 1.05f});
        }
    }
    b.place(place);
}

void curl(MeshBuilder& b, const Mat4& place, Vec3 at, float side, float forward, float size) {
    b.place(place * Mat4::translation(at));
    b.paint(kWhite);
    b.tube({{0.0f, -0.05f, 0.0f}, {0.16f * side * size, 0.10f * size, 0.16f * forward * size}, {0.26f * side * size, 0.34f * size, 0.26f * forward * size},
            {0.16f * side * size, 0.58f * size, 0.16f * forward * size}, {0.24f * side * size, 0.76f * size, 0.24f * forward * size}},
           [size](float t) { return size * (0.075f - 0.060f * t); }, 7);
    b.place(place);
}

}  // namespace

void khmerRoof(MeshBuilder& b, const Mat4& place, bool simple) {
    const float hx = kRoofHalfX;
    const float hz = kRoofHalfZ;
    const float rise = kRoofRise;
    b.place(place);
    b.material(simple ? Material::kPlain : Material::kPlaster);
    // Where the steep upper part meets the flatter lower part.
    const float kneeZ = hz * 0.56f;
    const float kneeY = rise * 0.34f;
    // The second gable stands on the right half of the front.
    const float gx = hx * 0.42f;
    const float gw = 2.15f;
    const float gz = hz + 0.05f;
    if (simple) {
        for (const float s : {-1.0f, 1.0f}) {
            b.paint(s > 0.0f ? kTile : mix(kTile, kTileDark, 0.5f));
            const Vec3 a{-hx, 0.0f, hz * s};
            const Vec3 c{hx, 0.0f, hz * s};
            const Vec3 d{hx * 0.96f, rise, 0.0f};
            const Vec3 e{-hx * 0.96f, rise, 0.0f};
            if (s > 0.0f) {
                b.quad(a, c, d, e);
            } else {
                b.quad(e, d, c, a);
            }
        }
        b.paint(kRedWood);
        for (const float s : {-1.0f, 1.0f}) {
            b.place(place * Mat4::translation({hx * 0.93f * s, 0.0f, 0.0f}) * Mat4::rotationY(1.5707963f));
            b.plate({{-hz * 0.95f, 0.0f}, {hz * 0.95f, 0.0f}, {0.0f, rise * 0.97f}}, 0.1f);
        }
        b.place(place * Mat4::translation({gx, 0.0f, gz * 0.55f}));
        b.paint(kTile);
        b.plate({{-gw, 0.1f}, {gw, 0.1f}, {0.0f, rise * 0.86f}}, gz * 0.9f);
        b.place(Mat4::identity());
        return;
    }
    for (const float s : {-1.0f, 1.0f}) {
        slope(b, place, -hx, hx, hz * s, 0.0f, kneeZ * s, kneeY, 5);
        slope(b, place, -hx * 0.95f, hx * 0.95f, kneeZ * s, kneeY + 0.08f, 0.0f, rise, 8);
    }
    // Front gable: its ridge goes along z.
    const Mat4 turned = place * Mat4::translation({gx, 0.0f, 0.0f}) * Mat4::rotationY(1.5707963f);
    const float ridge = rise * 0.86f;
    for (const float s : {-1.0f, 1.0f}) {
        slope(b, turned, -gz, -0.3f, gw * s, 0.42f, 0.0f, ridge, 7);
    }
    // Wooden triangles that close the ends, with upright boards.
    const auto gable = [&](const Mat4& at, float half, float low, float high) {
        b.material(Material::kWood);
        b.paint(kRedWood);
        b.place(at);
        b.plate({{-half, low}, {half, low}, {0.0f, high}}, 0.08f);
        b.paint(mix(kRedWood, rgb(0x2A1410), 0.45f));
        const int boards = static_cast<int>(half * 2.0f / 0.30f);
        for (int i = 1; i < boards; ++i) {
            const float x = -half + half * 2.0f * static_cast<float>(i) / static_cast<float>(boards);
            const float top = low + (high - low) * (1.0f - std::fabs(x) / half);
            b.box({x, (low + top) * 0.5f, 0.0f}, {0.022f, top - low, 0.10f});
        }
        // White boards along both edges.
        b.material(Material::kPlaster);
        b.paint(kWhite);
        for (const float s : {-1.0f, 1.0f}) {
            b.tube({{(half + 0.12f) * s, low - 0.02f, 0.10f}, {0.0f, high + 0.10f, 0.10f}}, [](float) { return 0.075f; }, 6);
        }
        b.place(place);
    };
    gable(turned * Mat4::translation({-gz + 0.05f, 0.0f, 0.0f}) * Mat4::rotationY(-1.5707963f), gw, 0.42f, ridge);
    for (const float s : {-1.0f, 1.0f}) {
        const Mat4 end = place * Mat4::translation({(hx * 0.95f - 0.04f) * s, 0.0f, 0.0f}) * Mat4::rotationY(1.5707963f * s);
        gable(end, kneeZ, kneeY + 0.04f, rise);
        // Edges of the lower part.
        b.paint(kWhite);
        for (const float f : {-1.0f, 1.0f}) {
            b.tube({{hx * s, 0.05f, hz * f}, {hx * s, kneeY + 0.08f, kneeZ * f}}, [](float) { return 0.065f; }, 6);
            curl(b, place, {hx * s, 0.06f, hz * f}, s, f, 0.85f);
        }
        curl(b, place, {hx * 0.95f * s, rise + 0.05f, 0.0f}, s, 0.0f, 1.05f);
    }
    curl(b, place, {gx, ridge + 0.05f, gz}, 0.0f, 1.0f, 0.95f);
    // Ridges and the edge all around.
    b.paint(kWhite);
    b.tube({{-hx * 0.95f, rise + 0.06f, 0.0f}, {hx * 0.95f, rise + 0.06f, 0.0f}}, [](float) { return 0.095f; }, 8);
    b.tube({{gx, ridge + 0.05f, 0.2f}, {gx, ridge + 0.05f, gz}}, [](float) { return 0.080f; }, 8);
    for (const float f : {-1.0f, 1.0f}) {
        b.box({0.0f, -0.05f, hz * f}, {hx * 2.0f + 0.1f, 0.12f, 0.08f});
        b.box({0.0f, kneeY + 0.10f, kneeZ * f}, {hx * 1.92f, 0.08f, 0.10f});
    }
    for (const float s : {-1.0f, 1.0f}) {
        b.box({hx * s, -0.05f, 0.0f}, {0.08f, 0.12f, hz * 2.0f});
    }
    b.place(Mat4::identity());
}

void sugarPalm(MeshBuilder& b, const Mat4& place, float height, int seed) {
    b.place(place);
    b.material(Material::kWood);
    const float lean = (chance(seed * 3 + 1) - 0.5f) * height * 0.05f;
    b.paint(rgb(0x5A5048));
    b.tube({{0.0f, -0.3f, 0.0f}, {lean * 0.4f, height * 0.5f, 0.0f}, {lean, height, 0.0f}},
           [](float t) { return (0.30f - 0.09f * t) * (1.0f + 0.06f * std::sin(t * 130.0f)); }, 10);
    const Vec3 top{lean, height, 0.0f};
    // Old leaves hang brown below the crown.
    b.material(Material::kPlain);
    b.paint(rgb(0x8A6E42));
    for (int i = 0; i < 7; ++i) {
        const float a = static_cast<float>(i) * 0.9f + chance(seed + i);
        b.tube({top, top + Vec3{std::cos(a) * 0.45f, -0.4f, std::sin(a) * 0.45f}, top + Vec3{std::cos(a) * 0.55f, -1.1f, std::sin(a) * 0.55f}},
               [](float t) { return 0.05f + 0.05f * t; }, 4);
    }
    // Round fruits.
    b.paint(rgb(0x3A2430));
    for (int i = 0; i < 6; ++i) {
        const float a = static_cast<float>(i) * 1.05f;
        b.ball(top + Vec3{std::cos(a) * 0.34f, -0.18f, std::sin(a) * 0.34f}, {0.13f, 0.13f, 0.13f}, 8, 6);
    }
    constexpr int kFans = 26;
    for (int i = 0; i < kFans; ++i) {
        // Even directions all around, only a few down.
        const float t = (static_cast<float>(i) + 0.5f) / kFans;
        const float y = 1.0f - 1.45f * t;
        const float flat = std::sqrt(std::fmax(0.0f, 1.0f - y * y));
        const float a = static_cast<float>(i) * 2.399963f + chance(seed) * 6.0f;
        const Vec3 way{std::cos(a) * flat, y, std::sin(a) * flat};
        const float stalk = 0.95f + 0.35f * chance(seed * 7 + i);
        b.place(place);
        b.paint(rgb(0x7C8A3C));
        b.tube({top, top + way * stalk}, [](float v) { return 0.035f - 0.012f * v; }, 4);
        // A fan with points, slightly folded in the middle, seen from both sides.
        const float around = std::atan2(way.x, way.z);
        const Mat4 at = place * Mat4::translation(top + way * stalk) * Mat4::rotationY(around) * Mat4::rotationX(std::acos(way.y)) *
                        Mat4::rotationY(chance(seed * 5 + i) * 1.2f - 0.6f);
        b.place(at);
        constexpr int kPoints = 9;
        const float size = 0.95f + 0.25f * chance(seed * 11 + i);
        const Color green = mix(rgb(0x3F7A34), rgb(0x86AE48), chance(seed * 13 + i));
        const auto edge = [&](int k, bool tip) {
            const float turn = (static_cast<float>(k) / kPoints - 0.5f) * 4.1f;
            const float r = tip ? size : size * 0.74f;
            return Vec3{std::sin(turn) * r, std::cos(turn) * r, 0.16f * std::fabs(std::sin(turn)) * r + (tip ? -0.05f : 0.04f)};
        };
        for (int k = 0; k < kPoints; ++k) {
            const Vec3 middle{};
            const float half = (static_cast<float>(k) + 0.5f) / kPoints;
            const float turn = (half - 0.5f) * 4.1f;
            const Vec3 tip{std::sin(turn) * size, std::cos(turn) * size, 0.16f * std::fabs(std::sin(turn)) * size - 0.05f};
            const Vec3 left = edge(k, false);
            const Vec3 right = edge(k + 1, false);
            b.paint(mix(green, rgb(0x2A5A2A), k % 2 == 0 ? 0.0f : 0.25f), 0.12f);
            b.quad(middle, right, tip, left);
            b.quad(middle, left, tip, right);
        }
    }
    b.place(Mat4::identity());
}

void sugarPalmFar(MeshBuilder& b, const Mat4& place, float height) {
    b.place(place);
    b.material(Material::kPlain);
    b.paint(rgb(0x5A5048));
    b.box({0.0f, height * 0.5f, 0.0f}, {0.42f, height, 0.42f});
    b.paint(rgb(0x4F7F38));
    b.ball({0.0f, height + 0.35f, 0.0f}, {1.75f, 1.45f, 1.75f}, 7, 5);
    b.place(Mat4::identity());
}

void bananaPlant(MeshBuilder& b, const Mat4& place, float height, int seed) {
    for (int stem = 0; stem < 3; ++stem) {
        const float size = height * (stem == 0 ? 1.0f : 0.55f + 0.25f * chance(seed * 3 + stem));
        const float turn = static_cast<float>(stem) * 2.1f + chance(seed) * 6.0f;
        const Vec3 foot = stem == 0 ? Vec3{} : Vec3{std::cos(turn) * 0.42f, 0.0f, std::sin(turn) * 0.42f};
        b.place(place);
        b.material(Material::kPlain);
        b.paint(rgb(0x9DB65A));
        b.tube({foot + Vec3{0.0f, -0.15f, 0.0f}, foot + Vec3{0.03f, size * 0.55f, 0.0f}}, [size](float t) { return size * (0.060f - 0.022f * t); }, 9);
        const Vec3 top = foot + Vec3{0.03f, size * 0.53f, 0.0f};
        const int leaves = stem == 0 ? 8 : 5;
        for (int i = 0; i < leaves; ++i) {
            const float around = (static_cast<float>(i) + 0.4f * chance(seed * 17 + i + stem * 9)) / static_cast<float>(leaves) * 2.0f * kPi;
            const float reach = size * (0.44f + 0.14f * chance(seed * 5 + i));
            const float up = 0.50f + 0.35f * chance(seed * 23 + i);
            b.place(place * Mat4::translation(top) * Mat4::rotationY(around));
            const auto rib = [&](float t) { return Vec3{reach * t, size * (up * 0.62f * std::sin(t * 2.3f) - 0.16f * t * t), 0.0f}; };
            const Color green = mix(rgb(0x4F9A34), rgb(0x8CCB48), chance(seed * 31 + i));
            b.paint(rgb(0xB8CF6E));
            b.tube({rib(0.0f), rib(0.35f), rib(0.7f), rib(1.0f)}, [size](float t) { return size * 0.012f * (1.0f - 0.7f * t); }, 5);
            constexpr int kParts = 7;
            for (int k = 0; k < kParts; ++k) {
                const float t0 = 0.12f + 0.88f * static_cast<float>(k) / kParts;
                const float t1 = 0.12f + 0.88f * static_cast<float>(k + 1) / kParts;
                const auto wide = [&](float t) { return size * 0.115f * std::sin(std::fmin(1.0f, (t - 0.10f) * 1.55f + 0.12f) * 2.75f + 0.12f); };
                for (const float s : {-1.0f, 1.0f}) {
                    const Vec3 a = rib(t0);
                    const Vec3 c = rib(t1);
                    // Torn a little between the parts, as the wind does it.
                    const Vec3 d = c + Vec3{-0.03f * size, -wide(t1) * 0.30f, wide(t1) * s};
                    const Vec3 e = a + Vec3{0.0f, -wide(t0) * 0.30f, wide(t0) * s};
                    b.paint(mix(green, rgb(0x2F6A28), k % 2 == 0 ? 0.0f : 0.14f), 0.15f);
                    b.quad(a, c, d, e);
                    b.quad(e, d, c, a);
                }
            }
        }
        if (stem == 0) {
            // A bunch of bananas with the red flower below.
            b.place(place * Mat4::translation(top));
            b.paint(rgb(0x8FAE4A));
            b.tube({{0.0f, 0.0f, 0.0f}, {0.20f, 0.12f, 0.10f}, {0.30f, -0.10f, 0.16f}, {0.31f, -0.50f, 0.17f}}, [](float) { return 0.022f; }, 5);
            for (int ring = 0; ring < 3; ++ring) {
                for (int k = 0; k < 7; ++k) {
                    const float a = static_cast<float>(k) * 0.8976f + static_cast<float>(ring) * 0.4f;
                    b.paint(ring == 0 ? rgb(0xF2CB3C) : rgb(0xC9CC48));
                    const Vec3 at{0.305f, -0.14f - 0.11f * static_cast<float>(ring), 0.165f};
                    b.tube({at, at + Vec3{std::cos(a) * 0.09f, 0.01f, std::sin(a) * 0.09f}, at + Vec3{std::cos(a) * 0.10f, 0.09f, std::sin(a) * 0.10f}},
                           [](float t) { return 0.020f - 0.010f * t; }, 5);
                }
            }
            b.paint(rgb(0x8E2A4A));
            b.ball({0.31f, -0.58f, 0.17f}, {0.055f, 0.11f, 0.055f}, 8, 7);
        }
    }
    b.place(Mat4::identity());
}

void waterJar(MeshBuilder& b, const Mat4& place, float size, int seed) {
    b.place(place * Mat4::scaling({size, size, size}));
    b.material(Material::kStone);
    b.paint(mix(rgb(0x9A8F80), rgb(0x8A6A50), chance(seed)));
    b.ball({0.0f, 0.48f, 0.0f}, {0.52f, 0.50f, 0.52f}, 18, 12, true, [](Vec3 p) {
        p.y = std::fmax(p.y, -0.94f);
        const float slim = p.y < 0.0f ? 1.0f + 0.22f * p.y : 1.0f;
        return Vec3{p.x * slim, p.y, p.z * slim};
    });
    b.cylinder({0.0f, 0.88f, 0.0f}, 0.12f, 0.31f, 0.30f, 18);
    b.cylinder({0.0f, 0.98f, 0.0f}, 0.07f, 0.37f, 0.36f, 18);
    b.material(Material::kPlain);
    if (seed % 2 == 0) {
        b.paint(rgb(0x3E8FC4), 0.3f);
        b.cylinder({0.0f, 1.040f, 0.0f}, 0.014f, 0.30f, 0.30f, 16);
        b.place(Mat4::identity());
        return;
    }
    b.place(Mat4::identity());
    bush(b, place * Mat4::translation({0.0f, 1.00f * size, 0.0f}), 0.50f * size, seed);
    b.place(Mat4::identity());
}

void hayStack(MeshBuilder& b, const Mat4& place, float size) {
    b.place(place);
    b.material(Material::kPlaster);
    b.paint(rgb(0xD9B65A));
    b.ball({0.0f, size * 0.55f, 0.0f}, {size * 0.95f, size * 0.95f, size * 0.95f}, 18, 14, true, [](Vec3 p) {
        p.y = std::fmax(p.y, -0.58f);
        const float point = p.y > 0.3f ? 1.0f - (p.y - 0.3f) * 0.75f : 1.0f;
        const float rough = 1.0f + 0.03f * std::sin(p.y * 28.0f) + 0.02f * std::sin(p.x * 17.0f + p.z * 13.0f);
        return Vec3{p.x * point * rough, p.y > 0.0f ? p.y * 1.25f : p.y, p.z * point * rough};
    });
    b.material(Material::kWood);
    b.paint(rgb(0x7A5436));
    b.cylinder({0.0f, size * 1.4f, 0.0f}, size * 0.75f, 0.045f, 0.035f, 7);
    b.place(Mat4::identity());
}

}  // namespace totoyo::props
