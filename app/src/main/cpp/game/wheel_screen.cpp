// The lucky wheel and the lucky boxes. The server decides what comes out, and its admin says what is inside.
// The chances are always on the screen.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "core/number_text.h"
#include "game/game.h"
#include "game/shine.h"
#include "game/spin_style.h"

namespace totoyo {

using namespace shine;

namespace {

Color colorOf(Quality quality) { return kQualities[static_cast<std::size_t>(quality)].color; }

int weights(const Json& prizes) {
    int sum = 0;
    for (const Json& p : prizes.list()) {
        sum += std::max(0, p["w"].number());
    }
    return std::max(1, sum);
}

std::string percent(int weight, int all) {
    char text[24];
    const double part = 100.0 * weight / all;
    std::snprintf(text, sizeof(text), part < 10.0 && std::fabs(part - std::round(part)) > 0.04 ? "%.1f%%" : "%.0f%%", part);
    return text;
}

void price(Ui& ui, float x, float y, float size, int amount, bool gems, bool enough, Color ink = colors::kWhite) {
    const std::string text = withCommas(amount);
    const float wide = ui.font().measure(Face::kTitle, size, text);
    if (gems) {
        gem(ui.draw(), x - wide * 0.5f - size * 0.15f, y, size * 1.15f);
    } else {
        shine::coin(ui.draw(), x - wide * 0.5f - size * 0.15f, y, size * 1.15f);
    }
    ui.label(text, x - wide * 0.5f + size * 0.65f, y, size, enough ? ink : rgb(0xC02818), Align::kLeft, Face::kTitle);
}

// A chest with a lid that moves a little, in the color of the admin.
void chest(UiRenderer& draw, float x, float y, float size, Color color, float open, float seconds) {
    const Color dark = mix(color, rgb(0x0A0618), 0.62f);
    const Color light = mix(color, colors::kWhite, 0.42f);
    const float w = size;
    const float h = size * 0.46f;
    const float lift = open * size * 0.20f;
    rays(draw, x, y - size * 0.1f, size * 0.2f, size * 1.15f, 14, seconds * 0.25f, light.withAlpha(0.28f + 0.5f * open));
    draw.glow({x - w * 0.5f, y + h * 0.80f, w, 14.0f}, Color{0, 0, 10, 190}, 26.0f, 8.0f);
    // Light that comes out below the lid.
    draw.setLight(true);
    draw.glow({x - w * 0.36f, y - 6.0f - lift * 0.5f, w * 0.72f, 12.0f + lift}, light.withAlpha(0.55f + 0.45f * open), 34.0f, 6.0f);
    draw.setLight(false);
    draw.panel({x - w * 0.5f, y, w, h}, {mix(color, dark, 0.25f), dark, light.withAlpha(0.9f), 3.0f, 12.0f, 0.0f});
    const float top = y - lift;
    draw.polygon({{x - w * 0.53f, top + 6.0f}, {x - w * 0.44f, top - h * 0.62f}, {x + w * 0.44f, top - h * 0.62f}, {x + w * 0.53f, top + 6.0f}}, mix(color, colors::kWhite, 0.10f));
    draw.polygon({{x - w * 0.44f, top - h * 0.62f}, {x - w * 0.36f, top - h * 0.80f}, {x + w * 0.36f, top - h * 0.80f}, {x + w * 0.44f, top - h * 0.62f}}, light);
    const Color gold = colors::kGold;
    for (const float at : {-0.34f, 0.34f}) {
        draw.panel({x + w * at - w * 0.045f, top - h * 0.70f, w * 0.09f, h * 0.76f}, {colors::kGoldLight, gold, {}, 0.0f, 4.0f, 0.0f});
        draw.panel({x + w * at - w * 0.045f, y + 4.0f, w * 0.09f, h - 8.0f}, {gold, mix(gold, dark, 0.45f), {}, 0.0f, 4.0f, 0.0f});
    }
    draw.panel({x - w * 0.53f, top - 4.0f, w * 1.06f, 12.0f}, {colors::kGoldLight, gold, {}, 0.0f, 5.0f, 0.0f});
    draw.panel({x - w * 0.09f, top - 6.0f, w * 0.18f, w * 0.20f}, {colors::kGoldLight, gold, dark, 2.5f, w * 0.05f, 0.0f});
    draw.icon(Icon::kStar, x, top + w * 0.09f, w * 0.14f, dark);
}

// The other boxes. open: 0 closed, 1 light comes out.
void lantern(UiRenderer& draw, float x, float y, float size, Color color, float open, float seconds) {
    const Color dark = mix(color, rgb(0x0A0618), 0.55f);
    const Color light = mix(color, colors::kWhite, 0.45f);
    rays(draw, x, y, size * 0.2f, size * 1.1f, 12, seconds * 0.2f, light.withAlpha(0.25f + 0.5f * open));
    draw.glow({x - size * 0.22f, y - size * 0.26f, size * 0.44f, size * 0.52f}, light.withAlpha(0.45f + 0.5f * open), size * 0.22f, size * 0.2f);
    draw.panel({x - size * 0.40f, y - size * 0.34f, size * 0.80f, size * 0.68f}, {light, color, colors::kGoldLight, size * 0.010f, size * 0.30f, 0.0f});
    for (const float at : {-0.24f, -0.08f, 0.08f, 0.24f}) {
        const float half = size * 0.335f * std::sqrt(std::max(0.0f, 1.0f - at * at * 5.0f));
        draw.panel({x + size * at - size * 0.006f, y - half, size * 0.012f, half * 2.0f}, {dark.withAlpha(0.7f), dark.withAlpha(0.7f)});
    }
    const float lift = open * size * 0.10f;
    draw.panel({x - size * 0.22f, y - size * 0.42f - lift, size * 0.44f, size * 0.10f}, {colors::kGoldLight, colors::kGold, dark, 2.0f, size * 0.03f, 0.0f});
    draw.panel({x - size * 0.18f, y + size * 0.32f, size * 0.36f, size * 0.08f}, {colors::kGold, mix(colors::kGold, dark, 0.4f), dark, 2.0f, size * 0.03f, 0.0f});
    draw.panel({x - size * 0.010f, y - size * 0.56f - lift, size * 0.020f, size * 0.15f}, {colors::kGold, colors::kGold});
    for (int i = -2; i <= 2; ++i) {
        const float sway = std::sin(seconds * 2.0f + static_cast<float>(i)) * size * 0.012f;
        const float fx = x + static_cast<float>(i) * size * 0.045f;
        draw.polygon({{fx - size * 0.008f, y + size * 0.40f}, {fx + size * 0.008f, y + size * 0.40f}, {fx + sway + size * 0.008f, y + size * 0.60f}, {fx + sway - size * 0.008f, y + size * 0.60f}}, colors::kGold);
    }
    draw.icon(Icon::kStar, x, y, size * 0.26f, colors::kGoldLight);
}

void lotusBox(UiRenderer& draw, float x, float y, float size, Color color, float open, float seconds) {
    const Color dark = mix(color, rgb(0x14061E), 0.45f);
    const Color light = mix(color, colors::kWhite, 0.60f);
    rays(draw, x, y, size * 0.1f, size * 1.1f, 16, seconds * 0.15f, light.withAlpha(0.22f + 0.5f * open));
    draw.glow({x - size * 0.10f, y - size * 0.10f, size * 0.20f, size * 0.20f}, colors::kGoldLight.withAlpha(0.6f + 0.4f * open), size * 0.25f, size * 0.1f);
    // Rows of petals from the back to the front. They open to the sides.
    for (int row = 0; row < 3; ++row) {
        const int count = 7 - row * 2;
        const float spread = (1.45f - 0.34f * static_cast<float>(row)) * (0.55f + 0.45f * open);
        const float tall = size * (0.56f - 0.09f * static_cast<float>(row));
        for (int i = 0; i < count; ++i) {
            const float k = count == 1 ? 0.0f : static_cast<float>(i) / static_cast<float>(count - 1) * 2.0f - 1.0f;
            const float a = k * spread;
            const Point2 foot{x + k * size * 0.10f, y + size * 0.26f};
            const Point2 up{std::sin(a), -std::cos(a)};
            const Point2 side{up.y, -up.x};
            const auto at = [&](float along, float wide) { return Point2{foot.x + up.x * tall * along + side.x * tall * wide, foot.y + up.y * tall * along + side.y * tall * wide}; };
            const Color own = mix(mix(color, dark, 0.45f - 0.2f * static_cast<float>(row)), light, 0.10f * static_cast<float>(row));
            draw.quad({at(0.0f, 0.0f), at(0.5f, -0.21f), at(1.0f, 0.0f), at(0.5f, 0.0f)}, {dark, own, light, mix(own, light, 0.3f)});
            draw.quad({at(0.0f, 0.0f), at(0.5f, 0.21f), at(1.0f, 0.0f), at(0.5f, 0.0f)}, {dark, own, light, mix(own, light, 0.15f)});
        }
    }
    draw.panel({x - size * 0.14f, y + size * 0.20f, size * 0.28f, size * 0.12f}, {colors::kGoldLight, colors::kGold, dark, 2.0f, size * 0.05f, 0.0f});
}

void egg(UiRenderer& draw, float x, float y, float size, Color color, float open, float seconds) {
    const Color dark = mix(color, rgb(0x0A0618), 0.60f);
    const Color light = mix(color, colors::kWhite, 0.45f);
    rays(draw, x, y, size * 0.2f, size * 1.05f, 14, seconds * 0.22f, light.withAlpha(0.25f + 0.5f * open));
    const auto wide = [&](float v) {
        // Narrow at the top.
        const float t = v * 2.0f - 1.0f;
        return size * 0.37f * std::sqrt(std::max(0.0f, 1.0f - t * t)) * (0.86f + 0.14f * v);
    };
    draw.glow({x - size * 0.25f, y - size * 0.32f, size * 0.50f, size * 0.64f}, light.withAlpha(0.30f + 0.5f * open), size * 0.20f, size * 0.24f);
    constexpr int kRows = 14;
    for (int i = 0; i < kRows; ++i) {
        const float a = static_cast<float>(i) / kRows;
        const float b = static_cast<float>(i + 1) / kRows;
        const float ya = y + size * (a - 0.5f) * 0.98f;
        const float yb = y + size * (b - 0.5f) * 0.98f;
        const Color up = mix(light, dark, a);
        const Color low = mix(light, dark, b);
        draw.quad({{x - wide(a), ya}, {x, ya}, {x, yb}, {x - wide(b), yb}}, {mix(up, dark, 0.3f), mix(up, colors::kWhite, 0.15f), mix(low, colors::kWhite, 0.10f), mix(low, dark, 0.3f)});
        draw.quad({{x, ya}, {x + wide(a), ya}, {x + wide(b), yb}, {x, yb}}, {mix(up, colors::kWhite, 0.15f), mix(up, dark, 0.5f), mix(low, dark, 0.5f), mix(low, colors::kWhite, 0.10f)});
    }
    for (int row = 0; row < 6; ++row) {
        // Scales.
        const float v = 0.18f + 0.13f * static_cast<float>(row);
        const float half = wide(v) * 0.88f;
        const int count = 3 + (row < 4 ? row / 2 : 5 - row);
        for (int i = 0; i < count; ++i) {
            const float k = (static_cast<float>(i) + 0.5f) / static_cast<float>(count) * 2.0f - 1.0f;
            const float px = x + k * half;
            const float py = y + size * (v - 0.5f) * 0.98f;
            const float r = size * 0.052f;
            draw.polygon({{px - r, py}, {px, py - r * 0.7f}, {px + r, py}, {px, py + r * 1.1f}}, mix(colors::kGoldLight, color, 0.35f).withAlpha(0.75f));
        }
    }
    if (open > 0.05f) {
        // It cracks, and light comes out.
        draw.setLight(true);
        for (int i = 0; i < 6; ++i) {
            const float a = x + size * (-0.30f + 0.10f * static_cast<float>(i));
            const float up = i % 2 == 0 ? -0.05f : 0.04f;
            const float next = i % 2 == 0 ? 0.04f : -0.05f;
            const float w = size * 0.022f * open;
            draw.polygon({{a, y + size * up - w}, {a + size * 0.10f, y + size * next - w}, {a + size * 0.10f, y + size * next + w}, {a, y + size * up + w}}, colors::kWhite);
        }
        draw.setLight(false);
    }
}

void crystal(UiRenderer& draw, float x, float y, float size, Color color, float open, float seconds) {
    const Color dark = mix(color, rgb(0x060420), 0.55f);
    const Color light = mix(color, colors::kWhite, 0.70f);
    rays(draw, x, y, size * 0.1f, size * 1.15f, 18, seconds * 0.3f, light.withAlpha(0.25f + 0.55f * open));
    draw.glow({x - size * 0.15f, y - size * 0.2f, size * 0.30f, size * 0.4f}, light.withAlpha(0.4f + 0.6f * open), size * 0.28f, size * 0.12f);
    const float turn = seconds * 0.7f;
    constexpr int kSides = 6;
    for (int back = 1; back >= 0; --back) {
        for (int i = 0; i < kSides; ++i) {
            const float a = turn + static_cast<float>(i) * kTau / kSides;
            const float b = a + kTau / kSides;
            const bool front = std::cos((a + b) * 0.5f) > 0.0f;
            if (front == (back == 1)) {
                continue;
            }
            const float xa = x + std::sin(a) * size * 0.30f;
            const float xb = x + std::sin(b) * size * 0.30f;
            const float shine = 0.5f + 0.5f * std::sin((a + b) * 0.5f + 0.8f);
            const float part = back == 1 ? 0.55f : 0.86f;
            const Color face = mix(dark, light, shine).withAlpha(part);
            const float split = open * size * 0.09f;
            draw.quad({{x, y - size * 0.52f - split}, {xa, y - size * 0.12f - split}, {xb, y - size * 0.12f - split}, {x, y - size * 0.52f - split}}, {light.withAlpha(part), face, mix(face, dark, 0.3f).withAlpha(part), light.withAlpha(part)});
            draw.quad({{xa, y - size * 0.12f + split}, {xb, y - size * 0.12f + split}, {x, y + size * 0.52f + split}, {x, y + size * 0.52f + split}}, {face, mix(face, dark, 0.3f).withAlpha(part), dark.withAlpha(part), dark.withAlpha(part)});
        }
    }
    sparkle(draw, x - size * 0.10f, y - size * 0.24f, size * 0.10f * (1.0f + 0.4f * std::sin(seconds * 3.0f)), colors::kWhite.withAlpha(0.9f));
}

void luckyBox(UiRenderer& draw, SpinStyle::Box kind, float x, float y, float size, Color color, float open, float seconds) {
    switch (kind) {
        case SpinStyle::Box::kChest: chest(draw, x, y, size, color, open, seconds); break;
        case SpinStyle::Box::kLantern: lantern(draw, x, y + size * 0.05f, size * 0.92f, color, open, seconds); break;
        case SpinStyle::Box::kLotus: lotusBox(draw, x, y + size * 0.05f, size * 1.25f, color, open, seconds); break;
        case SpinStyle::Box::kEgg: egg(draw, x, y + size * 0.05f, size * 0.95f, color, open, seconds); break;
        case SpinStyle::Box::kCrystal: crystal(draw, x, y + size * 0.05f, size * 0.95f, color, open, seconds); break;
    }
}

}  // namespace

void Game::paintEffect(Ui& ui, const std::string& name, const void* who, Rect where, Color main, Color light, float power, float opacity, bool round) {
    if (name.empty() || !gpu_->sceneReady) {
        return;
    }
    const GLuint picture = gpu_->scene.live().picture(name, who, {mix(main, rgb(0x060414), 0.7f).toVec3(), main.toVec3(), light.toVec3()}, power);
    if (picture == 0) {
        return;
    }
    ui.draw().setPicture(picture);
    if (round) {
        ui.draw().pictureCircle(where.centerX(), where.centerY(), where.w * 0.5f, 0.5f, 0.5f, 0.498f, true);
    } else {
        ui.draw().picture(where, 0.002f, 0.998f, 0.998f, 0.002f, Color{}.withAlpha(opacity));
    }
}

void Game::drawPurse(Ui& ui, const char* title, bool gems) {
    UiRenderer& draw = ui.draw();
    ui.title(title, ui.left() + 100.0f, 58.0f, 46.0f, colors::kGoldLight, Align::kLeft);
    if (wheelTurn_ < 0.0f && ui.iconButton("lucky close", Icon::kBack, {ui.left(), 26.0f, 72.0f, 64.0f})) {
        popup_ = Popup::kNone;
        return;
    }
    const Rect money{ui.right() - 230.0f, 28.0f, 220.0f, 60.0f};
    ui.glass(money, 10.0f, (gems ? rgb(0x58BCFF) : colors::kGold).withAlpha(0.7f));
    if (gems) {
        gem(draw, money.x + 38.0f, money.centerY(), 40.0f);
    } else {
        shine::coin(draw, money.x + 38.0f, money.centerY(), 42.0f);
    }
    ui.label(moneyText(gems ? save_.diamonds : save_.coins), money.right() - 26.0f, money.centerY(), 32.0f, colors::kWhite, Align::kRight, Face::kTitle);
}

void Game::drawChances(Ui& ui, const Json& prizes, Rect area) {
    UiRenderer& draw = ui.draw();
    ui.glass(area, 0.0f, colors::kLine.withAlpha(0.5f));
    ui.label("WHAT IS INSIDE", area.x + 20.0f, area.y + 28.0f, 24.0f, colors::kGoldLight, Align::kLeft, Face::kTitle);
    const auto& list = prizes.list();
    const int all = weights(prizes);
    const float each = std::min(54.0f, (area.h - 62.0f) / static_cast<float>(std::max<std::size_t>(1, list.size())));
    for (std::size_t i = 0; i < list.size(); ++i) {
        const Prize prize = prizeOf(list[i]["k"].text(), list[i]["n"].number());
        const float y = area.y + 54.0f + each * (static_cast<float>(i) + 0.5f);
        const float side = std::min(48.0f, each - 2.0f);
        const Color color = colorOf(prize.quality);
        draw.panel({area.x + 14.0f, y - side * 0.5f, side, side}, {mix(color, rgb(0x120A34), 0.55f), mix(color, rgb(0x120A34), 0.2f), color, 1.5f, 6.0f, 0.0f});
        const std::string name = prizeName(prize, list[i]["n"].number());
        const float room = area.w - side - 118.0f;
        ui.label(name, area.x + side + 26.0f, y, 21.0f * std::min(1.0f, room / std::max(1.0f, font_.measure(Face::kBody, 21.0f, name))));
        ui.label(percent(list[i]["w"].number(), all), area.right() - 16.0f, y, 21.0f, colors::kGoldLight, Align::kRight, Face::kTitle);
    }
    // All pictures after all panels, that is faster.
    for (std::size_t i = 0; i < list.size(); ++i) {
        const float y = area.y + 54.0f + each * (static_cast<float>(i) + 0.5f);
        const float side = std::min(48.0f, each - 2.0f);
        drawPrize(ui, prizeOf(list[i]["k"].text(), list[i]["n"].number()), {area.x + 14.0f, y - side * 0.5f, side, side}, 1.0f);
    }
}

void Game::drawWheel(Ui& ui) {
    UiRenderer& draw = ui.draw();
    const Json& wheel = online_.cfg()["wheel"];
    const auto& prizes = wheel["prizes"].list();
    const bool gems = wheel["money"].text() == "diamonds";
    drawPurse(ui, "LUCKY WHEEL", gems);
    if (popup_ != Popup::kLucky || prizes.empty()) {
        return;
    }
    asked_ = std::max(0.0f, asked_ - stepSeconds_);
    const auto count = static_cast<int>(prizes.size());
    const float x = ui.width() * 0.5f - 60.0f;
    const float y = 492.0f;
    constexpr float kRadius = 338.0f;
    const SpinStyle style = SpinStyle::of(wheel["style"]);
    // How fast it turns, for effects: 1 is full speed.
    const float speed = wheelTurn_ < 0.0f ? 0.0f : std::clamp(1.0f - wheelTurn_ / style.seconds, 0.0f, 1.0f);
    paintEffect(ui, style.back, &wheelTurn_, {-4.0f, -4.0f, ui.width() + 8.0f, ui.height() + 8.0f}, style.hub, style.rim, speed, 1.0f, false);
    if (wheelTurn_ >= 0.0f) {
        wheelTurn_ += stepSeconds_;
        const float way = wheelTo_ - wheelFrom_;
        wheelAt_ = wheelFrom_ + way * style.wayAt(wheelTurn_ / style.seconds, 1.0f / static_cast<float>(count) / way);
        // The pointer clicks at every edge.
        if (const int tick = static_cast<int>(std::floor(wheelAt_ * static_cast<float>(count))); tick != wheelTick_) {
            wheelTick_ = tick;
            mixer_.play(Sound::kClick, 0.55f, 0.0f, 1.2f);
        }
        if (wheelTurn_ > style.seconds + 0.7f) {
            wheelTurn_ = -1.0f;
            luckyTime_ = 1.9f;  // the star has fallen already
            luckyFlash_ = false;
        }
    } else {
        wheelAt_ += stepSeconds_ * 0.012f;
    }
    const float each = 360.0f / static_cast<float>(count);
    const auto on = [&](float degrees, float r) {
        const float a = degrees * kTau / 360.0f;
        return Point2{x + std::cos(a) * r, y + std::sin(a) * r};
    };
    const bool stopped = wheelTurn_ > style.seconds;
    if (style.back.empty()) {
        rays(draw, x, y, 120.0f, 620.0f, 20, seconds_ * 0.06f, style.rim.withAlpha(0.22f));
    }
    draw.glow({x - kRadius, y - kRadius, kRadius * 2.0f, kRadius * 2.0f}, style.hub.withAlpha(0.30f), 40.0f, kRadius);
    draw.panel({x - kRadius - 24.0f, y - kRadius - 24.0f, kRadius * 2.0f + 48.0f, kRadius * 2.0f + 48.0f}, {style.rim, style.deep, mix(style.deep, rgb(0x140606), 0.55f), 4.0f, kRadius + 24.0f, 0.0f});
    const bool plain = style.shape == SpinStyle::Shape::kPie || style.shape == SpinStyle::Shape::kRound;
    const bool painted = !style.face.empty() && gpu_->sceneReady && gpu_->scene.live().picture(style.face, &wheelAt_, {}, speed) != 0;
    if (!plain || painted) {
        const Color deep = mix(style.deep, rgb(0x0A0420), 0.7f);
        draw.panel({x - kRadius, y - kRadius, kRadius * 2.0f, kRadius * 2.0f}, {deep, deep, {}, 0.0f, kRadius, 0.0f});
    }
    paintEffect(ui, style.face, &wheelAt_, {x - kRadius, y - kRadius, kRadius * 2.0f, kRadius * 2.0f}, style.hub, style.rim, speed, 1.0f, true);
    for (int i = 0; i < count; ++i) {
        const Prize prize = prizeOf(prizes[static_cast<std::size_t>(i)]["k"].text(), prizes[static_cast<std::size_t>(i)]["n"].number());
        const float from = -90.0f + (wheelAt_ * static_cast<float>(count) + static_cast<float>(i)) * each;
        Color color = mix(colorOf(prize.quality), rgb(0x1A0C40), i % 2 == 0 ? 0.30f : 0.52f);
        const bool won = stopped && static_cast<int>(std::floor(static_cast<float>(count) * (1.0f - std::fmod(wheelAt_, 1.0f)))) % count == i;
        if (won) {
            color = mix(color, colors::kGoldLight, 0.45f + 0.35f * std::sin(seconds_ * 16.0f));
        }
        const int steps = std::max(plain ? 3 : 10, static_cast<int>(each / 6.0f));
        const float cover = painted ? (won ? 0.85f : 0.34f) : 1.0f;
        if (style.shape == SpinStyle::Shape::kRound) {
            // Every prize lies on its own disc.
            const Point2 p = on(from + each * 0.5f, kRadius * 0.66f);
            const float r = std::min(100.0f, kRadius * 0.66f * std::sin(3.14159f / static_cast<float>(count)) * 0.95f);
            if (!painted) {
                const Color deep = mix(style.deep, rgb(0x0A0420), 0.7f);
                if (i == 0) {
                    draw.panel({x - kRadius, y - kRadius, kRadius * 2.0f, kRadius * 2.0f}, {mix(deep, style.hub, 0.12f), deep, {}, 0.0f, kRadius, 0.0f});
                }
            }
            draw.glow({p.x - r, p.y - r, r * 2.0f, r * 2.0f}, color.withAlpha(won ? 0.9f : 0.4f), won ? 30.0f : 12.0f, r);
            draw.panel({p.x - r, p.y - r, r * 2.0f, r * 2.0f}, {color, mix(color, rgb(0x0A0420), 0.6f), style.rim, 4.0f, r, 0.0f});
            continue;
        }
        for (int k = 0; k < steps; ++k) {
            const float a = from + each * static_cast<float>(k) / static_cast<float>(steps);
            const float b = from + each * static_cast<float>(k + 1) / static_cast<float>(steps);
            const Point2 corners[4] = {{x, y}, on(a, kRadius * style.edgeAt(static_cast<float>(k) / static_cast<float>(steps))), on(b, kRadius * style.edgeAt(static_cast<float>(k + 1) / static_cast<float>(steps))), {x, y}};
            const Color colors4[4] = {mix(color, rgb(0x0A0420), 0.55f).withAlpha(cover), color.withAlpha(cover), color.withAlpha(cover), mix(color, rgb(0x0A0420), 0.55f).withAlpha(cover)};
            draw.quad(corners, colors4);
        }
        const Point2 p = on(from, 40.0f);
        const Point2 q = on(from, kRadius * style.edgeAt(0.0f));
        const float a = from * kTau / 360.0f;
        draw.polygon({{p.x - std::sin(a) * 1.5f, p.y + std::cos(a) * 1.5f}, {q.x - std::sin(a) * 2.5f, q.y + std::cos(a) * 2.5f}, {q.x + std::sin(a) * 2.5f, q.y - std::cos(a) * 2.5f}, {p.x + std::sin(a) * 1.5f, p.y - std::cos(a) * 1.5f}}, style.rim);
    }
    const float middle = kRadius * 0.66f;
    const float side = std::min(150.0f, 2.0f * middle * std::sin(3.14159f / static_cast<float>(count)) * 0.94f);
    for (int i = 0; i < count; ++i) {
        const Json& j = prizes[static_cast<std::size_t>(i)];
        const Prize prize = prizeOf(j["k"].text(), j["n"].number());
        const float at = -90.0f + (wheelAt_ * static_cast<float>(count) + static_cast<float>(i) + 0.5f) * each;
        const Point2 p = on(at, middle);
        drawPrize(ui, prize, {p.x - side * 0.5f, p.y - side * 0.5f - 6.0f, side, side}, 1.0f);
        const std::string name = prizeName(prize, j["n"].number());
        const Point2 below = on(at, middle);
        ui.title(name, below.x, below.y + side * 0.44f, 19.0f * std::min(1.0f, (side + 26.0f) / std::max(1.0f, font_.measure(Face::kTitle, 19.0f, name))), colors::kWhite);
    }
    for (int i = 0; i < 24; ++i) {
        // Lamps around the rim run while it turns.
        const bool lit = (i + static_cast<int>(seconds_ * (wheelTurn_ >= 0.0f ? 14.0f : 3.0f))) % 3 == 0;
        const Point2 p = on(static_cast<float>(i) * 15.0f, kRadius + 12.0f);
        const Color c = lit ? rgb(0xFFFBE0) : style.lamp;
        draw.panel({p.x - 6.0f, p.y - 6.0f, 12.0f, 12.0f}, {c, c, {}, 0.0f, 6.0f, 0.0f});
    }
    draw.polygon({{x - 30.0f, y - kRadius - 48.0f}, {x + 30.0f, y - kRadius - 48.0f}, {x, y - kRadius + 26.0f}}, mix(style.lamp, rgb(0x100408), 0.65f));
    draw.polygon({{x - 23.0f, y - kRadius - 43.0f}, {x + 23.0f, y - kRadius - 43.0f}, {x, y - kRadius + 14.0f}}, mix(style.lamp, colors::kWhite, 0.12f));

    // The middle is the button.
    const bool free = wheel["free"].yes() && online_.me()["spinDay"].number() < online_.cfg()["today"].number();
    const int cost = free ? 0 : wheel["one"].number();
    const bool enough = (gems ? save_.diamonds : save_.coins) >= cost;
    const Rect hub{x - 78.0f, y - 78.0f, 156.0f, 156.0f};
    const Ui::Touch touch = ui.touch("wheel spin", hub);
    const bool can = wheelTurn_ < 0.0f && asked_ <= 0.0f;
    draw.glow(hub, style.hub.withAlpha(can ? 0.55f + 0.3f * std::sin(seconds_ * 4.0f) : 0.2f), 24.0f, 78.0f);
    draw.panel(hub, {touch.held ? rgb(0xFFF6D0) : mix(style.rim, colors::kWhite, 0.25f), style.hub, mix(style.deep, rgb(0x140606), 0.55f), 5.0f, 78.0f, 0.0f});
    ui.label("SPIN", x, y - 16.0f, 44.0f, colors::kInk, Align::kCenter, Face::kTitle);
    if (free) {
        ui.label("FREE", x, y + 28.0f, 28.0f, rgb(0x0E6A34), Align::kCenter, Face::kTitle);
    } else {
        price(ui, x, y + 28.0f, 25.0f, cost, gems, enough, colors::kInk);
    }
    if (touch.clicked && can) {
        if (!enough) {
            mixer_.play(Sound::kError);
            toast(gems ? "You need more diamonds" : "You need more coins. Win them in matches!");
        } else if (canAsk()) {
            asked_ = 4.0f;
            online_.send(Json::object().set("t", "spin").set("free", free).set("price", cost));
        }
    }
    drawChances(ui, wheel["prizes"], {ui.right() - 350.0f, 120.0f, 350.0f, std::min(700.0f, 74.0f + 54.0f * static_cast<float>(count))});
    const std::string left = timeLeft(wheel["until"].large());
    if (!left.empty()) {
        ui.label(left, ui.right() - 175.0f, 850.0f, 23.0f, colors::kSoft, Align::kCenter);
    }
}

void Game::drawBoxes(Ui& ui) {
    UiRenderer& draw = ui.draw();
    const auto& boxes = online_.cfg()["boxes"].list();
    box_ = std::clamp(box_, 0, std::max(0, static_cast<int>(boxes.size()) - 1));
    const Json& chosen = boxes[static_cast<std::size_t>(box_)];
    const bool gems = chosen["money"].text() == "diamonds";
    drawPurse(ui, "LUCKY BOXES", gems);
    if (popup_ != Popup::kLucky) {
        return;
    }
    asked_ = std::max(0.0f, asked_ - stepSeconds_);
    const Color color = colorText(chosen["color"].text(), rgb(0xA24AE0));
    const SpinStyle style = SpinStyle::of(chosen["style"]);
    paintEffect(ui, style.back, &box_, {-4.0f, -4.0f, ui.width() + 8.0f, ui.height() + 8.0f}, color, mix(color, colors::kWhite, 0.5f), asked_ > 0.0f ? 1.0f : 0.0f, 1.0f, false);
    // All boxes on the left, the chosen one large in the middle, what is in it on the right.
    const float high = std::min(150.0f, 720.0f / static_cast<float>(boxes.size()));
    for (std::size_t i = 0; i < boxes.size(); ++i) {
        const Rect card{ui.left(), 124.0f + high * static_cast<float>(i), 290.0f, high - 14.0f};
        const Color own = colorText(boxes[i]["color"].text(), rgb(0xA24AE0));
        const bool on = static_cast<int>(i) == box_;
        const Ui::Touch t = ui.touch("box " + boxes[i]["id"].text(), card);
        if (on) {
            draw.glow(card, own.withAlpha(0.6f), 18.0f, 12.0f);
        }
        draw.panel(card, {mix(own, rgb(0x120A34), on ? 0.45f : 0.72f), mix(own, rgb(0x120A34), 0.86f), on ? mix(own, colors::kWhite, 0.4f) : own.withAlpha(0.6f), on ? 3.5f : 1.5f, 12.0f, 0.0f});
        luckyBox(draw, SpinStyle::of(boxes[i]["style"]).box, card.x + 58.0f, card.centerY() - 2.0f, std::min(74.0f, high * 0.56f), own, 0.0f, 0.0f);
        const std::string name = boxes[i]["name"].text();
        ui.label(name, card.x + 112.0f, card.centerY() - 17.0f, 23.0f * std::min(1.0f, 166.0f / std::max(1.0f, font_.measure(Face::kTitle, 23.0f, name))), colors::kWhite, Align::kLeft, Face::kTitle);
        const bool g = boxes[i]["money"].text() == "diamonds";
        (g ? gem : shine::coin)(draw, card.x + 124.0f, card.centerY() + 18.0f, 25.0f, 1.0f);
        ui.label(withCommas(boxes[i]["one"].number()), card.x + 144.0f, card.centerY() + 18.0f, 22.0f, colors::kGoldLight, Align::kLeft, Face::kTitle);
        if (t.clicked) {
            box_ = static_cast<int>(i);
        }
    }
    const float x = (ui.left() + 290.0f + ui.right() - 350.0f) * 0.5f;
    const float bob = 8.0f * std::sin(seconds_ * 1.6f);
    const bool opening = asked_ > 0.0f;
    const float busy = opening ? std::clamp((4.0f - asked_) * 4.0f, 0.0f, 1.0f) : 0.0f;
    float dx = 0.0f;
    float dy = bob;
    float size = 330.0f;
    float ajar = opening ? 0.8f : 0.16f + 0.10f * std::sin(seconds_ * 2.2f);
    switch (style.open) {
        case SpinStyle::Open::kShake: dx = opening ? std::sin(seconds_ * 60.0f) * 7.0f : 0.0f; break;
        case SpinStyle::Open::kSpin:
            // It runs around in a circle and gets larger in front.
            dx = opening ? std::sin(seconds_ * 13.0f) * 90.0f * busy : 0.0f;
            size += opening ? std::cos(seconds_ * 13.0f) * 50.0f * busy : 0.0f;
            break;
        case SpinStyle::Open::kFloat: dy += opening ? -70.0f * smooth(busy) + std::sin(seconds_ * 9.0f) * 6.0f : 0.0f; break;
        case SpinStyle::Open::kBurst:
            size += opening ? 60.0f * std::fabs(std::sin(seconds_ * 11.0f)) : 0.0f;
            ajar = opening ? 0.5f + 0.5f * std::fabs(std::sin(seconds_ * 11.0f)) : ajar;
            break;
    }
    paintEffect(ui, style.face, &luckyTime_, {x - 300.0f, 120.0f, 600.0f, 600.0f}, color, mix(color, colors::kWhite, 0.5f), busy, 1.0f, true);
    luckyBox(draw, style.box, x + dx, 420.0f + dy, size, color, ajar, seconds_);
    for (int i = 0; i < 16; ++i) {
        const float t = std::fmod(seconds_ * (0.22f + 0.02f * static_cast<float>(i % 5)) + static_cast<float>(i) * 0.31f, 1.0f);
        sparkle(draw, x + std::sin(static_cast<float>(i) * 2.4f) * 210.0f, 470.0f - t * 330.0f, 6.0f + static_cast<float>(i % 4) * 4.0f, mix(color, colors::kWhite, 0.6f).withAlpha(std::sin(t * 3.14159f)));
    }
    ui.title(chosen["name"].text(), x, 178.0f, 48.0f, colors::kWhite);
    const std::string left = timeLeft(chosen["until"].large());
    ui.label(left.empty() ? "Got it already? Coins back." : left, x, 640.0f, 23.0f, colors::kSoft, Align::kCenter);
    const int cost = chosen["one"].number();
    const bool enough = (gems ? save_.diamonds : save_.coins) >= cost;
    const Rect button{x - 190.0f, 700.0f, 380.0f, 118.0f};
    draw.glow(button, colors::kGold.withAlpha(0.30f + 0.2f * std::sin(seconds_ * 3.4f)), 26.0f, 8.0f);
    const Ui::Touch open = ui.touch("box open", button);
    draw.panel(button, {open.held ? rgb(0xFFF6D0) : colors::kGoldLight, rgb(0xF59A10), rgb(0xFFF2C0), 3.0f, 12.0f, 14.0f});
    if (open.clicked && asked_ <= 0.0f) {
        if (!enough) {
            mixer_.play(Sound::kError);
            toast(gems ? "You need more diamonds" : "You need more coins. Win them in matches!");
        } else if (canAsk()) {
            asked_ = 4.0f;
            mixer_.play(Sound::kStarFall, 0.6f, 0.0f, 1.6f);
            online_.send(Json::object().set("t", "box").set("id", chosen["id"].text()).set("price", cost));
        }
    }
    ui.label("OPEN", x, button.y + 40.0f, 42.0f, colors::kInk, Align::kCenter, Face::kTitle);
    price(ui, x, button.y + 84.0f, 30.0f, cost, gems, enough, colors::kInk);
    drawChances(ui, chosen["prizes"], {ui.right() - 350.0f, 120.0f, 350.0f, std::min(740.0f, 74.0f + 54.0f * static_cast<float>(chosen["prizes"].list().size()))});
}

// What a slide or another link opens. The words are the same as on the admin page.
void Game::goTo(const std::string& place) {
    if (place == "lucky" || place == "wheel" || place == "box") {
        gemDraw_ = false;
        luckyPage_ = place == "wheel" ? LuckyPage::kWheel : place == "box" ? LuckyPage::kBoxes : LuckyPage::kDraw;
        openPopup(Popup::kLucky);
    } else if (place == "shop" || place == "topup") {
        topUp_ = place == "topup";
        shopScroll_ = 0.0f;
        openPopup(Popup::kShop);
    } else if (place == "events") {
        openPopup(Popup::kEvents);
    } else if (place == "gift") {
        openPopup(Popup::kGift);
    } else if (place == "armory") {
        openPopup(Popup::kArmory);
    } else if (place == "rank") {
        openPopup(Popup::kRank);
    } else if (place == "maps") {
        openPopup(Popup::kMap);
    } else if (place == "wardrobe") {
        openWardrobe(Wardrobe::kOutfits);
    } else if (const Prize prize = prizeOf(place, 0); prize.kind == Prize::Kind::kFinish) {
        openWardrobe(Wardrobe::kGuns);
        finish_ = prize.item;
    } else if (prize.kind == Prize::Kind::kItem) {
        if (prize.shelf == Shelf::kOutfit) {
            save_.woman = kOutfits[prize.item].woman;
            store();
        }
        constexpr Wardrobe kPages[] = {Wardrobe::kOutfits, Wardrobe::kBlades, Wardrobe::kOutfits, Wardrobe::kSkies, Wardrobe::kPacks, Wardrobe::kDrops, Wardrobe::kHair};
        openWardrobe(kPages[static_cast<std::size_t>(prize.shelf)]);
        chooseItem(prize.item);
    }
}

}  // namespace totoyo
