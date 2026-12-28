#include "scenes/gear.h"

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

void pistolMagazine(MeshBuilder& b) {
    b.material(Material::kMetal);
    b.paint(rgb(0x2C313C));
    sidePlate(b, {{-0.046f, 0.006f}, {0.000f, 0.006f}, {-0.020f, -0.094f}, {-0.064f, -0.090f}}, 0.022f);
    b.paint(kRed);
    sidePlate(b, {{-0.074f, -0.088f}, {-0.010f, -0.094f}, {-0.012f, -0.106f}, {-0.076f, -0.100f}}, 0.032f);
    b.paint(rgb(0xE2B04A));
    b.box({0.0f, 0.012f, -0.022f}, {0.010f, 0.012f, 0.036f});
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

// Longer and wider with every level.
void scope(MeshBuilder& b, int level) {
    const float size = static_cast<float>(level - 1) * 0.5f;  // 0 to 1
    const float back = -0.075f - 0.030f * size;
    const float front = 0.085f + 0.105f * size;
    const float bell = 0.029f + 0.012f * size;
    const float y = 0.158f + 0.006f * size;
    const Color lens = level == 1 ? rgb(0x5FE8FF) : level == 2 ? rgb(0x8A7BFF) : rgb(0xFF7A4F);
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
    b.paint(kRed);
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

void pistol(MeshBuilder& b) {
    b.material(Material::kMetal);
    b.paint(kSteel);
    sidePlate(b, {{-0.052f, 0.030f}, {0.150f, 0.030f}, {0.150f, 0.066f}, {-0.040f, 0.070f}}, 0.030f);
    b.paint(kDark);
    sidePlate(b, {{-0.050f, 0.008f}, {0.140f, 0.012f}, {0.140f, 0.032f}, {-0.050f, 0.032f}}, 0.027f);
    sidePlate(b, {{-0.052f, 0.012f}, {0.008f, 0.012f}, {-0.012f, -0.092f}, {-0.070f, -0.088f}}, 0.031f);
    sidePlate(b, {{0.004f, 0.010f}, {0.052f, 0.010f}, {0.046f, -0.022f}, {0.010f, -0.022f}}, 0.009f);
    b.paint(kSteel);
    barrel(b, {0.0f, 0.050f, 0.14f}, 0.035f, 0.0095f);
    b.paint(kRed);
    b.box({0.0f, 0.048f, -0.028f}, {0.033f, 0.022f, 0.012f});
    b.box({0.0f, 0.074f, 0.138f}, {0.006f, 0.010f, 0.010f});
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
    const std::string_view id = item.id;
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

void GearModels::build() {
    const auto make = [this](Gear gear, const auto& shape) {
        MeshBuilder builder;
        shape(builder);
        meshes_[static_cast<std::size_t>(gear)].upload(builder);
    };
    make(Gear::kRifle, rifle);
    make(Gear::kRifleBody, rifleBody);
    make(Gear::kRifleMagazine, rifleMagazine);
    make(Gear::kPistolMagazine, pistolMagazine);
    make(Gear::kRedDot, redDot);
    make(Gear::kScope2, [](MeshBuilder& b) { scope(b, 1); });
    make(Gear::kScope4, [](MeshBuilder& b) { scope(b, 2); });
    make(Gear::kScope6, [](MeshBuilder& b) { scope(b, 3); });
    make(Gear::kPistol, pistol);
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
