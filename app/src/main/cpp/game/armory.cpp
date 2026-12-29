// The armory: all weapons in ten sections, with pictures and numbers.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "game/game.h"

namespace totoyo {
namespace {

struct GradeLook {
    const char* name;
    Color color;
};
constexpr GradeLook kGrades[] = {
    {"Common", rgb(0xC9D4E8)}, {"Rare", rgb(0x4FB4FF)}, {"Epic", rgb(0xD25CFF)}, {"Only in airdrops", rgb(0xFFB52E)}};
constexpr const char* kLongNames[kSectionCount] = {"Assault rifles", "Submachine guns", "Sniper rifles", "Marksman rifles", "Shotguns",
                                                   "Machine guns", "Pistols", "Close combat", "Special weapons", "Throwables"};
constexpr const char* kAmmoNames[] = {"Light ammo", "Rifle ammo", "Shells", "Heavy ammo", "Arrows", "Energy cells", "Rockets", "Needs no ammo"};

float damagePerSecond(const Gun& gun) {
    // A burst has a pause after three shots, and charging takes time.
    const float time = gun.fire == Fire::kBurst ? (gun.secondsPerShot * 3.0f + 0.24f) / 3.0f
                       : gun.fire == Fire::kCharge ? kChargeSeconds + 0.1f : gun.secondsPerShot;
    return gun.damage * static_cast<float>(gun.pellets) / time;
}

}  // namespace

void Game::drawArmory(Ui& ui) {
    UiRenderer& draw = ui.draw();
    const Thumbnails& pictures = gpu_->match.pictures;
    const float width = std::min(1500.0f, ui.width() - 60.0f);
    const Rect body{(ui.width() - width) * 0.5f, 24.0f, width, 852.0f};
    draw.panel({-10.0f, -10.0f, ui.width() + 20.0f, ui.height() + 20.0f}, {Color{4, 8, 26, 215}, Color{4, 8, 26, 215}});
    draw.glow(body, Color{47, 140, 255, 120}, 30.0f, 12.0f);
    draw.panel(body, {rgb(0x142356), rgb(0x0A1130), rgb(0x46B4FF), 3.0f, 12.0f, 0.0f});
    draw.icon(Icon::kSword, body.x + 56.0f, body.y + 50.0f, 58.0f, colors::kGoldLight);
    ui.title("ARMORY", body.x + 96.0f, body.y + 50.0f, 50.0f, colors::kWhite, Align::kLeft);
    ui.label("40 weapons in 10 sections", body.x + 330.0f, body.y + 54.0f, 24.0f, colors::kSoft);
    const Rect close{body.right() - 84.0f, body.y + 14.0f, 70.0f, 70.0f};
    const bool leave = ui.touch("armory close", close).clicked;
    draw.icon(Icon::kClose, close.centerX(), close.centerY(), 46.0f, colors::kWhite);

    // Sections on the left.
    const float top = body.y + 100.0f;
    const float high = body.bottom() - top - 16.0f;
    const Rect rail{body.x + 14.0f, top, 188.0f, high};
    const float row = high / static_cast<float>(kSectionCount);
    for (std::size_t i = 0; i < kSectionCount; ++i) {
        const Rect r{rail.x, rail.y + row * static_cast<float>(i), rail.w, row - 7.0f};
        const bool on = i == armorySection_;
        const Ui::Touch touch = ui.touch(std::string("armory ") + kSectionNames[i], r);
        draw.panel(r, {on ? colors::kGoldLight : touch.held ? rgb(0x2A56B8) : rgb(0x1B2F70), on ? rgb(0xFFAE00) : rgb(0x101C48),
                       on ? colors::kWhite : rgb(0x3C5CB4), 2.0f, 8.0f, 6.0f});
        ui.label(kSectionNames[i], r.centerX(), r.centerY(), 28.0f, on ? colors::kInk : colors::kWhite, Align::kCenter, Face::kTitle);
        if (touch.clicked && !on) {
            armorySection_ = i;
            armoryGun_ = 0;
        }
    }
    std::vector<int> guns;
    for (std::size_t i = 1; i < kGunCount; ++i) {
        if (static_cast<std::size_t>(kGuns[i].section) == armorySection_) {
            guns.push_back(static_cast<int>(i));
        }
    }
    if (std::find(guns.begin(), guns.end(), armoryGun_) == guns.end()) {
        armoryGun_ = guns.front();
    }

    // Cards in the middle.
    const float detailsWide = 400.0f;
    const Rect grid{rail.right() + 16.0f, top, body.right() - 16.0f - detailsWide - 16.0f - rail.right() - 16.0f, high};
    ui.label(kLongNames[armorySection_], grid.x + 4.0f, grid.y + 18.0f, 27.0f, colors::kGoldLight, Align::kLeft, Face::kTitle);
    constexpr int kColumns = 4;
    constexpr float kGap = 10.0f;
    const float w = (grid.w - kGap * (kColumns - 1)) / kColumns;
    const float h = (grid.h - 44.0f - kGap * 3.0f) / 4.0f;
    const auto place = [&](std::size_t i) {
        return Rect{grid.x + static_cast<float>(i % kColumns) * (w + kGap), grid.y + 44.0f + static_cast<float>(i / kColumns) * (h + kGap), w, h};
    };
    for (std::size_t i = 0; i < guns.size(); ++i) {
        const Rect r = place(i);
        const bool on = guns[i] == armoryGun_;
        const GradeLook& grade = kGrades[static_cast<int>(gunOf(guns[i]).grade)];
        if (ui.touch(std::string("gun ") + gunOf(guns[i]).name, r).clicked) {
            armoryGun_ = guns[i];
        }
        if (on) {
            draw.glow(r, colors::kGold.withAlpha(0.6f), 14.0f, 8.0f);
        }
        draw.panel(r, {mix(grade.color, rgb(0x0D1740), 0.72f), rgb(0x0D1740), on ? colors::kGold : grade.color.withAlpha(0.55f), on ? 4.0f : 2.0f, 8.0f, 0.0f});
    }
    for (std::size_t i = 0; i < guns.size(); ++i) {
        const Rect r = place(i);
        // Swords and bows stand upright and need the whole height.
        const bool tall = gunOf(guns[i]).slot == Slot::kMelee || gunOf(guns[i]).shot == Shot::kArrow;
        const float size = tall ? r.h - 38.0f : std::min(r.w - 8.0f, r.h + 10.0f);
        pictures.drawGun(draw, {r.centerX() - size * 0.5f, r.y + (r.h - 34.0f - size) * 0.5f, size, size}, guns[i]);
    }
    for (std::size_t i = 0; i < guns.size(); ++i) {
        const Rect r = place(i);
        const char* name = gunOf(guns[i]).name;
        const float size = 22.0f * std::min(1.0f, (r.w - 14.0f) / ui.font().measure(Face::kTitle, 22.0f, name));
        ui.label(name, r.centerX(), r.bottom() - 20.0f, size, colors::kWhite, Align::kCenter, Face::kTitle);
    }

    // The chosen one on the right.
    const Gun& gun = gunOf(armoryGun_);
    const GradeLook& grade = kGrades[static_cast<int>(gun.grade)];
    const Rect side{body.right() - 16.0f - detailsWide, top, detailsWide, high};
    draw.panel(side, {rgb(0x1B2F70), rgb(0x0D1740), grade.color.withAlpha(0.8f), 2.5f, 10.0f, 0.0f});
    draw.glow({side.x + 90.0f, side.y + 110.0f, side.w - 180.0f, 50.0f}, grade.color.withAlpha(0.35f), 60.0f, 20.0f);
    const float big = gun.slot == Slot::kMelee || gun.shot == Shot::kArrow ? 258.0f : 320.0f;
    pictures.drawGun(draw, {side.centerX() - big * 0.5f, side.y + 140.0f - big * 0.5f, big, big}, armoryGun_);
    ui.title(gun.name, side.centerX(), side.y + 300.0f, 40.0f, mix(grade.color, colors::kWhite, 0.4f));
    ui.label(gun.category, side.centerX(), side.y + 338.0f, 25.0f, colors::kWhite, Align::kCenter);
    ui.label(grade.name, side.centerX(), side.y + 370.0f, 22.0f, grade.color, Align::kCenter);
    float y = side.y + 412.0f;
    const auto stat = [&](const char* name, float part, const std::string& text) {
        ui.label(name, side.x + 22.0f, y, 22.0f, colors::kSoft);
        ui.label(text, side.right() - 22.0f, y, 22.0f, colors::kWhite, Align::kRight);
        const Rect bar{side.x + 22.0f, y + 16.0f, side.w - 44.0f, 9.0f};
        draw.panel(bar, {rgb(0x24387E), rgb(0x24387E), {}, 0.0f, 4.0f, 0.0f});
        draw.panel({bar.x, bar.y, std::max(9.0f, bar.w * std::clamp(part, 0.0f, 1.0f)), bar.h}, {colors::kGoldLight, rgb(0xFFAE00), {}, 0.0f, 4.0f, 0.0f});
        y += 50.0f;
    };
    char text[40];
    if (gun.pellets > 1) {
        std::snprintf(text, sizeof(text), "%d x %d", static_cast<int>(gun.damage), gun.pellets);
    } else {
        std::snprintf(text, sizeof(text), "%d", static_cast<int>(gun.damage));
    }
    const bool heals = gun.shot == Shot::kMist;
    stat(heals ? "Healing in a second" : "Damage", std::sqrt(gun.damage * static_cast<float>(gun.pellets) / 190.0f), text);
    std::snprintf(text, sizeof(text), "%d", static_cast<int>(heals ? gun.damage : damagePerSecond(gun)));
    stat("Power in a second", damagePerSecond(gun) / 420.0f, text);
    // Where it is really strong. Behind that it still hits, with less damage.
    const float strong = std::min(gun.range, reachOfGun(gun).full);
    std::snprintf(text, sizeof(text), strong < gun.range ? "%d m  (up to %d m)" : "%d m", static_cast<int>(strong + 0.5f), static_cast<int>(gun.range + 0.5f));
    stat("Full damage", std::sqrt(strong / 700.0f), text);
    std::snprintf(text, sizeof(text), "%d%%", static_cast<int>(gun.walk * 100.0f + 0.5f));
    stat("Walking speed", gun.walk / 1.12f, text);
    if (gun.magazine > 0) {
        std::snprintf(text, sizeof(text), "%d", gun.magazine);
        stat("Magazine", std::sqrt(static_cast<float>(gun.magazine) / 150.0f), text);
    }
    const float low = side.bottom();
    ui.label(kAmmoNames[static_cast<int>(gun.ammo)], side.centerX(), low - 62.0f, 23.0f, colors::kGoldLight, Align::kCenter);
    const float size = 23.0f * std::min(1.0f, (side.w - 30.0f) / ui.font().measure(Face::kBody, 23.0f, gun.text));
    ui.label(gun.text, side.centerX(), low - 28.0f, size, colors::kWhite, Align::kCenter);
    if (leave) {
        popup_ = armoryBack_;
    }
}

}  // namespace totoyo
