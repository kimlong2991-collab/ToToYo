#include "scenes/hero.h"

#include <algorithm>
#include <cmath>
#include <string_view>

namespace totoyo {
namespace {

using character::kShinLength;
using character::kThighLength;
using character::kUpperArmLength;

// Whoever loaded it keeps it alive.
std::weak_ptr<const character::GltfCharacter> manHead;

}  // namespace

void Hero::buildBody(const character::Style& style, float fineness) {
    detail_ = style.detail;
    rest_ = character::restOf(style.shoulder());
    shoulder_ = style.shoulder();
    character::CharacterBuilder builder(rest_, fineness);
    character::addClothes(builder, style);
    character::addHead(builder, style);
    if (!style.ownHead) {
        character::addHair(builder, style);
    }
    mesh_.upload(builder);
    shade_.destroy();
    light_.destroy();
    if (style.detail > 1) {
        for (const bool shade : {true, false}) {
            character::CharacterBuilder simple(rest_, shade ? 0.36f : 0.62f);
            character::Style plain = style;
            plain.detail = shade ? 1 : 2;
            character::addClothes(simple, plain);
            character::addHead(simple, plain);
            if (!style.ownHead) {
                character::addHair(simple, plain);
            }
            (shade ? shade_ : light_).upload(simple);
        }
    }
    look_.woman = style.woman;
    look_.hair = style.hair.toVec3();
    look_.tips = style.tips.toVec3();
    look_.thread = mix(style.trim, rgb(0xFFFFFF), 0.10f).toVec3();
    look_.iris = style.iris.toVec3();
    look_.lips = (style.woman ? rgb(0xD04A58) : rgb(0xBE8470)).toVec3();
    // Only women wear a mark on the forehead.
    look_.mark = style.woman ? mix(style.energy, style.accent, 0.45f).toVec3() : character::skinOf(style).toVec3();
    energy_ = style.energy.toVec3();
    magic_ = style.magic;
}

void Hero::useHead(std::shared_ptr<const character::GltfCharacter> head) { manHead = head; }

void Hero::useModel(std::shared_ptr<const character::GltfCharacter> model) {
    file_ = std::move(model);
    if (file_ != nullptr) {
        head_.reset();
    }
    if (file_ != nullptr) {
        shoulder_ = std::fmax(shoulder_, file_->shoulder());
    }
}

void Hero::buildFar(const Item& outfit) {
    character::Style style = character::styleOf(outfit, nullptr, outfit.woman);
    style.detail = 0;
    head_.reset();
    buildBody(style, 0.20f);
}

void Hero::build(const Item& outfit, const Item& blade, int detail, const Item* hair) {
    character::Style style = character::styleOf(outfit, hair, outfit.woman);
    style.detail = detail;
    head_ = outfit.woman ? nullptr : manHead.lock();
    style.ownHead = head_ != nullptr;
    // The natural color is the one of the picture.
    look_.dyed = hair != nullptr && std::string_view(hair->id) != "own" && std::string_view(hair->id) != "black" ? 1.0f : 0.0f;
    buildBody(style, detail > 1 ? 0.86f : 0.55f);
    blade_.build(blade, style.energy);
    file_.reset();
    firstBlade_ = std::string_view(blade.id) == kBlades[0].id;
}

void BladeModel::build(const Item& blade, Color energy) {
    const Color light = std::string_view(blade.id) == kBlades[0].id ? energy : blade.accent;
    light_ = light.toVec3();
    const Color gold = rgb(0xE8C15A);
    const Color grip = mix(blade.main, light, 0.12f);
    const auto make = [](Mesh& mesh, const auto& shape) {
        MeshBuilder builder;
        shape(builder);
        mesh.upload(builder);
    };
    // The hand holds y = 0, the point is up. A straight sword with two edges.
    make(hilt_, [&](MeshBuilder& b) {
        b.material(Material::kMetal);
        // A wrapped grip that gets wider in the middle.
        b.sheet([](float u, float v) {
            const float a = u * 6.2831853f;
            const float r = 0.0135f + 0.0035f * std::sin(v * 3.14159f) + 0.0012f * std::sin(v * 38.0f + a);
            return Vec3{std::sin(a) * r, -0.115f + 0.225f * v, std::cos(a) * r};
        }, [&](float u, float v) { return std::sin(v * 38.0f + u * 6.2831853f) > 0.55f ? gold : grip; }, 14, 56);
        // The guard: two wings that sweep towards the blade, with a stone on each face.
        for (const float side : {-1.0f, 1.0f}) {
            const auto wing = [&](float size, float thick, Color color) {
                b.paint(color);
                std::vector<Point2> outline;
                for (const Point2 p : {Point2{0.0f, 0.100f}, Point2{0.030f, 0.104f}, Point2{0.056f, 0.116f}, Point2{0.074f, 0.140f}, Point2{0.080f, 0.176f}, Point2{0.066f, 0.158f},
                                       Point2{0.058f, 0.150f}, Point2{0.052f, 0.166f}, Point2{0.040f, 0.148f}, Point2{0.030f, 0.146f}, Point2{0.020f, 0.160f}, Point2{0.0f, 0.150f}}) {
                    outline.push_back({side * p.x * size, 0.128f + (p.y - 0.128f) * size});
                }
                if (side < 0.0f) {
                    std::reverse(outline.begin(), outline.end());
                }
                b.plate(outline, thick);
            };
            wing(1.0f, 0.013f, gold);
            wing(0.72f, 0.018f, mix(light, rgb(0x20222C), 0.55f));
        }
        b.paint(gold);
        b.ball({0.0f, 0.126f, 0.0f}, {0.024f, 0.020f, 0.017f}, 14, 10);
        b.ball({0.0f, -0.122f, 0.0f}, {0.018f, 0.014f, 0.018f}, 12, 8);
        b.ball({0.0f, -0.146f, 0.0f}, {0.011f, 0.013f, 0.011f}, 10, 7);
        b.paint(light, 0.75f);
        b.ball({0.0f, 0.127f, 0.0f}, {0.010f, 0.0125f, 0.0205f}, 12, 8);
        // A tassel hangs from the pommel.
        b.material(Material::kCloth);
        b.paint(light, 0.10f);
        for (int i = 0; i < 7; ++i) {
            const float a = static_cast<float>(i) * 0.9f;
            b.tube({{0.0f, -0.155f, 0.0f}, {0.006f * std::cos(a), -0.190f, 0.010f + 0.006f * std::sin(a)}, {0.010f * std::cos(a), -0.265f, 0.014f + 0.010f * std::sin(a)}},
                   [](float v) { return 0.0030f - 0.0014f * v; }, 4);
        }
        // Dark steel with a ridge in the middle, below the light.
        b.material(Material::kMetal);
        const auto edge = [](float v) { return (0.0230f - 0.0065f * v + 0.0030f * std::sin(v * 9.0f)) * std::sqrt(std::max(0.0f, 1.0f - std::pow(v, 9.0f))); };
        for (const float face : {-1.0f, 1.0f}) {
            b.sheet([&](float u, float v) {
                const float x = (u * 2.0f - 1.0f) * face;
                return Vec3{x * edge(v) * 0.62f, 0.140f + 0.900f * v, face * 0.0062f * (1.0f - std::fabs(x) * 0.55f) * (1.0f - 0.6f * v)};
            }, [&](float, float v) { return mix(mix(light, rgb(0x20222C), 0.70f), mix(light, rgb(0xFFFFFF), 0.5f), v * v); }, 4, 18);
        }
    });
    make(edge_, [&](MeshBuilder& b) {
        // Energy along both edges and in the signs on the blade.
        const Color hot = mix(light, rgb(0xFFFFFF), 0.55f);
        for (const float side : {-1.0f, 1.0f}) {
            for (const float face : {-1.0f, 1.0f}) {
                b.sheet([&](float u, float v) {
                    const float wide = (0.0230f - 0.0065f * v + 0.0030f * std::sin(v * 9.0f)) * std::sqrt(std::max(0.0f, 1.0f - std::pow(v, 9.0f)));
                    const float t = side * face > 0.0f ? u : 1.0f - u;
                    return Vec3{side * wide * (0.58f + 0.62f * t), 0.140f + 0.930f * v, face * 0.0036f * (1.0f - t) * (1.0f - 0.6f * v)};
                }, [&](float, float v) { return mix(light, hot, 0.35f + 0.5f * v); }, 2, 22, 0.0f, 0.95f);
                if (side > 0.0f) {
                    for (int i = 0; i < 6; ++i) {
                        const float y = 0.200f + 0.115f * static_cast<float>(i);
                        const float s = 0.0062f;
                        b.paintGlowing(hot);
                        const float z = face * 0.0074f;
                        const Vec3 p[4] = {{0.0f, y - s * 3.0f, z}, {s * face, y, z}, {0.0f, y + s * 3.0f, z}, {-s * face, y, z}};
                        b.quad(p[0], p[1], p[2], p[3]);
                    }
                }
            }
        }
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
    renderer.halo(edge_, place, light_, 0.050f);
}

void Hero::drawBlade(SceneRenderer& renderer, const Mat4& place, const Finish* finish) const {
    blade_.draw(renderer, place, finish);
    renderer.finishSparks(finish, LiveEffects::Around::kBlade, place, 1.0f, 0.0f, 1.0f);
}

void Hero::destroy() {
    file_.reset();
    head_.reset();
    mesh_.destroy();
    shade_.destroy();
    light_.destroy();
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
             Mat4::rotationX(pose.hipsLean + pose.flip) * Mat4::rotationZ(pose.roll);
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
                      (-0.045f * pose.kick * pose.push - 0.050f * pose.pump);
    // Changing the magazine lifts and turns the weapon.
    const Reload reload = reloadAt(pose);
    const float busy = reload.lift;
    const float down = (rifle ? 0.62f : 0.80f) * (1.0f - r) * (1.0f - busy);
    const float across = (rifle ? 0.95f : 0.35f) * (1.0f - r) * (1.0f - busy) - 0.55f * busy;
    const float swing = std::sin(std::fmin(1.0f, -reload.spin / 6.2831853f) * 3.14159f);
    // It comes up beside the head, where it can be seen from behind too.
    const Vec3 raised = joints.chest.transformPoint(rifle ? Vec3{-0.330f, 0.360f, 0.255f} : Vec3{-0.330f, 0.430f, 0.300f});
    const Vec3 forward = body.transformDirection({-0.10f * swing, 0.02f * swing, 0.14f * swing});
    const Vec3 lower = body.transformDirection({0.06f, -0.34f, -0.10f}) * pose.lower;
    // In a run the weapon swings from side to side with every step, and a little up and down.
    const float swinging = pose.stepping * (1.0f - r) * (1.0f - busy);
    const float beat = std::sin(pose.gait + 0.35f);
    const Vec3 sway = body.transformDirection({0.042f * beat, -0.018f + 0.024f * std::cos(pose.gait * 2.0f - 0.8f), 0.018f * std::cos(pose.gait * 2.0f)}) * swinging;
    return Mat4::translation(mix(mix(carried, aimed, r), raised, busy) + back + forward + lower + sway) * body *
           Mat4::rotationY(across + pose.spineTurn * (1.0f - r) + 0.17f * beat * swinging) *
           Mat4::rotationX(0.75f * pose.lower + down - pose.aimPitch * r - pose.kick * 0.07f * pose.push + 0.16f * pose.pump - reload.tip + reload.spin) *
           Mat4::rotationZ(reload.twist + 0.42f * pose.pump + 0.09f * beat * swinging);
}

// Bends an arm so that the hand reaches the target. pole says where the elbow points.
void reachFor(Vec3 shoulder, Vec3 target, Vec3 pole, Mat4* upper, Mat4* fore) {
    constexpr float kFore = 0.285f;
    const Vec3 way = target - shoulder;
    const float distance = std::fmin(std::fmax(length(way), 0.12f), kUpperArmLength + kFore - 0.004f);
    const Vec3 to = normalize(way);
    const Vec3 bend = normalize(pole - to * dot(pole, to), {0.0f, -1.0f, 0.0f});
    const float cosine = (kUpperArmLength * kUpperArmLength + distance * distance - kFore * kFore) /
                         (2.0f * kUpperArmLength * distance);
    const float along = std::fmin(1.0f, std::fmax(-1.0f, cosine));
    const Vec3 elbow = shoulder + (to * along + bend * std::sqrt(1.0f - along * along)) * kUpperArmLength;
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

SkirtAngles skirtOf(const HeroPose& pose) {
    SkirtAngles s;
    for (std::size_t side = 0; side < 2; ++side) {
        const float swing = pose.legSwing[side];
        const float shin = swing - pose.knee[side];  // forward is positive
        const float ahead = std::fmax(0.0f, swing);
        const float behind = std::fmax(0.0f, -swing);
        s.upper[side] = -std::fmin(1.55f, ahead * 1.05f + 0.02f);
        s.lower[side] = -std::fmax(std::fmin(1.5f, ahead * 0.40f), std::fmin(1.4f, shin));
        s.upper[2 + side] = std::fmin(1.1f, behind * 0.95f) - std::fmax(0.0f, ahead - 1.1f) * 0.8f;
        s.lower[2 + side] = std::fmin(1.35f, std::fmax(behind * 0.8f, -shin * 0.85f));
    }
    return s;
}

namespace {

// All bones of the body in the world, before the rest pose is taken away.
void softBones(std::array<Mat4, character::kBoneCount>& bones, const Mat4& place, const Joints& joints, const HeroPose& pose, float thickBack, float kneeRoom) {
    using namespace character;
    const auto bone = [&bones](int i) -> Mat4& { return bones[static_cast<std::size_t>(i)]; };
    // A calm wind moves everybody who has no springs, like in the lobby.
    Sway sway = pose.sway;
    const SkirtAngles skirt = skirtOf(pose);
    if (!sway.alive) {
        const float t = pose.seconds;
        for (std::size_t i = 0; i < Sway::kLinks; ++i) {
            const auto k = static_cast<float>(i);
            sway.hairBack[i] = 0.05f + pose.pace * (0.62f - 0.10f * k) + (0.018f + 0.022f * k) * std::sin(t * 1.25f - k * 0.85f) + 0.010f * k * std::sin(t * 2.3f + k);
            sway.hairSide[i] = (0.015f + 0.026f * k) * std::sin(t * 0.85f - k * 0.7f);
        }
        for (std::size_t i = 0; i < 4; ++i) {
            sway.skirt[i] = skirt.lower[i] + pose.pace * (i < 2 ? 0.10f : 0.50f) + 0.030f * std::sin(t * 1.4f + static_cast<float>(i) * 1.6f);
        }
    }
    const Mat4 yaw = turnOnly(place) * Mat4::rotationY(pose.spineTurn);
    // Hair cannot go into the back when the body leans forward.
    const float lean = std::remainder(pose.hipsLean + pose.spineLean + pose.flip, 6.2831853f);
    const Mat4 grow = Mat4::scaling({kHeadScale, kHeadScale, kHeadScale});
    const auto hang = [&](Vec3 at, float back, float side) { return Mat4::translation(at) * yaw * Mat4::rotationZ(side) * Mat4::rotationX(back) * grow; };
    const auto chain = [&](int first, int links, Vec3 root, float step, float least, float most, float amount, float push) {
        Vec3 at = joints.head.transformPoint(root);
        for (int i = 0; i < links; ++i) {
            const auto k = static_cast<std::size_t>(i);
            const float over = i == 0 ? 0.0f : push;
            const float angle = std::fmin(most, std::fmax(least + (i > 1 ? -0.12f : over), sway.hairBack[k] * amount));
            bone(first + i) = hang(at, angle, sway.hairSide[k] - pose.sideLean * 0.4f);
            at = bone(first + i).transformPoint({0.0f, -step, 0.0f});
        }
    };
    chain(kHair0, 4, kHairRoot, kHairStep, lean * 0.98f - 0.03f, 2.4f, 1.0f, thickBack * 2.2f);
    chain(kTail0, 4, kKnot, kTailStep, lean * 0.98f + 0.02f, 2.6f, 1.12f, thickBack * 1.8f);
    // The ribbon starts a little behind the knot.
    chain(kRibbon0, 3, kKnot + Vec3{0.0f, 0.0f, -0.028f}, kRibbonStep, lean * 0.98f + 0.06f, 2.8f, 1.35f, thickBack * 1.6f);
    for (int side = 0; side < 2; ++side) {
        const float sign = side == 0 ? 1.0f : -1.0f;
        const Vec3 root{kLockRoot.x * sign, kLockRoot.y, kLockRoot.z};
        const Vec3 at = joints.head.transformPoint(root);
        const float first = std::clamp(sway.hairBack[0] * 0.55f + std::fmin(lean, 0.0f), std::fmin(lean, 0.0f) - 0.1f, std::fmax(0.42f, lean * 0.6f));
        bone(kLockLeft0 + side * 2) = hang(at, first, sway.hairSide[0] * 0.7f);
        const float second = std::clamp(sway.hairBack[1] * 0.70f + std::fmin(lean, 0.0f), std::fmin(lean, 0.0f) - 0.1f, std::fmax(0.55f, lean * 0.7f));
        bone(kLockLeft1 + side * 2) = hang(bone(kLockLeft0 + side * 2).transformPoint({0.0f, -kLockStep, 0.0f}), second, sway.hairSide[1]);
        // A wide sleeve falls down from the arm.
        const Mat4& forearm = bone(kForearmLeft + side);
        const Vec3 down = normalize(forearm.transformDirection({0.0f, -1.0f, 0.0f}));
        const Vec3 falls = normalize(down * 0.45f + Vec3{0.0f, -0.62f, 0.0f} + yaw.transformDirection({0.0f, 0.0f, -0.35f * sway.hairBack[1]}), {0.0f, -1.0f, 0.0f});
        const Vec3 y = falls * -1.0f;
        const Vec3 ahead = normalize(forearm.transformDirection({0.0f, 0.0f, 1.0f}));
        const Vec3 z = normalize(ahead - y * dot(ahead, y), {0.0f, 0.0f, 1.0f});
        const Vec3 x = cross(y, z);
        Mat4 m = forearm;
        m.m[0] = x.x; m.m[1] = x.y; m.m[2] = x.z;
        m.m[4] = y.x; m.m[5] = y.y; m.m[6] = y.z;
        m.m[8] = z.x; m.m[9] = z.y; m.m[10] = z.z;
        bone(kSleeveLeft + side) = m;
    }
    // The skirt hangs from the belt by itself, but not when lying down.
    const float upright = -pose.hipsLean * 0.75f * (1.0f - smooth(0.7f, 1.2f, pose.hipsLean));
    const Mat4 belt = joints.hips * Mat4::rotationX(upright);
    for (std::size_t i = 0; i < 4; ++i) {
        const float out = i % 2 == 0 ? 0.03f : -0.03f;
        const float fly = i < 2 ? -kneeRoom * std::fmax(0.0f, std::fmin(1.2f, pose.legSwing[i])) : std::fmin(0.45f, pose.pace * 0.30f);
        const Mat4 upper = belt * Mat4::rotationX(skirt.upper[i] + fly) * Mat4::rotationZ(out);
        bone(kSkirtFrontLeft0 + static_cast<int>(i)) = upper;
        // Around its own upper edge, with the angle of the springs.
        bone(kSkirtFrontLeft1 + static_cast<int>(i)) = upper * Mat4::translation({0.0f, -kSkirtStep, 0.0f}) * Mat4::rotationX(sway.skirt[i] - skirt.upper[i] - fly);
    }
}

}  // namespace

Mat4 Hero::holdStaff(const Mat4& place, const Mat4& chest, const HeroPose& pose, std::array<Mat4, character::kBoneCount>& bones) const {
    using namespace character;
    // Where the fists of the statue are, seen from the chest.
    constexpr Vec3 kRight{-0.371f, 0.144f, 0.197f};
    constexpr Vec3 kLeft{0.360f, 0.324f, 0.168f};
    constexpr Vec3 kCenter{0.0f, 0.24f, 0.10f};
    const float hurry = std::fmin(1.0f, pose.pace * 1.1f);
    float turn = 0.0f;
    float tilt = 0.22f * hurry;
    Vec3 push{0.0f, -0.05f * hurry, 0.02f * hurry};
    if (pose.action == Action::kAttack) {
        // The end with the fire swings back, then to the front.
        const float t = std::clamp(pose.since / 0.30f, 0.0f, 1.0f);
        const float hit = smooth(0.18f, 0.62f, t);
        const float home = smooth(0.70f, 1.0f, t);
        turn = (-0.45f * smooth(0.0f, 0.18f, t) + 1.75f * hit) * (1.0f - home);
        tilt = -0.42f * hit * (1.0f - home);
        push = Vec3{0.05f, 0.08f, 0.14f} * (hit * (1.0f - home));
    } else if (pose.action == Action::kVictory) {
        push = {0.0f, 0.36f + 0.05f * std::sin(pose.seconds * 5.2f), 0.02f};
        tilt = 0.12f * std::sin(pose.seconds * 2.6f);
    } else if (pose.action == Action::kJump) {
        push = {0.0f, 0.10f, 0.03f};
    } else {
        push.y += 0.010f * std::sin(pose.seconds * 1.7f) + 0.018f * pose.stepping * std::cos(pose.gait * 2.0f - 0.8f);
        tilt += 0.10f * pose.stepping * std::sin(pose.gait + 0.35f);
    }
    const Mat4 grip = chest * Mat4::translation(kCenter + push) * Mat4::rotationY(turn) * Mat4::rotationZ(tilt) * Mat4::translation(kCenter * -1.0f);
    const Vec3 right = grip.transformPoint(kRight);
    const Vec3 left = grip.transformPoint(kLeft);
    const float apart = length(right - left);
    const Vec3 axis = normalize(right - left);
    const Mat4 body = turnOnly(place);
    for (int side = 0; side < 2; ++side) {
        const float sign = side == 0 ? 1.0f : -1.0f;
        const Vec3 shoulder = chest.transformPoint({shoulder_ * sign, 0.385f, 0.0f});
        Vec3 target = side == 1 ? right : left;
        if (side == 0) {
            // This hand slides along the staff to a place that it can reach.
            for (int i = 0; i < 6 && length(target - shoulder) > 0.52f; ++i) {
                target = target + axis * (apart * 0.12f);
            }
        }
        Mat4 upper;
        Mat4 fore;
        reachFor(shoulder, target, body.transformDirection(side == 1 ? Vec3{-0.9f, -0.45f, -0.75f} : Vec3{0.6f, -0.75f, -0.8f}), &upper, &fore);
        // The fist closes around the staff, with the thumb to the inside.
        const Vec3 y{fore.m[4], fore.m[5], fore.m[6]};
        const Vec3 thumb = axis * sign;
        const Vec3 z = normalize(thumb - y * dot(thumb, y), {0.0f, 0.0f, 1.0f});
        const Vec3 x = cross(y, z);
        fore.m[0] = x.x; fore.m[1] = x.y; fore.m[2] = x.z;
        fore.m[8] = z.x; fore.m[9] = z.y; fore.m[10] = z.z;
        bones[static_cast<std::size_t>(kUpperArmLeft + side)] = upper;
        bones[static_cast<std::size_t>(kForearmLeft + side)] = fore;
    }
    const Vec3 ahead = body.transformDirection({0.0f, 0.0f, 1.0f});
    const Vec3 z = normalize(ahead - axis * dot(ahead, axis), {0.0f, 1.0f, 0.0f});
    const Vec3 x = cross(axis, z);
    Mat4 staff = Mat4::translation(right);
    staff.m[0] = x.x; staff.m[1] = x.y; staff.m[2] = x.z;
    staff.m[4] = axis.x; staff.m[5] = axis.y; staff.m[6] = axis.z;
    staff.m[8] = z.x; staff.m[9] = z.y; staff.m[10] = z.z;
    return staff;
}

// A small fire burns at the end of the staff. A blow throws it forward.
void Hero::staffFire(SceneRenderer& renderer, const Mat4& staff, const HeroPose& pose) const {
    if (renderer.drawingShadows()) {
        return;
    }
    const float t = renderer.seconds();
    const Vec3 end = staff.transformPoint({0.0f, 0.60f, 0.0f});
    const bool blow = pose.action == character::Action::kAttack;
    const float hit = blow ? std::clamp((pose.since - 0.08f) / 0.20f, 0.0f, 1.0f) : 0.0f;
    const Vec3 way = normalize(staff.transformDirection({0.0f, 1.0f, 0.0f}));
    const Vec3 pull = blow ? way * (0.9f * hit) : Vec3{0.0f, 0.20f, 0.0f};
    // Real tongues of fire that lick up and tear off.
    const int tongues = renderer.quality() == 0 ? 2 : 4;
    for (int i = 0; i < tongues; ++i) {
        const auto k = static_cast<float>(i);
        const float life = t * 1.5f + k / static_cast<float>(tongues);
        const float v = life - std::floor(life);
        Cloud c;
        c.at = end + Vec3{std::sin(k * 2.4f + t * 3.0f) * 0.020f, 0.02f + 0.13f * v, std::cos(k * 2.4f + t * 2.6f) * 0.020f} + pull * (0.5f * v);
        c.size = 0.085f + 0.035f * v + 0.10f * hit;
        c.heat = 1.0f - 0.60f * v;
        c.cover = std::fmin(1.0f, v * 5.0f) * (1.0f - v) * 1.1f;
        c.seed = k * 0.37f + std::floor(life) * 0.71f;
        c.shade = 0.10f;
        c.tail = pull * (0.6f + 0.6f * v);
        c.flow = 1.6f;
        renderer.cloud(c);
    }
    const int count = (renderer.quality() == 0 ? 4 : 9) + (blow ? 14 : 0);
    for (int i = 0; i < count; ++i) {
        const auto k = static_cast<float>(i);
        const float life = t * (0.8f + 0.13f * static_cast<float>(i % 5)) + k * 0.377f;
        const float v = life - std::floor(life);
        const float a = k * 2.4f + std::floor(life) * 1.7f;
        Vec3 fly{std::sin(a + v * 3.0f) * 0.25f, 0.9f, std::cos(a + v * 2.0f) * 0.25f};
        Spark s;
        s.at = end + Vec3{std::sin(a) * 0.04f, 0.02f, std::cos(a) * 0.04f} + fly * (0.50f * v);
        if (i >= 9 && blow) {
            fly = way * 3.0f + Vec3{std::sin(a), std::cos(a * 1.3f), std::cos(a)} * 0.6f;
            s.at = end + fly * (0.32f * hit * (0.3f + 0.7f * std::fabs(std::sin(k * 5.1f))));
        }
        s.color = mix(Vec3{1.0f, 0.70f, 0.28f}, Vec3{1.0f, 0.18f, 0.03f}, v);
        s.shape = static_cast<float>(i % 2 == 0 ? Spark::Shape::kStreak : Spark::Shape::kEmber);
        s.size = 0.045f * (1.0f - 0.5f * v);
        s.turn = renderer.turnOf(fly);
        s.light = std::fmin(1.0f, v * 6.0f) * (1.0f - v) * (0.7f + 0.3f * std::sin(t * 23.0f + k * 5.0f));
        renderer.spark(s);
    }
}

void Hero::magic(SceneRenderer& renderer, const Mat4& place, const HeroPose& pose, const Skins& skins, const Mat4* weapon, float reach, const Finish* finish) const {
    if (renderer.drawingShadows() || pose.magic <= 0.0f) {
        return;
    }
    const float t = renderer.seconds();
    const auto chance = [](int i, float k) {
        const float v = std::sin(static_cast<float>(i) * 12.9898f + k * 78.233f) * 43758.547f;
        return v - std::floor(v);
    };
    // A skin of a high quality brings its own color and more of it.
    const bool dressed = skins.outfit != nullptr && skins.outfit->pattern != Pattern::kNone;
    const int rank = dressed ? static_cast<int>(skins.outfit->quality) : 0;
    const Vec3 color = dressed && rank > 0 ? mix(energy_, skins.outfit->light.toVec3(), 0.65f) : energy_;
    const float amount = pose.magic * (renderer.quality() == 0 ? 0.5f : 1.0f);
    const int count = static_cast<int>(amount * static_cast<float>(16 + rank * 9));
    const bool soft = magic_ == Spark::Shape::kPetal || magic_ == Spark::Shape::kSnow;
    // Energy like slow fire: a low mist around the feet, and tongues that climb up behind the body.
    const int wisps = renderer.quality() == 0 ? 0 : 3 + rank;
    for (int i = 0; i < wisps + (wisps > 0 ? 4 : 0); ++i) {
        const bool mist = i >= wisps;
        const float life = t * (mist ? 0.16f : 0.42f) + chance(i, 21.0f);
        const float round = std::floor(life);
        const float v = life - round;
        const int seed = i * 23 + static_cast<int>(round) % 983;
        const float a = mist ? chance(seed, 22.0f) * 6.2831853f + 0.8f * v : 3.14159f + (chance(seed, 22.0f) - 0.5f) * 3.4f;
        const float r = mist ? 0.30f + 0.34f * v : 0.24f + 0.10f * chance(seed, 23.0f);
        Cloud c;
        c.at = place.transformPoint({std::sin(a) * r, mist ? 0.10f + 0.05f * v : 0.10f + 1.05f * v, std::cos(a) * r});
        c.size = mist ? 0.24f + 0.16f * v : 0.13f + 0.05f * chance(seed, 24.0f);
        c.heat = mist ? 0.34f : 0.50f;
        c.cover = std::sin(v * 3.14159f) * std::fmin(1.0f, pose.magic) * (mist ? 0.30f : 0.42f);
        c.seed = chance(seed, 25.0f) + v * 0.05f;
        c.color = color;
        c.energy = 1.0f;
        c.tail = mist ? Vec3{} : Vec3{0.05f * std::sin(t * 1.7f + a), 0.42f, 0.05f * std::cos(t * 1.4f + a)};
        c.flow = mist ? 0.15f : 0.9f;
        renderer.cloud(c);
    }
    for (int i = 0; i < count; ++i) {
        // Everything follows from the time, so nothing must be kept or updated.
        const float speed = 0.10f + 0.10f * chance(i, 1.0f);
        const float life = t * speed + chance(i, 2.0f);
        const float round = std::floor(life);
        const float v = life - round;
        const int seed = i * 31 + static_cast<int>(round) % 997;
        // The warm air carries it in curls, not on a straight way.
        const float curl = v * 9.0f + chance(seed, 8.0f) * 6.3f;
        const float a = chance(seed, 3.0f) * 6.2831853f + (soft ? 1.6f : 2.6f) * v * (i % 2 == 0 ? 1.0f : -0.6f) + 0.22f * std::sin(curl);
        const float r = 0.34f + 0.34f * chance(seed, 4.0f) + 0.10f * v + 0.05f * std::cos(curl * 1.3f);
        const float y = soft ? 1.95f - 1.9f * v : 0.05f + 1.9f * v;
        Spark s;
        s.at = place.transformPoint({std::sin(a) * r, y, std::cos(a) * r});
        s.color = i % 5 == 0 ? mix(color, {1.0f, 1.0f, 1.0f}, 0.35f) : color;
        const bool grain = i % 3 != 0 || magic_ == Spark::Shape::kStar;
        s.shape = static_cast<float>(grain && !soft ? Spark::Shape::kEmber : magic_ == Spark::Shape::kStar ? Spark::Shape::kEmber : magic_);
        const bool ember = s.shape == static_cast<float>(Spark::Shape::kEmber);
        s.size = (ember ? 0.030f : 0.050f) * (0.45f + 0.85f * chance(seed, 5.0f));
        s.turn = chance(seed, 6.0f) * 6.3f + t * (chance(seed, 7.0f) - 0.5f) * 2.4f;
        // Embers glow up and fade as the air moves over them.
        const float flicker = ember ? 0.55f + 0.45f * std::sin(t * (7.0f + 9.0f * chance(i, 9.0f)) + static_cast<float>(i) * 2.1f) : 0.9f;
        s.light = std::sin(v * 3.14159f) * std::fmin(1.0f, amount * 1.4f) * flicker;
        renderer.spark(s);
    }
    if (weapon == nullptr) {
        return;
    }
    // Along the weapon, from the hand to its end.
    const int level = finish != nullptr && finish->pattern != Pattern::kNone ? static_cast<int>(finish->quality) : -1;
    const bool blade = reach < 0.0f;
    const int lights = blade ? 8 + std::max(level, 0) * 4 : level >= static_cast<int>(Quality::kEpic) ? 3 + level * 4 : 0;
    const Vec3 light = level > 0 ? finish->light.toVec3() : energy_;
    for (int i = 0; i < static_cast<int>(static_cast<float>(lights) * std::fmin(1.0f, amount + 0.3f)); ++i) {
        const float life = t * (0.55f + 0.5f * chance(i, 11.0f)) + chance(i, 12.0f);
        const float round = std::floor(life);
        const float v = life - round;
        const int seed = i * 17 + static_cast<int>(round) % 991;
        const float along = chance(seed, 13.0f);
        const Vec3 wild{chance(seed, 14.0f) - 0.5f, chance(seed, 15.0f) - 0.5f, chance(seed, 16.0f) - 0.5f};
        const Vec3 on = blade ? Vec3{0.0f, 0.16f + 0.88f * along, 0.0f} : Vec3{0.0f, 0.02f, -0.15f + (reach + 0.15f) * along};
        Spark s;
        s.at = weapon->transformPoint(on + wild * (0.05f + 0.10f * v)) + Vec3{0.0f, 0.10f * v, 0.0f};
        s.color = light;
        s.shape = static_cast<float>(Spark::Shape::kEmber);
        s.size = 0.016f + 0.030f * chance(seed, 17.0f);
        s.light = std::sin(v * 3.14159f) * std::fmin(1.0f, amount + 0.3f) * (0.6f + 0.4f * std::sin(t * 19.0f + static_cast<float>(i) * 3.0f));
        renderer.spark(s);
    }
}

void Hero::draw(SceneRenderer& renderer, const Mat4& stand, const HeroPose& pose,
                const GearModels* gear, const Skins* skins, bool inMatch) const {
    const Mat4 place = pose.spin == 0.0f ? stand : stand * Mat4::rotationY(pose.spin);
    const Joints joints = jointsOf(place, pose);
    const Mat4& hips = joints.hips;
    const Mat4& chest = joints.chest;
    const bool far = detail_ == 0;
    std::array<Mat4, character::kBoneCount> bones;
    bones[character::kHips] = hips;
    bones[character::kChest] = chest;
    bones[character::kHead] = joints.head;
    static const Skins kPlain;
    const Skins& skin = skins != nullptr ? *skins : kPlain;
    // Draws something with a finish on it.
    const auto dressed = [&](const Finish* finish, const Mesh& mesh, const Mat4& at) {
        renderer.finish(finish);
        renderer.mesh(mesh, at);
        renderer.finish(nullptr);
    };
    const bool armed = gear != nullptr && pose.held != HeroPose::Held::kNothing;
    Mat4 weapon = Mat4::identity();
    Mat4 second = Mat4::identity();
    Reload reload;
    if (armed) {
        const bool rifle = pose.held == HeroPose::Held::kRifle;
        weapon = weaponPlace(place, joints, pose);
        const Gun& gun = gunOf(pose.gun);
        const Finish* finish = skin.guns[static_cast<std::size_t>(pose.gun)];
        const Finish* coat = GearModels::paintOf(pose.gun, finish);
        renderer.finishPower(pose.kick);
        const bool apart = gun.magazine > 0 && gun.ammo != Ammo::kNone;
        const bool fromFile = GearModels::fromFile(pose.gun, finish);
        if (fromFile) {
            reload = far ? Reload{} : reloadAt(pose);
            const Mat4 in = weapon * reload.magazinePlace;
            const Mat4 fallen = weapon * reload.droppedPlace;
            gear->drawFile(renderer, finish, weapon, far || reload.magazine ? &in : nullptr, !far && reload.dropped ? &fallen : nullptr, pose.sight <= 0, 2 - detail_, far ? 0.0f : 1.0f, pose.kick);
        } else if (far || !apart) {
            dressed(coat, gear->gun(pose.gun, finish), weapon);
        } else {
            reload = reloadAt(pose);
            dressed(coat, gear->gunBody(pose.gun, finish), weapon);
            const Mesh& magazine = gear->gunMagazine(pose.gun, finish);
            if (reload.magazine) {
                dressed(coat, magazine, weapon * reload.magazinePlace);
            }
            if (reload.dropped) {
                dressed(coat, magazine, weapon * reload.droppedPlace);
            }
        }
        if (rifle && !far && !(fromFile && pose.sight == 0 && GearModels::ownSight(finish)) && (pose.sight >= 0 && (pose.sight > 0 || takesScope(pose.gun)))) {
            renderer.mesh((*gear)[pose.sight == 0 ? Gear::kHolo
                                                  : static_cast<Gear>(static_cast<int>(Gear::kScope2) + pose.sight - 1)],
                          weapon);
        }
        if (pose.gun == kDualId) {
            second = weapon * Mat4::translation({0.21f, 0.0f, 0.0f});
            if (fromFile) {
                gear->drawFile(renderer, finish, second, &second, nullptr, true, 2 - detail_, 0.0f, 0.0f);
            } else {
                dressed(finish, gear->gun(pose.gun), second);
            }
        }
        if (!far) {
            GearModels::dragon(renderer, pose.gun, finish, weapon, pose.kick);
            renderer.finishSparks(finish, LiveEffects::Around::kGun, weapon, gun.muzzle, pose.kick, 1.0f);
        }
        renderer.finishPower(0.0f);
        if (skin.charm > 0 && !far) {
            // Hangs from the front of the weapon and swings.
            const Vec3 at = weapon.transformPoint({-0.030f, -0.005f, std::fmin(0.22f, gun.muzzle * 0.45f)});
            renderer.mesh(gear->charm(skin.charm), Mat4::translation(at) * turnOnly(place) * Mat4::rotationZ(std::sin(pose.breath * 2.6f) * 0.16f + pose.roll) *
                                                       Mat4::rotationX(pose.kick * 0.5f + pose.spineLean * 0.4f));
        }
    }

    Mat4 rightHand = Mat4::identity();
    const auto keep = [&bones](int bone, const Mat4& at) { bones[static_cast<std::size_t>(bone)] = at; };
    for (int side = 0; side < 2; ++side) {
        const float sign = side == 0 ? 1.0f : -1.0f;
        const Vec3 joint{shoulder_ * sign, 0.385f, 0.0f};
        Mat4 upperArm = chest * Mat4::translation(joint) * Mat4::rotationX(-pose.armSwing[side]) *
                        Mat4::rotationZ(pose.armOut[side] * sign);
        if (pose.twist[side] != 0.0f) {
            upperArm = upperArm * Mat4::rotationY(pose.twist[side] * sign);
        }
        Mat4 forearm = upperArm * Mat4::translation({0.0f, -kUpperArmLength, 0.0f}) *
                       Mat4::rotationX(-pose.elbow[side]);
        if (armed) {
            const bool rifle = pose.held == HeroPose::Held::kRifle;
            Vec3 grip{-0.012f, -0.035f, -0.015f};
            if (side == 0) {
                grip = far ? (rifle ? GearModels::kRifleFront : Vec3{0.026f, -0.045f, 0.004f}) : reload.hand;
            }
            const Vec3 out = turnOnly(place).transformDirection({0.75f * sign, -1.0f, -0.15f});
            if (pose.draw > 0.0f && side == 1 && gunOf(pose.gun).shot == Shot::kArrow) {
                grip.z -= 0.16f * pose.draw;  // pulls the string
            }
            Vec3 target = weapon.transformPoint(grip);
            if (side == 0 && pose.gun == kDualId) {
                target = second.transformPoint({-0.012f, -0.035f, -0.015f});
            }
            if (side == 0 && !far) {
                target = mix(target, chest.transformPoint({0.20f, -0.02f, 0.10f}), reload.belt);
            }
            reachFor(chest.transformPoint(joint), target, out, &upperArm, &forearm);
        } else if (pose.gripping) {
            const Vec3 out = turnOnly(place).transformDirection({0.9f * sign, -0.7f, -0.2f});
            reachFor(chest.transformPoint(joint), place.transformPoint(pose.grip[side]), out, &upperArm, &forearm);
        }
        keep(character::kUpperArmLeft + side, upperArm);
        keep(character::kForearmLeft + side, forearm);
        if (side == 1) {
            rightHand = forearm * Mat4::translation({0.0f, -0.300f, 0.012f});
        }
        const Mat4 thigh = hips * Mat4::translation({0.092f * sign, -0.030f, 0.0f}) *
                           Mat4::rotationX(-pose.legSwing[side]) *
                           Mat4::rotationZ(pose.legOut[side] * sign);
        const Mat4 shin = thigh * Mat4::translation({0.0f, -kThighLength, 0.0f}) *
                          Mat4::rotationX(pose.knee[side]);
        keep(character::kThighLeft + side, thigh);
        keep(character::kShinLeft + side, shin);
        keep(character::kFootLeft + side, shin * Mat4::translation({0.0f, -kShinLength, 0.0f}) * Mat4::rotationX(-pose.ankle[side]));
    }
    // A hero from a file may have an own staff. It is in both hands, or on the back.
    const bool rigged = file_ != nullptr && file_->rigged();
    const bool ownStaff = rigged && file_->hasStaff();
    const bool ownSword = rigged && file_->hasSword() && firstBlade_;
    // Guns take the place of the sword. It is in the hand or on the back.
    const bool bladeSeen = !(far || armed || (ownStaff && firstBlade_) || pose.rifleOnBack || pose.melee != kFistsId || pose.gripping || (pose.pack > 0 && !pose.bladeInHand));
    const Mat4 blade = pose.bladeInHand ? rightHand * Mat4::rotationZ(2.72f) * Mat4::rotationX(0.30f)
                                        : chest * Mat4::translation({-0.16f, 0.42f, -0.175f}) * Mat4::rotationZ(3.14159f - 0.62f);
    const bool mayStaff = ownStaff && firstBlade_ && !armed && pose.melee == kFistsId;
    using character::Action;
    const bool busy = pose.dancing || pose.gripping || pose.inHand >= 0 || (pose.action == Action::kFall && !pose.jumping) || pose.action == Action::kSwim || pose.action == Action::kRide || pose.action == Action::kProne ||
                      pose.action == Action::kDeath || (pose.action == Action::kAttack && pose.held != HeroPose::Held::kNothing);
    Mat4 staff = Mat4::identity();
    bool staffSeen = false;
    if (mayStaff && !busy) {
        staff = holdStaff(place, chest, pose, bones);
        staffSeen = true;
    } else if (mayStaff && pose.pack == 0 && !pose.rifleOnBack) {
        staff = chest * Mat4::translation({-0.10f, 0.26f, -0.20f}) * Mat4::rotationZ(0.62f);
        staffSeen = true;
    }
    // Hair stays behind a backpack or a weapon.
    softBones(bones, place, joints, pose, pose.pack > 0 ? 0.16f : pose.rifleOnBack ? 0.08f : 0.0f, rigged ? 0.14f : 0.0f);
    character::CharacterLook look = look_;
    look.face = pose.face;
    look.finish = skin.outfit;
    if (skin.outfit != nullptr && skin.outfit->pattern != Pattern::kNone) {
        // The better the skin, the more light flows around the body.
        look.aura = skin.outfit->light.toVec3() * (0.12f + 0.16f * static_cast<float>(skin.outfit->quality));
    } else if (detail_ > 1) {
        look.aura = energy_ * 0.10f;
    }
    if (rigged) {
        look.dyed = 0.0f;
        file_->drawRigged(renderer, bones, staffSeen ? &staff : ownSword && bladeSeen ? &blade : nullptr, look, renderer.drawingShadows() ? 2 : inMatch && renderer.quality() < 2 ? std::max(1, 2 - detail_) : 2 - detail_);
        if (staffSeen) {
            staffFire(renderer, staff, pose);
        }
    } else if (file_ == nullptr) {
        if (head_ != nullptr) {
            character::CharacterLook own = look;
            own.finish = nullptr;
            head_->drawRigged(renderer, bones, nullptr, own, renderer.drawingShadows() ? 2 : inMatch ? std::max(1, 2 - detail_) : 2 - detail_);
        }
        for (std::size_t i = 0; i < character::kBoneCount; ++i) {
            bones[i] = bones[i] * rest_.inverse[i];
        }
        renderer.character(renderer.drawingShadows() && !shade_.empty() ? shade_ : inMatch && !light_.empty() ? light_ : mesh_, bones, look, far);
    } else {
        file_->draw(renderer, place, pose.before, pose.action, pose.since, pose.seconds, 2 - detail_);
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
        const Finish* finish = skin.guns[static_cast<std::size_t>(pose.melee)];
        const Mat4 at = rightHand * Mat4::rotationX(1.15f);
        dressed(finish, gear->gun(pose.melee), at);
        if (!far) {
            GearModels::dragon(renderer, pose.melee, finish, at);
        }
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
        const Finish* finish = skin.guns[static_cast<std::size_t>(pose.backGun)];
        const Mat4 at = chest * Mat4::translation({0.03f, 0.18f, behind}) * Mat4::rotationZ(-0.55f) * Mat4::rotationX(-1.5707963f) * Mat4::rotationZ(1.5707963f);
        if (GearModels::fromFile(pose.backGun, finish)) {
            gear->drawFile(renderer, finish, at, &at, nullptr, true, 2 - detail_, far ? 0.0f : 0.8f, 0.0f);
        } else {
            dressed(GearModels::paintOf(pose.backGun, finish), gear->gun(pose.backGun, finish), at);
        }
    }
    if (!far && pose.magic > 0.0f) {
        renderer.finishSparks(skin.outfit, LiveEffects::Around::kBody, place, 1.85f, 0.0f, pose.magic);
    }
    if (!far && armed) {
        magic(renderer, place, pose, skin, &weapon, gunOf(pose.gun).muzzle, skin.guns[static_cast<std::size_t>(pose.gun)]);
    }
    if (!bladeSeen) {
        if (!far && !armed) {
            magic(renderer, place, pose, skin, nullptr, 0.0f, nullptr);
        }
        return;
    }
    if (!ownSword) {
        blade_.draw(renderer, blade, skin.blade);
    }
    if (!far) {
        renderer.finishSparks(skin.blade, LiveEffects::Around::kBlade, blade, 1.0f, 0.0f, std::fmax(0.6f, pose.magic));
    }
    magic(renderer, place, pose, skin, &blade, -1.0f, skin.blade);
}

}  // namespace totoyo
