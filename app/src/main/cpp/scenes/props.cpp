#include "scenes/props.h"

#include <algorithm>
#include <cmath>

namespace totoyo::props {
namespace {

constexpr float kPi = 3.14159265f;


Color shade(Color color, float amount) {
    return amount < 0.0f ? mix(color, rgb(0x1C2450), -amount) : mix(color, rgb(0xFFFFFF), amount);
}

}  // namespace

float chance(int seed) {
    auto n = static_cast<uint32_t>(seed) * 747796405u + 2891336453u;
    n = ((n >> ((n >> 28u) + 4u)) ^ n) * 277803737u;
    n = (n >> 22u) ^ n;
    return static_cast<float>(n & 0xFFFFFFu) / 16777215.0f;
}

namespace {

// A crown of twigs: pictures of leaves on a round shell, dark inside and bright on top.
void crown(MeshBuilder& b, Vec3 center, Vec3 radii, int cards, float size, Color leaves, int seed) {
    b.material(Material::kPlain);
    b.paint(mix(leaves, rgb(0x14301C), 0.62f));
    b.ball(center, radii * 0.60f, 8, 6);
    for (int i = 0; i < cards; ++i) {
        // Evenly spread directions.
        const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(cards);
        const float y = 1.0f - 1.72f * t;
        const float across = std::sqrt(std::fmax(0.0f, 1.0f - y * y));
        const float a = static_cast<float>(i) * 2.399963f + chance(seed) * 6.0f;
        const Vec3 out{std::cos(a) * across, y, std::sin(a) * across};
        const float far = 0.72f + 0.24f * chance(seed * 31 + i * 7);
        const Vec3 at = center + Vec3{out.x * radii.x, out.y * radii.y, out.z * radii.z} * far;
        const Vec3 random{chance(seed + i * 3) - 0.5f, chance(seed + i * 5) - 0.5f, chance(seed + i * 11) - 0.5f};
        const Vec3 facing = normalize(out + random * 1.1f);
        const Vec3 right = normalize(cross({0.0f, 1.0f, 0.0f}, facing), {1.0f, 0.0f, 0.0f});
        const Vec3 up = cross(facing, right);
        const float turn = chance(seed * 7 + i) * 6.2831853f;
        const float s = size * (0.80f + 0.45f * chance(seed * 13 + i));
        const float light = std::clamp(0.45f + out.y * 0.38f + chance(seed * 17 + i) * 0.28f, 0.0f, 1.0f);
        b.paint(mix(mix(leaves, rgb(0x16361E), 0.36f), mix(leaves, rgb(0xFFF6B0), 0.24f), light));
        b.leafCard(at, (right * std::cos(turn) + up * std::sin(turn)) * s,
                   (up * std::cos(turn) - right * std::sin(turn)) * s, center - Vec3{0.0f, radii.y * 0.5f, 0.0f});
    }
}

}  // namespace

void palm(MeshBuilder& b, const Mat4& place, float height, float bend) {
    b.place(place);
    b.material(Material::kWood);
    b.paint(rgb(0x9A7650));
    std::vector<Vec3> trunk;
    for (int i = 0; i <= 6; ++i) {
        const float t = static_cast<float>(i) / 6.0f;
        trunk.push_back({bend * t * t, height * t, 0.0f});
    }
    b.tube(trunk, [=](float v) { return height * (0.030f - 0.014f * v) * (1.0f + 0.05f * std::sin(v * 90.0f)); }, 9);
    const Vec3 top = trunk.back();
    b.paint(rgb(0x6E4E30));
    b.ball(top, {height * 0.036f, height * 0.036f, height * 0.036f}, 8, 6);
    b.material(Material::kPlain);
    constexpr int kLeaves = 13;
    for (int i = 0; i < kLeaves; ++i) {
        const float around = (static_cast<float>(i) + 0.3f) / kLeaves * 2.0f * kPi;
        const float reach = height * (i % 2 == 0 ? 0.50f : 0.38f);
        const float rise = i % 2 == 0 ? 0.08f : 0.20f;
        b.place(place * Mat4::translation(top) * Mat4::rotationY(around));
        const auto rib = [&](float t) {
            return Vec3{reach * t, height * (rise * std::sin(t * 2.2f) * 1.6f - 0.30f * t * t), 0.0f};
        };
        // Long narrow leaflets on both sides of the rib.
        constexpr int kSteps = 9;
        for (int s = 0; s < kSteps; ++s) {
            const float t = (static_cast<float>(s) + 0.6f) / kSteps;
            const Vec3 at = rib(t);
            const Vec3 next = rib(std::fmin(1.0f, t + 0.09f));
            const float size = height * 0.17f * std::sin(std::fmin(t * 1.05f + 0.16f, 1.0f) * kPi * 0.92f);
            for (const float side : {-1.0f, 1.0f}) {
                b.paint(mix(rgb(0x2E7A38), rgb(0x86BF4A), 0.25f + 0.5f * chance(i * 17 + s * 3 + (side > 0.0f ? 1 : 0))));
                const Vec3 tip = at + Vec3{size * 0.45f, -size * 0.55f, side * size};
                b.quad(at, next, tip, tip);
                b.quad(next, at, tip, tip);
            }
        }
    }
}

void blossomTree(MeshBuilder& b, const Mat4& place, float height) {
    b.place(place);
    b.material(Material::kWood);
    b.paint(rgb(0x59403C));
    const Vec3 fork{height * 0.04f, height * 0.42f, 0.0f};
    b.tube({{0.0f, 0.0f, 0.0f}, {-height * 0.03f, height * 0.2f, 0.0f}, fork},
           [=](float v) { return height * (0.055f - 0.020f * v); }, 10);
    const Vec3 branches[] = {{-0.27f, 0.66f, 0.06f}, {0.29f, 0.70f, -0.04f}, {0.02f, 0.86f, 0.02f},
                             {-0.08f, 0.62f, 0.25f}, {0.14f, 0.60f, -0.25f}, {0.45f, 0.54f, 0.08f},
                             {-0.47f, 0.54f, -0.06f}};
    int id = 0;
    for (const Vec3 branch : branches) {
        const Vec3 at = branch * height;
        b.material(Material::kWood);
        b.paint(rgb(0x59403C));
        b.tube({fork, mix(fork, at, 0.6f) + Vec3{0.0f, -0.03f * height, 0.0f}, at},
               [=](float v) { return height * (0.024f - 0.016f * v); }, 7);
        crown(b, at, Vec3{0.23f, 0.17f, 0.23f} * height, 70, height * 0.080f, rgb(0xFF9CC4), 50 + id++);
    }
    b.material(Material::kPlain);
}

void pine(MeshBuilder& b, const Mat4& place, float height) {
    b.place(place);
    b.material(Material::kWood);
    b.paint(rgb(0x6B4A34));
    b.cylinder({}, height * 0.92f, height * 0.034f, height * 0.006f, 7);
    const int seed = static_cast<int>(height * 137.0f);
    // Boughs in rings that hang down and get shorter towards the top.
    constexpr int kRings = 8;
    for (int ring = 0; ring < kRings; ++ring) {
        const float t = static_cast<float>(ring) / (kRings - 1);
        const float y = height * (0.20f + 0.74f * t);
        const float reach = height * (0.235f * (1.0f - t) + 0.030f);
        const int count = 7 - ring / 2;
        for (int i = 0; i < count; ++i) {
            const float a = (static_cast<float>(i) + 0.5f * static_cast<float>(ring % 2)) /
                                static_cast<float>(count) * 2.0f * kPi + chance(seed + ring) * 1.2f;
            const Vec3 out{std::cos(a), 0.0f, std::sin(a)};
            const Vec3 aside{-out.z, 0.0f, out.x};
            const Vec3 along = normalize(out + Vec3{0.0f, -0.48f, 0.0f});
            const Vec3 center = Vec3{0.0f, y, 0.0f} + along * (reach * 0.55f);
            b.paint(mix(rgb(0x1E5236), rgb(0x4C8F4C), 0.25f * t + 0.75f * chance(seed * 3 + ring * 11 + i)));
            b.leafCard(center, aside * (reach * 0.62f), along * (reach * 0.72f),
                       {0.0f, y - height * 0.25f, 0.0f});
        }
    }
    b.paint(rgb(0x4C8F4C));
    b.leafCard({0.0f, height * 0.96f, 0.0f}, {height * 0.035f, 0.0f, 0.0f}, {0.0f, height * 0.07f, 0.0f},
               {0.0f, height * 0.7f, 0.0f});
    b.material(Material::kPlain);
}

void bush(MeshBuilder& b, const Mat4& place, float size, int seed) {
    b.place(place);
    crown(b, {0.0f, size * 0.30f, 0.0f}, {size * 1.05f, size * 0.70f, size * 0.95f}, 26, size * 0.38f,
          rgb(0x5C9A3C), seed + 900);
    b.material(Material::kPlain);
}

void rock(MeshBuilder& b, const Mat4& place, Vec3 radii, Color color, int seed) {
    b.place(place);
    b.material(Material::kStone);
    b.paint(color);
    b.ball({}, radii, 22, 16, true, [seed](Vec3 p) {
        const float s = static_cast<float>(seed);
        const float bump = std::sin(p.x * 5.0f + s) * std::cos(p.y * 4.0f - s) +
                           std::sin(p.z * 6.0f + s * 2.0f) * 0.6f;
        p = p * (1.0f + 0.11f * bump + 0.025f * std::sin(p.x * 17.0f + s) * std::sin(p.y * 13.0f));
        p.y = std::fmin(p.y, 0.62f + 0.06f * std::sin(p.x * 3.0f + s));  // flat top to stand on
        return p;
    });
    b.material(Material::kPlain);
}

void grassTuft(MeshBuilder& b, const Mat4& place, float height, Color color, int seed) {
    constexpr int kBlades = 26;
    b.place(place);
    for (int i = 0; i < kBlades; ++i) {
        const float a = chance(seed * 5 + i) * 2.0f * kPi;
        const float far = std::sqrt(chance(seed * 3 + i * 7)) * height * 0.55f;
        const Vec3 out{std::cos(a), 0.0f, std::sin(a)};
        const Vec3 root = out * far;
        const float tall = height * (0.55f + 0.6f * chance(seed * 7 + i));
        const Vec3 side{-out.z * height * 0.030f, 0.0f, out.x * height * 0.030f};
        const Vec3 middle = root + out * (tall * 0.16f) + Vec3{0.0f, tall * 0.58f, 0.0f};
        const Vec3 tip = root + out * (tall * 0.52f) + Vec3{0.0f, tall, 0.0f};
        const Color base = mix(color, rgb(0x1E4A1E), 0.45f);
        const Color bright = mix(color, rgb(0xE6F08A), 0.10f + 0.45f * chance(seed * 11 + i));
        const Vec3 n = normalize(out + Vec3{0.0f, 1.2f, 0.0f});
        for (const float face : {1.0f, -1.0f}) {
            const Vec3 s = side * face;
            b.corners({root - s, n, base}, {root + s, n, base}, {middle + s * 0.8f, n, color});
            b.corners({root - s, n, base}, {middle + s * 0.8f, n, color}, {middle - s * 0.8f, n, color});
            b.corners({middle - s * 0.8f, n, color}, {middle + s * 0.8f, n, color}, {tip, n, bright});
        }
    }
}

void supplyCrate(MeshBuilder& b, const Mat4& place) {
    // One unit wide, standing on y = 0.
    b.place(place);
    b.material(Material::kMetal);
    b.paint(rgb(0xD23A30));
    b.box({0.0f, 0.36f, 0.0f}, {1.0f, 0.64f, 0.80f}, 0.97f, 0.97f);
    b.paint(rgb(0xF0B429));
    b.box({0.0f, 0.70f, 0.0f}, {1.05f, 0.09f, 0.85f}, 0.95f, 0.94f);
    b.paint(rgb(0x2B2F45));
    for (const float x : {-0.30f, 0.30f}) {
        b.box({x, 0.38f, 0.0f}, {0.10f, 0.76f, 0.87f});
    }
    b.box({0.0f, 0.045f, 0.0f}, {1.05f, 0.09f, 0.85f});
    for (const float side : {-1.0f, 1.0f}) {
        b.box({0.505f * side, 0.40f, 0.0f}, {0.05f, 0.12f, 0.26f});
        b.box({0.0f, 0.42f, 0.405f * side}, {0.24f, 0.20f, 0.03f});
        b.paintGlowing(rgb(0x5FE8FF));
        b.box({0.0f, 0.42f, 0.424f * side}, {0.15f, 0.035f, 0.01f});
        b.paint(rgb(0x2B2F45));
    }
    b.cylinder({0.0f, 0.74f, 0.0f}, 0.08f, 0.09f, 0.07f, 14);
    // Ribs on the long sides and corner guards.
    for (const float side : {-1.0f, 1.0f}) {
        b.paint(rgb(0xA92C25));
        for (const float x : {-0.42f, -0.15f, 0.15f, 0.42f}) {
            b.box({x, 0.36f, 0.402f * side}, {0.035f, 0.52f, 0.022f});
        }
        b.paint(rgb(0x9AA0AE));
        for (const float end : {-1.0f, 1.0f}) {
            b.box({0.475f * end, 0.12f, 0.385f * side}, {0.09f, 0.16f, 0.07f});
            b.box({0.470f * end, 0.62f, 0.380f * side}, {0.08f, 0.12f, 0.06f});
        }
    }
    b.material(Material::kPlain);
}

void temple(MeshBuilder& b, const Mat4& place) {
    // About 60 wide. The front faces +z.
    b.place(place);
    b.material(Material::kStone);
    const Color stone = rgb(0xB9A9BE);
    const Color dark = rgb(0x8C7C9C);
    const Color light = rgb(0xD8CBD2);
    const auto tower = [&](float x, float z, float base, float height, float radius) {
        b.paint(stone);
        b.box({x, base + height * 0.17f, z}, {radius * 2.0f, height * 0.34f, radius * 2.0f});
        for (const float side : {-1.0f, 1.0f}) {
            b.paint(dark);
            b.box({x + side * radius, base + height * 0.13f, z},
                  {radius * 0.25f, height * 0.24f, radius * 0.7f});
            b.box({x, base + height * 0.13f, z + side * radius},
                  {radius * 0.7f, height * 0.24f, radius * 0.25f});
        }
        // Rounded top: rings that swell a little, then close like a flower bud.
        constexpr int kRings = 7;
        float y = base + height * 0.34f;
        for (int i = 0; i < kRings; ++i) {
            const float t = static_cast<float>(i) / kRings;
            const float next = static_cast<float>(i + 1) / kRings;
            const auto width = [&](float v) {
                return radius * 1.10f * std::pow(std::fmax(0.0f, 1.0f - v * v * 0.97f), 0.85f);
            };
            const float step = height * 0.56f / kRings;
            b.paint(i % 2 == 0 ? light : stone);
            b.cylinder({x, y, z}, step * 0.78f, width(t), width(next) * 1.02f, 10, false);
            b.paint(dark);
            b.cylinder({x, y + step * 0.78f, z}, step * 0.22f, width(next) * 0.88f,
                       width(next) * 0.88f, 10, false);
            y += step;
        }
        b.paint(rgb(0xF0C14E));
        b.cylinder({x, y - height * 0.02f, z}, height * 0.13f, radius * 0.16f, 0.0f, 6);
    };
    const auto gallery = [&](float width, float depth, float base, float height) {
        b.paint(dark);
        b.box({0.0f, base + height * 0.5f, 0.0f}, {width, height, depth});
        b.paint(light);
        b.box({0.0f, base + height + 0.35f, 0.0f}, {width + 1.6f, 0.9f, depth + 1.6f}, 0.96f, 0.90f);
        const int columns = static_cast<int>(width / 2.4f);
        for (int i = 0; i <= columns; ++i) {
            const float x =
                (static_cast<float>(i) / static_cast<float>(columns) - 0.5f) * (width + 0.6f);
            b.box({x, base + height * 0.5f, depth * 0.5f + 0.45f}, {0.55f, height, 0.55f});
        }
    };
    b.paint(shade(stone, -0.12f));
    b.box({0.0f, 0.8f, 0.0f}, {64.0f, 1.6f, 34.0f}, 0.98f, 0.96f);
    gallery(56.0f, 27.0f, 1.6f, 3.6f);
    b.paint(stone);
    b.box({0.0f, 7.2f, 0.0f}, {40.0f, 3.2f, 21.0f}, 0.95f, 0.92f);
    gallery(33.0f, 17.0f, 8.2f, 3.0f);
    b.paint(stone);
    b.box({0.0f, 13.2f, -1.0f}, {20.0f, 3.6f, 12.0f}, 0.88f, 0.85f);
    tower(-26.5f, 9.5f, 5.0f, 10.5f, 2.6f);
    tower(26.5f, 9.5f, 5.0f, 10.5f, 2.6f);
    tower(-14.5f, 4.0f, 11.0f, 14.0f, 3.2f);
    tower(14.5f, 4.0f, 11.0f, 14.0f, 3.2f);
    tower(0.0f, -1.0f, 14.5f, 21.0f, 4.4f);
    // Entrance and stairs.
    b.paint(light);
    b.box({0.0f, 4.4f, 14.6f}, {8.0f, 6.2f, 4.0f});
    b.paint(rgb(0x4A3E63));
    b.box({0.0f, 3.5f, 16.65f}, {3.0f, 4.4f, 0.3f});
    b.paint(light);
    b.plate({{-5.6f, 7.4f}, {5.6f, 7.4f}, {3.2f, 9.2f}, {0.0f, 11.2f}, {-3.2f, 9.2f}}, 30.0f);
    b.paint(shade(light, 0.1f));
    for (int i = 0; i < 5; ++i) {
        const float t = static_cast<float>(i);
        b.box({0.0f, 1.35f - t * 0.32f, 17.6f + t * 0.9f}, {6.0f + t * 0.5f, 0.5f, 1.4f});
    }
    b.material(Material::kPlain);
}

void airship(MeshBuilder& b) {
    // Points along +x, about 24 long.
    b.place(Mat4::identity());
    b.material(Material::kMetal);
    b.paint(rgb(0xF4F6FF));
    b.ball({}, {12.0f, 3.1f, 3.1f}, 14, 14);
    b.paint(rgb(0xD9202C));
    b.ball({}, {12.15f, 3.16f, 3.16f}, 14, 14, true, [](Vec3 p) {
        p.y = std::fmax(-0.24f, std::fmin(-0.02f, p.y));
        return p;
    });
    b.paint(rgb(0xFFC61A));
    for (int i = 0; i < 4; ++i) {
        b.place(Mat4::rotationX(static_cast<float>(i) * kPi * 0.5f + kPi * 0.25f));
        b.plate({{-7.2f, 1.6f}, {-9.4f, 5.0f}, {-12.4f, 5.0f}, {-11.6f, 0.4f}}, 0.35f);
    }
    b.place(Mat4::identity());
    b.paint(rgb(0x2B3350));
    b.box({1.2f, -3.6f, 0.0f}, {5.6f, 1.3f, 1.7f}, 1.10f, 1.15f);
    b.paintGlowing(rgb(0xBFF2FF));
    b.box({1.2f, -3.4f, 0.0f}, {4.6f, 0.40f, 1.86f});
}

void plane(MeshBuilder& b) {
    // Cargo plane flying along +x, about 30 long.
    b.place(Mat4::identity());
    b.material(Material::kMetal);
    const Color hull = rgb(0xDDE6F4);
    const Color trim = rgb(0xD9202C);
    b.paint(hull);
    b.tube({{-15.0f, 1.5f, 0.0f}, {-9.0f, 0.5f, 0.0f}, {-2.0f, 0.0f, 0.0f}, {8.0f, 0.0f, 0.0f},
            {12.5f, -0.2f, 0.0f}, {15.0f, -0.6f, 0.0f}},
           [](float v) { return 2.05f * std::pow(std::sin(std::fmin(0.10f + v * 0.95f, 1.0f) * kPi * 0.97f), 0.42f); },
           12);
    b.paint(rgb(0x24407A));
    b.box({12.1f, 0.75f, 0.0f}, {1.9f, 0.7f, 2.2f}, 0.6f, 0.7f);
    for (const float side : {-1.0f, 1.0f}) {
        b.paint(hull);
        b.place(Mat4::translation({1.5f, 1.5f, 0.0f}) * Mat4::rotationX(kPi * 0.5f * side));
        b.plate({{3.0f, 0.8f}, {1.4f, 17.0f}, {-0.9f, 17.0f}, {-2.6f, 0.8f}}, 0.45f);
        b.paint(trim);
        b.plate({{1.52f, 15.6f}, {1.38f, 17.2f}, {-0.95f, 17.2f}, {-1.10f, 15.6f}}, 0.55f);
        b.paint(hull);
        b.place(Mat4::translation({-12.8f, 2.0f, 0.0f}) * Mat4::rotationX(kPi * 0.5f * side));
        b.plate({{1.6f, 0.4f}, {0.0f, 6.4f}, {-1.6f, 6.4f}, {-1.7f, 0.4f}}, 0.35f);
        for (const float out : {5.4f, 10.4f}) {
            b.place(Mat4::translation({3.4f, 1.0f, out * side}));
            b.paint(hull);
            b.ball({}, {2.2f, 0.78f, 0.78f}, 10, 8);
            b.paint(trim);
            b.ball({2.0f, 0.0f, 0.0f}, {0.5f, 0.40f, 0.40f}, 8, 6);
            b.paint(rgb(0xB9C6DC));
            b.box({2.25f, 0.0f, 0.0f}, {0.10f, 3.9f, 0.28f});
            b.box({2.25f, 0.0f, 0.0f}, {0.10f, 0.28f, 3.9f});
        }
    }
    b.place(Mat4::translation({-13.4f, 2.0f, 0.0f}));
    b.paint(trim);
    b.plate({{2.4f, 0.0f}, {-0.6f, 5.6f}, {-2.6f, 5.6f}, {-1.8f, 0.0f}}, 0.40f);
}

void paratrooper(MeshBuilder& b, Color canopy) {
    parachute(b, canopy);
    b.paint(rgb(0x2B3350));
    b.box({0.0f, 0.42f, 0.0f}, {0.42f, 0.62f, 0.28f}, 1.1f, 1.0f);
    b.box({0.0f, 0.48f, -0.24f}, {0.34f, 0.46f, 0.22f});
    b.paint(rgb(0xE8483C));
    b.ball({0.0f, 0.90f, 0.0f}, {0.19f, 0.20f, 0.19f}, 8, 6);
    b.paint(rgb(0x2B3350));
    for (const float side : {-1.0f, 1.0f}) {
        b.tube({{0.22f * side, 0.62f, 0.0f}, {0.36f * side, 0.86f, 0.05f}, {0.20f * side, 1.16f, 0.0f}},
               [](float) { return 0.065f; }, 6);
        b.tube({{0.11f * side, 0.14f, 0.0f}, {0.14f * side, -0.14f, 0.12f}, {0.14f * side, -0.46f, 0.0f}},
               [](float) { return 0.085f; }, 6);
    }
}

void lighthouse(MeshBuilder& b, const Mat4& place, float unit) {
    b.place(place);
    b.material(Material::kPlaster);
    for (int i = 0; i < 5; ++i) {
        const float t = static_cast<float>(i);
        b.paint(i % 2 == 0 ? rgb(0xF7F7FF) : rgb(0xD9202C));
        b.cylinder({0.0f, unit * 4.6f * t, 0.0f}, unit * 4.6f, unit * (3.6f - 0.36f * t),
                   unit * (3.24f - 0.36f * t), 12);
    }
    b.paint(rgb(0x2B3350));
    b.cylinder({0.0f, unit * 23.0f, 0.0f}, unit * 0.7f, unit * 2.7f, unit * 2.7f, 12);
    b.paintGlowing(rgb(0xFFE27A));
    b.cylinder({0.0f, unit * 23.7f, 0.0f}, unit * 2.4f, unit * 1.4f, unit * 1.4f, 10);
    b.paint(rgb(0xD9202C));
    b.cylinder({0.0f, unit * 26.1f, 0.0f}, unit * 2.4f, unit * 2.3f, 0.0f, 12);
    b.material(Material::kPlain);
}

void mast(MeshBuilder& b, const Mat4& place) {
    b.place(place);
    b.material(Material::kMetal);
    constexpr float kTop = 26.0f;
    for (int leg = 0; leg < 4; ++leg) {
        const float sx = leg % 2 == 0 ? -1.0f : 1.0f;
        const float sz = leg < 2 ? -1.0f : 1.0f;
        b.paint(rgb(0xD9202C));
        b.tube({{1.8f * sx, -1.0f, 1.8f * sz}, {0.25f * sx, kTop, 0.25f * sz}},
               [](float v) { return 0.20f - 0.08f * v; }, 5);
    }
    for (int i = 1; i < 8; ++i) {
        const float t = static_cast<float>(i) / 8.0f;
        const float half = 1.8f - 1.55f * t;
        b.paint(i % 2 == 0 ? rgb(0xF7F7FF) : rgb(0xD9202C));
        for (const float side : {-1.0f, 1.0f}) {
            b.box({0.0f, kTop * t, half * side}, {half * 2.0f, 0.16f, 0.12f});
            b.box({half * side, kTop * t, 0.0f}, {0.12f, 0.16f, half * 2.0f});
        }
    }
    b.paint(rgb(0xF7F7FF));
    b.ball({0.7f, kTop - 4.0f, 0.0f}, {0.5f, 1.2f, 1.2f}, 10, 6);
    b.cylinder({0.0f, kTop, 0.0f}, 5.0f, 0.10f, 0.05f, 6);
    b.paintGlowing(rgb(0xFF5A4A));
    b.ball({0.0f, kTop + 5.0f, 0.0f}, {0.28f, 0.28f, 0.28f}, 8, 6);
    b.material(Material::kPlain);
}

void roundTree(MeshBuilder& b, const Mat4& place, float height, Color leaves, int seed) {
    b.place(place);
    b.material(Material::kWood);
    b.paint(rgb(0x6B4E38));
    const float lean = (chance(seed * 19) - 0.5f) * height * 0.10f;
    const Vec3 fork{lean, height * 0.42f, 0.0f};
    b.tube({{0.0f, -0.2f, 0.0f}, {lean * 0.3f, height * 0.2f, 0.0f}, fork},
           [=](float v) { return height * (0.050f - 0.018f * v); }, 8);
    const Vec3 crowns[] = {{0.02f, 0.80f, 0.0f}, {0.21f, 0.62f, 0.08f}, {-0.19f, 0.62f, 0.10f}, {0.0f, 0.60f, -0.21f}};
    for (int i = 0; i < 4; ++i) {
        const Vec3 at = crowns[i] * height;
        b.material(Material::kWood);
        b.paint(rgb(0x6B4E38));
        b.tube({fork, mix(fork, at, 0.7f)}, [=](float v) { return height * (0.022f - 0.012f * v); }, 5);
        const float r = height * (i == 0 ? 0.205f : 0.165f + 0.04f * chance(seed * 7 + i));
        crown(b, at, {r * 1.08f, r * 0.92f, r * 1.08f}, i == 0 ? 17 : 13, r * 0.62f, leaves, seed * 5 + i);
    }
    b.material(Material::kPlain);
}

void farTree(MeshBuilder& b, const Mat4& place, float height, float crownHeight, float radius, Color leaves,
             int seed) {
    b.place(place);
    b.material(Material::kPlain);
    b.paint(rgb(0x5E4433));
    b.box({0.0f, crownHeight * height * 0.5f, 0.0f}, {height * 0.05f, crownHeight * height, height * 0.05f});
    b.paint(mix(leaves, rgb(0x14301C), 0.45f));
    b.ball({0.0f, crownHeight * height, 0.0f}, {radius * 0.78f, radius * 0.70f, radius * 0.78f}, 6, 4);
    for (int i = 0; i < 6; ++i) {
        const float a = static_cast<float>(i) * 1.05f + chance(seed) * 3.0f;
        const float y = i < 4 ? -0.1f + 0.3f * chance(seed + i) : 0.55f;
        const Vec3 out{std::cos(a) * 0.45f, y, std::sin(a) * 0.45f};
        const Vec3 at = Vec3{0.0f, crownHeight * height, 0.0f} + out * radius;
        const Vec3 facing = normalize(out + Vec3{0.0f, 0.25f, 0.0f});
        const Vec3 right = normalize(cross({0.0f, 1.0f, 0.0f}, facing), {1.0f, 0.0f, 0.0f});
        b.paint(mix(leaves, i < 4 ? rgb(0x2E5A2A) : rgb(0xE8F0A0), i < 4 ? 0.12f : 0.16f));
        b.leafCard(at, right * (radius * 0.80f), cross(facing, right) * (radius * 0.72f),
                   {0.0f, crownHeight * height - radius, 0.0f});
    }
}

void flowerTree(MeshBuilder& b, const Mat4& place, float height, Color flowers, int seed) {
    b.place(place);
    const Color bark = rgb(0x6A5548);
    const Color shade = mix(flowers, rgb(0x4A349C), 0.30f);
    const Color sunny = mix(flowers, rgb(0xFFFFFF), 0.36f);
    constexpr float kThrough = 0.42f;  // light that comes through the petals
    const auto own = [seed](int i) { return chance(seed * 41 + i); };
    const float h = height;
    // Clusters of flowers: darker inside and below, bright on top.
    const auto cluster = [&](Vec3 at, float r, int cards, int id) {
        b.material(Material::kPlain);
        b.paint(shade, kThrough);
        b.ball(at, {r * 0.62f, r * 0.26f, r * 0.62f}, 6, 4);
        for (int i = 0; i < cards; ++i) {
            const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(cards);
            const float y = 1.0f - 1.65f * t;
            const float across = std::sqrt(std::fmax(0.0f, 1.0f - y * y));
            const float a = static_cast<float>(i) * 2.399963f + own(id) * 6.0f;
            const Vec3 out{std::cos(a) * across, y, std::sin(a) * across};
            const Vec3 center = at + Vec3{out.x * r * 1.12f, out.y * r * 0.62f, out.z * r * 1.12f} * (0.74f + 0.26f * own(id * 13 + i));
            const Vec3 facing = normalize(out + Vec3{own(id + i * 3) - 0.5f, own(id + i * 5) - 0.2f, own(id + i * 7) - 0.5f} * 0.9f);
            const Vec3 right = normalize(cross({0.0f, 1.0f, 0.0f}, facing), {1.0f, 0.0f, 0.0f});
            const Vec3 up = cross(facing, right);
            const float turn = own(id * 3 + i * 11) * 6.2831853f;
            const float s = r * (0.50f + 0.20f * own(id * 5 + i));
            const float light = std::clamp(0.42f + out.y * 0.42f + own(id * 7 + i) * 0.30f, 0.0f, 1.0f);
            // A few young green leaves between the flowers.
            const Color color = mix(shade, sunny, light);
            b.paint(own(id * 17 + i * 3) < 0.05f ? mix(color, rgb(0x8CB84A), 0.75f) : color, kThrough);
            b.leafCard(center, (right * std::cos(turn) + up * std::sin(turn)) * s, (up * std::cos(turn) - right * std::sin(turn)) * s, at - Vec3{0.0f, r * 0.5f, 0.0f});
        }
    };
    const auto wood = [&](const std::vector<Vec3>& way, float from, float to, int sides) {
        b.material(Material::kStone);
        b.paint(bark);
        b.tube(way, [=](float v) { return h * (from + (to - from) * v); }, sides);
    };
    const float lean = (own(1) - 0.5f) * 0.10f;
    const Vec3 fork = Vec3{lean, 0.25f, (own(2) - 0.5f) * 0.06f} * h;
    b.material(Material::kStone);
    b.paint(bark);
    b.tube({Vec3{0.0f, -0.03f, 0.0f} * h, Vec3{lean * 0.1f, 0.06f, 0.0f} * h, Vec3{lean * 0.9f, 0.16f, 0.01f} * h, fork},
           [=](float v) { return h * (0.046f - 0.010f * v + 0.028f * std::pow(1.0f - v, 5.0f)); }, 9);
    constexpr int kBoughs = 4;
    for (int i = 0; i < kBoughs; ++i) {
        // Thick boughs that wind up and out like snakes, and open into twigs.
        const float a = (static_cast<float>(i) + 0.55f * own(10 + i)) / kBoughs * 2.0f * kPi;
        const auto at = [&](float around, float out, float up) { return Vec3{std::cos(a + around) * out, up, std::sin(a + around) * out} * h; };
        const float high = 0.68f + 0.10f * own(20 + i);
        const Vec3 elbow = at(0.35f * (own(30 + i) - 0.5f), 0.13f, 0.40f + 0.05f * own(40 + i));
        const Vec3 knee = at(0.5f * (own(50 + i) - 0.5f), 0.23f, 0.56f + 0.05f * own(60 + i));
        const Vec3 end = at(0.0f, 0.31f, high);
        wood({fork - Vec3{0.0f, 0.02f * h, 0.0f}, elbow, knee, end}, 0.031f, 0.010f, 6);
        cluster(end + Vec3{0.0f, 0.03f * h, 0.0f}, h * 0.155f, 13, 100 + i * 10);
        for (int k = 0; k < 2; ++k) {
            const float side = k == 0 ? 1.0f : -1.0f;
            const Vec3 tip = at(side * (0.45f + 0.25f * own(70 + i * 2 + k)), 0.40f + 0.07f * own(80 + i * 2 + k), 0.55f + 0.12f * own(90 + i * 2 + k));
            wood({k == 0 ? elbow : knee, mix(k == 0 ? elbow : knee, tip, 0.55f) + Vec3{0.0f, 0.035f * h, 0.0f}, tip}, 0.017f, 0.006f, 5);
            cluster(tip, h * (0.125f + 0.03f * own(95 + i * 2 + k)), 11, 101 + i * 10 + k);
        }
    }
    cluster(Vec3{lean, 0.84f, 0.0f} * h, h * 0.17f, 15, 190);
    cluster(Vec3{lean, 0.70f, 0.0f} * h, h * 0.17f, 8, 195);
    b.material(Material::kPlain);
}

void flowerTreeFar(MeshBuilder& b, const Mat4& place, float height, Color flowers, int seed) {
    b.place(place);
    b.material(Material::kPlain);
    b.paint(rgb(0x4E3E38));
    b.box({0.0f, height * 0.25f, 0.0f}, {height * 0.07f, height * 0.56f, height * 0.07f});
    for (int i = 0; i < 5; ++i) {
        const float a = static_cast<float>(i) * 1.5708f + chance(seed) * 3.0f;
        const float out = i == 4 ? 0.0f : 0.25f;
        const float r = height * (0.20f + 0.05f * chance(seed + i));
        const Vec3 at = Vec3{std::cos(a) * out, i == 4 ? 0.79f : 0.63f, std::sin(a) * out} * height;
        b.paint(mix(flowers, rgb(0x4A349C), 0.22f), 0.30f);
        b.ball(at, {r, r * 0.60f, r}, 6, 4);
        const Vec3 facing = normalize(Vec3{std::cos(a), 0.7f, std::sin(a)});
        const Vec3 right = normalize(cross({0.0f, 1.0f, 0.0f}, facing), {1.0f, 0.0f, 0.0f});
        b.paint(mix(flowers, rgb(0xFFFFFF), 0.18f), 0.35f);
        b.leafCard(at + facing * (r * 0.5f), right * (r * 1.25f), cross(facing, right) * (r * 1.05f), at - Vec3{0.0f, r, 0.0f});
    }
}

namespace {

// One flat triangle with a glow. Petals are so small that quads would waste half of their work.
void petal(MeshBuilder& b, Vec3 a, Vec3 c, Vec3 d, Color color, float glow) {
    const Vec3 normal = normalize(cross(c - a, d - a), {0.0f, 1.0f, 0.0f});
    const Color light = color.withAlpha(glow);
    b.corners({a, normal, light}, {c, normal, light}, {d, normal, light});
}

Color tulipColor(int seed) {
    constexpr Color kColors[] = {rgb(0xE8283C), rgb(0xFFC81E), rgb(0xFF7AAE), rgb(0xF6F0F2), rgb(0x9A3CC8), rgb(0xFF7A1E), rgb(0xE8286E), rgb(0xFFE36A)};
    return kColors[static_cast<std::size_t>(seed & 7)];
}

}  // namespace

void tulips(MeshBuilder& b, const Mat4& place, float size, int seed) {
    b.material(Material::kPlain);
    const Color color = tulipColor(seed);
    for (int i = 0; i < 9; ++i) {
        const auto own = [&](int k) { return chance(seed * 23 + i * 5 + k); };
        const float x = (static_cast<float>(i % 3) - 1.0f) * 0.37f + (own(0) - 0.5f) * 0.20f;
        const float z = (static_cast<float>(i / 3) - 1.0f) * 0.37f + (own(1) - 0.5f) * 0.20f;
        const float tall = size * (0.44f + 0.14f * own(2));
        b.place(place * Mat4::translation({x * size, 0.0f, z * size}) * Mat4::rotationY(own(3) * 6.28f) * Mat4::rotationX((own(4) - 0.5f) * 0.22f));
        b.paint(rgb(0x5E9A3E));
        b.cylinder({0.0f, -0.12f, 0.0f}, tall + 0.12f, 0.009f, 0.007f, 3, false);
        // Two long leaves that bend away from the stem, seen from both sides.
        for (const float side : {-1.0f, 1.0f}) {
            const Vec3 low{side * 0.008f, 0.0f, 0.0f};
            const Vec3 tip{side * 0.120f, tall * 0.62f, 0.012f};
            const Vec3 middle{side * 0.052f, tall * 0.40f, 0.0f};
            const Vec3 wide{0.0f, 0.0f, 0.028f};
            petal(b, low, middle + wide, middle - wide, rgb(0x4C8A46), 0.0f);
            petal(b, low, middle - wide, middle + wide, rgb(0x5E9C4E), 0.0f);
            petal(b, middle - wide, middle + wide, tip, rgb(0x4C8A46), 0.0f);
            petal(b, middle + wide, middle - wide, tip, rgb(0x68A654), 0.0f);
        }
        // The cup: a round belly and five pointed petals.
        const Color mine = mix(color, rgb(0xFFFFFF), 0.14f * own(5));
        const float r = size * 0.046f;
        constexpr int kPetals = 5;
        const auto ring = [&](int k, float radius, float y) {
            const float a = static_cast<float>(k) / kPetals * 2.0f * kPi;
            return Vec3{std::cos(a) * radius, tall + y, -std::sin(a) * radius};
        };
        const Vec3 foot{0.0f, tall, 0.0f};
        for (int k = 0; k < kPetals; ++k) {
            const Vec3 left = ring(k, r, r * 0.95f);
            const Vec3 right = ring(k + 1, r, r * 0.95f);
            const float a = (static_cast<float>(k) + 0.5f) / kPetals * 2.0f * kPi;
            const Vec3 tip{std::cos(a) * r * 0.76f, tall + r * 2.6f, -std::sin(a) * r * 0.76f};
            petal(b, foot, right, left, mix(mine, rgb(0x5A1020), 0.24f), 0.10f);
            petal(b, left, right, tip, k % 2 == 0 ? mine : mix(mine, rgb(0xFFFFFF), 0.16f), 0.16f);
            petal(b, right, left, tip, mix(mine, rgb(0x401020), 0.35f), 0.10f);
        }
    }
    b.place(Mat4::identity());
}

void tulipsFar(MeshBuilder& b, const Mat4& place, float size, int seed) {
    b.place(place);
    b.material(Material::kPlain);
    b.paint(mix(tulipColor(seed), rgb(0x5E9A3E), 0.22f), 0.10f);
    b.box({0.0f, size * 0.46f, 0.0f}, {size * 0.98f, size * 0.16f, size * 0.98f}, 0.8f, 0.8f);
}

void lotus(MeshBuilder& b, const Mat4& place, float size, int seed) {
    const auto own = [seed](int k) { return chance(seed * 37 + k); };
    b.place(place);
    b.material(Material::kPlain);
    // Leaves lie flat, with a cut to the middle and a rim that is bent up.
    const int leaves = 6 + static_cast<int>(own(0) * 4.0f);
    for (int i = 0; i < leaves; ++i) {
        const float a = static_cast<float>(i) * 2.399963f + own(1) * 6.0f;
        const float out = size * 0.34f * std::sqrt(static_cast<float>(i)) * 1.15f;
        const float r = size * (0.24f + 0.16f * own(10 + i));
        const Vec3 at{std::cos(a) * out, 0.022f + 0.010f * static_cast<float>(i % 3), std::sin(a) * out};
        const float cut = own(20 + i) * 6.0f;
        const Color green = mix(rgb(0x3E8A48), rgb(0x86BE58), own(30 + i));
        constexpr int kSides = 8;
        const auto rim = [&](int k, float part, float up) {
            const float t = cut + 0.16f + static_cast<float>(k) / kSides * (2.0f * kPi - 0.32f);
            return at + Vec3{std::cos(t) * r * part, up, -std::sin(t) * r * part};
        };
        for (int k = 0; k < kSides; ++k) {
            petal(b, at + Vec3{0.0f, -0.006f, 0.0f}, rim(k, 0.86f, 0.0f), rim(k + 1, 0.86f, 0.0f), mix(green, rgb(0x2E6A3C), k % 2 == 0 ? 0.16f : 0.0f), 0.0f);
            b.paint(mix(green, rgb(0xD8E08A), 0.35f));
            b.quad(rim(k, 0.86f, 0.0f), rim(k, 1.0f, 0.022f), rim(k + 1, 1.0f, 0.022f), rim(k + 1, 0.86f, 0.0f));
        }
    }
    // Flowers: three rings of petals around a golden heart.
    const int flowers = 1 + static_cast<int>(own(2) * 2.6f);
    const Color tone = own(3) < 0.62f ? rgb(0xF478AE) : own(3) < 0.86f ? rgb(0xFFF2F6) : rgb(0xB47CF0);
    for (int f = 0; f < flowers; ++f) {
        const float a = own(40 + f) * 6.2831853f;
        const float out = size * (0.12f + 0.62f * own(50 + f));
        const float high = 0.05f + 0.24f * own(60 + f);
        const Vec3 at{std::cos(a) * out, high, std::sin(a) * out};
        b.paint(rgb(0x5C8E4A));
        b.cylinder({at.x, -0.3f, at.z}, high + 0.3f, 0.012f, 0.012f, 4, false);
        const float r = size * (0.17f + 0.05f * own(70 + f));
        for (int ring = 0; ring < 3; ++ring) {
            const float t = static_cast<float>(ring);
            const int count = 8 - ring;
            const float open = 1.0f - 0.32f * t;   // outer petals lie lower
            const float rise = 0.28f + 0.42f * t;
            for (int k = 0; k < count; ++k) {
                const float turn = (static_cast<float>(k) + 0.5f * t) / static_cast<float>(count) * 2.0f * kPi + a;
                const Vec3 way{std::cos(turn), 0.0f, std::sin(turn)};
                const Vec3 aside{-way.z, 0.0f, way.x};
                const Vec3 foot = at + way * (r * 0.10f);
                const Vec3 belly = at + way * (r * 0.62f * open) + Vec3{0.0f, r * rise * 0.45f, 0.0f};
                const Vec3 tip = at + way * (r * 1.02f * open) + Vec3{0.0f, r * (rise * 1.15f + 0.08f), 0.0f};
                const Vec3 wide = aside * (r * 0.25f);
                const Color pale = mix(tone, rgb(0xFFFFFF), 0.55f);
                // Pale at the foot and strong at the tip, on both sides.
                const Color strong = mix(tone, rgb(0xFFFFFF), 0.10f * t);
                petal(b, foot, belly - wide, belly + wide, pale, 0.20f);
                petal(b, foot, belly + wide, belly - wide, pale, 0.20f);
                petal(b, belly - wide, tip, belly + wide, strong, 0.20f);
                petal(b, belly + wide, tip, belly - wide, strong, 0.20f);
            }
        }
        b.paint(rgb(0xF6C63A), 0.25f);
        b.ball(at + Vec3{0.0f, r * 0.20f, 0.0f}, {r * 0.17f, r * 0.14f, r * 0.17f}, 7, 4);
    }
    b.place(Mat4::identity());
}

void lotusFar(MeshBuilder& b, const Mat4& place, float size, int seed) {
    b.place(place);
    b.material(Material::kPlain);
    b.paint(rgb(0x5C9C4C));
    b.cylinder({0.0f, -0.05f, 0.0f}, 0.09f, size * 0.86f, size * 0.86f, 7, false);
    b.paint(chance(seed * 37 + 3) < 0.62f ? rgb(0xF08AB8) : rgb(0xFFF2F6), 0.15f);
    b.box({size * 0.2f, 0.20f, 0.0f}, {size * 0.30f, 0.16f, size * 0.30f}, 1.5f, 1.5f);
}

void parachute(MeshBuilder& b, Color canopy) {
    b.place(Mat4::identity());
    b.material(Material::kCloth);
    constexpr int kPanels = 14;
    const Color white = rgb(0xF7F7FF);
    for (int i = 0; i < kPanels; ++i) {
        const float a0 = static_cast<float>(i) / kPanels * 2.0f * kPi;
        const float a1 = static_cast<float>(i + 1) / kPanels * 2.0f * kPi;
        const Color color = i % 2 == 0 ? canopy : white;
        constexpr int kSteps = 4;
        for (int s = 0; s < kSteps; ++s) {
            const auto point = [&](float a, int step) {
                const float t = static_cast<float>(step) / kSteps * kPi * 0.47f;
                return Vec3{std::cos(a) * std::sin(t) * 2.0f, 3.3f + std::cos(t) * 1.25f,
                            std::sin(a) * std::sin(t) * 2.0f};
            };
            const Vec3 p0 = point(a0, s);
            const Vec3 p1 = point(a1, s);
            const Vec3 p2 = point(a1, s + 1);
            const Vec3 p3 = point(a0, s + 1);
            b.paint(color);
            b.quad(p0, p1, p2, p3);
            b.paint(shade(color, -0.35f));
            b.quad(p0, p3, p2, p1);
        }
        b.paint(rgb(0xE8ECF8));
        const Vec3 edge{std::cos(a0) * 1.98f, 3.40f, std::sin(a0) * 1.98f};
        b.tube({{0.0f, 0.75f, 0.0f}, mix(Vec3{0.0f, 0.75f, 0.0f}, edge, 0.5f), edge},
               [](float) { return 0.012f; }, 3);
    }
    b.material(Material::kPlain);
}

Environment environmentFor(std::size_t sky) {
    Environment e;
    e.skyTop = rgb(0x1457CC).toVec3();
    e.skyLow = rgb(0x9CCBEC).toVec3();
    e.cloud = {1.0f, 1.0f, 1.0f};
    e.sunDirection = {-0.55f, 0.62f, 0.56f};
    e.light = {1.04f, 0.98f, 0.86f};
    e.shadow = {0.42f, 0.48f, 0.64f};
    e.waterDeep = rgb(0x0E4F9E).toVec3();
    e.waterShine = {0.32f, 0.78f, 0.92f};
    if (sky == 1) {
        e.skyTop = rgb(0x185CD6).toVec3();
        e.skyLow = rgb(0x96D6FC).toVec3();
    } else if (sky == 2) {
        e.skyTop = rgb(0x422C84).toVec3();
        e.skyLow = rgb(0xFFB070).toVec3();
        e.light = {1.12f, 0.92f, 0.80f};
        e.shadow = {0.50f, 0.40f, 0.62f};
        e.waterDeep = rgb(0x5C4A9E).toVec3();
        e.waterShine = {1.0f, 0.72f, 0.45f};
    } else if (sky == 3) {
        e.skyTop = rgb(0x080C2C).toVec3();
        e.skyLow = rgb(0x30428E).toVec3();
        e.light = {0.80f, 0.86f, 1.08f};
        e.shadow = {0.30f, 0.34f, 0.60f};
        e.waterDeep = rgb(0x142056).toVec3();
        e.waterShine = {0.45f, 0.55f, 0.95f};
    }
    return e;
}

}  // namespace totoyo::props
