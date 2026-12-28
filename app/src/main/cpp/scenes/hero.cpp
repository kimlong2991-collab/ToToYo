#include "scenes/hero.h"

#include <cmath>
#include <utility>

#include "scenes/hero_body.h"

namespace totoyo {
namespace {

using body::kShin;
using body::kThigh;
using body::kUpperArm;

// Far away nobody sees more than this: about a twentieth of the triangles.
void buildFarPart(MeshBuilder& b, int part, const body::Style& s, Color trousers) {
    const Color cloth = s.cloth;
    const Color accent = s.accent;
    const Color skin = rgb(0xE8C4AE);
    const auto limb = [&b](float length, float top, float bottom, Color color) {
        b.paint(color);
        b.cylinder({0.0f, -length, 0.0f}, length, bottom, top, 6);
    };
    b.material(Material::kPlain);
    switch (part) {
        case 0:
            b.paint(trousers);
            b.ball({0.0f, -0.03f, 0.0f}, {0.170f, 0.11f, 0.125f}, 8, 6);
            break;
        case 1:
            b.paint(cloth);
            b.ball({0.0f, 0.225f, 0.0f}, {0.190f, 0.245f, 0.125f}, 10, 8);
            b.paint(accent);
            b.ball({0.0f, 0.02f, 0.0f}, {0.180f, 0.05f, 0.126f}, 10, 5);
            break;
        case 2:
            b.paint(skin);
            b.ball({0.0f, 0.19f, 0.012f}, {0.076f, 0.112f, 0.090f}, 8, 6);
            b.paint(s.hair);
            b.ball({0.0f, 0.235f, -0.012f}, {0.092f, 0.108f, 0.106f}, 9, 7);
            b.ball({0.0f, 0.360f, -0.052f}, {0.026f, 0.034f, 0.026f}, 6, 5);
            break;
        case 3: limb(0.27f, 0.066f, 0.068f, cloth); break;
        case 4:
            limb(0.24f, 0.042f, 0.036f, mix(accent, rgb(0x241E20), 0.5f));
            b.paint(skin);
            b.ball({0.0f, -0.28f, 0.0f}, {0.035f, 0.045f, 0.040f}, 6, 5);
            break;
        case 5: limb(kThigh, 0.100f, 0.078f, trousers); break;
        case 6: limb(kShin, 0.080f, 0.055f, trousers); break;
        case 8:
            // Hair that falls down the back.
            b.paint(s.hair);
            b.box({0.0f, -0.300f, -0.020f}, {0.150f, 0.560f, 0.050f}, 0.9f, 1.0f);
            break;
        case 7:
            b.paint(rgb(0x1E1A1C));
            b.box({0.0f, -0.045f, 0.045f}, {0.10f, 0.10f, 0.23f}, 0.8f, 0.7f);
            break;
        default: break;
    }
}

}  // namespace

void Hero::buildFar(const Item& outfit) {
    const body::Style style = body::styleOf(outfit);
    const Color trousers = mix(style.cloth, rgb(0x141216), 0.72f);
    constexpr std::pair<Part, int> kParts[] = {
        {kHips, 0}, {kChest, 1}, {kHead, 2}, {kUpperArmLeft, 3}, {kUpperArmRight, 3}, {kForearmLeft, 4},
        {kForearmRight, 4}, {kThighLeft, 5}, {kThighRight, 5}, {kShinLeft, 6}, {kShinRight, 6},
        {kFootLeft, 7}, {kFootRight, 7}, {kHair, 8}};
    for (const auto& [part, shape] : kParts) {
        MeshBuilder builder;
        buildFarPart(builder, shape, style, trousers);
        parts_[part].upload(builder);
    }
    // The skirt gives them the same shape as from near.
    for (int side = 0; side < 2; ++side) {
        const float sign = side == 0 ? 1.0f : -1.0f;
        for (const bool front : {true, false}) {
            MeshBuilder b;
            b.material(Material::kCloth);
            const auto at = [&](int i, float down) {
                const float a = sign * ((front ? 0.14f : 1.60f) + (front ? 1.48f : 1.54f) * static_cast<float>(i) / 4.0f);
                const float wide = 1.1f + 0.7f * down;
                return Vec3{std::sin(a) * 0.170f * wide, 0.03f - 0.70f * down, std::cos(a) * 0.118f * wide};
            };
            for (int i = 0; i < 4; ++i) {
                for (const float down : {0.0f, 0.5f}) {
                    b.paint(mix(style.cloth, style.accent, down));
                    b.quad(at(i, down), at(i, down + 0.5f), at(i + 1, down + 0.5f), at(i + 1, down));
                    b.quad(at(i + 1, down), at(i + 1, down + 0.5f), at(i, down + 0.5f), at(i, down));
                }
            }
            parts_[(front ? kTailFrontLeft : kTailBackLeft) + side].upload(b);
        }
    }
    far_ = true;
    ribbon_ = false;
}

void Hero::build(const Item& outfit, const Item& blade, int detail, const Item* hair) {
    far_ = false;
    body::Style style = body::styleOf(outfit, hair);
    style.detail = detail;
    const bool coat = style.clothes == body::Style::Clothes::kCoat;
    ribbon_ = !coat;
    blade_.build(blade);

    const auto make = [this, detail](Part part, const auto& build) {
        MeshBuilder builder;
        // The face stays fine for the player. Others are never seen from very close.
        builder.fineness(detail > 1 ? (part == kHead ? 0.90f : 0.72f) : part == kHead ? 0.52f : 0.42f);
        build(builder);
        parts_[part].upload(builder);
    };
    make(kHead, [&](MeshBuilder& b) { body::head(b, style); });
    make(kHair, [&](MeshBuilder& b) { body::longHair(b, style); });
    make(kRibbon, [&](MeshBuilder& b) { body::ribbon(b, style); });
    make(kChest, [&](MeshBuilder& b) { body::chest(b, style); });
    make(kHips, [&](MeshBuilder& b) { body::hips(b, style); });
    // The right side is a mirror of the left.
    for (int side = 0; side < 2; ++side) {
        const float sign = side == 0 ? 1.0f : -1.0f;
        const Mat4 mirror = Mat4::scaling({sign, 1.0f, 1.0f});
        const auto pair = [&](Part left, const auto& build) { make(static_cast<Part>(left + side), build); };
        pair(kUpperArmLeft, [&](MeshBuilder& b) { body::upperArm(b, style, mirror); });
        pair(kForearmLeft, [&](MeshBuilder& b) { body::forearm(b, style, mirror); });
        pair(kThighLeft, [&](MeshBuilder& b) { b.place(mirror); body::thigh(b, style); });
        pair(kShinLeft, [&](MeshBuilder& b) { b.place(mirror); body::shin(b, style); });
        pair(kFootLeft, [&](MeshBuilder& b) { body::foot(b, style, mirror); });
        const auto tail = [&](Part left, float from, float to, float length) {
            pair(left, [&](MeshBuilder& b) { body::skirt(b, style, std::fmin(from * sign, to * sign), std::fmax(from * sign, to * sign), length); });
        };
        tail(kTailFrontLeft, coat ? 0.42f : side == 0 ? -0.16f : -0.05f, 1.62f, coat ? 0.60f : style.woman ? 0.78f : 0.70f);
        tail(kTailBackLeft, 1.60f, 3.12f, coat ? 0.66f : style.woman ? 0.82f : 0.74f);
    }
}

void BladeModel::build(const Item& blade) {
    light_ = blade.accent.toVec3();
    const auto make = [](Mesh& mesh, const auto& shape) {
        MeshBuilder builder;
        shape(builder);
        mesh.upload(builder);
    };
    // Blade: the hand holds y = 0, the edge points up.
    make(hilt_, [&](MeshBuilder& b) {
        b.material(Material::kMetal);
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
    make(edge_, [&](MeshBuilder& b) {
        b.paintGlowing(mix(blade.accent, rgb(0xFFFFFF), 0.12f));
        b.plate({{-0.006f, 0.150f}, {0.022f, 0.150f}, {0.030f, 0.70f}, {0.066f, 1.06f},
                 {0.032f, 0.98f}, {0.004f, 0.70f}},
                0.009f);
    });
}

void BladeModel::destroy() {
    hilt_.destroy();
    edge_.destroy();
}

void BladeModel::draw(SceneRenderer& renderer, const Mat4& place, const Finish* finish) const {
    renderer.finish(finish);
    renderer.mesh(hilt_, place);
    renderer.finish(nullptr);
    renderer.mesh(edge_, place);
    renderer.halo(edge_, place, light_, 0.045f);
}

void Hero::destroy() {
    for (Mesh& part : parts_) {
        part.destroy();
    }
    blade_.destroy();
}

namespace {

struct Joints {
    Mat4 hips;
    Mat4 chest;
    Mat4 head;
};

Joints jointsOf(const Mat4& place, const HeroPose& pose) {
    Joints j;
    j.hips = place * Mat4::translation(pose.hips) * Mat4::rotationY(pose.hipTurn) *
             Mat4::rotationX(pose.hipsLean) * Mat4::rotationZ(pose.roll);
    j.chest = j.hips * Mat4::translation({0.0f, 0.045f, 0.0f}) *
              Mat4::rotationY(pose.spineTurn - pose.hipTurn) * Mat4::rotationZ(pose.sideLean) *
              Mat4::rotationX(pose.spineLean) *
              Mat4::scaling({1.0f, 1.0f + pose.breath * 0.012f, 1.0f});
    j.head = j.chest * Mat4::translation({0.0f, 0.372f, 0.000f}) * Mat4::rotationY(pose.headTurn) *
             Mat4::rotationX(pose.headNod) * Mat4::scaling({1.14f, 1.14f, 1.14f});
    return j;
}

Mat4 turnOnly(Mat4 m) {
    m.m[12] = m.m[13] = m.m[14] = 0.0f;
    return m;
}

// What happens while the magazine is changed, by time from 0 to 1.
struct Reload {
    float lift = 0.0f;    // 1: held up beside the head
    float tip = 0.0f;     // muzzle up
    float twist = 0.0f;   // turned around the barrel
    float spin = 0.0f;    // around the hand
    Vec3 hand;            // the other hand, seen from the weapon
    float belt = 0.0f;    // 1: that hand is at the belt
    bool magazine = true;
    Mat4 magazinePlace = Mat4::identity();
    bool dropped = false;  // the empty one flies away
    Mat4 droppedPlace = Mat4::identity();
};

float smooth(float from, float to, float at) {
    const float t = std::fmin(1.0f, std::fmax(0.0f, (at - from) / (to - from)));
    return t * t * (3.0f - 2.0f * t);
}

Reload reloadAt(const HeroPose& pose) {
    Reload r;
    const bool rifle = pose.held == HeroPose::Held::kRifle;
    const Vec3 rest = rifle ? GearModels::kRifleFront : Vec3{0.026f, -0.045f, 0.004f};
    r.hand = rest;
    const float t = pose.reload;
    if (t <= 0.0f || t >= 1.0f) {
        return r;
    }
    const Vec3 well = rifle ? Vec3{0.012f, -0.115f, 0.120f} : Vec3{0.012f, -0.105f, -0.045f};
    const Vec3 bolt = rifle ? Vec3{0.034f, 0.105f, 0.060f} : Vec3{0.012f, 0.082f, -0.010f};
    const float up = smooth(0.0f, 0.10f, t) * (1.0f - smooth(0.86f, 1.0f, t));
    r.lift = up;
    r.tip = (rifle ? 0.86f : 0.62f) * up;
    r.twist = (pose.reloadStyle == 1 ? -0.55f : 0.40f) * up;
    // The hand: to the magazine, away with it, to the belt, back with a new one, to the bolt.
    const float outEnd = pose.reloadStyle == 1 ? 0.18f : 0.27f;
    const float there = smooth(0.02f, 0.12f, t);
    const float home = smooth(0.84f, 0.97f, t);
    r.hand = mix(rest, well, there);
    r.belt = smooth(outEnd, 0.40f, t) * (1.0f - smooth(0.44f, 0.60f, t));
    const float out = smooth(0.12f, outEnd + 0.03f, t);
    const float back = smooth(0.50f, 0.64f, t);
    const Vec3 away{0.0f, -0.17f, 0.02f};
    if (t < 0.42f) {
        if (pose.reloadStyle == 1) {
            // A flick of the wrist throws the empty one out to the side.
            r.twist -= 0.75f * smooth(0.08f, 0.15f, t) * (1.0f - smooth(0.17f, 0.28f, t));
            const float fly = std::fmax(0.0f, t - 0.14f) * (rifle ? 2.1f : 1.4f);
            r.magazine = fly <= 0.0f;
            r.dropped = fly > 0.0f;
            r.droppedPlace = Mat4::translation({-1.5f * fly, -0.6f * fly - 4.2f * fly * fly, 0.35f * fly}) *
                             Mat4::rotationZ(fly * 13.0f) * Mat4::rotationX(fly * 5.0f);
        } else {
            r.hand = r.hand + away * out;
            r.magazinePlace = Mat4::translation(away * out);
            // Falls from the hand on the way to the belt.
            const float fall = std::fmax(0.0f, t - outEnd) * (rifle ? 2.1f : 1.4f);
            r.magazine = fall <= 0.0f;
            r.dropped = fall > 0.0f;
            r.droppedPlace = Mat4::translation(away + Vec3{0.25f * fall, -0.5f * fall - 4.9f * fall * fall, 0.0f}) *
                             Mat4::rotationX(fall * 6.0f);
        }
    } else if (t < 0.66f) {
        r.hand = mix(well + away, well, back);
        r.magazine = t > 0.50f;
        r.magazinePlace = Mat4::translation(away * (1.0f - back));
        r.tip += 0.10f * smooth(0.60f, 0.64f, t);
    } else {
        // A slap from below, then the bolt.
        const float slap = std::sin(smooth(0.64f, 0.72f, t) * 3.14159f);
        const float pull = smooth(0.70f, 0.77f, t);
        const float drag = smooth(0.77f, 0.83f, t) * (1.0f - smooth(0.83f, 0.86f, t));
        r.hand = mix(mix(well + Vec3{0.0f, -0.05f * slap, 0.0f}, bolt, pull) + Vec3{0.0f, 0.0f, -0.075f * drag}, rest, home);
        r.tip += 0.10f * (1.0f - smooth(0.66f, 0.72f, t)) + 0.06f * drag;
        if (pose.reloadStyle == 2) {
            // Once around the finger before it is ready again.
            r.spin = -6.2831853f * smooth(0.70f, 0.94f, t);
            r.belt = 0.45f * smooth(0.68f, 0.74f, t) * (1.0f - home);
        }
    }
    return r;
}

// Place of the held weapon: across the body when carried, at the shoulder when aimed.
Mat4 weaponPlace(const Mat4& place, const Joints& joints, const HeroPose& pose) {
    const bool rifle = pose.held == HeroPose::Held::kRifle;
    const float r = pose.ready;
    const Vec3 carried = joints.chest.transformPoint(rifle ? Vec3{-0.120f, 0.175f, 0.235f}
                                                           : Vec3{-0.060f, 0.170f, 0.270f});
    const Vec3 aimed = joints.chest.transformPoint(rifle ? Vec3{-0.105f, 0.365f, 0.250f}
                                                         : Vec3{-0.055f, 0.390f, 0.400f});
    const Mat4 body = turnOnly(place);
    const Vec3 back = body.transformDirection({0.0f, std::sin(pose.aimPitch), std::cos(pose.aimPitch)}) *
                      (-0.045f * pose.kick);
    // Changing the magazine lifts and turns the weapon.
    const Reload reload = reloadAt(pose);
    const float busy = reload.lift;
    const float down = (rifle ? 0.62f : 0.80f) * (1.0f - r) * (1.0f - busy);
    const float across = (rifle ? 0.95f : 0.35f) * (1.0f - r) * (1.0f - busy) - 0.55f * busy;
    const float swing = std::sin(std::fmin(1.0f, -reload.spin / 6.2831853f) * 3.14159f);
    // It comes up beside the head, where it can be seen from behind too.
    const Vec3 raised = joints.chest.transformPoint(rifle ? Vec3{-0.330f, 0.360f, 0.255f} : Vec3{-0.330f, 0.430f, 0.300f});
    const Vec3 forward = body.transformDirection({-0.10f * swing, 0.02f * swing, 0.14f * swing});
    return Mat4::translation(mix(mix(carried, aimed, r), raised, busy) + back + forward) * body *
           Mat4::rotationY(across + pose.spineTurn * (1.0f - r)) *
           Mat4::rotationX(down - pose.aimPitch * r - pose.kick * 0.07f - reload.tip + reload.spin) *
           Mat4::rotationZ(reload.twist);
}

// Bends an arm so that the hand reaches the target. pole says where the elbow points.
void reachFor(Vec3 shoulder, Vec3 target, Vec3 pole, Mat4* upper, Mat4* fore) {
    constexpr float kFore = 0.285f;
    const Vec3 way = target - shoulder;
    const float distance = std::fmin(std::fmax(length(way), 0.12f), kUpperArm + kFore - 0.004f);
    const Vec3 to = normalize(way);
    const Vec3 bend = normalize(pole - to * dot(pole, to), {0.0f, -1.0f, 0.0f});
    const float cosine = (kUpperArm * kUpperArm + distance * distance - kFore * kFore) /
                         (2.0f * kUpperArm * distance);
    const float along = std::fmin(1.0f, std::fmax(-1.0f, cosine));
    const Vec3 elbow = shoulder + (to * along + bend * std::sqrt(1.0f - along * along)) * kUpperArm;
    const auto limb = [&](Vec3 from, Vec3 end) {
        // The arm models hang down along -y.
        const Vec3 y = normalize(from - end);
        const Vec3 z = normalize(bend * -1.0f - y * dot(bend * -1.0f, y), {0.0f, 0.0f, 1.0f});
        const Vec3 x = cross(y, z);
        Mat4 m = Mat4::translation(from);
        m.m[0] = x.x; m.m[1] = x.y; m.m[2] = x.z;
        m.m[4] = y.x; m.m[5] = y.y; m.m[6] = y.z;
        m.m[8] = z.x; m.m[9] = z.y; m.m[10] = z.z;
        return m;
    };
    *upper = limb(shoulder, elbow);
    *fore = limb(elbow, shoulder + to * distance);
}

}  // namespace

Vec3 Hero::muzzle(const Mat4& place, const HeroPose& pose) {
    HeroPose aimed = pose;
    aimed.ready = 1.0f;
    return weaponPlace(place, jointsOf(place, aimed), aimed)
        .transformPoint(GearModels::muzzleOf(pose.gun));
}

void Hero::draw(SceneRenderer& renderer, const Mat4& place, const HeroPose& pose,
                const GearModels* gear, const Skins* skins) const {
    const Joints joints = jointsOf(place, pose);
    const Mat4& hips = joints.hips;
    const Mat4& chest = joints.chest;
    const auto part = [&](Part id, const Mat4& at) { renderer.mesh(parts_[id], at); };
    static const Skins kPlain;
    const Skins& skin = skins != nullptr ? *skins : kPlain;
    constexpr int kCloth = static_cast<int>(Material::kCloth);
    // Draws something with a finish on it.
    const auto dressed = [&](const Finish* finish, const Mesh& mesh, const Mat4& at) {
        renderer.finish(finish);
        renderer.mesh(mesh, at);
        renderer.finish(nullptr);
    };
    const auto cloth = [&](Part id, const Mat4& at) {
        renderer.finish(skin.outfit, kCloth);
        part(id, at);
        renderer.finish(nullptr);
    };
    cloth(kHips, hips);
    cloth(kChest, chest);
    part(kHead, joints.head);
    {
        // Long hair hangs straight down, whatever the head does, and flies back in a run. A backpack
        // or a weapon on the back keeps it short behind the neck.
        const bool crowded = pose.pack > 0 || pose.rifleOnBack;
        const float upright = -(pose.hipsLean + pose.spineLean + pose.headNod);
        const float swing = std::fmin(0.65f, std::fmax(0.0f, pose.spineLean) * 1.5f) + std::sin(pose.breath * 1.6f) * 0.018f;
        const Mat4 root = joints.head * Mat4::translation(body::kHairRoot);
        part(kHair, root * Mat4::rotationX(std::fmin(0.35f, upright) + swing + (crowded ? 0.16f : 0.05f)) * Mat4::rotationZ(-pose.roll - pose.sideLean) *
                        Mat4::scaling({1.0f, crowded ? 0.52f : 1.0f, 1.0f}));
        for (int i = 0; i < 2 && ribbon_; ++i) {
            const float flutter = std::sin(pose.breath * 2.0f + static_cast<float>(i) * 1.4f);
            part(kRibbon, joints.head * Mat4::translation({0.0f, 0.352f, -0.080f}) * Mat4::rotationY(3.14159f + (static_cast<float>(i) - 0.5f) * 0.55f) *
                              Mat4::rotationX(1.05f - swing * 0.9f + flutter * 0.10f) * Mat4::scaling({1.0f, 1.0f, crowded ? 0.7f : 1.0f}));
        }
    }
    {
        // The skirt hangs down by itself. Legs push it, and running lets it fly behind.
        const float upright = -pose.hipsLean * 0.75f;
        const float wave = std::sin(pose.breath * 2.0f) * 0.02f;
        for (int side = 0; side < 2; ++side) {
            const float ahead = std::fmax(0.0f, pose.legSwing[side]);
            const float behind = std::fmax(0.0f, std::fmax(-pose.legSwing[side], pose.knee[side] * 0.55f - ahead * 0.9f));
            const float fly = std::fmin(0.55f, pose.spineLean * 1.1f + pose.knee[side] * 0.10f);
            const float out = side == 0 ? 1.0f : -1.0f;
            const Mat4 belt = hips * Mat4::rotationX(upright);
            cloth(static_cast<Part>(kTailFrontLeft + side), belt * Mat4::rotationX(-std::fmin(1.5f, ahead * 1.08f + wave) + fly * 0.10f) * Mat4::rotationZ(0.05f * out));
            cloth(static_cast<Part>(kTailBackLeft + side), belt * Mat4::rotationX(std::fmin(1.1f, behind * 0.75f + std::fmax(0.0f, fly)) + wave - std::fmax(0.0f, ahead - 1.0f) * 0.8f));
        }
    }

    const bool armed = gear != nullptr && pose.held != HeroPose::Held::kNothing;
    Mat4 weapon = Mat4::identity();
    Mat4 second = Mat4::identity();
    Reload reload;
    if (armed) {
        const bool rifle = pose.held == HeroPose::Held::kRifle;
        weapon = weaponPlace(place, joints, pose);
        const Gun& gun = gunOf(pose.gun);
        const Finish* finish = skin.guns[static_cast<std::size_t>(pose.gun)];
        const bool apart = gun.magazine > 0 && gun.ammo != Ammo::kNone;
        if (far_ || !apart) {
            dressed(finish, gear->gun(pose.gun), weapon);
        } else {
            reload = reloadAt(pose);
            dressed(finish, gear->gunBody(pose.gun), weapon);
            const Mesh& magazine = gear->gunMagazine(pose.gun);
            if (reload.magazine) {
                dressed(finish, magazine, weapon * reload.magazinePlace);
            }
            if (reload.dropped) {
                dressed(finish, magazine, weapon * reload.droppedPlace);
            }
        }
        if (rifle && !far_ && (pose.sight > 0 || pose.gun == kDragonId)) {
            renderer.mesh((*gear)[pose.sight == 0 ? Gear::kRedDot
                                                  : static_cast<Gear>(static_cast<int>(Gear::kScope2) + pose.sight - 1)],
                          weapon);
        }
        if (pose.gun == kDualId) {
            second = weapon * Mat4::translation({0.21f, 0.0f, 0.0f});
            dressed(finish, gear->gun(pose.gun), second);
        }
        if (skin.charm > 0 && !far_) {
            // Hangs from the front of the weapon and swings.
            const Vec3 at = weapon.transformPoint({-0.030f, -0.005f, std::fmin(0.22f, gun.muzzle * 0.45f)});
            renderer.mesh(gear->charm(skin.charm), Mat4::translation(at) * turnOnly(place) * Mat4::rotationZ(std::sin(pose.breath * 2.6f) * 0.16f + pose.roll) *
                                                       Mat4::rotationX(pose.kick * 0.5f + pose.spineLean * 0.4f));
        }
    }

    Mat4 rightHand = Mat4::identity();
    for (int side = 0; side < 2; ++side) {
        const float sign = side == 0 ? 1.0f : -1.0f;
        const Vec3 joint{0.190f * sign, 0.385f, 0.0f};
        Mat4 upperArm = chest * Mat4::translation(joint) * Mat4::rotationX(-pose.armSwing[side]) *
                        Mat4::rotationZ(pose.armOut[side] * sign);
        Mat4 forearm = upperArm * Mat4::translation({0.0f, -kUpperArm, 0.0f}) *
                       Mat4::rotationX(-pose.elbow[side]);
        if (armed) {
            const bool rifle = pose.held == HeroPose::Held::kRifle;
            Vec3 grip{-0.012f, -0.035f, -0.015f};
            if (side == 0) {
                grip = far_ ? (rifle ? GearModels::kRifleFront : Vec3{0.026f, -0.045f, 0.004f}) : reload.hand;
            }
            const Vec3 out = turnOnly(place).transformDirection({0.75f * sign, -1.0f, -0.15f});
            if (pose.draw > 0.0f && side == 1 && gunOf(pose.gun).shot == Shot::kArrow) {
                grip.z -= 0.16f * pose.draw;  // pulls the string
            }
            Vec3 target = weapon.transformPoint(grip);
            if (side == 0 && pose.gun == kDualId) {
                target = second.transformPoint({-0.012f, -0.035f, -0.015f});
            }
            if (side == 0 && !far_) {
                target = mix(target, chest.transformPoint({0.20f, -0.02f, 0.10f}), reload.belt);
            }
            reachFor(chest.transformPoint(joint), target, out, &upperArm, &forearm);
        } else if (pose.gripping) {
            const Vec3 out = turnOnly(place).transformDirection({0.9f * sign, -0.7f, -0.2f});
            reachFor(chest.transformPoint(joint), place.transformPoint(pose.grip[side]), out, &upperArm, &forearm);
        }
        cloth(static_cast<Part>(kUpperArmLeft + side), upperArm);
        cloth(static_cast<Part>(kForearmLeft + side), forearm);
        if (side == 1) {
            rightHand = forearm * Mat4::translation({0.0f, -0.300f, 0.012f});
        }
        const Mat4 thigh = hips * Mat4::translation({0.092f * sign, -0.030f, 0.0f}) *
                           Mat4::rotationX(-pose.legSwing[side]) *
                           Mat4::rotationZ(pose.legOut[side] * sign);
        const Mat4 shin = thigh * Mat4::translation({0.0f, -kThigh, 0.0f}) *
                          Mat4::rotationX(pose.knee[side]);
        part(static_cast<Part>(kThighLeft + side), thigh);
        part(static_cast<Part>(kShinLeft + side), shin);
        part(static_cast<Part>(kFootLeft + side),
             shin * Mat4::translation({0.0f, -kShin, 0.0f}) * Mat4::rotationX(-pose.ankle[side]));
    }
    if (gear != nullptr && pose.inHand >= 0) {
        // Upright in the hand, whatever the arm does.
        const Vec3 at = rightHand.transformPoint({-0.010f, 0.0f, 0.030f});
        renderer.mesh((*gear)[static_cast<Gear>(pose.inHand)],
                      Mat4::translation(at) * turnOnly(place) * Mat4::rotationX(-pose.tip) *
                          Mat4::translation({0.0f, -0.075f, 0.0f}));
    }
    if (gear != nullptr && pose.melee != kFistsId && !armed && pose.inHand < 0) {
        // Points forward when the arm hangs down, back when it is raised for a blow.
        dressed(skin.guns[static_cast<std::size_t>(pose.melee)], gear->gun(pose.melee), rightHand * Mat4::rotationX(1.15f));
    }
    const float thick = pose.pack > 0 ? GearModels::kPackDepth[pose.pack - 1] : 0.0f;
    if (gear != nullptr && pose.pack > 0) {
        dressed(skin.pack, gear->backpack(pose.packDesign, pose.pack),
                      chest * Mat4::translation({0.0f, 0.400f - GearModels::kPackHeight[pose.pack - 1],
                                                 -0.112f - thick * 0.5f}) *
                          Mat4::rotationY(3.14159f) *
                          Mat4::scaling({0.90f + 0.09f * static_cast<float>(pose.pack),
                                         0.94f + 0.06f * static_cast<float>(pose.pack), 1.0f}));
    }
    const float behind = pose.pack > 0 ? -0.165f - thick : -0.170f;
    if (gear != nullptr && pose.rifleOnBack) {
        dressed(skin.guns[static_cast<std::size_t>(pose.backGun)], gear->gun(pose.backGun),
                      chest * Mat4::translation({0.03f, 0.18f, behind}) * Mat4::rotationZ(-0.55f) *
                          Mat4::rotationX(-1.5707963f) * Mat4::rotationZ(1.5707963f));
    }
    if (far_ || armed || pose.rifleOnBack || pose.melee != kFistsId || (pose.pack > 0 && !pose.bladeInHand)) {
        return;  // guns take the place of the sword
    }
    const Mat4 blade =
        pose.bladeInHand
            ? rightHand * Mat4::rotationZ(2.72f) * Mat4::rotationX(0.30f)
            : chest * Mat4::translation({-0.16f, 0.42f, -0.175f}) * Mat4::rotationZ(3.14159f - 0.62f);
    blade_.draw(renderer, blade, skin.blade);
}

}  // namespace totoyo
