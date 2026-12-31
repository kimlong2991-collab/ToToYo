// The weapon in the hands of the hero on the home screen. Friends of the party see it too.
#include <algorithm>

#include "game/game.h"

namespace totoyo {

void Game::holdAtHome(int gun) {
    save_.hold = gun;
    store();
    homeDance_ = -1;  // both hands are needed
    view_.flash = 1.0f;
    mixer_.play(gun > 0 ? Sound::kReloadIn : Sound::kSwitch);
    toast(gun > 0 ? std::string(gunOf(gun).name) + (Inventory::startsWith(gun) ? " is in your hands. You also start the match with it!" : " is in your hands")
                  : "The blade is in your hands");
}

void Game::drawHold(Ui& ui) {
    UiRenderer& draw = ui.draw();
    const Thumbnails& pictures = gpu_->match.pictures;
    const float width = std::min(1560.0f, ui.width() - 60.0f);
    const Rect body{(ui.width() - width) * 0.5f, 18.0f, width, 864.0f};
    draw.panel({-10.0f, -10.0f, ui.width() + 20.0f, ui.height() + 20.0f}, {Color{4, 8, 26, 205}, Color{4, 8, 26, 205}});
    draw.glow(body, Color{47, 140, 255, 120}, 30.0f, 12.0f);
    draw.panel(body, {rgb(0x142356), rgb(0x0A1130), rgb(0x46B4FF), 3.0f, 12.0f, 0.0f});
    ui.title("HOLD IN THE LOBBY", body.x + 30.0f, body.y + 48.0f, 42.0f, colors::kWhite, Align::kLeft);
    const Rect close{body.right() - 84.0f, body.y + 10.0f, 70.0f, 70.0f};
    const bool leave = ui.touch("hold close", close).clicked;
    draw.icon(Icon::kClose, close.centerX(), close.centerY(), 46.0f, colors::kWhite);
    if (ui.button("hold skins", "CHANGE SKIN", {close.x - 280.0f, body.y + 14.0f, 260.0f, 62.0f}, colors::kGold, 28.0f)) {
        const int gun = save_.hold > 0 ? save_.hold : kDragonId;
        popup_ = Popup::kNone;
        openWardrobe(Wardrobe::kGuns);
        chooseItem(static_cast<std::size_t>(gun));
        return;
    }

    // All weapons at once. The first place is the blade.
    constexpr int kColumns = 7;
    constexpr float kGap = 8.0f;
    const int rows = (static_cast<int>(kGunCount) + kColumns - 1) / kColumns;
    const Rect grid{body.x + 18.0f, body.y + 92.0f, body.w - 36.0f, body.h - 110.0f};
    const float w = (grid.w - kGap * (kColumns - 1)) / kColumns;
    const float h = (grid.h - kGap * static_cast<float>(rows - 1)) / static_cast<float>(rows);
    const auto place = [&](int i) { return Rect{grid.x + static_cast<float>(i % kColumns) * (w + kGap), grid.y + static_cast<float>(i / kColumns) * (h + kGap), w, h}; };
    int chosen = -1;
    for (int i = 0; i < static_cast<int>(kGunCount); ++i) {
        const Rect r = place(i);
        const bool on = i == save_.hold;
        const Ui::Touch t = ui.touch("hold " + std::to_string(i), r);
        chosen = t.clicked ? i : chosen;
        if (on) {
            draw.glow(r, colors::kGold.withAlpha(0.6f), 14.0f, 8.0f);
        }
        draw.panel(r, {t.held ? rgb(0x2A56B8) : on ? rgb(0x4A3A1C) : rgb(0x1B2F70), rgb(0x0D1740), on ? colors::kGold : rgb(0x3C5CB4), on ? 4.0f : 2.0f, 8.0f, 0.0f});
    }
    for (int i = 0; i < static_cast<int>(kGunCount); ++i) {
        const Rect r = place(i);
        const bool tall = i == 0 || gunOf(i).slot == Slot::kMelee || gunOf(i).shot == Shot::kArrow;
        const float size = tall ? r.h - 30.0f : std::min(r.w - 8.0f, r.h + 14.0f);
        const Rect square{r.centerX() - size * 0.5f, r.y + (r.h - 28.0f - size) * 0.5f, size, size};
        if (i == 0) {
            pictures.drawItem(draw, square, SkinKind::kBlade, save_.wornOn(Shelf::kBlade));
        } else {
            pictures.drawGun(draw, square, i);
        }
    }
    for (int i = 0; i < static_cast<int>(kGunCount); ++i) {
        const Rect r = place(i);
        const char* name = i == 0 ? kBlades[save_.wornOn(Shelf::kBlade)].name : gunOf(i).name;
        ui.label(name, r.centerX(), r.bottom() - 17.0f, 20.0f * std::min(1.0f, (r.w - 14.0f) / ui.font().measure(Face::kTitle, 20.0f, name)), i == save_.hold ? colors::kGoldLight : colors::kWhite,
                 Align::kCenter, Face::kTitle);
    }
    if (chosen >= 0) {
        holdAtHome(chosen);
    }
    if (chosen >= 0 || leave) {
        popup_ = Popup::kNone;
    }
}

}  // namespace totoyo
