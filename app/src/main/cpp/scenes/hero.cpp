#include "scenes/hero.h"

#include <cmath>
#include <string_view>
#include <utility>

namespace totoyo {
namespace {

constexpr float kThigh = 0.43f;
constexpr float kShin = 0.385f;  // knee to ankle
constexpr float kUpperArm = 0.27f;
constexpr float kOutline = 0.0038f;

const Color kSkin = rgb(0xFFDCC4);
const Color kGlove = rgb(0x1C1C24);
const Color kInk = rgb(0x1B1626);

std::vector<Point2> ellipse(float x, float y, float rx, float ry, int corners = 14) {
    std::vector<Point2> points;
    for (int i = 0; i < corners; ++i) {
        const float a = static_cast<float>(i) * 6.2831853f / static_cast<float>(corners);
        points.push_back({x + std::cos(a) * rx, y + std::sin(a) * ry});
    }
    return points;
}

// An S-shaped dragon for the back of the jacket.
void dragonMark(MeshBuilder& b, const Mat4& place, Color color) {
    b.place(place);
    b.paint(color);
    std::vector<Point2> left;
    std::vector<Point2> right;
    constexpr int kSteps = 18;
    for (int i = 0; i <= kSteps; ++i) {
        const float t = static_cast<float>(i) / kSteps;
        const float x = std::sin(t * 6.6f + 0.5f) * 0.062f * (1.0f - t * 0.25f);
        const float y = 0.115f - t * 0.25f;
        const float slope = std::cos(t * 6.6f + 0.5f) * 1.5f;
        const float size = 1.0f / std::sqrt(1.0f + slope * slope);
        const float half = 0.017f * (1.0f - t) + 0.002f;
        left.push_back({x - half * size, y - half * slope * size});
        right.push_back({x + half * size, y + half * slope * size});
    }
    left.insert(left.end(), right.rbegin(), right.rend());
    b.plate(left, 0.006f);
    b.plate({{0.012f, 0.108f}, {0.050f, 0.098f}, {0.086f, 0.112f}, {0.062f, 0.124f},
             {0.088f, 0.136f}, {0.046f, 0.150f}, {0.018f, 0.182f}, {0.022f, 0.148f},
             {-0.014f, 0.164f}, {0.004f, 0.136f}},
            0.006f);
    // Spines along the back and two claws.
    for (int i = 2; i < 15; i += 2) {
        const float t = static_cast<float>(i) / kSteps;
        const float x = std::sin(t * 6.6f + 0.5f) * 0.062f * (1.0f - t * 0.25f);
        const float y = 0.115f - t * 0.25f;
        const float side = std::cos(t * 6.6f + 0.5f) > 0.0f ? 1.0f : -1.0f;
        b.plate({{x, y + 0.012f}, {x + side * 0.032f, y + 0.012f}, {x, y - 0.010f}}, 0.006f);
    }
}

// The shape of the head, also used for the cap of hair and the mask.
Vec3 headShape(Vec3 p) {
    if (p.y < 0.0f) {
        // Narrow anime chin that reaches a little forward.
        const float down = -p.y;
        p.x *= 1.0f - 0.44f * down * down;
        p.z = p.z * (1.0f - 0.34f * down) + 0.15f * down * down;
    }
    return p;
}

void buildHead(MeshBuilder& b, Color accent, Color hair, bool mask) {
    const Color shade = mix(hair, rgb(0x5A6AA8), 0.30f);
    // The joint is at the base of the neck.
    b.material(Material::kSkin);
    b.paint(kSkin, 0.10f);
    b.cylinder({0.0f, -0.03f, 0.0f}, 0.13f, 0.050f, 0.046f, 14);
    const Vec3 middle{0.0f, 0.205f, 0.012f};
    const Vec3 radii{0.118f, 0.145f, 0.122f};
    b.ball(middle, radii, 26, 18, true, headShape);
    for (const float side : {-1.0f, 1.0f}) {
        b.place(Mat4::identity());
        b.material(Material::kSkin);
        b.paint(kSkin, 0.10f);
        b.ball({0.116f * side, 0.195f, 0.0f}, {0.018f, 0.034f, 0.024f}, 10, 8);
        // Eye: white, iris in two tones, pupil, shine and a heavy upper lash.
        b.material(Material::kPlain);
        const Mat4 eye = Mat4::translation({0.049f * side, 0.188f, 0.1225f}) *
                         Mat4::rotationY(0.36f * side) * Mat4::scaling({side, 1.0f, 1.0f});
        const auto layer = [&](float depth) { b.place(eye * Mat4::translation({0, 0, depth})); };
        layer(0.0f);
        b.paint(rgb(0xF6F6FC), 0.75f);
        b.plate({{-0.026f, 0.008f}, {-0.020f, -0.012f}, {0.010f, -0.017f}, {0.028f, -0.004f},
                 {0.031f, 0.010f}, {0.004f, 0.017f}},
                0.004f);
        layer(0.0016f);
        b.paint(mix(accent, kInk, 0.45f), 0.8f);
        b.plate(ellipse(0.001f, 0.000f, 0.0135f, 0.0165f, 18), 0.004f);
        layer(0.0028f);
        b.paint(mix(accent, rgb(0xFFFFFF), 0.18f), 0.9f);
        b.plate(ellipse(0.001f, -0.005f, 0.0095f, 0.0095f, 14), 0.004f);
        layer(0.0040f);
        b.paint(kInk, 0.9f);
        b.plate(ellipse(0.001f, 0.001f, 0.0058f, 0.0082f, 12), 0.004f);
        b.plate({{-0.031f, 0.004f}, {-0.004f, 0.0145f}, {0.022f, 0.0135f}, {0.041f, 0.011f},
                 {0.036f, 0.021f}, {0.006f, 0.0235f}, {-0.026f, 0.015f}},
                0.005f);
        b.plate({{0.004f, -0.0175f}, {0.026f, -0.008f}, {0.030f, -0.002f}, {0.022f, -0.0125f}}, 0.003f);
        layer(0.0056f);
        b.paint(rgb(0xFFFFFF), 1.0f);
        b.plate(ellipse(-0.0045f, 0.0070f, 0.0036f, 0.0044f, 8), 0.003f);
        layer(0.0030f);
        b.paint(mix(shade, kInk, 0.52f), 0.4f);
        b.plate({{-0.030f, 0.029f}, {0.010f, 0.041f}, {0.040f, 0.044f}, {0.010f, 0.050f},
                 {-0.030f, 0.037f}},
                0.005f);
    }
    b.place(Mat4::identity());
    if (!mask) {
        // A small nose and a calm smile.
        b.material(Material::kSkin);
        b.paint(kSkin, 0.10f);
        b.ball({0.0f, 0.158f, 0.139f}, {0.008f, 0.013f, 0.011f}, 8, 6);
        b.material(Material::kPlain);
        b.paint(rgb(0x9C4F4A), 0.5f);
        b.tube({{-0.017f, 0.1165f, 0.1295f}, {0.0f, 0.1135f, 0.1345f}, {0.020f, 0.1185f, 0.1290f}}, [](float v) { return 0.0022f + 0.0012f * std::sin(v * 3.14f); }, 5);
    }
    // Black half mask: a slightly larger copy of the face, hidden inside the head elsewhere.
    b.material(Material::kCloth);
    b.paint(rgb(0x22222B));
    const auto cover = [](Vec3 p) {
        const float edge = -0.10f + 0.16f * std::fmax(0.0f, p.z) - 0.10f * std::fabs(p.x);
        const bool covers = p.y < edge && p.z > -0.35f;
        const float nose = std::exp(-(p.x * p.x * 26.0f + (p.y + 0.18f) * (p.y + 0.18f) * 30.0f));
        p = headShape(p) * (covers ? 1.035f : 0.93f);
        p.z += covers ? nose * 0.075f : 0.0f;
        return p;
    };
    if (mask) {
        b.ball(middle, radii, 40, 34, true, cover);
    }

    // Hair: a cap, then layers of locks that lie on the head and flick out at the tips.
    b.material(Material::kHair);
    b.paint(hair);
    b.ball({0.0f, 0.226f, -0.014f}, {0.129f, 0.133f, 0.131f}, 20, 14, true, [](Vec3 p) {
        if (p.z > 0.0f && p.y < 0.50f) {
            p.z *= 0.35f;  // keeps the face free
        }
        return p;
    });
    const Vec3 center{0.0f, 0.215f, -0.010f};
    const auto lock = [&](float around, float from, float to, float flick, float width, Color color) {
        // Angles: around 0 is the front. from and to go down from the top of the head.
        const auto on = [&](float down, float out, float turn) {
            const Vec3 d{std::sin(around + turn) * std::sin(down), std::cos(down),
                         std::cos(around + turn) * std::sin(down)};
            return center + Vec3{d.x * 0.133f, d.y * 0.150f, d.z * 0.139f} * out;
        };
        const float twist = 0.16f;
        const std::vector<Vec3> path = {on(from, 0.86f, 0.0f), on(from + (to - from) * 0.35f, 1.07f, 0.0f),
                                        on(from + (to - from) * 0.68f, 1.10f, twist * 0.4f),
                                        on(to, 1.10f + flick, twist)};
        b.paint(color);
        b.tube(path, [width](float v) { return width * (v < 0.45f ? 0.62f + 0.85f * v : 1.826f * (1.0f - v)); }, 7);
    };
    const auto shadeOf = [hair, shade](int i) {
        return i % 3 == 0 ? shade : (i % 3 == 1 ? hair : mix(hair, shade, 0.45f));
    };
    const auto wild = [](int i) { return std::sin(static_cast<float>(i) * 12.9898f) * 0.5f; };
    // Neck, back and sides first, then upper layers over them.
    for (int i = 0; i < 13; ++i) {
        const float around = 0.95f + static_cast<float>(i) / 12.0f * 4.38f;
        lock(around, 0.95f, 2.12f + wild(i) * 0.26f, 0.10f + wild(i + 5) * 0.16f, 0.034f, shadeOf(i));
    }
    for (int i = 0; i < 13; ++i) {
        const float around = 0.72f + static_cast<float>(i) / 12.0f * 4.84f;
        lock(around + 0.13f, 0.60f, 1.66f + wild(i + 20) * 0.28f, 0.17f + wild(i + 3) * 0.20f, 0.037f,
             shadeOf(i + 1));
    }
    for (int i = 0; i < 12; ++i) {
        const float around = static_cast<float>(i) / 12.0f * 6.2831853f;
        lock(around + 0.2f, 0.16f, 1.10f + wild(i + 40) * 0.22f, 0.24f + wild(i + 9) * 0.22f, 0.038f,
             shadeOf(i + 2));
    }
    // Loose tufts on top.
    for (int i = 0; i < 6; ++i) {
        const float around = static_cast<float>(i) * 1.05f + 0.5f;
        lock(around, 0.02f, 0.52f + wild(i + 60) * 0.20f, 0.36f + wild(i + 13) * 0.18f, 0.030f, shadeOf(i));
    }
    // Fringe over the forehead, parted to one side.
    const float fringe[][3] = {{-0.86f, 1.72f, 0.030f}, {-0.60f, 1.52f, 0.032f}, {-0.36f, 1.62f, 0.032f},
                               {-0.13f, 1.44f, 0.030f}, {0.10f, 1.58f, 0.032f},  {0.34f, 1.46f, 0.031f},
                               {0.58f, 1.60f, 0.031f},  {0.84f, 1.78f, 0.029f}};
    int strand = 0;
    for (const auto& f : fringe) {
        lock(f[0], 0.35f, f[1], 0.045f, f[2], strand++ % 3 == 1 ? shade : hair);
    }
}

void buildChest(MeshBuilder& b, Color cloth, Color accent) {
    // The joint is at the waist.
    b.place(Mat4::identity());
    b.material(Material::kCloth);
    b.paint(cloth);
    b.ball({0.0f, 0.225f, 0.0f}, {0.176f, 0.245f, 0.118f}, 30, 22, true, [](Vec3 p) {
        // Body outline from the waist (y = -1) to the neck (y = 1), with rounded ends.
        const float across = std::sqrt(p.x * p.x + p.z * p.z);
        const float y = p.y;
        float wide = 0.90f + 0.13f * std::sin((y + 1.0f) * 1.15f);
        if (y > 0.42f) {
            wide -= (y - 0.42f) * (y - 0.42f) * 1.55f;
        }
        // Loose cloth hangs in soft folds above the belt.
        const float angle = std::atan2(p.z, p.x);
        wide += std::sin(angle * 5.0f + y * 3.0f) * 0.020f * std::fmax(0.0f, 0.35f - y);
        wide += std::fmax(0.0f, 0.12f - std::fabs(y + 0.72f)) * 0.45f;
        const float round = std::fmin(1.0f, across * 2.3f) / std::fmax(across, 0.001f);
        return Vec3{p.x * wide * round, y, p.z * wide * round};
    });
    // Zip, chest patch and the dragon on the front and the back.
    b.material(Material::kMetal);
    b.place(Mat4::translation({0.018f, 0.225f, 0.1165f}));
    b.paint(rgb(0xB9BECB));
    b.box({0.0f, 0.0f, 0.0f}, {0.008f, 0.34f, 0.010f});
    b.material(Material::kCloth);
    b.place(Mat4::translation({0.100f, 0.325f, 0.1045f}) * Mat4::rotationY(0.42f));
    b.paint(accent);
    b.plate({{-0.018f, 0.022f}, {0.018f, 0.022f}, {0.018f, -0.006f}, {0.0f, -0.024f}, {-0.018f, -0.006f}}, 0.008f);
    dragonMark(b, Mat4::translation({-0.060f, 0.205f, 0.1125f}) * Mat4::rotationY(-0.24f) *
                      Mat4::scaling({-0.92f, 0.95f, 1.0f}), accent);
    dragonMark(b, Mat4::translation({0.0f, 0.190f, -0.1205f}) * Mat4::rotationY(3.14159f) *
                      Mat4::scaling({1.12f, 1.02f, 1.0f}), accent);

    // Hood lying on the shoulders, with a dark inside and two cords.
    b.place(Mat4::identity());
    b.material(Material::kCloth);
    b.paint(accent);
    std::vector<Vec3> collar;
    for (int i = 0; i <= 18; ++i) {
        const float a = 0.50f + static_cast<float>(i) / 18.0f * (6.2831853f - 1.00f);
        const float back = 0.5f - 0.5f * std::cos(a);
        collar.push_back({std::sin(a) * 0.094f, 0.440f + back * 0.030f, std::cos(a) * 0.088f});
    }
    b.tube(collar, [](float v) { return 0.024f + 0.022f * std::sin(v * 3.14159f); }, 12);
    b.ball({0.0f, 0.402f, -0.104f}, {0.098f, 0.074f, 0.052f}, 16, 12);
    b.paint(mix(accent, kInk, 0.45f));
    b.ball({0.0f, 0.436f, -0.092f}, {0.070f, 0.030f, 0.036f}, 12, 8);
    for (const float side : {-1.0f, 1.0f}) {
        b.tube({{0.046f * side, 0.425f, 0.092f}, {0.052f * side, 0.370f, 0.118f}, {0.050f * side, 0.320f, 0.122f}},
               [](float) { return 0.0055f; }, 6);
    }
}

const Color kTrim = rgb(0xE0B24A);

// Upper part of a long coat: open at the neck, two rows of buttons, a collar that stands up.
void buildCoatChest(MeshBuilder& b, Color cloth, Color accent) {
    const Color deep = mix(accent, kInk, 0.45f);
    b.place(Mat4::identity());
    b.material(Material::kCloth);
    b.paint(cloth);
    const auto body = [](Vec3 p) {
        const float across = std::sqrt(p.x * p.x + p.z * p.z);
        const float y = p.y;
        float wide = 0.86f + 0.17f * std::sin((y + 1.0f) * 1.15f);
        if (y > 0.42f) {
            wide -= (y - 0.42f) * (y - 0.42f) * 1.55f;
        }
        const float round = std::fmin(1.0f, across * 2.3f) / std::fmax(across, 0.001f);
        return Vec3{p.x * wide * round, y, p.z * wide * round};
    };
    b.ball({0.0f, 0.225f, 0.0f}, {0.176f, 0.245f, 0.118f}, 30, 22, true, body);
    // Black shirt with an open neck.
    b.paint(rgb(0x1A1A22));
    b.place(Mat4::translation({0.0f, 0.340f, 0.1015f}) * Mat4::rotationX(-0.20f));
    b.plate({{-0.052f, 0.110f}, {0.0f, -0.075f}, {0.052f, 0.110f}}, 0.024f);
    b.material(Material::kSkin);
    b.paint(kSkin, 0.10f);
    b.place(Mat4::translation({0.0f, 0.385f, 0.1005f}) * Mat4::rotationX(-0.24f));
    b.plate({{-0.026f, 0.065f}, {0.0f, -0.035f}, {0.026f, 0.065f}}, 0.024f);
    b.material(Material::kCloth);
    for (const float side : {-1.0f, 1.0f}) {
        // Wide lapels with a gold line.
        const Mat4 place = Mat4::translation({0.052f * side, 0.335f, 0.1100f}) * Mat4::rotationY(0.34f * side) * Mat4::rotationX(-0.17f) *
                           Mat4::scaling({side, 1.0f, 1.0f});
        const auto lapel = [&](float grow, float depth, Color color) {
            b.place(place * Mat4::translation({0.0f, 0.0f, depth}));
            b.paint(color);
            b.plate({{-0.022f - grow, 0.112f + grow}, {0.030f + grow, 0.100f + grow}, {0.062f + grow, 0.040f}, {0.034f + grow, 0.028f}, {0.044f + grow, 0.012f},
                     {-0.050f - grow, -0.118f - grow}}, 0.012f);
        };
        lapel(0.0045f, -0.002f, kTrim);
        lapel(0.0f, 0.002f, deep);
        // Buttons.
        b.material(Material::kMetal);
        b.paint(kTrim);
        for (int i = 0; i < 3; ++i) {
            const float y = 0.205f - 0.055f * static_cast<float>(i);
            b.place(Mat4::translation({(0.062f - 0.006f * static_cast<float>(i)) * side, y, 0.1085f}) * Mat4::rotationX(1.5707963f));
            b.cylinder({0.0f, -0.004f, 0.0f}, 0.014f, 0.0105f, 0.0085f, 10);
        }
        b.material(Material::kCloth);
    }
    // Seam in the middle and a star on the back.
    b.place(Mat4::translation({0.0f, 0.150f, 0.1145f}));
    b.paint(mix(cloth, accent, 0.35f));
    b.box({-0.012f, 0.0f, 0.0f}, {0.004f, 0.19f, 0.006f});
    b.paint(kTrim);
    for (int k = 0; k < 4; ++k) {
        const float a = static_cast<float>(k) * 1.5707963f;
        const auto at = [](float turn, float r) { return Point2{std::sin(turn) * r, std::cos(turn) * r}; };
        b.place(Mat4::translation({0.0f, 0.285f, -0.1185f}) * Mat4::rotationY(3.14159f));
        b.plate({{0.0f, 0.0f}, at(a + 0.7854f, 0.016f), at(a, k % 2 == 0 ? 0.072f : 0.046f), at(a - 0.7854f, 0.016f)}, 0.007f);
    }
    // Collar: high at the back, open in front.
    b.place(Mat4::identity());
    for (int layer = 0; layer < 2; ++layer) {
        b.paint(layer == 0 ? deep : kTrim);
        std::vector<Vec3> collar;
        for (int i = 0; i <= 18; ++i) {
            const float a = 0.62f + static_cast<float>(i) / 18.0f * (6.2831853f - 1.24f);
            const float back = 0.5f - 0.5f * std::cos(a);
            collar.push_back({std::sin(a) * (0.082f + 0.006f * static_cast<float>(layer)), 0.438f + back * 0.030f + 0.036f * static_cast<float>(layer),
                              std::cos(a) * 0.080f - 0.006f});
        }
        b.tube(collar, [layer](float) { return layer == 0 ? 0.031f : 0.0065f; }, 10);
    }
}

void buildCoatUpperArm(MeshBuilder& b, Color cloth, Color accent, const Mat4& mirror) {
    b.material(Material::kCloth);
    b.paint(cloth);
    b.ball({0.0f, -0.105f, 0.0f}, {0.066f, 0.170f, 0.069f}, 18, 14, true, [](Vec3 p) {
        const float across = std::sqrt(p.x * p.x + p.z * p.z);
        const float wide = p.y > 0.3f ? std::sqrt(std::fmax(0.0f, 1.0f - (p.y - 0.3f) * (p.y - 0.3f) * 2.0f)) : 0.96f;
        const float round = std::fmin(1.0f, across * 2.6f) / std::fmax(across, 0.001f);
        return Vec3{p.x * wide * round, p.y, p.z * wide * round};
    });
    // Shoulder board with gold edges and short fringes.
    b.material(Material::kMetal);
    b.place(mirror * Mat4::translation({0.018f, 0.052f, 0.0f}) * Mat4::rotationZ(-0.42f));
    b.paint(kTrim);
    b.box({0.0f, 0.0f, 0.0f}, {0.112f, 0.016f, 0.100f}, 0.94f, 0.94f);
    b.paint(mix(accent, kInk, 0.45f));
    b.box({0.0f, 0.009f, 0.0f}, {0.090f, 0.012f, 0.076f});
    b.paint(kTrim);
    b.box({0.020f, 0.017f, 0.0f}, {0.026f, 0.010f, 0.026f});
    for (int i = 0; i < 6; ++i) {
        b.box({0.054f, -0.020f, -0.040f + 0.016f * static_cast<float>(i)}, {0.009f, 0.034f, 0.010f});
    }
    b.place(mirror);
}

void buildCoatForearm(MeshBuilder& b, Color cloth, Color accent) {
    const Color deep = mix(accent, kInk, 0.45f);
    b.material(Material::kCloth);
    b.paint(cloth);
    b.ball({0.0f, 0.0f, 0.0f}, {0.058f, 0.050f, 0.060f}, 14, 8);
    b.cylinder({0.0f, -0.075f, 0.0f}, 0.085f, 0.061f, 0.057f, 16);
    // Rolled sleeve with a gold line, then the bare arm.
    b.paint(deep);
    b.cylinder({0.0f, -0.118f, 0.0f}, 0.052f, 0.064f, 0.063f, 16);
    b.paint(kTrim);
    b.cylinder({0.0f, -0.074f, 0.0f}, 0.008f, 0.0655f, 0.0650f, 16);
    b.material(Material::kSkin);
    b.paint(kSkin, 0.10f);
    b.cylinder({0.0f, -0.250f, 0.0f}, 0.150f, 0.029f, 0.040f, 14);
    b.ball({0.0f, -0.268f, 0.004f}, {0.024f, 0.040f, 0.036f}, 12, 8);
    for (int i = 0; i < 4; ++i) {
        const float z = 0.030f - static_cast<float>(i) * 0.0175f;
        const float low = i == 0 || i == 3 ? 0.004f : 0.0f;
        b.tube({{0.004f, -0.292f + low, z}, {-0.006f, -0.318f + low, z}, {-0.026f, -0.316f + low, z}, {-0.030f, -0.296f + low, z}},
               [](float v) { return 0.0088f - 0.0014f * v; }, 7);
    }
    b.tube({{-0.004f, -0.262f, 0.034f}, {-0.018f, -0.284f, 0.046f}, {-0.030f, -0.300f, 0.040f}},
           [](float v) { return 0.0098f - 0.002f * v; }, 7);
}

// A quarter of the coat below the belt, from one angle to another. 0 is the front, positive is left.
void buildCoatTail(MeshBuilder& b, float from, float to, float length, Color cloth, Color accent) {
    constexpr int kAcross = 7;
    constexpr int kDown = 8;
    b.material(Material::kCloth);
    const auto at = [&](int i, int k, float inside) {
        const float u = static_cast<float>(i) / kAcross;
        const float v = static_cast<float>(k) / kDown;
        const float a = from + (to - from) * u;
        const float fold = 0.010f * v * std::sin(u * 12.5f);
        // Goes out over the hips at once, so the legs never come through.
        const float wide = 1.0f + 0.50f * std::pow(v, 1.15f) + 0.24f * (1.0f - std::exp(-v * 16.0f));
        // The hem is lowest at the outer corners.
        const float low = length * (1.0f - 0.10f * std::fabs(u - 0.5f));
        return Vec3{std::sin(a) * (0.171f * wide + fold - inside), 0.030f - low * v, std::cos(a) * (0.124f * wide + 0.02f * v + fold - inside)};
    };
    for (int k = 0; k < kDown; ++k) {
        // White above, violet at the hem like the evening sky.
        const float v = (static_cast<float>(k) + 0.5f) / kDown;
        const Color outside = mix(cloth, accent, std::fmax(0.0f, v - 0.45f) * 1.35f);
        for (int i = 0; i < kAcross; ++i) {
            b.paint(outside);
            b.quad(at(i, k, 0.0f), at(i, k + 1, 0.0f), at(i + 1, k + 1, 0.0f), at(i + 1, k, 0.0f));
            b.paint(mix(accent, kInk, 0.55f));
            b.quad(at(i + 1, k, 0.008f), at(i + 1, k + 1, 0.008f), at(i, k + 1, 0.008f), at(i, k, 0.008f));
        }
        for (const int i : {0, kAcross}) {
            // Gold along the edges.
            b.paint(kTrim);
            const Vec3 a = at(i, k, -0.002f);
            const Vec3 c = at(i, k + 1, -0.002f);
            b.tube({a, c}, [](float) { return 0.0048f; }, 5);
        }
    }
}

void buildBoot(MeshBuilder& b, Color accent) {
    b.material(Material::kCloth);
    b.paint(rgb(0x1B1B23));
    b.ball({0.0f, -0.060f, 0.0f}, {0.080f, 0.110f, 0.084f}, 18, 12);
    b.cylinder({0.0f, -0.380f, 0.0f}, 0.270f, 0.054f, 0.070f, 18);
    b.material(Material::kMetal);
    b.paint(kTrim);
    b.cylinder({0.0f, -0.128f, 0.0f}, 0.012f, 0.0730f, 0.0740f, 18);
    b.box({0.0f, -0.108f, 0.072f}, {0.030f, 0.050f, 0.012f}, 0.5f, 1.0f);
    b.paint(mix(accent, kInk, 0.3f));
    b.cylinder({0.0f, -0.330f, 0.0f}, 0.020f, 0.0590f, 0.0600f, 16);
}

void buildUpperArm(MeshBuilder& b, Color cloth, Color accent) {
    b.material(Material::kCloth);
    b.paint(cloth);
    // One loose sleeve from the shoulder down, wider at the end.
    b.ball({0.0f, -0.100f, 0.0f}, {0.070f, 0.160f, 0.072f}, 18, 14, true, [](Vec3 p) {
        const float across = std::sqrt(p.x * p.x + p.z * p.z);
        const float wide = p.y > 0.3f ? std::sqrt(std::fmax(0.0f, 1.0f - (p.y - 0.3f) * (p.y - 0.3f) * 2.0f))
                                      : 0.96f + 0.05f * std::sin(p.y * 6.0f);
        const float round = std::fmin(1.0f, across * 2.6f) / std::fmax(across, 0.001f);
        return Vec3{p.x * wide * round, p.y, p.z * wide * round};
    });
    b.paint(accent);
    b.cylinder({0.0f, -0.266f, 0.0f}, 0.030f, 0.0715f, 0.0705f, 18);
    // Emblem on the outside.
    b.material(Material::kCloth);
    b.box({0.064f, -0.095f, 0.0f}, {0.012f, 0.052f, 0.044f}, 0.8f, 0.8f);
    b.material(Material::kSkin);
    b.paint(kSkin, 0.10f);
    b.cylinder({0.0f, -0.285f, 0.0f}, 0.060f, 0.040f, 0.044f, 14);
}

void buildForearm(MeshBuilder& b, Color accent) {
    b.material(Material::kSkin);
    b.paint(kSkin, 0.10f);
    b.ball({0.0f, 0.0f, 0.0f}, {0.0415f, 0.0415f, 0.0415f}, 12, 8);
    b.cylinder({0.0f, -0.120f, 0.0f}, 0.120f, 0.038f, 0.0415f, 14);
    // Arm guard: dark leather, a raised plate and two straps.
    b.material(Material::kCloth);
    b.paint(kGlove);
    b.cylinder({0.0f, -0.240f, 0.0f}, 0.155f, 0.034f, 0.0455f, 16);
    b.material(Material::kMetal);
    b.paint(rgb(0x383A46));
    b.box({0.030f, -0.165f, 0.006f}, {0.030f, 0.115f, 0.050f}, 1.15f, 1.1f);
    b.material(Material::kCloth);
    b.paint(accent);
    b.cylinder({0.0f, -0.128f, 0.0f}, 0.012f, 0.0440f, 0.0446f, 16);
    b.cylinder({0.0f, -0.216f, 0.0f}, 0.012f, 0.0372f, 0.0380f, 16);
    // Hand: palm, four curled fingers and the thumb.
    b.paint(kGlove);
    b.ball({0.0f, -0.268f, 0.004f}, {0.024f, 0.040f, 0.036f}, 12, 8);
    b.material(Material::kSkin);
    b.paint(kSkin, 0.10f);
    for (int i = 0; i < 4; ++i) {
        const float z = 0.030f - static_cast<float>(i) * 0.0175f;
        const float low = i == 0 || i == 3 ? 0.004f : 0.0f;
        b.tube({{0.004f, -0.292f + low, z}, {-0.006f, -0.318f + low, z}, {-0.026f, -0.316f + low, z},
                {-0.030f, -0.296f + low, z}},
               [](float v) { return 0.0088f - 0.0014f * v; }, 7);
    }
    b.tube({{-0.004f, -0.262f, 0.034f}, {-0.018f, -0.284f, 0.046f}, {-0.030f, -0.300f, 0.040f}},
           [](float v) { return 0.0098f - 0.002f * v; }, 7);
}

void buildThigh(MeshBuilder& b, Color cloth, Color accent, bool pocket) {
    b.material(Material::kCloth);
    b.paint(cloth);
    // Loose trousers with folds that get deeper towards the knee.
    b.ball({0.0f, -0.205f, 0.0f}, {0.102f, 0.270f, 0.106f}, 20, 18, true, [](Vec3 p) {
        const float across = std::sqrt(p.x * p.x + p.z * p.z);
        const float down = (1.0f - p.y) * 0.5f;
        float wide = 1.0f - 0.13f * down;
        wide += 0.026f * std::sin(p.y * 9.0f + std::atan2(p.z, p.x) * 2.0f) * down;
        const float round = std::fmin(1.0f, across * 2.2f) / std::fmax(across, 0.001f);
        return Vec3{p.x * wide * round, p.y, p.z * wide * round};
    });
    if (!pocket) {
        return;
    }
    // Cargo pocket with a flap, and a strap with a buckle.
    b.box({0.092f, -0.275f, 0.0f}, {0.040f, 0.140f, 0.112f}, 0.92f, 0.94f);
    b.paint(mix(cloth, rgb(0xFFFFFF), 0.10f));
    b.box({0.096f, -0.212f, 0.0f}, {0.042f, 0.036f, 0.118f});
    b.paint(accent);
    b.cylinder({0.0f, -0.150f, 0.0f}, 0.020f, 0.1015f, 0.1025f, 20);
    b.material(Material::kMetal);
    b.paint(rgb(0x9AA0AE));
    b.box({0.045f, -0.140f, 0.094f}, {0.030f, 0.028f, 0.014f});
}

void buildShin(MeshBuilder& b, Color cloth) {
    b.material(Material::kCloth);
    b.paint(cloth);
    b.ball({0.0f, -0.135f, 0.0f}, {0.088f, 0.200f, 0.092f}, 20, 18, true, [](Vec3 p) {
        // Wide at the knee, gathered into a cuff above the shoe.
        const float across = std::sqrt(p.x * p.x + p.z * p.z);
        const float down = (1.0f - p.y) * 0.5f;
        float wide = 1.0f - 0.36f * std::pow(down, 3.2f);
        wide += 0.045f * std::sin(p.y * 13.0f + std::atan2(p.z, p.x)) * down * (1.2f - down);
        const float round = std::fmin(1.0f, across * 2.2f) / std::fmax(across, 0.001f);
        return Vec3{p.x * wide * round, p.y, p.z * wide * round};
    });
    b.cylinder({0.0f, -0.350f, 0.0f}, 0.050f, 0.053f, 0.060f, 16);
}

void buildFoot(MeshBuilder& b, Color accent, const Mat4& mirror) {
    // The model is made at the end of the shin and moved up, so it turns around the ankle.
    const Mat4 up = mirror * Mat4::translation({0.0f, kShin, 0.0f});
    b.place(up);
    b.material(Material::kCloth);
    // High sneaker: sock, padded collar, dark body, colored panels, laces and a dark sole.
    const Color body = rgb(0x24242E);
    b.paint(accent);
    b.cylinder({0.0f, -0.372f, 0.0f}, 0.030f, 0.050f, 0.051f, 16);
    b.paint(body);
    b.cylinder({0.0f, -0.430f, -0.004f}, 0.070f, 0.051f, 0.054f, 16);
    b.ball({0.0f, -0.436f, 0.046f}, {0.051f, 0.050f, 0.112f}, 20, 12, true, [](Vec3 p) {
        // Low over the toes, high at the ankle.
        if (p.y > 0.0f) {
            p.y *= 1.0f - 0.38f * std::fmax(0.0f, p.z);
        }
        p.y = std::fmax(p.y, -0.42f);
        return p;
    });
    b.paint(accent);
    b.cylinder({0.0f, -0.368f, -0.004f}, 0.014f, 0.0565f, 0.0555f, 16);
    b.ball({0.0f, -0.444f, 0.118f}, {0.045f, 0.030f, 0.042f}, 14, 8, true, [](Vec3 p) {
        p.y = std::fmax(p.y, -0.40f);
        return p;
    });
    b.ball({0.0f, -0.436f, -0.040f}, {0.047f, 0.034f, 0.034f}, 12, 8);
    b.paint(mix(accent, rgb(0x16161E), 0.35f));
    for (int i = 0; i < 4; ++i) {
        const float t = static_cast<float>(i);
        b.place(up);
        b.box({0.0f, -0.378f - t * 0.0125f, 0.050f + t * 0.0150f}, {0.044f, 0.007f, 0.012f});
    }
    const auto sole = [&](float grow, float bottom, float height, Color color) {
        std::vector<Point2> outline;
        for (int i = 0; i < 22; ++i) {
            const float a = static_cast<float>(i) / 22.0f * 6.2831853f;
            const float along = std::sin(a);
            // Wider at the ball of the foot than at the heel.
            const float wide = 0.047f + 0.008f * along;
            outline.push_back({std::cos(a) * (wide + grow), -(0.044f + along * (0.114f + grow))});
        }
        b.place(up * Mat4::translation({0.0f, bottom + height * 0.5f, 0.0f}) * Mat4::rotationX(-1.5707963f));
        b.paint(color);
        b.plate(outline, height);
        b.place(up);
    };
    sole(0.004f, -0.481f, 0.022f, rgb(0x17171E));
    sole(0.002f, -0.459f, 0.007f, mix(accent, rgb(0x17171E), 0.30f));
}

}  // namespace

namespace {

// Far away nobody sees more than this: about a twentieth of the triangles.
void buildFarPart(MeshBuilder& b, int part, Color cloth, Color accent, Color trousers, Color hair) {
    const auto limb = [&b](float length, float top, float bottom, Color color) {
        b.paint(color);
        b.cylinder({0.0f, -length, 0.0f}, length, bottom, top, 6);
    };
    b.material(Material::kPlain);
    switch (part) {
        case 0:
            b.paint(trousers);
            b.ball({0.0f, -0.03f, 0.0f}, {0.170f, 0.11f, 0.125f}, 8, 6);
            break;
        case 1:
            b.paint(cloth);
            b.ball({0.0f, 0.225f, 0.0f}, {0.205f, 0.245f, 0.13f}, 10, 8);
            b.paint(accent);
            b.ball({0.0f, 0.42f, -0.02f}, {0.115f, 0.06f, 0.11f}, 8, 5);
            break;
        case 2:
            b.paint(kSkin);
            b.ball({0.0f, 0.16f, 0.02f}, {0.095f, 0.12f, 0.10f}, 8, 6);
            b.paint(rgb(0x22222B));
            b.ball({0.0f, 0.12f, 0.035f}, {0.090f, 0.07f, 0.092f}, 8, 5);
            b.paint(hair);
            b.ball({0.0f, 0.225f, -0.014f}, {0.145f, 0.135f, 0.145f}, 9, 7);
            break;
        case 3: limb(0.27f, 0.066f, 0.068f, cloth); break;
        case 4:
            limb(0.24f, 0.042f, 0.036f, rgb(0x2A2A34));
            b.paint(kSkin);
            b.ball({0.0f, -0.28f, 0.0f}, {0.035f, 0.045f, 0.040f}, 6, 5);
            break;
        case 5: limb(kThigh, 0.100f, 0.078f, trousers); break;
        case 6: limb(kShin, 0.080f, 0.055f, trousers); break;
        case 7:
            b.paint(accent);
            b.box({0.0f, -0.045f, 0.045f}, {0.10f, 0.10f, 0.23f}, 0.8f, 0.7f);
            break;
        default: break;
    }
}

}  // namespace

void Hero::buildFar(const Item& outfit, Color hair) {
    const Color trousers = mix(outfit.main, rgb(0x14141C), 0.45f);
    constexpr std::pair<Part, int> kParts[] = {
        {kHips, 0}, {kChest, 1}, {kHead, 2}, {kUpperArmLeft, 3}, {kUpperArmRight, 3}, {kForearmLeft, 4},
        {kForearmRight, 4}, {kThighLeft, 5}, {kThighRight, 5}, {kShinLeft, 6}, {kShinRight, 6},
        {kFootLeft, 7}, {kFootRight, 7}};
    for (const auto& [part, shape] : kParts) {
        MeshBuilder builder;
        buildFarPart(builder, shape, outfit.main, outfit.accent, trousers, hair);
        parts_[part].upload(builder);
    }
    far_ = true;
}

void Hero::build(const Item& outfit, const Item& blade, Color hair) {
    far_ = false;
    coat_ = std::string_view(outfit.id) == "captain";
    const Color cloth = outfit.main;
    const Color accent = outfit.accent;
    const Color trousers = coat_ ? rgb(0x1A1A22) : mix(cloth, rgb(0x14141C), 0.45f);
    bladeLight_ = blade.accent.toVec3();

    const auto make = [this](Part part, const auto& build) {
        MeshBuilder builder;
        build(builder);
        parts_[part].upload(builder);
    };
    make(kHead, [&](MeshBuilder& b) { buildHead(b, accent, hair, !coat_); });
    make(kChest, [&](MeshBuilder& b) {
        if (coat_) {
            buildCoatChest(b, cloth, accent);
        } else {
            buildChest(b, cloth, accent);
        }
    });
    make(kHips, [&](MeshBuilder& b) {
        b.material(Material::kCloth);
        b.paint(trousers);
        b.ball({0.0f, -0.030f, 0.0f}, {0.168f, 0.105f, 0.122f}, 20, 12);
        // Hem of the jacket, the belt with its buckle and a hanging strap.
        b.paint(cloth);
        b.ball({0.0f, 0.030f, 0.0f}, {0.172f, 0.052f, 0.124f}, 22, 8);
        b.paint(accent);
        b.ball({0.0f, -0.004f, 0.0f}, {0.1735f, 0.030f, 0.1265f}, 22, 6, true, [](Vec3 p) {
            const float across = std::sqrt(p.x * p.x + p.z * p.z);
            const float round = std::fmin(1.0f, across * 3.0f) / std::fmax(across, 0.001f);
            return Vec3{p.x * round, p.y, p.z * round};
        });
        b.box({-0.120f, -0.105f, 0.085f}, {0.022f, 0.190f, 0.012f});
        b.material(Material::kMetal);
        b.paint(rgb(0xAEB4C2));
        b.box({0.0f, -0.004f, 0.128f}, {0.052f, 0.040f, 0.016f});
        b.box({-0.120f, -0.190f, 0.086f}, {0.028f, 0.020f, 0.016f});
    });
    // The right side is a mirror of the left.
    for (int side = 0; side < 2; ++side) {
        const Mat4 mirror = Mat4::scaling({side == 0 ? 1.0f : -1.0f, 1.0f, 1.0f});
        const auto pair = [&](Part left, const auto& build) {
            make(static_cast<Part>(left + side), [&](MeshBuilder& b) {
                b.place(mirror);
                build(b);
            });
        };
        pair(kUpperArmLeft, [&](MeshBuilder& b) {
            if (coat_) {
                buildCoatUpperArm(b, cloth, accent, mirror);
            } else {
                buildUpperArm(b, cloth, accent);
            }
        });
        pair(kForearmLeft, [&](MeshBuilder& b) {
            if (coat_) {
                buildCoatForearm(b, cloth, accent);
            } else {
                buildForearm(b, accent);
            }
        });
        pair(kThighLeft, [&](MeshBuilder& b) { buildThigh(b, trousers, accent, !coat_); });
        pair(kShinLeft, [&](MeshBuilder& b) {
            if (coat_) {
                buildBoot(b, accent);
            } else {
                buildShin(b, trousers);
            }
        });
        pair(kFootLeft, [&](MeshBuilder& b) { buildFoot(b, coat_ ? rgb(0x2A2A34) : accent, mirror); });
        if (coat_) {
            const float s = side == 0 ? 1.0f : -1.0f;
            const auto tail = [&](Part left, float from, float to, float length) {
                make(static_cast<Part>(left + side), [&](MeshBuilder& b) { buildCoatTail(b, std::fmin(from * s, to * s), std::fmax(from * s, to * s), length, cloth, accent); });
            };
            tail(kTailFrontLeft, 0.42f, 1.62f, 0.60f);
            tail(kTailBackLeft, 1.60f, 3.12f, 0.66f);
        }
    }
    make(kScarf, [&](MeshBuilder& b) {
        // One tail of cloth. It is drawn twice and moves in the wind.
        b.material(Material::kCloth);
        b.paint(accent);
        b.place(Mat4::rotationX(1.5707963f));
        b.plate({{-0.030f, 0.0f}, {0.030f, 0.0f}, {0.046f, 0.20f}, {0.040f, 0.40f},
                 {0.052f, 0.56f}, {0.012f, 0.50f}, {-0.034f, 0.58f}, {-0.030f, 0.36f},
                 {-0.044f, 0.18f}},
                0.010f);
    });
    // Blade: the hand holds y = 0, the edge points up.
    make(kHilt, [&](MeshBuilder& b) {
        b.material(Material::kMetal);
        b.paint(blade.main);
        b.cylinder({0.0f, -0.13f, 0.0f}, 0.26f, 0.017f, 0.017f, 8);
        b.paint(rgb(0xE8C15A));
        b.box({0.0f, 0.138f, 0.0f}, {0.100f, 0.018f, 0.050f}, 0.8f, 0.8f);
        b.ball({0.0f, -0.140f, 0.0f}, {0.021f, 0.018f, 0.021f}, 8, 6);
        b.paint(blade.accent);
        for (int i = 0; i < 4; ++i) {
            b.cylinder({0.0f, -0.090f + static_cast<float>(i) * 0.052f, 0.0f}, 0.012f, 0.0195f,
                       0.0195f, 8);
        }
        b.paint(rgb(0x24242E));
        b.plate({{-0.026f, 0.146f}, {-0.004f, 0.146f}, {0.006f, 0.70f}, {0.050f, 1.02f},
                 {0.012f, 0.98f}, {-0.018f, 0.70f}},
                0.016f);
    });
    make(kEdge, [&](MeshBuilder& b) {
        b.paintGlowing(mix(blade.accent, rgb(0xFFFFFF), 0.12f));
        b.plate({{-0.006f, 0.150f}, {0.022f, 0.150f}, {0.030f, 0.70f}, {0.066f, 1.06f},
                 {0.032f, 0.98f}, {0.004f, 0.70f}},
                0.009f);
    });
}

void Hero::destroy() {
    for (Mesh& part : parts_) {
        part.destroy();
    }
}

namespace {

struct Joints {
    Mat4 hips;
    Mat4 chest;
    Mat4 head;
};

Joints jointsOf(const Mat4& place, const HeroPose& pose) {
    Joints j;
    j.hips = place * Mat4::translation(pose.hips) * Mat4::rotationY(pose.hipTurn) *
             Mat4::rotationX(pose.hipsLean) * Mat4::rotationZ(pose.roll);
    j.chest = j.hips * Mat4::translation({0.0f, 0.045f, 0.0f}) *
              Mat4::rotationY(pose.spineTurn - pose.hipTurn) * Mat4::rotationZ(pose.sideLean) *
              Mat4::rotationX(pose.spineLean) *
              Mat4::scaling({1.0f, 1.0f + pose.breath * 0.012f, 1.0f});
    j.head = j.chest * Mat4::translation({0.0f, 0.448f, 0.004f}) * Mat4::rotationY(pose.headTurn) *
             Mat4::rotationX(pose.headNod) * Mat4::scaling({1.16f, 1.16f, 1.16f});
    return j;
}

Mat4 turnOnly(Mat4 m) {
    m.m[12] = m.m[13] = m.m[14] = 0.0f;
    return m;
}

// What happens while the magazine is changed, by time from 0 to 1.
struct Reload {
    float lift = 0.0f;    // 1: held up beside the head
    float tip = 0.0f;     // muzzle up
    float twist = 0.0f;   // turned around the barrel
    float spin = 0.0f;    // around the hand
    Vec3 hand;            // the other hand, seen from the weapon
    float belt = 0.0f;    // 1: that hand is at the belt
    bool magazine = true;
    Mat4 magazinePlace = Mat4::identity();
    bool dropped = false;  // the empty one flies away
    Mat4 droppedPlace = Mat4::identity();
};

float smooth(float from, float to, float at) {
    const float t = std::fmin(1.0f, std::fmax(0.0f, (at - from) / (to - from)));
    return t * t * (3.0f - 2.0f * t);
}

Reload reloadAt(const HeroPose& pose) {
    Reload r;
    const bool rifle = pose.held == HeroPose::Held::kRifle;
    const Vec3 rest = rifle ? GearModels::kRifleFront : Vec3{0.026f, -0.045f, 0.004f};
    r.hand = rest;
    const float t = pose.reload;
    if (t <= 0.0f || t >= 1.0f) {
        return r;
    }
    const Vec3 well = rifle ? Vec3{0.012f, -0.115f, 0.120f} : Vec3{0.012f, -0.105f, -0.045f};
    const Vec3 bolt = rifle ? Vec3{0.034f, 0.105f, 0.060f} : Vec3{0.012f, 0.082f, -0.010f};
    const float up = smooth(0.0f, 0.10f, t) * (1.0f - smooth(0.86f, 1.0f, t));
    r.lift = up;
    r.tip = (rifle ? 0.86f : 0.62f) * up;
    r.twist = (pose.reloadStyle == 1 ? -0.55f : 0.40f) * up;
    // The hand: to the magazine, away with it, to the belt, back with a new one, to the bolt.
    const float outEnd = pose.reloadStyle == 1 ? 0.18f : 0.27f;
    const float there = smooth(0.02f, 0.12f, t);
    const float home = smooth(0.84f, 0.97f, t);
    r.hand = mix(rest, well, there);
    r.belt = smooth(outEnd, 0.40f, t) * (1.0f - smooth(0.44f, 0.60f, t));
    const float out = smooth(0.12f, outEnd + 0.03f, t);
    const float back = smooth(0.50f, 0.64f, t);
    const Vec3 away{0.0f, -0.17f, 0.02f};
    if (t < 0.42f) {
        if (pose.reloadStyle == 1) {
            // A flick of the wrist throws the empty one out to the side.
            r.twist -= 0.75f * smooth(0.08f, 0.15f, t) * (1.0f - smooth(0.17f, 0.28f, t));
            const float fly = std::fmax(0.0f, t - 0.14f) * (rifle ? 2.1f : 1.4f);
            r.magazine = fly <= 0.0f;
            r.dropped = fly > 0.0f;
            r.droppedPlace = Mat4::translation({-1.5f * fly, -0.6f * fly - 4.2f * fly * fly, 0.35f * fly}) *
                             Mat4::rotationZ(fly * 13.0f) * Mat4::rotationX(fly * 5.0f);
        } else {
            r.hand = r.hand + away * out;
            r.magazinePlace = Mat4::translation(away * out);
            // Falls from the hand on the way to the belt.
            const float fall = std::fmax(0.0f, t - outEnd) * (rifle ? 2.1f : 1.4f);
            r.magazine = fall <= 0.0f;
            r.dropped = fall > 0.0f;
            r.droppedPlace = Mat4::translation(away + Vec3{0.25f * fall, -0.5f * fall - 4.9f * fall * fall, 0.0f}) *
                             Mat4::rotationX(fall * 6.0f);
        }
    } else if (t < 0.66f) {
        r.hand = mix(well + away, well, back);
        r.magazine = t > 0.50f;
        r.magazinePlace = Mat4::translation(away * (1.0f - back));
        r.tip += 0.10f * smooth(0.60f, 0.64f, t);
    } else {
        // A slap from below, then the bolt.
        const float slap = std::sin(smooth(0.64f, 0.72f, t) * 3.14159f);
        const float pull = smooth(0.70f, 0.77f, t);
        const float drag = smooth(0.77f, 0.83f, t) * (1.0f - smooth(0.83f, 0.86f, t));
        r.hand = mix(mix(well + Vec3{0.0f, -0.05f * slap, 0.0f}, bolt, pull) + Vec3{0.0f, 0.0f, -0.075f * drag}, rest, home);
        r.tip += 0.10f * (1.0f - smooth(0.66f, 0.72f, t)) + 0.06f * drag;
        if (pose.reloadStyle == 2) {
            // Once around the finger before it is ready again.
            r.spin = -6.2831853f * smooth(0.70f, 0.94f, t);
            r.belt = 0.45f * smooth(0.68f, 0.74f, t) * (1.0f - home);
        }
    }
    return r;
}

// Place of the held weapon: across the body when carried, at the shoulder when aimed.
Mat4 weaponPlace(const Mat4& place, const Joints& joints, const HeroPose& pose) {
    const bool rifle = pose.held == HeroPose::Held::kRifle;
    const float r = pose.ready;
    const Vec3 carried = joints.chest.transformPoint(rifle ? Vec3{-0.120f, 0.175f, 0.235f}
                                                           : Vec3{-0.060f, 0.170f, 0.270f});
    const Vec3 aimed = joints.chest.transformPoint(rifle ? Vec3{-0.105f, 0.365f, 0.250f}
                                                         : Vec3{-0.055f, 0.390f, 0.400f});
    const Mat4 body = turnOnly(place);
    const Vec3 back = body.transformDirection({0.0f, std::sin(pose.aimPitch), std::cos(pose.aimPitch)}) *
                      (-0.045f * pose.kick);
    // Changing the magazine lifts and turns the weapon.
    const Reload reload = reloadAt(pose);
    const float busy = reload.lift;
    const float down = (rifle ? 0.62f : 0.80f) * (1.0f - r) * (1.0f - busy);
    const float across = (rifle ? 0.95f : 0.35f) * (1.0f - r) * (1.0f - busy) - 0.55f * busy;
    const float swing = std::sin(std::fmin(1.0f, -reload.spin / 6.2831853f) * 3.14159f);
    // It comes up beside the head, where it can be seen from behind too.
    const Vec3 raised = joints.chest.transformPoint(rifle ? Vec3{-0.330f, 0.360f, 0.255f} : Vec3{-0.330f, 0.430f, 0.300f});
    const Vec3 forward = body.transformDirection({-0.10f * swing, 0.02f * swing, 0.14f * swing});
    return Mat4::translation(mix(mix(carried, aimed, r), raised, busy) + back + forward) * body *
           Mat4::rotationY(across + pose.spineTurn * (1.0f - r)) *
           Mat4::rotationX(down - pose.aimPitch * r - pose.kick * 0.07f - reload.tip + reload.spin) *
           Mat4::rotationZ(reload.twist);
}

// Bends an arm so that the hand reaches the target. pole says where the elbow points.
void reachFor(Vec3 shoulder, Vec3 target, Vec3 pole, Mat4* upper, Mat4* fore) {
    constexpr float kFore = 0.285f;
    const Vec3 way = target - shoulder;
    const float distance = std::fmin(std::fmax(length(way), 0.12f), kUpperArm + kFore - 0.004f);
    const Vec3 to = normalize(way);
    const Vec3 bend = normalize(pole - to * dot(pole, to), {0.0f, -1.0f, 0.0f});
    const float cosine = (kUpperArm * kUpperArm + distance * distance - kFore * kFore) /
                         (2.0f * kUpperArm * distance);
    const float along = std::fmin(1.0f, std::fmax(-1.0f, cosine));
    const Vec3 elbow = shoulder + (to * along + bend * std::sqrt(1.0f - along * along)) * kUpperArm;
    const auto limb = [&](Vec3 from, Vec3 end) {
        // The arm models hang down along -y.
        const Vec3 y = normalize(from - end);
        const Vec3 z = normalize(bend * -1.0f - y * dot(bend * -1.0f, y), {0.0f, 0.0f, 1.0f});
        const Vec3 x = cross(y, z);
        Mat4 m = Mat4::translation(from);
        m.m[0] = x.x; m.m[1] = x.y; m.m[2] = x.z;
        m.m[4] = y.x; m.m[5] = y.y; m.m[6] = y.z;
        m.m[8] = z.x; m.m[9] = z.y; m.m[10] = z.z;
        return m;
    };
    *upper = limb(shoulder, elbow);
    *fore = limb(elbow, shoulder + to * distance);
}

}  // namespace

Vec3 Hero::muzzle(const Mat4& place, const HeroPose& pose) {
    HeroPose aimed = pose;
    aimed.ready = 1.0f;
    return weaponPlace(place, jointsOf(place, aimed), aimed)
        .transformPoint(GearModels::muzzleOf(pose.gun));
}

void Hero::draw(SceneRenderer& renderer, const Mat4& place, const HeroPose& pose,
                const GearModels* gear) const {
    const Joints joints = jointsOf(place, pose);
    const Mat4& hips = joints.hips;
    const Mat4& chest = joints.chest;
    const float outline = far_ ? 0.0f : kOutline;
    const auto part = [&](Part id, const Mat4& at) { renderer.mesh(parts_[id], at, outline); };
    part(kHips, hips);
    part(kChest, chest);
    part(kHead, joints.head);
    if (coat_ && !far_) {
        // The coat hangs down by itself. Legs push it, and running lets it fly behind.
        const float upright = -pose.hipsLean * 0.75f;
        const float wave = std::sin(pose.breath * 2.0f) * 0.02f;
        for (int side = 0; side < 2; ++side) {
            const float ahead = std::fmax(0.0f, pose.legSwing[side]);
            const float behind = std::fmax(0.0f, std::fmax(-pose.legSwing[side], pose.knee[side] * 0.55f - ahead * 0.9f));
            const float fly = std::fmin(0.55f, pose.spineLean * 1.1f + pose.knee[side] * 0.10f);
            const float out = side == 0 ? 1.0f : -1.0f;
            const Mat4 belt = hips * Mat4::rotationX(upright);
            part(static_cast<Part>(kTailFrontLeft + side), belt * Mat4::rotationX(-std::fmin(1.5f, ahead * 1.08f + wave) + fly * 0.10f) * Mat4::rotationZ(0.05f * out));
            part(static_cast<Part>(kTailBackLeft + side), belt * Mat4::rotationX(std::fmin(1.1f, behind * 0.75f + std::fmax(0.0f, fly)) + wave - std::fmax(0.0f, ahead - 1.0f) * 0.8f));
        }
    }

    const bool armed = gear != nullptr && pose.held != HeroPose::Held::kNothing;
    Mat4 weapon = Mat4::identity();
    Mat4 second = Mat4::identity();
    Reload reload;
    if (armed) {
        const bool rifle = pose.held == HeroPose::Held::kRifle;
        weapon = weaponPlace(place, joints, pose);
        const float line = far_ ? 0.0f : 0.0045f;
        const Gun& gun = gunOf(pose.gun);
        const bool apart = gun.magazine > 0 && gun.ammo != Ammo::kNone;
        if (far_ || !apart) {
            renderer.mesh(gear->gun(pose.gun), weapon, line);
        } else {
            reload = reloadAt(pose);
            renderer.mesh(gear->gunBody(pose.gun), weapon, line);
            const Mesh& magazine = gear->gunMagazine(pose.gun);
            if (reload.magazine) {
                renderer.mesh(magazine, weapon * reload.magazinePlace, line);
            }
            if (reload.dropped) {
                renderer.mesh(magazine, weapon * reload.droppedPlace, line);
            }
        }
        if (rifle && !far_ && (pose.sight > 0 || pose.gun == kDragonId)) {
            renderer.mesh((*gear)[pose.sight == 0 ? Gear::kRedDot
                                                  : static_cast<Gear>(static_cast<int>(Gear::kScope2) + pose.sight - 1)],
                          weapon, line);
        }
        if (pose.gun == kDualId) {
            second = weapon * Mat4::translation({0.21f, 0.0f, 0.0f});
            renderer.mesh(gear->gun(pose.gun), second, line);
        }
    }

    Mat4 rightHand = Mat4::identity();
    for (int side = 0; side < 2; ++side) {
        const float sign = side == 0 ? 1.0f : -1.0f;
        const Vec3 joint{0.190f * sign, 0.385f, 0.0f};
        Mat4 upperArm = chest * Mat4::translation(joint) * Mat4::rotationX(-pose.armSwing[side]) *
                        Mat4::rotationZ(pose.armOut[side] * sign);
        Mat4 forearm = upperArm * Mat4::translation({0.0f, -kUpperArm, 0.0f}) *
                       Mat4::rotationX(-pose.elbow[side]);
        if (armed) {
            const bool rifle = pose.held == HeroPose::Held::kRifle;
            Vec3 grip{-0.012f, -0.035f, -0.015f};
            if (side == 0) {
                grip = far_ ? (rifle ? GearModels::kRifleFront : Vec3{0.026f, -0.045f, 0.004f}) : reload.hand;
            }
            const Vec3 out = turnOnly(place).transformDirection({0.75f * sign, -1.0f, -0.15f});
            if (pose.draw > 0.0f && side == 1 && gunOf(pose.gun).shot == Shot::kArrow) {
                grip.z -= 0.16f * pose.draw;  // pulls the string
            }
            Vec3 target = weapon.transformPoint(grip);
            if (side == 0 && pose.gun == kDualId) {
                target = second.transformPoint({-0.012f, -0.035f, -0.015f});
            }
            if (side == 0 && !far_) {
                target = mix(target, chest.transformPoint({0.20f, -0.02f, 0.10f}), reload.belt);
            }
            reachFor(chest.transformPoint(joint), target, out, &upperArm, &forearm);
        } else if (pose.gripping) {
            const Vec3 out = turnOnly(place).transformDirection({0.9f * sign, -0.7f, -0.2f});
            reachFor(chest.transformPoint(joint), place.transformPoint(pose.grip[side]), out, &upperArm, &forearm);
        }
        part(static_cast<Part>(kUpperArmLeft + side), upperArm);
        part(static_cast<Part>(kForearmLeft + side), forearm);
        if (side == 1) {
            rightHand = forearm * Mat4::translation({0.0f, -0.300f, 0.012f});
        }
        const Mat4 thigh = hips * Mat4::translation({0.092f * sign, -0.030f, 0.0f}) *
                           Mat4::rotationX(-pose.legSwing[side]) *
                           Mat4::rotationZ(pose.legOut[side] * sign);
        const Mat4 shin = thigh * Mat4::translation({0.0f, -kThigh, 0.0f}) *
                          Mat4::rotationX(pose.knee[side]);
        part(static_cast<Part>(kThighLeft + side), thigh);
        part(static_cast<Part>(kShinLeft + side), shin);
        part(static_cast<Part>(kFootLeft + side),
             shin * Mat4::translation({0.0f, -kShin, 0.0f}) * Mat4::rotationX(-pose.ankle[side]));
    }
    if (gear != nullptr && pose.inHand >= 0) {
        // Upright in the hand, whatever the arm does.
        const Vec3 at = rightHand.transformPoint({-0.010f, 0.0f, 0.030f});
        renderer.mesh((*gear)[static_cast<Gear>(pose.inHand)],
                      Mat4::translation(at) * turnOnly(place) * Mat4::rotationX(-pose.tip) *
                          Mat4::translation({0.0f, -0.075f, 0.0f}),
                      outline);
    }
    if (gear != nullptr && pose.melee != kFistsId && !armed && pose.inHand < 0) {
        // Points forward when the arm hangs down, back when it is raised for a blow.
        renderer.mesh(gear->gun(pose.melee), rightHand * Mat4::rotationX(1.15f), outline);
    }
    for (int i = 0; i < 2 && !far_ && !coat_; ++i) {
        const float flutter = std::sin(pose.breath * 2.0f + static_cast<float>(i) * 1.4f);
        part(kScarf, chest * Mat4::translation({-0.085f, 0.430f, -0.100f}) *
                         Mat4::rotationY(-2.25f + static_cast<float>(i) * 0.38f) *
                         Mat4::rotationX(0.30f + flutter * 0.13f + static_cast<float>(i) * 0.34f) *
                         Mat4::rotationZ(-1.05f));
    }
    const float thick = pose.pack > 0 ? GearModels::kPackDepth[pose.pack - 1] : 0.0f;
    if (gear != nullptr && pose.pack > 0) {
        renderer.mesh(gear->backpack(pose.packDesign, pose.pack),
                      chest * Mat4::translation({0.0f, 0.400f - GearModels::kPackHeight[pose.pack - 1],
                                                 -0.112f - thick * 0.5f}) *
                          Mat4::rotationY(3.14159f) *
                          Mat4::scaling({0.90f + 0.09f * static_cast<float>(pose.pack),
                                         0.94f + 0.06f * static_cast<float>(pose.pack), 1.0f}),
                      outline);
    }
    const float behind = pose.pack > 0 ? -0.165f - thick : -0.170f;
    if (gear != nullptr && pose.rifleOnBack) {
        renderer.mesh(gear->gun(pose.backGun),
                      chest * Mat4::translation({0.03f, 0.18f, behind}) * Mat4::rotationZ(-0.55f) *
                          Mat4::rotationX(-1.5707963f) * Mat4::rotationZ(1.5707963f),
                      outline);
    }
    if (far_ || armed || pose.rifleOnBack || pose.melee != kFistsId || (pose.pack > 0 && !pose.bladeInHand)) {
        return;  // guns take the place of the sword
    }
    const Mat4 blade =
        pose.bladeInHand
            ? rightHand * Mat4::rotationZ(2.72f) * Mat4::rotationX(0.30f)
            : chest * Mat4::translation({-0.16f, 0.42f, -0.175f}) * Mat4::rotationZ(3.14159f - 0.62f);
    part(kHilt, blade);
    renderer.mesh(parts_[kEdge], blade);
    renderer.halo(parts_[kEdge], blade, bladeLight_, 0.045f);
}

}  // namespace totoyo
