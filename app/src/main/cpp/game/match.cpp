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

// Rows with things to pick up, right of the crosshair.
Rect nearbyRow(const Ui& ui, int row) {
    const float left = std::max(ui.width() * 0.5f + 66.0f, ui.right() - 812.0f);
    return {left, 262.0f + 62.0f * static_cast<float>(row), ui.right() - 508.0f - left, 56.0f};
}

// The rifle on top, pistol and fists side by side below it.
Rect weaponBox(const Ui& ui, std::size_t weapon) {
    constexpr float kWidth = 344.0f;
    const float left = ui.right() - kWidth - 2.0f;
    constexpr float kHalf = kWidth * 0.5f - 3.0f;
    return weapon == 0   ? Rect{left, 10.0f, kWidth, 128.0f}
           : weapon == 1 ? Rect{left, 144.0f, kHalf, 112.0f}
                         : Rect{left + kHalf + 6.0f, 144.0f, kHalf, 112.0f};
}

}  // namespace

void MatchModels::build() {
    MeshBuilder planeShape;
    props::plane(planeShape);
    plane.upload(planeShape);
    MeshBuilder chuteShape;
    props::parachute(chuteShape, rgb(0xE8483C));
    parachute.upload(chuteShape);
    battle.build();
}

void Match::start(uint32_t seed) {
    player_.board(Flight::across(static_cast<float>(seed % 1000) / 1000.0f));
    motion_.reset();
    controls_.release();
    battle_.start(world_, seed);
    cues_.clear();
    aim_ = 0.0f;
    sinceShot_ = 10.0f;
    sinceEliminated_ = 0.0f;
    stepsHeard_ = 0;
    lastTravel_ = Travel::kPlane;
    aimOn_ = throwing_ = tired_ = eliminated_ = false;
    yaw_ = player_.heading();
    pitch_ = -0.22f;
    sprintOn_ = false;
    camera_.verticalDegrees = 55.0f;
    cameraNew_ = true;
    placeName_.clear();
    placeShown_ = 0.0f;
}

bool Match::onFeet() const {
    return player_.travel() == Travel::kGround || player_.travel() == Travel::kAir;
}

float Match::windVolume() const {
    switch (player_.travel()) {
        case Travel::kFalling: return 1.0f;
        case Travel::kGliding: return 0.40f;
        case Travel::kPlane: return 0.30f;
        default: return std::clamp((-player_.velocity().y - 6.0f) / 16.0f, 0.0f, 0.8f);
    }
}

void Match::hear(Vec3 place, float* volume, float* side) const {
    const Vec3 way = place - camera_.eye;
    const float distance = length(way);
    *volume = 1.0f / (1.0f + distance * distance / 700.0f);
    const Vec3 right{std::cos(yaw_), 0.0f, std::sin(yaw_)};
    *side = distance > 0.5f ? 0.75f * dot(way, right) / distance : 0.0f;
}

bool Match::canJumpOut() const {
    return player_.travel() == Travel::kPlane && player_.flight().overIsland();
}

void Match::update(Ui& ui, const std::vector<PointerEvent>& events, float unitsPerPixel,
                   bool active, float lookSpeed, float stepSeconds) {
    using Button = MatchControls::Button;
    const float right = ui.right();
    const float left = ui.left();
    std::vector<Button> buttons = {{MatchButton::kMap, left + 128.0f, 138.0f, 122.0f, 0.0f},
                                   {MatchButton::kPause, left + 300.0f, 52.0f, 38.0f, 0.0f}};
    const Inventory& bag = battle_.bag();
    if (canJumpOut() || player_.travel() == Travel::kFalling) {
        buttons.push_back({MatchButton::kAct, right - 190.0f, 690.0f, 104.0f, 0.0f});
    } else if (onFeet()) {
        // The big fire button first: where buttons touch, it wins.
        buttons.push_back({MatchButton::kFire, right - 262.0f, 606.0f, 92.0f, 0.0f});
        buttons.push_back({MatchButton::kFireLeft, left + 346.0f, 404.0f, 58.0f, 0.0f});
        buttons.push_back({MatchButton::kAim, right - 80.0f, 470.0f, 60.0f, 0.0f});
        buttons.push_back({MatchButton::kJump, right - 74.0f, 620.0f, 62.0f, 0.0f});
        buttons.push_back({MatchButton::kCrouch, right - 92.0f, 780.0f, 62.0f, 0.0f});
        buttons.push_back({MatchButton::kProne, right - 254.0f, 812.0f, 56.0f, 0.0f});
        buttons.push_back({MatchButton::kReload, right - 436.0f, 560.0f, 50.0f, 0.0f});
        buttons.push_back({MatchButton::kSprint, left + 210.0f, 478.0f, 58.0f, 0.0f});
        buttons.push_back({MatchButton::kBag, left + 62.0f, 336.0f, 50.0f, 0.0f});
        buttons.push_back({MatchButton::kMedkit, left + 62.0f, 458.0f, 50.0f, 0.0f});
        if (bag.grenades() > 0) {
            buttons.push_back({MatchButton::kGrenade, right - 420.0f, 742.0f, 56.0f, 0.0f});
        }
        constexpr MatchButton kSlots[] = {MatchButton::kRifle, MatchButton::kPistol, MatchButton::kFists};
        for (std::size_t i = 0; i < kWeaponCount; ++i) {
            const Rect box = weaponBox(ui, i);
            buttons.push_back({kSlots[i], box.centerX(), box.centerY(), box.h * 0.5f, box.w * 0.5f});
        }
        for (std::size_t i = 0; i < battle_.nearby().size(); ++i) {
            const Rect row = nearbyRow(ui, static_cast<int>(i));
            buttons.push_back({static_cast<MatchButton>(static_cast<int>(MatchButton::kPick0) + static_cast<int>(i)),
                               row.centerX(), row.centerY(), row.h * 0.5f + 3.0f, row.w * 0.5f});
        }
    }
    controls_.layout(ui, std::move(buttons));
    cues_.clear();
    if (!active) {
        controls_.release();
        throwing_ = false;
        return;
    }
    controls_.update(events, unitsPerPixel);
    if (eliminated_) {
        // Lies still while the camera keeps running.
        controls_.release();
        sinceEliminated_ += stepSeconds;
        updateBattle(stepSeconds);
        updateCamera(stepSeconds);
        return;
    }

    // Aiming moves slower, for small corrections.
    const float turn = lookSpeed * (1.0f - 0.52f * aim_);
    yaw_ = std::remainder(yaw_ + controls_.lookX() * 0.0042f * turn, 2.0f * kPi);
    pitch_ = std::clamp(pitch_ - controls_.lookY() * 0.0034f * turn, -1.25f, 0.95f);

    PlayerInput input;
    input.moveX = controls_.moveX();
    input.moveY = controls_.moveY();
    input.lookYaw = yaw_;
    input.lookPitch = pitch_;
    if (controls_.pressed(MatchButton::kSprint)) {
        sprintOn_ = !sprintOn_;
        aimOn_ = false;
    }
    // Stopping or lying down ends the sprint.
    if (input.moveY < 0.2f && player_.speed() > 0.5f) {
        sprintOn_ = false;
    }
    input.jump = controls_.pressed(MatchButton::kJump) || controls_.pressed(MatchButton::kAct);
    input.crouch = controls_.pressed(MatchButton::kCrouch);
    input.prone = controls_.pressed(MatchButton::kProne);
    const bool firing = controls_.held(MatchButton::kFire) || controls_.held(MatchButton::kFireLeft);
    if (input.crouch || input.prone || firing) {
        sprintOn_ = false;
    }
    if (controls_.pressed(MatchButton::kAim)) {
        aimOn_ = !aimOn_;
        sprintOn_ = false;
    }
    aimOn_ = aimOn_ && onFeet() && bag.current() != Weapon::kFists && !bag.healing();
    input.sprint = (sprintOn_ || controls_.wantsSprint()) && !tired_ && !firing && !aimOn_ && !bag.healing();
    input.face = firing || aimOn_ || throwing_ || sinceShot_ < 0.7f;
    input.slow = bag.healing() ? 0.40f : aimOn_ ? 0.62f : 1.0f;
    player_.update(world_, input, stepSeconds);

    // Running uses energy. Empty, it needs a moment to come back.
    if (player_.sprinting()) {
        tired_ = !battle_.bag().spendEnergy(stepSeconds * 5.5f);
    } else {
        battle_.bag().restEnergy(stepSeconds * 9.0f);
        tired_ = tired_ && bag.energy() < 20.0f;
    }

    // Sounds of the body.
    const Travel travel = player_.travel();
    if (travel != lastTravel_) {
        if (travel == Travel::kGliding) {
            cues_.push_back({Sound::kParachute, 1.0f, false, {}});
        } else if (travel == Travel::kSwimming) {
            cues_.push_back({Sound::kStepWater, 1.0f, false, {}});
        } else if (travel == Travel::kAir && input.jump) {
            cues_.push_back({Sound::kJump, 0.6f, false, {}});
        } else if (travel == Travel::kGround && lastTravel_ != Travel::kSwimming) {
            cues_.push_back({Sound::kLand, 0.8f, false, {}});
        }
        lastTravel_ = travel;
    }
    // Falls from more than one floor hurt.
    if (const float landing = player_.takeLandingSpeed(); landing > 12.0f) {
        battle_.hurtPlayer((landing - 12.0f) * 9.0f, cues_);
    }
    updateBattle(stepSeconds);

    HeroMotion::Hands hands;
    hands.held = bag.current() == Weapon::kRifle    ? HeroPose::Held::kRifle
                 : bag.current() == Weapon::kPistol ? HeroPose::Held::kPistol
                                                    : HeroPose::Held::kNothing;
    hands.aiming = hands.held != HeroPose::Held::kNothing && !player_.sprinting() &&
                   (firing || aimOn_ || sinceShot_ < 0.7f);
    hands.pitch = pitch_;
    hands.reload = bag.reloadProgress();
    hands.rifleOnBack = bag.owns(Weapon::kRifle) && bag.current() != Weapon::kRifle;
    hands.pack = bag.packLevel();
    hands.packDesign = packDesign_;
    hands.strafe = input.face;
    hands.punch = battle_.punched();
    hands.shot = battle_.shot();
    hands.thrown = battle_.thrown();
    pose_ = motion_.update(player_, hands, stepSeconds);

    if (motion_.steps() != stepsHeard_) {
        stepsHeard_ = motion_.steps();
        if (travel == Travel::kGround) {
            const Vec3 at = player_.position();
            const float ground = world_.groundAt(at.x, at.z);
            const bool hard = at.y > ground + 0.03f;
            const float loud = player_.stance() == Stance::kStand ? 0.30f + 0.045f * player_.speed() : 0.16f;
            cues_.push_back({at.y < -0.02f ? Sound::kStepWater : hard ? Sound::kStepHard : Sound::kStepGrass,
                             loud, false, {}});
        }
    }
    if (bag.health() <= 0.0f) {
        eliminated_ = true;
        aimOn_ = sprintOn_ = false;
    }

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

void Match::updateBattle(float stepSeconds) {
    const Inventory& bag = battle_.bag();
    BattleInput input;
    const bool alive = !eliminated_;
    input.fire = alive && (controls_.held(MatchButton::kFire) || controls_.held(MatchButton::kFireLeft));
    input.fireNew = alive && (controls_.pressed(MatchButton::kFire) || controls_.pressed(MatchButton::kFireLeft));
    // A tap can start and end within one frame.
    input.fire = input.fire || input.fireNew;
    input.aiming = aimOn_;
    input.reload = controls_.pressed(MatchButton::kReload);
    input.heal = controls_.pressed(MatchButton::kMedkit);
    const bool holding = controls_.held(MatchButton::kGrenade) || controls_.pressed(MatchButton::kGrenade);
    input.holdGrenade = holding;
    input.throwGrenade = throwing_ && !holding;
    throwing_ = holding && bag.grenades() > 0;
    constexpr MatchButton kSlots[] = {MatchButton::kRifle, MatchButton::kPistol, MatchButton::kFists};
    for (int i = 0; i < 3; ++i) {
        if (controls_.pressed(kSlots[i])) {
            // Touching the weapon in the hands reloads it.
            if (static_cast<int>(bag.current()) == i) {
                input.reload = true;
            } else {
                input.select = i;
            }
        }
    }
    for (int i = 0; i < static_cast<int>(Battle::kMostNearby); ++i) {
        if (controls_.pressed(static_cast<MatchButton>(static_cast<int>(MatchButton::kPick0) + i))) {
            input.pick = i;
        }
    }
    input.handsFree = onFeet() && alive;
    input.feet = player_.position();
    const float shoulder = player_.stance() == Stance::kStand    ? 1.42f
                           : player_.stance() == Stance::kCrouch ? 1.00f
                                                                 : 0.38f;
    input.chest = input.feet + Vec3{0.0f, shoulder, 0.0f};
    HeroPose pose = pose_;
    pose.aimPitch = pitch_;
    input.look = lookDirection(yaw_, pitch_);
    if (pose.held == HeroPose::Held::kNothing) {
        input.muzzle = input.chest + input.look * 0.6f;
    } else {
        input.muzzle = Hero::muzzle(Mat4::translation(input.feet) * facing(yaw_), pose);
    }
    input.eye = camera_.eye;
    input.reach = cameraReach_;
    input.speed = player_.speed();
    input.steady = player_.stance() == Stance::kStand ? 1.0f : player_.stance() == Stance::kCrouch ? 0.72f : 0.50f;
    battle_.update(world_, input, stepSeconds, cues_);

    sinceShot_ = battle_.shot() || battle_.punched() || battle_.thrown() ? 0.0f : sinceShot_ + stepSeconds;
    pitch_ = std::clamp(pitch_ + battle_.kickUp(), -1.25f, 0.95f);
    yaw_ = std::remainder(yaw_ + battle_.kickSide(), 2.0f * kPi);
}

void Match::updateCamera(float stepSeconds) {
    float reach = 2.75f;
    float height = 1.42f;
    float shoulder = 0.50f;
    switch (player_.travel()) {
        case Travel::kPlane: reach = 34.0f; height = 2.0f; shoulder = 0.0f; break;
        case Travel::kFalling: reach = 6.0f; height = 1.1f; shoulder = 0.0f; break;
        case Travel::kGliding: reach = 10.0f; height = 3.0f; shoulder = 0.0f; break;
        case Travel::kSwimming: reach = 3.2f; height = 1.50f; break;
        default:
            if (player_.stance() == Stance::kCrouch) {
                height = 1.05f;
                reach = 2.45f;
            } else if (player_.stance() == Stance::kProne) {
                height = 0.66f;
                reach = 2.9f;
            }
            break;
    }
    const float ease = cameraNew_ ? 1.0f : 1.0f - std::exp(-stepSeconds * 9.0f);
    aim_ += ((aimOn_ ? 1.0f : 0.0f) - aim_) * (cameraNew_ ? 1.0f : 1.0f - std::exp(-stepSeconds * 14.0f));
    // With a backpack on, the camera needs to go further to the side.
    const bool loadedBack = battle_.bag().packLevel() > 0;
    reach += ((loadedBack ? 2.30f : 1.95f) - reach) * aim_;
    shoulder += (loadedBack ? 0.36f : 0.18f) * aim_;
    if (eliminated_) {
        height = 0.9f;
        reach = 5.5f;
    }
    pivotHeight_ += (height - pivotHeight_) * ease;
    // A wider view makes speed feel faster.
    const float wide = player_.sprinting() || player_.travel() == Travel::kFalling ? 59.0f : 55.0f;
    const float zoomed = battle_.bag().current() == Weapon::kRifle ? 30.0f : 38.0f;
    camera_.verticalDegrees += (wide + (zoomed - wide) * aim_ - camera_.verticalDegrees) *
                               (aimOn_ ? ease : ease * 0.6f);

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
    environment.fogStart = 120.0f;
    environment.fogEnd = 1100.0f;
    renderer.begin(camera_, environment, aspect, seconds);

    const Vec3 at = player_.position();
    const bool flying = player_.travel() == Travel::kPlane;
    const auto drawPlayer = [&] {
        if (flying) {
            renderer.mesh(models.plane, Mat4::translation(at) * facing(player_.heading()) *
                                            Mat4::rotationY(-kPi * 0.5f));
        } else if (cameraReach_ > 0.75f || renderer.drawingShadows()) {
            hero.draw(renderer, playerPlace(), pose_, &models.battle.gear);
            if (player_.travel() == Travel::kGliding) {
                constexpr float kScale = 1.5f;
                renderer.mesh(models.parachute,
                              Mat4::translation(at + Vec3{0.0f, 1.42f - 0.75f * kScale, 0.0f}) *
                                  facing(player_.heading()) *
                                  Mat4::rotationX(std::sin(seconds * 1.3f) * 0.05f) *
                                  Mat4::scaling({kScale, kScale, kScale}));
            }
        }
    };
    // Shadows cover what is near in front of the camera. High up they cover much more.
    const float high = std::max(0.0f, player_.heightOverGround(world_));
    const float radius = std::clamp(26.0f + high * 1.1f, 26.0f, 170.0f);
    const Vec3 ahead{std::sin(yaw_), 0.0f, -std::cos(yaw_)};
    const Vec3 center = at + ahead * (radius * 0.62f) + Vec3{0.0f, -high * 0.8f, 0.0f};
    renderer.shadows(center, radius, [&] {
        drawPlayer();
        battle_.draw(renderer, models.battle, camera_.eye, seconds, packDesign_);
        models.world.draw(renderer, camera_.eye);
    });
    renderer.startPicture();
    drawPlayer();
    battle_.draw(renderer, models.battle, camera_.eye, seconds, packDesign_);
    models.world.draw(renderer, camera_.eye);
    if (high < 30.0f) {
        constexpr float kGrassRange[] = {0.0f, 26.0f, 42.0f};
        if (renderer.quality() > 0) {
            renderer.grass(models.world.ground(), kGrassRange[renderer.quality()]);
        }
    }
    renderer.water(0.0f, &models.world.ground());
    renderer.sky(skyTexture);
    if (player_.travel() == Travel::kGround || player_.travel() == Travel::kAir) {
        const float floor = world_.floorAt(at.x, at.z, 0.2f, at.y + 0.3f);
        const float spot = player_.stance() == Stance::kProne ? 0.85f : 0.52f;
        // On open ground the spot leans with the slope.
        const bool open = floor - world_.groundAt(at.x, at.z) < 0.02f;
        const Vec3 normal = open ? world_.groundNormalAt(at.x, at.z) : Vec3{0.0f, 1.0f, 0.0f};
        renderer.groundShadow({at.x, floor + 0.04f, at.z}, spot, normal);
    }
    battle_.drawEffects(renderer, models.battle, camera_.eye, seconds);
}

void Match::drop(Loot loot, int amount) {
    battle_.drop(world_, loot, amount, player_.position(), player_.heading(), cues_);
}

Mat4 Match::playerPlace() const {
    const Vec3 at = player_.position();
    if (eliminated_) {
        // Falls onto the back.
        const float t = std::min(1.0f, sinceEliminated_ / 0.55f);
        return Mat4::translation(at + Vec3{0.0f, 0.16f * t, 0.0f}) * facing(player_.heading()) *
               Mat4::rotationX(-1.5f * t * t);
    }
    if (player_.travel() != Travel::kGround || player_.stance() != Stance::kProne) {
        return Mat4::translation(at) * facing(player_.heading());
    }
    // Lying on a slope follows the ground.
    const Vec3 ahead{std::sin(player_.heading()), 0.0f, -std::cos(player_.heading())};
    const float limit = at.y + 0.6f;
    const float front = world_.floorAt(at.x + ahead.x * 0.7f, at.z + ahead.z * 0.7f, 0.1f, limit);
    const float back = world_.floorAt(at.x - ahead.x * 0.7f, at.z - ahead.z * 0.7f, 0.1f, limit);
    return Mat4::translation({at.x, (front + back) * 0.5f, at.z}) * facing(player_.heading()) *
           Mat4::rotationX(-std::atan2(front - back, 1.4f));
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

void Match::drawCrosshair(Ui& ui) const {
    const float x = ui.width() * 0.5f;
    const float y = ui.height() * 0.5f;
    const Inventory& bag = battle_.bag();
    UiRenderer& draw = ui.draw();
    const auto line = [&draw](Rect rect, Color color) {
        draw.panel(rect.grown(1.5f), {colors::kInk.withAlpha(0.55f), colors::kInk.withAlpha(0.55f)});
        draw.panel(rect, {color, color});
    };
    if (bag.current() == Weapon::kFists) {
        draw.panel({x - 4.0f, y - 4.0f, 8.0f, 8.0f},
                   {colors::kWhite, colors::kWhite, colors::kInk.withAlpha(0.6f), 1.5f, 4.0f, 0.0f});
    } else {
        // The gap shows how far shots can miss.
        const float perRadian = ui.height() * 0.5f / std::tan(camera_.verticalDegrees * kPi / 360.0f);
        const float gap = 7.0f + battle_.spread() * perRadian;
        const Color color = colors::kWhite;
        line({x - gap - 16.0f, y - 1.5f, 16.0f, 3.0f}, color);
        line({x + gap, y - 1.5f, 16.0f, 3.0f}, color);
        line({x - 1.5f, y - gap - 16.0f, 3.0f, 16.0f}, color);
        line({x - 1.5f, y + gap, 3.0f, 16.0f}, color);
        line({x - 1.5f, y - 1.5f, 3.0f, 3.0f}, rgb(0xFF5A4A));
    }
    // Four strokes for a hit, red when the target goes down.
    if (const float left = 1.0f - battle_.sinceHit() / 0.24f; left > 0.0f) {
        const Color color = (battle_.lastHitDown() ? rgb(0xFF4A3A) : colors::kWhite).withAlpha(left);
        for (int i = 0; i < 4; ++i) {
            const float sx = i % 2 == 0 ? 1.0f : -1.0f;
            const float sy = i < 2 ? 1.0f : -1.0f;
            const auto at = [&](float along, float across) {
                return Point2{x + sx * (along + across), y + sy * (along - across)};
            };
            draw.polygon({at(13.0f, -1.6f), at(13.0f, 1.6f), at(29.0f, 1.6f), at(29.0f, -1.6f)}, color);
        }
    }
    const bool heals = bag.healing();
    if (heals || bag.reloading()) {
        const Rect bar{x - 130.0f, y + 128.0f, 260.0f, 20.0f};
        ui.title(heals ? "Healing" : "Reloading", x, y + 104.0f, 28.0f, colors::kWhite);
        ui.progressBar(bar, heals ? bag.healProgress() : bag.reloadProgress());
    } else if (bag.data().magazine > 0 && bag.loaded(bag.current()) == 0) {
        ui.title(bag.spare(bag.current()) > 0 ? "Reload" : "No ammo", x, y + 104.0f, 30.0f, rgb(0xFF7A6A));
    }
}

void Match::drawHits(Ui& ui, const SceneRenderer& renderer) const {
    for (const Battle::Number& number : battle_.numbers()) {
        float x = 0.0f;
        float y = 0.0f;
        if (!renderer.project(number.place + Vec3{0.0f, 0.25f + number.age * 0.7f, 0.0f}, &x, &y)) {
            continue;
        }
        const float alpha = std::min(1.0f, (0.8f - number.age) * 4.0f);
        TextStyle style;
        style.face = Face::kTitle;
        style.size = (number.head ? 46.0f : 36.0f) * (1.0f + 0.5f * std::max(0.0f, 1.0f - number.age * 9.0f));
        style.align = Align::kCenter;
        style.color = (number.head ? colors::kGoldLight : colors::kWhite).withAlpha(alpha);
        style.outline = colors::kInk.withAlpha(alpha);
        style.outlineWidth = 3.5f;
        ui.draw().text(std::to_string(static_cast<int>(number.damage + 0.5f)), x * ui.width() + 34.0f,
                       y * ui.height(), style);
    }
    // What was picked up, newest at the bottom.
    float y = ui.height() * 0.5f + 190.0f;
    for (auto note = battle_.notes().rbegin(); note != battle_.notes().rend(); ++note) {
        const float alpha = std::min(1.0f, (2.6f - note->age) * 2.5f);
        constexpr Icon kIcons[kLootCount] = {Icon::kRifle, Icon::kPistol, Icon::kBullet, Icon::kBullet,
                                             Icon::kGrenade, Icon::kMedkit, Icon::kCan, Icon::kBag};
        const float width = ui.font().measure(Face::kBody, 25.0f, note->text) + 74.0f;
        const Rect box{ui.width() * 0.5f - width * 0.5f, y - 20.0f, width, 40.0f};
        const Color back = Color{9, 16, 44, 255}.withAlpha(alpha * 0.62f);
        ui.draw().panel(box, {back, back, {}, 0.0f, 6.0f, 0.0f});
        ui.draw().icon(kIcons[static_cast<std::size_t>(note->loot)], box.x + 28.0f, y, 28.0f,
                       colors::kGoldLight.withAlpha(alpha));
        ui.label(note->text, box.x + 54.0f, y, 25.0f, colors::kWhite.withAlpha(alpha));
        y += 46.0f;
    }
}

void Match::drawWeapons(Ui& ui) const {
    const Inventory& bag = battle_.bag();
    UiRenderer& draw = ui.draw();
    for (std::size_t i = 0; i < kWeaponCount; ++i) {
        const auto weapon = static_cast<Weapon>(i);
        const Rect box = weaponBox(ui, i);
        const bool on = bag.current() == weapon;
        const bool owned = bag.owns(weapon);
        if (on) {
            draw.glow(box, colors::kLine.withAlpha(0.55f), 12.0f, 6.0f);
        }
        draw.panel(box, {on ? Color{30, 58, 124, 225} : Color{14, 26, 66, 175},
                         on ? Color{14, 30, 78, 225} : Color{9, 16, 44, 175},
                         on ? colors::kLine.withAlpha(1.0f) : colors::kWhite.withAlpha(0.22f), on ? 3.0f : 2.0f,
                         6.0f, 0.0f});
        // Cut corner.
        draw.polygon({{box.right() - 22.0f, box.y}, {box.right(), box.y}, {box.right(), box.y + 22.0f}},
                     on ? colors::kLine.withAlpha(1.0f) : colors::kWhite.withAlpha(0.30f));
        const Color ink = owned ? colors::kWhite : colors::kWhite.withAlpha(0.25f);
        const auto rounds = [&](float x, float y, float size, float spareSize) {
            const std::string loaded = std::to_string(bag.loaded(weapon));
            const bool few = bag.loaded(weapon) <= kWeapons[i].magazine / 5;
            ui.label(loaded, x, y, size, few ? rgb(0xFF7A6A) : colors::kWhite, Align::kLeft, Face::kTitle);
            ui.label("/" + std::to_string(bag.spare(weapon)),
                     x + ui.font().measure(Face::kTitle, size, loaded) + 7.0f, y + size * 0.13f, spareSize,
                     colors::kWhite, Align::kLeft, Face::kTitle);
        };
        const auto bar = [&](Rect rect) {
            const float part = kWeapons[i].magazine > 0 ? static_cast<float>(bag.loaded(weapon)) /
                                                              static_cast<float>(kWeapons[i].magazine)
                                                        : 0.0f;
            const Color back = colors::kWhite.withAlpha(0.22f);
            draw.panel(rect, {back, back, {}, 0.0f, 2.0f, 0.0f});
            if (part > 0.0f) {
                draw.panel({rect.x, rect.y, rect.w * std::min(1.0f, part), rect.h},
                           {colors::kWhite, colors::kWhite, {}, 0.0f, 2.0f, 0.0f});
            }
        };
        if (weapon == Weapon::kRifle) {
            draw.icon(Icon::kRifle, box.right() - 100.0f, box.y + 46.0f, 172.0f, ink);
            if (!owned) {
                ui.label("Empty", box.x + 18.0f, box.y + 46.0f, 30.0f, ink);
                continue;
            }
            rounds(box.x + 16.0f, box.y + 40.0f, 52.0f, 27.0f);
            const bool quick = on && bag.canReload();
            ui.label(quick ? "Quick Reload" : bag.reloading() && on ? "Reloading..." : kWeapons[i].name, box.x + 17.0f,
                     box.y + 86.0f, 24.0f, quick ? colors::kGoldLight : colors::kWhite, Align::kLeft, Face::kTitle);
            bar({box.x + 14.0f, box.bottom() - 20.0f, box.w - 28.0f, 9.0f});
        } else if (weapon == Weapon::kPistol) {
            draw.icon(Icon::kPistol, box.x + 80.0f, box.y + 37.0f, 66.0f, ink);
            if (!owned) {
                ui.label("Empty", box.centerX(), box.bottom() - 24.0f, 24.0f, ink, Align::kCenter);
                continue;
            }
            rounds(box.x + 14.0f, box.y + 80.0f, 31.0f, 22.0f);
            bar({box.x + 12.0f, box.bottom() - 13.0f, box.w - 24.0f, 5.0f});
        } else {
            draw.icon(Icon::kFist, box.centerX() + 10.0f, box.y + 45.0f, 72.0f, ink);
            draw.icon(Icon::kInfinity, box.x + 30.0f, box.bottom() - 24.0f, 34.0f, ink);
        }
    }
}

void Match::drawNearby(Ui& ui, const Thumbnails& pictures) const {
    const std::vector<std::size_t>& nearby = battle_.nearby();
    if (nearby.empty()) {
        return;
    }
    const Rect first = nearbyRow(ui, 0);
    ui.title("Tap to pick up", first.x + 8.0f, first.y - 20.0f, 23.0f, colors::kWhite, Align::kLeft);
    const Inventory& bag = battle_.bag();
    for (std::size_t i = 0; i < nearby.size(); ++i) {
        const LootItem& item = battle_.loot()[nearby[i]];
        const Rect row = nearbyRow(ui, static_cast<int>(i));
        const bool held = controls_.held(static_cast<MatchButton>(static_cast<int>(MatchButton::kPick0) + static_cast<int>(i)));
        const bool fits = bag.room(item.loot, item.amount) > 0;
        const Color fill = held ? Color{70, 110, 190, 230} : Color{12, 22, 58, 200};
        ui.draw().panel(row, {fill, fill, fits ? colors::kLine.withAlpha(0.65f) : colors::kWhite.withAlpha(0.18f),
                              2.0f, 7.0f, 0.0f});
    }
    // All pictures together, because every change between pictures and boxes costs time.
    for (std::size_t i = 0; i < nearby.size(); ++i) {
        const LootItem& item = battle_.loot()[nearby[i]];
        const Rect row = nearbyRow(ui, static_cast<int>(i));
        const Rect square{row.x + 4.0f, row.y + 1.0f, 54.0f, 54.0f};
        const float opacity = bag.room(item.loot, item.amount) > 0 ? 1.0f : 0.45f;
        if (item.loot == Loot::kBackpack) {
            pictures.drawPack(ui.draw(), square, packDesign_, item.amount, opacity);
        } else {
            pictures.draw(ui.draw(), square, item.loot, opacity);
        }
    }
    for (std::size_t i = 0; i < nearby.size(); ++i) {
        const LootItem& item = battle_.loot()[nearby[i]];
        const Rect row = nearbyRow(ui, static_cast<int>(i));
        const bool weapon = item.loot == Loot::kRifle || item.loot == Loot::kPistol;
        const bool pack = item.loot == Loot::kBackpack;
        const bool fits = bag.room(item.loot, item.amount) > 0;
        const Color ink = fits ? colors::kWhite : colors::kSoft.withAlpha(0.65f);
        std::string right;
        if (!fits) {
            right = weapon ? "Owned" : pack ? "Worse" : "Full";
        } else if (pack) {
            right = "Lv." + std::to_string(item.amount);
        } else if (!weapon) {
            right = "x" + std::to_string(item.amount);
        }
        float free = row.w - 74.0f;
        if (!right.empty()) {
            ui.label(right, row.right() - 14.0f, row.centerY(), 23.0f, fits ? colors::kGoldLight : rgb(0xFF8A80),
                     Align::kRight);
            free -= ui.font().measure(Face::kBody, 23.0f, right) + 14.0f;
        }
        const float width = ui.font().measure(Face::kBody, 24.0f, lootName(item.loot));
        ui.label(lootName(item.loot), row.x + 64.0f, row.centerY(), 24.0f * std::min(1.0f, free / width), ink);
    }
}

void Match::drawHealth(Ui& ui) const {
    const Inventory& bag = battle_.bag();
    const float middle = ui.width() * 0.5f;
    UiRenderer& draw = ui.draw();
    const auto bar = [&](const char* name, float size, Rect rect, float part, Color high, Color low) {
        draw.panel(rect.grown(3.0f), {Color{9, 16, 44, 190}, Color{9, 16, 44, 190},
                                      colors::kWhite.withAlpha(0.55f), 2.0f, 6.0f, 0.0f});
        const float width = rect.w * std::clamp(part, 0.0f, 1.0f);
        if (width > 3.0f) {
            draw.panel({rect.x, rect.y, width, rect.h}, {high, low, {}, 0.0f, 3.5f, 0.0f});
        }
        ui.title(name, rect.x - 16.0f, rect.centerY(), size, colors::kWhite, Align::kRight);
    };
    const float health = bag.health() / Inventory::kFullHealth;
    const bool weak = health < 0.30f;
    const Rect rect{middle - 210.0f, 822.0f, 420.0f, 24.0f};
    bar("HP", 25.0f, rect, health, weak ? rgb(0xFF8A70) : rgb(0xF4FFF6), weak ? rgb(0xE5202B) : rgb(0x7FE6A2));
    bar("EP", 19.0f, {middle - 210.0f, 858.0f, 420.0f, 11.0f}, bag.energy() / Inventory::kFullEnergy,
        rgb(0xFFE36B), rgb(0xFFAE00));
    char text[24];
    std::snprintf(text, sizeof(text), "%d / %d", static_cast<int>(std::ceil(bag.health())),
                  static_cast<int>(Inventory::kFullHealth));
    ui.label(text, rect.centerX(), rect.centerY(), 20.0f, weak ? colors::kWhite : colors::kInk, Align::kCenter);

    // How many targets went down.
    const Rect count{middle + 340.0f, 14.0f, 132.0f, 58.0f};
    draw.panel(count, {Color{9, 16, 44, 150}, Color{9, 16, 44, 150}, {}, 0.0f, 6.0f, 0.0f});
    draw.icon(Icon::kTarget, count.x + 34.0f, count.centerY(), 38.0f, rgb(0xFF7A6A));
    ui.label(std::to_string(battle_.knockedDown()), count.right() - 38.0f, count.centerY(), 34.0f,
             colors::kWhite, Align::kCenter, Face::kTitle);

    // Red edges after damage.
    if (const float left = 1.0f - battle_.sinceHurt() / 0.7f; left > 0.0f) {
        const float w = ui.width();
        const float h = ui.height();
        const Color red = rgb(0xE5202B).withAlpha(0.45f * left);
        draw.glow({0.0f, -40.0f, w, 40.0f}, red, 130.0f);
        draw.glow({0.0f, h, w, 40.0f}, red, 130.0f);
        draw.glow({-40.0f, 0.0f, 40.0f, h}, red, 130.0f);
        draw.glow({w, 0.0f, 40.0f, h}, red, 130.0f);
    }
}

void Match::drawControls(Ui& ui, const SceneRenderer& renderer, const MatchModels& models) const {
    if (eliminated_) {
        return;
    }
    if (onFeet()) {
        drawCrosshair(ui);
        drawHits(ui, renderer);
        drawWeapons(ui);
        drawNearby(ui, models.pictures);
    }
    if (onFeet() || player_.travel() == Travel::kSwimming) {
        drawHealth(ui);
    }
    drawCompass(ui);
    drawMiniMap(ui, models.world.mapPicture());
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

    const Inventory& bag = battle_.bag();
    for (const MatchControls::Button& button : controls_.buttons()) {
        int count = -1;       // small number at the button
        bool useful = true;
        float iconSize = 1.18f;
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
            case MatchButton::kRifle:
            case MatchButton::kPistol:
            case MatchButton::kFists: continue;  // drawn with their ammo
            case MatchButton::kPick0:
            case MatchButton::kPick1:
            case MatchButton::kPick2:
            case MatchButton::kPick3:
            case MatchButton::kPick4:
            case MatchButton::kPick5: continue;  // drawn as a list
            case MatchButton::kFire:
            case MatchButton::kFireLeft:
                icon = bag.current() == Weapon::kFists ? Icon::kFist : Icon::kBullet;
                iconSize = 1.0f;
                break;
            case MatchButton::kAim:
                icon = Icon::kAim;
                on = aimOn_;
                useful = bag.current() != Weapon::kFists;
                break;
            case MatchButton::kReload:
                icon = Icon::kReload;
                useful = bag.canReload();
                break;
            case MatchButton::kGrenade:
                icon = Icon::kGrenade;
                count = bag.grenades();
                break;
            case MatchButton::kMedkit:
                // Shows what a touch would use.
                icon = bag.medkits() > 0 || bag.drinks() == 0 ? Icon::kMedkit : Icon::kCan;
                count = bag.medkits() > 0 ? bag.medkits() : bag.drinks();
                on = bag.healing();
                useful = on || bag.canHeal(Loot::kMedkit) || bag.canHeal(Loot::kDrink);
                break;
            case MatchButton::kBag: icon = Icon::kBag; break;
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
        draw.icon(icon, button.x, button.y, r * iconSize,
                  (on ? colors::kGoldLight : colors::kWhite).withAlpha(useful ? 1.0f : 0.35f));
        if (count >= 0) {
            const Rect badge{button.x + r * 0.45f, button.y + r * 0.35f, 36.0f, 32.0f};
            draw.panel(badge, {colors::kInk, colors::kInk, colors::kWhite.withAlpha(0.6f), 2.0f, 8.0f, 0.0f});
            ui.label(std::to_string(count), badge.centerX(), badge.centerY(), 23.0f,
                     count > 0 ? colors::kGoldLight : colors::kSoft, Align::kCenter);
        }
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
