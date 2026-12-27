#include "game/match.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "scenes/props.h"

namespace totoyo {
namespace {

constexpr float kPi = 3.14159265f;
constexpr float kMiniMapReach = 95.0f;  // meters from the middle to the edge

Vec3 lookDirection(float yaw, float pitch) {
    return {std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)};
}

// The hero model looks along +z. This turns it to a heading.
Mat4 facing(float heading) {
    return Mat4::rotationY(kPi - heading);
}

void arrow(UiRenderer& draw, float x, float y, float heading, float size, Color color) {
    const float c = std::cos(heading);
    const float s = std::sin(heading);
    const auto at = [&](float px, float py) {
        return Point2{x + (px * c - py * s) * size, y + (px * s + py * c) * size};
    };
    draw.polygon({at(0.0f, -1.25f), at(0.98f, 1.10f), at(0.0f, 0.62f), at(-0.98f, 1.10f)},
                 colors::kInk);
    draw.polygon({at(0.0f, -1.0f), at(0.74f, 0.84f), at(0.0f, 0.44f), at(-0.74f, 0.84f)}, color);
}

}  // namespace

void MatchModels::build() {
    MeshBuilder planeShape;
    props::plane(planeShape);
    plane.upload(planeShape);
    MeshBuilder chuteShape;
    props::parachute(chuteShape, rgb(0xE8483C));
    parachute.upload(chuteShape);
}

void Match::start(uint32_t seed) {
    player_.board(Flight::across(static_cast<float>(seed % 1000) / 1000.0f));
    motion_.reset();
    controls_.release();
    yaw_ = player_.heading();
    pitch_ = -0.22f;
    sprintOn_ = false;
    camera_.verticalDegrees = 55.0f;
    cameraNew_ = true;
    placeName_.clear();
    placeShown_ = 0.0f;
}

bool Match::canJumpOut() const {
    return player_.travel() == Travel::kPlane && player_.flight().overIsland();
}

void Match::update(Ui& ui, const std::vector<PointerEvent>& events, float unitsPerPixel,
                   bool active, float lookSpeed, float stepSeconds) {
    using Button = MatchControls::Button;
    const float right = ui.right();
    const float left = ui.left();
    std::vector<Button> buttons = {{MatchButton::kMap, left + 128.0f, 138.0f, 122.0f},
                                   {MatchButton::kPause, left + 300.0f, 52.0f, 38.0f}};
    const bool onFeet = player_.travel() == Travel::kGround || player_.travel() == Travel::kAir;
    if (canJumpOut() || player_.travel() == Travel::kFalling) {
        buttons.push_back({MatchButton::kAct, right - 190.0f, 690.0f, 104.0f});
    } else if (onFeet) {
        buttons.push_back({MatchButton::kJump, right - 96.0f, 560.0f, 72.0f});
        buttons.push_back({MatchButton::kCrouch, right - 96.0f, 745.0f, 72.0f});
        buttons.push_back({MatchButton::kProne, right - 262.0f, 800.0f, 66.0f});
        buttons.push_back({MatchButton::kSprint, left + 210.0f, 470.0f, 66.0f});
    }
    controls_.layout(ui, std::move(buttons));
    if (!active) {
        controls_.release();
        return;
    }
    controls_.update(events, unitsPerPixel);

    yaw_ = std::remainder(yaw_ + controls_.lookX() * 0.0042f * lookSpeed, 2.0f * kPi);
    pitch_ = std::clamp(pitch_ - controls_.lookY() * 0.0034f * lookSpeed, -1.25f, 0.95f);

    PlayerInput input;
    input.moveX = controls_.moveX();
    input.moveY = controls_.moveY();
    input.lookYaw = yaw_;
    input.lookPitch = pitch_;
    if (controls_.pressed(MatchButton::kSprint)) {
        sprintOn_ = !sprintOn_;
    }
    // Stopping or lying down ends the sprint.
    if (input.moveY < 0.2f && player_.speed() > 0.5f) {
        sprintOn_ = false;
    }
    input.jump = controls_.pressed(MatchButton::kJump) || controls_.pressed(MatchButton::kAct);
    input.crouch = controls_.pressed(MatchButton::kCrouch);
    input.prone = controls_.pressed(MatchButton::kProne);
    if (input.crouch || input.prone) {
        sprintOn_ = false;
    }
    input.sprint = sprintOn_ || controls_.wantsSprint();
    player_.update(world_, input, stepSeconds);
    pose_ = motion_.update(player_, stepSeconds);

    // Shows the name of a place when the player comes to it.
    placeShown_ = std::max(0.0f, placeShown_ - stepSeconds);
    if (player_.travel() != Travel::kPlane && player_.travel() != Travel::kFalling) {
        const Vec3 at = player_.position();
        std::string here;
        for (const Place& place : world_.places()) {
            if (std::hypot(at.x - place.x, at.z - place.z) < place.radius * 1.15f) {
                here = place.name;
            }
        }
        if (here != placeName_) {
            placeName_ = here;
            placeShown_ = here.empty() ? 0.0f : 3.2f;
        }
    }
    updateCamera(stepSeconds);
}

void Match::updateCamera(float stepSeconds) {
    float reach = 3.7f;
    float height = 1.62f;
    float shoulder = 0.48f;
    switch (player_.travel()) {
        case Travel::kPlane: reach = 34.0f; height = 2.0f; shoulder = 0.0f; break;
        case Travel::kFalling: reach = 6.0f; height = 1.1f; shoulder = 0.0f; break;
        case Travel::kGliding: reach = 10.0f; height = 3.0f; shoulder = 0.0f; break;
        case Travel::kSwimming: reach = 4.4f; height = 1.55f; break;
        default:
            if (player_.stance() == Stance::kCrouch) {
                height = 1.18f;
            } else if (player_.stance() == Stance::kProne) {
                height = 0.72f;
                reach = 3.9f;
            }
            break;
    }
    const float ease = cameraNew_ ? 1.0f : 1.0f - std::exp(-stepSeconds * 9.0f);
    pivotHeight_ += (height - pivotHeight_) * ease;
    // A wider view makes speed feel faster.
    const float wide = player_.sprinting() || player_.travel() == Travel::kFalling ? 62.0f : 55.0f;
    camera_.verticalDegrees += (wide - camera_.verticalDegrees) * ease * 0.6f;

    const Vec3 pivot = player_.position() + Vec3{0.0f, pivotHeight_, 0.0f};
    const Vec3 look = lookDirection(yaw_, pitch_);
    const Vec3 side{std::cos(yaw_), 0.0f, std::sin(yaw_)};
    constexpr float kBall = 0.20f;
    const bool nearThings = player_.travel() != Travel::kPlane;
    // First to the shoulder, then back. Walls stop both, so the camera never sees through one.
    Vec3 over = pivot + side * shoulder;
    if (nearThings && shoulder > 0.0f) {
        over = mix(pivot, over, world_.clearPath(pivot, over, kBall));
    }
    const Vec3 wanted = over - look * reach;
    const float free = nearThings ? reach * world_.clearPath(over, wanted, kBall) : reach;
    // Coming closer is instant, moving away is soft.
    cameraReach_ = cameraNew_ || free < cameraReach_
                       ? free
                       : cameraReach_ + (free - cameraReach_) * (1.0f - std::exp(-stepSeconds * 6.0f));
    camera_.eye = over - look * cameraReach_;
    camera_.eye.y = std::max(camera_.eye.y, 0.45f);  // stays above the sea
    camera_.target = camera_.eye + look * 10.0f;
    cameraNew_ = false;
}

void Match::draw(SceneRenderer& renderer, const MatchModels& models, const Hero& hero,
                 float aspect, float seconds, std::size_t sky, GLuint skyTexture) const {
    Environment environment = props::environmentFor(sky);
    environment.fogStart = 90.0f;
    environment.fogEnd = 700.0f;
    renderer.begin(camera_, environment, aspect, seconds);

    const Vec3 at = player_.position();
    if (player_.travel() == Travel::kPlane) {
        renderer.mesh(models.plane,
                      Mat4::translation(at) * facing(player_.heading()) * Mat4::rotationY(-kPi * 0.5f),
                      0.012f);
    } else if (cameraReach_ > 0.75f) {
        Mat4 place = Mat4::translation(at) * facing(player_.heading());
        if (player_.travel() == Travel::kGround) {
            // Lying on a slope follows the ground.
            if (player_.stance() == Stance::kProne) {
                const Vec3 ahead{std::sin(player_.heading()), 0.0f, -std::cos(player_.heading())};
                const float limit = at.y + 0.6f;
                const float front = world_.floorAt(at.x + ahead.x * 0.7f, at.z + ahead.z * 0.7f, 0.1f, limit);
                const float back = world_.floorAt(at.x - ahead.x * 0.7f, at.z - ahead.z * 0.7f, 0.1f, limit);
                place = Mat4::translation({at.x, (front + back) * 0.5f, at.z}) *
                        facing(player_.heading()) *
                        Mat4::rotationX(-std::atan2(front - back, 1.4f));
            }
        }
        hero.draw(renderer, place, pose_);
        if (player_.travel() == Travel::kGliding) {
            constexpr float kScale = 1.5f;
            renderer.mesh(models.parachute,
                          Mat4::translation(at + Vec3{0.0f, 1.42f - 0.75f * kScale, 0.0f}) *
                              facing(player_.heading()) *
                              Mat4::rotationX(std::sin(seconds * 1.3f) * 0.05f) *
                              Mat4::scaling({kScale, kScale, kScale}),
                          0.01f);
        }
    }
    models.world.draw(renderer, camera_.eye);
    renderer.water(0.0f);
    renderer.sky(skyTexture);
    if (player_.travel() == Travel::kGround || player_.travel() == Travel::kAir) {
        const float floor = world_.floorAt(at.x, at.z, 0.2f, at.y + 0.3f);
        const float radius = player_.stance() == Stance::kProne ? 0.85f : 0.52f;
        // On open ground the shadow leans with the slope.
        const bool open = floor - world_.groundAt(at.x, at.z) < 0.02f;
        const Vec3 normal = open ? world_.groundNormalAt(at.x, at.z) : Vec3{0.0f, 1.0f, 0.0f};
        renderer.groundShadow({at.x, floor + 0.04f, at.z}, radius, normal);
    }
}

void Match::drawCompass(Ui& ui) const {
    const float middle = ui.width() * 0.5f;
    constexpr float kHalf = 330.0f;
    constexpr float kUnitsPerDegree = 6.2f;
    PanelStyle style{Color{9, 16, 44, 150}, Color{9, 16, 44, 70}};
    style.radius = 6.0f;
    ui.draw().panel({middle - kHalf, 14.0f, kHalf * 2.0f, 58.0f}, style);
    const float degrees = yaw_ * 180.0f / kPi;
    constexpr const char* kNames[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    for (int mark = 0; mark < 24; ++mark) {
        const float gap = std::remainder(static_cast<float>(mark) * 15.0f - degrees, 360.0f);
        const float x = middle + gap * kUnitsPerDegree;
        const float edge = std::fabs(gap * kUnitsPerDegree) / kHalf;
        if (edge > 0.93f) {
            continue;
        }
        const float alpha = 1.0f - edge * edge * 0.8f;
        const bool named = mark % 3 == 0;
        ui.draw().panel({x - 1.25f, 18.0f, 2.5f, named ? 13.0f : 8.0f},
                        {colors::kWhite.withAlpha(alpha), colors::kWhite.withAlpha(alpha)});
        char number[8];
        std::snprintf(number, sizeof(number), "%d", mark * 15);
        const Color color = mark == 0 ? rgb(0xFF8A80) : colors::kWhite;
        ui.label(named ? kNames[mark / 3] : number, x, 48.0f, named ? 28.0f : 19.0f,
                 color.withAlpha(alpha), Align::kCenter);
    }
    ui.draw().polygon({{middle - 9.0f, 4.0f}, {middle + 9.0f, 4.0f}, {middle, 18.0f}},
                      colors::kGoldLight);
}

void Match::drawMiniMap(Ui& ui, GLuint mapPicture) const {
    const float x = ui.left() + 128.0f;
    constexpr float kY = 138.0f;
    constexpr float kRadius = 118.0f;
    const Vec3 at = player_.position();
    const float reach = player_.travel() == Travel::kPlane || player_.travel() == Travel::kFalling
                            ? kMiniMapReach * 2.4f
                            : kMiniMapReach;
    constexpr float kFull = WorldMap::kHalfSize * 2.0f;
    ui.draw().setPicture(mapPicture);
    ui.draw().pictureCircle(x, kY, kRadius, at.x / kFull + 0.5f, at.z / kFull + 0.5f, reach / kFull);
    const Rect ring{x - kRadius - 3.0f, kY - kRadius - 3.0f, kRadius * 2.0f + 6.0f, kRadius * 2.0f + 6.0f};
    ui.draw().panel(ring, {{0, 0, 0, 0}, {0, 0, 0, 0}, colors::kInk, 9.0f, kRadius + 3.0f, 0.0f});
    ui.draw().panel(ring.grown(-2.0f), {{0, 0, 0, 0}, {0, 0, 0, 0}, colors::kLine, 3.5f, kRadius + 1.0f, 0.0f});
    for (const Place& place : world_.places()) {
        const float dx = (place.x - at.x) / reach * kRadius;
        const float dy = (place.z - at.z) / reach * kRadius;
        if (std::hypot(dx, dy) < kRadius - 12.0f) {
            ui.draw().panel({x + dx - 5.0f, kY + dy - 5.0f, 10.0f, 10.0f},
                            {colors::kGold, colors::kGold, colors::kInk, 2.0f, 5.0f, 0.0f});
        }
    }
    arrow(ui.draw(), x, kY, yaw_, 14.0f, colors::kGoldLight);
    ui.title("N", x, kY - kRadius + 14.0f, 22.0f, colors::kWhite);
}

void Match::drawMap(Ui& ui, Rect rect) const {
    // The edge of the full picture is only sea, so the map shows the part with the island.
    constexpr float kShown = 380.0f;
    constexpr float kInset = 0.5f - kShown / (WorldMap::kHalfSize * 2.0f);
    ui.draw().picture(rect, kInset, kInset, 1.0f - kInset, 1.0f - kInset);
    ui.draw().panel(rect, {{0, 0, 0, 0}, {0, 0, 0, 0}, colors::kLine, 3.0f, 0.0f, 0.0f});
    const auto on = [&](float x, float z) {
        return Point2{rect.centerX() + x / kShown * rect.w * 0.5f,
                      rect.centerY() + z / kShown * rect.h * 0.5f};
    };
    for (const Place& place : world_.places()) {
        const Point2 p = on(place.x, place.z);
        ui.title(place.name, p.x, p.y - 26.0f, 24.0f, colors::kWhite);
        ui.draw().panel({p.x - 6.0f, p.y - 6.0f, 12.0f, 12.0f},
                        {colors::kGold, colors::kGold, colors::kInk, 2.0f, 6.0f, 0.0f});
    }
    const Vec3 at = player_.position();
    const Point2 p = on(std::clamp(at.x, -kShown, kShown), std::clamp(at.z, -kShown, kShown));
    arrow(ui.draw(), p.x, p.y, yaw_, 17.0f, rgb(0xFF5A4A));
}

void Match::drawControls(Ui& ui, GLuint mapPicture) const {
    drawCompass(ui);
    drawMiniMap(ui, mapPicture);
    UiRenderer& draw = ui.draw();

    const bool steers = player_.travel() != Travel::kPlane;
    if (steers) {
        const Point2 center = controls_.stickCenter();
        const float r = MatchControls::kStickRadius;
        draw.panel({center.x - r, center.y - r, r * 2.0f, r * 2.0f},
                   {Color{9, 16, 44, 90}, Color{9, 16, 44, 90}, colors::kWhite.withAlpha(0.55f), 3.0f, r, 0.0f});
        const Point2 knob = controls_.stickKnob();
        const Color color = colors::kWhite.withAlpha(player_.sprinting() ? 1.0f : 0.85f);
        draw.panel({knob.x - 44.0f, knob.y - 44.0f, 88.0f, 88.0f}, {color, color, {}, 0.0f, 44.0f, 0.0f});
    }

    for (const MatchControls::Button& button : controls_.buttons()) {
        Icon icon = Icon::kPause;
        bool on = false;
        switch (button.id) {
            case MatchButton::kNone:
            case MatchButton::kMap: continue;  // the small map is its own button
            case MatchButton::kPause: icon = Icon::kPause; break;
            case MatchButton::kJump: icon = Icon::kJump; break;
            case MatchButton::kCrouch:
                icon = Icon::kCrouch;
                on = player_.stance() == Stance::kCrouch;
                break;
            case MatchButton::kProne:
                icon = Icon::kProne;
                on = player_.stance() == Stance::kProne;
                break;
            case MatchButton::kSprint:
                icon = Icon::kRun;
                on = sprintOn_ || controls_.wantsSprint();
                break;
            case MatchButton::kAct: icon = Icon::kParachute; on = true; break;
        }
        const float r = button.radius;
        const Rect circle{button.x - r, button.y - r, r * 2.0f, r * 2.0f};
        const bool held = controls_.held(button.id);
        if (on) {
            draw.glow(circle, colors::kGold.withAlpha(0.45f), 22.0f, r);
        }
        const Color fill = held ? Color{70, 110, 190, 210} : Color{9, 16, 44, 150};
        draw.panel(circle, {fill, fill, on ? colors::kGold : colors::kWhite.withAlpha(0.60f),
                            on ? 5.0f : 3.0f, r, 0.0f});
        draw.icon(icon, button.x, button.y, r * 1.18f, on ? colors::kGoldLight : colors::kWhite);
        if (button.id == MatchButton::kAct) {
            ui.title(player_.travel() == Travel::kPlane ? "JUMP" : "OPEN", button.x, button.y + r + 26.0f,
                     36.0f, colors::kGoldLight);
        }
    }

    const float middle = ui.width() * 0.5f;
    if (player_.travel() == Travel::kPlane) {
        ui.title(canJumpOut() ? "Tap JUMP to leave the plane" : "Flying to the island...", middle,
                 150.0f, 34.0f, colors::kWhite);
    } else if (player_.travel() == Travel::kFalling || player_.travel() == Travel::kGliding) {
        char text[48];
        std::snprintf(text, sizeof(text), "%d m", static_cast<int>(player_.heightOverGround(world_) + 0.5f));
        ui.title(text, middle, 150.0f, 50.0f, colors::kGoldLight);
        ui.title(player_.travel() == Travel::kFalling ? "Steer with the stick. Look down to dive."
                                                      : "Steer with the stick to choose where to land.",
                 middle, 200.0f, 26.0f, colors::kWhite);
    } else if (placeShown_ > 0.0f) {
        const float alpha = std::min({1.0f, placeShown_, (3.2f - placeShown_) * 4.0f});
        TextStyle style;
        style.face = Face::kTitle;
        style.size = 58.0f;
        style.align = Align::kCenter;
        style.color = colors::kWhite.withAlpha(alpha);
        style.outline = colors::kInk.withAlpha(alpha);
        style.outlineWidth = 5.0f;
        draw.text(placeName_, middle, 170.0f, style);
    }
}

}  // namespace totoyo
