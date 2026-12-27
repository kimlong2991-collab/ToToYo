// Lets the player drag every control of the match, and change its size and opacity.
#include <algorithm>
#include <cmath>

#include "game/game.h"

namespace totoyo {

void Game::drawControlEditor(Ui& ui) {
    UiRenderer& draw = ui.draw();
    ControlLayout& layout = save_.controls;
    draw.panel({-10.0f, -10.0f, ui.width() + 20.0f, ui.height() + 20.0f}, {Color{8, 14, 40, 170}, Color{8, 14, 40, 170}});
    // A grid helps to line things up.
    const Color thin = colors::kLine.withAlpha(0.10f);
    for (float x = 0.0f; x < ui.width(); x += 90.0f) {
        draw.panel({x, 0.0f, 1.5f, ui.height()}, {thin, thin});
    }
    for (float y = 0.0f; y < ui.height(); y += 90.0f) {
        draw.panel({0.0f, y, ui.width(), 1.5f}, {thin, thin});
    }

    // The panel in the middle, first in line for touches.
    const Rect box{ui.width() * 0.5f - 300.0f, 24.0f, 600.0f, 330.0f};
    const ControlLayout::Control& chosen = ControlLayout::kControls[editing_];
    const ControlLayout::Change change = layout.change(editing_);
    const Rect sizeBar{box.x + 170.0f, box.y + 112.0f, 300.0f, 40.0f};
    const Rect opacityBar{box.x + 170.0f, box.y + 172.0f, 300.0f, 40.0f};
    const Rect reset{box.x + 24.0f, box.bottom() - 84.0f, 176.0f, 62.0f};
    const Rect all{box.x + 212.0f, box.bottom() - 84.0f, 176.0f, 62.0f};
    const Rect done{box.x + 400.0f, box.bottom() - 84.0f, 176.0f, 62.0f};

    draw.glow(box, Color{0, 4, 20, 160}, 40.0f, 12.0f);
    draw.panel(box, {Color{28, 42, 92, 245}, Color{11, 18, 48, 245}, colors::kLine, 3.0f, 12.0f, 0.0f});
    ui.title("EDIT CONTROLS", box.centerX(), box.y + 36.0f, 36.0f, colors::kWhite);
    ui.label(std::string("Drag a button to move it.  Chosen: ") + chosen.name, box.centerX(), box.y + 78.0f, 23.0f,
             colors::kGoldLight, Align::kCenter);

    constexpr float kScales = ControlLayout::kMostScale - ControlLayout::kLeastScale;
    ui.label("Size", box.x + 30.0f, sizeBar.centerY(), 27.0f);
    const float size = ui.slider("control size", sizeBar, (change.scale - ControlLayout::kLeastScale) / kScales);
    ui.label(std::to_string(static_cast<int>(change.scale * 100.0f + 0.5f)) + "%", box.right() - 26.0f, sizeBar.centerY(), 25.0f,
             colors::kSoft, Align::kRight);
    ui.label("Opacity", box.x + 30.0f, opacityBar.centerY(), 27.0f);
    constexpr float kOpacities = 1.0f - ControlLayout::kLeastOpacity;
    const float opacity = ui.slider("control opacity", opacityBar, (change.opacity - ControlLayout::kLeastOpacity) / kOpacities);
    ui.label(std::to_string(static_cast<int>(change.opacity * 100.0f + 0.5f)) + "%", box.right() - 26.0f, opacityBar.centerY(),
             25.0f, colors::kSoft, Align::kRight);
    // Only when a slider was used, so small rounding never changes anything.
    if (const float scale = ControlLayout::kLeastScale + size * kScales; std::fabs(scale - change.scale) > 0.004f) {
        layout.setScale(editing_, scale);
    }
    if (const float next = ControlLayout::kLeastOpacity + opacity * kOpacities; std::fabs(next - change.opacity) > 0.004f) {
        layout.setOpacity(editing_, next);
    }
    if (ui.button("controls reset", "RESET ALL", reset, colors::kRed, 26.0f)) {
        layout.reset();
        toast("All controls are back to normal");
    }
    if (ui.button("controls opacity", "SAME OPACITY", all, colors::kLine.withAlpha(1.0f), 22.0f)) {
        layout.setOpacityOfAll(layout.change(editing_).opacity);
        toast("All buttons have this opacity now");
    }
    const bool leave = ui.button("controls done", "DONE", done, colors::kGold, 30.0f);
    ui.touch("controls panel", box);

    // The chosen one is on top, so it is asked first.
    const auto handle = [&](std::size_t i) {
        const MatchControls::Button place = layout.place(ui, ControlLayout::kControls[i].id);
        const Rect square{place.x - place.radius, place.y - place.radius, place.radius * 2.0f, place.radius * 2.0f};
        if (ui.touch(std::string("control ") + ControlLayout::kControls[i].key, square).held) {
            editing_ = i;
            layout.move(ui, i, ui.fingerMove().x, ui.fingerMove().y);
        }
    };
    handle(editing_);
    const std::size_t first = editing_;
    for (std::size_t i = 0; i < ControlLayout::kCount; ++i) {
        if (i != first) {
            handle(i);
        }
    }
    for (std::size_t i = 0; i < ControlLayout::kCount; ++i) {
        const ControlLayout::Control& control = ControlLayout::kControls[i];
        const MatchControls::Button place = layout.place(ui, control.id);
        const float r = place.radius;
        const Rect circle{place.x - r, place.y - r, r * 2.0f, r * 2.0f};
        const float clear = layout.change(i).opacity;
        const bool on = i == editing_;
        if (on) {
            draw.glow(circle, colors::kGold.withAlpha(0.6f), 26.0f, r);
        }
        const Color fill = Color{20, 34, 82, 255}.withAlpha(0.75f * clear);
        draw.panel(circle, {fill, fill, on ? colors::kGold : colors::kWhite.withAlpha(0.65f * clear), on ? 5.0f : 3.0f, r, 0.0f});
        if (control.id == MatchButton::kStick) {
            const float k = r * 0.373f;
            const Color knob = colors::kWhite.withAlpha(0.85f * clear);
            draw.panel({place.x - k, place.y - k, k * 2.0f, k * 2.0f}, {knob, knob, {}, 0.0f, k, 0.0f});
        } else {
            draw.icon(control.icon, place.x, place.y, r * 1.12f, (on ? colors::kGoldLight : colors::kWhite).withAlpha(clear));
        }
    }
    if (leave) {
        store();
        popup_ = Popup::kSettings;
    }
}

}  // namespace totoyo
