#include "scenes/hero.h"

#include <cmath>

namespace totoyo {
namespace {

constexpr float kThigh = 0.43f;
constexpr float kUpperArm = 0.27f;
constexpr float kOutline = 0.0065f;

const Color kSkin = rgb(0xFFDCC4);
const Color kHair = rgb(0xEDEFFA);
const Color kHairShade = rgb(0xC3CAE6);
const Color kGlove = rgb(0x1C1C24);
const Color kSole = rgb(0xF6F6FA);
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

void buildHead(MeshBuilder& b, Color accent) {
    // The joint is at the base of the neck.
    b.paint(kSkin, 0.35f);
    b.cylinder({0.0f, -0.02f, 0.0f}, 0.12f, 0.050f, 0.046f, 10);
    const Vec3 middle{0.0f, 0.205f, 0.012f};
    b.ball(middle, {0.118f, 0.145f, 0.122f}, 18, 12, true, [](Vec3 p) {
        if (p.y < 0.0f) {
            // Narrow anime chin that reaches a little forward.
            const float down = -p.y;
            p.x *= 1.0f - 0.46f * down * down;
            p.z = p.z * (1.0f - 0.34f * down) + 0.16f * down * down;
        }
        return p;
    });
    for (const float side : {-1.0f, 1.0f}) {
        b.place(Mat4::identity());
        b.paint(kSkin, 0.35f);
        b.ball({0.116f * side, 0.195f, 0.0f}, {0.018f, 0.034f, 0.024f}, 8, 6);
        // Eye: dark lash shape, white, iris, pupil and shine, stacked outwards.
        const Mat4 eye = Mat4::translation({0.050f * side, 0.185f, 0.1235f}) *
                         Mat4::rotationY(0.34f * side) * Mat4::scaling({side, 1.0f, 1.0f});
        const auto layer = [&](float depth) { b.place(eye * Mat4::translation({0, 0, depth})); };
        layer(0.0f);
        b.paintGlowing(rgb(0xFFFFFF));
        b.plate({{-0.027f, 0.018f}, {-0.022f, -0.018f}, {0.012f, -0.023f}, {0.028f, -0.004f},
                 {0.026f, 0.020f}, {0.0f, 0.027f}},
                0.004f);
        layer(0.002f);
        b.paintGlowing(mix(accent, kInk, 0.25f));
        b.plate(ellipse(-0.002f, 0.0f, 0.0165f, 0.0225f), 0.004f);
        layer(0.004f);
        b.paintGlowing(kInk);
        b.plate(ellipse(-0.002f, 0.003f, 0.0075f, 0.012f), 0.004f);
        b.plate({{-0.032f, 0.010f}, {-0.002f, 0.021f}, {0.026f, 0.021f}, {0.042f, 0.014f},
                 {0.036f, 0.032f}, {0.002f, 0.031f}, {-0.030f, 0.018f}},
                0.005f);
        layer(0.006f);
        b.paintGlowing(rgb(0xFFFFFF));
        b.plate(ellipse(-0.008f, 0.010f, 0.0055f, 0.007f, 8), 0.003f);
        layer(0.003f);
        b.paintGlowing(mix(kHairShade, kInk, 0.45f));
        b.plate({{-0.030f, 0.036f}, {0.010f, 0.050f}, {0.038f, 0.050f}, {0.010f, 0.056f},
                 {-0.030f, 0.043f}},
                0.005f);
    }
    b.place(Mat4::translation({0.0f, 0.112f, 0.129f}));
    b.paintGlowing(rgb(0xA85550));
    b.plate({{-0.015f, 0.001f}, {0.0f, -0.0025f}, {0.018f, 0.004f}, {0.0f, 0.0015f}}, 0.004f);
    b.place(Mat4::translation({0.0f, 0.148f, 0.135f}));
    b.paint(mix(kSkin, rgb(0xD08A70), 0.45f));
    b.plate({{-0.003f, 0.0f}, {0.004f, 0.0f}, {0.0f, 0.008f}}, 0.005f);

    // Hair: a cap plus pointed locks that all grow from the crown.
    b.place(Mat4::identity());
    b.paint(kHair);
    b.ball({0.0f, 0.236f, -0.016f}, {0.131f, 0.132f, 0.130f}, 16, 10, true, [](Vec3 p) {
        if (p.z > 0.0f && p.y < 0.38f) {
            p.z *= 0.35f;  // keeps the face free
        }
        return p;
    });
    const auto lock = [&](Vec3 root, Vec3 middleOfLock, Vec3 tip, float width, Color color) {
        b.paint(color, 0.15f);
        b.tube({root, mix(root, middleOfLock, 0.6f), middleOfLock, mix(middleOfLock, tip, 0.55f), tip},
               [width](float v) { return width * (v < 0.35f ? 0.8f + 0.57f * v : 1.54f * (1.0f - v)); },
               6);
    };
    // Fringe: long pointed locks combed to one side.
    const float fringe[][4] = {{-0.100f, -0.122f, 0.168f, 0.026f}, {-0.066f, -0.090f, 0.196f, 0.030f},
                               {-0.030f, -0.046f, 0.186f, 0.032f}, {0.006f, 0.000f, 0.206f, 0.028f},
                               {0.040f, 0.050f, 0.196f, 0.030f},   {0.076f, 0.098f, 0.180f, 0.028f}};
    for (const auto& f : fringe) {
        const float edge = std::fabs(f[0]) / 0.12f;
        const float front = 0.142f - edge * edge * 0.040f;
        lock({f[0] * 0.45f + 0.02f, 0.345f, 0.040f}, {f[0], 0.290f - edge * 0.02f, front - 0.012f},
             {f[1], f[2], front}, f[3], kHair);
    }
    for (const float side : {-1.0f, 1.0f}) {
        lock({0.085f * side, 0.310f, 0.035f}, {0.128f * side, 0.225f, 0.062f},
             {0.118f * side, 0.092f, 0.078f}, 0.026f, kHair);
        lock({0.095f * side, 0.300f, -0.010f}, {0.142f * side, 0.205f, 0.012f},
             {0.150f * side, 0.090f, 0.010f}, 0.034f, kHairShade);
    }
    // Spikes over the top, the sides and the back.
    for (int ring = 0; ring < 5; ++ring) {
        const int count = ring == 0 ? 4 : 7;
        const float down = 0.30f + static_cast<float>(ring) * 0.42f;
        for (int i = 0; i < count; ++i) {
            const float across =
                (static_cast<float>(i) + (ring % 2 == 0 ? 0.5f : 0.15f)) / static_cast<float>(count);
            const float wobble = std::sin(static_cast<float>(i * 7 + ring * 13));
            const float around =
                ring == 0 ? across * 6.2831853f : 2.85f + across * 3.72f + wobble * 0.08f;
            const Vec3 out{std::cos(around) * std::sin(down), std::cos(down),
                           std::sin(around) * std::sin(down)};
            const Vec3 crown{0.0f, 0.228f, -0.014f};
            const float lift = ring < 2 ? 0.55f : (ring < 4 ? 0.05f : -0.55f);
            const Vec3 sweep = normalize(out + Vec3{0.18f, lift, -0.10f});
            const float reach = 0.120f + wobble * 0.026f;
            const Vec3 root = crown + out * 0.080f;
            lock(root, crown + out * 0.150f, crown + out * 0.135f + sweep * reach, 0.040f,
                 (i * 2 + ring) % 3 == 0 ? kHairShade : kHair);
        }
    }
}

void buildChest(MeshBuilder& b, Color cloth, Color accent) {
    // The joint is at the waist.
    b.place(Mat4::identity());
    b.paint(cloth);
    b.ball({0.0f, 0.235f, 0.0f}, {0.172f, 0.245f, 0.116f}, 20, 14, true, [](Vec3 p) {
        // Body outline from the waist (y = -1) to the neck (y = 1), with rounded ends.
        const float across = std::sqrt(p.x * p.x + p.z * p.z);
        const float y = p.y;
        float wide = 0.86f + 0.16f * std::sin((y + 1.0f) * 1.15f);
        if (y > 0.45f) {
            wide -= (y - 0.45f) * (y - 0.45f) * 1.55f;
        }
        const float round = std::fmin(1.0f, across * 2.3f) / std::fmax(across, 0.001f);
        return Vec3{p.x * wide * round, y, p.z * wide * round};
    });
    b.paint(accent);
    // Hem, zip and the two trims that run down the front.
    for (const float side : {-1.0f, 1.0f}) {
        b.place(Mat4::translation({0.060f * side, 0.215f, 0.1080f}) * Mat4::rotationY(0.30f * side));
        b.box({0.0f, 0.0f, 0.0f}, {0.016f, 0.37f, 0.018f});
    }
    b.place(Mat4::translation({0.0f, 0.21f, 0.115f}));
    b.paint(rgb(0xD8DCE8));
    b.box({0.0f, 0.0f, 0.0f}, {0.009f, 0.38f, 0.010f});
    dragonMark(b, Mat4::translation({0.0f, 0.180f, -0.1185f}) * Mat4::rotationY(3.14159f) *
                      Mat4::scaling({0.92f, 0.92f, 1.0f}), accent);

    // Hood lying on the shoulders.
    b.place(Mat4::identity());
    b.paint(accent);
    std::vector<Vec3> collar;
    for (int i = 0; i <= 14; ++i) {
        const float a = 0.55f + static_cast<float>(i) / 14.0f * (6.2831853f - 1.10f);
        const float back = 0.5f - 0.5f * std::cos(a);
        collar.push_back({std::sin(a) * 0.092f, 0.452f + back * 0.020f, std::cos(a) * 0.086f});
    }
    b.tube(collar, [](float v) { return 0.026f + 0.022f * std::sin(v * 3.14159f); }, 9);
    b.ball({0.0f, 0.418f, -0.102f}, {0.092f, 0.066f, 0.050f}, 12, 8);
}

void buildUpperArm(MeshBuilder& b, Color cloth, Color accent) {
    b.paint(cloth);
    b.ball({0.0f, 0.0f, 0.0f}, {0.064f, 0.062f, 0.066f}, 12, 8);
    b.cylinder({0.0f, -0.225f, 0.0f}, 0.225f, 0.060f, 0.063f, 12);
    b.paint(accent);
    b.cylinder({0.0f, -0.250f, 0.0f}, 0.034f, 0.064f, 0.064f, 12);
    b.box({0.055f, -0.110f, 0.0f}, {0.026f, 0.070f, 0.050f});
}

void buildForearm(MeshBuilder& b, Color accent) {
    b.paint(kSkin);
    b.ball({0.0f, 0.0f, 0.0f}, {0.043f, 0.043f, 0.043f}, 10, 6);
    b.cylinder({0.0f, -0.120f, 0.0f}, 0.120f, 0.037f, 0.043f, 10);
    b.paint(kGlove);
    b.cylinder({0.0f, -0.245f, 0.0f}, 0.145f, 0.034f, 0.044f, 10);
    b.ball({0.0f, -0.282f, 0.004f}, {0.036f, 0.052f, 0.044f}, 10, 7);
    b.ball({-0.030f, -0.272f, 0.026f}, {0.014f, 0.032f, 0.016f}, 6, 5);
    b.paint(accent);
    b.cylinder({0.0f, -0.235f, 0.0f}, 0.018f, 0.0385f, 0.0385f, 10);
}

void buildThigh(MeshBuilder& b, Color cloth, Color accent) {
    b.paint(cloth);
    b.ball({0.0f, -0.01f, 0.0f}, {0.100f, 0.105f, 0.104f}, 12, 8);
    b.cylinder({0.0f, -kThigh, 0.0f}, kThigh, 0.083f, 0.098f, 12);
    b.box({0.088f, -0.260f, 0.0f}, {0.040f, 0.130f, 0.105f});
    b.paint(accent);
    b.cylinder({0.0f, -0.165f, 0.0f}, 0.022f, 0.0965f, 0.0975f, 12);
}

void buildShin(MeshBuilder& b, Color cloth, Color accent) {
    b.paint(cloth);
    b.ball({0.0f, 0.0f, 0.0f}, {0.083f, 0.080f, 0.084f}, 12, 7);
    b.cylinder({0.0f, -0.230f, 0.0f}, 0.230f, 0.080f, 0.083f, 12);
    b.cylinder({0.0f, -0.300f, 0.0f}, 0.070f, 0.052f, 0.080f, 12);
    // High boot with a thick light sole.
    b.paint(accent);
    b.cylinder({0.0f, -0.405f, 0.0f}, 0.120f, 0.054f, 0.060f, 12);
    b.paint(kSole);
    b.cylinder({0.0f, -0.312f, 0.0f}, 0.022f, 0.064f, 0.064f, 12);
    b.ball({0.0f, -0.418f, 0.050f}, {0.058f, 0.052f, 0.118f}, 12, 7, true, [](Vec3 p) {
        p.y = std::fmax(p.y, -0.55f);
        return p;
    });
    b.paint(accent);
    b.box({0.0f, -0.398f, 0.105f}, {0.074f, 0.040f, 0.060f}, 0.70f, 0.60f);
    b.box({0.0f, -0.366f, 0.055f}, {0.060f, 0.012f, 0.040f});
    b.paint(kSole);
    b.box({0.0f, -0.463f, 0.046f}, {0.114f, 0.036f, 0.250f}, 0.95f, 0.97f);
}

}  // namespace

void Hero::build(const Item& outfit, const Item& blade) {
    const Color cloth = outfit.main;
    const Color accent = outfit.accent;
    const Color trousers = mix(cloth, rgb(0x14141C), 0.45f);
    bladeLight_ = blade.accent.toVec3();

    const auto make = [this](Part part, const auto& build) {
        MeshBuilder builder;
        build(builder);
        parts_[part].upload(builder);
    };
    make(kHead, [&](MeshBuilder& b) { buildHead(b, accent); });
    make(kChest, [&](MeshBuilder& b) { buildChest(b, cloth, accent); });
    make(kHips, [&](MeshBuilder& b) {
        b.paint(cloth);
        b.cylinder({0.0f, -0.055f, 0.0f}, 0.115f, 0.176f, 0.150f, 14);
        b.paint(accent);
        b.cylinder({0.0f, -0.082f, 0.0f}, 0.032f, 0.182f, 0.177f, 14);
        b.paint(rgb(0x2A2A34));
        b.cylinder({0.0f, 0.028f, 0.0f}, 0.036f, 0.158f, 0.156f, 14);
        b.paint(rgb(0xE8C15A));
        b.box({0.0f, 0.046f, 0.156f}, {0.044f, 0.032f, 0.014f});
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
        pair(kUpperArmLeft, [&](MeshBuilder& b) { buildUpperArm(b, cloth, accent); });
        pair(kForearmLeft, [&](MeshBuilder& b) { buildForearm(b, accent); });
        pair(kThighLeft, [&](MeshBuilder& b) { buildThigh(b, trousers, accent); });
        pair(kShinLeft, [&](MeshBuilder& b) { buildShin(b, trousers, accent); });
    }
    make(kScarf, [&](MeshBuilder& b) {
        // One tail of cloth. It is drawn twice and moves in the wind.
        b.paint(accent);
        b.place(Mat4::rotationX(1.5707963f));
        b.plate({{-0.030f, 0.0f}, {0.030f, 0.0f}, {0.046f, 0.20f}, {0.040f, 0.40f},
                 {0.052f, 0.56f}, {0.012f, 0.50f}, {-0.034f, 0.58f}, {-0.030f, 0.36f},
                 {-0.044f, 0.18f}},
                0.010f);
    });
    // Blade: the hand holds y = 0, the edge points up.
    make(kHilt, [&](MeshBuilder& b) {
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

void Hero::draw(SceneRenderer& renderer, const Mat4& place, const HeroPose& pose) const {
    const Mat4 hips = place * Mat4::translation(pose.hips) * Mat4::rotationX(pose.hipsLean);
    const Mat4 chest = hips * Mat4::translation({0.0f, 0.045f, 0.0f}) *
                       Mat4::rotationY(pose.spineTurn) * Mat4::rotationX(pose.spineLean) *
                       Mat4::scaling({1.0f, 1.0f + pose.breath * 0.012f, 1.0f});
    const Mat4 head = chest * Mat4::translation({0.0f, 0.452f, 0.004f}) *
                      Mat4::rotationY(pose.headTurn) * Mat4::rotationX(pose.headNod) *
                      Mat4::scaling({1.16f, 1.16f, 1.16f});
    const auto part = [&](Part id, const Mat4& at) { renderer.mesh(parts_[id], at, kOutline); };
    part(kHips, hips);
    part(kChest, chest);
    part(kHead, head);

    Mat4 rightHand = Mat4::identity();
    for (int side = 0; side < 2; ++side) {
        const float sign = side == 0 ? 1.0f : -1.0f;
        const Mat4 upperArm = chest * Mat4::translation({0.196f * sign, 0.392f, 0.0f}) *
                              Mat4::rotationX(-pose.armSwing[side]) *
                              Mat4::rotationZ(pose.armOut[side] * sign);
        const Mat4 forearm = upperArm * Mat4::translation({0.0f, -kUpperArm, 0.0f}) *
                             Mat4::rotationX(-pose.elbow[side]);
        part(static_cast<Part>(kUpperArmLeft + side), upperArm);
        part(static_cast<Part>(kForearmLeft + side), forearm);
        if (side == 1) {
            rightHand = forearm * Mat4::translation({0.0f, -0.285f, 0.012f});
        }
        const Mat4 thigh = hips * Mat4::translation({0.098f * sign, -0.030f, 0.0f}) *
                           Mat4::rotationX(-pose.legSwing[side]) *
                           Mat4::rotationZ(pose.legOut[side] * sign);
        const Mat4 shin = thigh * Mat4::translation({0.0f, -kThigh, 0.0f}) *
                          Mat4::rotationX(pose.knee[side]);
        part(static_cast<Part>(kThighLeft + side), thigh);
        part(static_cast<Part>(kShinLeft + side), shin);
    }
    for (int i = 0; i < 2; ++i) {
        const float flutter = std::sin(pose.breath * 2.0f + static_cast<float>(i) * 1.4f);
        part(kScarf, chest * Mat4::translation({-0.085f, 0.438f, -0.100f}) *
                         Mat4::rotationY(-2.25f + static_cast<float>(i) * 0.38f) *
                         Mat4::rotationX(0.30f + flutter * 0.13f + static_cast<float>(i) * 0.34f) *
                         Mat4::rotationZ(-1.05f));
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
