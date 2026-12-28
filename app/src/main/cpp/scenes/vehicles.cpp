#include "scenes/vehicles.h"

#include <cmath>
#include <vector>

namespace totoyo {
namespace {

const Color kPaintColors[VehicleModels::kPaints] = {rgb(0xE2502F), rgb(0x2F7FD6), rgb(0xE9B42C), rgb(0x3FA36B)};
const Color kBlack = rgb(0x1C1E24);
const Color kDark = rgb(0x30343E);
const Color kSteel = rgb(0x9AA2B0);

// Side outline (x is forward, y is up) with a thickness across, moved sideways.
void side(MeshBuilder& b, const std::vector<Point2>& outline, float thickness, float x = 0.0f) {
    b.place(Mat4::translation({x, 0.0f, 0.0f}) * Mat4::rotationY(-1.5707963f));
    b.plate(outline, thickness);
    b.place(Mat4::identity());
}

void bar(MeshBuilder& b, const std::vector<Vec3>& points, float radius, int sides = 8) {
    b.tube(points, [radius](float) { return radius; }, sides);
}

// Turns around x, with the middle at the origin.
void wheel(MeshBuilder& b, float radius, float width, int spokes) {
    b.place(Mat4::translation({-width * 0.5f, 0.0f, 0.0f}) * Mat4::rotationZ(-1.5707963f));
    b.material(Material::kPlaster);
    b.paint(kBlack);
    b.cylinder({0.0f, 0.0f, 0.0f}, width, radius * 0.94f, radius * 0.94f, 20);
    b.cylinder({0.0f, width * 0.14f, 0.0f}, width * 0.72f, radius, radius, 20);
    b.material(Material::kMetal);
    b.paint(kSteel);
    b.cylinder({0.0f, -0.012f, 0.0f}, width + 0.024f, radius * 0.60f, radius * 0.60f, 16);
    b.paint(kDark);
    b.cylinder({0.0f, -0.022f, 0.0f}, width + 0.044f, radius * 0.20f, radius * 0.20f, 10);
    b.place(Mat4::identity());
    // Tread and dark gaps between the spokes make the turning visible.
    b.paint(kDark);
    for (int i = 0; i < spokes; ++i) {
        b.place(Mat4::rotationX(static_cast<float>(i) * 6.2831853f / static_cast<float>(spokes)));
        b.box({0.0f, radius * 0.42f, 0.0f}, {width + 0.034f, radius * 0.24f, radius * 0.17f});
    }
    b.paint(rgb(0x101116));
    for (int i = 0; i < 14; ++i) {
        b.place(Mat4::rotationX(static_cast<float>(i) * 6.2831853f / 14.0f));
        b.box({0.0f, radius, 0.0f}, {width * 0.80f, 0.030f, radius * 0.20f});
    }
    b.place(Mat4::identity());
}

void carBody(MeshBuilder& b, Color paint) {
    const Color deep = mix(paint, rgb(0x101218), 0.30f);
    b.material(Material::kMetal);
    // Frame and floor.
    b.paint(kDark);
    b.box({0.0f, 0.46f, 0.0f}, {1.30f, 0.16f, 3.70f});
    b.box({0.0f, 0.60f, -0.40f}, {1.66f, 0.10f, 2.20f});
    // Sides with cut out wheel arches.
    for (const float s : {-1.0f, 1.0f}) {
        b.paint(paint);
        side(b, {{-0.78f, 0.52f}, {0.76f, 0.52f}, {0.76f, 0.80f}, {0.62f, 0.86f}, {-0.70f, 0.90f}, {-0.78f, 0.90f}}, 0.09f, 0.84f * s);
        side(b, {{-1.98f, 0.92f}, {-0.70f, 0.92f}, {-0.70f, 1.02f}, {-1.98f, 1.02f}}, 0.30f, 0.80f * s);
        side(b, {{-1.98f, 0.66f}, {-1.80f, 0.66f}, {-1.80f, 1.02f}, {-1.98f, 1.02f}}, 0.30f, 0.80f * s);
        b.paint(deep);
        // Fenders over the front wheels.
        side(b, {{0.74f, 0.80f}, {0.84f, 0.80f}, {1.02f, 0.95f}, {1.62f, 0.95f}, {1.84f, 0.78f}, {1.94f, 0.80f},
                 {1.70f, 1.03f}, {0.96f, 1.03f}}, 0.34f, 0.80f * s);
        // Step below the door.
        b.paint(kBlack);
        b.box({0.90f * s, 0.44f, 0.0f}, {0.20f, 0.06f, 1.36f});
        // Head lights and tail lights.
        b.paintGlowing(rgb(0xFFF4CF));
        b.place(Mat4::translation({0.50f * s, 0.86f, 1.90f}) * Mat4::rotationX(1.5707963f));
        b.cylinder({}, 0.05f, 0.115f, 0.105f, 14);
        b.place(Mat4::identity());
        b.paintGlowing(rgb(0xFF4A3A));
        b.box({0.80f * s, 0.86f, -1.995f}, {0.16f, 0.10f, 0.03f});
        b.paintGlowing(rgb(0xFFB02E));
        b.box({0.82f * s, 0.90f, 1.88f}, {0.10f, 0.06f, 0.05f});
    }
    // Hood, nose and grille.
    b.paint(paint);
    side(b, {{0.62f, 0.60f}, {1.88f, 0.60f}, {1.90f, 0.98f}, {1.78f, 1.04f}, {0.62f, 1.14f}}, 1.24f);
    b.paint(deep);
    side(b, {{0.72f, 1.12f}, {1.66f, 1.04f}, {1.66f, 1.07f}, {0.72f, 1.16f}}, 0.50f);
    b.paint(kBlack);
    for (int i = -3; i <= 3; ++i) {
        b.box({static_cast<float>(i) * 0.085f, 0.82f, 1.905f}, {0.045f, 0.24f, 0.02f});
    }
    // Bumpers and winch.
    b.paint(kDark);
    b.box({0.0f, 0.55f, 2.00f}, {1.70f, 0.16f, 0.16f});
    b.box({0.0f, 0.55f, -2.02f}, {1.70f, 0.16f, 0.12f});
    b.paint(kSteel);
    bar(b, {{-0.40f, 0.60f, 2.05f}, {-0.36f, 0.86f, 2.07f}, {0.36f, 0.86f, 2.07f}, {0.40f, 0.60f, 2.05f}}, 0.030f);
    // Back wall, bed and a box with a net.
    b.paint(paint);
    b.box({0.0f, 0.82f, -1.96f}, {1.50f, 0.40f, 0.07f});
    b.paint(deep);
    b.box({0.0f, 0.90f, -0.98f}, {1.52f, 0.52f, 0.07f});
    b.material(Material::kWood);
    b.paint(rgb(0xB98A5E));
    b.box({-0.34f, 0.84f, -1.48f}, {0.62f, 0.40f, 0.62f});
    b.material(Material::kMetal);
    b.paint(rgb(0x4F6B45));
    b.box({0.40f, 0.80f, -1.40f}, {0.34f, 0.34f, 0.60f});
    // Dash board and frame of the wind shield.
    b.paint(kBlack);
    b.box({0.0f, 1.04f, 0.56f}, {1.42f, 0.20f, 0.20f});
    b.paint(kDark);
    bar(b, {{-0.72f, 1.06f, 0.62f}, {-0.66f, 1.66f, 0.36f}, {0.66f, 1.66f, 0.36f}, {0.72f, 1.06f, 0.62f}}, 0.034f);
    // Roll cage: open, so everybody can see out.
    for (const float s : {-1.0f, 1.0f}) {
        bar(b, {{0.74f * s, 0.90f, -0.90f}, {0.70f * s, 1.82f, -0.80f}, {0.66f * s, 1.86f, -0.60f}, {0.66f * s, 1.66f, 0.36f}}, 0.034f);
        bar(b, {{0.72f * s, 1.62f, -0.82f}, {0.76f * s, 1.02f, -1.90f}}, 0.028f);
    }
    bar(b, {{-0.70f, 1.82f, -0.80f}, {0.70f, 1.82f, -0.80f}}, 0.034f);
    b.paint(kBlack);
    b.box({0.0f, 1.90f, -0.70f}, {0.94f, 0.07f, 0.12f});
    b.paintGlowing(rgb(0xFFF4CF));
    for (const float x : {-0.33f, -0.11f, 0.11f, 0.33f}) {
        b.box({x, 1.90f, -0.63f}, {0.15f, 0.055f, 0.03f});
    }
    // Two seats.
    b.material(Material::kPlaster);
    for (const float s : {-1.0f, 1.0f}) {
        b.paint(rgb(0x3A3F4C));
        b.box({0.42f * s, 0.74f, -0.26f}, {0.52f, 0.18f, 0.56f}, 0.94f, 0.94f);
        b.place(Mat4::translation({0.42f * s, 0.80f, -0.60f}) * Mat4::rotationX(-0.20f));
        b.box({0.0f, 0.34f, 0.0f}, {0.50f, 0.68f, 0.14f}, 0.82f, 0.80f);
        b.paint(paint);
        b.box({0.0f, 0.34f, 0.066f}, {0.16f, 0.62f, 0.02f}, 0.9f);
        b.place(Mat4::identity());
    }
    // Spare wheel on the back.
    b.place(Mat4::identity());
    b.paint(kBlack);
    b.place(Mat4::translation({0.0f, 1.00f, -2.05f}) * Mat4::rotationX(-1.5707963f));
    b.cylinder({}, 0.20f, 0.36f, 0.36f, 20);
    b.material(Material::kMetal);
    b.paint(kSteel);
    b.cylinder({0.0f, 0.01f, 0.0f}, 0.21f, 0.19f, 0.16f, 14);
    b.place(Mat4::identity());
}

void steeringWheel(MeshBuilder& b) {
    b.material(Material::kPlaster);
    b.paint(kBlack);
    std::vector<Vec3> ring;
    for (int i = 0; i <= 16; ++i) {
        const float a = static_cast<float>(i) / 16.0f * 6.2831853f;
        ring.push_back({std::cos(a) * 0.19f, std::sin(a) * 0.19f, 0.0f});
    }
    bar(b, ring, 0.018f, 6);
    b.paint(kSteel);
    b.box({}, {0.36f, 0.034f, 0.02f});
    b.box({0.0f, -0.09f, 0.0f}, {0.034f, 0.18f, 0.02f});
    bar(b, {{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.24f}}, 0.022f);
}

void bikeBody(MeshBuilder& b, Color paint) {
    const Color deep = mix(paint, rgb(0x101218), 0.35f);
    b.material(Material::kMetal);
    // Frame, engine and exhaust.
    b.paint(kDark);
    bar(b, {{0.0f, 0.86f, 0.40f}, {0.0f, 0.50f, 0.32f}, {0.0f, 0.34f, 0.05f}, {0.0f, 0.36f, -0.22f}}, 0.032f);
    bar(b, {{0.0f, 0.82f, 0.36f}, {0.0f, 0.74f, -0.10f}, {0.0f, 0.86f, -0.72f}}, 0.030f);
    for (const float s : {-1.0f, 1.0f}) {
        bar(b, {{0.08f * s, 0.40f, -0.18f}, {0.105f * s, 0.34f, -0.72f}}, 0.026f);
        bar(b, {{0.07f * s, 0.74f, -0.42f}, {0.105f * s, 0.36f, -0.66f}}, 0.020f);
        // Foot rests.
        bar(b, {{0.10f * s, 0.36f, -0.10f}, {0.25f * s, 0.36f, -0.10f}}, 0.016f, 6);
    }
    b.paint(kSteel);
    b.box({0.0f, 0.48f, 0.06f}, {0.26f, 0.26f, 0.30f}, 0.9f, 0.8f);
    for (int i = 0; i < 4; ++i) {
        b.box({0.0f, 0.56f + 0.035f * static_cast<float>(i), 0.12f}, {0.24f, 0.016f, 0.22f});
    }
    bar(b, {{-0.11f, 0.52f, 0.20f}, {-0.15f, 0.34f, 0.18f}, {-0.16f, 0.32f, -0.20f}, {-0.17f, 0.46f, -0.72f}}, 0.028f);
    b.paint(kBlack);
    bar(b, {{-0.17f, 0.43f, -0.56f}, {-0.18f, 0.54f, -0.98f}}, 0.045f, 10);
    // Tank, seat and pointed tail.
    b.paint(paint);
    b.ball({0.0f, 0.90f, 0.14f}, {0.155f, 0.135f, 0.28f}, 18, 12, true, [](Vec3 p) {
        const float slim = 1.0f - 0.38f * std::fmax(0.0f, -p.z);
        return Vec3{p.x * slim, p.y, p.z};
    });
    side(b, {{-0.56f, 0.84f}, {-0.24f, 0.78f}, {-0.36f, 0.68f}, {-0.70f, 0.80f}, {-0.98f, 0.98f}, {-0.94f, 1.02f}}, 0.17f);
    for (const float s : {-1.0f, 1.0f}) {
        b.paint(deep);
        side(b, {{0.36f, 0.92f}, {0.44f, 0.76f}, {0.20f, 0.54f}, {0.06f, 0.60f}, {0.10f, 0.80f}}, 0.035f, 0.135f * s);
        b.paint(rgb(0xF4F6FA));
        side(b, {{-0.80f, 0.92f}, {-0.50f, 0.82f}, {-0.50f, 0.79f}, {-0.76f, 0.86f}}, 0.012f, 0.088f * s);
    }
    b.material(Material::kPlaster);
    b.paint(kBlack);
    side(b, {{-0.06f, 0.86f}, {-0.14f, 0.90f}, {-0.50f, 0.90f}, {-0.86f, 1.04f}, {-0.88f, 1.00f}, {-0.52f, 0.82f}, {-0.10f, 0.80f}}, 0.23f);
    b.paintGlowing(rgb(0xFF4A3A));
    b.box({0.0f, 0.965f, -0.965f}, {0.12f, 0.045f, 0.03f});
    b.material(Material::kMetal);
    b.paint(kBlack);
    b.box({0.0f, 0.76f, -0.92f}, {0.10f, 0.20f, 0.02f});
}

// The part that turns with the handle bar. The origin is at the front wheel.
void bikeFront(MeshBuilder& b, Color paint) {
    b.material(Material::kMetal);
    for (const float s : {-1.0f, 1.0f}) {
        b.paint(kSteel);
        bar(b, {{0.085f * s, 0.0f, 0.0f}, {0.085f * s, 0.62f, -0.26f}}, 0.024f);
        b.paint(rgb(0xE2B04A));
        bar(b, {{0.085f * s, 0.24f, -0.10f}, {0.085f * s, 0.44f, -0.185f}}, 0.031f);
        b.paint(kDark);
        bar(b, {{0.02f * s, 0.68f, -0.27f}, {0.20f * s, 0.74f, -0.28f}, {0.33f * s, 0.72f, -0.36f}}, 0.017f, 6);
        b.paint(kBlack);
        bar(b, {{0.22f * s, 0.738f, -0.292f}, {0.35f * s, 0.716f, -0.372f}}, 0.024f, 8);
        // Mirrors.
        bar(b, {{0.19f * s, 0.74f, -0.27f}, {0.25f * s, 0.88f, -0.22f}}, 0.009f, 5);
        b.box({0.27f * s, 0.90f, -0.22f}, {0.11f, 0.065f, 0.025f});
    }
    b.paint(kDark);
    b.box({0.0f, 0.62f, -0.25f}, {0.24f, 0.05f, 0.09f});
    // Mud guard, lamp and small shield.
    b.paint(paint);
    side(b, {{-0.26f, 0.37f}, {0.10f, 0.40f}, {0.30f, 0.28f}, {0.33f, 0.31f}, {0.12f, 0.445f}, {-0.27f, 0.41f}}, 0.13f);
    side(b, {{-0.24f, 0.56f}, {-0.06f, 0.54f}, {-0.08f, 0.70f}, {-0.22f, 0.86f}, {-0.25f, 0.84f}}, 0.25f);
    b.paintGlowing(rgb(0xFFF4CF));
    b.ball({0.0f, 0.62f, -0.055f}, {0.085f, 0.060f, 0.022f}, 12, 8);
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
        make(carBody_[i], [paint](MeshBuilder& b) { carBody(b, paint); });
        make(bikeBody_[i], [paint](MeshBuilder& b) { bikeBody(b, paint); });
        make(bikeFront_[i], [paint](MeshBuilder& b) { bikeFront(b, paint); });
    }
    make(carWheel_, [](MeshBuilder& b) { wheel(b, Vehicle::dataOf(Vehicle::Kind::kCar).wheelRadius, 0.30f, 5); });
    make(bikeWheel_, [](MeshBuilder& b) { wheel(b, Vehicle::dataOf(Vehicle::Kind::kMotorcycle).wheelRadius, 0.13f, 6); });
    make(carSteering_, steeringWheel);
    make(carGlass_, [](MeshBuilder& b) {
        b.paint(rgb(0xBFE6F5), 0.6f);
        b.quad({-0.70f, 1.12f, 0.60f}, {0.70f, 1.12f, 0.60f}, {0.64f, 1.64f, 0.37f}, {-0.64f, 1.64f, 0.37f});
        b.quad({0.70f, 1.12f, 0.59f}, {-0.70f, 1.12f, 0.59f}, {-0.64f, 1.64f, 0.36f}, {0.64f, 1.64f, 0.36f});
    });
}

void VehicleModels::draw(SceneRenderer& renderer, const Vehicle& vehicle, const Finish* finish) const {
    drawAt(renderer, vehicle, vehicle.matrix(), finish);
}

void VehicleModels::drawAt(SceneRenderer& renderer, const Vehicle& vehicle, const Mat4& place, const Finish* finish) const {
    const Vehicle::Data& d = vehicle.data();
    const auto paint = static_cast<std::size_t>(vehicle.paint() % kPaints);
    // Positive steering goes right, and the model's left is +x.
    const float steer = -vehicle.steer() * 0.48f;
    if (vehicle.kind() == Vehicle::Kind::kCar) {
        renderer.finish(finish);
        renderer.mesh(carBody_[paint], place);
        renderer.finish(nullptr);
        for (const float s : {-1.0f, 1.0f}) {
            for (const float z : {-1.0f, 1.0f}) {
                renderer.mesh(carWheel_, place * Mat4::translation({0.80f * s, d.wheelRadius, d.axle * z}) *
                                             Mat4::rotationY(z > 0.0f ? steer : 0.0f) * Mat4::rotationX(vehicle.wheelTurn()));
            }
        }
        renderer.mesh(carSteering_, place * Mat4::translation({0.42f, 1.13f, 0.30f}) * Mat4::rotationX(0.45f) *
                                        Mat4::rotationZ(vehicle.steer() * 1.6f));
        return;
    }
    renderer.finish(finish);
    renderer.mesh(bikeBody_[paint], place);
    renderer.finish(nullptr);
    renderer.mesh(bikeWheel_, place * Mat4::translation({0.0f, d.wheelRadius, -d.axle}) * Mat4::rotationX(vehicle.wheelTurn()));
    const Mat4 front = place * Mat4::translation({0.0f, d.wheelRadius, d.axle}) * Mat4::rotationY(steer * 0.55f);
    renderer.finish(finish);
    renderer.mesh(bikeFront_[paint], front);
    renderer.finish(nullptr);
    renderer.mesh(bikeWheel_, front * Mat4::rotationX(vehicle.wheelTurn()));
}

void VehicleModels::drawGlass(SceneRenderer& renderer, const Vehicle& vehicle) const {
    if (vehicle.kind() == Vehicle::Kind::kCar) {
        renderer.clearMesh(carGlass_, vehicle.matrix(), 0.28f, false);
    }
}

}  // namespace totoyo
