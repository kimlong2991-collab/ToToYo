#include "scenes/magic.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "scenes/props.h"

namespace totoyo {
namespace {

constexpr float kPi = 3.14159265f;
constexpr uint32_t kSwordColors[MagicModels::kSwords] = {0xFFB62E, 0x4FC8FF, 0x5CFFB0, 0xC07CFF, 0xFF6A4A};

Color shade(Color c, float t) { return mix(c, t < 0.0f ? rgb(0x000000) : rgb(0xFFFFFF), std::fabs(t)); }

float smooth(float from, float to, float v) {
    const float t = std::clamp((v - from) / (to - from), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// ---- The ship. Built along +x, then turned. t goes from the stern (0) to the bow (1).
float along(float t) { return -15.5f + 31.0f * t; }
float halfWidth(float t) {
    const float bow = std::pow(std::max(0.0f, 1.0f - std::pow(std::max(0.0f, (t - 0.45f) / 0.55f), 2.4f)), 0.75f);
    const float stern = 0.62f + 0.38f * smooth(0.0f, 0.35f, t);
    return 0.06f + 3.55f * bow * stern;
}
float deckHeight(float t) {
    const float e = 2.0f * t - 1.0f;
    return (e > 0.0f ? 3.2f * std::pow(e, 3.2f) : 2.1f * std::pow(-e, 3.0f));
}
float keelHeight(float t) {
    const float e = 2.0f * t - 1.0f;
    return -4.1f + (e > 0.0f ? 5.2f * std::pow(e, 3.6f) : 3.4f * std::pow(-e, 4.0f));
}

void roof(MeshBuilder& b, Vec3 m, float x, float z, float high) {
    // Tiles that hang through and turn up at the corners.
    for (int side = 0; side < 4; ++side) {
        const float a = static_cast<float>(side) * kPi * 0.5f;
        const float wide = side % 2 == 0 ? x : z, deep = side % 2 == 0 ? z : x;
        b.place(Mat4::translation(m) * Mat4::rotationY(a));
        b.material(Material::kPlaster);
        b.sheet([&](float u, float v) {
                    const float s = u * 2.0f - 1.0f, down = 1.0f - v;
                    const float corner = std::pow(std::fabs(s), 5.0f) * down * down;
                    return Vec3{s * wide * (0.12f + 0.88f * down) * (1.0f + 0.06f * corner), high * std::pow(v, 1.55f) + 0.34f * high * corner, deep * (0.12f + 0.88f * down) * (1.0f + 0.06f * corner)};
                },
                [&](float u, float v) {
                    const float tile = 0.5f + 0.5f * std::cos(u * 2.0f * kPi * 11.0f);
                    return v < 0.09f || std::fabs(u - 0.5f) > 0.475f ? rgb(0xF0B83C) : shade(rgb(0x1F7A68), -0.35f + 0.40f * tile);
                },
                44, 8, 0.05f, 0.12f);
    }
    b.place(Mat4::identity());
    b.material(Material::kMetal);
    b.paint(rgb(0xFFCF52), 0.25f);
    b.ball(m + Vec3{0.0f, high * 1.02f, 0.0f}, {0.22f, 0.30f, 0.22f}, 10, 8);
    b.cylinder(m + Vec3{0.0f, high * 1.10f, 0.0f}, 0.9f, 0.10f, 0.01f, 8);
}

void buildHull(MeshBuilder& b) {
    b.place(Mat4::identity());
    b.material(Material::kWood);
    const auto side = [&](float s) {
        b.sheet([s](float u, float v) {
                    const float t = s > 0.0f ? u : 1.0f - u;
                    const float low = keelHeight(t), high = deckHeight(t) + 0.55f;
                    // Round below, almost upright above.
                    return Vec3{along(t) + (t > 0.7f ? (t - 0.7f) * 9.0f * v * v : 0.0f), low + (high - low) * v, s * halfWidth(t) * std::pow(v, 0.42f)};
                },
                [](float u, float v) {
                    if (v > 0.945f) {
                        return rgb(0xF2BC46);
                    }
                    if (v > 0.80f) {
                        // A red band with golden waves.
                        const float wave = std::sin(u * 150.0f) * 0.030f;
                        return std::fabs(v - 0.872f - wave) < 0.014f ? rgb(0xFFD76A) : rgb(0x9E2020);
                    }
                    if (v > 0.775f) {
                        return rgb(0xE0A434);
                    }
                    const float plank = v * 13.0f, in = plank - std::floor(plank);
                    const float own = props::chance(static_cast<int>(plank) * 37 + static_cast<int>(u * 9.0f + static_cast<float>(static_cast<int>(plank)) * 0.37f) * 11);
                    return shade(mix(rgb(0x6A3A1E), rgb(0x8E5630), own), in < 0.12f ? -0.5f : 0.0f);
                },
                96, 26);
    };
    side(1.0f);
    side(-1.0f);
    // Deck of long planks.
    b.sheet([](float u, float v) { const float s = 1.0f - v * 2.0f; return Vec3{along(u * 0.97f), deckHeight(u * 0.97f), s * halfWidth(u * 0.97f) * 0.97f}; },
            [](float u, float v) {
                const float plank = v * 15.0f, in = plank - std::floor(plank);
                return shade(mix(rgb(0x9C7244), rgb(0xB98A56), props::chance(static_cast<int>(plank) * 13 + static_cast<int>(u * 7.0f) * 5)), in < 0.10f ? -0.45f : 0.0f);
            },
            40, 30);
    // The flat back.
    b.paint(rgb(0x7A2020));
    b.box({along(0.0f) - 0.02f, 1.15f, 0.0f}, {0.12f, 2.9f, halfWidth(0.0f) * 1.85f});
    b.material(Material::kMetal);
    b.paint(rgb(0xF2BC46), 0.2f);
    b.ball({along(0.0f) - 0.10f, 1.3f, 0.0f}, {0.06f, 0.85f, 0.85f}, 20, 12);
    // Rail with lanterns.
    for (int i = 2; i <= 34; ++i) {
        const float t = 0.03f + 0.026f * static_cast<float>(i);
        for (const float s : {-1.0f, 1.0f}) {
            const Vec3 at{along(t) + (t > 0.7f ? (t - 0.7f) * 9.0f : 0.0f), deckHeight(t) + 0.72f, s * halfWidth(t)};
            b.material(Material::kWood);
            b.paint(rgb(0xB02A26));
            b.box(at, {0.09f, 0.55f, 0.09f});
            if (i % 6 == 0) {
                b.material(Material::kPlain);
                b.paintGlowing(rgb(0xFFD88A));
                b.ball(at + Vec3{0.0f, 0.62f, 0.0f}, {0.17f, 0.22f, 0.17f}, 10, 8);
                b.material(Material::kMetal);
                b.paint(rgb(0xD8A030));
                b.box(at + Vec3{0.0f, 0.86f, 0.0f}, {0.20f, 0.06f, 0.20f}, 0.5f, 0.5f);
            }
        }
    }
    for (const float s : {-1.0f, 1.0f}) {
        std::vector<Vec3> rail;
        for (int i = 0; i <= 30; ++i) {
            const float t = 0.03f + 0.95f * static_cast<float>(i) / 30.0f;
            rail.push_back({along(t) + (t > 0.7f ? (t - 0.7f) * 9.0f : 0.0f), deckHeight(t) + 1.02f, s * halfWidth(t)});
        }
        b.material(Material::kMetal);
        b.paint(rgb(0xF0B840), 0.1f);
        b.tube(rail, [](float) { return 0.075f; }, 7);
    }
    // The house of the captain with two roofs.
    b.material(Material::kWood);
    b.paint(rgb(0x7E2A22));
    b.box({-11.2f, 2.65f, 0.0f}, {5.2f, 2.4f, 4.0f});
    b.paint(rgb(0xE2A83A));
    for (const float x : {-13.7f, -11.2f, -8.7f}) {
        for (const float s : {-1.0f, 1.0f}) {
            b.box({x, 2.65f, s * 2.02f}, {0.22f, 2.5f, 0.16f});
        }
    }
    b.material(Material::kPlain);
    b.paintGlowing(rgb(0xFFC873));
    for (const float x : {-12.45f, -9.95f}) {
        b.box({x, 2.75f, 0.0f}, {1.5f, 1.1f, 4.06f});
    }
    b.box({-11.2f, 2.65f, 0.0f}, {5.26f, 1.3f, 1.4f});
    b.material(Material::kWood);
    b.paint(rgb(0x5A1E18));
    for (int i = -3; i <= 3; ++i) {
        for (const float x : {-12.45f, -9.95f}) {
            b.box({x + 0.23f * static_cast<float>(i), 2.75f, 0.0f}, {0.05f, 1.12f, 4.10f});
        }
    }
    roof(b, {-11.2f, 3.8f, 0.0f}, 3.5f, 2.9f, 1.5f);
    b.material(Material::kWood);
    b.paint(rgb(0x8E3026));
    b.box({-11.2f, 5.15f, 0.0f}, {2.3f, 1.2f, 1.9f});
    roof(b, {-11.2f, 5.6f, 0.0f}, 2.0f, 1.7f, 1.4f);
    // Masts with yards and ropes.
    const auto mast = [&](float x, float high, float wide) {
        const float foot = deckHeight((x + 15.5f) / 31.0f);
        b.material(Material::kWood);
        b.paint(rgb(0x5E3A22));
        b.cylinder({x, foot - 0.2f, 0.0f}, high + 1.4f, 0.26f, 0.10f, 10);
        for (const float y : {0.20f, 0.985f}) {
            const float w = wide * (y < 0.5f ? 1.0f : 0.72f);
            b.place(Mat4::translation({x + 0.12f, foot + high * y, 0.0f}) * Mat4::rotationX(kPi * 0.5f) * Mat4::translation({0.0f, -w * 1.06f, 0.0f}));
            b.cylinder({}, w * 2.12f, 0.10f, 0.10f, 8);
            b.place(Mat4::identity());
        }
        b.paint(rgb(0xC8B48C));
        for (const float s : {-1.0f, 1.0f}) {
            for (int k = 0; k < 3; ++k) {
                const float end = x - 0.6f - 0.7f * static_cast<float>(k);
                b.tube({{x, foot + high * 0.98f, 0.0f}, {end, deckHeight((end + 15.5f) / 31.0f) + 1.0f, s * halfWidth((end + 15.5f) / 31.0f)}}, [](float) { return 0.022f; }, 4);
            }
        }
        b.material(Material::kMetal);
        b.paint(rgb(0xFFCF52), 0.25f);
        b.ball({x, foot + high + 1.3f, 0.0f}, {0.20f, 0.28f, 0.20f}, 8, 6);
    };
    mast(-5.4f, 11.5f, 4.4f);
    mast(1.6f, 14.5f, 5.4f);
    mast(8.2f, 11.0f, 4.2f);
    // A dragon looks ahead at the bow.
    b.material(Material::kMetal);
    const Color gold = rgb(0xF6BE42);
    b.paint(gold, 0.18f);
    const std::vector<Vec3> neck = {{14.2f, 2.3f, 0.0f}, {16.6f, 3.6f, 0.0f}, {18.4f, 5.4f, 0.0f}, {18.9f, 7.2f, 0.0f}, {18.5f, 8.5f, 0.0f}, {19.0f, 9.3f, 0.0f}};
    b.tube(neck, [](float t) { return 0.86f - 0.42f * t + 0.03f * std::sin(t * 120.0f); }, 14);
    b.ball({19.7f, 9.35f, 0.0f}, {0.95f, 0.52f, 0.52f}, 14, 10, true, [](Vec3 p) { return Vec3{p.x, p.y * (1.0f - 0.35f * p.x), p.z * (1.0f - 0.30f * p.x)}; });
    b.ball({20.35f, 8.92f, 0.0f}, {0.62f, 0.16f, 0.30f}, 10, 6);
    b.paint(rgb(0xB02A26));
    for (int i = 0; i < 9; ++i) {
        // Mane and spines along the neck.
        const float t = static_cast<float>(i) / 8.0f;
        const Vec3 at = mix(mix(neck[1], neck[3], std::min(1.0f, t * 1.5f)), neck[5], std::max(0.0f, t * 1.5f - 0.5f) * 0.9f);
        b.place(Mat4::translation(at + Vec3{-0.45f, 0.30f, 0.0f}) * Mat4::rotationZ(0.9f + 0.3f * t));
        b.plate({{-0.20f, 0.0f}, {0.20f, 0.0f}, {0.0f, 1.05f}}, 0.10f);
    }
    b.place(Mat4::identity());
    b.paint(rgb(0xFFE9B0), 0.3f);
    for (const float s : {-1.0f, 1.0f}) {
        b.tube({{19.2f, 9.7f, 0.26f * s}, {18.5f, 10.5f, 0.50f * s}, {17.7f, 10.9f, 0.62f * s}, {17.1f, 11.6f, 0.55f * s}}, [](float t) { return 0.12f * (1.0f - t) + 0.015f; }, 7);
        b.tube({{20.4f, 9.2f, 0.30f * s}, {21.2f, 8.9f, 0.70f * s}, {21.0f, 8.1f, 1.05f * s}, {20.2f, 7.7f, 1.25f * s}}, [](float t) { return 0.05f * (1.0f - t) + 0.01f; }, 5);
        b.material(Material::kPlain);
        b.paintGlowing(rgb(0x7FF0FF));
        b.ball({20.0f, 9.62f, 0.36f * s}, {0.14f, 0.11f, 0.08f}, 8, 6);
        b.material(Material::kMetal);
        b.paint(rgb(0xFFE9B0), 0.3f);
    }
    // Its tail stands up behind.
    b.paint(gold, 0.18f);
    b.tube({{-14.8f, 1.0f, 0.0f}, {-17.0f, 2.6f, 0.0f}, {-17.8f, 5.2f, 0.0f}, {-17.0f, 7.4f, 0.0f}, {-15.7f, 7.7f, 0.0f}, {-15.4f, 6.6f, 0.0f}, {-16.2f, 6.3f, 0.0f}},
           [](float t) { return 0.62f * (1.0f - t) + 0.08f; }, 12);
}

void buildSail(MeshBuilder& b) {
    // Two half-widths wide (z from -1 to 1), one high. The wind blows it forward (+x).
    b.material(Material::kCloth);
    const auto shape = [](float u, float v) {
        const float s = u * 2.0f - 1.0f;
        const float wide = 1.0f - 0.28f * v;
        const float rib = std::fabs(std::sin(v * kPi * 6.0f));
        const float belly = (1.0f - s * s) * (0.35f + 0.65f * std::sin(kPi * std::min(1.0f, v * 0.85f + 0.08f)));
        return Vec3{0.30f * belly + 0.035f * rib, v, -s * wide * (0.965f + 0.035f * rib)};
    };
    const auto color = [](float u, float v) {
        const float s = u * 2.0f - 1.0f;
        const float edge = std::min(1.0f - std::fabs(s), std::min(v, 1.0f - v) * 1.6f);
        const float batten = std::fabs(std::sin(v * kPi * 6.0f));
        if (edge < 0.055f) {
            return rgb(0xF4C04C);
        }
        // A golden lotus sun in the middle.
        const float x = s * 1.25f, y = (v - 0.52f) * 2.0f, r = std::hypot(x, y), a = std::atan2(y, x);
        const float petal = 0.30f + 0.17f * std::fabs(std::cos(a * 4.0f));
        Color c = mix(rgb(0xB01C22), rgb(0xD8342E), v);
        if (r < 0.17f || (r > 0.21f && r < petal) || (r > 0.55f && r < 0.585f)) {
            c = rgb(0xFFD468);
        }
        return shade(c, batten < 0.16f ? -0.42f : 0.0f);
    };
    b.sheet(shape, color, 40, 48, 0.012f, 0.30f);
}

void buildFlag(MeshBuilder& b) {  // 1 long, streams to -x
    b.material(Material::kCloth);
    b.sheet([](float u, float v) { const float w = 0.14f * (1.0f - 0.75f * u); return Vec3{-u, (v - 0.5f) * 2.0f * w, 0.09f * u * std::sin(u * 11.0f)}; },
            [](float u, float v) { return std::fabs(v - 0.5f) > 0.38f ? rgb(0xFFD468) : mix(rgb(0xD8262C), rgb(0xFF7A3C), u); }, 24, 4, 0.006f, 0.35f);
}

void buildWing(MeshBuilder& b) {  // a feather of light along +z, 1 long
    b.material(Material::kPlain);
    b.paintGlowing(rgb(0x8FE8FF));
    b.place(Mat4::rotationX(kPi * 0.5f));
    b.plate({{-0.05f, 0.0f}, {0.05f, 0.0f}, {0.11f, 0.45f}, {0.02f, 1.0f}, {-0.10f, 0.55f}}, 0.008f);
    b.place(Mat4::identity());
}

}  // namespace

void SkyShip::build() {
    const auto make = [](Mesh& mesh, void (*shape)(MeshBuilder&)) {
        MeshBuilder b;
        shape(b);
        mesh.upload(b);
    };
    make(hull_, buildHull);
    make(sail_, buildSail);
    make(flag_, buildFlag);
    make(wing_, buildWing);
}

void SkyShip::destroy() {
    model_.reset();
    for (Mesh* mesh : {&hull_, &sail_, &flag_, &wing_}) {
        mesh->destroy();
    }
}

namespace {
// It rises and falls on the clouds and rolls a little.
Mat4 rocking(const Mat4& place, float seconds) {
    return place * Mat4::translation({0.0f, 0.35f * std::sin(seconds * 0.9f), 0.0f}) * Mat4::rotationZ(0.030f * std::sin(seconds * 0.7f)) * Mat4::rotationX(0.018f * std::sin(seconds * 0.9f + 1.0f));
}
struct Rig {
    float x, foot, high, wide;
};
constexpr Rig kRigs[] = {{-5.4f, 0.1f, 11.5f, 4.4f}, {1.6f, 0.0f, 14.5f, 5.4f}, {8.2f, 0.35f, 11.0f, 4.2f}};
}  // namespace

Mat4 SkyShip::deck(const Mat4& place, float seconds) { return rocking(place, seconds) * Mat4::translation({0.0f, 0.02f, 3.4f}); }

void SkyShip::useModel(std::shared_ptr<const character::GltfCharacter> model) {
    model_ = std::move(model);
}

void SkyShip::draw(SceneRenderer& renderer, const Mat4& place, float seconds, int lod) const {
    const Mat4 whole = rocking(place, seconds);
    if (model_ != nullptr && !model_->empty()) {
        static thread_local std::vector<Mat4> joints;
        joints.assign(static_cast<std::size_t>(model_->joints()), whole);
        const auto name = [](const char* what, int i, const char* end) { return std::string("ship.") + what + std::to_string(i) + end; };
        const auto rest = [this](int joint) { return joint >= 0 ? model_->restOf(joint).transformPoint({}) : Vec3{}; };
        for (int i = 0; i < 3; ++i) {
            const int sail = model_->jointOf(name("sail", i, ""));
            if (sail < 0) {
                continue;
            }
            // The wind comes in gusts: the cloth fills, trembles and pulls at its ropes.
            const float own = static_cast<float>(i) * 1.7f;
            const float gust = 0.5f + 0.5f * std::sin(seconds * 1.1f + own);
            const Vec3 at = rest(sail);
            joints[static_cast<std::size_t>(sail)] = whole * Mat4::translation(at + Vec3{0.0f, 0.0f, 0.42f * gust + 0.05f * std::sin(seconds * 6.1f + own * 2.0f)}) *
                                                    Mat4::rotationY(0.035f * std::sin(seconds * 0.6f + own)) * Mat4::rotationX(-0.018f * gust) *
                                                    Mat4::scaling({1.0f + 0.012f * gust, 1.0f, 1.0f + 0.22f * gust});
        }
        for (int i = 0; i < 4; ++i) {
            // Three pieces of each flag hang on one another, so a wave runs through them.
            Mat4 at = whole;
            Vec3 before;
            for (int k = 0; k < 3; ++k) {
                constexpr const char* kEnds[] = {"a", "b", "c"};
                const int flag = model_->jointOf(name("flag", i, kEnds[k]));
                if (flag < 0) {
                    break;
                }
                const Vec3 here = rest(flag);
                const float wave = seconds * 5.2f + static_cast<float>(i) * 1.3f - static_cast<float>(k) * 1.15f;
                at = at * Mat4::translation(here - before) * Mat4::rotationY((0.10f + 0.16f * static_cast<float>(k)) * std::sin(wave)) * Mat4::rotationX(0.05f * std::sin(wave * 0.7f + 1.0f));
                joints[static_cast<std::size_t>(flag)] = at;
                before = here;
            }
        }
        model_->drawPosed(renderer, joints, nullptr, lod);
        return;
    }
    const bool detail = lod < 2;
    const Mat4 at = whole * Mat4::rotationY(-kPi * 0.5f);  // the meshes lie along x
    renderer.mesh(hull_, at);
    for (std::size_t i = 0; i < 3; ++i) {
        const Rig& rig = kRigs[i];
        const float own = static_cast<float>(i) * 1.7f;
        // The wind comes in gusts: the cloth fills, trembles and swings around the mast.
        const float gust = 1.0f + 0.13f * std::sin(seconds * 1.1f + own) + 0.035f * std::sin(seconds * 7.3f + own * 2.0f);
        const float swing = 0.10f * std::sin(seconds * 0.45f + own);
        renderer.mesh(sail_, at * Mat4::translation({rig.x + 0.25f, rig.foot + rig.high * 0.205f, 0.0f}) * Mat4::rotationY(swing) *
                                 Mat4::scaling({rig.wide * gust, rig.high * 0.775f, rig.wide}));
        if (detail) {
            renderer.mesh(flag_, at * Mat4::translation({rig.x, rig.foot + rig.high + 1.0f, 0.0f}) * Mat4::rotationY(0.25f * std::sin(seconds * 1.3f + own)) * Mat4::rotationZ(0.10f * std::sin(seconds * 2.1f + own)) *
                                     Mat4::scaling({4.2f, 3.0f, 5.5f * std::sin(seconds * 6.0f + own)}));
        }
    }
}

void SkyShip::drawMagic(SceneRenderer& renderer, const Mat4& place, float seconds) const {
    const Mat4 at = rocking(place, seconds) * Mat4::rotationY(-kPi * 0.5f);
    // Feathers of light row through the air on both sides.
    for (int i = 0; i < 7; ++i) {
        const float x = -9.0f + 2.7f * static_cast<float>(i);
        const float beat = std::sin(seconds * 1.8f - static_cast<float>(i) * 0.45f);
        for (const float s : {-1.0f, 1.0f}) {
            const float size = 6.2f - 0.5f * std::fabs(static_cast<float>(i) - 3.0f);
            renderer.clearMesh(wing_, at * Mat4::translation({x, -1.7f, s * 2.7f}) * Mat4::rotationY(s > 0.0f ? -0.55f : kPi + 0.55f) * Mat4::rotationX(0.20f + 0.34f * beat) * Mat4::scaling({size * 1.5f, 1.0f, size}),
                               0.62f + 0.20f * beat, false);
        }
    }
    const Vec3 below = at.transformPoint({0.0f, -4.9f, 0.0f});
    renderer.magicCircle(below, 11.0f, {0.35f, 0.80f, 1.0f}, 0.75f);
    renderer.magicCircle(below + Vec3{0.0f, -0.7f, 0.0f}, 7.0f, {1.0f, 0.75f, 0.30f}, 0.60f);
    const auto own = [](int i, float k) {
        const float v = std::sin(static_cast<float>(i) * 12.9898f + k * 78.233f) * 43758.547f;
        return v - std::floor(v);
    };
    for (int i = 0; i < 90; ++i) {
        // Stars run along the hull and stay behind.
        const float t = std::fmod(seconds * (0.16f + 0.14f * own(i, 1.0f)) + own(i, 2.0f), 1.0f);
        const float a = own(i, 3.0f) * 2.0f * kPi;
        Spark s;
        s.at = at.transformPoint({14.0f - 46.0f * t, -2.6f + 2.4f * std::sin(a) - 1.5f * t, (3.0f + 2.5f * t) * std::cos(a)});
        s.color = i % 3 == 0 ? Vec3{1.0f, 0.80f, 0.40f} : Vec3{0.45f, 0.85f, 1.0f};
        s.shape = static_cast<float>(i % 2 == 0 ? Spark::Shape::kStar : Spark::Shape::kEmber);
        s.size = 0.30f + 0.35f * own(i, 4.0f);
        s.light = std::min(1.0f, 6.0f * t) * (1.0f - t);
        s.turn = seconds + a;
        renderer.spark(s);
    }
}

void MagicModels::build() {
    for (std::size_t i = 0; i < kSwords; ++i) {
        MeshBuilder b;
        const Color light = rgb(kSwordColors[i]);
        // Lies flat, the tip to +z, where a hero looks. The feet stand on y = 0.
        const Mat4 flat = Mat4::translation({0.0f, -0.045f, 0.0f}) * Mat4::rotationX(kPi * 0.5f);
        b.place(flat);
        b.material(Material::kMetal);
        b.paint(mix(rgb(0xE8F2FF), light, 0.10f), 0.35f);
        b.plate({{-0.17f, -0.55f}, {0.17f, -0.55f}, {0.155f, 1.15f}, {0.0f, 1.75f}, {-0.155f, 1.15f}}, 0.05f);
        b.paintGlowing(mix(light, rgb(0xFFFFFF), 0.25f));
        b.plate({{-0.030f, -0.50f}, {0.030f, -0.50f}, {0.018f, 1.25f}, {-0.018f, 1.25f}}, 0.062f);
        for (const float s : {-1.0f, 1.0f}) {
            // Edges of light, in convex pieces.
            b.plate({{0.165f * s, -0.55f}, {0.215f * s, -0.50f}, {0.190f * s, 1.17f}, {0.150f * s, 1.15f}}, 0.022f);
            b.plate({{0.150f * s, 1.15f}, {0.190f * s, 1.17f}, {0.0f, 1.90f}, {0.0f, 1.74f}}, 0.022f);
        }
        b.paint(rgb(0xF2B83C), 0.2f);
        b.plate({{-0.42f, -0.72f}, {0.42f, -0.72f}, {0.24f, -0.55f}, {-0.24f, -0.55f}}, 0.10f);
        for (const float s : {-1.0f, 1.0f}) {
            b.plate({{0.30f * s, -0.70f}, {0.62f * s, -0.42f}, {0.40f * s, -0.60f}}, 0.07f);
        }
        b.ball({0.0f, -0.64f, 0.05f}, {0.09f, 0.09f, 0.05f}, 10, 8);
        b.paint(mix(rgb(0x3A1E16), light, 0.15f));
        b.tube({{0.0f, -0.72f, 0.0f}, {0.0f, -1.16f, 0.0f}}, [](float t) { return 0.052f + 0.006f * std::sin(t * 60.0f); }, 10);
        b.paint(rgb(0xF2B83C), 0.2f);
        b.ball({0.0f, -1.22f, 0.0f}, {0.085f, 0.085f, 0.085f}, 10, 8);
        swords_[i].upload(b);
    }
    const Color lacquer = rgb(0x5E1216), gold = rgb(0xF6BE42);
    MeshBuilder b;
    b.material(Material::kWood);
    b.paint(lacquer);
    b.box({0.0f, 0.26f, 0.0f}, {0.94f, 0.44f, 0.62f}, 1.04f, 1.04f);
    b.material(Material::kMetal);
    b.paint(gold, 0.16f);
    b.box({0.0f, 0.045f, 0.0f}, {1.02f, 0.09f, 0.70f}, 0.96f, 0.96f);
    b.box({0.0f, 0.475f, 0.0f}, {1.03f, 0.055f, 0.71f});
    for (const float x : {-0.47f, 0.47f}) {
        for (const float z : {-0.31f, 0.31f}) {
            b.box({x, 0.26f, z}, {0.085f, 0.46f, 0.085f});
            b.ball({x * 1.02f, 0.02f, z * 1.02f}, {0.07f, 0.05f, 0.07f}, 8, 6);
        }
    }
    for (const float z : {-1.0f, 1.0f}) {
        // A lotus on the front and the back.
        for (int k = -2; k <= 2; ++k) {
            b.place(Mat4::translation({0.0f, 0.17f, 0.322f * z}) * Mat4::rotationZ(static_cast<float>(k) * 0.52f));
            b.plate({{-0.035f, 0.02f}, {0.035f, 0.02f}, {0.05f, 0.12f}, {0.0f, 0.23f}, {-0.05f, 0.12f}}, 0.022f);
        }
        b.place(Mat4::identity());
        for (const float x : {-0.30f, 0.30f}) {
            b.box({x, 0.26f, 0.322f * z}, {0.035f, 0.40f, 0.016f});
        }
    }
    b.material(Material::kPlain);
    b.paintGlowing(rgb(0x7FF4E0));
    b.box({0.0f, 0.512f, 0.0f}, {0.95f, 0.020f, 0.63f});
    box_.upload(b);
    // The lid is round, with a jade stone that shines.
    MeshBuilder l;
    l.material(Material::kWood);
    const auto arch = [](float grow) {
        return [grow](float u, float v) {
            const float a = kPi * v;
            return Vec3{(u - 0.5f) * 0.98f * grow, 0.235f * grow * std::sin(a), 0.335f * grow * std::cos(a)};
        };
    };
    l.sheet(arch(1.0f), [&](float u, float) { return std::fabs(u - 0.5f) > 0.45f || std::fabs(std::fabs(u - 0.5f) - 0.25f) < 0.032f ? gold : lacquer; }, 60, 14, 0.02f, 0.05f);
    l.paint(lacquer);
    for (const float s : {-1.0f, 1.0f}) {
        std::vector<Point2> end;
        for (int i = 0; i <= 14; ++i) {
            const float a = kPi * static_cast<float>(i) / 14.0f;
            end.push_back({0.33f * std::cos(a), 0.23f * std::sin(a)});
        }
        l.place(Mat4::translation({0.475f * s, 0.0f, 0.0f}) * Mat4::rotationY(kPi * 0.5f));
        l.plate(end, 0.02f);
    }
    l.place(Mat4::identity());
    l.material(Material::kMetal);
    l.paint(gold, 0.16f);
    l.ball({0.0f, 0.235f, 0.0f}, {0.15f, 0.05f, 0.15f}, 14, 8);
    l.material(Material::kPlain);
    l.paintGlowing(rgb(0x7FF4E0));
    l.ball({0.0f, 0.30f, 0.0f}, {0.075f, 0.095f, 0.075f}, 8, 6, false);
    lid_.upload(l);
}

void MagicModels::destroy() {
    for (Mesh& sword : swords_) {
        sword.destroy();
    }
    box_.destroy();
    lid_.destroy();
}

Vec3 MagicModels::swordColor(std::size_t look) { return rgb(kSwordColors[look % kSwords]).toVec3(); }

void MagicModels::drawSword(SceneRenderer& renderer, const Mat4& place, std::size_t look, float size) const {
    renderer.mesh(swords_[look % kSwords], place * Mat4::scaling({size, size, size}));
}

void MagicModels::drawSwordLight(SceneRenderer& renderer, Vec3 feet, Vec3 velocity, std::size_t look, float seconds, float strength) const {
    const Vec3 color = swordColor(look);
    const Vec3 back = velocity * -1.0f;
    const Vec3 side = normalize(cross(velocity, {0.0f, 1.0f, 0.0f}), {1.0f, 0.0f, 0.0f});
    const bool less = renderer.quality() == 0;
    // A jet of flame behind the blade, white at its root.
    const Vec3 end = feet + normalize(back, {0.0f, 0.0f, 1.0f}) * 0.80f + Vec3{0.0f, -0.05f, 0.0f};
    const int flames = less ? 3 : 7;
    for (int i = 0; i < flames; ++i) {
        const float t = std::fmod(seconds * 2.3f + static_cast<float>(i) / static_cast<float>(flames), 1.0f);
        Cloud c;
        c.at = end + Vec3{0.0f, 0.03f * std::sin(seconds * 9.0f + static_cast<float>(i)), 0.0f} + back * (0.26f * t) + side * (0.05f * std::sin(seconds * 7.0f + static_cast<float>(i) * 2.0f));
        c.size = 0.17f + 0.20f * t;
        c.heat = 1.0f - 0.65f * t;
        c.cover = strength * (1.0f - t) * std::min(1.0f, t * 7.0f) * 0.85f;
        c.seed = static_cast<float>(i) * 0.43f + std::floor(seconds * 2.3f + static_cast<float>(i) / static_cast<float>(flames)) * 0.17f;
        c.color = color;
        c.energy = 1.0f;
        c.tail = back * 0.12f;
        c.flow = 2.6f;
        renderer.cloud(c);
    }
    const int count = less ? 12 : 26;
    for (int i = 0; i < count; ++i) {
        const float t = std::fmod(seconds * 1.7f + static_cast<float>(i) * 0.6180340f, 1.0f);
        const float a = static_cast<float>(i) * 2.399963f + seconds * 2.0f;
        const Vec3 out = side * (0.22f * std::cos(a)) + Vec3{0.0f, 0.16f * std::sin(a), 0.0f};
        Spark s;
        s.at = end + back * (0.02f + 0.55f * t) + out * (0.6f + t);
        s.color = i % 4 == 0 ? Vec3{1.0f, 1.0f, 0.95f} : color;
        s.shape = static_cast<float>(i % 3 == 0 ? Spark::Shape::kEmber : Spark::Shape::kStreak);
        s.size = 0.13f + 0.12f * (1.0f - t);
        s.light = strength * (1.0f - t) * 0.9f;
        s.turn = renderer.turnOf(back * -1.0f + out * 2.0f);
        renderer.spark(s);
    }
}

Mat4 MagicModels::leaving(float age) {
    // Hit: the body falls back a little. Then the circle lifts it, it turns, and it flies up as a line of light.
    const float hit = smooth(0.0f, 0.22f, age) * (1.0f - smooth(0.32f, 0.70f, age));
    const float lift = smooth(0.30f, 1.0f, age);
    const float gone = smooth(0.95f, kBodySeconds, age);
    const float turn = 7.0f * std::pow(std::max(0.0f, age - 0.30f), 2.0f);
    return Mat4::translation({0.0f, 1.0f * lift + 26.0f * gone * gone, 0.0f}) * Mat4::rotationY(turn) * Mat4::rotationX(-0.62f * hit) *
           Mat4::scaling({1.0f - 0.97f * gone, 1.0f + 5.0f * gone, 1.0f - 0.97f * gone});
}

void MagicModels::drawBox(SceneRenderer& renderer, Vec3 place, float turn, float age, float gone) const {
    if (age < kBoxFrom || gone >= 1.0f) {
        return;
    }
    // It comes down out of the light and jumps once.
    const float t = age - kBoxFrom;
    const float fall = std::max(0.0f, 1.0f - t / 0.28f);
    const float jump = t > 0.28f && t < 0.56f ? 0.16f * std::sin((t - 0.28f) / 0.28f * kPi) : 0.0f;
    const float grow = std::min(1.0f, 0.2f + t * 3.4f) * (1.0f - gone);
    const Mat4 at = Mat4::translation(place + Vec3{0.0f, 2.3f * fall * fall + jump + 0.9f * gone, 0.0f}) * Mat4::rotationY(turn + 5.0f * fall + 4.0f * gone * gone) * Mat4::scaling({grow, grow, grow});
    renderer.mesh(box_, at);
    // The lid stands open a little, light comes out.
    const float open = 0.16f + 0.03f * std::sin(age * 2.0f) + 1.3f * gone;
    renderer.mesh(lid_, at * Mat4::translation({0.0f, 0.505f, -0.33f}) * Mat4::rotationX(-open) * Mat4::translation({0.0f, 0.0f, 0.33f}));
}

void MagicModels::drawLeaving(SceneRenderer& renderer, Vec3 place, Vec3 color, float age, float gone, float far) const {
    const Vec3 ground = place + Vec3{0.0f, 0.06f, 0.0f};
    if (age < 2.6f) {
        const float open = smooth(0.05f, 0.45f, age), fade = 1.0f - smooth(1.7f, 2.6f, age);
        if (far < 160.0f) {
            renderer.magicCircle(ground, 0.4f + 1.5f * open, color, 1.5f * open * fade);
            renderer.magicCircle(ground + Vec3{0.0f, 0.9f * smooth(0.3f, 1.0f, age) + 0.2f, 0.0f}, 0.3f + 0.85f * open, {1.0f, 0.95f, 0.80f}, 0.9f * open * (1.0f - smooth(1.0f, 1.5f, age)));
        }
        // The pillar opens, then gets thin and is gone.
        const float power = smooth(0.25f, 0.60f, age) * (1.0f - smooth(1.35f, 2.2f, age));
        const float wide = (0.35f + 0.85f * smooth(0.25f, 0.85f, age)) * (1.0f - 0.75f * smooth(1.1f, 1.9f, age)) * (1.0f + far * 0.006f);
        if (power > 0.01f) {
            renderer.beam(ground, 60.0f, wide, color, power * 0.70f);
        }
        if (far < 90.0f) {
            renderer.swirl(ground, 0.6f + 2.4f * smooth(0.2f, 1.1f, age), 0.85f - 0.35f * smooth(0.8f, 1.3f, age), color, 1.5f * power);
            // The body burns up in light: flames climb around it and take it along.
            const bool less = renderer.quality() == 0;
            const int flames = less ? 4 : 10;
            for (int i = 0; i < flames; ++i) {
                const float own = static_cast<float>(i) / static_cast<float>(flames);
                const float t = (age - 0.12f - 0.70f * own) / 0.75f;
                if (t <= 0.0f || t >= 1.0f) {
                    continue;
                }
                const float a = static_cast<float>(i) * 2.399963f + t * 2.5f;
                Cloud c;
                c.at = place + Vec3{std::sin(a) * 0.30f, 0.25f + 2.3f * t, std::cos(a) * 0.30f};
                c.size = 0.34f + 0.30f * t;
                c.heat = 1.0f - 0.60f * t;
                c.cover = std::sin(t * kPi) * 0.62f;
                c.seed = own * 3.1f;
                c.color = color;
                c.energy = 1.0f;
                c.tail = {0.0f, 0.9f + 0.8f * t, 0.0f};
                c.flow = 2.2f;
                renderer.cloud(c);
            }
            // Dust is pushed away over the ground.
            for (int i = 0; i < (less ? 5 : 10); ++i) {
                const float t = (age - 0.05f) / 1.5f;
                if (t <= 0.0f || t >= 1.0f) {
                    break;
                }
                const float a = static_cast<float>(i) * 6.2831853f / (less ? 5.0f : 10.0f) + 0.4f * std::sin(static_cast<float>(i) * 5.0f);
                const float r = 0.35f + 1.5f * std::sqrt(t);
                Cloud c;
                c.at = place + Vec3{std::sin(a) * r, 0.16f + 0.20f * t, std::cos(a) * r};
                c.size = 0.24f + 0.55f * t;
                c.cover = 0.34f * (1.0f - t) * std::min(1.0f, t * 9.0f);
                c.seed = static_cast<float>(i) * 0.31f + age * 0.06f;
                c.shade = 0.62f;
                c.color = mix({1.0f, 1.0f, 1.0f}, color, 0.30f * (1.0f - t));
                renderer.cloud(c);
            }
            const int count = less ? 22 : 64;
            for (int i = 0; i < count; ++i) {
                const float own = static_cast<float>(i) * 0.6180340f - std::floor(static_cast<float>(i) * 0.6180340f);
                const float t = (age - 0.20f - 0.75f * own) / 0.95f;
                if (t <= 0.0f || t >= 1.0f) {
                    continue;
                }
                const float a = static_cast<float>(i) * 2.399963f + t * (3.0f + 3.0f * own) + 0.4f * std::sin(t * 9.0f + own * 20.0f);
                const float r = 0.25f + 0.75f * own * (1.0f - 0.5f * t);
                Spark s;
                s.at = place + Vec3{std::sin(a) * r, 0.1f + 5.2f * t * t, std::cos(a) * r};
                s.color = i % 3 == 0 ? Vec3{1.0f, 1.0f, 0.95f} : color;
                s.shape = static_cast<float>(i % 2 == 0 ? Spark::Shape::kStreak : Spark::Shape::kEmber);
                s.size = 0.05f + 0.07f * own + (i % 2 == 0 ? 0.10f * t : 0.0f);
                s.light = std::sin(t * kPi) * (0.7f + 0.3f * std::sin(age * 31.0f + own * 40.0f));
                s.turn = renderer.turnOf({std::cos(a) * r * 3.0f, 10.4f * t, -std::sin(a) * r * 3.0f});
                renderer.spark(s);
            }
        }
    }
    const float boxed = smooth(kBoxFrom + 0.2f, kBoxFrom + 0.8f, age) * (1.0f - gone);
    if (boxed > 0.01f && far < 90.0f) {
        // So that the box is found again.
        renderer.beam(ground + Vec3{0.0f, 0.35f, 0.0f}, 3.2f, 0.26f, mix(color, {0.55f, 1.0f, 0.90f}, 0.5f), (0.34f + 0.06f * std::sin(age * 2.4f)) * boxed);
        for (int i = 0; i < 6 && far < 40.0f; ++i) {
            const float t = std::fmod(age * 0.45f + static_cast<float>(i) / 6.0f, 1.0f), a = static_cast<float>(i) * 1.9f + age * 0.8f;
            Spark s;
            s.at = place + Vec3{0.34f * std::sin(a), 0.55f + 1.3f * t, 0.34f * std::cos(a)};
            s.color = {0.60f, 1.0f, 0.88f};
            s.shape = static_cast<float>(Spark::Shape::kEmber);
            s.size = 0.05f;
            s.light = boxed * std::sin(t * kPi);
            s.turn = a;
            renderer.spark(s);
        }
    }
    if (gone > 0.0f && gone < 1.0f && far < 90.0f) {
        renderer.beam(ground, 9.0f, 0.5f * (1.0f - gone), color, std::sin(gone * kPi));
    }
}

}  // namespace totoyo
