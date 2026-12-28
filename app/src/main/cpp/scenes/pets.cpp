#include "scenes/pets.h"

#include <cmath>
#include <string_view>

#include "game/catalog.h"

namespace totoyo {
namespace {

const Color kInk = rgb(0x1B1626);

void eyes(MeshBuilder& b, Vec3 place, float turn, float size) {
    for (const float side : {-1.0f, 1.0f}) {
        b.place(Mat4::translation({place.x * side, place.y, place.z}) *
                Mat4::rotationY(turn * side));
        b.paintGlowing(kInk);
        b.ball({}, {0.021f * size, 0.028f * size, 0.010f}, 10, 6);
        b.paintGlowing(rgb(0xFFFFFF));
        b.ball({-0.006f * size, 0.010f * size, 0.009f}, {0.007f * size, 0.008f * size, 0.003f}, 6, 4);
    }
    b.place(Mat4::identity());
}

void scarf(MeshBuilder& b, Vec3 center, float radius, Color color) {
    b.paint(color);
    std::vector<Vec3> ring;
    for (int i = 0; i <= 14; ++i) {
        const float a = static_cast<float>(i) / 14.0f * 6.2831853f;
        ring.push_back(center + Vec3{std::sin(a) * radius, std::cos(a) * -0.022f,
                                     std::cos(a) * radius});
    }
    b.tube(ring, [](float) { return 0.034f; }, 8);
    b.place(Mat4::translation(center + Vec3{0.0f, -0.035f, radius + 0.030f}) *
            Mat4::rotationX(0.25f));
    b.plate({{-0.085f, 0.02f}, {0.085f, 0.02f}, {0.0f, -0.120f}}, 0.022f);
    b.place(Mat4::identity());
    b.paint(rgb(0xFFC93C));
    b.ball(center + Vec3{0.0f, -0.030f, radius + 0.050f}, {0.024f, 0.026f, 0.024f}, 8, 6);
}

void legs(MeshBuilder& b, float x, float z, float height, float radius, Color leg, Color paw) {
    for (const float side : {-1.0f, 1.0f}) {
        b.paint(leg);
        b.cylinder({x * side, 0.03f, z}, height, radius * 0.85f, radius, 10);
        b.paint(paw);
        b.ball({x * side, 0.032f, z + 0.018f}, {radius * 1.12f, 0.034f, radius * 1.45f}, 10, 6);
    }
}

}  // namespace

void Pet::build(std::size_t index) {
    const Color main = kPets[index].main;
    const Color accent = kPets[index].accent;
    MeshBuilder body;
    MeshBuilder head;
    MeshBuilder tail;
    for (MeshBuilder* part : {&body, &head, &tail}) {
        part->material(Material::kHair);
    }
    tailRoot_ = {0.0f, 0.10f, -0.17f};
    const std::string_view shape = kPets[index].shape();
    if (shape == "fox") {
        neck_ = {0.0f, 0.475f, 0.045f};
        body.paint(main);
        body.ball({0.0f, 0.30f, -0.02f}, {0.135f, 0.235f, 0.135f}, 16, 10);
        body.ball({0.0f, 0.15f, -0.09f}, {0.180f, 0.150f, 0.165f}, 16, 10);
        legs(body, 0.070f, 0.100f, 0.25f, 0.043f, main, main);
        legs(body, 0.140f, 0.030f, 0.03f, 0.055f, main, main);
        scarf(body, {0.0f, 0.455f, 0.025f}, 0.105f, accent);

        head.paint(main);
        head.ball({0.0f, 0.10f, 0.02f}, {0.155f, 0.128f, 0.130f}, 16, 10);
        head.ball({0.0f, 0.058f, 0.135f}, {0.056f, 0.042f, 0.085f}, 12, 8);
        for (const float side : {-1.0f, 1.0f}) {
            head.place(Mat4::translation({0.092f * side, 0.185f, 0.0f}) *
                       Mat4::rotationZ(-0.28f * side));
            head.paint(main);
            head.plate({{-0.062f, 0.0f}, {0.062f, 0.0f}, {0.010f * side, 0.165f}}, 0.050f);
            head.paint(accent);
            head.place(Mat4::translation({0.092f * side, 0.190f, 0.018f}) *
                       Mat4::rotationZ(-0.28f * side));
            head.plate({{-0.034f, 0.0f}, {0.034f, 0.0f}, {0.006f * side, 0.110f}}, 0.024f);
            // Red cheek stripes.
            for (int i = 0; i < 2; ++i) {
                head.place(Mat4::translation({0.128f * side, 0.075f - 0.036f * static_cast<float>(i),
                                              0.098f - 0.006f * static_cast<float>(i)}) *
                           Mat4::rotationY(0.85f * side) * Mat4::rotationZ(0.22f * side));
                head.plate({{-0.034f, 0.0f}, {0.0f, 0.009f}, {0.036f, 0.0f}, {0.0f, -0.007f}},
                           0.020f);
            }
        }
        head.place(Mat4::translation({0.0f, 0.178f, 0.118f}) * Mat4::rotationX(-0.55f));
        head.plate({{0.0f, 0.045f}, {0.018f, 0.005f}, {0.0f, -0.030f}, {-0.018f, 0.005f}}, 0.022f);
        head.place(Mat4::identity());
        head.paint(kInk);
        head.ball({0.0f, 0.078f, 0.216f}, {0.019f, 0.014f, 0.012f}, 8, 6);
        eyes(head, {0.072f, 0.112f, 0.137f}, 0.42f, 1.0f);

        const std::vector<Vec3> curl{{0.0f, 0.0f, 0.02f}, {0.10f, 0.03f, -0.14f},
                                     {0.24f, 0.12f, -0.17f}, {0.32f, 0.26f, -0.12f},
                                     {0.31f, 0.40f, -0.08f}, {0.24f, 0.48f, -0.07f}};
        const auto size = [](float v) { return 0.028f + 0.082f * std::sin(v * 2.55f); };
        tail.paint(main);
        tail.tube(curl, [&](float v) { return v > 0.98f ? 0.0f : size(v); }, 12);
        tail.paint(accent);
        tail.ball({0.250f, 0.455f, -0.071f}, {0.066f, 0.088f, 0.062f}, 12, 8);
    } else if (shape == "panda") {
        neck_ = {0.0f, 0.46f, 0.03f};
        body.paint(main);
        body.ball({0.0f, 0.25f, -0.02f}, {0.215f, 0.260f, 0.190f}, 18, 12);
        body.paint(accent);
        body.ball({0.0f, 0.395f, -0.01f}, {0.200f, 0.085f, 0.168f}, 16, 8);
        for (const float side : {-1.0f, 1.0f}) {
            body.tube({{0.165f * side, 0.38f, 0.03f}, {0.215f * side, 0.27f, 0.10f},
                       {0.150f * side, 0.19f, 0.185f}},
                      [](float v) { return 0.058f - 0.006f * v; }, 10);
            body.ball({0.150f * side, 0.19f, 0.185f}, {0.056f, 0.056f, 0.056f}, 10, 7);
            body.tube({{0.12f * side, 0.10f, 0.04f}, {0.17f * side, 0.075f, 0.18f},
                       {0.18f * side, 0.075f, 0.27f}},
                      [](float) { return 0.066f; }, 10);
            body.ball({0.18f * side, 0.080f, 0.275f}, {0.068f, 0.076f, 0.040f}, 10, 7);
        }
        // Holding a stick of bamboo.
        body.place(Mat4::translation({0.150f, 0.19f, 0.235f}) * Mat4::rotationZ(0.30f));
        body.paint(rgb(0x6FBF4A));
        body.cylinder({0.0f, -0.13f, 0.0f}, 0.36f, 0.015f, 0.015f, 8);
        body.paint(rgb(0x4C9A38));
        body.plate({{0.0f, 0.18f}, {0.095f, 0.225f}, {0.035f, 0.150f}}, 0.008f);
        body.plate({{0.0f, 0.13f}, {-0.090f, 0.200f}, {-0.020f, 0.110f}}, 0.008f);
        body.place(Mat4::identity());

        head.paint(main);
        head.ball({0.0f, 0.115f, 0.02f}, {0.190f, 0.160f, 0.160f}, 18, 12);
        head.ball({0.0f, 0.068f, 0.150f}, {0.074f, 0.054f, 0.052f}, 12, 8);
        head.paint(accent);
        for (const float side : {-1.0f, 1.0f}) {
            head.ball({0.140f * side, 0.245f, 0.0f}, {0.060f, 0.060f, 0.034f}, 12, 8);
            head.place(Mat4::translation({0.078f * side, 0.120f, 0.150f}) *
                       Mat4::rotationY(0.42f * side) * Mat4::rotationZ(0.45f * side));
            head.ball({}, {0.040f, 0.054f, 0.026f}, 12, 8);
            head.place(Mat4::identity());
        }
        head.ball({0.0f, 0.090f, 0.201f}, {0.024f, 0.017f, 0.012f}, 8, 6);
        for (const float side : {-1.0f, 1.0f}) {
            head.paintGlowing(rgb(0xFFFFFF));
            head.ball({0.076f * side, 0.130f, 0.172f}, {0.013f, 0.014f, 0.009f}, 8, 6);
        }
        tail.paint(main);
        tail.ball({0.0f, 0.05f, -0.03f}, {0.05f, 0.05f, 0.05f}, 10, 7);
    } else {
        neck_ = {0.0f, 0.38f, 0.0f};
        const Color belly = mix(main, rgb(0xFFF2D8), 0.75f);
        body.paint(main);
        body.ball({0.0f, 0.235f, 0.0f}, {0.165f, 0.215f, 0.150f}, 18, 12);
        body.paint(belly);
        body.ball({0.0f, 0.215f, 0.035f}, {0.128f, 0.175f, 0.128f}, 16, 10);
        body.paint(mix(main, kInk, 0.30f));
        for (const float side : {-1.0f, 1.0f}) {
            body.place(Mat4::translation({0.158f * side, 0.255f, -0.005f}) *
                       Mat4::rotationZ(0.16f * side));
            body.ball({}, {0.038f, 0.165f, 0.105f}, 12, 8);
        }
        body.place(Mat4::identity());
        body.paint(accent);
        for (const float side : {-1.0f, 1.0f}) {
            for (int toe = -1; toe <= 1; ++toe) {
                body.ball({0.066f * side + 0.026f * static_cast<float>(toe), 0.020f, 0.100f},
                          {0.015f, 0.020f, 0.038f}, 8, 6);
            }
        }
        head.paint(main);
        head.ball({0.0f, 0.095f, 0.0f}, {0.185f, 0.140f, 0.145f}, 18, 12);
        head.paint(belly);
        for (const float side : {-1.0f, 1.0f}) {
            head.place(Mat4::translation({0.066f * side, 0.100f, 0.106f}) *
                       Mat4::rotationY(0.32f * side));
            head.ball({}, {0.076f, 0.080f, 0.046f}, 14, 8);
            head.place(Mat4::translation({0.128f * side, 0.195f, 0.0f}) *
                       Mat4::rotationZ(-0.62f * side));
            head.paint(mix(main, kInk, 0.30f));
            head.plate({{-0.036f, 0.0f}, {0.036f, 0.0f}, {0.010f * side, 0.115f}}, 0.040f);
            head.paint(belly);
        }
        head.place(Mat4::translation({0.0f, 0.078f, 0.156f}) * Mat4::rotationX(1.95f));
        head.paint(accent);
        head.cylinder({}, 0.052f, 0.024f, 0.0f, 8);
        eyes(head, {0.071f, 0.106f, 0.152f}, 0.32f, 1.65f);
        tail.paint(mix(main, kInk, 0.30f));
        tail.box({0.0f, 0.02f, 0.0f}, {0.12f, 0.025f, 0.12f});
    }
    body_.upload(body);
    head_.upload(head);
    tail_.upload(tail);
}

void Pet::destroy() {
    body_.destroy();
    head_.destroy();
    tail_.destroy();
}

void Pet::draw(SceneRenderer& renderer, const Mat4& place, float seconds, const Finish* finish) const {
    renderer.finish(finish);
    const float breath = std::sin(seconds * 2.4f);
    const Mat4 body = place * Mat4::scaling({1.0f, 1.0f + breath * 0.008f, 1.0f});
    renderer.mesh(body_, body);
    renderer.mesh(head_, body * Mat4::translation(neck_) *
                             Mat4::rotationZ(std::sin(seconds * 0.8f) * 0.10f) *
                             Mat4::rotationX(breath * 0.02f));
    renderer.mesh(tail_, body * Mat4::translation(tailRoot_) *
                             Mat4::rotationZ(std::sin(seconds * 2.9f) * 0.09f));
    renderer.finish(nullptr);
}

}  // namespace totoyo
