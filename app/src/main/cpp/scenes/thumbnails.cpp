#include "scenes/thumbnails.h"

#include <cmath>
#include <string_view>

#include "core/log.h"
#include "scenes/props.h"

namespace totoyo {
namespace {

constexpr Gear kGear[] = {Gear::kRifleAmmo, Gear::kPistolAmmo, Gear::kGrenade, Gear::kMedkit, Gear::kDrink, Gear::kShellAmmo,
                          Gear::kHeavyAmmo, Gear::kArrowAmmo, Gear::kCellAmmo, Gear::kRocketAmmo, Gear::kScope2, Gear::kScope4,
                          Gear::kScope6};
constexpr int kGearCount = 13;  // the backpacks follow after these, then the guns
constexpr int kFirstScope = 10;
constexpr int kFirstGun = kGearCount + static_cast<int>(kPacks.size()) * 3;

struct Look {
    Vec3 middle;
    float size;  // half of what is visible
    float turn;
    float nod;
};
constexpr Look kLooks[kGearCount] = {
    {{0.0f, 0.09f, 0.0f}, 0.170f, 0.55f, 0.35f},  {{0.0f, 0.09f, 0.0f}, 0.170f, 0.55f, 0.35f},
    {{0.0f, 0.02f, 0.0f}, 0.105f, 0.50f, 0.20f},  {{0.0f, 0.11f, 0.0f}, 0.205f, 0.50f, 0.30f},
    {{0.0f, 0.077f, 0.0f}, 0.100f, 0.35f, 0.20f}, {{0.0f, 0.09f, 0.0f}, 0.170f, 0.55f, 0.35f},
    {{0.0f, 0.09f, 0.0f}, 0.170f, 0.55f, 0.35f},  {{0.0f, 0.17f, 0.0f}, 0.200f, 0.55f, 0.25f},
    {{0.0f, 0.09f, 0.0f}, 0.170f, 0.55f, 0.35f},  {{0.0f, 0.14f, 0.0f}, 0.170f, 0.45f, 0.25f},
    {{0.0f, 0.145f, 0.005f}, 0.105f, -1.05f, 0.22f}, {{0.0f, 0.145f, 0.025f}, 0.135f, -1.05f, 0.22f},
    {{0.0f, 0.145f, 0.045f}, 0.165f, -1.05f, 0.22f},
};

// Close combat weapons stand upright in their model.
Look lookOfGun(int id) {
    const Gun& gun = gunOf(id);
    if (gun.slot == Slot::kMelee) {
        const float tall = id == 21 ? 1.06f : id == 22 ? 0.44f : id == 23 ? 0.84f : 0.78f;
        return {{0.0f, tall * 0.5f - 0.12f, 0.0f}, tall * 0.54f, 0.35f, 0.0f};
    }
    if (gun.shot == Shot::kSticky) {
        return {{0.0f, 0.0f, 0.0f}, 0.10f, -0.5f, 0.2f};
    }
    if (gun.shot == Shot::kKnife) {
        return {{0.0f, 0.0f, 0.03f}, 0.19f, -1.2f, 0.15f};
    }
    if (gun.slot == Slot::kSide) {
        return {{0.0f, -0.01f, gun.muzzle * 0.30f}, 0.10f + gun.muzzle * 0.32f, -1.25f, 0.10f};
    }
    const float back = id == 33 ? 0.60f : id == 18 ? 0.56f : 0.38f;
    const float front = id == 24 || id == 25 ? 0.62f : id == 38 ? 0.78f : gun.muzzle;
    return {{0.0f, 0.02f, (front - back) * 0.5f}, (front + back) * 0.535f, -1.30f, 0.10f};
}

}  // namespace

void Thumbnails::build(SceneRenderer& renderer, const GearModels& gear) {
    constexpr int kSize = kCells * kPixels;
    destroy();
    GLint before = 0;
    GLint port[4];
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &before);
    glGetIntegerv(GL_VIEWPORT, port);
    glActiveTexture(GL_TEXTURE0);
    glGenTextures(1, &picture_);
    glBindTexture(GL_TEXTURE_2D, picture_);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, kSize, kSize);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    GLuint buffers[2];
    GLuint stores[2];
    glGenFramebuffers(2, buffers);
    glGenRenderbuffers(2, stores);
    glBindFramebuffer(GL_FRAMEBUFFER, buffers[1]);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, picture_, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, buffers[0]);
    const GLenum formats[] = {GL_RGBA8, GL_DEPTH_COMPONENT24};
    const GLenum places[] = {GL_COLOR_ATTACHMENT0, GL_DEPTH_ATTACHMENT};
    for (int i = 0; i < 2; ++i) {
        glBindRenderbuffer(GL_RENDERBUFFER, stores[i]);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, 4, formats[i], kSize, kSize);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, places[i], GL_RENDERBUFFER, stores[i]);
    }
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        LOG_ERROR("Could not draw the item pictures");
    }

    Environment light = props::environmentFor(0);
    light.sunDirection = {-0.45f, 0.75f, 0.70f};
    light.shadow = {0.62f, 0.66f, 0.80f};
    light.fogStart = 500.0f;
    light.fogEnd = 900.0f;
    const auto draw = [&](int id, const Mesh& mesh, const Look& look) {
        // Far away with a narrow view, so near parts do not look too large.
        Camera camera;
        camera.verticalDegrees = 14.0f;
        const float away = look.size / 0.12279f;
        camera.eye = {0.0f, std::sin(look.nod) * away, std::cos(look.nod) * away};
        camera.target = {};
        // The nearest visible place is 0.25 away, so small things are drawn larger.
        constexpr float kLarger = 10.0f;
        camera.eye = camera.eye * kLarger;
        glViewport(id % kCells * kPixels, id / kCells * kPixels, kPixels, kPixels);
        renderer.begin(camera, light, 1.0f, 0.0f);
        renderer.mesh(mesh, Mat4::scaling({kLarger, kLarger, kLarger}) * Mat4::rotationY(look.turn) *
                                Mat4::translation(look.middle * -1.0f),
                      look.size * kLarger * (id < kGearCount ? 0.014f : id < kFirstGun ? 0.006f : 0.010f));
    };
    glViewport(0, 0, kSize, kSize);
    renderer.begin({}, light, 1.0f, 0.0f);
    renderer.startPicture();
    glClearColor(0.05f, 0.08f, 0.18f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    for (int i = 0; i < kGearCount; ++i) {
        draw(i, gear[kGear[i]], kLooks[i]);
    }
    for (std::size_t design = 0; design < kPacks.size(); ++design) {
        for (int level = 1; level <= 3; ++level) {
            const float height = GearModels::kPackHeight[level - 1];
            const std::string_view id = kPacks[design].id;
            // Room for ears.
            const float more = id == "bunny" ? 0.40f : id == "cat" || id == "panda" ? 0.22f : 0.12f;
            const float middle = height * (0.5f + more * 0.45f);
            draw(kGearCount + static_cast<int>(design) * 3 + level - 1, gear.backpack(design, level),
                 {{0.0f, middle, 0.0f}, height * (0.60f + more * 0.5f), id == "dragon" ? 0.30f : 0.42f, 0.16f});
        }
    }
    for (std::size_t i = 1; i < kGunCount; ++i) {
        draw(kFirstGun + static_cast<int>(i) - 1, gear.gun(static_cast<int>(i)), lookOfGun(static_cast<int>(i)));
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, buffers[0]);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, buffers[1]);
    glBlitFramebuffer(0, 0, kSize, kSize, 0, 0, kSize, kSize, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(before));
    glViewport(port[0], port[1], port[2], port[3]);
    glDeleteFramebuffers(2, buffers);
    glDeleteRenderbuffers(2, stores);
}

void Thumbnails::destroy() {
    glDeleteTextures(1, &picture_);
    picture_ = 0;
}

void Thumbnails::cell(UiRenderer& ui, Rect square, int id, float opacity) const {
    constexpr float kStep = 1.0f / kCells;
    const float u = static_cast<float>(id % kCells) * kStep;
    const float v = static_cast<float>(id / kCells) * kStep;
    ui.setPicture(picture_);
    // OpenGL pictures start at the bottom.
    ui.picture(square, u, v + kStep, u + kStep, v, Color{}.withAlpha(opacity));
}

void Thumbnails::draw(UiRenderer& ui, Rect square, Loot loot, float opacity) const {
    int place = 0;
    switch (loot) {
        case Loot::kPistolAmmo: place = 1; break;
        case Loot::kGrenade: place = 2; break;
        case Loot::kMedkit: place = 3; break;
        case Loot::kDrink: place = 4; break;
        case Loot::kShellAmmo: place = 5; break;
        case Loot::kHeavyAmmo: place = 6; break;
        case Loot::kArrowAmmo: place = 7; break;
        case Loot::kCellAmmo: place = 8; break;
        case Loot::kRocketAmmo: place = 9; break;
        default: break;
    }
    cell(ui, square, place, opacity);
}

void Thumbnails::drawGun(UiRenderer& ui, Rect square, int gun, float opacity) const {
    if (gun == kDualId) {
        // A pair.
        const float part = square.w * 0.78f;
        cell(ui, {square.x, square.y, part, part}, kFirstGun + gun - 1, opacity);
        cell(ui, {square.right() - part, square.bottom() - part, part, part}, kFirstGun + gun - 1, opacity);
    } else if (gun > 0) {
        cell(ui, square, kFirstGun + gun - 1, opacity);
    }
}

void Thumbnails::drawScope(UiRenderer& ui, Rect square, int level, float opacity) const {
    cell(ui, square, kFirstScope + level - 1, opacity);
}

void Thumbnails::drawPack(UiRenderer& ui, Rect square, std::size_t design, int level, float opacity) const {
    cell(ui, square, kGearCount + static_cast<int>(design) * 3 + level - 1, opacity);
}

}  // namespace totoyo
