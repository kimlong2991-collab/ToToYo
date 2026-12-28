#include "scenes/title_scene.h"

#include <algorithm>
#include <cmath>

#include "scenes/props.h"
#include "world/world_view.h"

namespace totoyo {
namespace {

// The cliff stands in the sea south of the island. Everything on it is placed from here.
const Vec3 kCliff{-30.0f, 31.0f, 455.0f};
const Vec3 kCrate{2.75f, -0.02f, 0.55f};

}  // namespace

void TitleScene::build() {
    const auto make = [](Mesh& mesh, const auto& build) {
        MeshBuilder builder;
        build(builder);
        mesh.upload(builder);
    };
    make(cliff_, [](MeshBuilder& b) {
        const Color stone = rgb(0x8C8A94);
        const auto at = [](float x, float y, float z, float turn = 0.0f) {
            return Mat4::translation({x, y, z}) * Mat4::rotationY(turn);
        };
        props::rock(b, at(-2.15f, -0.86f, 0.35f), {1.75f, 1.75f, 1.35f}, stone, 3);
        props::rock(b, at(-3.9f, -1.0f, 1.2f, 0.8f), {1.6f, 1.6f, 1.4f}, rgb(0x7C7B86), 5);
        props::rock(b, at(-0.4f, -1.55f, 1.6f, 0.3f), {1.3f, 1.2f, 1.0f}, rgb(0x97949C), 8);
        props::rock(b, at(2.75f, -0.98f, 0.55f), {1.45f, 1.55f, 1.25f}, stone, 12);
        props::rock(b, at(4.6f, -1.1f, 1.3f, 1.2f), {1.5f, 1.4f, 1.3f}, rgb(0x7C7B86), 15);
        props::rock(b, at(1.2f, -1.75f, 2.0f, 2.1f), {1.2f, 1.1f, 0.9f}, rgb(0x8C8A94), 21);
        const Color grass = rgb(0x6DA53A);
        const Vec3 spots[] = {{-3.35f, 0.02f, 1.25f}, {-3.0f, 0.10f, 0.9f},  {-4.1f, 0.0f, 1.3f},
                              {-1.05f, 0.06f, 0.95f}, {-0.75f, -0.84f, 2.1f}, {-0.2f, -0.80f, 1.9f},
                              {3.75f, 0.0f, 0.75f},   {3.95f, -0.18f, 1.45f}, {1.65f, 0.0f, 0.75f},
                              {1.35f, -1.05f, 2.3f},  {4.7f, -0.15f, 1.4f},  {2.1f, 0.02f, 1.35f},
                              {3.2f, 0.02f, 1.40f},   {-3.6f, 0.02f, 1.7f},  {-2.5f, 0.05f, 1.35f},
                              {-1.6f, 0.08f, 1.30f},  {-4.6f, -0.05f, 0.9f}, {2.6f, 0.0f, 1.50f},
                              {0.6f, -1.05f, 2.25f},  {4.3f, -0.1f, 0.8f}};
        int seed = 1;
        for (const Vec3 p : spots) {
            props::grassTuft(b, Mat4::translation({p.x, p.y - 0.08f, p.z}), 0.42f, grass, seed);
            props::grassTuft(b, Mat4::translation({p.x + 0.22f, p.y - 0.10f, p.z + 0.12f}), 0.30f, grass,
                             seed + 40);
            ++seed;
        }
        props::bush(b, at(-4.7f, -0.1f, 1.5f), 0.55f, 4);
        props::bush(b, at(5.0f, -0.2f, 1.0f), 0.60f, 9);
        // Blossom tree reaching in from the left.
        props::blossomTree(b, Mat4::translation({-6.0f, -0.4f, -0.4f}) * Mat4::rotationZ(-0.12f), 4.0f);
    });
    make(crate_, [](MeshBuilder& b) { props::supplyCrate(b, Mat4::identity()); });
    make(plane_, [](MeshBuilder& b) { props::plane(b); });
    make(jumperRed_, [](MeshBuilder& b) { props::paratrooper(b, rgb(0xD8483C)); });
    make(jumperGold_, [](MeshBuilder& b) { props::paratrooper(b, rgb(0x7E8A4C)); });
    make(smoke_, [](MeshBuilder& b) {
        b.paint(rgb(0xE5303C), 0.42f);
        b.ball({}, {1.0f, 1.0f, 1.0f}, 22, 16, true, [](Vec3 p) {
            return p * (1.0f + 0.13f * std::sin(p.x * 5.0f + 1.0f) * std::sin(p.y * 6.0f) * std::sin(p.z * 5.0f + 2.0f) +
                        0.06f * std::sin(p.x * 11.0f) * std::sin(p.y * 9.0f + 2.0f));
        });
    });
}

void TitleScene::destroy() {
    for (Mesh* mesh : {&cliff_, &crate_, &plane_, &jumperRed_, &jumperGold_, &smoke_}) {
        mesh->destroy();
    }
}

void TitleScene::draw(SceneRenderer& renderer, const Hero& hero, const WorldView& world, float aspect,
                      float seconds, float closeUp, std::size_t sky, GLuint skyTexture) const {
    const bool onCliff = closeUp < 0.5f;
    Camera camera;
    if (onCliff) {
        camera.eye = kCliff + Vec3{std::sin(seconds * 0.25f) * 0.06f, 1.15f + std::sin(seconds * 0.33f) * 0.03f, 5.6f};
        camera.target = kCliff + Vec3{0.0f, 0.62f, 0.0f};
        camera.verticalDegrees = 42.0f;
    } else {
        // Glides in over the beach towards the town.
        camera.eye = mix(Vec3{-40.0f, 105.0f, 330.0f}, Vec3{0.0f, 62.0f, 190.0f}, (closeUp - 0.5f) * 2.0f);
        camera.target = {25.0f, 0.0f, 20.0f};
        camera.verticalDegrees = 48.0f;
    }
    Environment environment = props::environmentFor(sky);
    environment.sunDirection = {-0.55f, 0.50f, 0.30f};
    environment.fogStart = 260.0f;
    environment.fogEnd = 1500.0f;

    renderer.begin(camera, environment, aspect, seconds);
    const Mat4 cliff = Mat4::translation(kCliff);
    const auto drawNear = [&] {
        renderer.mesh(cliff_, cliff);
        renderer.mesh(crate_, cliff * Mat4::translation(kCrate) * Mat4::rotationY(-0.35f) *
                                  Mat4::scaling({1.15f, 1.15f, 1.15f}));
        HeroPose pose;
        pose.hips = {0.0f, 0.12f, 0.0f};
        pose.hipsLean = -0.20f;
        pose.spineLean = 0.30f;
        pose.headTurn = -0.42f;
        pose.headNod = 0.05f;
        pose.breath = std::sin(seconds * 1.7f);
        pose.seconds = seconds;
        pose.pace = 0.16f + 0.08f * std::sin(seconds * 0.7f);
        pose.face = character::livingFace(seconds, 5);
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
        hero.draw(renderer, cliff * Mat4::translation({-1.95f, 0.22f, 0.45f}) * Mat4::rotationY(2.62f) *
                                Mat4::scaling({1.45f, 1.45f, 1.45f}),
                  pose);
    };
    if (onCliff) {
        renderer.shadows(kCliff, 7.5f, drawNear);
    } else {
        renderer.shadows({25.0f, 8.0f, 60.0f}, 150.0f, [&] { world.draw(renderer, camera.eye); });
    }
    renderer.startPicture();
    if (onCliff) {
        drawNear();
    }
    world.draw(renderer, camera.eye);

    const float flight = std::fmod(seconds * 2.2f, 320.0f);
    renderer.mesh(plane_, cliff * Mat4::translation({-72.0f + flight, 27.0f + flight * 0.03f, -118.0f}) *
                              Mat4::rotationY(-0.30f) * Mat4::rotationZ(0.06f));
    const Vec3 jumpers[] = {{33.0f, 13.0f, -62.0f}, {21.0f, 16.0f, -92.0f}, {-9.0f, 11.0f, -80.0f},
                            {46.0f, 20.0f, -118.0f}, {5.0f, 24.0f, -128.0f}};
    for (int i = 0; i < 5; ++i) {
        const float t = static_cast<float>(i);
        const float fall = std::fmod(seconds * 0.35f + t * 5.0f, 30.0f) - 6.0f;
        const Vec3 at = jumpers[i] + Vec3{std::sin(seconds * 0.4f + t) * 0.8f, -fall, 0.0f};
        renderer.mesh(i % 2 == 0 ? jumperRed_ : jumperGold_,
                      (onCliff ? cliff : Mat4::translation({0.0f, 48.0f, 210.0f})) * Mat4::translation(at) *
                          Mat4::rotationZ(std::sin(seconds * 0.9f + t * 2.0f) * 0.09f) *
                          Mat4::scaling({1.6f, 1.6f, 1.6f}));
    }
    // While the app loads there is no island yet.
    renderer.water(0.0f, world.ground().height != 0 ? &world.ground() : nullptr);
    renderer.sky(skyTexture);

    if (onCliff) {
        // Signal smoke: puffs that rise, grow and drift, then start again.
        constexpr int kPuffs = 34;
        for (int i = 0; i < kPuffs; ++i) {
            const float age = std::fmod(seconds * 0.085f + static_cast<float>(i) / kPuffs, 1.0f);
            const float wobble = static_cast<float>(i) * 2.4f;
            const float fade = age > 0.90f ? (1.0f - age) / 0.10f : 1.0f;
            const float size = (0.045f + 0.33f * std::pow(age, 0.85f)) * fade;
            const Vec3 at = kCrate + Vec3{0.02f + age * age * 1.35f + std::sin(wobble) * 0.22f * age,
                                          0.92f + age * 3.4f, std::cos(wobble) * 0.24f * age};
            renderer.mesh(smoke_, cliff * Mat4::translation(at) * Mat4::rotationY(wobble + seconds * 0.2f) *
                                      Mat4::rotationX(wobble * 1.7f) * Mat4::scaling({size, size, size}));
        }
    }
}

}  // namespace totoyo
