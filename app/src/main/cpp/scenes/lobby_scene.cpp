#include "scenes/lobby_scene.h"

#include <algorithm>
#include <cmath>

#include "scenes/dances.h"
#include "scenes/hero_motion.h"
#include "scenes/props.h"

namespace totoyo {
namespace {

constexpr float kLake = -1.1f;

Camera cameraOf(const LobbyScene::View& view) {
    Camera camera;
    camera.eye = {0.0f, view.high + 0.08f, view.far};
    camera.target = {0.0f, view.high, 0.0f};
    camera.verticalDegrees = 32.0f;
    camera.shiftX = view.shift;
    return camera;
}

// Stands and breathes. Everybody at an own time.
HeroPose standing(float seconds, int seed) {
    HeroPose pose;
    pose.breath = std::sin(seconds * 1.7f);
    pose.seconds = seconds;
    pose.face = character::livingFace(seconds, seed);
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
    return pose;
}

// The thrown weapon alone, large and floating, with its finish and ornament.
void drawThrown(SceneRenderer& renderer, const GearModels& gear, const Skins* skins, int id, float turn, float seconds) {
    const Finish* finish = skins != nullptr ? skins->guns[static_cast<std::size_t>(id)] : nullptr;
    const bool knife = gunOf(id).shot == Shot::kKnife;
    const Mat4 place = Mat4::translation({0.0f, 1.08f + 0.03f * std::sin(seconds * 1.7f), 0.0f}) *
                       Mat4::rotationY((knife ? -1.2f : -0.5f) + turn) * Mat4::rotationX(knife ? 0.15f : 0.2f) *
                       Mat4::scaling({3.0f, 3.0f, 3.0f}) * Mat4::translation({0.0f, 0.0f, knife ? -0.03f : 0.0f});
    renderer.finish(GearModels::paintOf(id, finish));
    renderer.mesh(gear.gun(id, finish), place);
    renderer.finish(nullptr);
    GearModels::dragon(renderer, id, finish, place, 0.0f);
    renderer.finishSparks(finish, LiveEffects::Around::kGun, place, gunOf(id).muzzle, 0.0f, 1.0f);
    if (skins != nullptr && skins->charm > 0) {
        renderer.mesh(gear.charm(skins->charm), Mat4::translation(place.transformPoint({-0.030f, -0.005f, 0.05f})) *
                                                    Mat4::rotationZ(std::sin(seconds * 2.6f) * 0.16f) * Mat4::scaling({2.0f, 2.0f, 2.0f}));
    }
}

// The drop style alone: a meteor falls, lands in a shower of stars, and comes again.
void drawDrop(SceneRenderer& renderer, Vec3 color, float seconds) {
    constexpr float kFall = 2.2f;
    constexpr float kAll = 3.4f;
    const float now = std::fmod(seconds, kAll);
    const Vec3 from{1.3f, 2.7f, -1.2f};
    const Vec3 to{0.0f, 0.25f, 0.0f};
    const Vec3 back = normalize(from - to);
    const Vec3 side = normalize(cross(back, {0.31f, 0.2f, 0.93f}), {1.0f, 0.0f, 0.0f});
    const Vec3 other = cross(side, back);
    const Vec3 white{1.0f, 0.97f, 0.90f};
    if (now < kFall) {
        const float way = now / kFall;
        const Vec3 at = mix(from, to, way * way * 0.5f + way * 0.5f);
        const float shown = std::min(1.0f, now * 5.0f);
        for (int i = 0; i < 20; ++i) {
            const float life = seconds * 1.9f + static_cast<float>(i) / 20.0f;
            const float t = life - std::floor(life);
            const float own = props::chance(i * 13 + static_cast<int>(std::floor(life)) % 613);
            const float a = own * 6.2831853f + t * 1.5f;
            Cloud c;
            c.at = at + back * (0.08f + 1.3f * t * t + 0.2f * t) + (side * std::sin(a) + other * std::cos(a)) * (0.02f + 0.12f * t * t);
            c.size = (0.20f - 0.03f * t + 0.08f * t * t) * (0.8f + 0.4f * own);
            c.heat = 1.0f - 0.75f * t;
            c.cover = std::min(1.0f, t * 9.0f) * (1.0f - t) * 0.90f * shown;
            c.seed = own * 5.0f + static_cast<float>(i) * 0.21f;
            c.color = color;
            c.energy = 1.0f;
            c.tail = back * (0.2f + 0.45f * t);
            c.flow = 3.4f;
            renderer.cloud(c);
        }
        const float turn = renderer.turnOf(back * -1.0f);
        for (int i = 0; i < 30; ++i) {
            const float life = seconds * (1.1f + 0.6f * props::chance(i)) + props::chance(i + 70);
            const float t = life - std::floor(life);
            const float a = static_cast<float>(i) * 2.399963f + std::floor(life);
            const float r = 0.06f + (0.1f + 0.35f * props::chance(i + 140)) * t;
            Spark s;
            s.at = at + back * (0.1f + 2.0f * t) + (side * std::sin(a) + other * std::cos(a)) * r;
            s.color = mix(white, color, std::min(1.0f, t * 2.5f));
            s.shape = static_cast<float>(i % 3 == 0 ? Spark::Shape::kStar : Spark::Shape::kStreak);
            s.size = (i % 3 == 0 ? 0.08f : 0.18f - 0.09f * t) * (0.6f + 0.6f * props::chance(i + 210));
            s.light = (1.0f - t) * std::min(1.0f, t * 12.0f) * shown;
            s.turn = i % 3 == 0 ? seconds * 2.6f + static_cast<float>(i) : turn;
            renderer.spark(s);
        }
        return;
    }
    const float t = (now - kFall) / (kAll - kFall);
    const float out = 1.0f - (1.0f - t) * (1.0f - t);
    for (int i = 0; i < 44; ++i) {
        const float a = props::chance(i + 11) * 6.2831853f;
        const float far = (0.4f + 1.2f * props::chance(i + 31)) * out;
        const float high = (0.3f + 1.3f * props::chance(i + 57)) * out - 0.9f * t * t;
        Spark s;
        s.at = to + Vec3{std::cos(a) * far, std::max(-0.2f, high), std::sin(a) * far};
        s.color = mix(white, color, std::min(1.0f, 0.25f + t * 2.0f));
        s.shape = static_cast<float>(Spark::Shape::kStar);
        s.size = 0.06f + 0.09f * props::chance(i + 83);
        s.light = 1.0f - t * t;
        s.turn = seconds * 2.6f + static_cast<float>(i);
        renderer.spark(s);
    }
    for (int i = 0; i < 13; ++i) {
        const float a = (static_cast<float>(i) + 0.6f * props::chance(i + 5)) / 13.0f * 6.2831853f;
        const float r = 1.5f * out;
        Cloud c;
        c.at = {std::sin(a) * r, 0.10f + 0.15f * t, std::cos(a) * r};
        c.size = (0.15f + 0.20f * t) * (0.8f + 0.5f * props::chance(i + 40));
        c.heat = 0.75f * (1.0f - t);
        c.cover = 0.60f * (1.0f - t);
        c.seed = static_cast<float>(i) * 0.29f + t * 0.2f;
        c.color = color;
        c.energy = 1.0f;
        c.tail = Vec3{std::sin(a), 0.0f, std::cos(a)} * -0.25f;
        renderer.cloud(c);
    }
}

}  // namespace

// Right, left, and behind on the right. A step back, so that the own hero stays in front.
Vec3 LobbyScene::friendPlace(std::size_t i) {
    constexpr Vec3 kPlaces[] = {{1.06f, 0.0f, -0.70f}, {-1.10f, 0.0f, -0.70f}, {1.86f, 0.0f, -1.45f}};
    return kPlaces[std::min<std::size_t>(i, 2)];
}

Point2 LobbyScene::onScreen(const View& view, Vec3 at) {
    const Camera camera = cameraOf(view);
    const Vec3 forward = normalize(camera.target - camera.eye);
    const Vec3 up{0.0f, -forward.z, forward.y};
    const Vec3 to = at - camera.eye;
    const float size = 0.5f / (std::max(0.1f, dot(to, forward)) * std::tan(camera.verticalDegrees * 0.5f * 0.017453293f));
    return {to.x * size, 0.5f - dot(to, up) * size};
}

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
                b.paint(mix(rgb(0x8E8A84), rgb(0xB4AEA4),
                            ((x + z) & 1) == 0 ? 0.15f
                                               : 0.6f + 0.4f * props::chance(x * 31 + z * 7 + 900)));
                constexpr float kGap = 0.012f;
                b.quad({x0 + kGap, 0.0f, z0 + kTile - kGap}, {x0 + kTile - kGap, 0.0f, z0 + kTile - kGap},
                       {x0 + kTile - kGap, 0.0f, z0 + kGap}, {x0 + kGap, 0.0f, z0 + kGap});
                b.paint(rgb(0x4A4640));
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
        b.paint(rgb(0x9C988E));
        b.box({0.0f, -0.55f, -8.15f}, {30.0f, 1.2f, 0.7f});
        b.paint(rgb(0xBEB8AC));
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
    make(garden_, [](MeshBuilder& b) {
        const auto planter = [&](float x, float z) {
            b.place(Mat4::translation({x, 0.0f, z}));
            b.material(Material::kPlain);
            b.paint(rgb(0xA8A296));
            b.box({0.0f, 0.17f, 0.0f}, {1.42f, 0.34f, 1.42f});
            b.paint(rgb(0xC2BCB0));
            b.box({0.0f, 0.37f, 0.0f}, {1.56f, 0.08f, 1.56f});
            b.material(Material::kGround);
            b.paint(rgb(0x54683A));
            b.box({0.0f, 0.41f, 0.0f}, {1.36f, 0.06f, 1.36f});
            for (int i = 0; i < 9; ++i) {
                props::grassTuft(b,
                                 Mat4::translation({x + (props::chance(i * 3) - 0.5f) * 1.1f, 0.42f,
                                                    z + (props::chance(i * 5) - 0.5f) * 1.1f}),
                                 0.30f, rgb(0x6E7E42), i + 40);
            }
        };
        planter(-3.9f, -4.4f);
        planter(4.6f, -4.0f);
        planter(-6.9f, -3.2f);
        planter(7.9f, -3.4f);
        props::palm(b, Mat4::translation({-3.9f, 0.4f, -4.4f}), 2.7f, 0.35f);
        props::palm(b, Mat4::translation({-7.1f, 0.4f, -3.3f}), 3.1f, -0.4f);
        props::flowerTree(b, Mat4::translation({4.6f, 0.4f, -4.0f}), 3.4f, rgb(0xFF9EC8), 5);
        for (int i = 0; i < 4; ++i) {
            props::tulips(b, Mat4::translation({-6.9f + 14.8f * static_cast<float>(i / 2) + (i % 2 == 0 ? -0.3f : 0.3f), 0.42f, -2.95f}), 0.75f, i * 3 + 1);
        }
        props::palm(b, Mat4::translation({7.9f, 0.4f, -3.4f}), 3.0f, 0.5f);
        props::supplyCrate(b, Mat4::translation({-2.95f, 0.0f, -2.5f}) * Mat4::rotationY(0.4f) *
                                  Mat4::scaling({1.0f, 1.0f, 1.0f}));
        props::supplyCrate(b, Mat4::translation({-3.05f, 0.74f, -2.6f}) * Mat4::rotationY(0.15f) *
                                  Mat4::scaling({0.62f, 0.62f, 0.62f}));
        // Lamps along the water.
        for (const float x : {-2.0f, 2.6f, -9.5f, 10.0f}) {
            b.place(Mat4::translation({x, 0.0f, -7.3f}));
            b.material(Material::kMetal);
            b.paint(rgb(0x26241F));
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
        mound({16.0f, kLake - 5.0f, -106.0f}, {76.0f, 7.0f, 46.0f}, rgb(0x5C6E40), 4);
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
            } else if (i % 4 == 2) {
                props::flowerTree(b, at, 7.5f + 2.5f * props::chance(i * 11), i % 8 == 2 ? rgb(0xA890F6) : rgb(0xFF9EC8), i);
            } else {
                props::roundTree(b, at, 5.0f + 2.5f * props::chance(i * 11),
                                 mix(rgb(0x46602E), rgb(0x7E8A46), props::chance(i * 13)), i);
            }
        }
        // Lotus on the water behind the rail.
        for (int i = 0; i < 46; ++i) {
            const float z = -11.0f - 34.0f * std::pow(props::chance(i * 23 + 3), 1.3f);
            const float x = (props::chance(i * 29 + 7) - 0.5f) * (18.0f - z * 1.1f);
            props::lotus(b, Mat4::translation({x, kLake, z}), 1.0f + 0.7f * props::chance(i * 31), i + 11);
        }
        mound({-46.0f, kLake - 3.0f, -80.0f}, {34.0f, 9.0f, 22.0f}, rgb(0x5C6E40), 7);
        // Hazy hills on the horizon need no surface detail.
        b.material(Material::kPlain);
        for (int i = 0; i < 9; ++i) {
            const float t = static_cast<float>(i);
            mound({-230.0f + t * 60.0f, kLake - 8.0f, -260.0f - 30.0f * props::chance(i * 17)},
                  {52.0f, 34.0f + 26.0f * props::chance(i * 19), 30.0f}, rgb(0x5F7F7A), i + 30);
        }
    });
    ship_.build();
}

void LobbyScene::destroy() {
    for (Mesh* mesh : {&plaza_, &rail_, &garden_, &farShore_}) {
        mesh->destroy();
    }
    ship_.destroy();
}

void LobbyScene::draw(SceneRenderer& renderer, const Hero& hero, float aspect, float seconds, const View& view) const {
    Environment environment = props::environmentFor(view.sky);
    environment.fogStart = 70.0f;
    environment.fogEnd = 520.0f;
    if (view.plate != 0) {
        environment.fogStart = 260.0f;
        environment.fogEnd = 2600.0f;
    }
    if (view.plate != 0) {
        // The same light as in the picture.
        struct Light {
            Vec3 sun, light, shadow;
        };
        constexpr Light kLights[] = {{{-0.80f, 0.52f, 0.62f}, {1.18f, 1.02f, 0.82f}, {0.50f, 0.50f, 0.62f}},
                                     {{-0.52f, 0.72f, 0.56f}, {1.12f, 1.06f, 0.98f}, {0.50f, 0.55f, 0.68f}},
                                     {{-0.86f, 0.42f, 0.34f}, {1.24f, 0.88f, 0.62f}, {0.56f, 0.44f, 0.52f}},
                                     {{-0.62f, 0.60f, 0.56f}, {0.86f, 0.90f, 1.10f}, {0.42f, 0.42f, 0.62f}}};
        const Light& own = kLights[std::min<std::size_t>(view.sky, 3)];
        environment.sunDirection = own.sun;
        environment.light = own.light;
        environment.shadow = own.shadow;
    }
    if (view.stage > 0.0f) {
        const auto dim = [&](Vec3* value, Vec3 to) { *value = mix(*value, to, view.stage); };
        dim(&environment.skyTop, {0.035f, 0.030f, 0.130f});
        dim(&environment.skyLow, {0.230f, 0.150f, 0.480f});
        dim(&environment.cloud, {0.400f, 0.280f, 0.720f});
        dim(&environment.light, {0.940f, 0.880f, 1.000f});
        dim(&environment.shadow, {0.300f, 0.270f, 0.520f});
        dim(&environment.waterDeep, {0.040f, 0.050f, 0.200f});
        dim(&environment.waterShine, {0.450f, 0.350f, 0.950f});
        // The haze swallows the shore, so the hero stands out.
        environment.fogStart += (4.0f - environment.fogStart) * view.stage;
        environment.fogEnd += (34.0f - environment.fogEnd) * view.stage;
    }
    renderer.begin(cameraOf(view), environment, aspect, seconds);

    HeroPose pose = standing(seconds, 3);
    pose.magic = 0.55f + 0.45f * view.stage;
    pose.pace = 0.25f * view.flash;
    pose.pack = view.gear != nullptr && view.showPack ? 3 : 0;
    pose.packDesign = view.pack;
    if (view.slash > 0.0f) {
        // Up, down across the body, and back to rest.
        const auto part = [&](float from, float to) {
            const float t = std::clamp((view.slash - from) / (to - from), 0.0f, 1.0f);
            return t * t * (3.0f - 2.0f * t);
        };
        const float up = part(0.0f, 0.30f);
        const float down = part(0.34f, 0.52f);
        const float home = 1.0f - part(0.72f, 1.0f);
        const auto set = [&](float* value, float to) { *value += (to - *value) * up * home; };
        set(&pose.armSwing[1], 2.60f - 2.15f * down);
        set(&pose.elbow[1], 1.05f - 0.85f * down);
        set(&pose.armOut[1], 0.30f - 0.50f * down);
        set(&pose.armSwing[0], 0.55f - 1.0f * down);
        set(&pose.spineTurn, -0.55f + 1.15f * down);
        set(&pose.spineLean, -0.08f + 0.36f * down);
        set(&pose.legSwing[0], 0.10f + 0.40f * down);
        set(&pose.knee[0], 0.15f + 0.45f * down);
        set(&pose.legSwing[1], -0.05f - 0.30f * down);
        pose.hips.y -= 0.065f * down * home;
        pose.face.brow = -0.8f * up * home;
        pose.action = character::Action::kAttack;  // a hero with a staff strikes with it
        pose.since = view.slash * 0.30f;
        pose.pace += 0.5f * down * home;
    }
    const auto holds = [](HeroPose& who, int id) {
        if (id <= 0) {
            return;
        }
        // Shows the weapon: held in front of the body, or in the right hand.
        const Gun& gun = gunOf(id);
        who.gun = id;
        who.bladeInHand = false;
        if (gun.slot == Slot::kMelee) {
            who.melee = id;
            who.armSwing[1] = 0.75f;
            who.elbow[1] = 0.95f;
        } else {
            who.held = isLarge(gun.slot) ? HeroPose::Held::kRifle : HeroPose::Held::kPistol;
        }
    };
    holds(pose, view.gun);
    float dancing = 0.0f;
    if (view.dance >= 0) {
        dancing = std::min(1.0f, view.danced * 3.0f);
        const float magic = pose.magic;
        HeroPose dance = mixPoses(pose, dancePose(static_cast<std::size_t>(view.dance), view.danced), dancing);
        dance.spin = std::remainder(dance.spin, 6.2831853f);
        dance.breath = pose.breath;
        dance.seconds = pose.seconds;
        dance.face = pose.face;
        dance.face.smile += 0.5f;
        dance.magic = magic;
        dance.pace = 0.35f;
        dance.packDesign = pose.packDesign;
        dance.bladeInHand = false;
        dance.dancing = true;
        pose = dance;
    }
    // The vehicle stands behind, or alone in the middle.
    const bool alone = view.only != Only::kHero;
    const Mat4 ridePlace = Mat4::translation(view.only == Only::kRide ? Vec3{} : Vec3{-3.05f, 0.0f, -2.60f}) * Mat4::rotationY(0.80f + view.rideTurn);
    std::array<HeroPose, 3> others;
    for (std::size_t i = 0; i < others.size(); ++i) {
        others[i] = standing(seconds + 4.7f * static_cast<float>(i + 1), 11 + static_cast<int>(i) * 5);
        others[i].magic = 0.35f;
        holds(others[i], view.friends[i].gun);
    }
    const auto drawNear = [&] {
        if (!alone) {
            hero.draw(renderer, Mat4::rotationY(view.turn), pose, view.gear, view.skins);
        } else if (view.only == Only::kThrow && view.gear != nullptr) {
            drawThrown(renderer, *view.gear, view.skins, view.gun, view.turn, seconds);
        } else if (view.only == Only::kBlade) {
            // Leans a little and floats. The middle of the blade is what it turns around.
            const Mat4 place = Mat4::translation({0.0f, 1.08f + 0.03f * std::sin(seconds * 1.7f), 0.0f}) * Mat4::rotationY(view.turn) *
                               Mat4::rotationZ(-0.60f) * Mat4::translation({0.0f, -0.44f, 0.0f});
            hero.drawBlade(renderer, place, view.skins != nullptr ? view.skins->blade : nullptr);
        }
        for (std::size_t i = 0; i < others.size(); ++i) {
            if (view.friends[i].hero != nullptr) {
                const Vec3 at = friendPlace(i);
                view.friends[i].hero->draw(renderer, Mat4::translation(at) * Mat4::rotationY(-0.16f * at.x), others[i], view.gear, view.friends[i].skins, true);
            }
        }
        if (view.vehicles != nullptr && view.showRide) {
            const Vehicle vehicle(Vehicle::Kind::kTurtle, 0, {}, 0.0f);
            view.vehicles->drawAt(renderer, vehicle, ridePlace, view.skins != nullptr ? view.skins->rides[static_cast<std::size_t>(view.ride)] : nullptr);
        }
        if (view.plate == 0) {
            renderer.mesh(garden_, Mat4::identity());
            renderer.mesh(rail_, Mat4::identity());
        }
    };
    // The ship sails over the lake, from left to right.
    const float flight = std::fmod(seconds * 1.6f + 60.0f, 260.0f);
    const Mat4 shipPlace = Mat4::translation({-130.0f + flight, 24.0f, -150.0f}) * Mat4::rotationY(1.42f);
    const auto drawFar = [&] {
        renderer.mesh(farShore_, Mat4::identity());
        ship_.draw(renderer, shipPlace, seconds, 1);
    };
    const auto drawFeet = [&] {
        if (view.only != Only::kDrop) {
            renderer.groundShadow({0.0f, 0.012f, 0.05f}, view.only == Only::kRide ? 1.60f : alone ? 0.30f : 0.50f);
        }
        for (std::size_t i = 0; i < others.size(); ++i) {
            if (view.friends[i].hero != nullptr) {
                renderer.groundShadow(friendPlace(i) + Vec3{0.0f, 0.012f, 0.05f}, 0.50f);
            }
        }
    };
    const auto drawModels = [&] {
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
        drawFeet();
        drawNear();
        drawFar();
        renderer.water(kLake);
        renderer.sky(view.stage < 0.02f ? view.skyTexture : 0);
    };
    if (view.plate != 0) {
        // The hero stands in a rendered picture. This is faster than all the models, and looks like a photo.
        renderer.shadows({0.0f, 0.6f, -0.4f}, 3.4f, drawNear);
        renderer.startPicture();
        renderer.plate(view.plate, SceneRenderer::Plate::kAll, view.stage);
        if (view.stage < 0.5f) {
            const float t = std::fmod(seconds * 0.010f + 0.31f, 1.0f);
            const Mat4 far = Mat4::translation({-200.0f + 400.0f * t, 44.0f, -250.0f}) * Mat4::rotationY(1.38f);
            ship_.draw(renderer, far, seconds, 1);
            renderer.plate(view.plate, SceneRenderer::Plate::kFront, view.stage);
        }
        if (renderer.quality() > 0) {
            renderer.mirror(true);
            drawNear();
            renderer.mirror(false);
        }
        renderer.plate(view.plate, SceneRenderer::Plate::kFloor, view.stage);
        drawFeet();
        drawNear();
    } else {
        drawModels();
    }
    const bool dressed = view.skins != nullptr && view.skins->outfit != nullptr && view.skins->outfit->pattern != Pattern::kNone;
    const Vec3 light = dressed ? view.skins->outfit->light.toVec3() : hero.energy();
    if (view.dance >= 0) {
        drawDanceLight(renderer, static_cast<std::size_t>(view.dance), view.danced, {}, 0.0f, dancing, 4.0f);
    }
    if (alone) {
        if (view.only == Only::kDrop) {
            drawDrop(renderer, view.drop, seconds);
        }
        renderer.drawSparks();
        return;
    }
    renderer.magicCircle({0.0f, 0.022f, 0.0f}, 1.62f, light, 0.55f + 0.35f * view.stage + 0.6f * view.flash);
    for (std::size_t i = 0; i < others.size(); ++i) {
        if (const LobbyScene::View::Friend& other = view.friends[i]; other.hero != nullptr) {
            const bool dress = other.skins != nullptr && other.skins->outfit != nullptr && other.skins->outfit->pattern != Pattern::kNone;
            renderer.magicCircle(friendPlace(i) + Vec3{0.0f, 0.020f, 0.0f}, 0.78f, dress ? other.skins->outfit->light.toVec3() : other.hero->energy(), 0.45f);
        }
    }
    // Up to the chest: the face stays clear.
    renderer.swirl({0.0f, 0.05f, 0.0f}, 1.32f, 0.62f, light, 0.22f + 0.33f * view.stage + 1.2f * view.flash);
    renderer.drawSparks();
}

}  // namespace totoyo
