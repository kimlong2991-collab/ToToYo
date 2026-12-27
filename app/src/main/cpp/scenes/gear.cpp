#include "scenes/gear.h"

#include <cmath>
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

void rifle(MeshBuilder& b) {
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
    // Curved magazine, grip and trigger guard.
    sidePlate(b, {{0.055f, 0.025f}, {0.125f, 0.025f}, {0.150f, -0.085f}, {0.180f, -0.165f},
                  {0.110f, -0.180f}, {0.078f, -0.090f}}, 0.030f);
    sidePlate(b, {{-0.052f, 0.030f}, {0.010f, 0.030f}, {-0.012f, -0.100f}, {-0.066f, -0.095f}}, 0.036f);
    sidePlate(b, {{0.005f, 0.022f}, {0.058f, 0.022f}, {0.052f, -0.014f}, {0.012f, -0.014f}}, 0.010f);
    // Stock with a red cheek rest.
    sidePlate(b, {{-0.125f, 0.088f}, {-0.125f, 0.035f}, {-0.230f, 0.018f}, {-0.350f, -0.030f},
                  {-0.350f, 0.094f}, {-0.260f, 0.088f}}, 0.036f);
    b.paint(kRed);
    b.box({0.0f, 0.094f, -0.255f}, {0.040f, 0.016f, 0.130f});
    b.paint(rgb(0x15161B));
    b.box({0.0f, 0.032f, -0.356f}, {0.042f, 0.130f, 0.020f});
    // Sight with a glowing lens.
    b.paint(kDark);
    b.box({0.0f, 0.118f, 0.030f}, {0.026f, 0.020f, 0.080f});
    barrel(b, {0.0f, 0.150f, -0.045f}, 0.15f, 0.0245f, 12);
    b.paintGlowing(rgb(0x5FE8FF));
    b.ball({0.0f, 0.150f, 0.104f}, {0.020f, 0.020f, 0.004f}, 10, 6);
    b.ball({0.0f, 0.150f, -0.046f}, {0.018f, 0.018f, 0.003f}, 10, 6);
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

void backpack(MeshBuilder& b) {
    // Stands on y = 0, the straps are at -z.
    b.material(Material::kCloth);
    const Color cloth = rgb(0x4C5340);
    b.paint(cloth);
    b.ball({0.0f, 0.225f, 0.0f}, {0.155f, 0.225f, 0.095f}, 16, 12, true, [](Vec3 p) {
        p.y = std::fmax(-0.94f, p.y);
        const float square = 1.0f + 0.16f * (1.0f - p.y * p.y);
        return Vec3{p.x * square, p.y, p.z * square};
    });
    b.paint(mix(cloth, rgb(0xFFFFFF), 0.12f));
    b.ball({0.0f, 0.135f, 0.085f}, {0.110f, 0.095f, 0.055f}, 12, 8);
    b.paint(rgb(0x2B2F28));
    for (const float side : {-1.0f, 1.0f}) {
        b.box({0.070f * side, 0.250f, 0.098f}, {0.022f, 0.300f, 0.014f});
        b.tube({{0.080f * side, 0.400f, -0.060f}, {0.100f * side, 0.300f, -0.125f},
                {0.095f * side, 0.100f, -0.080f}},
               [](float) { return 0.016f; }, 6);
    }
    b.material(Material::kMetal);
    b.paint(rgb(0xD9202C));
    b.box({0.0f, 0.385f, 0.080f}, {0.060f, 0.026f, 0.020f});
}

}  // namespace

void GearModels::build() {
    const auto make = [this](Gear gear, const auto& shape) {
        MeshBuilder builder;
        shape(builder);
        meshes_[static_cast<std::size_t>(gear)].upload(builder);
    };
    make(Gear::kRifle, rifle);
    make(Gear::kPistol, pistol);
    make(Gear::kGrenade, grenade);
    make(Gear::kMedkit, medkit);
    make(Gear::kRifleAmmo, [](MeshBuilder& b) { ammoBox(b, rgb(0x4F6B45), true); });
    make(Gear::kPistolAmmo, [](MeshBuilder& b) { ammoBox(b, rgb(0x46618C), false); });
    make(Gear::kBackpack, backpack);
}

}  // namespace totoyo
