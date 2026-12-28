#include "scenes/guns.h"

#include <cmath>
#include <vector>

#include "game/weapons.h"

namespace totoyo {
namespace {

const Color kSteel = rgb(0x4A505E);
const Color kDark = rgb(0x24272F);
const Color kBlack = rgb(0x15161B);
const Color kSilver = rgb(0xB9C2CF);
const Color kWood = rgb(0x8C5630);
const Color kDarkWood = rgb(0x5E3820);
const Color kTan = rgb(0xB79B6C);
const Color kOlive = rgb(0x5E6E42);
const Color kGold = rgb(0xE8B23A);
const Color kRed = rgb(0xD9202C);
const Color kBrass = rgb(0xE2B04A);

// Side outline: x goes to the front, y goes up. thick is across.
void side(MeshBuilder& b, const std::vector<Point2>& outline, float thick, float x = 0.0f) {
    b.place(Mat4::translation({x, 0.0f, 0.0f}) * Mat4::rotationY(-1.5707963f));
    b.plate(outline, thick);
    b.place(Mat4::identity());
}
void slab(MeshBuilder& b, float z0, float z1, float y0, float y1, float thick) {
    side(b, {{z0, y0}, {z1, y0}, {z1, y1}, {z0, y1}}, thick);
}
void pipe(MeshBuilder& b, float z0, float z1, float y, float radius, int sides = 12, float x = 0.0f) {
    b.tube({{x, y, z0}, {x, y, z1}}, [radius](float) { return radius; }, sides);
}
void ring(MeshBuilder& b, Vec3 middle, float radius, float thick, int sides = 18) {
    std::vector<Vec3> points;
    for (int i = 0; i <= sides; ++i) {
        const float a = static_cast<float>(i) / static_cast<float>(sides) * 6.2831853f;
        points.push_back(middle + Vec3{std::cos(a) * radius, std::sin(a) * radius, 0.0f});
    }
    b.tube(points, [thick](float) { return thick; }, 6);
}
void orb(MeshBuilder& b, Vec3 middle, float radius, Color color) {
    b.paintGlowing(color);
    b.ball(middle, {radius, radius, radius}, 12, 8);
}

void grip(MeshBuilder& b, Color color, float thick = 0.036f) {
    b.paint(color);
    side(b, {{-0.052f, 0.030f}, {0.010f, 0.030f}, {-0.012f, -0.100f}, {-0.066f, -0.095f}}, thick);
}
void trigger(MeshBuilder& b) {
    b.paint(kDark);
    side(b, {{0.005f, 0.022f}, {0.062f, 0.022f}, {0.056f, -0.016f}, {0.012f, -0.016f}}, 0.010f);
}
void frame(MeshBuilder& b, Color color, float back = -0.13f, float front = 0.17f, float thick = 0.050f) {
    b.paint(color);
    side(b, {{back, 0.022f}, {front, 0.018f}, {front, 0.096f}, {back + 0.03f, 0.096f}, {back, 0.080f}}, thick);
}
// Rail with small teeth on top.
void rail(MeshBuilder& b, float z0, float z1) {
    b.paint(kDark);
    slab(b, z0, z1, 0.094f, 0.102f, 0.022f);
    for (float z = z0 + 0.01f; z < z1 - 0.008f; z += 0.024f) {
        b.box({0.0f, 0.105f, z}, {0.022f, 0.006f, 0.011f});
    }
}
void barrel(MeshBuilder& b, float z0, float z1, float radius, float brake, Color color = kSteel, float y = 0.055f) {
    b.paint(color);
    pipe(b, z0, z1, y, radius);
    if (brake > 0.0f) {
        b.paint(kDark);
        pipe(b, z1 - 0.075f, z1, y, brake);
        for (int i = 0; i < 2; ++i) {
            b.paint(kBlack);
            b.box({0.0f, y, z1 - 0.052f + 0.026f * static_cast<float>(i)}, {brake * 2.06f, 0.010f, 0.010f});
        }
    }
}
void handGuard(MeshBuilder& b, Color color, float z0, float z1, float thick, Color stripe) {
    b.paint(color);
    side(b, {{z0, 0.016f}, {z1, 0.026f}, {z1, 0.084f}, {z0, 0.094f}}, thick);
    b.paint(stripe);
    for (float z = z0 + 0.045f; z < z1 - 0.02f; z += 0.055f) {
        b.box({0.0f, 0.054f, z}, {thick + 0.004f, 0.012f, 0.030f});
    }
}
enum class Stock { kFull, kLight, kWood, kFolded, kThumb };
void stock(MeshBuilder& b, Stock kind, Color color, float back = -0.35f) {
    b.paint(color);
    switch (kind) {
        case Stock::kFull:
            side(b, {{-0.12f, 0.088f}, {-0.12f, 0.030f}, {back * 0.65f, 0.016f}, {back, -0.040f}, {back, 0.092f}, {back * 0.72f, 0.090f}}, 0.040f);
            break;
        case Stock::kLight:
            b.paint(kDark);
            pipe(b, back + 0.03f, -0.11f, 0.066f, 0.014f, 8);
            b.paint(color);
            side(b, {{back, -0.045f}, {back + 0.035f, -0.045f}, {back + 0.10f, 0.050f}, {back + 0.10f, 0.084f}, {back, 0.084f}}, 0.034f);
            break;
        case Stock::kWood:
            side(b, {{-0.09f, 0.082f}, {-0.02f, 0.022f}, {-0.075f, -0.052f}, {-0.115f, -0.030f}, {back, -0.075f}, {back, 0.056f}, {-0.16f, 0.066f}}, 0.040f);
            break;
        case Stock::kFolded:
            b.paint(kDark);
            pipe(b, back * 0.6f, -0.10f, 0.074f, 0.008f, 6, 0.016f);
            pipe(b, back * 0.6f, -0.10f, 0.074f, 0.008f, 6, -0.016f);
            b.box({0.0f, 0.036f, back * 0.6f}, {0.044f, 0.098f, 0.014f});
            return;
        case Stock::kThumb:
            side(b, {{-0.10f, 0.088f}, {-0.10f, 0.060f}, {-0.17f, 0.054f}, {-0.18f, -0.010f}, {-0.07f, -0.060f}, {-0.08f, -0.086f},
                     {-0.21f, -0.052f}, {back, -0.066f}, {back, 0.092f}}, 0.042f);
            break;
    }
    b.paint(kBlack);
    b.box({0.0f, 0.022f, back - 0.006f}, {0.044f, 0.125f, 0.016f});
}
// Fixed sights for guns without rail.
void ironSight(MeshBuilder& b, float z0, float z1) {
    b.paint(kDark);
    b.box({0.0f, 0.106f, z0}, {0.022f, 0.018f, 0.012f});
    b.box({0.0f, 0.094f, z1}, {0.008f, 0.046f, 0.012f}, 0.6f, 0.6f);
}
void bipod(MeshBuilder& b, float z, float spread, float drop) {
    b.paint(kDark);
    for (const float s : {-1.0f, 1.0f}) {
        b.tube({{0.012f * s, 0.030f, z}, {spread * s, drop, z + 0.03f}}, [](float) { return 0.008f; }, 6);
        b.box({spread * s, drop, z + 0.03f}, {0.022f, 0.012f, 0.032f});
    }
}
void curvedMagazine(MeshBuilder& b, Color color, float z, float length, float bend, float thick = 0.030f) {
    b.paint(color);
    side(b, {{z - 0.035f, 0.024f}, {z + 0.035f, 0.024f}, {z + 0.035f + bend * 0.5f, -length * 0.55f}, {z + 0.035f + bend, -length},
             {z - 0.035f + bend, -length - 0.012f}, {z - 0.035f + bend * 0.5f, -length * 0.55f}}, thick);
}
void straightMagazine(MeshBuilder& b, Color color, float z, float length, float wide = 0.030f, float thick = 0.028f) {
    b.paint(color);
    slab(b, z - wide, z + wide, -length, 0.024f, thick);
    b.paint(kBlack);
    slab(b, z - wide - 0.004f, z + wide + 0.004f, -length - 0.010f, -length, thick + 0.006f);
}
void pistolBase(MeshBuilder& b, Color slide, Color body, float front, float y1 = 0.070f) {
    b.paint(slide);
    side(b, {{-0.052f, 0.030f}, {front, 0.030f}, {front, y1 - 0.004f}, {-0.040f, y1}}, 0.030f);
    b.paint(body);
    side(b, {{-0.050f, 0.006f}, {front - 0.012f, 0.010f}, {front - 0.012f, 0.032f}, {-0.050f, 0.032f}}, 0.027f);
    side(b, {{-0.052f, 0.012f}, {0.008f, 0.012f}, {-0.012f, -0.092f}, {-0.070f, -0.088f}}, 0.031f);
    side(b, {{0.004f, 0.010f}, {0.052f, 0.010f}, {0.046f, -0.022f}, {0.010f, -0.022f}}, 0.009f);
}
// Blade along +y: a flat outline in x and y with a bright edge.
void blade(MeshBuilder& b, const std::vector<Point2>& shape, float thick, Color color, Color edge) {
    b.material(Material::kMetal);
    b.paint(color);
    b.plate(shape, thick);
    std::vector<Point2> inner;
    Point2 middle{};
    for (const Point2& p : shape) {
        middle.x += p.x / static_cast<float>(shape.size());
        middle.y += p.y / static_cast<float>(shape.size());
    }
    for (const Point2& p : shape) {
        inner.push_back({middle.x + (p.x - middle.x) * 0.55f, middle.y + (p.y - middle.y) * 0.86f});
    }
    b.paint(edge, 0.35f);
    b.plate(inner, thick + 0.003f);
}
void handle(MeshBuilder& b, float from, float to, float radius, Color color, Color wrap) {
    b.material(Material::kWood);
    b.paint(color);
    b.cylinder({0.0f, from, 0.0f}, to - from, radius, radius, 10);
    b.paint(wrap);
    for (float y = from + 0.02f; y < to - 0.01f; y += 0.034f) {
        b.cylinder({0.0f, y, 0.0f}, 0.012f, radius * 1.12f, radius * 1.12f, 10);
    }
}

}  // namespace

void arrowModel(MeshBuilder& b, const Mat4& at) {
    b.place(at);
    b.material(Material::kWood);
    b.paint(rgb(0xD9B783));
    pipe(b, -0.62f, 0.0f, 0.0f, 0.008f, 6);
    b.material(Material::kMetal);
    b.paint(kSilver);
    b.tube({{0.0f, 0.0f, -0.01f}, {0.0f, 0.0f, 0.07f}}, [](float t) { return 0.020f * (1.0f - t); }, 6);
    b.material(Material::kPlain);
    for (int i = 0; i < 3; ++i) {
        b.paint(i == 0 ? kRed : rgb(0xF4F1EA));
        b.place(at * Mat4::rotationZ(static_cast<float>(i) * 2.0944f));
        b.box({0.0f, 0.026f, -0.55f}, {0.004f, 0.040f, 0.12f}, 1.0f, 0.6f);
    }
    b.place(Mat4::identity());
}

void knifeModel(MeshBuilder& b) {
    b.material(Material::kMetal);
    b.paint(kSilver);
    side(b, {{0.02f, -0.018f}, {0.12f, -0.020f}, {0.20f, 0.0f}, {0.12f, 0.020f}, {0.02f, 0.018f}}, 0.008f);
    b.paint(kDark);
    side(b, {{-0.10f, -0.010f}, {0.03f, -0.012f}, {0.03f, 0.012f}, {-0.10f, 0.010f}}, 0.014f);
    ring(b, {0.0f, 0.0f, -0.12f}, 0.018f, 0.004f, 12);
}

void rocketModel(MeshBuilder& b, const Mat4& at) {
    b.place(at);
    b.material(Material::kMetal);
    b.paint(kOlive);
    pipe(b, -0.22f, 0.10f, 0.0f, 0.040f);
    b.paint(kRed);
    b.tube({{0.0f, 0.0f, 0.10f}, {0.0f, 0.0f, 0.24f}}, [](float t) { return 0.052f * (1.0f - t) + 0.004f; }, 12);
    b.paint(kGold);
    pipe(b, 0.07f, 0.10f, 0.0f, 0.052f);
    b.paint(kDark);
    for (int i = 0; i < 4; ++i) {
        b.place(at * Mat4::rotationZ(static_cast<float>(i) * 1.5707963f));
        b.box({0.0f, 0.066f, -0.19f}, {0.007f, 0.07f, 0.08f}, 1.0f, 0.5f);
    }
    b.place(Mat4::identity());
}

namespace {

const Color kPearl = rgb(0xEEEAF6);
const Color kViolet = rgb(0x6A48C8);
const Color kMoon = rgb(0xC09CFF);
const Color kEmerald = rgb(0x0F5E48);
const Color kEmeraldLight = rgb(0x2EA880);
const Color kNagaLight = rgb(0x5CFFB4);

// A flower on both sides of a gun, seen from the side.
void lotusSign(MeshBuilder& b, float z, float y, float size, float half) {
    for (const float s : {-1.0f, 1.0f}) {
        for (int ring_ = 0; ring_ < 2; ++ring_) {
            const int count = ring_ == 0 ? 7 : 5;
            for (int i = 0; i < count; ++i) {
                const float a = (static_cast<float>(i) - static_cast<float>(count - 1) * 0.5f) * (ring_ == 0 ? 0.42f : 0.36f);
                const float r = size * (ring_ == 0 ? 1.0f : 0.68f);
                const auto at = [&](float along, float aside) {
                    return Vec3{s * (half + 0.0015f + 0.001f * static_cast<float>(ring_)), y + std::cos(a) * along - std::sin(a) * aside, z + std::sin(a) * along + std::cos(a) * aside};
                };
                b.paintGlowing(ring_ == 0 ? mix(kMoon, kViolet, 0.35f) : mix(kMoon, rgb(0xFFFFFF), 0.65f));
                const Vec3 p[4] = {at(0.0f, 0.0f), at(r * 0.55f, r * 0.17f), at(r, 0.0f), at(r * 0.55f, -r * 0.17f)};
                s > 0.0f ? b.quad(p[0], p[1], p[2], p[3]) : b.quad(p[3], p[2], p[1], p[0]);
                s > 0.0f ? b.quad(p[3], p[2], p[1], p[0]) : b.quad(p[0], p[1], p[2], p[3]);
            }
        }
    }
}

// A naga head with an open hood. The neck starts at the place and looks to +z.
void nagaHead(MeshBuilder& b, Vec3 at, float size, float lift) {
    b.paint(kGold);
    b.tube({at, at + Vec3{0.0f, lift * 0.55f, size * 0.10f}, at + Vec3{0.0f, lift, size * 0.55f}, at + Vec3{0.0f, lift * 0.92f, size * 1.05f}},
           [size](float v) { return size * (0.17f + 0.07f * std::sin(v * 3.0f)) * (v > 0.9f ? 0.6f : 1.0f); }, 8);
    // The hood stands behind the head like a flame.
    b.place(Mat4::translation(at + Vec3{0.0f, lift * 0.70f, size * 0.12f}));
    b.paint(kEmeraldLight);
    b.plate({{-0.10f * size, -0.45f * size}, {0.10f * size, -0.45f * size}, {0.40f * size, 0.05f * size}, {0.30f * size, 0.50f * size}, {0.0f, 1.0f * size}, {-0.30f * size, 0.50f * size}, {-0.40f * size, 0.05f * size}}, size * 0.07f);
    b.paint(kGold);
    b.plate({{-0.06f * size, -0.40f * size}, {0.06f * size, -0.40f * size}, {0.22f * size, 0.08f * size}, {0.0f, 0.72f * size}, {-0.22f * size, 0.08f * size}}, size * 0.12f);
    b.place(Mat4::identity());
    for (const float s : {-1.0f, 1.0f}) {
        b.paintGlowing(kNagaLight);
        b.ball(at + Vec3{s * size * 0.15f, lift + size * 0.06f, size * 0.70f}, {size * 0.06f, size * 0.06f, size * 0.08f}, 6, 4);
    }
}

}  // namespace

void buildSpecialMagazine(MeshBuilder& b, int body) {
    b.material(Material::kMetal);
    if (body == 1) {
        // Behind the hand, with a clear window full of moonlight.
        b.paint(kPearl);
        side(b, {{-0.205f, 0.020f}, {-0.125f, 0.020f}, {-0.112f, -0.090f}, {-0.090f, -0.175f}, {-0.165f, -0.190f}, {-0.190f, -0.095f}}, 0.030f);
        b.paintGlowing(kMoon);
        side(b, {{-0.178f, -0.020f}, {-0.148f, -0.020f}, {-0.136f, -0.092f}, {-0.120f, -0.150f}, {-0.146f, -0.156f}, {-0.166f, -0.094f}}, 0.033f);
        b.paint(kGold);
        side(b, {{-0.086f, -0.172f}, {-0.082f, -0.188f}, {-0.168f, -0.204f}, {-0.170f, -0.188f}}, 0.035f);
        return;
    }
    // A strong curve like the back of a snake, with golden ribs.
    b.paint(kEmerald);
    const auto curve = [](float t, float across) {
        const float a = t * 0.95f;
        return Point2{0.100f + 0.205f * (1.0f - std::cos(a)) + across * std::cos(a), 0.022f - 0.225f * std::sin(a) + across * std::sin(a)};
    };
    for (int i = 0; i < 5; ++i) {
        const float t0 = static_cast<float>(i) / 5.0f;
        const float t1 = static_cast<float>(i + 1) / 5.0f;
        b.paint(i % 2 == 0 ? kEmerald : mix(kEmerald, kEmeraldLight, 0.45f));
        side(b, {curve(t0, -0.034f), curve(t1, -0.034f), curve(t1, 0.036f), curve(t0, 0.036f)}, 0.030f);
        b.paint(kGold);
        side(b, {curve(t1 - 0.035f, -0.036f), curve(t1, -0.036f), curve(t1, 0.038f), curve(t1 - 0.035f, 0.038f)}, 0.034f);
    }
    b.paintGlowing(kNagaLight);
    for (int i = 0; i < 4; ++i) {
        const float t = 0.12f + 0.2f * static_cast<float>(i);
        side(b, {curve(t, -0.012f), curve(t + 0.04f, 0.001f), curve(t, 0.014f), curve(t - 0.04f, 0.001f)}, 0.033f);
    }
}

void buildSpecialBody(MeshBuilder& b, int body) {
    b.material(Material::kMetal);
    if (body == 1) {
        // Bullpup: the magazine sits behind the grip, a long handle runs over the top.
        b.paint(kPearl);
        side(b, {{-0.360f, -0.050f}, {-0.335f, -0.062f}, {-0.235f, -0.012f}, {-0.060f, 0.008f}, {0.160f, 0.010f}, {0.205f, 0.030f}, {0.205f, 0.064f}, {-0.250f, 0.072f}, {-0.362f, 0.060f}}, 0.050f);
        b.paint(rgb(0x3A2C6C));
        side(b, {{-0.340f, -0.034f}, {-0.250f, 0.002f}, {-0.110f, 0.020f}, {-0.110f, 0.040f}, {-0.340f, 0.044f}}, 0.054f);
        b.paint(kBlack);
        b.box({0.0f, 0.004f, -0.367f}, {0.046f, 0.118f, 0.016f});
        b.paint(kPearl);
        side(b, {{-0.200f, 0.066f}, {-0.170f, 0.100f}, {0.205f, 0.100f}, {0.250f, 0.060f}, {0.205f, 0.060f}, {0.185f, 0.084f}, {-0.150f, 0.084f}, {-0.165f, 0.066f}}, 0.024f);
        rail(b, -0.120f, 0.170f);
        grip(b, kViolet);
        trigger(b);
        b.paint(kPearl);
        side(b, {{0.180f, 0.006f}, {0.400f, 0.016f}, {0.420f, 0.034f}, {0.400f, 0.078f}, {0.180f, 0.070f}}, 0.048f);
        b.paint(kViolet);
        side(b, {{0.200f, -0.004f}, {0.385f, 0.004f}, {0.370f, 0.024f}, {0.205f, 0.022f}}, 0.040f);
        b.paint(kGold);
        for (const float z : {0.176f, 0.408f}) {
            slab(b, z, z + 0.008f, 0.002f, 0.080f, 0.054f);
        }
        b.paintGlowing(kMoon);
        for (int i = 0; i < 4; ++i) {
            const float z = 0.222f + 0.044f * static_cast<float>(i);
            side(b, {{z, 0.046f}, {z + 0.030f, 0.046f}, {z + 0.036f, 0.056f}, {z + 0.006f, 0.056f}}, 0.0515f);
        }
        lotusSign(b, -0.010f, 0.020f, 0.042f, 0.025f);
        lotusSign(b, -0.290f, -0.004f, 0.040f, 0.027f);
        // A long silencer with rings, and petals that open around it.
        b.paint(rgb(0x4A4070));
        pipe(b, 0.400f, 0.470f, 0.046f, 0.012f);
        b.paint(kPearl);
        pipe(b, 0.465f, 0.655f, 0.046f, 0.0205f, 14);
        b.paint(kGold);
        for (const float z : {0.468f, 0.560f, 0.648f}) {
            pipe(b, z, z + 0.008f, 0.046f, 0.0228f, 14);
        }
        for (int i = 0; i < 6; ++i) {
            b.place(Mat4::translation({0.0f, 0.046f, 0.430f}) * Mat4::rotationZ(static_cast<float>(i) * 1.0471976f + 0.5f));
            b.paint(mix(kMoon, rgb(0xFFFFFF), 0.35f), 0.55f);
            const Vec3 p[4] = {{0.0f, 0.016f, 0.0f}, {-0.012f, 0.030f, 0.030f}, {0.0f, 0.046f, 0.075f}, {0.012f, 0.030f, 0.030f}};
            b.quad(p[0], p[1], p[2], p[3]);
            b.quad(p[3], p[2], p[1], p[0]);
        }
        b.place(Mat4::identity());
        return;
    }
    // AK: a stamped body with a round cover, a gas tube above the barrel and lacquered wood.
    b.paint(rgb(0x2A2E30));
    side(b, {{-0.120f, 0.022f}, {0.165f, 0.018f}, {0.165f, 0.074f}, {-0.120f, 0.074f}}, 0.044f);
    b.paint(kGold);
    side(b, {{-0.118f, 0.072f}, {0.110f, 0.072f}, {0.104f, 0.094f}, {-0.090f, 0.098f}, {-0.112f, 0.090f}}, 0.036f);
    b.paint(rgb(0x2A2E30));
    for (float z = -0.080f; z < 0.090f; z += 0.028f) {
        b.box({0.0f, 0.094f, z}, {0.038f, 0.010f, 0.007f});
    }
    slab(b, 0.105f, 0.165f, 0.074f, 0.102f, 0.034f);
    b.paint(kEmerald);
    side(b, {{-0.052f, 0.026f}, {0.008f, 0.026f}, {-0.018f, -0.104f}, {-0.072f, -0.098f}}, 0.034f);
    trigger(b);
    b.paint(kEmerald);
    side(b, {{-0.118f, 0.074f}, {-0.118f, 0.020f}, {-0.345f, -0.070f}, {-0.362f, 0.040f}, {-0.340f, 0.050f}}, 0.036f);
    b.paint(kGold);
    side(b, {{-0.342f, -0.072f}, {-0.358f, -0.070f}, {-0.374f, 0.040f}, {-0.358f, 0.044f}}, 0.042f);
    // The snake on the stock: a golden wave with a stone in every bend.
    for (const float s : {-1.0f, 1.0f}) {
        std::vector<Vec3> wave;
        for (int i = 0; i <= 18; ++i) {
            const float t = static_cast<float>(i) / 18.0f;
            wave.push_back({s * 0.0185f, 0.044f - 0.040f * t + 0.015f * std::sin(t * 11.0f) * (0.4f + 0.6f * t), -0.128f - 0.200f * t});
        }
        b.paint(kGold);
        b.tube(wave, [](float v) { return 0.0052f - 0.0026f * v; }, 6);
        b.paintGlowing(kNagaLight);
        for (const float t : {0.16f, 0.44f, 0.72f}) {
            b.ball({s * 0.019f, 0.048f - 0.040f * t, -0.128f - 0.200f * t}, {0.003f, 0.006f, 0.006f}, 6, 4);
        }
    }
    b.paint(kEmerald);
    side(b, {{0.165f, 0.012f}, {0.360f, 0.018f}, {0.360f, 0.052f}, {0.165f, 0.054f}}, 0.044f);
    side(b, {{0.180f, 0.066f}, {0.345f, 0.066f}, {0.345f, 0.092f}, {0.180f, 0.092f}}, 0.036f);
    b.paint(kGold);
    for (const float z : {0.163f, 0.258f, 0.356f}) {
        slab(b, z, z + 0.009f, 0.008f, 0.096f, 0.048f);
    }
    b.paintGlowing(kNagaLight);
    for (int i = 0; i < 4; ++i) {
        const float z = 0.186f + 0.046f * static_cast<float>(i);
        side(b, {{z, 0.034f}, {z + 0.012f, 0.044f}, {z + 0.024f, 0.034f}, {z + 0.012f, 0.024f}}, 0.0475f);
    }
    b.paint(kSteel);
    pipe(b, 0.360f, 0.660f, 0.040f, 0.0105f);
    pipe(b, 0.345f, 0.455f, 0.078f, 0.0095f);
    b.paint(kGold);
    slab(b, 0.440f, 0.468f, 0.030f, 0.088f, 0.026f);
    // Three naga heads guard the front sight, the way they guard a temple.
    nagaHead(b, {0.0f, 0.050f, 0.500f}, 0.062f, 0.052f);
    nagaHead(b, {0.018f, 0.044f, 0.492f}, 0.044f, 0.036f);
    nagaHead(b, {-0.018f, 0.044f, 0.492f}, 0.044f, 0.036f);
    b.paint(kGold);
    b.tube({{0.0f, 0.040f, 0.600f}, {0.0f, 0.040f, 0.660f}}, [](float v) { return 0.0155f + 0.0055f * v; }, 10);
    b.paint(kBlack);
    b.box({0.0f, 0.046f, 0.634f}, {0.044f, 0.010f, 0.012f});
}

void buildGunMagazine(MeshBuilder& b, int id) {
    b.material(Material::kMetal);
    switch (id) {
        case 2: straightMagazine(b, kDark, 0.105f, 0.235f, 0.020f, 0.024f); break;
        case 3: straightMagazine(b, rgb(0x8FA4BC), 0.115f, 0.075f, 0.042f); break;
        case 4: straightMagazine(b, kTan, 0.110f, 0.120f, 0.040f); break;
        case 6:
            b.paint(kOlive);
            b.box({0.035f, -0.075f, 0.105f}, {0.115f, 0.150f, 0.150f});
            b.paint(kBrass);
            for (int i = 0; i < 5; ++i) {
                b.box({0.026f, 0.012f + 0.010f * static_cast<float>(i), 0.105f}, {0.050f, 0.007f, 0.052f});
            }
            break;
        case 7:
            b.paint(kDark);
            b.place(Mat4::translation({0.0f, -0.075f, -0.10f}) * Mat4::rotationZ(1.5707963f));
            b.cylinder({0.0f, -0.075f, 0.0f}, 0.15f, 0.085f, 0.085f, 18);
            b.paint(rgb(0xF09A2A));
            b.cylinder({0.0f, -0.078f, 0.0f}, 0.156f, 0.050f, 0.050f, 14);
            b.place(Mat4::identity());
            break;
        case 9:
            // Cylinder with six chambers.
            b.paint(kSilver);
            pipe(b, 0.004f, 0.066f, 0.040f, 0.030f, 12);
            b.paint(kDark);
            for (int i = 0; i < 6; ++i) {
                const float a = static_cast<float>(i) * 1.0472f;
                b.box({std::cos(a) * 0.0285f, 0.040f + std::sin(a) * 0.0285f, 0.036f}, {0.010f, 0.010f, 0.050f});
            }
            break;
        case 8:
        case 10:
        case 37:
            b.paint(rgb(0x2C313C));
            side(b, {{-0.046f, 0.006f}, {0.000f, 0.006f}, {-0.020f, -0.094f}, {-0.064f, -0.090f}}, 0.022f);
            b.paint(kRed);
            side(b, {{-0.074f, -0.088f}, {-0.010f, -0.094f}, {-0.012f, -0.106f}, {-0.076f, -0.100f}}, 0.032f);
            break;
        case 11: straightMagazine(b, kSteel, 0.110f, 0.045f, 0.040f); break;
        case 12: straightMagazine(b, kSteel, 0.110f, 0.120f, 0.036f); break;
        case 13: straightMagazine(b, rgb(0x33302A), 0.110f, 0.150f, 0.044f, 0.032f); break;
        case 14: curvedMagazine(b, kDark, 0.100f, 0.165f, 0.045f); break;
        case 15: curvedMagazine(b, rgb(0x3A3350), 0.100f, 0.170f, 0.040f); break;
        case 16:
            b.paint(rgb(0x33302A));
            b.box({0.0f, -0.055f, 0.10f}, {0.075f, 0.13f, 0.12f});
            b.paint(kBrass);
            b.box({0.0f, 0.015f, 0.10f}, {0.050f, 0.018f, 0.10f});
            break;
        case 17:
            // Drum that turns.
            b.paint(kOlive);
            pipe(b, 0.05f, 0.17f, 0.030f, 0.074f, 16);
            b.paint(kDark);
            for (int i = 0; i < 6; ++i) {
                const float a = static_cast<float>(i) * 1.0472f + 0.5f;
                pipe(b, 0.166f, 0.174f, 0.030f + std::sin(a) * 0.046f, 0.018f, 10, std::cos(a) * 0.046f);
            }
            break;
        case 18:
            rocketModel(b, Mat4::translation({0.0f, 0.085f, 0.52f}));
            b.place(Mat4::identity());
            break;
        case 27: orb(b, {0.0f, -0.045f, 0.11f}, 0.045f, rgb(0x6FD0FF)); b.paint(kDark); slab(b, 0.07f, 0.15f, -0.020f, 0.020f, 0.050f); break;
        case 28: b.paint(kDark); slab(b, 0.06f, 0.15f, -0.120f, 0.020f, 0.034f); b.paintGlowing(rgb(0xFF5A4A)); slab(b, 0.085f, 0.125f, -0.100f, 0.0f, 0.038f); break;
        case 29: b.paintGlowing(rgb(0xB884FF)); pipe(b, 0.05f, 0.17f, -0.035f, 0.034f); b.paint(kDark); pipe(b, 0.04f, 0.06f, -0.035f, 0.040f); pipe(b, 0.16f, 0.18f, -0.035f, 0.040f); break;
        case 30: b.paint(rgb(0xDDE6F0)); slab(b, 0.05f, 0.17f, -0.085f, 0.020f, 0.050f); b.paintGlowing(rgb(0x6FD0FF)); slab(b, 0.07f, 0.15f, -0.060f, -0.035f, 0.054f); break;
        case 31: b.paintGlowing(rgb(0x7CFF9E)); b.place(Mat4::translation({0.0f, -0.010f, 0.11f})); b.cylinder({0.0f, -0.055f, 0.0f}, 0.05f, 0.060f, 0.060f, 16); b.place(Mat4::identity()); break;
        case 32: orb(b, {0.0f, -0.030f, 0.11f}, 0.040f, rgb(0xFF9CCB)); break;
        case 34: curvedMagazine(b, kGold, 0.100f, 0.190f, 0.055f, 0.032f); break;
        case 35: b.paint(rgb(0xF4C430)); pipe(b, 0.04f, 0.18f, -0.030f, 0.050f); b.paint(kRed); pipe(b, 0.08f, 0.14f, -0.030f, 0.052f); break;
        case 36: orb(b, {0.0f, -0.045f, 0.10f}, 0.048f, rgb(0x8A5CF0)); break;
        case 39: b.paint(kOlive); b.box({0.055f, -0.045f, 0.10f}, {0.12f, 0.17f, 0.19f}); b.paint(kBrass); for (int i = 0; i < 6; ++i) { b.box({0.030f, 0.020f + 0.010f * static_cast<float>(i), 0.10f}, {0.055f, 0.007f, 0.055f}); } break;
        case 40: b.paintGlowing(rgb(0x7CF0A0)); pipe(b, 0.05f, 0.16f, -0.040f, 0.045f); b.paint(rgb(0xF2F4F8)); pipe(b, 0.04f, 0.06f, -0.040f, 0.050f); pipe(b, 0.15f, 0.17f, -0.040f, 0.050f); break;
        default: break;  // nothing to take out
    }
}

void buildGunBody(MeshBuilder& b, int id) {
    b.material(Material::kMetal);
    switch (id) {
        case 2:  // SMG: short, with a tall frame and a front grip
            frame(b, rgb(0x2B3442), -0.11f, 0.20f, 0.046f);
            grip(b, kBlack);
            trigger(b);
            stock(b, Stock::kFolded, kDark);
            rail(b, -0.08f, 0.20f);
            handGuard(b, kDark, 0.20f, 0.36f, 0.050f, rgb(0xF2C531));
            b.paint(kBlack);
            side(b, {{0.30f, 0.020f}, {0.345f, 0.022f}, {0.335f, -0.055f}, {0.300f, -0.055f}}, 0.030f);
            barrel(b, 0.36f, 0.46f, 0.010f, 0.017f);
            break;
        case 3:  // Sniper: white and ice blue, with a long barrel
            frame(b, rgb(0xE6EDF5), -0.12f, 0.20f, 0.052f);
            stock(b, Stock::kThumb, rgb(0xE6EDF5), -0.42f);
            b.paint(rgb(0x5FB4E8));
            slab(b, -0.40f, -0.20f, 0.080f, 0.108f, 0.036f);
            trigger(b);
            handGuard(b, rgb(0xC9D8E8), 0.20f, 0.50f, 0.054f, rgb(0x5FB4E8));
            barrel(b, 0.50f, 0.98f, 0.0125f, 0.022f);
            rail(b, -0.07f, 0.24f);
            b.paint(kDark);
            b.tube({{-0.02f, 0.080f, -0.05f}, {-0.060f, 0.066f, -0.055f}}, [](float) { return 0.007f; }, 6);
            b.ball({-0.066f, 0.064f, -0.056f}, {0.013f, 0.013f, 0.013f}, 8, 6);
            bipod(b, 0.47f, 0.10f, -0.13f);
            break;
        case 4:  // DMR
            frame(b, kTan);
            grip(b, kDark);
            trigger(b);
            stock(b, Stock::kFull, kTan, -0.38f);
            handGuard(b, kDark, 0.17f, 0.46f, 0.054f, kTan);
            barrel(b, 0.46f, 0.82f, 0.012f, 0.019f);
            rail(b, -0.09f, 0.42f);
            break;
        case 5:  // Shotgun with a pump
            frame(b, kSteel, -0.11f, 0.19f, 0.050f);
            stock(b, Stock::kWood, kWood, -0.37f);
            trigger(b);
            barrel(b, 0.19f, 0.62f, 0.0165f, 0.0f, kSteel, 0.066f);
            barrel(b, 0.19f, 0.56f, 0.0150f, 0.0f, kDark, 0.030f);
            b.material(Material::kWood);
            b.paint(kWood);
            slab(b, 0.25f, 0.41f, 0.006f, 0.052f, 0.056f);
            b.paint(kDarkWood);
            for (float z = 0.27f; z < 0.40f; z += 0.028f) {
                b.box({0.0f, 0.029f, z}, {0.060f, 0.040f, 0.008f});
            }
            b.material(Material::kMetal);
            b.paint(kRed);
            for (int i = 0; i < 4; ++i) {
                b.box({0.030f, 0.060f, -0.06f + 0.045f * static_cast<float>(i)}, {0.018f, 0.050f, 0.020f});
            }
            b.paint(kBrass);
            b.box({0.0f, 0.090f, 0.600f}, {0.008f, 0.014f, 0.010f});
            break;
        case 6:  // LMG
            frame(b, kOlive, -0.13f, 0.22f, 0.062f);
            grip(b, kBlack);
            trigger(b);
            stock(b, Stock::kFull, kOlive, -0.36f);
            handGuard(b, kDark, 0.22f, 0.48f, 0.062f, kOlive);
            barrel(b, 0.48f, 0.78f, 0.0155f, 0.022f);
            rail(b, -0.09f, 0.20f);
            b.paint(kDark);
            b.tube({{0.0f, 0.10f, 0.26f}, {0.0f, 0.165f, 0.29f}, {0.0f, 0.165f, 0.39f}, {0.0f, 0.10f, 0.42f}}, [](float) { return 0.010f; }, 6);
            bipod(b, 0.52f, 0.12f, -0.16f);
            break;
        case 7:  // Six turning barrels
            frame(b, kDark, -0.20f, 0.14f, 0.100f);
            grip(b, kBlack, 0.040f);
            trigger(b);
            b.paint(rgb(0xF09A2A));
            slab(b, -0.16f, 0.08f, 0.050f, 0.066f, 0.106f);
            b.paint(kSteel);
            pipe(b, 0.14f, 0.22f, 0.050f, 0.060f, 16);
            for (int i = 0; i < 6; ++i) {
                const float a = static_cast<float>(i) * 1.0472f;
                pipe(b, 0.20f, 0.74f, 0.050f + std::sin(a) * 0.034f, 0.012f, 8, std::cos(a) * 0.034f);
            }
            b.paint(kDark);
            pipe(b, 0.44f, 0.47f, 0.050f, 0.054f, 16);
            pipe(b, 0.69f, 0.72f, 0.050f, 0.054f, 16);
            b.tube({{0.0f, 0.09f, -0.10f}, {0.0f, 0.17f, -0.06f}, {0.0f, 0.17f, 0.06f}, {0.0f, 0.09f, 0.10f}}, [](float) { return 0.012f; }, 6);
            b.tube({{0.0f, 0.02f, 0.30f}, {0.0f, 0.01f, 0.36f}}, [](float) { return 0.020f; }, 8);
            break;
        case 8:
            pistolBase(b, kSteel, kDark, 0.150f);
            b.paint(kSteel);
            pipe(b, 0.14f, 0.175f, 0.050f, 0.0095f, 10);
            b.paint(kRed);
            b.box({0.0f, 0.048f, -0.028f}, {0.033f, 0.022f, 0.012f});
            b.box({0.0f, 0.074f, 0.138f}, {0.006f, 0.010f, 0.010f});
            break;
        case 9:  // Revolver
            b.paint(kSilver);
            side(b, {{-0.050f, 0.020f}, {0.080f, 0.006f}, {0.080f, 0.076f}, {-0.030f, 0.078f}}, 0.022f);
            pipe(b, 0.070f, 0.250f, 0.056f, 0.0135f, 10);
            slab(b, 0.075f, 0.235f, 0.024f, 0.042f, 0.014f);
            b.paint(kRed);
            slab(b, 0.09f, 0.24f, 0.072f, 0.078f, 0.008f);
            b.material(Material::kWood);
            b.paint(kWood);
            side(b, {{-0.052f, 0.034f}, {-0.006f, 0.018f}, {-0.022f, -0.060f}, {-0.040f, -0.105f}, {-0.090f, -0.090f}, {-0.062f, -0.030f}}, 0.032f);
            b.material(Material::kMetal);
            trigger(b);
            b.paint(kDark);
            b.box({0.0f, 0.090f, -0.040f}, {0.010f, 0.026f, 0.018f});
            break;
        case 10:  // Long pistol
            pistolBase(b, rgb(0x33475E), kDark, 0.240f);
            b.paint(kSteel);
            pipe(b, 0.23f, 0.340f, 0.050f, 0.0105f, 10);
            b.paint(kDark);
            pipe(b, 0.29f, 0.340f, 0.050f, 0.0165f, 10);
            b.box({0.0f, 0.082f, 0.05f}, {0.018f, 0.020f, 0.11f});
            b.paintGlowing(rgb(0x6FD0FF));
            b.box({0.0f, 0.094f, 0.10f}, {0.014f, 0.012f, 0.004f});
            break;
        case 11:  // Old hunting rifle
            b.material(Material::kWood);
            b.paint(kWood);
            side(b, {{-0.10f, 0.012f}, {0.52f, 0.024f}, {0.52f, 0.052f}, {-0.10f, 0.066f}}, 0.042f);
            stock(b, Stock::kWood, kWood, -0.40f);
            b.material(Material::kMetal);
            trigger(b);
            b.paint(kSteel);
            pipe(b, -0.09f, 0.20f, 0.076f, 0.018f, 10);
            barrel(b, 0.18f, 0.92f, 0.0105f, 0.0f, kSteel, 0.070f);
            b.tube({{-0.016f, 0.076f, -0.03f}, {-0.056f, 0.052f, -0.045f}}, [](float) { return 0.006f; }, 6);
            b.ball({-0.060f, 0.050f, -0.046f}, {0.012f, 0.012f, 0.012f}, 8, 6);
            b.paint(kBrass);
            slab(b, 0.30f, 0.32f, 0.020f, 0.084f, 0.046f);
            slab(b, 0.49f, 0.51f, 0.020f, 0.084f, 0.046f);
            ironSight(b, 0.22f, 0.90f);
            break;
        case 12:  // Semi-automatic
            frame(b, kSteel, -0.12f, 0.17f, 0.046f);
            b.material(Material::kWood);
            stock(b, Stock::kWood, kDarkWood, -0.37f);
            b.paint(kDarkWood);
            slab(b, 0.17f, 0.44f, 0.018f, 0.064f, 0.050f);
            b.material(Material::kMetal);
            trigger(b);
            barrel(b, 0.42f, 0.76f, 0.0115f, 0.017f, kSteel, 0.058f);
            rail(b, -0.08f, 0.17f);
            break;
        case 13:  // Battle rifle, orange and black
            frame(b, rgb(0x2A2622), -0.13f, 0.18f, 0.058f);
            grip(b, kBlack, 0.040f);
            trigger(b);
            stock(b, Stock::kFull, rgb(0xE0762A), -0.36f);
            handGuard(b, rgb(0xE0762A), 0.18f, 0.46f, 0.060f, kBlack);
            barrel(b, 0.46f, 0.76f, 0.0140f, 0.023f);
            rail(b, -0.09f, 0.40f);
            break;
        case 14:  // Carbine
            frame(b, rgb(0x3E4652), -0.12f, 0.16f, 0.046f);
            grip(b, kBlack);
            trigger(b);
            stock(b, Stock::kLight, rgb(0x3E4652), -0.29f);
            handGuard(b, rgb(0x6C7684), 0.16f, 0.37f, 0.050f, kDark);
            barrel(b, 0.37f, 0.52f, 0.0105f, 0.016f);
            rail(b, -0.08f, 0.33f);
            break;
        case 15:  // Tactical: violet lines, silencer
            frame(b, rgb(0x262233), -0.12f, 0.18f, 0.050f);
            grip(b, kBlack);
            trigger(b);
            stock(b, Stock::kLight, rgb(0x262233), -0.33f);
            handGuard(b, rgb(0x262233), 0.18f, 0.43f, 0.054f, rgb(0x9A6CFF));
            barrel(b, 0.43f, 0.50f, 0.0105f, 0.0f);
            b.paint(kBlack);
            pipe(b, 0.49f, 0.68f, 0.055f, 0.0225f, 14);
            rail(b, -0.08f, 0.40f);
            b.paint(kDark);
            b.box({0.036f, 0.050f, 0.36f}, {0.024f, 0.028f, 0.075f});
            b.paintGlowing(rgb(0xE8F4FF));
            b.box({0.036f, 0.050f, 0.399f}, {0.018f, 0.020f, 0.004f});
            break;
        case 16:  // Elephant cannon
            frame(b, rgb(0x6E7580), -0.18f, 0.20f, 0.088f);
            grip(b, kBlack, 0.044f);
            trigger(b);
            stock(b, Stock::kFull, rgb(0x6E7580), -0.40f);
            b.paint(kSteel);
            pipe(b, 0.20f, 0.72f, 0.058f, 0.034f, 16);
            b.paint(rgb(0xF09A2A));
            pipe(b, 0.24f, 0.28f, 0.058f, 0.040f, 16);
            b.paint(kDark);
            pipe(b, 0.62f, 0.72f, 0.058f, 0.046f, 16);
            b.paint(kBlack);
            pipe(b, 0.716f, 0.722f, 0.058f, 0.030f, 14);
            slab(b, 0.29f, 0.40f, -0.010f, 0.030f, 0.050f);
            rail(b, -0.12f, 0.18f);
            break;
        case 17:  // Frog launcher
            frame(b, rgb(0x3E7A48), -0.12f, 0.05f, 0.050f);
            grip(b, kBlack);
            trigger(b);
            stock(b, Stock::kLight, rgb(0x3E7A48), -0.31f);
            b.paint(rgb(0x3E7A48));
            slab(b, 0.03f, 0.20f, 0.098f, 0.108f, 0.040f);
            b.paint(kDark);
            pipe(b, 0.17f, 0.50f, 0.052f, 0.033f, 14);
            b.paint(rgb(0x8FD060));
            pipe(b, 0.44f, 0.50f, 0.052f, 0.040f, 14);
            b.paint(kBlack);
            pipe(b, 0.496f, 0.502f, 0.052f, 0.028f, 12);
            slab(b, 0.27f, 0.39f, -0.020f, 0.024f, 0.040f);
            // Two frog eyes as sights.
            for (const float x : {-0.022f, 0.022f}) {
                b.paint(rgb(0x8FD060));
                b.ball({x, 0.118f, 0.10f}, {0.018f, 0.018f, 0.018f}, 10, 8);
                b.paint(kBlack);
                b.ball({x, 0.121f, 0.113f}, {0.008f, 0.010f, 0.007f}, 8, 6);
            }
            break;
        case 18:  // Rocket tube on the shoulder
            b.paint(rgb(0x4E6A52));
            pipe(b, -0.46f, 0.56f, 0.085f, 0.056f, 18);
            b.paint(kGold);
            pipe(b, 0.20f, 0.23f, 0.085f, 0.060f, 18);
            pipe(b, -0.20f, -0.17f, 0.085f, 0.060f, 18);
            b.paint(kDark);
            b.tube({{0.0f, 0.085f, -0.56f}, {0.0f, 0.085f, -0.44f}}, [](float t) { return 0.078f - 0.022f * t; }, 18);
            grip(b, kBlack);
            trigger(b);
            b.paint(kBlack);
            side(b, {{0.30f, 0.040f}, {0.35f, 0.040f}, {0.34f, -0.050f}, {0.31f, -0.050f}}, 0.032f);
            b.paint(kDark);
            b.box({0.062f, 0.140f, 0.06f}, {0.040f, 0.050f, 0.090f});
            b.paintGlowing(rgb(0x7CFF9E));
            b.box({0.062f, 0.140f, 0.013f}, {0.030f, 0.036f, 0.004f});
            // Scales of the naga along the top.
            b.paint(rgb(0x8FD060));
            for (int i = 0; i < 7; ++i) {
                b.box({0.0f, 0.146f, -0.40f + 0.09f * static_cast<float>(i)}, {0.012f, 0.026f, 0.050f}, 0.4f, 0.3f);
            }
            break;
        case 19:  // Sticky star bomb
            b.paint(kDark);
            b.ball({}, {0.052f, 0.052f, 0.052f}, 14, 10);
            b.paint(kGold, 0.4f);
            for (int i = 0; i < 6; ++i) {
                b.place(Mat4::rotationZ(static_cast<float>(i) * 1.0472f));
                b.box({0.0f, 0.062f, 0.0f}, {0.024f, 0.030f, 0.024f}, 0.1f, 0.1f);
            }
            b.place(Mat4::identity());
            orb(b, {0.0f, 0.0f, 0.046f}, 0.020f, rgb(0xFF5A4A));
            break;
        case 20:
            handle(b, -0.10f, 0.16f, 0.017f, kDark, kRed);
            b.material(Material::kMetal);
            b.paint(kSilver);
            b.cylinder({0.0f, 0.16f, 0.0f}, 0.50f, 0.021f, 0.036f, 14);
            b.ball({0.0f, 0.66f, 0.0f}, {0.036f, 0.018f, 0.036f}, 12, 6);
            b.paint(kSteel);
            b.cylinder({0.0f, 0.40f, 0.0f}, 0.03f, 0.031f, 0.032f, 14);
            b.cylinder({0.0f, 0.50f, 0.0f}, 0.03f, 0.034f, 0.035f, 14);
            break;
        case 21:  // Katana
            handle(b, -0.14f, 0.12f, 0.015f, rgb(0x1D2C52), rgb(0xE6EDF5));
            b.material(Material::kMetal);
            b.paint(kGold);
            b.cylinder({0.0f, 0.12f, 0.0f}, 0.014f, 0.045f, 0.045f, 14);
            blade(b, {{-0.017f, 0.13f}, {0.017f, 0.13f}, {0.024f, 0.45f}, {0.044f, 0.78f}, {0.066f, 0.96f}, {0.020f, 0.80f}, {-0.008f, 0.45f}}, 0.010f,
                  rgb(0xDDE8F5), rgb(0x8AD4FF));
            break;
        case 22:  // Dagger
            handle(b, -0.08f, 0.07f, 0.013f, kBlack, rgb(0x8A5CF0));
            b.material(Material::kMetal);
            b.paint(kDark);
            b.box({0.0f, 0.078f, 0.0f}, {0.095f, 0.018f, 0.024f}, 0.8f, 0.8f);
            blade(b, {{-0.021f, 0.085f}, {0.021f, 0.085f}, {0.025f, 0.24f}, {0.0f, 0.36f}, {-0.017f, 0.24f}}, 0.010f, rgb(0x5A5470), rgb(0xC79CFF));
            break;
        case 23:  // Axe
            handle(b, -0.14f, 0.58f, 0.016f, kWood, kDarkWood);
            b.material(Material::kMetal);
            b.paint(kSteel);
            b.box({0.0f, 0.55f, 0.0f}, {0.060f, 0.10f, 0.044f});
            blade(b, {{0.02f, 0.50f}, {0.15f, 0.40f}, {0.185f, 0.54f}, {0.15f, 0.70f}, {0.02f, 0.60f}}, 0.018f, kSteel, kSilver);
            b.paint(kSteel);
            b.plate({{-0.03f, 0.53f}, {-0.03f, 0.57f}, {-0.11f, 0.55f}}, 0.018f);
            break;
        case 24: {  // Bow: held at the front, the string near the right hand
            b.material(Material::kWood);
            b.paint(kWood);
            b.tube({{0.0f, -0.58f, 0.16f}, {0.0f, -0.42f, 0.27f}, {0.0f, -0.16f, 0.35f}, {0.0f, 0.02f, 0.345f}, {0.0f, 0.20f, 0.35f},
                    {0.0f, 0.46f, 0.27f}, {0.0f, 0.62f, 0.16f}}, [](float t) { return 0.009f + 0.011f * std::sin(t * 3.14159f); }, 8);
            b.paint(kRed);
            b.tube({{0.0f, -0.05f, 0.348f}, {0.0f, 0.09f, 0.348f}}, [](float) { return 0.024f; }, 10);
            b.paint(kGold);
            b.ball({0.0f, -0.58f, 0.16f}, {0.014f, 0.022f, 0.014f}, 8, 6);
            b.ball({0.0f, 0.62f, 0.16f}, {0.014f, 0.022f, 0.014f}, 8, 6);
            b.material(Material::kPlain);
            b.paint(rgb(0xF4F1EA));
            b.tube({{0.0f, -0.58f, 0.16f}, {0.0f, 0.02f, -0.02f}, {0.0f, 0.62f, 0.16f}}, [](float) { return 0.0028f; }, 4);
            arrowModel(b, Mat4::translation({0.0f, 0.020f, 0.60f}));
            break;
        }
        case 25:  // Crossbow
            b.material(Material::kWood);
            b.paint(kDarkWood);
            slab(b, -0.10f, 0.44f, 0.016f, 0.066f, 0.040f);
            stock(b, Stock::kWood, kDarkWood, -0.36f);
            b.material(Material::kMetal);
            trigger(b);
            b.paint(kSteel);
            b.tube({{-0.33f, 0.060f, 0.26f}, {-0.19f, 0.060f, 0.38f}, {0.0f, 0.060f, 0.42f}, {0.19f, 0.060f, 0.38f}, {0.33f, 0.060f, 0.26f}},
                   [](float t) { return 0.008f + 0.009f * std::sin(t * 3.14159f); }, 8);
            b.paint(rgb(0xF4F1EA));
            b.tube({{-0.33f, 0.062f, 0.26f}, {0.0f, 0.072f, 0.06f}, {0.33f, 0.062f, 0.26f}}, [](float) { return 0.003f; }, 4);
            b.paint(kBrass);
            slab(b, 0.38f, 0.40f, 0.010f, 0.072f, 0.046f);
            rail(b, -0.09f, 0.03f);
            arrowModel(b, Mat4::translation({0.0f, 0.080f, 0.56f}) * Mat4::scaling({0.8f, 0.8f, 0.8f}));
            break;
        case 26:
            b.place(Mat4::identity());
            knifeModel(b);
            break;
        case 27:  // Volt rifle: open rails with a ball of light between them
            frame(b, rgb(0x2A3E5C), -0.13f, 0.18f, 0.054f);
            grip(b, kBlack);
            trigger(b);
            stock(b, Stock::kLight, rgb(0x2A3E5C), -0.32f);
            b.paint(rgb(0x2A3E5C));
            slab(b, 0.18f, 0.58f, 0.078f, 0.096f, 0.030f);
            slab(b, 0.18f, 0.58f, 0.012f, 0.030f, 0.030f);
            for (int i = 0; i < 4; ++i) {
                b.paintGlowing(rgb(0x6FD0FF));
                ring(b, {0.0f, 0.054f, 0.24f + 0.09f * static_cast<float>(i)}, 0.030f, 0.0055f, 14);
            }
            orb(b, {0.0f, 0.054f, 0.60f}, 0.020f, rgb(0xDDF4FF));
            rail(b, -0.09f, 0.18f);
            break;
        case 28:  // Ruby laser
            frame(b, rgb(0xE9EBF0), -0.13f, 0.20f, 0.052f);
            grip(b, kBlack);
            trigger(b);
            stock(b, Stock::kFull, rgb(0xE9EBF0), -0.34f);
            b.paint(rgb(0xE9EBF0));
            side(b, {{0.20f, 0.010f}, {0.56f, 0.030f}, {0.56f, 0.084f}, {0.20f, 0.096f}}, 0.048f);
            b.paintGlowing(rgb(0xFF5A4A));
            slab(b, 0.22f, 0.54f, 0.048f, 0.062f, 0.053f);
            b.paint(kDark);
            pipe(b, 0.54f, 0.66f, 0.056f, 0.022f, 14);
            orb(b, {0.0f, 0.056f, 0.665f}, 0.017f, rgb(0xFF6A5A));
            rail(b, -0.09f, 0.20f);
            break;
        case 29:  // Comet plasma
            frame(b, rgb(0x3A2C58), -0.13f, 0.20f, 0.058f);
            grip(b, kBlack);
            trigger(b);
            stock(b, Stock::kThumb, rgb(0x3A2C58), -0.33f);
            b.paint(kDark);
            b.tube({{0.0f, 0.055f, 0.18f}, {0.0f, 0.055f, 0.36f}, {0.0f, 0.055f, 0.50f}, {0.0f, 0.055f, 0.60f}},
                   [](float t) { return 0.040f - 0.016f * std::sin(t * 3.14159f) + 0.012f * t; }, 16);
            b.paintGlowing(rgb(0xB884FF));
            pipe(b, 0.26f, 0.29f, 0.055f, 0.036f, 16);
            pipe(b, 0.38f, 0.41f, 0.055f, 0.034f, 16);
            pipe(b, 0.594f, 0.602f, 0.055f, 0.036f, 16);
            rail(b, -0.09f, 0.18f);
            break;
        case 30:  // Railgun: two long rails
            frame(b, rgb(0xDDE6F0), -0.15f, 0.22f, 0.060f);
            grip(b, kBlack);
            trigger(b);
            stock(b, Stock::kFull, rgb(0xDDE6F0), -0.40f);
            for (const float x : {-0.022f, 0.022f}) {
                b.paint(rgb(0x5A6B86));
                side(b, {{0.20f, 0.022f}, {0.94f, 0.040f}, {0.94f, 0.078f}, {0.20f, 0.096f}}, 0.016f, x);
            }
            b.paintGlowing(rgb(0x6FD0FF));
            slab(b, 0.24f, 0.90f, 0.052f, 0.064f, 0.022f);
            b.paint(rgb(0xDDE6F0));
            for (int i = 0; i < 4; ++i) {
                const float z = 0.30f + 0.18f * static_cast<float>(i);
                slab(b, z, z + 0.035f, 0.018f, 0.098f, 0.066f);
            }
            rail(b, -0.10f, 0.20f);
            break;
        case 31:  // Orbit blaster
            frame(b, rgb(0x1F5C54), -0.12f, 0.20f, 0.056f);
            grip(b, kBlack);
            trigger(b);
            stock(b, Stock::kLight, rgb(0x1F5C54), -0.29f);
            b.paint(kSilver);
            pipe(b, 0.18f, 0.44f, 0.055f, 0.024f, 14);
            b.paint(rgb(0x1F5C54));
            ring(b, {0.0f, 0.055f, 0.40f}, 0.062f, 0.012f);
            b.paintGlowing(rgb(0x7CFF9E));
            ring(b, {0.0f, 0.055f, 0.50f}, 0.046f, 0.008f);
            orb(b, {0.0f, 0.055f, 0.50f}, 0.020f, rgb(0xD0FFDC));
            rail(b, -0.09f, 0.18f);
            break;
        case 32: {  // Sakura spirit: a blossom at the front
            b.paint(rgb(0xFBE8F0));
            side(b, {{-0.13f, 0.024f}, {0.40f, 0.036f}, {0.44f, 0.056f}, {0.40f, 0.080f}, {-0.13f, 0.092f}}, 0.044f);
            grip(b, rgb(0xC2477A));
            trigger(b);
            stock(b, Stock::kThumb, rgb(0xF4A6C6), -0.32f);
            b.paint(rgb(0xC2477A));
            slab(b, -0.10f, 0.36f, 0.052f, 0.064f, 0.049f);
            for (int i = 0; i < 5; ++i) {
                b.place(Mat4::translation({0.0f, 0.056f, 0.45f}) * Mat4::rotationZ(static_cast<float>(i) * 1.2566f) * Mat4::rotationX(0.45f));
                b.paint(rgb(0xFF9CCB), 0.5f);
                b.ball({0.0f, 0.058f, 0.0f}, {0.034f, 0.050f, 0.010f}, 10, 7);
            }
            b.place(Mat4::identity());
            orb(b, {0.0f, 0.056f, 0.47f}, 0.022f, rgb(0xFFF0B0));
            rail(b, -0.09f, 0.14f);
            break;
        }
        case 33: {  // Naga staff
            b.material(Material::kWood);
            b.paint(rgb(0x2F6B56));
            pipe(b, -0.60f, 0.62f, 0.030f, 0.017f, 10);
            b.material(Material::kMetal);
            b.paint(kGold);
            for (const float z : {-0.58f, -0.30f, 0.10f, 0.50f}) {
                pipe(b, z, z + 0.03f, 0.030f, 0.023f, 12);
            }
            // The snake winds around the end and lifts its head.
            std::vector<Vec3> body;
            for (int i = 0; i <= 26; ++i) {
                const float t = static_cast<float>(i) / 26.0f;
                const float a = t * 15.0f;
                const float r = 0.034f + 0.018f * t;
                body.push_back({std::cos(a) * r, 0.030f + std::sin(a) * r + 0.05f * t * t, 0.24f + 0.50f * t});
            }
            b.paint(rgb(0x4FC08A));
            b.tube(body, [](float t) { return 0.007f + 0.008f * t; }, 7);
            const Vec3 head = body.back();
            b.ball(head + Vec3{0.0f, 0.012f, 0.030f}, {0.026f, 0.022f, 0.044f}, 12, 8);
            b.paint(kGold);
            for (int i = -1; i <= 1; ++i) {
                b.place(Mat4::translation(head + Vec3{0.0f, 0.03f, -0.005f}) * Mat4::rotationZ(static_cast<float>(i) * 0.55f));
                b.box({0.0f, 0.030f, 0.0f}, {0.016f, 0.060f, 0.014f}, 0.1f, 0.4f);
            }
            b.place(Mat4::identity());
            orb(b, head + Vec3{0.0f, -0.030f, 0.085f}, 0.026f, rgb(0x9CFFC0));
            break;
        }
        case 34:  // Golden dragon
            frame(b, kGold, -0.13f, 0.18f, 0.054f);
            grip(b, kBlack);
            trigger(b);
            stock(b, Stock::kFull, kRed, -0.36f);
            handGuard(b, kRed, 0.18f, 0.44f, 0.058f, kGold);
            barrel(b, 0.44f, 0.64f, 0.0130f, 0.0f, kGold);
            rail(b, -0.09f, 0.36f);
            // Head of the dragon around the muzzle, with horns.
            b.paint(kGold);
            side(b, {{0.56f, 0.030f}, {0.68f, 0.036f}, {0.70f, 0.050f}, {0.66f, 0.052f}, {0.70f, 0.066f}, {0.64f, 0.092f}, {0.56f, 0.086f}}, 0.046f);
            for (const float s : {-1.0f, 1.0f}) {
                b.tube({{0.018f * s, 0.086f, 0.59f}, {0.034f * s, 0.118f, 0.55f}, {0.036f * s, 0.128f, 0.49f}}, [](float t) { return 0.008f * (1.0f - t) + 0.001f; }, 6);
                b.paintGlowing(rgb(0xFF5A4A));
                b.ball({0.024f * s, 0.072f, 0.625f}, {0.006f, 0.007f, 0.009f}, 8, 6);
                b.paint(kGold);
            }
            for (int i = 0; i < 5; ++i) {
                b.box({0.0f, 0.108f, -0.32f + 0.040f * static_cast<float>(i)}, {0.010f, 0.030f, 0.030f}, 0.3f, 0.1f);
            }
            break;
        case 35:  // New year firework
            frame(b, kRed, -0.13f, 0.18f, 0.056f);
            grip(b, rgb(0x2C7BE8));
            trigger(b);
            stock(b, Stock::kLight, rgb(0x2C7BE8), -0.30f);
            for (int i = 0; i < 3; ++i) {
                const float a = static_cast<float>(i) * 2.0944f + 1.5708f;
                b.paint(i == 0 ? kRed : i == 1 ? rgb(0x2C7BE8) : rgb(0xF4C430));
                pipe(b, 0.17f, 0.55f, 0.056f + std::sin(a) * 0.032f, 0.027f, 12, std::cos(a) * 0.032f);
                b.paint(kBlack);
                pipe(b, 0.546f, 0.553f, 0.056f + std::sin(a) * 0.032f, 0.020f, 10, std::cos(a) * 0.032f);
            }
            b.paint(rgb(0xF4F1EA));
            pipe(b, 0.24f, 0.27f, 0.056f, 0.064f, 18);
            pipe(b, 0.44f, 0.47f, 0.056f, 0.064f, 18);
            break;
        case 36:  // Gravity X
            frame(b, rgb(0x2C2440), -0.14f, 0.20f, 0.062f);
            grip(b, kBlack);
            trigger(b);
            stock(b, Stock::kFull, rgb(0x2C2440), -0.34f);
            for (const float s : {-1.0f, 1.0f}) {
                b.paint(kSilver);
                b.tube({{0.030f * s, 0.055f, 0.18f}, {0.085f * s, 0.055f, 0.32f}, {0.075f * s, 0.055f, 0.48f}, {0.040f * s, 0.055f, 0.56f}},
                       [](float t) { return 0.016f - 0.006f * t; }, 8);
            }
            orb(b, {0.0f, 0.055f, 0.42f}, 0.038f, rgb(0x9A6CFF));
            b.paint(rgb(0x140A24));
            b.ball({0.0f, 0.055f, 0.42f}, {0.045f, 0.012f, 0.045f}, 14, 6);
            rail(b, -0.09f, 0.18f);
            break;
        case 37:
            pistolBase(b, kGold, rgb(0x2A2622), 0.150f);
            b.paint(kSteel);
            pipe(b, 0.14f, 0.200f, 0.050f, 0.0110f, 10);
            b.paint(kRed);
            b.box({0.0f, 0.048f, -0.028f}, {0.033f, 0.022f, 0.012f});
            break;
        case 38:  // Harpoon
            b.paint(rgb(0x2F6FA8));
            side(b, {{-0.13f, 0.024f}, {0.40f, 0.030f}, {0.40f, 0.070f}, {-0.13f, 0.086f}}, 0.046f);
            grip(b, kBlack);
            trigger(b);
            stock(b, Stock::kLight, rgb(0x2F6FA8), -0.28f);
            b.paint(rgb(0xF2C531));
            slab(b, 0.00f, 0.36f, 0.044f, 0.056f, 0.051f);
            b.paint(kDark);
            pipe(b, 0.38f, 0.50f, 0.064f, 0.020f, 10);
            // Shark fin as a sight.
            b.paint(rgb(0x2F6FA8));
            side(b, {{0.02f, 0.078f}, {0.14f, 0.078f}, {0.03f, 0.130f}}, 0.014f);
            arrowModel(b, Mat4::translation({0.0f, 0.064f, 0.70f}));
            break;
        case 39:  // Tripod machine gun
            frame(b, kDark, -0.16f, 0.24f, 0.072f);
            grip(b, kBlack, 0.040f);
            trigger(b);
            stock(b, Stock::kLight, kOlive, -0.33f);
            b.paint(kSteel);
            pipe(b, 0.24f, 0.60f, 0.056f, 0.030f, 14);
            b.paint(kBlack);
            for (int i = 0; i < 5; ++i) {
                b.box({0.0f, 0.056f, 0.29f + 0.065f * static_cast<float>(i)}, {0.063f, 0.020f, 0.032f});
            }
            barrel(b, 0.60f, 0.92f, 0.0165f, 0.026f);
            rail(b, -0.11f, 0.22f);
            bipod(b, 0.42f, 0.22f, -0.24f);
            b.paint(kDark);
            b.tube({{0.0f, 0.020f, 0.40f}, {0.0f, -0.24f, 0.16f}}, [](float) { return 0.009f; }, 6);
            break;
        case 40:  // Medic mist
            frame(b, rgb(0xF2F4F8), -0.12f, 0.20f, 0.056f);
            grip(b, rgb(0x22B36B));
            trigger(b);
            stock(b, Stock::kLight, rgb(0xF2F4F8), -0.29f);
            b.paint(rgb(0xF2F4F8));
            pipe(b, 0.20f, 0.44f, 0.055f, 0.034f, 14);
            b.paint(rgb(0x22B36B));
            b.tube({{0.0f, 0.055f, 0.42f}, {0.0f, 0.055f, 0.50f}}, [](float t) { return 0.034f + 0.020f * t; }, 14);
            for (const float s : {-1.0f, 1.0f}) {
                b.box({0.029f * s, 0.060f, 0.05f}, {0.006f, 0.018f, 0.054f});
                b.box({0.029f * s, 0.060f, 0.05f}, {0.006f, 0.054f, 0.018f});
            }
            rail(b, -0.08f, 0.16f);
            break;
        default: break;  // fists, and the first rifle, which is made in gear.cpp
    }
    b.place(Mat4::identity());
}

}  // namespace totoyo
