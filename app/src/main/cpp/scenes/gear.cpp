#include "scenes/gear.h"

#include <algorithm>
#include <iterator>

#include "character/gltf_character.h"

#include "scenes/guns.h"

#include <algorithm>
#include <cmath>
#include <string_view>
#include <utility>
#include <vector>

namespace totoyo {
namespace {

const Color kSteel = rgb(0x4A505E);
const Color kDark = rgb(0x24272F);
const Color kRed = rgb(0xD9202C);

// A tube along +z.
void barrel(MeshBuilder& b, Vec3 from, float length, float radius, int sides = 10) {
    b.tube({from, from + Vec3{0.0f, 0.0f, length}}, [radius](float) { return radius; }, sides);
}

// Side outline (x is forward, y is up) with a thickness across.
void sidePlate(MeshBuilder& b, const std::vector<Point2>& outline, float thickness) {
    b.place(Mat4::rotationY(-1.5707963f));
    b.plate(outline, thickness);
    b.place(Mat4::identity());
}

// Without magazine and sight, because those can be changed.
void rifleBody(MeshBuilder& b) {
    b.material(Material::kMetal);
    b.paint(kDark);
    sidePlate(b, {{-0.13f, 0.02f}, {0.17f, 0.02f}, {0.17f, 0.095f}, {-0.10f, 0.095f}, {-0.13f, 0.08f}}, 0.050f);
    b.paint(kSteel);
    sidePlate(b, {{-0.12f, 0.075f}, {0.42f, 0.075f}, {0.42f, 0.100f}, {-0.09f, 0.108f}}, 0.036f);
    // Hand guard with openings, barrel and muzzle.
    b.paint(kDark);
    sidePlate(b, {{0.17f, 0.018f}, {0.42f, 0.026f}, {0.42f, 0.082f}, {0.17f, 0.090f}}, 0.056f);
    b.paint(kRed);
    for (int i = 0; i < 4; ++i) {
        b.box({0.0f, 0.056f, 0.215f + static_cast<float>(i) * 0.050f}, {0.060f, 0.014f, 0.028f});
    }
    b.paint(kSteel);
    barrel(b, {0.0f, 0.055f, 0.40f}, 0.22f, 0.0115f);
    b.paint(kDark);
    barrel(b, {0.0f, 0.055f, 0.60f}, 0.065f, 0.0175f);
    b.box({0.0f, 0.100f, 0.50f}, {0.010f, 0.060f, 0.022f}, 0.6f, 0.4f);
    // Grip and trigger guard.
    sidePlate(b, {{-0.052f, 0.030f}, {0.010f, 0.030f}, {-0.012f, -0.100f}, {-0.066f, -0.095f}}, 0.036f);
    sidePlate(b, {{0.005f, 0.022f}, {0.058f, 0.022f}, {0.052f, -0.014f}, {0.012f, -0.014f}}, 0.010f);
    // Stock with a red cheek rest.
    sidePlate(b, {{-0.125f, 0.088f}, {-0.125f, 0.035f}, {-0.230f, 0.018f}, {-0.350f, -0.030f},
                  {-0.350f, 0.094f}, {-0.260f, 0.088f}}, 0.036f);
    b.paint(kRed);
    b.box({0.0f, 0.094f, -0.255f}, {0.040f, 0.016f, 0.130f});
    b.paint(rgb(0x15161B));
    b.box({0.0f, 0.032f, -0.356f}, {0.042f, 0.130f, 0.020f});
}

// Curved, as it sits in the rifle.
void rifleMagazine(MeshBuilder& b) {
    b.material(Material::kMetal);
    b.paint(rgb(0x2C313C));
    sidePlate(b, {{0.055f, 0.025f}, {0.125f, 0.025f}, {0.150f, -0.085f}, {0.180f, -0.165f},
                  {0.110f, -0.180f}, {0.078f, -0.090f}}, 0.030f);
    b.paint(kRed);
    sidePlate(b, {{0.082f, -0.100f}, {0.153f, -0.092f}, {0.160f, -0.112f}, {0.086f, -0.122f}}, 0.033f);
    b.paint(rgb(0xE2B04A));
    b.box({0.0f, 0.030f, 0.090f}, {0.012f, 0.014f, 0.055f});
}

// Small sight with a glowing lens.
void redDot(MeshBuilder& b) {
    b.material(Material::kMetal);
    b.paint(kDark);
    b.box({0.0f, 0.118f, 0.030f}, {0.026f, 0.020f, 0.080f});
    barrel(b, {0.0f, 0.150f, -0.045f}, 0.15f, 0.0245f, 12);
    b.paintGlowing(rgb(0x5FE8FF));
    b.ball({0.0f, 0.150f, 0.104f}, {0.020f, 0.020f, 0.004f}, 10, 6);
    b.ball({0.0f, 0.150f, -0.046f}, {0.018f, 0.018f, 0.003f}, 10, 6);
}

// The open sight x1, for the view of the shooter: a frame with rounded corners on a flat foot. Its middle is at 0.158.
void holo(MeshBuilder& b) {
    constexpr float kMiddle = 0.158f;
    b.material(Material::kMetal);
    b.paint(kDark);
    b.box({0.0f, 0.112f, 0.020f}, {0.040f, 0.016f, 0.080f});
    b.box({0.0f, 0.1215f, 0.030f}, {0.074f, 0.009f, 0.034f});
    for (const float side : {-1.0f, 1.0f}) {
        b.box({side * 0.0405f, kMiddle - 0.002f, 0.030f}, {0.0045f, 0.058f, 0.026f});
        b.tube({{side * 0.0405f, kMiddle + 0.025f, 0.030f}, {side * 0.036f, kMiddle + 0.033f, 0.030f}, {side * 0.027f, kMiddle + 0.036f, 0.030f}}, [](float) { return 0.0030f; }, 8);
    }
    b.box({0.0f, kMiddle + 0.036f, 0.030f}, {0.056f, 0.0045f, 0.026f});
    b.paint(kSteel);
    b.box({0.0f, 0.103f, 0.020f}, {0.046f, 0.006f, 0.066f});
    b.cylinder({0.028f, 0.108f, 0.010f}, 0.010f, 0.005f, 0.005f, 10);
    b.box({0.0f, 0.121f, -0.004f}, {0.024f, 0.005f, 0.014f});
    b.paintGlowing(rgb(0xFF4A3A));
    b.box({0.012f, 0.114f, -0.0205f}, {0.004f, 0.003f, 0.002f});
}

// Longer and wider with every level.
void scope(MeshBuilder& b, int level) {
    const float size = static_cast<float>(level - 1) / 6.0f;  // 0 to 1
    const float back = -0.075f - 0.030f * size;
    const float front = 0.085f + 0.105f * size;
    const float bell = 0.029f + 0.012f * size;
    const float y = 0.158f + 0.006f * size;
    // Every scope has the color of its cross, so they can be told apart on the ground.
    constexpr Color kLens[] = {rgb(0x3C8CFF), rgb(0xFF4438), rgb(0xFFC83C), rgb(0x4CE84A), rgb(0xBFE4FF), rgb(0xF2F4F8), rgb(0x28C8FF)};
    const Color lens = kLens[level - 1];
    b.material(Material::kMetal);
    b.paint(kDark);
    // Two mounts, the tube, and the wider ends.
    for (const float z : {-0.030f, 0.055f}) {
        b.box({0.0f, 0.122f, z}, {0.030f, 0.036f, 0.022f});
    }
    b.tube({{0.0f, y, back}, {0.0f, y, back + 0.05f}, {0.0f, y, back + 0.07f}, {0.0f, y, front - 0.07f},
            {0.0f, y, front - 0.045f}, {0.0f, y, front}},
           [bell](float t) { return t < 0.28f ? 0.027f : t > 0.72f ? bell : 0.0195f; }, 14);
    b.paint(kSteel);
    b.cylinder({0.0f, y + 0.016f, 0.004f}, 0.024f, 0.011f, 0.011f, 10);
    b.box({0.020f, y, 0.004f}, {0.024f, 0.018f, 0.018f});
    b.paint(lens);
    b.tube({{0.0f, y, front - 0.040f}, {0.0f, y, front - 0.032f}}, [bell](float) { return bell + 0.0015f; }, 14);
    b.paintGlowing(lens);
    b.ball({0.0f, y, front}, {bell * 0.86f, bell * 0.86f, 0.004f}, 12, 6);
    b.ball({0.0f, y, back - 0.001f}, {0.022f, 0.022f, 0.003f}, 12, 6);
}

void rifle(MeshBuilder& b) {
    rifleBody(b);
    rifleMagazine(b);
    redDot(b);
}

void grenade(MeshBuilder& b) {
    b.material(Material::kMetal);
    b.paint(rgb(0x3E5A3A));
    b.ball({0.0f, 0.0f, 0.0f}, {0.046f, 0.058f, 0.046f}, 14, 10, true, [](Vec3 p) {
        const float groove = std::fabs(std::sin(p.y * 7.0f)) < 0.24f ? 0.94f : 1.0f;
        return Vec3{p.x * groove, p.y, p.z * groove};
    });
    b.paint(kSteel);
    b.cylinder({0.0f, 0.050f, 0.0f}, 0.030f, 0.020f, 0.016f, 10);
    b.box({0.020f, 0.050f, 0.0f}, {0.010f, 0.070f, 0.016f});
    b.paint(rgb(0xF0B429));
    b.box({-0.026f, 0.072f, 0.0f}, {0.026f, 0.008f, 0.008f});
}

void medkit(MeshBuilder& b) {
    b.material(Material::kPlaster);
    b.paint(rgb(0xF2F4F8));
    b.box({0.0f, 0.10f, 0.0f}, {0.30f, 0.19f, 0.13f}, 0.97f, 0.92f);
    b.material(Material::kMetal);
    b.paint(rgb(0x3E434F));
    b.tube({{-0.06f, 0.19f, 0.0f}, {-0.05f, 0.225f, 0.0f}, {0.05f, 0.225f, 0.0f}, {0.06f, 0.19f, 0.0f}},
           [](float) { return 0.009f; }, 6);
    // A green cross. The red one belongs to the Red Cross.
    b.material(Material::kPlain);
    b.paint(rgb(0x22B36B), 0.25f);
    for (const float side : {-1.0f, 1.0f}) {
        b.box({0.0f, 0.10f, 0.064f * side}, {0.100f, 0.034f, 0.012f});
        b.box({0.0f, 0.10f, 0.064f * side}, {0.034f, 0.100f, 0.012f});
    }
}

void ammoBox(MeshBuilder& b, Color color, bool large) {
    b.material(Material::kMetal);
    b.paint(color);
    b.box({0.0f, 0.07f, 0.0f}, {0.24f, 0.14f, 0.13f});
    b.paint(mix(color, rgb(0x101218), 0.45f));
    b.box({0.0f, 0.146f, 0.0f}, {0.25f, 0.024f, 0.14f});
    b.box({0.0f, 0.166f, 0.0f}, {0.10f, 0.020f, 0.024f});
    // Three cartridges on the front show what is inside.
    for (int i = -1; i <= 1; ++i) {
        const float x = static_cast<float>(i) * 0.055f;
        const float height = large ? 0.065f : 0.040f;
        b.paint(rgb(0xE2B04A));
        b.cylinder({x, 0.030f, 0.070f}, height, 0.013f, 0.013f, 8);
        b.paint(rgb(0xB8693C));
        b.cylinder({x, 0.030f + height, 0.070f}, large ? 0.028f : 0.016f, 0.012f, 0.002f, 8);
    }
}

void drink(MeshBuilder& b) {
    b.material(Material::kMetal);
    b.paint(rgb(0x1F6FE8));
    b.cylinder({0.0f, 0.010f, 0.0f}, 0.130f, 0.036f, 0.036f, 18);
    b.paint(rgb(0xC9CED8));
    b.cylinder({0.0f, 0.0f, 0.0f}, 0.010f, 0.029f, 0.036f, 18);
    b.cylinder({0.0f, 0.140f, 0.0f}, 0.010f, 0.036f, 0.029f, 18);
    b.box({0.0f, 0.152f, 0.006f}, {0.012f, 0.003f, 0.022f});
    // A flash on both sides.
    b.material(Material::kPlain);
    b.paint(rgb(0xFFD23C), 0.35f);
    for (const float turn : {0.0f, 3.14159f}) {
        b.place(Mat4::rotationY(turn) * Mat4::translation({0.0f, 0.075f, 0.0365f}));
        b.plate({{0.012f, 0.040f}, {-0.018f, -0.004f}, {-0.002f, -0.004f}, {-0.010f, -0.040f},
                 {0.020f, 0.008f}, {0.004f, 0.008f}}, 0.006f);
    }
    b.place(Mat4::identity());
}

// A box with round edges. round 1 is a ball, small numbers are nearly square.
void softBox(MeshBuilder& b, Vec3 center, Vec3 half, float round, int slices = 24) {
    b.ball(center, half, slices, slices * 2 / 3, true, [round](Vec3 p) {
        const auto wide = [round](float v) { return std::copysign(std::pow(std::fabs(v), round), v); };
        const Vec3 q{wide(p.x), wide(p.y), wide(p.z)};
        // Keeps corners from sticking out.
        const float most = std::fmax(std::fabs(q.x), std::fmax(std::fabs(q.y), std::fabs(q.z)));
        const float size = length(q);
        return q * (1.0f / (1.0f + 0.22f * (size / most - 1.0f)));
    });
}

// A dragon seen from the side, about 1 wide and 1 high around the middle, on the plane z = 0.
void dragon(MeshBuilder& b, const Mat4& place, Color color) {
    b.place(place);
    b.paint(color, 0.45f);
    // Body: a long S that gets thin at the tail.
    const auto spine = [](float t) {
        return Vec3{0.27f * std::sin(t * 7.6f + 0.6f) * (1.0f - 0.30f * t), 0.34f - 0.84f * t, 0.0f};
    };
    constexpr int kSteps = 22;
    constexpr float kThick = 0.05f;
    for (int i = 0; i < kSteps; ++i) {
        const float t0 = static_cast<float>(i) / kSteps;
        const float t1 = static_cast<float>(i + 1) / kSteps;
        const auto side = [&](float t, float sign) {
            const Vec3 way = normalize(spine(t + 0.02f) - spine(t - 0.02f));
            const float width = 0.100f * std::pow(1.0f - t, 0.7f) * (0.75f + 0.25f * std::sin(t * 3.0f)) + 0.004f;
            const Vec3 at = spine(t);
            return Point2{at.x + way.y * width * sign, at.y - way.x * width * sign};
        };
        b.plate({side(t0, 1.0f), side(t0, -1.0f), side(t1, -1.0f), side(t1, 1.0f)}, kThick);
        if (i % 2 == 1 && i < kSteps - 3) {
            // Spikes along the back.
            const Point2 p0 = side(t0, 1.0f);
            const Point2 p1 = side(t1, 1.0f);
            const Vec3 at = spine((t0 + t1) * 0.5f);
            const Vec3 out = normalize(Vec3{(p0.x + p1.x) * 0.5f - at.x, (p0.y + p1.y) * 0.5f - at.y + 0.02f, 0.0f});
            b.plate({p1, p0, {p0.x + out.x * 0.075f, p0.y + out.y * 0.075f + 0.02f}}, kThick * 0.8f);
        }
    }
    // Head with an open mouth, horns and beard.
    const Vec3 h = spine(0.0f);
    const auto head = [&](std::vector<Point2> points) {
        for (Point2& p : points) {
            p = {h.x + p.x, h.y + p.y};
        }
        b.plate(points, kThick * 1.3f);
    };
    head({{0.09f, -0.02f}, {0.07f, 0.12f}, {-0.05f, 0.15f}, {-0.16f, 0.10f}, {-0.30f, 0.09f}, {-0.31f, 0.05f},
          {-0.12f, 0.02f}, {-0.05f, -0.04f}});
    head({{-0.03f, -0.02f}, {-0.12f, -0.01f}, {-0.27f, -0.05f}, {-0.25f, -0.09f}, {-0.08f, -0.09f}, {0.02f, -0.07f}});
    head({{0.06f, 0.10f}, {0.00f, 0.14f}, {0.13f, 0.27f}, {0.22f, 0.26f}});
    head({{0.09f, 0.04f}, {0.07f, 0.09f}, {0.20f, 0.17f}, {0.26f, 0.13f}});
    head({{0.08f, -0.02f}, {0.09f, 0.03f}, {0.23f, 0.03f}, {0.16f, -0.02f}});
    // Two legs with claws.
    for (const auto& [t, sign] : {std::pair{0.30f, 1.0f}, std::pair{0.62f, -1.0f}}) {
        const Vec3 at = spine(t);
        const auto leg = [&, s = sign](std::vector<Point2> points) {
            for (Point2& p : points) {
                p = {at.x + p.x * s, at.y + p.y};
            }
            b.plate(points, kThick * 0.9f);
        };
        leg({{0.02f, 0.04f}, {0.18f, 0.06f}, {0.19f, 0.01f}, {0.02f, -0.04f}});
        for (int claw = -1; claw <= 1; ++claw) {
            const float y = 0.035f + 0.035f * static_cast<float>(claw);
            leg({{0.17f, y + 0.014f}, {0.29f, y + 0.045f * static_cast<float>(claw)}, {0.17f, y - 0.014f}});
        }
    }
    b.place(Mat4::identity());
}

// Head of an animal on the front of a backpack: ears stand up, the face is flat.
void animal(MeshBuilder& b, const std::string_view id, Vec3 middle, float size, float front, float top, Color main,
            Color accent) {
    const Color ink = rgb(0x23202A);
    const auto dot = [&](float x, float y, float rx, float ry, Color color, float lift = 0.0f) {
        b.paint(color, 0.2f);
        std::vector<Point2> round;
        for (int i = 0; i < 20; ++i) {
            const float a = static_cast<float>(i) * 0.3141593f;
            round.push_back({rx * size * std::cos(a), ry * size * std::sin(a)});
        }
        b.place(Mat4::translation({middle.x + x * size, middle.y + y * size, front + lift}));
        b.plate(round, 0.012f);
        b.place(Mat4::identity());
    };
    b.material(Material::kPlain);
    for (const float side : {-1.0f, 1.0f}) {
        const Vec3 ear{middle.x + 0.52f * side * size, top - 0.10f * size, 0.0f};
        if (id == "bunny") {
            b.paint(main);
            b.ball(ear + Vec3{-0.08f * side * size, 0.48f * size, 0.0f}, {0.20f * size, 0.72f * size, 0.10f * size}, 14, 12);
            b.paint(accent);
            b.ball(ear + Vec3{-0.08f * side * size, 0.52f * size, 0.07f * size}, {0.11f * size, 0.52f * size, 0.06f * size}, 12, 10);
        } else if (id == "panda") {
            b.paint(accent);
            b.ball(ear + Vec3{0.12f * side * size, 0.0f, 0.0f}, {0.32f * size, 0.32f * size, 0.18f * size}, 14, 10);
            dot(0.36f * side, 0.18f, 0.21f, 0.26f, accent);
        } else {
            b.paint(main);
            b.cylinder(ear + Vec3{0.02f * side * size, -0.18f * size, 0.0f}, 0.58f * size, 0.30f * size, 0.01f, 12);
            b.paint(accent);
            b.cylinder(ear + Vec3{0.02f * side * size, -0.10f * size, 0.05f * size}, 0.40f * size, 0.18f * size, 0.005f, 10);
        }
        dot(0.34f * side, 0.16f, 0.095f, 0.125f, ink, 0.008f);
        dot(0.34f * side - 0.03f, 0.21f, 0.035f, 0.040f, rgb(0xFFFFFF), 0.016f);
        dot(0.56f * side, -0.10f, 0.12f, 0.075f, rgb(0xFF8AA6), 0.002f);
        if (id == "cat") {
            b.paint(ink, 0.2f);
            for (const float y : {-0.02f, -0.12f}) {
                b.box({middle.x + 0.80f * side * size, middle.y + y * size, front - 0.004f},
                      {0.32f * size, 0.022f * size, 0.008f});
            }
        }
    }
    dot(0.0f, 0.00f, 0.085f, 0.060f, id == "panda" ? ink : rgb(0xE0506A), 0.008f);
    b.paint(ink, 0.2f);
    for (const float side : {-1.0f, 1.0f}) {
        b.place(Mat4::translation({middle.x + 0.07f * side * size, middle.y - 0.12f * size, front + 0.004f}) *
                Mat4::rotationZ(0.55f * side));
        b.box({}, {0.16f * size, 0.030f * size, 0.010f});
    }
    b.place(Mat4::identity());
}

void packShape(MeshBuilder& b, const Item& item, int level) {
    // Stands on y = 0, the straps are at -z.
    const std::string_view id = item.shape();
    const bool soft = id == "bunny" || id == "panda" || id == "cat";
    const bool armored = !soft && id != "ranger";
    const Color main = item.main;
    const Color accent = item.accent;
    const Color dark = mix(main, rgb(0x0C0C12), soft ? 0.35f : 0.50f);
    const Color light = mix(main, rgb(0xFFFFFF), 0.14f);
    const auto l = static_cast<std::size_t>(level - 1);
    constexpr float kWide[] = {0.125f, 0.150f, 0.172f};
    const float w = kWide[l];
    const float h = GearModels::kPackHeight[l] * 0.5f;
    const float d = GearModels::kPackDepth[l] * 0.5f;

    // Main body with a darker base and a seam along the zip.
    b.material(Material::kCloth);
    b.paint(main);
    softBox(b, {0.0f, h, 0.0f}, {w, h, d * 0.86f}, soft ? 0.62f : 0.46f, 28);
    b.paint(id == "panda" ? accent : dark);
    softBox(b, {0.0f, h * 0.36f, 0.0f}, {w * 1.03f, h * 0.36f, d * 0.90f}, 0.42f);
    if (!soft) {
        b.paint(accent);
        softBox(b, {0.0f, h * 1.02f, -d * 0.12f}, {w * 1.025f, h * 0.975f, d * 0.055f}, 0.42f);
    }
    // Straps, back pad and handle.
    b.paint(rgb(0x1E1F26));
    softBox(b, {0.0f, h, -d * 0.86f}, {w * 0.80f, h * 0.80f, d * 0.12f}, 0.5f, 14);
    for (const float side : {-1.0f, 1.0f}) {
        b.paint(rgb(0x2A2C35));
        b.tube({{w * 0.50f * side, h * 1.86f, -d * 0.75f}, {w * 0.66f * side, h * 1.72f, -d - 0.055f},
                {w * 0.74f * side, h * 1.10f, -d - 0.080f}, {w * 0.78f * side, h * 0.45f, -d - 0.040f},
                {w * 0.74f * side, h * 0.22f, -d * 0.7f}},
               [](float) { return 0.0165f; }, 8);
    }
    b.paint(soft ? accent : rgb(0x2A2C35));
    b.tube({{-0.040f, h * 1.94f, -d * 0.25f}, {-0.032f, h * 1.94f + 0.040f, -d * 0.25f},
            {0.032f, h * 1.94f + 0.040f, -d * 0.25f}, {0.040f, h * 1.94f, -d * 0.25f}},
           [](float) { return 0.0095f; }, 8);

    if (soft) {
        const float front = d * 0.86f;
        animal(b, id, {0.0f, h * 1.22f, 0.0f}, w * 1.05f, front, h * 2.0f, main, accent);
        b.material(Material::kCloth);
        // Pocket that looks like a belly, and a bow.
        b.paint(id == "panda" ? main : light);
        softBox(b, {0.0f, h * 0.48f, d * 0.70f}, {w * 0.70f, h * 0.34f, d * 0.42f}, 0.6f, 18);
        b.paint(id == "panda" ? rgb(0xE0506A) : id == "cat" ? accent : rgb(0xE8447F));
        for (const float side : {-1.0f, 1.0f}) {
            b.ball({0.030f * side, h * 0.86f, front + 0.012f}, {0.030f, 0.020f, 0.012f}, 10, 8);
        }
        b.material(Material::kMetal);
        b.paint(id == "cat" ? rgb(0xFFD95A) : light);
        b.ball({0.0f, h * 0.86f, front + 0.018f}, {0.014f, 0.014f, 0.012f}, 10, 8);
        if (level == 3) {
            // Little wings.
            b.material(Material::kPlain);
            b.paint(rgb(0xFFFFFF), 0.25f);
            for (const float side : {-1.0f, 1.0f}) {
                b.place(Mat4::translation({w * 0.95f * side, h * 1.05f, 0.0f}) * Mat4::rotationZ(0.35f * side));
                for (int i = 0; i < 3; ++i) {
                    const float t = static_cast<float>(i);
                    b.ball({(0.050f - 0.008f * t) * side, -0.034f * t, 0.0f}, {0.060f - 0.011f * t, 0.022f, 0.016f}, 12, 8);
                }
            }
            b.place(Mat4::identity());
        }
    } else {
        // Front pocket.
        b.paint(armored ? dark : light);
        softBox(b, {0.0f, h * 0.60f, d * 0.72f}, {w * 0.72f, h * 0.44f, d * 0.40f}, 0.45f, 20);
        b.paint(rgb(0x1E1F26));
        for (const float side : {-1.0f, 1.0f}) {
            b.box({w * 0.42f * side, h * 1.02f, d * 0.90f}, {0.018f, h * 1.55f, 0.010f});
        }
        b.material(Material::kMetal);
        b.paint(accent);
        for (const float side : {-1.0f, 1.0f}) {
            b.box({w * 0.42f * side, h * 1.18f, d * 0.94f}, {0.028f, 0.020f, 0.014f});
        }
        if (level >= 2) {
            // Side pouches.
            for (const float side : {-1.0f, 1.0f}) {
                b.material(Material::kCloth);
                b.paint(armored ? dark : light);
                softBox(b, {w * 1.10f * side, h * 0.50f, 0.0f}, {w * 0.20f, h * 0.38f, d * 0.52f}, 0.45f, 16);
                b.paint(accent);
                b.box({w * 1.12f * side, h * 0.78f, 0.0f}, {w * 0.36f, 0.014f, d * 1.02f});
            }
        }
        if (id == "ranger") {
            // Bedroll below or on top, and a badge.
            b.material(Material::kCloth);
            if (level >= 2) {
                b.paint(accent);
                b.place(Mat4::translation({0.0f, h * 1.94f + 0.030f, 0.010f}) * Mat4::rotationZ(1.5707963f));
                b.cylinder({0.0f, -w * 1.02f, 0.0f}, w * 2.04f, 0.042f, 0.042f, 16);
                b.paint(rgb(0x3A2F22));
                for (const float side : {-1.0f, 1.0f}) {
                    b.cylinder({0.0f, w * 0.5f * side - 0.009f, 0.0f}, 0.018f, 0.0445f, 0.0445f, 16);
                }
                b.place(Mat4::identity());
            }
            b.material(Material::kPlain);
            b.paint(rgb(0xF0E6C2), 0.2f);
            b.place(Mat4::translation({0.0f, h * 1.42f, d * 0.86f}));
            b.plate({{0.0f, 0.040f}, {-0.034f, 0.014f}, {-0.022f, -0.028f}, {0.022f, -0.028f}, {0.034f, 0.014f}}, 0.016f);
            b.place(Mat4::identity());
        }
        if (armored && level >= 2) {
            // Hard shell: two shoulder plates and a middle ridge.
            b.material(Material::kMetal);
            const Color plate = id == "frost" ? rgb(0xF4F8FF) : mix(main, rgb(0x8890A4), 0.35f);
            b.paint(plate);
            for (const float side : {-1.0f, 1.0f}) {
                b.place(Mat4::translation({w * 0.62f * side, h * 1.52f, d * 0.80f}) * Mat4::rotationZ(-0.22f * side) *
                        Mat4::rotationY(0.30f * side));
                b.box({}, {w * 0.52f, h * 0.62f, 0.026f}, 0.70f, 0.8f);
            }
            b.place(Mat4::identity());
        }
        if (id == "dragon") {
            b.material(Material::kPlain);
            const float size = (level == 1 ? 0.92f : 1.0f) * h * 1.25f;
            // Its own dark panel, so the dragon is easy to see.
            b.material(Material::kCloth);
            b.paint(rgb(0x121218));
            softBox(b, {0.0f, h * 0.98f, d * 0.92f}, {w * 0.70f, h * 0.76f, d * 0.24f}, 0.40f, 18);
            dragon(b, Mat4::translation({0.0f, h * 1.02f, d * 1.17f}) * Mat4::scaling({size * 0.92f, size, size * 0.35f}),
                   mix(accent, rgb(0xFF5A3C), 0.15f));
        } else if (armored) {
            // A glowing core: the higher the level, the larger.
            const float r = 0.026f + 0.010f * static_cast<float>(level);
            b.material(Material::kMetal);
            b.paint(rgb(0x14161C));
            b.place(Mat4::translation({0.0f, h * 1.14f, d * 0.94f}));
            b.plate({{0.0f, -r * 2.2f}, {r * 1.6f, 0.0f}, {r * 1.25f, r * 1.5f}, {-r * 1.25f, r * 1.5f}, {-r * 1.6f, 0.0f}}, 0.040f);
            b.material(Material::kPlain);
            b.paintGlowing(accent);
            b.plate({{0.0f, -r * 1.6f}, {r * 1.1f, 0.0f}, {r * 0.8f, r * 1.0f}, {0.0f, r * 0.2f}, {-r * 0.8f, r * 1.0f}, {-r * 1.1f, 0.0f}}, 0.052f);
            b.place(Mat4::identity());
        }
        if (level == 3) {
            // The best one: glowing lines on the sides and bright corners.
            b.material(Material::kPlain);
            b.paintGlowing(id == "dragon" ? rgb(0xFF4A30) : id == "ranger" ? rgb(0xFFD873) : accent);
            for (const float side : {-1.0f, 1.0f}) {
                b.box({w * 0.88f * side, h * 1.34f, d * 0.80f}, {0.008f, h * 0.80f, 0.010f});
                b.box({w * 0.60f * side, h * 0.26f, d * 1.12f}, {w * 0.36f, 0.009f, 0.010f});
            }
            b.material(Material::kMetal);
            b.paint(id == "ranger" ? rgb(0x9A8446) : accent);
            for (const float side : {-1.0f, 1.0f}) {
                softBox(b, {w * 0.72f * side, h * 1.88f, 0.0f}, {w * 0.32f, h * 0.10f, d * 0.72f}, 0.5f, 14);
                b.box({w * 0.86f * side, h * 0.12f, d * 0.42f}, {w * 0.30f, h * 0.20f, d * 1.05f});
            }
        }
    }
}

}  // namespace

void GearModels::dragon(SceneRenderer& renderer, int id, const Finish* finish, const Mat4& place, float shot) {
    if (finish == nullptr || !finish->dragon) {
        return;
    }
    const Gun& gun = gunOf(id);
    DragonLight d;
    d.place = place;
    d.color = finish->light.toVec3();
    const bool small = gun.slot == Slot::kSide;
    if (gun.slot == Slot::kMelee) {
        // These stand upright in the hand.
        d.place = place * Mat4::rotationX(-1.5707963f);
        d.back = 0.02f;
        d.front = 0.66f;
        d.radius = 0.055f;
        d.size = 0.80f;
        d.turns = 1.6f;
    } else {
        d.back = small ? -0.10f : -0.26f;
        d.front = std::fmax(small ? 0.20f : 0.42f, gun.muzzle * 0.92f);
        d.radius = small ? 0.062f : 0.092f;
        d.size = small ? 0.72f : 1.10f;
        d.turns = small ? 1.4f : 2.0f;
    }
    // Every shot makes it swell for a moment.
    d.radius *= 1.0f + 0.22f * shot;
    d.light = 1.0f;
    renderer.dragon(d);
    if (shot > 0.02f && gun.slot != Slot::kMelee) {
        // And a second one leaps out of the barrel.
        DragonLight leap = d;
        leap.back = gun.muzzle + 0.15f + 2.6f * (1.0f - shot);
        leap.front = leap.back + 1.7f;
        leap.radius = 0.11f;
        leap.size = d.size * 2.1f;
        leap.turns = 1.3f;
        leap.light = 0.9f * shot;
        renderer.dragon(leap);
    }
}

bool GearModels::there(const char* name) {
    const auto found = known_.find(std::string_view(name));
    Known& known = found != known_.end() ? found->second : known_[name];
    known.seen = clock_;
    if ((known.state & 1u) == 0 && (known.state & 12u) == 0) {
        known.state |= 16u;  // somebody waits for it
    }
    return (known.state & 1u) != 0;
}

std::string GearModels::wanted() {
    for (auto& [name, known] : known_) {
        if ((known.state & 16u) != 0) {
            known.state = 4u;
            return name;
        }
    }
    return {};
}

void GearModels::useFile(const std::string& name, std::shared_ptr<const character::GltfCharacter> model, GLuint fire) {
    if (const auto old = files_.find(name); old != files_.end()) {
        glDeleteTextures(1, &old->second.fire);
        files_.erase(old);
    }
    Known& known = known_[name];
    known.seen = clock_;
    if (model == nullptr || model->jointOf("gun.body") < 0) {
        glDeleteTextures(1, &fire);
        known.state = 8u;
        return;
    }
    File file{model, fire, model->jointOf("gun.body"), model->jointOf("gun.magazine"), model->jointOf("gun.sight")};
    known.state = file.sight >= 0 ? 3u : 1u;
    files_[name] = std::move(file);
}

void GearModels::forgetFiles(std::size_t most, float quiet) {
    while (files_.size() > most) {
        auto oldest = files_.begin();
        for (auto it = files_.begin(); it != files_.end(); ++it) {
            oldest = known_[it->first].seen < known_[oldest->first].seen ? it : oldest;
        }
        if (clock_ - known_[oldest->first].seen < quiet) {
            return;  // more than usual are on the screen
        }
        glDeleteTextures(1, &oldest->second.fire);
        known_.erase(oldest->first);
        files_.erase(oldest);
    }
    if (most == 0) {
        known_.clear();
    }
}

int GearModels::shownOn(const Finish* finish) {
    if (finish != nullptr && finish->body == kFileBody && (finish->fits & 1u) == 0) {
        for (int id = 1; id < static_cast<int>(kGunCount); ++id) {
            if ((finish->fits >> static_cast<unsigned>(gunOf(id).section) & 1u) != 0) {
                return id;
            }
        }
    }
    return kDragonId;
}

bool GearModels::ownSight(const Finish* finish) {
    const auto found = finish == nullptr ? known_.end() : known_.find(std::string_view(finish->model));
    return found != known_.end() && (found->second.state & 2u) != 0;
}

void GearModels::drawFile(SceneRenderer& renderer, const Finish* finish, const Mat4& place, const Mat4* magazine, const Mat4* spare, bool sight, int lod, float burn, float shot) const {
    const auto found = files_.find(std::string_view(finish->model));
    if (found == files_.end()) {
        return;
    }
    const File& file = found->second;
    // A part at a place without any size is not seen.
    const Mat4 nowhere = Mat4::scaling({0.0f, 0.0f, 0.0f});
    static thread_local std::vector<Mat4> joints;
    joints.assign(static_cast<std::size_t>(file.model->joints()), place);
    if (file.magazine >= 0) {
        joints[static_cast<std::size_t>(file.magazine)] = magazine != nullptr ? *magazine : nowhere;
    }
    if (file.sight >= 0) {
        joints[static_cast<std::size_t>(file.sight)] = sight ? place : nowhere;
    }
    file.model->drawPosed(renderer, joints, nullptr, lod, false);
    if (spare != nullptr && file.magazine >= 0) {
        joints.assign(joints.size(), nowhere);
        joints[static_cast<std::size_t>(file.magazine)] = *spare;
        file.model->drawPosed(renderer, joints, nullptr, lod, false);
    }
    if (burn <= 0.0f) {
        return;
    }
    FlameLight f;
    f.place = place;
    f.light = burn;
    f.power = shot;
    if (finish->flames && file.fire != 0) {
        f.picture = file.fire;
        f.wide = finish->fire[0];
        f.high = finish->fire[1];
        f.middle = {0.0f, finish->fire[2], finish->fire[3]};
        f.color = finish->light.toVec3();
        // Fire is brighter and paler inside.
        f.inner = mix(f.color, {1.0f, 1.0f, 1.0f}, 0.12f) * 0.62f;
        f.core = mix(f.color, {1.0f, 1.0f, 1.0f}, 0.55f) * 0.55f;
        renderer.flames(f);
    } else if (found->first == "khmerdragon") {
        // Its flames are in the alpha of its colors. The size and the middle are those of tools/build_dragon_gun.py.
        f.picture = file.model->colors();
        f.wide = 1.024f;
        f.high = 1.024f * 683.0f / 2048.0f;
        f.middle = {0.0f, -0.010f, 0.147f};
        if (magazine == nullptr) {
            const float below[4] = {0.40f, 0.575f, 0.585f, 1.0f};
            std::copy(std::begin(below), std::end(below), std::begin(f.bare));
        }
        renderer.flames(f);
    }
}

Vec3 GearModels::muzzleOf(int id) {
    const Gun& gun = gunOf(id);
    return {0.0f, gun.shot == Shot::kRocket ? 0.085f : gun.slot == Slot::kSide ? 0.050f : 0.055f, gun.muzzle};
}

namespace {

// A cord with a small ornament of about three centimeters.
void buildCharm(MeshBuilder& b, std::string_view id) {
    const Color gold = rgb(0xE0B048);
    b.material(Material::kCloth);
    b.paint(rgb(0xA01E28));
    b.tube({{0.0f, 0.0f, 0.0f}, {0.001f, -0.018f, 0.0f}, {0.0f, -0.036f, 0.0f}}, [](float) { return 0.0012f; }, 5);
    b.material(Material::kMetal);
    b.paint(gold);
    b.ball({0.0f, -0.037f, 0.0f}, {0.0030f, 0.0030f, 0.0030f}, 8, 6);
    const auto tassel = [&b](float y, Color color) {
        b.material(Material::kCloth);
        for (int i = 0; i < 7; ++i) {
            const float a = static_cast<float>(i) * 0.898f;
            b.paint(mix(color, rgb(0x201014), 0.12f * static_cast<float>(i % 3)));
            b.tube({{std::cos(a) * 0.0014f, y, std::sin(a) * 0.0014f}, {std::cos(a) * 0.0034f, y - 0.026f, std::sin(a) * 0.0034f}}, [](float) { return 0.0011f; }, 4);
        }
    };
    if (id == "star") {
        std::vector<Point2> points;
        for (int i = 0; i < 10; ++i) {
            const float a = static_cast<float>(i) * 0.6283185f;
            const float r = i % 2 == 0 ? 0.0170f : 0.0075f;
            points.push_back({std::sin(a) * r, std::cos(a) * r - 0.056f});
        }
        b.paint(gold);
        b.plate(points, 0.006f);
    } else if (id == "bell") {
        b.paint(rgb(0xC08A3A));
        b.ball({0.0f, -0.052f, 0.0f}, {0.0135f, 0.0150f, 0.0135f}, 16, 12, true, [](Vec3 p) {
            const float wide = p.y < 0.0f ? 1.0f + 0.35f * p.y * p.y : 1.0f;
            return Vec3{p.x * wide, std::max(p.y, -0.8f), p.z * wide};
        });
        b.ball({0.0f, -0.067f, 0.0f}, {0.0036f, 0.0036f, 0.0036f}, 8, 6);
        tassel(-0.070f, rgb(0xA01E28));
    } else if (id == "lantern") {
        b.material(Material::kPlain);
        b.paint(rgb(0xE8402C), 0.55f);
        b.ball({0.0f, -0.054f, 0.0f}, {0.0150f, 0.0125f, 0.0150f}, 18, 12, true, [](Vec3 p) {
            const float rib = 1.0f - 0.07f * std::fabs(std::sin(std::atan2(p.z, p.x) * 6.0f));
            return Vec3{p.x * rib, p.y, p.z * rib};
        });
        b.material(Material::kMetal);
        b.paint(gold);
        b.cylinder({0.0f, -0.045f, 0.0f}, 0.0035f, 0.0075f, 0.0065f, 12);
        b.cylinder({0.0f, -0.068f, 0.0f}, 0.0035f, 0.0065f, 0.0075f, 12);
        tassel(-0.068f, rgb(0xE0B048));
    } else if (id == "fish") {
        b.paint(rgb(0xE88A2A));
        b.ball({0.0f, -0.058f, 0.0f}, {0.0075f, 0.0190f, 0.0110f}, 14, 12, true, [](Vec3 p) {
            const float thin = p.y < 0.0f ? 1.0f + 0.55f * p.y : 1.0f;
            return Vec3{p.x * thin, p.y, p.z * thin};
        });
        b.paint(rgb(0xF6D9A0));
        b.place(Mat4::translation({0.0f, -0.076f, 0.0f}) * Mat4::rotationY(1.5707963f));
        b.plate({{0.0f, 0.006f}, {0.0120f, -0.014f}, {0.0f, -0.008f}, {-0.0120f, -0.014f}}, 0.0018f);
        b.place(Mat4::translation({0.0f, -0.056f, 0.0f}) * Mat4::rotationY(1.5707963f));
        b.plate({{0.009f, 0.008f}, {0.018f, -0.004f}, {0.009f, -0.008f}}, 0.0018f);
        b.place(Mat4::identity());
    } else if (id == "lotus") {
        b.material(Material::kCloth);
        for (int ring = 0; ring < 2; ++ring) {
            for (int i = 0; i < 7; ++i) {
                const float a = (static_cast<float>(i) + 0.5f * static_cast<float>(ring)) * 0.8976f;
                const float open = ring == 0 ? 1.0f : 0.62f;
                b.sheet([=](float u, float v) {
                    const float w = 0.0062f * std::sin((0.08f + 0.92f * v) * 2.95f) * (u * 2.0f - 1.0f);
                    const float out = 0.0165f * open * std::sin(v * 1.35f);
                    return Vec3{std::cos(a) * out - std::sin(a) * w, -0.066f + 0.020f * v * v + 0.003f * static_cast<float>(ring), std::sin(a) * out + std::cos(a) * w};
                }, [](float, float v) { return mix(rgb(0xF6DCE4), rgb(0xE0588C), v); }, 4, 6, 0.0006f);
            }
        }
        b.material(Material::kMetal);
        b.paint(gold);
        b.ball({0.0f, -0.058f, 0.0f}, {0.0050f, 0.0050f, 0.0050f}, 10, 8);
        tassel(-0.066f, rgb(0x3E8C6A));
    } else if (id == "moon") {
        b.material(Material::kFloor);
        b.sheet([](float u, float v) {
            const float a = 0.55f + u * 5.18f;
            const float r = 0.0048f * std::sin(u * 3.14159f) + 0.0004f;
            const float c = v * 6.2831853f;
            return Vec3{std::sin(a) * (0.0130f + r * std::cos(c)), -0.056f + std::cos(a) * (0.0130f + r * std::cos(c)), r * std::sin(c)};
        }, [](float, float) { return rgb(0x9ED8C0); }, 26, 8, 0.0f, 0.15f);
        tassel(-0.070f, rgb(0x4A6EA8));
    }
}

}  // namespace

void GearModels::build() {
    for (std::size_t i = 1; i < kCharms.size(); ++i) {
        MeshBuilder builder;
        buildCharm(builder, kCharms[i].id);
        charms_[i].upload(builder);
    }
    const auto make = [this](Gear gear, const auto& shape) {
        MeshBuilder builder;
        shape(builder);
        meshes_[static_cast<std::size_t>(gear)].upload(builder);
    };
    const auto box = [&](Gear gear, Color color, bool large, Color mark) {
        make(gear, [=](MeshBuilder& b) {
            ammoBox(b, color, large);
            b.material(Material::kPlain);
            b.paint(mark, 0.5f);
            b.box({0.0f, 0.105f, 0.066f}, {0.20f, 0.028f, 0.008f});
        });
    };
    box(Gear::kShellAmmo, rgb(0xA8322C), true, rgb(0xFFD0A0));
    box(Gear::kHeavyAmmo, rgb(0x4A4F5C), true, rgb(0xE8F0FF));
    box(Gear::kCellAmmo, rgb(0x25405E), false, rgb(0x6FD0FF));
    make(Gear::kArrow, [](MeshBuilder& b) { arrowModel(b); });
    make(Gear::kKnife, knifeModel);
    make(Gear::kRocket, [](MeshBuilder& b) { rocketModel(b); });
    make(Gear::kArrowAmmo, [](MeshBuilder& b) {
        // A quiver.
        b.material(Material::kWood);
        b.paint(rgb(0x7A4A2A));
        b.cylinder({0.0f, 0.0f, 0.0f}, 0.22f, 0.050f, 0.060f, 14);
        b.paint(rgb(0xE2B04A));
        b.cylinder({0.0f, 0.18f, 0.0f}, 0.02f, 0.062f, 0.063f, 14);
        for (int i = 0; i < 4; ++i) {
            const float x = -0.026f + 0.052f * static_cast<float>(i % 2);
            const float z = -0.026f + 0.052f * static_cast<float>(i / 2);
            b.paint(rgb(0xD9B783));
            b.cylinder({x, 0.12f, z}, 0.18f, 0.006f, 0.006f, 6);
            b.paint(i % 2 == 0 ? rgb(0xD9202C) : rgb(0xF4F1EA));
            b.box({x, 0.30f, z}, {0.030f, 0.06f, 0.004f});
            b.box({x, 0.30f, z}, {0.004f, 0.06f, 0.030f});
        }
    });
    make(Gear::kRocketAmmo, [](MeshBuilder& b) {
        for (int i = 0; i < 2; ++i) {
            const float x = -0.055f + 0.11f * static_cast<float>(i);
            b.material(Material::kMetal);
            b.paint(rgb(0x5E6E42));
            b.cylinder({x, 0.0f, 0.0f}, 0.18f, 0.040f, 0.040f, 12);
            b.paint(rgb(0xD9202C));
            b.cylinder({x, 0.18f, 0.0f}, 0.10f, 0.050f, 0.004f, 12);
        }
    });
    make(Gear::kCrate, [](MeshBuilder& b) {
        // Wooden crate with a red cover, belts and metal edges. Stands on y = 0.
        b.material(Material::kWood);
        for (int i = 0; i < 7; ++i) {
            const float x = -0.60f + 0.20f * static_cast<float>(i);
            b.paint(i % 2 == 0 ? rgb(0x8C8A80) : rgb(0x7A776C));
            b.box({x, 0.62f, 0.0f}, {0.185f, 1.08f, 1.36f});
            b.box({0.0f, 0.62f, x}, {1.36f, 1.08f, 0.185f});
        }
        b.material(Material::kMetal);
        b.paint(rgb(0x4A4A44));
        for (const float x : {-0.68f, 0.68f}) {
            for (const float z : {-0.68f, 0.68f}) {
                b.box({x, 0.62f, z}, {0.10f, 1.20f, 0.10f});
            }
        }
        for (const float y : {0.07f, 1.14f}) {
            b.box({0.0f, y, 0.0f}, {1.48f, 0.10f, 1.48f});
        }
        b.material(Material::kPlaster);
        b.paint(rgb(0xC22A2E));
        b.box({0.0f, 1.24f, 0.0f}, {1.56f, 0.12f, 1.56f}, 0.94f, 0.94f);
        for (int i = 0; i < 6; ++i) {
            // The cover hangs down in points.
            const float x = -0.65f + 0.26f * static_cast<float>(i);
            for (const float s : {-1.0f, 1.0f}) {
                b.box({x, 1.10f, 0.765f * s}, {0.25f, i % 2 == 0 ? 0.30f : 0.20f, 0.025f});
                b.box({0.765f * s, 1.10f, x}, {0.025f, i % 2 == 0 ? 0.30f : 0.20f, 0.25f});
            }
        }
        b.paint(rgb(0x2E2A26));
        for (const float x : {-0.38f, 0.38f}) {
            b.box({x, 0.68f, 0.0f}, {0.09f, 1.27f, 1.60f});
            b.box({0.0f, 0.68f, x}, {1.60f, 1.27f, 0.09f});
        }
        // A golden star on every side.
        b.paint(rgb(0xFFC93C), 0.6f);
        for (int side = 0; side < 4; ++side) {
            for (int k = 0; k < 5; ++k) {
                const float a = static_cast<float>(k) * 1.2566f;
                const auto at = [](float turn, float r) { return Point2{std::sin(turn) * r, std::cos(turn) * r}; };
                b.place(Mat4::rotationY(static_cast<float>(side) * 1.5708f) * Mat4::translation({0.0f, 0.62f, 0.80f}));
                b.plate({{0.0f, 0.0f}, at(a + 0.628f, 0.10f), at(a, 0.24f), at(a - 0.628f, 0.10f)}, 0.03f);
            }
        }
        b.place(Mat4::identity());
    });
    const auto shape = [](Mesh& mesh, const auto& build) {
        MeshBuilder builder;
        build(builder);
        if (!builder.indices().empty()) {
            mesh.upload(builder);
        }
    };
    for (std::size_t i = 1; i < kGunCount; ++i) {
        const int id = static_cast<int>(i);
        const bool first = id == kDragonId;
        shape(whole_[i], [=](MeshBuilder& b) {
            if (first) {
                rifle(b);
            } else {
                buildGunBody(b, id);
                buildGunMagazine(b, id);
            }
        });
        // Only guns with a magazine come apart.
        const Gun& gun = gunOf(id);
        if (gun.magazine > 0 && gun.ammo != Ammo::kNone) {
            shape(bodies_[i], [=](MeshBuilder& b) { first ? rifleBody(b) : buildGunBody(b, id); });
            shape(magazines_[i], [=](MeshBuilder& b) { first ? rifleMagazine(b) : buildGunMagazine(b, id); });
        }
    }
    for (int body = 1; body <= kGunBodies; ++body) {
        const auto at = static_cast<std::size_t>(body - 1);
        shape(specials_[0][at], [=](MeshBuilder& b) {
            buildSpecialBody(b, body);
            buildSpecialMagazine(b, body);
        });
        shape(specials_[1][at], [=](MeshBuilder& b) { buildSpecialBody(b, body); });
        shape(specials_[2][at], [=](MeshBuilder& b) { buildSpecialMagazine(b, body); });
    }
    make(Gear::kRedDot, redDot);
    make(Gear::kHolo, holo);
    for (int level = 1; level <= 7; ++level) {
        make(static_cast<Gear>(static_cast<int>(Gear::kScope2) + level - 1), [level](MeshBuilder& b) { scope(b, level); });
    }
    make(Gear::kGrenade, grenade);
    make(Gear::kMedkit, medkit);
    make(Gear::kRifleAmmo, [](MeshBuilder& b) { ammoBox(b, rgb(0x4F6B45), true); });
    make(Gear::kPistolAmmo, [](MeshBuilder& b) { ammoBox(b, rgb(0x46618C), false); });
    make(Gear::kDrink, drink);
    for (std::size_t design = 0; design < kPacks.size(); ++design) {
        for (int level = 1; level <= 3; ++level) {
            MeshBuilder builder;
            packShape(builder, kPacks[design], level);
            packs_[design][static_cast<std::size_t>(level - 1)].upload(builder);
        }
    }
}

}  // namespace totoyo
