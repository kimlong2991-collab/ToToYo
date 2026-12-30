// Aiming with the eyes of the hero. x1 is an open sight on the gun. x2 to x8 are scopes: a large round glass with the
// enlarged world, the body of the scope around it, and the rest of the world out of focus.
#include <algorithm>
#include <cmath>

#include "game/match.h"

namespace totoyo {
namespace {

constexpr float kPi = 3.14159265f;

// Draws around a middle. Angles in degrees, 0 is to the right and 90 is down.
class Pen {
public:
    Pen(UiRenderer& draw, Point2 middle) : draw_(draw), middle_(middle) {}

    Point2 at(float degrees, float radius) const {
        const float a = degrees * kPi / 180.0f;
        return {middle_.x + std::cos(a) * radius, middle_.y + std::sin(a) * radius};
    }
    // A bent band, with another color at its outer edge.
    void arc(float from, float to, float inner, float outer, Color low, Color high) const {
        const int steps = std::max(1, static_cast<int>(std::ceil((to - from) / 5.0f)));
        for (int i = 0; i < steps; ++i) {
            const float a = from + (to - from) * static_cast<float>(i) / static_cast<float>(steps);
            const float b = from + (to - from) * static_cast<float>(i + 1) / static_cast<float>(steps);
            const Point2 corners[4] = {at(a, inner), at(a, outer), at(b, outer), at(b, inner)};
            const Color colors[4] = {low, high, high, low};
            draw_.quad(corners, colors);
        }
    }
    void arc(float from, float to, float inner, float outer, Color color) const { arc(from, to, inner, outer, color, color); }
    void ring(float radius, float thick, Color color) const { arc(0.0f, 360.0f, radius - thick * 0.5f, radius + thick * 0.5f, color); }
    // A bar that points away from the middle.
    void bar(float degrees, float from, float to, float thick, Color color, float end = -1.0f) const {
        const float a = degrees * kPi / 180.0f;
        const Point2 way{std::cos(a), std::sin(a)};
        const float last = end < 0.0f ? thick : end;
        const auto point = [&](float along, float side) { return Point2{middle_.x + way.x * along - way.y * side, middle_.y + way.y * along + way.x * side}; };
        draw_.polygon({point(from, thick * 0.5f), point(to, last * 0.5f), point(to, -last * 0.5f), point(from, -thick * 0.5f)}, color);
    }
    // A short stroke across a bar.
    void tick(float degrees, float radius, float half, float thick, Color color) const {
        const float a = degrees * kPi / 180.0f;
        const Point2 way{std::cos(a), std::sin(a)};
        const auto point = [&](float along, float side) { return Point2{middle_.x + way.x * along - way.y * side, middle_.y + way.y * along + way.x * side}; };
        draw_.polygon({point(radius - thick * 0.5f, half), point(radius + thick * 0.5f, half), point(radius + thick * 0.5f, -half), point(radius - thick * 0.5f, -half)}, color);
    }
    void dot(float radius, Color color) const { draw_.panel({middle_.x - radius, middle_.y - radius, radius * 2.0f, radius * 2.0f}, {color, color, {}, 0.0f, radius, 0.0f}); }

private:
    UiRenderer& draw_;
    Point2 middle_;
};

constexpr Color kRedDot{255, 48, 38, 255};
constexpr Color kPale{240, 246, 255, 235};
constexpr float kFour[] = {0.0f, 90.0f, 180.0f, 270.0f};

// The cross of each scope. r: radius of the lens.
void cross(const Pen& pen, int zoom, float r) {
    const auto ticks = [&](float way, float from, float step, int count, float half, float thick, Color color) {
        for (int i = 0; i < count; ++i) {
            pen.tick(way, from + step * static_cast<float>(i), half, thick, color);
        }
    };
    switch (zoom) {
        case 1:
            for (const float way : kFour) {
                pen.bar(way, 16.0f, r * 0.56f, 1.5f, kPale.withAlpha(0.45f));
                pen.bar(way, r * 0.56f, r * 0.97f, 4.0f, kPale);
            }
            pen.dot(6.0f, kRedDot);
            break;
        case 2: {
            const Color blue = rgb(0x3FA0FF);
            for (const float way : kFour) {
                pen.bar(way, 14.0f, r * 0.60f, 1.5f, kPale.withAlpha(0.75f));
                pen.bar(way, r * 0.60f, r * 0.95f, 5.0f, blue);
                pen.arc(way - 15.0f, way + 15.0f, r * 0.945f, r * 0.97f, blue);
                pen.arc(way - 15.0f, way + 15.0f, r * 0.90f, r * 0.945f, blue.withAlpha(0.0f), blue.withAlpha(0.35f));
            }
            ticks(0.0f, r * 0.22f, r * 0.085f, 4, 6.0f, 2.0f, kPale);
            ticks(180.0f, r * 0.22f, r * 0.085f, 4, 6.0f, 2.0f, kPale);
            ticks(90.0f, r * 0.20f, r * 0.095f, 4, 11.0f, 2.0f, kPale);
            pen.dot(6.0f, kRedDot);
            break;
        }
        case 3: {
            const Color red = rgb(0xFF3A34);
            for (const float way : kFour) {
                pen.bar(way, 14.0f, r * 0.62f, 1.5f, kPale.withAlpha(0.75f));
                pen.bar(way, r * 0.62f, r * 0.95f, way == 90.0f ? 7.0f : 4.0f, kPale);
                ticks(way, r * 0.24f, r * 0.12f, 3, 6.0f, 2.0f, kPale);
            }
            for (const float way : {45.0f, 135.0f, 225.0f, 315.0f}) {
                for (int i = -2; i <= 2; ++i) {
                    pen.arc(way + static_cast<float>(i) * 11.0f - 4.6f, way + static_cast<float>(i) * 11.0f + 4.6f, r * 0.89f, r * 0.93f, red);
                }
                pen.arc(way - 27.0f, way + 27.0f, r * 0.80f, r * 0.89f, red.withAlpha(0.0f), red.withAlpha(0.28f));
            }
            pen.bar(270.0f, r * 0.80f, r * 0.96f, 1.0f, red, 22.0f);
            pen.dot(6.0f, kRedDot);
            break;
        }
        case 4: {
            const Color gold = rgb(0xFFD23C);
            for (const float way : kFour) {
                pen.bar(way, 19.0f, r * 0.62f, 2.0f, gold);
                pen.bar(way, r * 0.62f, r * 0.94f, 6.5f, gold);
                ticks(way, r * 0.26f, r * 0.06f, 6, 5.0f, 1.8f, gold.withAlpha(0.9f));
            }
            for (int i = 0; i < 24; ++i) {
                pen.arc(static_cast<float>(i) * 15.0f + 2.0f, static_cast<float>(i) * 15.0f + 11.0f, r * 0.795f, r * 0.803f, gold.withAlpha(0.65f));
            }
            pen.ring(18.0f, 3.0f, gold);
            pen.dot(3.2f, gold);
            break;
        }
        case 5: {
            const Color green = rgb(0x46F046);
            for (const float way : kFour) {
                pen.bar(way, 24.0f, r * 0.76f, 2.0f, green);
                ticks(way, r * 0.30f, r * 0.10f, 5, 4.5f, 1.8f, green.withAlpha(0.9f));
            }
            pen.bar(270.0f, r * 0.76f, r * 0.96f, 8.0f, green);
            for (const float way : {0.0f, 90.0f, 180.0f}) {
                // Two strokes that point at the middle.
                for (const float side : {-1.0f, 1.0f}) {
                    pen.arc(way + side * 1.0f - 1.5f, way + side * 1.0f + 1.5f, r * 0.82f, r * 0.87f, green);
                    pen.arc(way + side * 4.0f - 1.8f, way + side * 4.0f + 1.8f, r * 0.855f, r * 0.915f, green);
                    pen.arc(way + side * 7.0f - 1.6f, way + side * 7.0f + 1.6f, r * 0.895f, r * 0.955f, green);
                }
            }
            for (int i = 0; i < 40; ++i) {
                if (i % 10 != 0) {
                    pen.arc(static_cast<float>(i) * 9.0f - 2.6f, static_cast<float>(i) * 9.0f + 2.6f, r * 0.845f, r * 0.855f, green.withAlpha(0.8f));
                }
            }
            pen.ring(22.0f, 3.5f, green);
            pen.dot(6.0f, green);
            break;
        }
        case 6: {
            const Color ice = rgb(0xD8ECFF);
            for (const float way : kFour) {
                pen.bar(way, 9.0f, r * 0.68f, 1.6f, ice.withAlpha(0.85f));
                pen.bar(way, r * 0.68f, r * 0.94f, 5.0f, ice);
                pen.tick(way, r * 0.945f, way == 0.0f || way == 180.0f ? 24.0f : 9.0f, 3.5f, ice);
                pen.tick(way, r * 0.38f, 5.0f, 9.0f, ice);
                ticks(way, r * 0.46f, r * 0.05f, 4, 4.5f, 1.6f, ice.withAlpha(0.9f));
            }
            pen.ring(r * 0.38f, 1.8f, ice.withAlpha(0.9f));
            pen.ring(r * 0.75f, 1.8f, ice.withAlpha(0.9f));
            for (const float way : {45.0f, 135.0f, 225.0f, 315.0f}) {
                pen.arc(way - 5.5f, way + 5.5f, r * 0.72f, r * 0.80f, ice);
                pen.arc(way - 3.5f, way + 3.5f, r * 0.745f, r * 0.775f, Color{60, 80, 110, 230});
            }
            pen.ring(5.5f, 2.2f, ice);
            pen.dot(1.6f, ice);
            break;
        }
        case 7: {
            for (const float way : kFour) {
                pen.bar(way, 12.0f, r * 0.62f, 1.8f, kPale.withAlpha(0.9f));
                pen.bar(way, r * 0.62f, r * 0.95f, 7.0f, kPale);
                ticks(way, r * 0.18f, r * 0.052f, 8, 4.0f, 1.6f, kPale.withAlpha(0.85f));
            }
            // How far the bullet falls: a tree of lines that gets wider with the distance.
            for (int i = 0; i < 7; ++i) {
                const float down = r * (0.26f + 0.085f * static_cast<float>(i));
                pen.tick(90.0f, down, r * (0.36f - 0.032f * static_cast<float>(i)), 1.4f, kPale.withAlpha(0.60f));
            }
            pen.ring(r * 0.93f, 1.4f, kPale.withAlpha(0.6f));
            pen.dot(6.0f, kRedDot);
            break;
        }
        default: {
            const Color cyan = rgb(0x24C0FF);
            for (const float way : kFour) {
                pen.bar(way, 26.0f, r * 0.66f, 1.6f, cyan, 4.0f);
                pen.bar(way, r * 0.66f, r * 0.88f, 6.5f, rgb(0xA8E8FF));
                pen.bar(way, r * 0.88f, r * 0.95f, 6.5f, rgb(0xA8E8FF), 0.5f);
            }
            for (const float way : {45.0f, 135.0f, 225.0f, 315.0f}) {
                pen.arc(way - 30.0f, way - 12.0f, r * 0.42f, r * 0.47f, cyan);
                pen.arc(way - 9.0f, way + 9.0f, r * 0.42f, r * 0.47f, cyan);
                pen.arc(way + 12.0f, way + 30.0f, r * 0.42f, r * 0.47f, cyan);
                pen.arc(way - 30.0f, way + 30.0f, r * 0.36f, r * 0.42f, cyan.withAlpha(0.0f), cyan.withAlpha(0.25f));
                pen.arc(way - 6.0f, way + 6.0f, r * 0.84f, r * 0.86f, cyan);
                pen.bar(way - 6.0f, r * 0.78f, r * 0.86f, 3.0f, cyan);
                pen.bar(way + 6.0f, r * 0.78f, r * 0.86f, 3.0f, cyan);
            }
            pen.ring(23.0f, 3.5f, cyan);
            pen.dot(5.5f, rgb(0x8CE4FF));
            break;
        }
    }
}

}  // namespace

// The large scopes have a large glass.
float Match::lensRadius() const {
    constexpr float kRadius[] = {250.0f, 250.0f, 268.0f, 296.0f, 300.0f, 306.0f, 314.0f, 318.0f};
    return kRadius[static_cast<std::size_t>(std::clamp(static_cast<int>(sightZoom()), 1, 8)) - 1];
}

// Only sights that were found have a place, side by side in the middle.
Rect Match::sightBox(const Ui& ui, int sight) const {
    constexpr float kWide = 66.0f;
    const Inventory& bag = battle_.bag();
    int before = 0;
    for (int i = 0; i < sight; ++i) {
        before += bag.canSight(i) ? 1 : 0;
    }
    const float left = ui.width() * 0.5f - kWide * 0.5f * static_cast<float>(bag.sightCount());
    return {left + kWide * static_cast<float>(before) + 2.0f, ui.height() * 0.5f + 324.0f, kWide - 4.0f, 42.0f};
}

void Match::drawScope(Ui& ui) const {
    UiRenderer& draw = ui.draw();
    const int zoom = static_cast<int>(sightZoom());
    const float open = lensOpen_ * lensOpen_ * (3.0f - 2.0f * lensOpen_);
    if (zoom < 2) {
        // The open sight is a real thing in the world. Only its light is drawn here.
        const Pen pen(draw, {ui.width() * 0.5f, ui.height() * 0.5f});
        const Color red = rgb(0xFF3226).withAlpha(open);
        if (!battle_.bag().reloading()) {
            draw.setLight(true);
            pen.ring(46.0f, 9.0f, red.withAlpha(open * 0.22f));
            pen.dot(9.0f, red.withAlpha(open * 0.30f));
            draw.setLight(false);
            pen.ring(46.0f, 3.0f, red);
            for (const float way : kFour) {
                pen.bar(way, 46.0f, 60.0f, 3.0f, red);
            }
            pen.dot(4.0f, red);
        }
        return;
    }
    // The scope comes up from below, and a shot pushes it to the eye.
    const float r = lensRadius() * (0.90f + 0.10f * open) * (1.0f + 0.030f * pose_.kick);
    const Point2 middle{ui.width() * 0.5f + lensSwing_.x * 0.25f, ui.height() * 0.5f + (1.0f - open) * 260.0f + lensSwing_.y * 0.25f};
    const Pen pen(draw, middle);
    constexpr Color kAccents[] = {rgb(0xB8C4D8), rgb(0x3C8CFF), rgb(0xFF4438), rgb(0xFFC23C), rgb(0x4CE84A), rgb(0xBFE4FF), rgb(0xC8CCD6), rgb(0x28B8FF)};
    const Color accent = kAccents[static_cast<std::size_t>(std::clamp(zoom, 1, 8)) - 1];
    constexpr Color kBlack{7, 8, 11, 255};
    constexpr Color kRubber{21, 23, 28, 255};
    constexpr Color kMetal{44, 48, 57, 255};
    constexpr Color kShine{118, 126, 142, 255};
    const float out = r + 40.0f;

    // The world around is out of focus and a little darker.
    draw.panel({-10.0f, -10.0f, ui.width() + 20.0f, ui.height() + 20.0f}, {Color{3, 5, 10, static_cast<uint8_t>(60.0f * open)}, Color{3, 5, 10, static_cast<uint8_t>(80.0f * open)}});
    pen.arc(0.0f, 360.0f, out - 6.0f, out + 150.0f, Color{2, 3, 6, 190}, Color{2, 3, 6, 0});

    // Behind the ring: the foot on the gun, and three knobs to turn.
    const float foot = zoom < 4 ? 74.0f : 96.0f;
    draw.polygon({{middle.x - foot, middle.y + r * 0.9f}, {middle.x + foot, middle.y + r * 0.9f}, {middle.x + foot * 1.25f, middle.y + out + 34.0f}, {middle.x - foot * 1.25f, middle.y + out + 34.0f}}, kRubber);
    draw.panel({middle.x - foot * 1.45f, middle.y + out + 26.0f, foot * 2.9f, 34.0f}, {kMetal, kBlack, kShine.withAlpha(0.35f), 1.5f, 6.0f, 0.0f});
    for (const float side : {-1.0f, 1.0f}) {
        draw.panel({middle.x + side * foot * 1.12f - 13.0f, middle.y + out + 30.0f, 26.0f, 26.0f}, {kShine, kMetal, kBlack, 2.0f, 13.0f, 0.0f});
        draw.panel({middle.x + side * foot * 1.12f - 9.0f, middle.y + out + 41.0f, 18.0f, 4.0f}, {kBlack, kBlack});
    }
    const float knob = zoom < 4 ? 40.0f : 56.0f;
    const auto grooves = [&](Rect box, bool standing) {
        draw.panel(box, {kMetal, kBlack, kShine.withAlpha(0.30f), 1.5f, 7.0f, 0.0f});
        const int count = static_cast<int>((standing ? box.w : box.h) / 11.0f);
        for (int i = 1; i < count; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(count);
            // Round: bright in the middle, dark at both ends.
            const Color c = mix(kBlack, kShine, std::sin(t * kPi) * 0.55f);
            if (standing) {
                draw.panel({box.x + box.w * t - 2.5f, box.y + 6.0f, 5.0f, box.h - 12.0f}, {c, mix(c, kBlack, 0.5f), {}, 0.0f, 2.0f, 0.0f});
            } else {
                draw.panel({box.x + 6.0f, box.y + box.h * t - 2.5f, box.w - 12.0f, 5.0f}, {c, mix(c, kBlack, 0.5f), {}, 0.0f, 2.0f, 0.0f});
            }
        }
    };
    draw.panel({middle.x - knob * 0.75f, middle.y - out - 14.0f, knob * 1.5f, 40.0f}, {kMetal, kRubber});
    grooves({middle.x - knob, middle.y - out - 46.0f, knob * 2.0f, 40.0f}, true);
    for (const float side : {-1.0f, 1.0f}) {
        draw.panel({middle.x + side * (out + 4.0f) - 22.0f, middle.y - knob * 0.72f, 44.0f, knob * 1.44f}, {kMetal, kRubber});
        grooves({middle.x + side * (out + 36.0f) - 22.0f, middle.y - knob, 44.0f, knob * 2.0f}, false);
    }

    if (lensPicture_ != 0) {
        draw.setPicture(lensPicture_);
        draw.pictureCircle(middle.x, middle.y, r + 2.0f, 0.5f, 0.5f, 0.5f, true);
    }
    // Coated glass has a little color at its edge. The dark ring of the tube moves when the scope turns.
    pen.arc(0.0f, 360.0f, r * 0.72f, r, accent.withAlpha(0.0f), accent.withAlpha(0.10f));
    const Pen shade(draw, {middle.x + lensSwing_.x, middle.y + lensSwing_.y});
    shade.arc(0.0f, 360.0f, r * 0.84f, r * 0.96f, Color{0, 0, 0, 0}, Color{0, 0, 0, 215});
    shade.arc(0.0f, 360.0f, r * 0.96f, r + 12.0f, Color{0, 0, 0, 215}, Color{0, 0, 0, 255});
    if (open > 0.4f) {
        cross(pen, zoom, r);
    }

    // The end of the scope at the eye, seen from behind: black inside, soft rubber, metal around. Light falls from above.
    pen.arc(0.0f, 360.0f, r - 2.0f, r + 9.0f, kBlack);
    for (int i = 0; i < 48; ++i) {
        const float from = static_cast<float>(i) * 7.5f;
        const float up = std::max(0.0f, -std::sin((from + 3.75f + 25.0f) * kPi / 180.0f));
        const float down = std::max(0.0f, std::sin((from + 3.75f + 25.0f) * kPi / 180.0f));
        const Color bright = mix(kRubber, kShine, 0.62f * up * up);
        pen.arc(from, from + 7.5f, r + 9.0f, r + 20.0f, mix(kBlack, kRubber, 0.6f), mix(bright, kBlack, 0.5f * down));
        pen.arc(from, from + 7.5f, r + 20.0f, r + 31.0f, mix(bright, kBlack, 0.5f * down), mix(kRubber, kBlack, 0.4f));
        pen.arc(from, from + 7.5f, r + 31.0f, out, mix(kMetal, kShine, 0.7f * up), mix(kMetal, kBlack, 0.35f + 0.5f * down));
        if (i % 2 == 0) {
            pen.arc(from + 1.6f, from + 5.9f, r + 32.5f, out - 1.5f, kBlack.withAlpha(0.55f));
        }
    }
    pen.arc(262.0f, 278.0f, r + 32.0f, out, accent);

    // How much it enlarges stands on the right knob.
    const Rect plate{middle.x + out + 12.0f, middle.y - 24.0f, 58.0f, 48.0f};
    draw.panel(plate, {Color{10, 12, 18, 235}, Color{10, 12, 18, 235}, accent, 2.0f, 9.0f, 0.0f});
    ui.title("X" + std::to_string(zoom), plate.centerX(), plate.centerY(), 30.0f, colors::kWhite);
}

// Below the lens: one touch for every scope that was found and fits this gun.
void Match::drawSights(Ui& ui) const {
    const Inventory& bag = battle_.bag();
    if (bag.sightCount() < 2) {
        return;
    }
    UiRenderer& draw = ui.draw();
    for (int i = 0; i <= Inventory::kBestScope; ++i) {
        if (!bag.canSight(i)) {
            continue;
        }
        const Rect box = sightBox(ui, i);
        const bool on = i == bag.sight();
        const Color back = on ? colors::kGold : Color{10, 16, 40, 205};
        draw.panel(box, {back, on ? rgb(0xFFAE00) : back, on ? colors::kGoldLight : colors::kWhite.withAlpha(0.45f), 2.0f, 9.0f, 0.0f});
        ui.label("x" + std::to_string(i + 1), box.centerX(), box.centerY(), 26.0f, on ? colors::kInk : colors::kWhite, Align::kCenter, Face::kTitle);
    }
}

void drawNoSign(UiRenderer& draw, float x, float y, float r) {
    const Color red = rgb(0xFF3B35);
    draw.panel({x - r, y - r, r * 2.0f, r * 2.0f}, {Color{40, 6, 14, 235}, Color{40, 6, 14, 235}, red, r * 0.24f, r, 0.0f});
    const float a = r * 0.62f;
    const float b = r * 0.12f;
    draw.polygon({{x - a - b, y - a + b}, {x - a + b, y - a - b}, {x + a + b, y + a - b}, {x + a - b, y + a + b}}, red);
}

}  // namespace totoyo
