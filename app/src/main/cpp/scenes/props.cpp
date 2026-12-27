#include "scenes/props.h"

#include <cmath>

namespace totoyo::props {
namespace {

constexpr float kPi = 3.14159265f;

const Color kGrass = rgb(0x5DBB4B);
const Color kGrassLight = rgb(0x8AD65A);
const Color kSand = rgb(0xF1DDA6);
const Color kStone = rgb(0x9C98B4);
const Color kWood = rgb(0x8A5A3C);

Color shade(Color color, float amount) {
    return amount < 0.0f ? mix(color, rgb(0x1C2450), -amount) : mix(color, rgb(0xFFFFFF), amount);
}

// Smooth hills made of a few waves. The result is about -1 to 1.
float hills(float x, float z, int seed) {
    const float s = static_cast<float>(seed) * 1.7f;
    return std::sin(x * 2.1f + s) * std::cos(z * 1.7f - s) * 0.5f +
           std::sin(x * 4.3f - z * 3.1f + s * 2.0f) * 0.3f +
           std::cos(z * 6.1f + x * 2.7f - s) * 0.2f;
}

}  // namespace

float chance(int seed) {
    auto n = static_cast<uint32_t>(seed) * 747796405u + 2891336453u;
    n = ((n >> ((n >> 28u) + 4u)) ^ n) * 277803737u;
    n = (n >> 22u) ^ n;
    return static_cast<float>(n & 0xFFFFFFu) / 16777215.0f;
}

void palm(MeshBuilder& b, const Mat4& place, float height, float bend) {
    b.place(place);
    b.paint(rgb(0xA87B52));
    std::vector<Vec3> trunk;
    for (int i = 0; i <= 5; ++i) {
        const float t = static_cast<float>(i) / 5.0f;
        trunk.push_back({bend * t * t, height * t, 0.0f});
    }
    b.tube(trunk, [=](float v) { return height * (0.030f - 0.014f * v); }, 7);
    const Vec3 top = trunk.back();
    b.paint(rgb(0x7A5236));
    b.ball(top, {height * 0.035f, height * 0.035f, height * 0.035f}, 7, 5, false);
    constexpr int kLeaves = 10;
    for (int i = 0; i < kLeaves; ++i) {
        const float around = (static_cast<float>(i) + 0.3f) / kLeaves * 2.0f * kPi;
        const float reach = height * (i % 2 == 0 ? 0.46f : 0.38f);
        const float rise = i % 2 == 0 ? 0.10f : 0.18f;
        const Mat4 leaf = place * Mat4::translation(top) * Mat4::rotationY(around);
        const auto rib = [&](float t) {
            return Vec3{reach * t, height * (rise * std::sin(t * 2.2f) * 1.6f - 0.26f * t * t),
                        0.0f};
        };
        // Two leaf halves folded along the middle, in steps that droop.
        b.place(leaf);
        constexpr int kSteps = 4;
        for (int s = 0; s < kSteps; ++s) {
            const float t0 = static_cast<float>(s) / kSteps;
            const float t1 = static_cast<float>(s + 1) / kSteps;
            const auto width = [&](float t) {
                return height * 0.070f * std::sin(std::fmin(t * 1.15f + 0.22f, 1.0f) * kPi);
            };
            for (const float side : {-1.0f, 1.0f}) {
                b.paint(side > 0.0f ? rgb(0x3FAE55) : rgb(0x2B8F4C));
                const Vec3 drop{0.0f, -0.45f, 0.0f};
                const Vec3 a = rib(t0);
                const Vec3 d = rib(t1);
                const Vec3 a2 = a + Vec3{0.0f, drop.y * width(t0), side * width(t0)};
                const Vec3 d2 = d + Vec3{0.0f, drop.y * width(t1), side * width(t1)};
                b.quad(a, a2, d2, d);
                b.quad(a, d, d2, a2);
            }
        }
    }
}

void blossomTree(MeshBuilder& b, const Mat4& place, float height) {
    b.place(place);
    b.paint(rgb(0x5E3B40));
    const Vec3 fork{height * 0.04f, height * 0.42f, 0.0f};
    b.tube({{0.0f, 0.0f, 0.0f}, {-height * 0.03f, height * 0.2f, 0.0f}, fork},
           [=](float v) { return height * (0.055f - 0.020f * v); }, 7);
    const Vec3 branches[] = {{-0.27f, 0.66f, 0.06f}, {0.29f, 0.70f, -0.04f}, {0.02f, 0.86f, 0.02f},
                             {-0.08f, 0.62f, 0.25f}, {0.14f, 0.60f, -0.25f}, {0.45f, 0.54f, 0.08f},
                             {-0.47f, 0.54f, -0.06f}};
    int id = 0;
    for (const Vec3 branch : branches) {
        const Vec3 at = branch * height;
        b.paint(rgb(0x5E3B40));
        b.tube({fork, mix(fork, at, 0.6f) + Vec3{0.0f, -0.03f * height, 0.0f}, at},
               [=](float v) { return height * (0.024f - 0.016f * v); }, 5);
        // A heap of small round clusters around the end of each branch.
        for (int i = 0; i < 6; ++i, ++id) {
            const float a = static_cast<float>(i) * 2.4f + branch.x * 5.0f;
            const float out = i == 0 ? 0.0f : height * 0.115f;
            const Vec3 center = at + Vec3{std::cos(a) * out, height * 0.07f * std::sin(a * 1.7f),
                                          std::sin(a) * out};
            const float r = height * (0.082f + 0.035f * chance(id * 5 + 3));
            b.paint(id % 3 == 0 ? rgb(0xFFD0E4) : (id % 3 == 1 ? rgb(0xFFA9CF) : rgb(0xF98FBE)), 0.2f);
            b.ball(center, {r * 1.15f, r * 0.88f, r}, 9, 6);
        }
    }
}

void pine(MeshBuilder& b, const Mat4& place, float height) {
    b.place(place);
    b.paint(kWood);
    b.cylinder({}, height * 0.25f, height * 0.045f, height * 0.035f, 6);
    for (int i = 0; i < 3; ++i) {
        const float t = static_cast<float>(i);
        b.paint(shade(rgb(0x2F8F5B), t * 0.09f));
        b.cylinder({0.0f, height * (0.18f + 0.24f * t), 0.0f}, height * (0.42f - 0.05f * t),
                   height * (0.24f - 0.055f * t), 0.0f, 7, false);
    }
}

void rock(MeshBuilder& b, const Mat4& place, Vec3 radii, Color color, int seed) {
    b.place(place);
    b.paint(color);
    b.ball({}, radii, 9, 6, false, [seed](Vec3 p) {
        const float s = static_cast<float>(seed);
        const float bump = std::sin(p.x * 5.0f + s) * std::cos(p.y * 4.0f - s) +
                           std::sin(p.z * 6.0f + s * 2.0f) * 0.6f;
        p = p * (1.0f + 0.11f * bump);
        p.y = std::fmin(p.y, 0.62f + 0.06f * std::sin(p.x * 3.0f + s));  // flat top to stand on
        return p;
    });
}

void grassTuft(MeshBuilder& b, const Mat4& place, float height, Color color, int seed) {
    for (int i = 0; i < 6; ++i) {
        const float a = (static_cast<float>(i) + chance(seed + i)) / 6.0f * 2.0f * kPi;
        const float tall = height * (0.65f + 0.5f * chance(seed * 3 + i));
        const float lean = 0.30f + 0.35f * chance(seed * 7 + i);
        b.place(place * Mat4::rotationY(a) * Mat4::rotationX(lean));
        b.paint(shade(color, 0.22f * chance(seed * 11 + i)));
        b.plate({{-height * 0.055f, 0.0f}, {height * 0.055f, 0.0f}, {height * 0.02f, tall}},
                height * 0.012f);
    }
}

void supplyCrate(MeshBuilder& b, const Mat4& place) {
    // One unit wide, standing on y = 0. Dark steel with teal straps.
    b.place(place);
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
    b.cylinder({0.0f, 0.74f, 0.0f}, 0.08f, 0.09f, 0.07f, 10);
}

void temple(MeshBuilder& b, const Mat4& place) {
    // About 60 wide. The front faces +z.
    b.place(place);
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
}

void airship(MeshBuilder& b) {
    // Points along +x, about 24 long.
    b.place(Mat4::identity());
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
}

void mast(MeshBuilder& b, const Mat4& place) {
    b.place(place);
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
}

void roundTree(MeshBuilder& b, const Mat4& place, float height, Color leaves, int seed) {
    b.place(place);
    b.paint(kWood);
    b.cylinder({}, height * 0.55f, height * 0.055f, height * 0.030f, 6);
    const Vec3 crowns[] = {{0.0f, 0.78f, 0.0f}, {0.20f, 0.62f, 0.08f}, {-0.17f, 0.60f, 0.12f},
                           {-0.02f, 0.58f, -0.20f}};
    for (int i = 0; i < 4; ++i) {
        const float r = height * (i == 0 ? 0.24f : 0.19f + 0.05f * chance(seed * 7 + i));
        b.paint(shade(leaves, 0.20f * chance(seed * 3 + i) - 0.05f), 0.08f);
        b.ball(crowns[i] * height, {r * 1.12f, r * 0.92f, r * 1.12f}, 7, 5, false);
    }
}

void parachute(MeshBuilder& b, Color canopy) {
    b.place(Mat4::identity());
    constexpr int kPanels = 10;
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
}

void island(MeshBuilder& b, const Mat4& place, float radius, int seed) {
    b.place(place);
    constexpr int kSlices = 40;
    constexpr int kRings = 13;
    const auto ground = [&](float x, float z) {
        const float r = std::sqrt(x * x + z * z) / radius;
        const float angle = std::atan2(z, x);
        const float coast = 0.86f + 0.10f * std::sin(angle * 3.0f + static_cast<float>(seed)) +
                            0.05f * std::sin(angle * 7.0f - static_cast<float>(seed));
        const float inland = coast - r;
        if (inland < 0.0f) {
            return inland * radius * 0.30f;
        }
        const float hill = 0.55f + 0.45f * hills(x / radius * 1.6f, z / radius * 1.6f, seed);
        const float rise = std::fmin(inland * 3.2f, 1.0f);
        return 0.25f + radius * 0.17f * rise * rise * hill * hill;
    };
    const auto point = [&](int slice, int ring) {
        const float r = radius * static_cast<float>(ring) / kRings;
        const float a = static_cast<float>(slice % kSlices) / kSlices * 2.0f * kPi;
        const float x = std::cos(a) * r;
        const float z = -std::sin(a) * r;
        return Vec3{x, ground(x, z), z};
    };
    const auto patch = [&](Vec3 p0, Vec3 p1, Vec3 p2, int id) {
        const Vec3 normal = normalize(cross(p1 - p0, p2 - p0));
        const float y = (p0.y + p1.y + p2.y) / 3.0f;
        Color color = mix(kGrass, kGrassLight, chance(id) * 0.7f);
        if (y < radius * 0.012f) {
            color = kSand;
        } else if (normal.y < 0.80f) {
            color = shade(kStone, chance(id) * 0.2f);
        }
        b.paint(color);
        b.quad(p0, p1, p2, p2);
    };
    for (int ring = 0; ring < kRings; ++ring) {
        for (int slice = 0; slice < kSlices; ++slice) {
            const int id = ring * kSlices + slice + seed * 1000;
            const Vec3 a = point(slice, ring);
            const Vec3 c = point(slice, ring + 1);
            const Vec3 d = point(slice + 1, ring + 1);
            const Vec3 e = point(slice + 1, ring);
            patch(a, c, d, id);
            if (ring > 0) {
                patch(a, d, e, id + 7);
            }
        }
    }
    // Town: white houses with bright roofs, taller towards the middle.
    const float unit = radius / 60.0f;
    for (int i = 0; i < 74; ++i) {
        const float a = chance(seed * 31 + i * 3) * 2.0f * kPi;
        const float r = radius * 0.62f * std::sqrt(chance(seed * 17 + i * 5));
        const float x = std::cos(a) * r;
        const float z = std::sin(a) * r;
        const float y = ground(x, z);
        if (y < radius * 0.014f) {
            continue;
        }
        const Mat4 at = place * Mat4::translation({x, y, z}) *
                        Mat4::rotationY(std::floor(chance(i * 13 + seed) * 4.0f) * 0.39f);
        b.place(at);
        const bool tall = r < radius * 0.24f && i % 2 == 0;
        const float w = unit * (1.6f + 1.4f * chance(i * 7));
        const float h = unit * (tall ? 5.0f + 6.0f * chance(i * 11) : 1.8f + 1.2f * chance(i * 11));
        b.paint(shade(rgb(0xF2EDE4), -0.10f * chance(i * 19)));
        b.box({0.0f, h * 0.5f - unit * 0.5f, 0.0f}, {w, h + unit, w});
        const Color roofs[] = {rgb(0xE8604C), rgb(0x3E8EDE), rgb(0xF2A93B), rgb(0x46B08C)};
        b.paint(roofs[i % 4]);
        if (tall) {
            b.box({0.0f, h + unit * 0.2f, 0.0f}, {w * 1.12f, unit * 0.5f, w * 1.12f});
            b.paint(rgb(0x8FB8E0));
            for (float level = unit * 1.4f; level < h - unit; level += unit * 1.6f) {
                b.box({0.0f, level, 0.0f}, {w * 1.02f, unit * 0.6f, w * 1.02f});
            }
        } else {
            b.box({0.0f, h + unit * 0.45f, 0.0f}, {w * 1.25f, unit * 0.95f, w * 1.25f}, 0.15f, 1.0f);
        }
    }
    for (int i = 0; i < 130; ++i) {
        const float a = chance(seed * 41 + i * 3) * 2.0f * kPi;
        const float r = radius * 0.80f * std::sqrt(chance(seed * 23 + i * 5));
        const float x = std::cos(a) * r;
        const float z = std::sin(a) * r;
        const float y = ground(x, z);
        if (y > radius * 0.016f) {
            pine(b, place * Mat4::translation({x, y - unit * 0.3f, z}),
                 unit * (2.8f + 2.4f * chance(i * 9)));
        }
    }
    // Lighthouse on the highest side, the landmark of the island.
    const Vec3 spot{radius * 0.30f, 0.0f, -radius * 0.10f};
    lighthouse(b, place * Mat4::translation({spot.x, ground(spot.x, spot.z) - unit, spot.z}), unit);
}

Environment environmentFor(std::size_t sky) {
    Environment e;
    e.skyTop = rgb(0x1E6FE6).toVec3();
    e.skyLow = rgb(0xAEDFFF).toVec3();
    e.cloud = {1.0f, 1.0f, 1.0f};
    e.sunDirection = {-0.55f, 0.62f, 0.56f};
    e.light = {1.06f, 1.03f, 0.98f};
    e.shadow = {0.60f, 0.64f, 0.86f};
    e.waterDeep = rgb(0x1C74D8).toVec3();
    e.waterShine = {0.75f, 0.95f, 1.0f};
    if (sky == 1) {
        e.skyTop = rgb(0x185CD6).toVec3();
        e.skyLow = rgb(0x96D6FC).toVec3();
    } else if (sky == 2) {
        e.skyTop = rgb(0x422C84).toVec3();
        e.skyLow = rgb(0xFFB070).toVec3();
        e.light = {1.12f, 0.92f, 0.80f};
        e.shadow = {0.62f, 0.50f, 0.74f};
        e.waterDeep = rgb(0x5C4A9E).toVec3();
        e.waterShine = {1.0f, 0.72f, 0.45f};
    } else if (sky == 3) {
        e.skyTop = rgb(0x080C2C).toVec3();
        e.skyLow = rgb(0x30428E).toVec3();
        e.light = {0.80f, 0.86f, 1.08f};
        e.shadow = {0.36f, 0.40f, 0.68f};
        e.waterDeep = rgb(0x142056).toVec3();
        e.waterShine = {0.45f, 0.55f, 0.95f};
    }
    return e;
}

}  // namespace totoyo::props
