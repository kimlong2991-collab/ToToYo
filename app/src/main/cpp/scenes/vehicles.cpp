#include "scenes/vehicles.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace totoyo {
namespace {

constexpr float kPi = 3.14159265f;
const Color kPaintColors[VehicleModels::kPaints] = {rgb(0xE2502F), rgb(0x2F7FD6), rgb(0xE9B42C), rgb(0x3FA36B)};
const Color kBlack = rgb(0x1C1E24);
const Color kDark = rgb(0x30343E);
const Color kSteel = rgb(0x9AA2B0);

void bar(MeshBuilder& b, const std::vector<Vec3>& points, float radius, int sides = 8) {
    b.tube(points, [radius](float) { return radius; }, sides);
}

// Half width, keel and edge of the hull from the back (0) to the bow (1).
float hullWide(float t) { return 0.76f * std::pow(std::max(0.0f, 1.0f - std::pow(std::fabs(t - 0.40f) / 0.62f, 2.6f)), 0.62f) + 0.03f; }
float hullKeel(float t) { return -0.36f + 0.10f * std::pow(1.0f - t, 4.0f) + 1.25f * std::pow(t, 7.0f); }
float hullEdge(float t) { return 0.36f + 0.20f * std::pow(1.0f - t, 3.0f) + 1.02f * std::pow(t, 5.0f); }
float hullAlong(float t) { return -3.45f + 7.20f * t; }

// A slim Mekong boat: painted planks, a raised bow with ribbons and eyes, and a round roof of mats.
void boat(MeshBuilder& b, Color paint) {
    const Color wood = rgb(0x9A6236);
    const Color light = rgb(0xC08A52);
    const Color cream = rgb(0xF4E6C2);
    b.material(Material::kWood);
    const auto skin = [](float t, float u, float in) {
        // u goes from the left edge around the keel to the right edge.
        const float a = (u - 0.5f) * 3.1415927f;
        const float w = std::max(0.02f, hullWide(t) - in);
        const float low = hullKeel(t) + in;
        const float high = hullEdge(t);
        const float round = std::pow(std::fabs(std::cos(a)), 0.62f);
        return Vec3{-std::sin(a) * w, high + (low - high) * round, hullAlong(t)};
    };
    b.sheet([&](float u, float v) { return skin(v, u, 0.0f); }, [&](float u, float v) {
        const float side = std::fabs(u - 0.5f) * 2.0f;
        return side > 0.86f ? paint : side > 0.76f ? cream : side > 0.52f ? mix(paint, rgb(0x101820), 0.28f) : mix(wood, rgb(0x2A1A10), v < 0.04f ? 0.5f : 0.25f);
    }, 26, 30);
    b.sheet([&](float u, float v) { return skin(v, 1.0f - u, 0.055f); }, [&](float, float v) { return std::fmod(v * 15.0f, 1.0f) < 0.12f ? mix(light, wood, 0.8f) : light; }, 18, 30);
    // Closed back.
    b.paint(mix(paint, rgb(0x101820), 0.15f));
    b.box({0.0f, 0.13f, -3.42f}, {hullWide(0.0f) * 1.86f, 0.78f, 0.07f}, 1.04f);
    // The edge.
    for (const float s : {-1.0f, 1.0f}) {
        std::vector<Vec3> line;
        for (int i = 0; i <= 18; ++i) {
            const float t = static_cast<float>(i) / 18.0f;
            line.push_back({s * hullWide(t), hullEdge(t) + 0.02f, hullAlong(t)});
        }
        b.paint(light);
        bar(b, line, 0.040f, 6);
        // The eyes find the way in the fog.
        const float t = 0.86f;
        b.paint(cream);
        b.ball({s * (hullWide(t) + 0.005f), hullEdge(t) - 0.20f, hullAlong(t)}, {0.045f, 0.105f, 0.17f}, 12, 8);
        b.paint(kBlack);
        b.ball({s * (hullWide(t) + 0.035f), hullEdge(t) - 0.20f, hullAlong(t) + 0.03f}, {0.030f, 0.060f, 0.075f}, 10, 6);
    }
    // Floor boards, benches, and nets with a basket.
    // They lie above the water line, or the river would be seen inside.
    for (int i = 0; i < 20; ++i) {
        const float t0 = 0.005f + 0.86f * static_cast<float>(i) / 20.0f;
        const float t1 = 0.005f + 0.86f * static_cast<float>(i + 1) / 20.0f;
        const float a = hullWide(t0) - 0.02f;
        const float c = hullWide(t1) - 0.02f;
        const float y = 0.10f;
        b.paint(i % 2 == 0 ? wood : mix(wood, light, 0.35f));
        b.quad({-a, y, hullAlong(t0)}, {-c, y, hullAlong(t1)}, {c, y, hullAlong(t1)}, {a, y, hullAlong(t0)});
        b.quad({a, y, hullAlong(t0)}, {c, y, hullAlong(t1)}, {-c, y, hullAlong(t1)}, {-a, y, hullAlong(t0)});
    }
    b.paint(light);
    for (const float z : {-2.15f, -0.85f, 0.35f, 1.45f}) {
        const float t = (z + 3.45f) / 7.20f;
        b.box({0.0f, 0.32f, z}, {hullWide(t) * 1.92f, 0.055f, 0.34f});
    }
    b.material(Material::kCloth);
    b.paint(rgb(0x4E7A6A));
    b.ball({0.05f, 0.16f, 2.05f}, {0.36f, 0.20f, 0.30f}, 14, 8);
    b.paint(rgb(0xC9A25A));
    b.cylinder({-0.12f, 0.10f, 0.90f}, 0.34f, 0.17f, 0.24f, 14);
    // Roof of mats on thin posts.
    b.material(Material::kWood);
    b.paint(wood);
    for (const float s : {-1.0f, 1.0f}) {
        for (const float z : {-1.35f, -0.25f, 0.85f}) {
            bar(b, {{s * 0.70f, 0.30f, z}, {s * 0.74f, 1.46f, z}}, 0.022f, 6);
        }
        bar(b, {{s * 0.74f, 1.46f, -1.50f}, {s * 0.74f, 1.46f, 1.00f}}, 0.022f, 6);
    }
    b.material(Material::kCloth);
    b.sheet([](float u, float v) {
        const float a = (u - 0.5f) * 2.5f;
        return Vec3{-std::sin(a) * 0.84f, 1.26f + std::cos(a) * 0.62f, -1.62f + 2.74f * v};
    }, [&](float, float v) { return std::fmod(v * 7.0f, 1.0f) < 0.5f ? rgb(0xD9B878) : mix(rgb(0xD9B878), paint, 0.55f); }, 14, 14, 0.03f);
    // Ribbons on the bow.
    constexpr uint32_t kRibbons[] = {0xD8342E, 0xF2C230, 0x2E66C8};
    for (int i = 0; i < 3; ++i) {
        b.paint(rgb(kRibbons[i]));
        const float t = 0.925f - 0.022f * static_cast<float>(i);
        b.box({0.0f, (hullEdge(t) + hullKeel(t)) * 0.5f + 0.02f, hullAlong(t)}, {hullWide(t) * 2.0f + 0.05f, hullEdge(t) - hullKeel(t) + 0.10f, 0.13f});
    }
    b.paint(rgb(0xD8342E));
    b.box({0.12f, hullEdge(0.92f) - 0.10f, hullAlong(0.92f) - 0.22f}, {0.05f, 0.62f, 0.16f}, 0.4f);
}

// The engine on its post, with the long shaft behind it and the handle in front. The post is the origin.
void boatTail(MeshBuilder& b) {
    b.material(Material::kMetal);
    b.paint(kDark);
    b.cylinder({0.0f, -0.20f, 0.0f}, 0.36f, 0.05f, 0.05f, 10);
    b.paint(rgb(0xB8342C));
    b.box({0.0f, 0.30f, -0.02f}, {0.34f, 0.28f, 0.44f}, 0.9f);
    b.paint(kSteel);
    b.box({0.0f, 0.48f, 0.02f}, {0.24f, 0.10f, 0.26f});
    b.cylinder({0.13f, 0.40f, 0.10f}, 0.34f, 0.028f, 0.028f, 8);
    b.paint(kBlack);
    b.cylinder({-0.10f, 0.52f, -0.08f}, 0.10f, 0.09f, 0.08f, 12);
    b.paint(kSteel);
    bar(b, {{0.0f, 0.22f, -0.20f}, {0.0f, -0.42f, -2.55f}}, 0.030f, 8);
    b.paint(kDark);
    bar(b, {{0.0f, 0.30f, 0.20f}, {0.0f, 0.36f, 0.62f}, {0.0f, 0.40f, 0.98f}}, 0.020f, 8);
    b.paint(kBlack);
    bar(b, {{0.0f, 0.40f, 0.86f}, {0.0f, 0.42f, 1.06f}}, 0.030f, 8);
}

void boatScrew(MeshBuilder& b) {
    b.material(Material::kMetal);
    b.paint(kSteel);
    for (int i = 0; i < 3; ++i) {
        b.place(Mat4::rotationZ(static_cast<float>(i) * 2.0943951f) * Mat4::translation({0.0f, 0.10f, 0.0f}) * Mat4::rotationY(0.6f));
        b.box({}, {0.09f, 0.20f, 0.02f}, 0.6f);
    }
    b.place(Mat4::identity());
}

// Only seen when the file of the turtle is damaged: a round shell with a head and six legs.
void simpleTurtle(MeshBuilder& b) {
    b.material(Material::kPlain);
    b.paint(rgb(0x6B7A3A));
    b.ball({0.0f, 0.95f, 0.0f}, {1.15f, 0.62f, 1.55f}, 20, 14);
    b.paint(rgb(0xB99A5C));
    b.ball({0.0f, 1.05f, 1.75f}, {0.34f, 0.30f, 0.42f}, 14, 10);
    for (const float x : {-0.95f, 0.95f}) {
        for (const float z : {-1.05f, 0.0f, 1.05f}) {
            b.ball({x, 0.38f, z}, {0.24f, 0.40f, 0.28f}, 10, 8);
        }
    }
}

// A direction in the world, seen from a place without uneven scaling.
Vec3 turnBack(const Mat4& m, Vec3 v) {
    const Vec3 x{m.m[0], m.m[1], m.m[2]}, y{m.m[4], m.m[5], m.m[6]}, z{m.m[8], m.m[9], m.m[10]};
    return {dot(x, v) / dot(x, x), dot(y, v) / dot(y, y), dot(z, v) / dot(z, z)};
}

// Turns one direction into another one.
Mat4 turnBetween(Vec3 from, Vec3 to) {
    from = normalize(from);
    to = normalize(to);
    const Vec3 axis = cross(from, to);
    const float c = dot(from, to);
    const float k = 1.0f / std::max(0.05f, 1.0f + c);
    Mat4 m = Mat4::identity();
    m.m[0] = axis.x * axis.x * k + c;
    m.m[1] = axis.x * axis.y * k + axis.z;
    m.m[2] = axis.x * axis.z * k - axis.y;
    m.m[4] = axis.x * axis.y * k - axis.z;
    m.m[5] = axis.y * axis.y * k + c;
    m.m[6] = axis.y * axis.z * k + axis.x;
    m.m[8] = axis.x * axis.z * k + axis.y;
    m.m[9] = axis.y * axis.z * k - axis.x;
    m.m[10] = axis.z * axis.z * k + c;
    return m;
}

}  // namespace

void VehicleModels::build() {
    const auto make = [](Mesh& mesh, const auto& shape) {
        MeshBuilder builder;
        shape(builder);
        mesh.upload(builder);
    };
    for (std::size_t i = 0; i < kPaints; ++i) {
        const Color paint = kPaintColors[i];
        make(boat_[i], [paint](MeshBuilder& b) { boat(b, paint); });
    }
    make(boatTail_, boatTail);
    make(boatScrew_, boatScrew);
    make(simple_, simpleTurtle);
}

void VehicleModels::useTurtle(std::shared_ptr<const character::GltfCharacter> turtle) {
    turtle_ = std::move(turtle);
}

void VehicleModels::draw(SceneRenderer& renderer, const Vehicle& vehicle, const Finish* finish, float far) const {
    // Fine near the camera, simple in the distance.
    constexpr float kFine[] = {5.0f, 11.0f, 17.0f};
    constexpr float kMiddle[] = {20.0f, 36.0f, 55.0f};
    const auto quality = static_cast<std::size_t>(renderer.quality());
    const int lod = far < kFine[quality] ? 0 : far < kMiddle[quality] ? 1 : 2;
    drawAt(renderer, vehicle, vehicle.matrix() * vehicle.sway(), finish, vehicle.matrix(), renderer.drawingShadows() ? std::min(2, lod + 1) : lod);
}

void VehicleModels::drawAt(SceneRenderer& renderer, const Vehicle& vehicle, const Mat4& place, const Finish* finish) const {
    drawAt(renderer, vehicle, place, finish, place, 0);
}

void VehicleModels::drawAt(SceneRenderer& renderer, const Vehicle& vehicle, const Mat4& place, const Finish* finish, const Mat4& ground, int lod) const {
    if (vehicle.kind() == Vehicle::Kind::kTurtle) {
        drawTurtle(renderer, vehicle, place, ground, finish, lod);
        return;
    }
    // Positive steering goes right, and the model's left is +x.
    const float steer = -vehicle.steer() * 0.48f;
    renderer.finish(finish);
    renderer.mesh(boat_[static_cast<std::size_t>(vehicle.paint() % kPaints)], place);
    renderer.finish(nullptr);
    const Mat4 tail = place * Mat4::translation({-0.30f, 0.36f, -3.30f}) * Mat4::rotationY(-steer * 0.6f);
    renderer.mesh(boatTail_, tail);
    renderer.mesh(boatScrew_, tail * Mat4::translation({0.0f, -0.42f, -2.55f}) * Mat4::rotationX(-0.24f) * Mat4::rotationZ(vehicle.gait()));
}

// Everything follows from the walk of the vehicle and the time. body: where the back is, ground: the same without the
// rocking of the steps, so that standing feet stay where they are.
void VehicleModels::drawTurtle(SceneRenderer& renderer, const Vehicle& vehicle, const Mat4& body, const Mat4& ground, const Finish* finish, int lod) const {
    if (turtle_ == nullptr || turtle_->empty()) {
        renderer.finish(finish);
        renderer.mesh(simple_, body);
        renderer.finish(nullptr);
        return;
    }
    const character::GltfCharacter& model = *turtle_;
    static thread_local std::vector<Mat4> joints;
    joints.assign(static_cast<std::size_t>(model.joints()), body);
    const auto set = [&](int joint, const Mat4& at) {
        if (joint >= 0) {
            joints[static_cast<std::size_t>(joint)] = at;
        }
    };
    const auto rest = [&](int joint) { return joint >= 0 ? model.restOf(joint).transformPoint({}) : Vec3{}; };
    // No two of them breathe at the same time.
    const float t = renderer.seconds() + static_cast<float>(vehicle.paint()) * 3.7f + vehicle.position().x * 0.31f;
    const float run = vehicle.hurry();
    const float go = std::min(1.0f, run * 7.0f);
    const float gait = vehicle.gait();
    const float steer = -vehicle.steer();
    const int main = model.jointOf("turtle.body");
    const Vec3 middle = rest(main);
    // It breathes, more after a run.
    const float breath = 1.0f + (0.010f + 0.006f * run) * std::sin(t * (1.5f + 0.6f * go));
    const Mat4 chest = body * Mat4::translation(middle) * Mat4::scaling({breath, 1.0f + (breath - 1.0f) * 0.7f, 1.0f});
    set(main, chest);
    // The long neck looks into the curve, stretches in a run and searches around while it stands.
    const float calm = 1.0f - go;
    const float look = calm * (0.34f * std::sin(t * 0.37f) + 0.16f * std::sin(t * 0.83f + 1.0f));
    const float nod = calm * (0.10f * std::sin(t * 0.51f + 2.0f)) + go * (0.045f + 0.05f * run) * std::sin(2.0f * gait + 0.9f);
    const int neckId = model.jointOf("turtle.neck");
    const int headId = model.jointOf("turtle.head");
    const Vec3 neckAt = rest(neckId);
    const Vec3 headAt = rest(headId);
    const Mat4 neck = body * Mat4::translation(neckAt + Vec3{0.0f, 0.0f, 0.05f * run}) * Mat4::rotationY(0.55f * look + 0.34f * steer) * Mat4::rotationX(0.6f * nod + 0.10f * run);
    set(neckId, neck);
    set(headId, neck * Mat4::translation(headAt - neckAt) * Mat4::rotationY(0.65f * look + 0.30f * steer) * Mat4::rotationX(0.6f * nod - 0.10f * run) * Mat4::rotationZ(-0.10f * steer * go));
    // Six legs, three of them on the ground: front and back of one side with the middle one of the other side.
    const bool swims = vehicle.kind() == Vehicle::Kind::kTurtle && ground.transformPoint({}).y < -0.35f;
    const float stroke = go * (0.21f + 0.20f * run);
    const float high = go * (0.20f + 0.16f * run);
    const float back = vehicle.speed() < -0.05f ? -1.0f : 1.0f;
    for (int i = 0; i < 3; ++i) {
        for (int side = 0; side < 2; ++side) {
            const char s = side == 0 ? 'L' : 'R';
            const std::string name = "turtle.leg" + std::to_string(i);
            const int hipId = model.jointOf(name + "a" + s);
            const int footId = model.jointOf(name + "b" + s);
            const Vec3 hip = rest(hipId);
            const Vec3 foot = rest(footId);
            // Not exactly together: a real animal is never a clock. In a run the pairs go more as a wave.
            const float phase = gait + ((i + side) % 2 == 0 ? 0.0f : kPi) + (static_cast<float>(i) - 1.0f) * (0.18f + 0.45f * run);
            float along = 0.0f, up = 0.0f, toes = 0.0f, out = 0.0f;
            const float turn = std::remainder(phase, 2.0f * kPi) / kPi;  // -1 to 1
            if (swims) {
                // Paddles: a strong push to the back, a soft way home.
                along = 0.30f * std::cos(phase) * std::max(go, 0.35f) + (0.10f * std::sin(t * 1.7f + static_cast<float>(i))) * calm;
                up = 0.16f + 0.10f * std::sin(phase);
                toes = 0.55f * std::sin(phase);
                out = 0.12f;
            } else if (turn < 0.0f) {
                // On the ground: it goes back as fast as the body goes ahead.
                along = stroke * (-1.0f - 2.0f * turn);
            } else {
                const float swing = turn * turn * (3.0f - 2.0f * turn);
                along = stroke * (-1.0f + 2.0f * swing);
                up = high * std::sin(kPi * std::pow(turn, 0.82f));
                toes = go * (0.55f * std::sin(kPi * turn) + 0.35f * std::sin(2.0f * kPi * turn));
                out = 0.07f * go * std::sin(kPi * turn);
            }
            const float sign = side == 0 ? 1.0f : -1.0f;
            // Legs outside of a curve make longer steps.
            const float longer = 1.0f + 0.35f * steer * -sign * go;
            const Vec3 to = foot + Vec3{sign * out, up, along * back * longer};
            const Mat4 legs = swims || lod > 1 ? body : ground;
            const Vec3 hipNow = body.transformPoint(hip);
            const Vec3 footNow = legs.transformPoint(to);
            // Back into the space of the body, where the rest pose is known.
            const Vec3 way = turnBack(body, footNow - hipNow);
            const float stretch = length(way) / std::max(0.01f, length(foot - hip));
            const Mat4 thigh = body * Mat4::translation(hip) * turnBetween(foot - hip, way) * Mat4::scaling({stretch, stretch, stretch});
            set(hipId, thigh);
            Mat4 sole = legs;
            sole.m[12] = footNow.x;
            sole.m[13] = footNow.y;
            sole.m[14] = footNow.z;
            set(footId, sole * Mat4::rotationX(toes) * Mat4::rotationY(0.22f * steer * (i == 0 ? 1.0f : i == 2 ? -0.6f : 0.0f)));
        }
    }
    // What hangs and grows on it follows late.
    const float shake = go * (0.10f + 0.22f * run);
    for (const char s : {'L', 'R'}) {
        const int lamp = model.jointOf(std::string("turtle.lamp") + s);
        const float own = s == 'L' ? 0.0f : 0.8f;
        set(lamp, body * Mat4::translation(rest(lamp)) * Mat4::rotationX(0.06f * std::sin(t * 1.3f + own) + shake * std::sin(2.0f * gait - 0.9f + own) + 0.28f * run) *
                      Mat4::rotationZ(0.05f * std::sin(t * 1.1f + own * 2.0f) + 0.6f * shake * std::sin(gait - 0.6f + own) - 0.22f * steer * run));
    }
    const int plants = model.jointOf("turtle.plants");
    set(plants, body * Mat4::translation(rest(plants)) * Mat4::rotationX(-0.02f - 0.10f * run + 0.022f * std::sin(t * 1.9f) + 0.16f * shake * std::sin(2.0f * gait - 1.4f)) *
                    Mat4::rotationZ(0.020f * std::sin(t * 1.4f + 1.0f) + 0.14f * shake * std::sin(gait - 0.8f)));
    const int tail = model.jointOf("turtle.tail");
    set(tail, body * Mat4::translation(rest(tail)) * Mat4::rotationY(calm * 0.22f * std::sin(t * 0.9f) + go * 0.20f * std::sin(gait) - 0.25f * steer));
    model.drawPosed(renderer, joints, finish, lod);
}

}  // namespace totoyo
