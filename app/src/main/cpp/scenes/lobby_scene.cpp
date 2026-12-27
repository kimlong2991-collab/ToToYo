#include "scenes/lobby_scene.h"

#include <cmath>

#include "scenes/props.h"

namespace totoyo {
namespace {

constexpr float kLake = -1.1f;

void ringShape(MeshBuilder& b, float inner, float outer, float y) {
    constexpr int kSides = 64;
    for (int i = 0; i < kSides; ++i) {
        const float a0 = static_cast<float>(i) / kSides * 6.2831853f;
        const float a1 = static_cast<float>(i + 1) / kSides * 6.2831853f;
        const auto at = [y](float a, float r) {
            return Vec3{std::cos(a) * r, y, -std::sin(a) * r};
        };
        b.quad(at(a0, inner), at(a0, outer), at(a1, outer), at(a1, inner));
    }
}

}  // namespace

void LobbyScene::build() {
    const auto make = [](Mesh& mesh, const auto& build) {
        MeshBuilder builder;
        build(builder);
        mesh.upload(builder);
    };
    make(plaza_, [](MeshBuilder& b) {
        // Polished tiles in two close tones with dark joints.
        constexpr float kTile = 1.6f;
        b.material(Material::kFloor);
        for (int z = -5; z < 5; ++z) {
            for (int x = -9; x < 9; ++x) {
                const float x0 = static_cast<float>(x) * kTile;
                const float z0 = static_cast<float>(z) * kTile;
                b.paint(mix(rgb(0x7C86B4), rgb(0x9AA4D0),
                            ((x + z) & 1) == 0 ? 0.15f
                                               : 0.6f + 0.4f * props::chance(x * 31 + z * 7 + 900)));
                constexpr float kGap = 0.012f;
                b.quad({x0 + kGap, 0.0f, z0 + kTile - kGap}, {x0 + kTile - kGap, 0.0f, z0 + kTile - kGap},
                       {x0 + kTile - kGap, 0.0f, z0 + kGap}, {x0 + kGap, 0.0f, z0 + kGap});
                b.paint(rgb(0x3A4270));
                b.quad({x0 - kGap, 0.0f, z0 + kTile}, {x0 + kGap, 0.0f, z0 + kTile}, {x0 + kGap, 0.0f, z0},
                       {x0 - kGap, 0.0f, z0});
                b.quad({x0, 0.0f, z0 + kGap}, {x0 + kTile, 0.0f, z0 + kGap}, {x0 + kTile, 0.0f, z0 - kGap},
                       {x0, 0.0f, z0 - kGap});
            }
        }
    });
    make(rail_, [](MeshBuilder& b) {
        // Stone edge at the lake with turned posts.
        b.material(Material::kPlain);
        b.paint(rgb(0xA9AEC4));
        b.box({0.0f, -0.55f, -8.15f}, {30.0f, 1.2f, 0.7f});
        b.paint(rgb(0xD3D6E4));
        for (int i = -15; i <= 15; ++i) {
            const float x = static_cast<float>(i);
            if (i % 5 == 0) {
                b.box({x, 0.46f, -8.15f}, {0.30f, 0.62f, 0.30f});
                b.ball({x, 0.86f, -8.15f}, {0.13f, 0.13f, 0.13f}, 12, 8);
            } else {
                b.ball({x, 0.40f, -8.15f}, {0.085f, 0.26f, 0.085f}, 10, 8);
            }
        }
        b.box({0.0f, 0.70f, -8.15f}, {30.0f, 0.10f, 0.26f});
        b.box({0.0f, 0.20f, -8.15f}, {30.0f, 0.06f, 0.24f});
    });
    make(ring_, [](MeshBuilder& b) {
        b.paintGlowing(rgb(0xFFC04A));
        ringShape(b, 1.56f, 1.62f, 0.016f);
        b.paintGlowing(rgb(0xFF7A3C));
        ringShape(b, 1.40f, 1.42f, 0.016f);
        for (int i = 0; i < 4; ++i) {
            b.place(Mat4::rotationY(static_cast<float>(i) * 1.5707963f + 0.785f) *
                    Mat4::translation({0.0f, 0.018f, 1.86f}) * Mat4::rotationX(-1.5707963f));
            b.paintGlowing(rgb(0xFFC04A));
            b.plate({{-0.14f, 0.0f}, {0.14f, 0.0f}, {0.0f, 0.13f}}, 0.004f);
        }
    });
    make(garden_, [](MeshBuilder& b) {
        const auto planter = [&](float x, float z) {
            b.place(Mat4::translation({x, 0.0f, z}));
            b.material(Material::kPlain);
            b.paint(rgb(0xC4C8DA));
            b.box({0.0f, 0.17f, 0.0f}, {1.42f, 0.34f, 1.42f});
            b.paint(rgb(0xDDE0EC));
            b.box({0.0f, 0.37f, 0.0f}, {1.56f, 0.08f, 1.56f});
            b.material(Material::kGround);
            b.paint(rgb(0x4E8A35));
            b.box({0.0f, 0.41f, 0.0f}, {1.36f, 0.06f, 1.36f});
            for (int i = 0; i < 9; ++i) {
                props::grassTuft(b,
                                 Mat4::translation({x + (props::chance(i * 3) - 0.5f) * 1.1f, 0.42f,
                                                    z + (props::chance(i * 5) - 0.5f) * 1.1f}),
                                 0.30f, rgb(0x6DA53A), i + 40);
            }
        };
        planter(-3.9f, -4.4f);
        planter(4.6f, -4.0f);
        planter(-6.9f, -3.2f);
        planter(7.9f, -3.4f);
        props::palm(b, Mat4::translation({-3.9f, 0.4f, -4.4f}), 2.7f, 0.35f);
        props::palm(b, Mat4::translation({-7.1f, 0.4f, -3.3f}), 3.1f, -0.4f);
        props::blossomTree(b, Mat4::translation({4.6f, 0.4f, -4.0f}), 2.4f);
        props::palm(b, Mat4::translation({7.9f, 0.4f, -3.4f}), 3.0f, 0.5f);
        props::supplyCrate(b, Mat4::translation({-2.95f, 0.0f, -2.5f}) * Mat4::rotationY(0.4f) *
                                  Mat4::scaling({1.0f, 1.0f, 1.0f}));
        props::supplyCrate(b, Mat4::translation({-3.05f, 0.74f, -2.6f}) * Mat4::rotationY(0.15f) *
                                  Mat4::scaling({0.62f, 0.62f, 0.62f}));
        // Lamps along the water.
        for (const float x : {-2.0f, 2.6f, -9.5f, 10.0f}) {
            b.place(Mat4::translation({x, 0.0f, -7.3f}));
            b.material(Material::kMetal);
            b.paint(rgb(0x2C3150));
            b.cylinder({}, 1.7f, 0.05f, 0.035f, 8);
            b.box({0.0f, 2.02f, 0.0f}, {0.34f, 0.06f, 0.34f}, 0.3f, 0.3f);
            b.paintGlowing(rgb(0xFFE6A0));
            b.box({0.0f, 1.84f, 0.0f}, {0.20f, 0.28f, 0.20f}, 1.2f, 1.2f);
        }
    });
    make(farShore_, [](MeshBuilder& b) {
        const auto mound = [&](Vec3 at, Vec3 size, Color color, int seed) {
            props::rock(b, Mat4::translation(at), size, color, seed);
        };
        b.material(Material::kGround);
        mound({16.0f, kLake - 5.0f, -106.0f}, {76.0f, 7.0f, 46.0f}, rgb(0x5A9A3C), 4);
        props::temple(b, Mat4::translation({19.0f, kLake + 2.6f, -118.0f}) * Mat4::rotationY(-0.10f) *
                             Mat4::scaling({0.92f, 0.92f, 0.92f}));
        for (int i = 0; i < 52; ++i) {
            const float x = -40.0f + 110.0f * props::chance(i * 3 + 5);
            const float z = -63.0f - 9.0f * props::chance(i * 7 + 1);
            if (std::fabs(x - 11.0f) < 5.0f) {
                continue;  // keeps the temple stairs free
            }
            const Mat4 at = Mat4::translation({x, kLake + 0.6f, z});
            if (i % 4 == 0) {
                props::palm(b, at, 6.5f + 3.0f * props::chance(i), 1.2f * props::chance(i * 9) - 0.6f);
            } else {
                props::roundTree(b, at, 5.0f + 2.5f * props::chance(i * 11),
                                 mix(rgb(0x4C8A32), rgb(0x9CC044), props::chance(i * 13)), i);
            }
        }
        mound({-46.0f, kLake - 3.0f, -80.0f}, {34.0f, 9.0f, 22.0f}, rgb(0x5A9A3C), 7);
        // Hazy hills on the horizon need no surface detail.
        b.material(Material::kPlain);
        for (int i = 0; i < 9; ++i) {
            const float t = static_cast<float>(i);
            mound({-230.0f + t * 60.0f, kLake - 8.0f, -260.0f - 30.0f * props::chance(i * 17)},
                  {52.0f, 34.0f + 26.0f * props::chance(i * 19), 30.0f}, rgb(0x5F7F7A), i + 30);
        }
    });
    make(airship_, [](MeshBuilder& b) { props::airship(b); });
}

void LobbyScene::destroy() {
    for (Mesh* mesh : {&plaza_, &rail_, &ring_, &garden_, &farShore_, &airship_}) {
        mesh->destroy();
    }
}

void LobbyScene::draw(SceneRenderer& renderer, const Hero& hero, const Pet& pet, float aspect,
                      float seconds, float shift, float turn, std::size_t sky,
                      GLuint skyTexture, const GearModels* gear, std::size_t packDesign,
                      int packLevel) const {
    Camera camera;
    camera.eye = {0.0f, 1.12f, 5.1f};
    camera.target = {0.0f, 1.04f, 0.0f};
    camera.verticalDegrees = 32.0f;
    camera.shiftX = shift;

    Environment environment = props::environmentFor(sky);
    environment.fogStart = 70.0f;
    environment.fogEnd = 520.0f;
    renderer.begin(camera, environment, aspect, seconds);

    HeroPose pose;
    pose.breath = std::sin(seconds * 1.7f);
    pose.hips.y = 0.925f + pose.breath * 0.003f;
    pose.spineTurn = 0.05f;
    pose.headTurn = std::sin(seconds * 0.5f) * 0.14f;
    pose.headNod = 0.03f;
    pose.legOut[0] = 0.15f;
    pose.legOut[1] = 0.17f;
    pose.legSwing[0] = 0.10f;
    pose.knee[0] = 0.10f;
    pose.legSwing[1] = -0.05f;
    pose.knee[1] = 0.05f;
    pose.armOut[0] = 0.24f + pose.breath * 0.01f;
    pose.armSwing[0] = -0.05f;
    pose.elbow[0] = 0.38f;
    pose.armOut[1] = 0.40f + pose.breath * 0.01f;
    pose.armSwing[1] = 0.12f;
    pose.elbow[1] = 0.42f;
    pose.pack = gear != nullptr ? packLevel : 0;
    pose.packDesign = packDesign;
    const auto drawNear = [&] {
        hero.draw(renderer, Mat4::rotationY(turn), pose, gear);
        pet.draw(renderer, Mat4::translation({0.86f, 0.0f, 0.42f}) * Mat4::rotationY(-0.28f), seconds);
        renderer.mesh(garden_, Mat4::identity());
        renderer.mesh(rail_, Mat4::identity());
    };
    const float flight = std::fmod(seconds * 0.9f + 60.0f, 220.0f);
    const auto drawFar = [&] {
        renderer.mesh(farShore_, Mat4::identity());
        renderer.mesh(airship_, Mat4::translation({-100.0f + flight, 29.0f + std::sin(seconds * 0.4f) * 0.8f, -120.0f}) *
                                    Mat4::rotationY(-0.12f));
    };
    renderer.shadows({0.0f, 0.5f, -1.5f}, 8.5f, drawNear);
    renderer.startPicture();
    if (renderer.quality() > 0) {
        // The polished floor shows everything upside down, then the floor itself lies over it.
        renderer.mirror(true);
        drawNear();
        drawFar();
        renderer.mirror(false);
        renderer.clearMesh(plaza_, Mat4::identity(), 0.72f);
    } else {
        renderer.mesh(plaza_, Mat4::identity());
    }
    renderer.mesh(ring_, Mat4::rotationY(seconds * 0.25f));
    renderer.groundShadow({0.0f, 0.012f, 0.05f}, 0.50f);
    renderer.groundShadow({0.86f, 0.012f, 0.40f}, 0.40f);
    drawNear();
    drawFar();
    renderer.water(kLake);
    renderer.sky(skyTexture);
}

}  // namespace totoyo
