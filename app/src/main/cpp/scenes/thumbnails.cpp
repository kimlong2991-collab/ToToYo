#include "scenes/thumbnails.h"

#include <algorithm>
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
// The other pictures follow in this order. Their numbers depend on how much was downloaded.
int firstGun() { return kGearCount + static_cast<int>(kPacks.size()) * 3; }
int firstOutfit() { return firstGun() + static_cast<int>(kGunCount) - 1; }
int firstBlade() { return firstOutfit() + static_cast<int>(kOutfits.size()); }
int firstPet() { return firstBlade() + static_cast<int>(kBlades.size()); }
int firstRide() { return firstPet() + static_cast<int>(kPets.size()); }
int firstFeature() { return firstRide() + 2; }
int firstFinish() { return firstFeature() + 5; }
int firstCharm() { return firstFinish() + static_cast<int>(kFinishes.size()); }
int firstHair() { return firstCharm() + static_cast<int>(kCharms.size()); }
int pictures() { return firstHair() + static_cast<int>(kHairs.size()); }

struct GearLook {
    Vec3 middle;
    float size;
    float turn;
    float nod;
};
constexpr GearLook kLooks[kGearCount] = {
    {{0.0f, 0.09f, 0.0f}, 0.170f, 0.55f, 0.35f},  {{0.0f, 0.09f, 0.0f}, 0.170f, 0.55f, 0.35f},
    {{0.0f, 0.02f, 0.0f}, 0.105f, 0.50f, 0.20f},  {{0.0f, 0.11f, 0.0f}, 0.205f, 0.50f, 0.30f},
    {{0.0f, 0.077f, 0.0f}, 0.100f, 0.35f, 0.20f}, {{0.0f, 0.09f, 0.0f}, 0.170f, 0.55f, 0.35f},
    {{0.0f, 0.09f, 0.0f}, 0.170f, 0.55f, 0.35f},  {{0.0f, 0.17f, 0.0f}, 0.200f, 0.55f, 0.25f},
    {{0.0f, 0.09f, 0.0f}, 0.170f, 0.55f, 0.35f},  {{0.0f, 0.14f, 0.0f}, 0.170f, 0.45f, 0.25f},
    {{0.0f, 0.145f, 0.005f}, 0.105f, -1.05f, 0.22f}, {{0.0f, 0.145f, 0.025f}, 0.135f, -1.05f, 0.22f},
    {{0.0f, 0.145f, 0.045f}, 0.165f, -1.05f, 0.22f},
};

}  // namespace

// Close combat weapons stand upright in their model.
Thumbnails::Look Thumbnails::lookOfGun(int id) {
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

Thumbnails::Look Thumbnails::lookOf(SkinKind kind, std::size_t item) {
    switch (kind) {
        case SkinKind::kGun: return lookOfGun(static_cast<int>(item));
        case SkinKind::kOutfit: return {{0.0f, 1.47f, 0.0f}, 0.36f, 0.42f, 0.02f};
        case SkinKind::kBlade: return {{0.0f, 0.44f, 0.0f}, 0.64f, 0.0f, 0.0f};
        case SkinKind::kPet: return {{0.0f, 0.34f, 0.0f}, 0.42f, 0.45f, 0.08f};
        case SkinKind::kRide: return item == 0 ? Look{{0.0f, 0.86f, 0.0f}, 1.62f, 0.85f, 0.20f} : Look{{0.0f, 0.60f, 0.0f}, 0.92f, 1.05f, 0.14f};
        case SkinKind::kPack: break;
    }
    const float height = GearModels::kPackHeight[2];
    const std::string_view id = kPacks[item].shape();
    // Room for ears.
    const float more = id == "bunny" ? 0.40f : id == "cat" || id == "panda" ? 0.22f : 0.12f;
    return {{0.0f, height * (0.5f + more * 0.45f), 0.0f}, height * (0.60f + more * 0.5f), id == "dragon" ? 0.30f : 0.42f, 0.16f};
}

void Thumbnails::makeSheet(Sheet* sheet, int width, int height, int columns, int rows) {
    glDeleteTextures(1, &sheet->picture);
    *sheet = {0, width, height, columns};
    glActiveTexture(GL_TEXTURE0);
    glGenTextures(1, &sheet->picture);
    glBindTexture(GL_TEXTURE_2D, sheet->picture);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, width * columns, height * rows);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    // Empty at first, or old pictures of other apps could shine through.
    GLint before = 0;
    GLuint buffer = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &before);
    glGenFramebuffers(1, &buffer);
    glBindFramebuffer(GL_FRAMEBUFFER, buffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sheet->picture, 0);
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(before));
    glDeleteFramebuffers(1, &buffer);
}

void Thumbnails::render(SceneRenderer& renderer, const Sheet& sheet, int id, const Look& look, const Model& model) {
    GLint before = 0;
    GLint port[4];
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &before);
    glGetIntegerv(GL_VIEWPORT, port);
    // A small target with smooth edges, then a copy into the sheet.
    GLuint buffers[2];
    GLuint stores[2];
    glGenFramebuffers(2, buffers);
    glGenRenderbuffers(2, stores);
    glBindFramebuffer(GL_FRAMEBUFFER, buffers[1]);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sheet.picture, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, buffers[0]);
    const GLenum formats[] = {GL_RGBA8, GL_DEPTH_COMPONENT24};
    const GLenum places[] = {GL_COLOR_ATTACHMENT0, GL_DEPTH_ATTACHMENT};
    for (int i = 0; i < 2; ++i) {
        glBindRenderbuffer(GL_RENDERBUFFER, stores[i]);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, 4, formats[i], sheet.width, sheet.height);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, places[i], GL_RENDERBUFFER, stores[i]);
    }
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        LOG_ERROR("Could not draw the item pictures");
    }
    Environment light = props::environmentFor(0);
    light.sunDirection = {-0.45f, 0.75f, 0.70f};
    light.light = {1.16f, 1.12f, 1.05f};
    light.shadow = {0.72f, 0.75f, 0.84f};
    light.fogStart = 5000.0f;
    light.fogEnd = 9000.0f;
    // Far away with a narrow view, so near parts do not look too large. The nearest visible place
    // is 0.25 away, so small things are drawn larger.
    const float larger = 1.2f / look.size;
    Camera camera;
    camera.verticalDegrees = 14.0f;
    const float away = 1.2f / 0.12279f;
    camera.eye = {0.0f, std::sin(look.nod) * away, std::cos(look.nod) * away};
    camera.target = {};
    glViewport(0, 0, sheet.width, sheet.height);
    renderer.begin(camera, light, static_cast<float>(sheet.width) / static_cast<float>(sheet.height), 1.0f);
    renderer.startPicture();
    glClearColor(0.05f, 0.07f, 0.12f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    model(Mat4::scaling({larger, larger, larger}) * Mat4::rotationY(look.turn) * Mat4::translation(look.middle * -1.0f));
    renderer.drawSparks(true);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, buffers[0]);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, buffers[1]);
    // Different sizes cannot be copied from a smooth target on every phone, so a second one of the
    // same size stands between them.
    GLuint middle = 0;
    GLuint middleStore = 0;
    glGenFramebuffers(1, &middle);
    glGenRenderbuffers(1, &middleStore);
    glBindRenderbuffer(GL_RENDERBUFFER, middleStore);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, sheet.width, sheet.height);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, middle);
    glFramebufferRenderbuffer(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, middleStore);
    glBlitFramebuffer(0, 0, sheet.width, sheet.height, 0, 0, sheet.width, sheet.height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, middle);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, buffers[1]);
    const int x = id % sheet.columns * sheet.width;
    const int y = id / sheet.columns * sheet.height;
    glBlitFramebuffer(0, 0, sheet.width, sheet.height, x, y, x + sheet.width, y + sheet.height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(before));
    glViewport(port[0], port[1], port[2], port[3]);
    glDeleteFramebuffers(1, &middle);
    glDeleteRenderbuffers(1, &middleStore);
    glDeleteFramebuffers(2, buffers);
    glDeleteRenderbuffers(2, stores);
}

void Thumbnails::model(SceneRenderer& renderer, const GearModels& gear, const VehicleModels& vehicles, SkinKind kind, std::size_t item,
                       const Finish* finish, const Mat4& place) {
    if (kind == SkinKind::kRide) {
        const Vehicle vehicle(item == 0 ? Vehicle::Kind::kCar : Vehicle::Kind::kMotorcycle, 0, {}, 0.0f);
        vehicles.drawAt(renderer, vehicle, place, finish);
        return;
    }
    renderer.finish(kind == SkinKind::kGun ? GearModels::paintOf(static_cast<int>(item), finish) : finish);
    if (kind == SkinKind::kGun) {
        renderer.mesh(gear.gun(static_cast<int>(item), finish), place);
        if (static_cast<int>(item) == kDragonId) {
            renderer.finish(nullptr);
            renderer.mesh(gear[Gear::kRedDot], place);
        }
        GearModels::dragon(renderer, static_cast<int>(item), finish, place);
    } else {
        renderer.mesh(gear.backpack(item, 3), place);
    }
    renderer.finish(nullptr);
}

void Thumbnails::build(SceneRenderer& renderer, const GearModels& gear, const VehicleModels& vehicles) {
    destroy();
    rows_ = (totoyo::pictures() + kCells - 1) / kCells;
    largeRows_ = (static_cast<int>(std::max(kFinishes.size(), kCharms.size())) + 3) / 4;
    makeSheet(&small_, kPixels, kPixels, kCells, rows_);
    makeSheet(&large_, kLargeWide, kLargeHigh, 4, largeRows_);
    for (int i = 0; i < kGearCount; ++i) {
        const GearLook& look = kLooks[i];
        render(renderer, small_, i, {look.middle, look.size, look.turn, look.nod}, [&](const Mat4& place) { renderer.mesh(gear[kGear[i]], place); });
    }
    for (std::size_t design = 0; design < kPacks.size(); ++design) {
        for (int level = 1; level <= 2; ++level) {
            Look look = lookOf(SkinKind::kPack, design);
            const float part = GearModels::kPackHeight[level - 1] / GearModels::kPackHeight[2];
            look.middle.y *= part;
            look.size *= part;
            render(renderer, small_, kGearCount + static_cast<int>(design) * 3 + level - 1, look,
                   [&](const Mat4& place) { renderer.mesh(gear.backpack(design, level), place); });
        }
    }
    dressUp(renderer, gear, vehicles, SaveData());
    // Showpieces: finishes that are hard to get.
    struct Show {
        SkinKind kind;
        std::size_t item;
        std::size_t finish;
    };
    constexpr Show kShows[] = {{SkinKind::kGun, 1, 20}, {SkinKind::kGun, 3, 15}, {SkinKind::kGun, 1, 19}, {SkinKind::kGun, 1, 16}, {SkinKind::kRide, 0, 12}};
    for (int i = 0; i < 5; ++i) {
        const Show& show = kShows[i];
        render(renderer, small_, firstFeature() + i, lookOf(show.kind, show.item),
               [&](const Mat4& place) { model(renderer, gear, vehicles, show.kind, show.item, &kFinishes[show.finish], place); });
    }
    for (std::size_t i = 0; i < kFinishes.size(); ++i) {
        render(renderer, small_, firstFinish() + static_cast<int>(i), lookOfGun(kDragonId),
               [&](const Mat4& place) { model(renderer, gear, vehicles, SkinKind::kGun, kDragonId, i == 0 ? nullptr : &kFinishes[i], place); });
    }
    for (std::size_t i = 0; i < kCharms.size(); ++i) {
        render(renderer, small_, firstCharm() + static_cast<int>(i), {{0.0f, -0.050f, 0.0f}, 0.056f, 0.35f, 0.05f},
               [&](const Mat4& place) { renderer.mesh(gear.charm(i), place); });
    }
}

bool Thumbnails::buildSome(SceneRenderer& renderer, const ModelOf& modelOf) {
    const auto outfits = static_cast<int>(kOutfits.size());
    const auto blades = static_cast<int>(kBlades.size());
    const auto pets = static_cast<int>(kPets.size());
    if (built_ < outfits) {
        Hero hero;
        const auto id = static_cast<std::size_t>(built_);
        hero.build(kOutfits[id], kBlades[0]);
        hero.useModel(modelOf(kOutfits[id]));
        Skins skins;
        const std::size_t dress = kOutfits[id].dress != nullptr ? kFinishes.find(kOutfits[id].dress) : 0;
        skins.outfit = dress > 0 && dress < kFinishes.size() ? &kFinishes[dress] : nullptr;
        HeroPose pose;
        pose.bladeInHand = true;
        render(renderer, small_, firstOutfit() + built_, lookOf(SkinKind::kOutfit, 0), [&](const Mat4& place) { hero.draw(renderer, place, pose, nullptr, &skins); });
        hero.destroy();
    } else if (built_ < outfits + blades) {
        const int id = built_ - outfits;
        BladeModel blade;
        blade.build(kBlades[static_cast<std::size_t>(id)]);
        render(renderer, small_, firstBlade() + id, lookOf(SkinKind::kBlade, 0),
               [&](const Mat4& place) { blade.draw(renderer, place * Mat4::translation({0.0f, 0.44f, 0.0f}) * Mat4::rotationZ(-0.75f) * Mat4::translation({0.0f, -0.44f, 0.0f}), nullptr); });
        blade.destroy();
    } else if (built_ < outfits + blades + pets) {
        const int id = built_ - outfits - blades;
        Pet pet;
        pet.build(static_cast<std::size_t>(id));
        render(renderer, small_, firstPet() + id, lookOf(SkinKind::kPet, 0), [&](const Mat4& place) { pet.draw(renderer, place, 1.0f); });
        pet.destroy();
    } else if (built_ < outfits + blades + pets + static_cast<int>(kHairs.size())) {
        // From the side, so that the long hair and its color can be seen.
        const int id = built_ - outfits - blades - pets;
        Hero hero;
        hero.build(kOutfits[8], kBlades[0], 2, &kHairs[static_cast<std::size_t>(id)]);
        HeroPose pose;
        pose.bladeInHand = true;
        pose.headTurn = 0.35f;
        render(renderer, small_, firstHair() + id, {{0.0f, 1.36f, 0.0f}, 0.46f, -2.15f, 0.04f}, [&](const Mat4& place) { hero.draw(renderer, place, pose); });
        hero.destroy();
    } else {
        return true;
    }
    ++built_;
    return false;
}

void Thumbnails::dressUp(SceneRenderer& renderer, const GearModels& gear, const VehicleModels& vehicles, const SaveData& save) {
    const auto one = [&](SkinKind kind, std::size_t item, int id) {
        render(renderer, small_, id, lookOf(kind, item), [&](const Mat4& place) {
            const std::size_t finish = save.finishOn(kind, item);
            model(renderer, gear, vehicles, kind, item, finish == 0 ? nullptr : &kFinishes[finish], place);
        });
    };
    for (std::size_t i = 1; i < kGunCount; ++i) {
        one(SkinKind::kGun, i, firstGun() + static_cast<int>(i) - 1);
    }
    for (std::size_t i = 0; i < kPacks.size(); ++i) {
        one(SkinKind::kPack, i, kGearCount + static_cast<int>(i) * 3 + 2);
    }
    for (std::size_t i = 0; i < 2; ++i) {
        one(SkinKind::kRide, i, firstRide() + static_cast<int>(i));
    }
}

void Thumbnails::showFinishes(SceneRenderer& renderer, const GearModels& gear, const VehicleModels& vehicles, const Hero& hero, SkinKind kind, std::size_t item) {
    Pet pet;
    BladeModel blade;
    if (kind == SkinKind::kPet) {
        pet.build(item);
    } else if (kind == SkinKind::kBlade) {
        blade.build(kBlades[item]);
    }
    Look look = lookOf(kind, item);
    if (kind == SkinKind::kGun && gunOf(static_cast<int>(item)).slot != Slot::kMelee && gunOf(static_cast<int>(item)).shot != Shot::kArrow) {
        look.size *= 0.56f;  // the picture is wide, like the weapon
    } else if (kind == SkinKind::kOutfit) {
        look = {{0.0f, 1.18f, 0.0f}, 0.42f, 0.42f, 0.02f};
    } else if (kind == SkinKind::kRide) {
        look.size *= 0.72f;
    }
    for (std::size_t i = 0; i < kFinishes.size(); ++i) {
        const Finish* finish = i == 0 ? nullptr : &kFinishes[i];
        if (i == 0 && kind == SkinKind::kOutfit && kOutfits[item].dress != nullptr) {
            const std::size_t own = kFinishes.find(kOutfits[item].dress);
            finish = own > 0 && own < kFinishes.size() ? &kFinishes[own] : nullptr;
        }
        render(renderer, large_, static_cast<int>(i), look, [&](const Mat4& place) {
            const Mat4 lying = place * Mat4::translation(look.middle) * Mat4::rotationZ(-1.42f) * Mat4::translation(look.middle * -1.0f);
            if (kind == SkinKind::kOutfit) {
                Skins skins;
                skins.outfit = finish;
                HeroPose pose;
                pose.bladeInHand = true;
                hero.draw(renderer, place, pose, nullptr, &skins);
            } else if (kind == SkinKind::kPet) {
                pet.draw(renderer, place, 1.0f, finish);
            } else if (kind == SkinKind::kBlade) {
                blade.draw(renderer, lying, finish);
            } else if (kind == SkinKind::kGun && gunOf(static_cast<int>(item)).slot == Slot::kMelee) {
                model(renderer, gear, vehicles, kind, item, finish, lying);
            } else {
                model(renderer, gear, vehicles, kind, item, finish, place);
            }
        });
    }
    pet.destroy();
    blade.destroy();
}

void Thumbnails::showCharms(SceneRenderer& renderer, const GearModels& gear) {
    for (std::size_t i = 0; i < kCharms.size(); ++i) {
        render(renderer, large_, static_cast<int>(i), {{0.0f, -0.050f, 0.0f}, 0.056f, 0.35f, 0.05f},
               [&](const Mat4& place) { renderer.mesh(gear.charm(i), place); });
    }
}

void Thumbnails::destroy() {
    glDeleteTextures(1, &small_.picture);
    glDeleteTextures(1, &large_.picture);
    small_ = {};
    large_ = {};
    built_ = 0;
}

void Thumbnails::cell(UiRenderer& ui, Rect square, int id, float opacity) const {
    constexpr float kStep = 1.0f / kCells;
    const float high = 1.0f / static_cast<float>(rows_);
    const float u = static_cast<float>(id % kCells) * kStep;
    const float v = static_cast<float>(id / kCells) * high;
    ui.setPicture(small_.picture);
    // OpenGL pictures start at the bottom.
    ui.picture(square, u, v + high, u + kStep, v, Color{}.withAlpha(opacity));
}

void Thumbnails::drawLarge(UiRenderer& ui, Rect rect, std::size_t which) const {
    const float u = static_cast<float>(which % 4) * 0.25f;
    const float high = 1.0f / static_cast<float>(largeRows_);
    const float v = static_cast<float>(which / 4) * high;
    ui.setPicture(large_.picture);
    ui.picture(rect, u, v + high, u + 0.25f, v, Color{});
}

void Thumbnails::drawItem(UiRenderer& ui, Rect square, SkinKind kind, std::size_t item, float opacity) const {
    const auto id = static_cast<int>(item);
    switch (kind) {
        case SkinKind::kGun: drawGun(ui, square, id, opacity); break;
        case SkinKind::kPack: drawPack(ui, square, item, 3, opacity); break;
        case SkinKind::kOutfit: cell(ui, square, firstOutfit() + id, opacity); break;
        case SkinKind::kBlade: cell(ui, square, firstBlade() + id, opacity); break;
        case SkinKind::kPet: cell(ui, square, firstPet() + id, opacity); break;
        case SkinKind::kRide: cell(ui, square, firstRide() + id, opacity); break;
    }
}

void Thumbnails::drawFeature(UiRenderer& ui, Rect square, int which, float opacity) const { cell(ui, square, firstFeature() + which, opacity); }

void Thumbnails::drawFinish(UiRenderer& ui, Rect square, std::size_t finish, float opacity) const { cell(ui, square, firstFinish() + static_cast<int>(finish), opacity); }
void Thumbnails::drawCharm(UiRenderer& ui, Rect square, std::size_t charm, float opacity) const { cell(ui, square, firstCharm() + static_cast<int>(charm), opacity); }
void Thumbnails::drawHair(UiRenderer& ui, Rect square, std::size_t hair, float opacity) const { cell(ui, square, firstHair() + static_cast<int>(hair), opacity); }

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
        cell(ui, {square.x, square.y, part, part}, firstGun() + gun - 1, opacity);
        cell(ui, {square.right() - part, square.bottom() - part, part, part}, firstGun() + gun - 1, opacity);
    } else if (gun > 0) {
        cell(ui, square, firstGun() + gun - 1, opacity);
    }
}

void Thumbnails::drawScope(UiRenderer& ui, Rect square, int level, float opacity) const {
    cell(ui, square, kFirstScope + level - 1, opacity);
}

void Thumbnails::drawPack(UiRenderer& ui, Rect square, std::size_t design, int level, float opacity) const {
    cell(ui, square, kGearCount + static_cast<int>(design) * 3 + level - 1, opacity);
}

}  // namespace totoyo
