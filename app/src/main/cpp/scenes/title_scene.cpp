#include "scenes/title_scene.h"

#include <cmath>

#include "scenes/props.h"

namespace totoyo {
namespace {

constexpr float kSea = -26.0f;
const Vec3 kCrate{2.75f, -0.02f, 0.55f};

}  // namespace

void TitleScene::build() {
    const auto make = [](Mesh& mesh, const auto& build) {
        MeshBuilder builder;
        build(builder);
        mesh.upload(builder);
    };
    make(cliff_, [](MeshBuilder& b) {
        const Color stone = rgb(0x8F8AA8);
        const auto at = [](float x, float y, float z, float turn = 0.0f) {
            return Mat4::translation({x, y, z}) * Mat4::rotationY(turn);
        };
        props::rock(b, at(-2.15f, -0.86f, 0.35f), {1.75f, 1.75f, 1.35f}, stone, 3);
        props::rock(b, at(-3.9f, -1.0f, 1.2f, 0.8f), {1.6f, 1.6f, 1.4f}, rgb(0x7E799A), 5);
        props::rock(b, at(-0.4f, -1.55f, 1.6f, 0.3f), {1.3f, 1.2f, 1.0f}, rgb(0x9C97B4), 8);
        props::rock(b, at(2.75f, -0.98f, 0.55f), {1.45f, 1.55f, 1.25f}, stone, 12);
        props::rock(b, at(4.6f, -1.1f, 1.3f, 1.2f), {1.5f, 1.4f, 1.3f}, rgb(0x7E799A), 15);
        props::rock(b, at(1.2f, -1.75f, 2.0f, 2.1f), {1.2f, 1.1f, 0.9f}, rgb(0x8F8AA8), 21);
        const Color grass = rgb(0x5DBB4B);
        const Vec3 tufts[] = {{-3.35f, 0.02f, 1.25f}, {-3.0f, 0.10f, 0.9f}, {-4.1f, 0.0f, 1.3f},
                              {-1.05f, 0.06f, 0.95f}, {-0.75f, -0.84f, 2.1f}, {-0.2f, -0.80f, 1.9f},
                              {3.75f, 0.0f, 0.75f},  {3.95f, -0.18f, 1.45f}, {1.65f, 0.0f, 0.75f},
                              {1.35f, -1.05f, 2.3f}, {4.7f, -0.15f, 1.4f},  {2.1f, 0.02f, 1.35f},
                              {3.2f, 0.02f, 1.40f},  {-3.6f, 0.02f, 1.7f}};
        int seed = 1;
        for (const Vec3 p : tufts) {
            props::grassTuft(b, Mat4::translation({p.x, p.y - 0.05f, p.z}), 0.40f, grass, seed++);
        }
        // Blossom branch reaching in from the top left.
        props::blossomTree(b, Mat4::translation({-6.0f, -0.4f, -0.4f}) * Mat4::rotationZ(-0.12f),
                           4.0f);
    });
    make(island_, [](MeshBuilder& b) {
        props::island(b, Mat4::translation({14.0f, kSea, -150.0f}), 74.0f, 4);
        props::island(b, Mat4::translation({-95.0f, kSea, -230.0f}), 42.0f, 9);
        props::island(b, Mat4::translation({160.0f, kSea, -300.0f}), 60.0f, 13);
    });
    make(crate_, [](MeshBuilder& b) { props::supplyCrate(b, Mat4::identity()); });
    make(plane_, [](MeshBuilder& b) { props::plane(b); });
    make(jumperRed_, [](MeshBuilder& b) { props::paratrooper(b, rgb(0xE8483C)); });
    make(jumperGold_, [](MeshBuilder& b) { props::paratrooper(b, rgb(0xFFB91E)); });
    make(smoke_, [](MeshBuilder& b) {
        b.paint(rgb(0xF5404A), 0.35f);
        b.ball({}, {1.0f, 1.0f, 1.0f}, 14, 10);
    });
}

void TitleScene::destroy() {
    for (Mesh* mesh : {&cliff_, &island_, &crate_, &plane_, &jumperRed_, &jumperGold_, &smoke_}) {
        mesh->destroy();
    }
}

void TitleScene::draw(SceneRenderer& renderer, const Hero& hero, float aspect, float seconds,
                      float closeUp, std::size_t sky, GLuint skyTexture) const {
    Camera camera;
    camera.eye = mix(Vec3{0.0f, 1.15f, 5.6f}, Vec3{1.2f, 7.0f, -30.0f}, closeUp);
    camera.eye = camera.eye + Vec3{std::sin(seconds * 0.25f) * 0.06f,
                                   std::sin(seconds * 0.33f) * 0.03f, 0.0f};
    camera.target = mix(Vec3{0.0f, 0.62f, 0.0f}, Vec3{12.0f, -12.0f, -110.0f}, closeUp);
    camera.verticalDegrees = 42.0f;
    Environment environment = props::environmentFor(sky);
    environment.sunDirection = {-0.55f, 0.62f, 0.42f};

    renderer.begin(camera, environment, aspect, seconds);
    renderer.mesh(island_, Mat4::identity());
    if (closeUp < 0.5f) {
        renderer.mesh(cliff_, Mat4::identity(), 0.008f);
        renderer.mesh(crate_, Mat4::translation(kCrate) * Mat4::rotationY(-0.35f) *
                                  Mat4::scaling({1.15f, 1.15f, 1.15f}),
                      0.008f);

        HeroPose pose;
        pose.hips = {0.0f, 0.12f, 0.0f};
        pose.hipsLean = -0.20f;
        pose.spineLean = 0.30f;
        pose.headTurn = -0.42f;
        pose.headNod = 0.05f;
        pose.breath = std::sin(seconds * 1.7f);
        pose.legSwing[0] = 1.02f;
        pose.knee[0] = 0.75f;
        pose.legOut[0] = 0.22f;
        pose.legSwing[1] = 1.98f;
        pose.knee[1] = 1.92f;
        pose.legOut[1] = 0.10f;
        pose.armSwing[1] = 1.02f;
        pose.armOut[1] = 0.10f;
        pose.elbow[1] = 0.55f;
        pose.armSwing[0] = -0.62f;
        pose.armOut[0] = 0.42f;
        pose.elbow[0] = 0.10f;
        pose.bladeInHand = false;
        renderer.groundShadow({-1.95f, 0.23f, 0.45f}, 0.85f);
        hero.draw(renderer, Mat4::translation({-1.95f, 0.22f, 0.45f}) * Mat4::rotationY(2.62f) *
                                Mat4::scaling({1.45f, 1.45f, 1.45f}),
                  pose);
    }

    const float flight = std::fmod(seconds * 1.6f, 260.0f);
    renderer.mesh(plane_, Mat4::translation({-52.0f + flight, 27.0f + flight * 0.03f, -118.0f}) *
                              Mat4::rotationY(-0.30f) * Mat4::rotationZ(0.06f),
                  0.05f);
    const Vec3 jumpers[] = {{33.0f, 13.0f, -62.0f}, {21.0f, 16.0f, -92.0f}, {-9.0f, 11.0f, -80.0f},
                            {46.0f, 20.0f, -118.0f}, {5.0f, 24.0f, -128.0f}};
    for (int i = 0; i < 5; ++i) {
        const float t = static_cast<float>(i);
        const float fall = std::fmod(seconds * 0.35f + t * 5.0f, 30.0f) - 6.0f;
        const Vec3 at = jumpers[i] + Vec3{std::sin(seconds * 0.4f + t) * 0.8f, -fall, 0.0f};
        renderer.mesh(i % 2 == 0 ? jumperRed_ : jumperGold_,
                      Mat4::translation(at) *
                          Mat4::rotationZ(std::sin(seconds * 0.9f + t * 2.0f) * 0.09f) *
                          Mat4::scaling({1.6f, 1.6f, 1.6f}),
                      0.02f);
    }
    renderer.water(kSea);
    renderer.sky(skyTexture);

    if (closeUp < 0.5f) {
        // Signal smoke: round puffs that rise, grow and drift, then start again.
        constexpr int kPuffs = 24;
        for (int i = 0; i < kPuffs; ++i) {
            const float age =
                std::fmod(seconds * 0.10f + static_cast<float>(i) / kPuffs, 1.0f);
            const float wobble = static_cast<float>(i) * 2.4f;
            const float fade = age > 0.88f ? (1.0f - age) / 0.12f : 1.0f;
            const float size = (0.05f + 0.27f * std::pow(age, 0.8f)) * fade;
            const Vec3 at = kCrate + Vec3{0.02f + age * age * 1.25f + std::sin(wobble) * 0.24f * age,
                                          0.95f + age * 3.3f,
                                          std::cos(wobble) * 0.24f * age};
            renderer.mesh(smoke_, Mat4::translation(at) * Mat4::rotationY(wobble) *
                                      Mat4::scaling({size, size * 0.92f, size}));
        }
    }
}

}  // namespace totoyo
