// The page for the turning speed of the camera and of every scope, and for the distance of the camera.
#include <algorithm>
#include <cmath>
#include <string>

#include "game/game.h"

namespace totoyo {

void Game::drawSense(Ui& ui) {
    UiRenderer& draw = ui.draw();
    const float wide = std::min(1440.0f, ui.right() - ui.left() - 20.0f);
    const Rect box{(ui.width() - wide) * 0.5f, 24.0f, wide, 852.0f};
    draw.glow(box, Color{0, 4, 20, 160}, 60.0f, 14.0f);
    draw.panel(box, {Color{28, 42, 92, 250}, Color{11, 18, 48, 250}, colors::kLine, 3.0f, 14.0f, 0.0f});
    ui.title("SENSITIVITY AND CAMERA", box.centerX(), box.y + 46.0f, 42.0f, colors::kWhite);
    const float half = (box.w - 72.0f) * 0.5f;
    const Rect left{box.x + 24.0f, box.y + 88.0f, half, 650.0f};
    const Rect right{left.right() + 24.0f, left.y, half, left.h};
    for (const Rect& card : {left, right}) {
        draw.panel(card, {Color{8, 13, 38, 150}, Color{8, 13, 38, 150}, colors::kWhite.withAlpha(0.14f), 1.5f, 12.0f, 0.0f});
    }
    // Name and number above, a long bar between two buttons for small steps below.
    const auto line = [&](const char* name, const char* unit, Rect area, int* value, int least, int most, int step) {
        ui.label(name, area.x, area.y + 16.0f, 24.0f);
        ui.label(std::to_string(*value) + unit, area.right(), area.y + 16.0f, 26.0f, colors::kGoldLight, Align::kRight, Face::kTitle);
        const Rect bar{area.x + 58.0f, area.y + 40.0f, area.w - 116.0f, 38.0f};
        const float part = static_cast<float>(*value - least) / static_cast<float>(most - least);
        const float next = ui.slider(name, bar, part);
        if (std::fabs(next - part) > 0.0005f) {
            *value = std::clamp(least + static_cast<int>(std::lround(next * static_cast<float>(most - least) / static_cast<float>(step))) * step, least, most);
        }
        for (const int way : {-1, 1}) {
            const Rect b{way < 0 ? area.x : area.right() - 46.0f, area.y + 36.0f, 46.0f, 46.0f};
            const Ui::Touch t = ui.touch(std::string(name) + (way < 0 ? " less" : " more"), b.grown(6.0f));
            draw.panel(b, {t.held ? rgb(0x4E9CFF) : rgb(0x2C4E9C), t.held ? rgb(0x2C6CD0) : rgb(0x1E3A7C), colors::kWhite.withAlpha(0.3f), 1.5f, 10.0f, 0.0f});
            draw.panel({b.centerX() - 11.0f, b.centerY() - 2.5f, 22.0f, 5.0f}, {colors::kWhite, colors::kWhite, {}, 0.0f, 2.0f, 0.0f});
            if (way > 0) {
                draw.panel({b.centerX() - 2.5f, b.centerY() - 11.0f, 5.0f, 22.0f}, {colors::kWhite, colors::kWhite, {}, 0.0f, 2.0f, 0.0f});
            }
            if (t.clicked) {
                *value = std::clamp(*value + way * step, least, most);
            }
        }
    };
    constexpr const char* kNames[] = {"Look around", "Aim without scope", "Scope x1 and x2", "Scope x3", "Scope x4 and x5", "Scope x6, x7 and x8"};
    ui.label("TURNING SPEED", left.centerX(), left.y + 28.0f, 23.0f, colors::kSoft, Align::kCenter, Face::kTitle);
    for (std::size_t i = 0; i < save_.sense.size(); ++i) {
        line(kNames[i], "%", {left.x + 26.0f, left.y + 52.0f + 98.0f * static_cast<float>(i), left.w - 52.0f, 90.0f}, &save_.sense[i], kLeastSense, kMostSense, 5);
    }
    ui.label("CAMERA ZOOM", right.centerX(), right.y + 28.0f, 23.0f, colors::kSoft, Align::kCenter, Face::kTitle);
    line("Distance from the hero", "%", {right.x + 26.0f, right.y + 52.0f, right.w - 52.0f, 90.0f}, &save_.viewFar, kNearestView, kFarthestView, 5);
    line("Wide view", "", {right.x + 26.0f, right.y + 150.0f, right.w - 52.0f, 90.0f}, &save_.viewWide, kNarrowView, kWideView, 1);
    // What it looks like: the hero gets smaller, and more of the land is seen.
    const Rect view{right.x + 26.0f, right.y + 268.0f, right.w - 52.0f, 300.0f};
    draw.clip(view);
    draw.panel(view, {rgb(0x4E9CF0), rgb(0xBFE4FF), {}, 0.0f, 10.0f, 0.0f});
    const float close = std::tan(29.0f * 0.0174533f) / std::tan(static_cast<float>(save_.viewWide) * 0.5f * 0.0174533f);
    const float ground = view.y + view.h * 0.52f;
    draw.panel({view.x, ground, view.w, view.h * 0.5f}, {rgb(0x6CC24E), rgb(0x3E8A34)});
    for (int i = -4; i <= 4; ++i) {
        const float x = view.centerX() + static_cast<float>(i) * 118.0f * close + 30.0f;
        const float s = (0.8f + 0.25f * static_cast<float>((i + 8) % 3)) * close;
        draw.panel({x - 4.0f * s, ground - 34.0f * s, 8.0f * s, 38.0f * s}, {rgb(0x6E5A4E), rgb(0x4E3E38)});
        draw.panel({x - 30.0f * s, ground - 84.0f * s, 60.0f * s, 60.0f * s}, {rgb(0xB49CFA), rgb(0x7A5CD0), {}, 0.0f, 30.0f * s, 0.0f});
    }
    const float size = 330.0f * close / (static_cast<float>(save_.viewFar) / 100.0f);
    draw.icon(Icon::kRun, view.centerX() - 34.0f * close, view.bottom() - size * 0.10f, size, rgb(0x1C2850));
    draw.unclip();
    draw.panel(view, {{0, 0, 0, 0}, {0, 0, 0, 0}, colors::kWhite.withAlpha(0.35f), 2.0f, 10.0f, 0.0f});
    ui.label("You can also change this in a match: pause, then Settings.", right.centerX(), view.bottom() + 34.0f, 19.0f, colors::kSoft, Align::kCenter);

    if (ui.button("sense reset", "BACK TO NORMAL", {box.centerX() - 330.0f, box.bottom() - 98.0f, 310.0f, 74.0f}, colors::kRed, 28.0f)) {
        const SaveData normal;
        save_.sense = normal.sense;
        save_.viewFar = normal.viewFar;
        save_.viewWide = normal.viewWide;
    }
    if (ui.button("sense done", "DONE", {box.centerX() + 20.0f, box.bottom() - 98.0f, 310.0f, 74.0f}, colors::kGold, 34.0f)) {
        store();
        popup_ = Popup::kSettings;
    }
}

}  // namespace totoyo
