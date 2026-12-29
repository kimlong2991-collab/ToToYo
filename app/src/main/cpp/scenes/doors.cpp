#include "scenes/doors.h"

#include <cmath>

namespace totoyo {
namespace {

struct Look {
    Color wood, panel, metal;
};
const Look kLooks[DoorModels::kStyles] = {
    {rgb(0x7A4424), rgb(0x9A5C32), rgb(0xD8B050)},   // carved teak with a gold handle
    {rgb(0x2E6A72), rgb(0x3E8690), rgb(0xD0D4DA)},   // painted
    {rgb(0xA8733E), rgb(0xBE8A52), rgb(0x3A3C42)},   // plain boards
    {rgb(0x2E2220), rgb(0x45322C), rgb(0x55585E)},   // heavy, with iron bands
};

void leaf(MeshBuilder& b, const Look& look, std::size_t style) {
    b.material(Material::kWood);
    b.paint(look.wood);
    b.box({0.5f, 0.5f, 0.0f}, {1.0f, 1.0f, 0.055f});
    const auto both = [&](Vec3 middle, Vec3 size, float out) {
        for (const float side : {-1.0f, 1.0f}) {
            b.box({middle.x, middle.y, side * out}, size);
        }
    };
    if (style == 2 || style == 3) {
        // Upright boards.
        for (int i = 0; i < 5; ++i) {
            b.paint(i % 2 == 0 ? look.panel : mix(look.panel, look.wood, 0.5f));
            both({0.1f + 0.2f * static_cast<float>(i), 0.5f, 0.0f}, {0.180f, 0.985f, 0.012f}, 0.030f);
        }
        b.material(style == 3 ? Material::kMetal : Material::kWood);
        b.paint(style == 3 ? look.metal : look.wood);
        for (const float y : {0.16f, 0.52f, 0.86f}) {
            both({0.5f, y, 0.0f}, {0.97f, 0.055f, 0.016f}, 0.040f);
        }
    } else {
        // Two raised fields with a frame.
        for (const float y : {0.27f, 0.73f}) {
            b.paint(look.panel);
            both({0.5f, y, 0.0f}, {0.72f, 0.37f, 0.014f}, 0.031f);
            b.paint(mix(look.panel, rgb(0xFFFFFF), 0.10f));
            both({0.5f, y, 0.0f}, {0.52f, 0.25f, 0.014f}, 0.040f);
        }
        if (style == 0) {
            b.material(Material::kMetal);
            b.paint(look.metal);
            both({0.5f, 0.73f, 0.0f}, {0.12f, 0.055f, 0.010f}, 0.050f);
            both({0.5f, 0.73f, 0.0f}, {0.055f, 0.12f, 0.010f}, 0.050f);
        }
    }
    b.material(Material::kMetal);
    b.paint(look.metal);
    both({0.90f, 0.44f, 0.0f}, {0.055f, 0.105f, 0.012f}, 0.036f);
    both({0.90f, 0.46f, 0.0f}, {0.028f, 0.030f, 0.060f}, 0.065f);
    both({0.855f, 0.46f, 0.0f}, {0.110f, 0.014f, 0.018f}, 0.092f);
    for (const float y : {0.14f, 0.84f}) {
        b.box({0.0f, y, 0.0f}, {0.040f, 0.06f, 0.075f});
    }
}

// Torn boards at the hinge.
void rest(MeshBuilder& b, const Look& look) {
    b.material(Material::kWood);
    const float tips[] = {0.20f, 0.11f, 0.26f, 0.08f, 0.16f};
    for (int i = 0; i < 5; ++i) {
        const float y = 0.10f + 0.18f * static_cast<float>(i);
        b.paint(i % 2 == 0 ? look.wood : look.panel);
        b.plate({{0.0f, y - 0.085f}, {tips[i] * 0.7f, y - 0.060f}, {tips[i], y + 0.01f}, {tips[i] * 0.5f, y + 0.045f}, {0.0f, y + 0.088f}}, 0.050f);
    }
}

}  // namespace

void DoorModels::build() {
    for (std::size_t i = 0; i < kStyles; ++i) {
        MeshBuilder a;
        leaf(a, kLooks[i], i);
        leaves_[i].upload(a);
        MeshBuilder b;
        rest(b, kLooks[i]);
        rests_[i].upload(b);
    }
}

void DoorModels::draw(SceneRenderer& renderer, const Door& door, DoorState state, float open) const {
    const auto style = static_cast<std::size_t>(door.style) % kStyles;
    const float turn = door.turn + door.swing * open * 1.72f;
    renderer.mesh(state == DoorState::kBroken ? rests_[style] : leaves_[style],
                  Mat4::translation(door.hinge) * Mat4::rotationY(turn) * Mat4::scaling({door.width, door.high.y - door.low.y, 1.0f}));
}

}  // namespace totoyo
