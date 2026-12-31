// The lucky boxes: seven kinds, and the show when one opens.
#include "game/lucky_boxes.h"

#include <algorithm>
#include <cmath>

#include "game/shine.h"
#include "scenes/props.h"

namespace totoyo {

using namespace shine;

namespace {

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

// A flat ring that lies on the ground or around the box. Only the part from a to b.
void oval(UiRenderer& draw, float x, float y, float wide, float tall, float thick, Color color, float a = 0.0f, float b = kTau) {
    const int steps = std::max(4, static_cast<int>(std::clamp(wide * 0.11f, 24.0f, 96.0f) * (b - a) / kTau));
    for (int i = 0; i < steps; ++i) {
        const float p = a + (b - a) * static_cast<float>(i) / static_cast<float>(steps);
        const float q = a + (b - a) * static_cast<float>(i + 1) / static_cast<float>(steps);
        const auto at = [&](float angle, float more) { return Point2{x + std::cos(angle) * (wide + more), y + std::sin(angle) * (tall + more * std::max(0.35f, tall / wide))}; };
        draw.quad({at(p, -thick), at(q, -thick), at(q, thick), at(p, thick)}, {color, color, color, color});
    }
}

// A tower like a closed lotus flower.
void tower(UiRenderer& draw, float x, float foot, float wide, float tall, Color stone, Color dark, Color light) {
    constexpr int kTiers = 7;
    const auto half = [&](float v) { return wide * 0.5f * std::pow(std::max(0.0f, 1.0f - v * v * 0.94f), 0.62f); };
    for (int i = 0; i < kTiers; ++i) {
        const float a = static_cast<float>(i) / kTiers;
        const float b = static_cast<float>(i + 1) / kTiers;
        const float ya = foot - tall * a;
        const float yb = foot - tall * b;
        const float in = half(b) * 0.96f;
        const float out = half(a);
        const Color low = mix(stone, dark, 0.35f);
        draw.quad({{x - in, yb}, {x, yb}, {x, ya}, {x - out * 0.94f, ya}}, {mix(stone, dark, 0.2f), mix(stone, light, 0.55f), stone, mix(low, dark, 0.4f)});
        draw.quad({{x, yb}, {x + in, yb}, {x + out * 0.94f, ya}, {x, ya}}, {mix(stone, light, 0.55f), mix(stone, dark, 0.45f), dark, stone});
        // The rim of every floor, with small leaves on it.
        const float rim = tall * 0.018f;
        draw.quad({{x - out, ya - rim}, {x + out, ya - rim}, {x + out, ya + rim}, {x - out, ya + rim}}, {colors::kGold, mix(colors::kGold, dark, 0.4f), mix(colors::kGold, dark, 0.6f), colors::kGoldLight});
        for (const float k : {-0.72f, 0.0f, 0.72f}) {
            const float r = wide * 0.055f * (1.0f - 0.6f * a);
            draw.polygon({{x + out * k - r, ya - rim}, {x + out * k, ya - rim - r * 2.6f}, {x + out * k + r, ya - rim}}, mix(colors::kGoldLight, stone, 0.25f));
        }
    }
    draw.polygon({{x - wide * 0.035f, foot - tall * 0.99f}, {x, foot - tall * 1.16f}, {x + wide * 0.035f, foot - tall * 0.99f}}, colors::kGoldLight);
}

// The temple of Angkor as a treasure box: five towers on three steps. The middle one goes up when it opens.
void temple(UiRenderer& draw, float x, float y, float size, Color color, float open, float seconds) {
    const Color dark = mix(color, rgb(0x0A0618), 0.62f);
    const Color stone = mix(color, rgb(0xC8A878), 0.30f);
    const Color light = mix(color, colors::kWhite, 0.55f);
    const float foot = y + size * 0.36f;
    rays(draw, x, y, size * 0.15f, size * 1.15f, 16, seconds * 0.18f, light.withAlpha(0.25f + 0.55f * open));
    draw.glow({x - size * 0.5f, foot - 4.0f, size, 12.0f}, Color{0, 0, 10, 190}, 24.0f, 8.0f);
    draw.glow({x - size * 0.2f, y - size * 0.2f, size * 0.4f, size * 0.4f}, light.withAlpha(0.25f + 0.55f * open), size * 0.24f, size * 0.18f);
    const float floor = foot - size * 0.20f;
    tower(draw, x - size * 0.21f, floor, size * 0.17f, size * 0.30f, mix(stone, dark, 0.35f), dark, light);
    tower(draw, x + size * 0.21f, floor, size * 0.17f, size * 0.30f, mix(stone, dark, 0.35f), dark, light);
    const float lift = open * size * 0.12f;
    if (open > 0.02f) {
        draw.setLight(true);
        draw.quad({{x - size * 0.11f, floor - size * 0.02f - lift}, {x + size * 0.11f, floor - size * 0.02f - lift}, {x + size * 0.13f, floor}, {x - size * 0.13f, floor}}, {light, light, colors::kWhite, colors::kWhite});
        draw.setLight(false);
    }
    tower(draw, x, floor - lift, size * 0.26f, size * 0.50f, stone, dark, light);
    // The gallery with its pillars.
    draw.panel({x - size * 0.42f, floor - size * 0.02f, size * 0.84f, size * 0.12f}, {mix(stone, light, 0.2f), mix(stone, dark, 0.45f), {}, 0.0f, 3.0f, 0.0f});
    for (int i = 0; i < 12; ++i) {
        const float px = x + size * (-0.385f + 0.07f * static_cast<float>(i));
        if (std::fabs(px - x) > size * 0.12f) {
            draw.panel({px - size * 0.017f, floor + size * 0.015f, size * 0.034f, size * 0.075f}, {dark, mix(dark, light, 0.25f + 0.5f * open), {}, 0.0f, 2.0f, 0.0f});
        }
    }
    draw.panel({x - size * 0.44f, floor - size * 0.035f, size * 0.88f, size * 0.026f}, {colors::kGoldLight, colors::kGold, {}, 0.0f, 3.0f, 0.0f});
    tower(draw, x - size * 0.37f, floor - size * 0.02f, size * 0.13f, size * 0.20f, stone, dark, light);
    tower(draw, x + size * 0.37f, floor - size * 0.02f, size * 0.13f, size * 0.20f, stone, dark, light);
    for (int i = 0; i < 3; ++i) {
        const float k = static_cast<float>(i);
        const float half = size * (0.44f + 0.035f * k);
        draw.panel({x - half, floor + size * (0.095f + 0.045f * k), half * 2.0f, size * 0.047f}, {mix(stone, light, 0.28f), mix(stone, dark, 0.55f), {}, 0.0f, 3.0f, 0.0f});
        draw.panel({x - half, floor + size * (0.095f + 0.045f * k), half * 2.0f, size * 0.009f}, {colors::kGoldLight, colors::kGold, {}, 0.0f, 2.0f, 0.0f});
    }
    // The gate in the middle, and its stairs.
    draw.polygon({{x - size * 0.13f, floor - size * 0.02f}, {x, floor - size * 0.13f}, {x + size * 0.13f, floor - size * 0.02f}}, colors::kGold);
    draw.polygon({{x - size * 0.09f, floor - size * 0.025f}, {x, floor - size * 0.10f}, {x + size * 0.09f, floor - size * 0.025f}}, mix(stone, dark, 0.3f));
    const Color inside = mix(mix(dark, light, 0.45f + 0.15f * std::sin(seconds * 2.4f)), colors::kWhite, open);
    draw.panel({x - size * 0.075f, floor - size * 0.02f, size * 0.15f, size * 0.12f}, {colors::kGoldLight, colors::kGold, {}, 0.0f, 3.0f, 0.0f});
    draw.panel({x - size * 0.052f, floor, size * 0.104f, size * 0.10f}, {inside, mix(inside, light, 0.4f), {}, 0.0f, 3.0f, 0.0f});
    for (int i = 0; i < 4; ++i) {
        const float half = size * (0.075f + 0.012f * static_cast<float>(i));
        draw.panel({x - half, floor + size * (0.098f + 0.033f * static_cast<float>(i)), half * 2.0f, size * 0.031f}, {mix(stone, colors::kWhite, 0.35f), mix(stone, dark, 0.4f), {}, 0.0f, 1.0f, 0.0f});
    }
}

// One head of a Naga on its neck. a: how far it leans to the side.
void nagaHead(UiRenderer& draw, Point2 foot, float a, float tall, Color skin, Color dark, Color light, float seconds) {
    const Point2 up{std::sin(a), -std::cos(a)};
    const Point2 side{-up.y, up.x};
    const auto at = [&](float along, float wide) { return Point2{foot.x + (up.x * along + side.x * wide) * tall, foot.y + (up.y * along + side.y * wide) * tall}; };
    const auto both = [&](float a0, float w0, float a1, float w1, Color in, Color out) {
        draw.quad({at(a0, 0.0f), at(a0, -w0), at(a1, -w1), at(a1, 0.0f)}, {in, out, out, in});
        draw.quad({at(a0, 0.0f), at(a0, w0), at(a1, w1), at(a1, 0.0f)}, {in, mix(out, dark, 0.4f), mix(out, dark, 0.4f), in});
    };
    const Color gold = colors::kGold;
    // The crown of flames behind the head.
    for (int i = -3; i <= 3; ++i) {
        const float k = static_cast<float>(i);
        const float high = 1.10f - 0.045f * k * k;
        draw.polygon({at(0.74f, k * 0.055f - 0.040f), at(high, k * 0.085f), at(0.74f, k * 0.055f + 0.040f)}, i % 2 == 0 ? colors::kGoldLight : gold);
    }
    both(0.0f, 0.10f, 0.32f, 0.12f, mix(skin, light, 0.35f), skin);
    both(0.32f, 0.12f, 0.58f, 0.23f, mix(skin, light, 0.40f), skin);
    both(0.58f, 0.23f, 0.78f, 0.19f, mix(skin, light, 0.40f), skin);
    both(0.78f, 0.19f, 0.94f, 0.07f, mix(skin, light, 0.55f), skin);
    for (int i = 0; i < 6; ++i) {
        // The belly has golden plates.
        const float v = 0.06f + 0.085f * static_cast<float>(i);
        draw.polygon({at(v, -0.055f), at(v + 0.05f, -0.062f), at(v + 0.05f, 0.062f), at(v, 0.055f)}, mix(dark, light, 0.35f));
    }
    for (const float s : {-1.0f, 1.0f}) {
        draw.polygon({at(0.60f, s * 0.225f), at(0.66f, s * 0.13f), at(0.74f, s * 0.195f)}, gold);
        draw.polygon({at(0.73f, s * 0.035f), at(0.79f, s * 0.115f), at(0.755f, s * 0.115f)}, mix(rgb(0xFF3A2A), colors::kWhite, 0.25f + 0.25f * std::sin(seconds * 3.0f)));
    }
    draw.polygon({at(0.60f, -0.07f), at(0.70f, -0.085f), at(0.70f, 0.085f), at(0.60f, 0.07f)}, dark);
    draw.polygon({at(0.695f, -0.06f), at(0.625f, -0.045f), at(0.695f, -0.03f)}, colors::kWhite);
    draw.polygon({at(0.695f, 0.03f), at(0.625f, 0.045f), at(0.695f, 0.06f)}, colors::kWhite);
}

// A royal chest with five heads of a Naga that watch over it.
void nagaBox(UiRenderer& draw, float x, float y, float size, Color color, float open, float seconds) {
    const Color dark = mix(color, rgb(0x04061C), 0.62f);
    const Color light = mix(color, colors::kWhite, 0.55f);
    const float tall = size * (0.66f + 0.10f * open);
    for (const int i : {-2, 2, -1, 1, 0}) {
        const float k = static_cast<float>(i);
        const float sway = 0.03f * std::sin(seconds * 1.7f + k);
        nagaHead(draw, {x + k * size * 0.115f, y - size * 0.05f}, k * 0.30f + sway, tall * (1.0f - 0.08f * std::fabs(k)), mix(mix(rgb(0xE8A020), color, 0.12f), dark, 0.10f * std::fabs(k)), dark, colors::kGoldLight, seconds + k);
    }
    chest(draw, x, y + size * 0.08f, size * 0.82f, mix(color, rgb(0x101A60), 0.25f), open, seconds);
    // A royal stone on the lock.
    const float gx = x;
    const float gy = y + size * 0.08f - open * size * 0.164f + size * 0.074f;
    const float r = size * 0.060f;
    draw.glow({gx - r, gy - r, r * 2.0f, r * 2.0f}, light.withAlpha(0.7f), r, r);
    draw.polygon({{gx - r, gy}, {gx, gy - r * 1.25f}, {gx + r, gy}, {gx, gy + r * 1.25f}}, mix(color, colors::kWhite, 0.2f));
    draw.polygon({{gx - r * 0.55f, gy - r * 0.1f}, {gx, gy - r * 0.95f}, {gx + r * 0.2f, gy - r * 0.1f}}, colors::kWhite.withAlpha(0.75f));
}

// ---------------------------------------------------------------- the opening

// Two dragons of light that fly up around the box and then into it. Only the part in front of the box, or behind it.
void dragons(UiRenderer& draw, float x, float y, float time, Color first, Color second, bool front) {
    const float go = smooth((time - 0.35f) / 0.5f);
    const float dive = smooth((time - kBoxOpensAt + 0.30f) / 0.45f);
    if (go <= 0.0f || dive >= 1.0f) {
        return;
    }
    constexpr int kParts = 34;
    for (int d = 0; d < 2; ++d) {
        const Color skin = d == 0 ? first : second;
        const float head = time * 4.6f + static_cast<float>(d) * kTau * 0.5f;
        const auto place = [&](float u) {
            // u: 0 at the head, 1 at the tail.
            const float a = head - u * 4.4f;
            const float r = (300.0f - 40.0f * u) * (1.0f - dive * (1.0f - 0.5f * u)) * (0.4f + 0.6f * go);
            const float up = 150.0f - 330.0f * smooth((time - 0.35f - u * 0.55f) / 1.6f) + 26.0f * std::sin(a * 1.5f);
            return Point2{x + std::cos(a) * r, y + up * (1.0f - dive) + std::sin(a) * r * 0.26f};
        };
        const auto inFront = [&](float u) { return std::sin(head - u * 4.4f) > 0.0f; };
        const auto wide = [](float u) { return 21.0f * std::pow(1.0f - u, 0.7f) + 2.0f; };
        for (int i = kParts - 1; i >= 0; --i) {
            const float u = static_cast<float>(i) / kParts;
            const float v = static_cast<float>(i + 1) / kParts;
            if (inFront((u + v) * 0.5f) != front) {
                continue;
            }
            const Point2 p = place(u);
            const Point2 q = place(v);
            const float len = std::max(0.01f, std::hypot(p.x - q.x, p.y - q.y));
            const Point2 n{-(p.y - q.y) / len, (p.x - q.x) / len};
            const float wp = wide(u);
            const float wq = wide(v);
            const Color edge = mix(skin, rgb(0x0A0A30), front ? 0.30f : 0.55f);
            const Color mid = mix(skin, colors::kWhite, front ? 0.65f : 0.30f);
            draw.setLight(true);
            draw.quad({{p.x - n.x * wp * 2.6f, p.y - n.y * wp * 2.6f}, p, q, {q.x - n.x * wq * 2.6f, q.y - n.y * wq * 2.6f}}, {skin.withAlpha(0.0f), skin.withAlpha(0.5f), skin.withAlpha(0.5f), skin.withAlpha(0.0f)});
            draw.quad({{p.x + n.x * wp * 2.6f, p.y + n.y * wp * 2.6f}, p, q, {q.x + n.x * wq * 2.6f, q.y + n.y * wq * 2.6f}}, {skin.withAlpha(0.0f), skin.withAlpha(0.5f), skin.withAlpha(0.5f), skin.withAlpha(0.0f)});
            draw.setLight(false);
            draw.quad({{p.x - n.x * wp, p.y - n.y * wp}, p, q, {q.x - n.x * wq, q.y - n.y * wq}}, {edge, mid, mid, edge});
            draw.quad({{p.x + n.x * wp, p.y + n.y * wp}, p, q, {q.x + n.x * wq, q.y + n.y * wq}}, {edge, mid, mid, edge});
            if (i % 2 == 0 && i > 0) {
                // Fins on the back.
                const float s = n.y < 0.0f ? 1.0f : -1.0f;
                draw.polygon({{p.x + n.x * wp * s, p.y + n.y * wp * s}, {q.x + n.x * (wq + 15.0f) * s, q.y + n.y * (wq + 15.0f) * s}, {q.x + n.x * wq * s, q.y + n.y * wq * s}}, colors::kGoldLight);
            }
        }
        if (inFront(0.0f) == front) {
            const Point2 p = place(0.0f);
            const Point2 q = place(0.03f);
            const float len = std::max(0.01f, std::hypot(p.x - q.x, p.y - q.y));
            const Point2 f{(p.x - q.x) / len, (p.y - q.y) / len};
            const Point2 n = f.x >= 0.0f ? Point2{f.y, -f.x} : Point2{-f.y, f.x};  // always up
            const auto at = [&](float along, float high) { return Point2{p.x + f.x * along + n.x * high, p.y + f.y * along + n.y * high}; };
            const Color mid = mix(skin, colors::kWhite, 0.45f);
            const Color low = mix(skin, rgb(0x0A0A30), 0.35f);
            draw.glow({p.x - 22.0f, p.y - 22.0f, 44.0f, 44.0f}, skin.withAlpha(0.8f), 34.0f, 22.0f);
            for (int i = 0; i < 4; ++i) {
                // The mane.
                const float k = static_cast<float>(i);
                draw.polygon({at(-6.0f - 5.0f * k, 16.0f - 11.0f * k), at(-46.0f - 4.0f * k, 34.0f - 19.0f * k + 4.0f * std::sin(time * 14.0f + k)), at(-10.0f - 5.0f * k, 4.0f - 9.0f * k)}, i % 2 == 0 ? colors::kGoldLight : colors::kGold);
            }
            draw.polygon({at(-16.0f, 20.0f), at(18.0f, 22.0f), at(56.0f, 10.0f), at(58.0f, 1.0f), at(-16.0f, -4.0f)}, mid);
            draw.polygon({at(-16.0f, -4.0f), at(16.0f, -8.0f), at(46.0f, -20.0f), at(42.0f, -27.0f), at(4.0f, -24.0f), at(-16.0f, -18.0f)}, low);
            draw.polygon({at(6.0f, 20.0f), at(-34.0f, 52.0f), at(-6.0f, 22.0f)}, colors::kGoldLight);
            draw.polygon({at(34.0f, 0.0f), at(38.0f, -13.0f), at(42.0f, 0.0f)}, colors::kWhite);
            draw.polygon({at(48.0f, 0.0f), at(51.0f, -11.0f), at(54.0f, 0.0f)}, colors::kWhite);
            draw.polygon({at(10.0f, 16.0f), at(24.0f, 13.0f), at(12.0f, 8.0f)}, rgb(0xFF3020));
        }
    }
}

// Three rings with signs. One after the other stops, and its lock turns to gold.
void locks(UiRenderer& draw, float x, float y, float time, Color light, bool front) {
    const float in = smooth((time - 0.25f) / 0.4f);
    const float off = smooth((time - kBoxOpensAt) / 0.35f);
    if (in <= 0.0f || off >= 1.0f) {
        return;
    }
    for (int i = 0; i < 3; ++i) {
        const float beat = kBoxBeats[i];
        const bool done = time >= beat;
        const float hit = done ? std::exp(-(time - beat) * 5.0f) : 0.0f;
        const float left = done ? 0.0f : beat - time;
        // It gets slower and stops with its lock in front.
        const float turn = (i % 2 == 0 ? 1.0f : -1.0f) * left * left * 6.0f + kTau * 0.25f;
        const float wide = (300.0f + 34.0f * static_cast<float>(i)) * (0.6f + 0.4f * in) * (1.0f + 1.4f * off) + 26.0f * hit;
        const float tall = wide * 0.24f;
        const float cy = y + 110.0f - 105.0f * static_cast<float>(i);
        const Color color = mix(done ? colors::kGoldLight : light, colors::kWhite, 0.8f * hit).withAlpha((front ? 0.95f : 0.45f) * in * (1.0f - off));
        const float a = front ? 0.0f : kTau * 0.5f;
        draw.setLight(true);
        oval(draw, x, cy, wide, tall, 14.0f, color.withAlpha(0.22f * in * (1.0f - off)), a, a + kTau * 0.5f);
        draw.setLight(false);
        oval(draw, x, cy, wide, tall, 2.6f, color, a, a + kTau * 0.5f);
        oval(draw, x, cy, wide * 0.93f, tall * 0.93f, 1.2f, color, a, a + kTau * 0.5f);
        for (int k = 0; k < 16; ++k) {
            const float at = turn + static_cast<float>(k) / 16.0f * kTau;
            if ((std::sin(at) > 0.0f) != front) {
                continue;
            }
            const float px = x + std::cos(at) * wide;
            const float py = cy + std::sin(at) * tall;
            if (k != 0) {
                sparkle(draw, px, py, k % 4 == 0 ? 15.0f : 7.0f, color);
                continue;
            }
            const float s = 24.0f + 12.0f * hit;
            draw.glow({px - s, py - s, s * 2.0f, s * 2.0f}, color.withAlpha(0.7f), 24.0f, s);
            draw.panel({px - s * 0.55f, py - s * (done ? 1.75f : 1.35f), s * 1.1f, s * 1.5f}, {Color{0, 0, 0, 0}, Color{0, 0, 0, 0}, color, 5.0f, s * 0.55f, 0.0f});
            draw.panel({px - s, py - s * 0.55f, s * 2.0f, s * 1.5f}, {mix(color, colors::kWhite, 0.3f), mix(color, rgb(0x301808), 0.35f), rgb(0x301808), 2.0f, 7.0f, 0.0f});
            draw.panel({px - 4.0f, py - 3.0f, 8.0f, 15.0f}, {rgb(0x301808), rgb(0x301808), {}, 0.0f, 4.0f, 0.0f});
        }
    }
}

void lightning(UiRenderer& draw, float x, float y, float time, Color color, int count, float reach) {
    const int flash = static_cast<int>(time * 15.0f);
    draw.setLight(true);
    for (int b = 0; b < count; ++b) {
        const int seed = flash * 31 + b * 97;
        const float a = props::chance(seed) * kTau;
        const Point2 way{std::cos(a), std::sin(a) * 0.8f};
        Point2 p{x + way.x * 90.0f, y + way.y * 90.0f};
        const float step = reach * (0.10f + 0.06f * props::chance(seed + 1));
        for (int i = 0; i < 7; ++i) {
            const float off = (props::chance(seed + 5 + i * 3) - 0.5f) * step * 1.5f;
            const Point2 q{p.x + way.x * step - way.y * off, p.y + way.y * step + way.x * off};
            const float len = std::max(0.01f, std::hypot(q.x - p.x, q.y - p.y));
            const Point2 n{-(q.y - p.y) / len, (q.x - p.x) / len};
            const float w = 4.0f * (1.0f - static_cast<float>(i) / 7.5f);
            for (const float k : {4.0f, 1.0f}) {
                const Color c = k > 1.0f ? color.withAlpha(0.22f) : colors::kWhite.withAlpha(0.9f);
                draw.quad({{p.x - n.x * w * k, p.y - n.y * w * k}, {p.x + n.x * w * k, p.y + n.y * w * k}, {q.x + n.x * w * k, q.y + n.y * w * k}, {q.x - n.x * w * k, q.y - n.y * w * k}}, {c, c, c, c});
            }
            p = q;
        }
    }
    draw.setLight(false);
}

// A pillar of light from the box to the sky.
void beam(UiRenderer& draw, float x, float foot, float wide, Color color, float power) {
    draw.setLight(true);
    for (const float k : {1.0f, 0.55f, 0.22f}) {
        const float half = wide * k;
        const Color in = mix(color, colors::kWhite, 1.0f - k).withAlpha(0.55f * power);
        const Color none = color.withAlpha(0.0f);
        draw.quad({{x - half * 1.5f, -20.0f}, {x, -20.0f}, {x, foot}, {x - half * 0.7f, foot}}, {none, in, in, none});
        draw.quad({{x, -20.0f}, {x + half * 1.5f, -20.0f}, {x + half * 0.7f, foot}, {x, foot}}, {in, none, none, in});
    }
    draw.setLight(false);
}

}  // namespace

namespace {

// Small things that fall through the whole picture.
void rain(UiRenderer& draw, unsigned layers, Color color, float time, float width, float high, float opacity) {
    constexpr unsigned kKinds[] = {SpinStyle::kPetals, SpinStyle::kStars, SpinStyle::kCoins, SpinStyle::kFire, SpinStyle::kSnow};
    for (int kind = 0; kind < 5; ++kind) {
        if ((layers & kKinds[kind]) == 0) {
            continue;
        }
        draw.setLight(kKinds[kind] == SpinStyle::kFire);
        for (int i = 0; i < 38; ++i) {
            const int seed = i * 17 + kind * 991;
            const float speed = 0.16f + 0.16f * props::chance(seed + 1);
            const float t = std::fmod(time * speed + props::chance(seed + 2), 1.0f);
            const float sway = std::sin(time * (1.0f + props::chance(seed + 3)) + static_cast<float>(i)) * 46.0f;
            const float x = props::chance(seed + 4) * width + sway;
            const bool up = kKinds[kind] == SpinStyle::kFire;
            const float y = (up ? 1.0f - t : t) * (high + 120.0f) - 60.0f;
            const float r = 8.0f + 13.0f * props::chance(seed + 5);
            const float turn = time * (1.0f + 2.0f * props::chance(seed + 6)) + static_cast<float>(i);
            const float flat = std::cos(turn * 1.7f);
            const float seen = opacity * std::min(1.0f, 6.0f * std::min(t, 1.0f - t));
            const Point2 along{std::cos(turn), std::sin(turn)};
            const auto at = [&](float a, float b) { return Point2{x + (along.x * a - along.y * b * flat) * r, y + (along.y * a + along.x * b * flat) * r}; };
            switch (kKinds[kind]) {
                case SpinStyle::kPetals: {
                    const Color pink = mix(rgb(0xFF8CBE), color, 0.25f);
                    draw.quad({at(-1.0f, 0.0f), at(0.1f, -0.62f), at(1.0f, 0.0f), at(0.1f, 0.62f)},
                              {mix(pink, rgb(0x7A1044), 0.4f).withAlpha(seen), pink.withAlpha(seen), mix(pink, colors::kWhite, 0.7f).withAlpha(seen), pink.withAlpha(seen)});
                    break;
                }
                case SpinStyle::kStars: draw.icon(Icon::kStar, x, y, r * 2.0f, mix(color, colors::kWhite, 0.4f + 0.4f * flat).withAlpha(seen)); break;
                case SpinStyle::kCoins: {
                    const float half = std::max(2.0f, r * std::fabs(flat));
                    draw.panel({x - half, y - r, half * 2.0f, r * 2.0f}, {colors::kGoldLight.withAlpha(seen), colors::kGold.withAlpha(seen), rgb(0x9A5A08).withAlpha(seen), 2.0f, half, 0.0f});
                    break;
                }
                case SpinStyle::kFire: {
                    const float h = r * (2.4f + std::sin(turn * 5.0f));
                    const Color hot = mix(color, rgb(0xFF7A1C), 0.5f).withAlpha(seen * 0.8f);
                    draw.quad({{x - r * 0.6f, y}, {x, y - h}, {x + r * 0.6f, y}, {x, y + r * 0.8f}}, {hot.withAlpha(0.0f), hot.withAlpha(0.0f), hot.withAlpha(0.0f), mix(hot, colors::kWhite, 0.6f).withAlpha(seen)});
                    break;
                }
                default: draw.panel({x - r * 0.4f, y - r * 0.4f, r * 0.8f, r * 0.8f}, {colors::kWhite.withAlpha(seen), rgb(0xD0E8FF).withAlpha(seen), {}, 0.0f, r * 0.4f, 0.0f}); break;
            }
        }
        draw.setLight(false);
    }
}

}  // namespace

void luckyBox(UiRenderer& draw, SpinStyle::Box kind, float x, float y, float size, Color color, float open, float seconds, BoxArt art) {
    if (art.closed != 0) {
        const Color light = mix(color, colors::kWhite, 0.45f);
        rays(draw, x, y, size * 0.2f, size * 1.15f, 14, seconds * 0.22f, light.withAlpha(0.25f + 0.5f * std::min(1.0f, open)));
        draw.glow({x - size * 0.25f, y - size * 0.25f, size * 0.5f, size * 0.5f}, light.withAlpha(0.25f + 0.55f * std::min(1.0f, open)), size * 0.25f, size * 0.25f);
        const float half = size * (0.58f + 0.03f * open);
        const Rect place{x - half, y - half, half * 2.0f, half * 2.0f};
        const float changed = art.opened != 0 ? smooth((open - 0.35f) * 2.5f) : 0.0f;
        if (changed < 1.0f) {
            draw.setPicture(art.closed);
            draw.picture(place, 0.0f, 0.0f, 1.0f, 1.0f, Color{}.withAlpha(1.0f - changed * changed));
        }
        if (changed > 0.0f) {
            draw.setPicture(art.opened);
            draw.picture(place, 0.0f, 0.0f, 1.0f, 1.0f, Color{}.withAlpha(changed));
        }
        return;
    }
    switch (kind) {
        case SpinStyle::Box::kChest: chest(draw, x, y, size, color, open, seconds); break;
        case SpinStyle::Box::kLantern: lantern(draw, x, y + size * 0.05f, size * 0.92f, color, open, seconds); break;
        case SpinStyle::Box::kLotus: lotusBox(draw, x, y + size * 0.05f, size * 1.25f, color, open, seconds); break;
        case SpinStyle::Box::kEgg: egg(draw, x, y + size * 0.05f, size * 0.95f, color, open, seconds); break;
        case SpinStyle::Box::kCrystal: crystal(draw, x, y + size * 0.05f, size * 0.95f, color, open, seconds); break;
        case SpinStyle::Box::kTemple: temple(draw, x, y + size * 0.10f, size * 1.15f, color, open, seconds); break;
        case SpinStyle::Box::kNaga: nagaBox(draw, x, y + size * 0.13f, size * 0.93f, color, open, seconds); break;
    }
}

void boxShow(UiRenderer& draw, const SpinStyle& style, Color own, Color light, int strong, float time, float width, float high, BoxArt art) {
    const float x = width * 0.5f;
    const float come = smooth(time / 0.45f);
    const float charge = smooth((time - 0.30f) / 1.7f);
    const float open = smooth((time - kBoxOpensAt) / 0.55f);
    // The color of the box turns into the color of the prize.
    const Color glow = mix(own, light, smooth((time - 0.9f) / 1.0f));
    const Color bright = mix(glow, colors::kWhite, 0.45f);
    float y = high * 0.52f;
    float dx = 0.0f;
    float dy = 0.0f;
    float size = 300.0f + 80.0f * come;
    float ajar = 0.05f + 0.12f * charge + open;
    float beat = 0.0f;
    for (const float at : kBoxBeats) {
        beat += time >= at ? std::exp(-(time - at) * 6.0f) : 0.0f;
    }
    const float busy = charge * (1.0f - open);
    switch (style.open) {
        case SpinStyle::Open::kShake: dx = std::sin(time * 62.0f) * 12.0f * busy; dy = -std::fabs(std::sin(time * 15.0f)) * 26.0f * busy; break;
        case SpinStyle::Open::kSpin:
            dx = std::sin(time * time * 6.0f) * 150.0f * busy;
            size += std::cos(time * time * 6.0f) * 70.0f * busy;
            break;
        case SpinStyle::Open::kFloat: dy = -80.0f * smooth((time - 0.3f) / 1.4f) * (1.0f - open) + std::sin(time * 8.0f) * 5.0f; break;
        case SpinStyle::Open::kBurst: size += 90.0f * beat * (1.0f - open); ajar += 0.5f * beat * (1.0f - open); break;
        case SpinStyle::Open::kUnlock: size += 34.0f * beat; dx = std::sin(time * 70.0f) * 5.0f * beat; break;
        case SpinStyle::Open::kDragon: dy = -30.0f * busy + std::sin(time * 6.0f) * 6.0f; dx = std::sin(time * 55.0f) * 5.0f * smooth((time - 1.5f) / 0.5f) * (1.0f - open); break;
    }
    const float foot = y + 190.0f;
    const Color night{4, 2, 18, static_cast<uint8_t>(150.0f * come)};
    draw.panel({-10.0f, -10.0f, width + 20.0f, high + 20.0f}, {night, night});
    rain(draw, style.layers, own, time, width, high, come);
    rays(draw, x, y, 60.0f, 500.0f + 500.0f * charge, 22, time * 0.5f, glow.withAlpha(0.15f + 0.45f * charge));
    draw.glow({x - 150.0f, y - 150.0f, 300.0f, 300.0f}, glow.withAlpha(0.20f + 0.60f * charge), 190.0f, 150.0f);
    // A circle with signs on the ground.
    const float ground = 330.0f * come;
    for (const float k : {1.0f, 0.93f, 0.70f}) {
        oval(draw, x, foot, ground * k + 1.0f, ground * k * 0.24f + 1.0f, k == 1.0f ? 3.0f : 1.6f, bright.withAlpha(0.35f + 0.5f * charge));
    }
    for (int i = 0; i < 20; ++i) {
        const float a = time * 0.9f + static_cast<float>(i) / 20.0f * kTau;
        sparkle(draw, x + std::cos(a) * ground * 0.82f, foot + std::sin(a) * ground * 0.197f, i % 5 == 0 ? 15.0f : 7.0f, bright.withAlpha(0.4f + 0.5f * charge));
    }
    if ((style.layers & SpinStyle::kBeam) != 0 || style.open == SpinStyle::Open::kFloat) {
        beam(draw, x, foot, 130.0f, glow, 0.8f * charge * (1.0f - open));
    }
    if (open > 0.0f) {
        beam(draw, x, y + 40.0f, 60.0f + 190.0f * open, glow, open);
    }
    for (const float at : kBoxBeats) {
        // A wave runs over the ground with every beat.
        const float since = time - at;
        if (since > 0.0f && since < 0.7f) {
            const float r = 120.0f + 900.0f * smooth(since / 0.7f);
            oval(draw, x, foot, r, r * 0.24f, 5.0f, bright.withAlpha(0.8f * (1.0f - since / 0.7f)));
        }
    }
    draw.setLight(true);
    for (int i = 0; i < 44; ++i) {
        // Energy from all sides flies into the box.
        const float own2 = std::fmod(props::chance(i * 3) + time * (0.7f + 0.6f * props::chance(i * 5)), 1.0f);
        const float a = props::chance(i * 7) * kTau + own2 * 1.1f;
        const float r = 760.0f * (1.0f - own2 * own2) + 60.0f;
        const float len = 34.0f + 90.0f * own2;
        const Point2 out{std::cos(a), std::sin(a) * 0.75f};
        const Point2 p{x + dx + out.x * r, y + dy + out.y * r};
        const float w = 1.6f + 2.4f * props::chance(i * 11);
        const Color c = mix(glow, colors::kWhite, props::chance(i * 13)).withAlpha(0.85f * busy * std::min(1.0f, own2 * 4.0f));
        draw.quad({{p.x - out.y * w, p.y + out.x * w}, {p.x + out.y * w, p.y - out.x * w}, {p.x + out.x * len, p.y + out.y * len}, {p.x + out.x * len, p.y + out.y * len}}, {c, c, c.withAlpha(0.0f), c.withAlpha(0.0f)});
    }
    draw.setLight(false);
    const Color warm = mix(colors::kGold, own, 0.2f);
    if ((style.layers & SpinStyle::kRings) != 0) {
        locks(draw, x, y, time, bright, false);
    }
    if ((style.layers & SpinStyle::kDragons) != 0) {
        dragons(draw, x, y, time, warm, mix(own, colors::kWhite, 0.16f), false);
    }
    luckyBox(draw, style.box, x + dx, y + dy, size, own, std::min(1.0f, ajar) + 0.5f * std::max(0.0f, open - 0.6f), time * 1.6f, art);
    if ((style.layers & SpinStyle::kRings) != 0) {
        locks(draw, x, y, time, bright, true);
    }
    if ((style.layers & SpinStyle::kDragons) != 0) {
        dragons(draw, x, y, time, warm, mix(own, colors::kWhite, 0.16f), true);
    }
    if ((strong >= 2 && time > 1.1f) || ((style.layers & SpinStyle::kBolts) != 0 && time > 0.4f)) {
        // Something very good is inside.
        lightning(draw, x + dx, y + dy, time, glow, strong == 3 ? 5 : 3, 700.0f);
    }
    if (open > 0.0f) {
        draw.glow({x - 70.0f, y - 90.0f, 140.0f, 140.0f}, colors::kWhite.withAlpha(open), 130.0f + 420.0f * open, 70.0f);
        rays(draw, x, y - 20.0f, 20.0f, 1300.0f * open, 18, time * 1.4f, colors::kWhite.withAlpha(0.6f * open));
    }
}

void boxAfter(UiRenderer& draw, const SpinStyle& style, Color own, Color light, int strong, float since, float width, float high) {
    const float x = width * 0.5f;
    const float y = high * 0.5f;
    rain(draw, style.layers, own, since + kBoxShowSeconds, width, high, 1.0f);
    beam(draw, x, high + 20.0f, 330.0f, light, 0.55f + 0.10f * std::sin(since * 3.0f));
    for (int w = 0; w < 3; ++w) {
        // Waves of light, one after the other.
        const float t = (since - 0.14f * static_cast<float>(w)) / 0.9f;
        if (t > 0.0f && t < 1.0f) {
            const float r = 1100.0f * (1.0f - (1.0f - t) * (1.0f - t));
            oval(draw, x, y, r + 1.0f, r * 0.8f + 1.0f, 9.0f * (1.0f - t) + 1.0f, mix(light, colors::kWhite, 0.5f).withAlpha(0.8f * (1.0f - t)));
        }
    }
    for (int i = 0; i < 40; ++i) {
        // Pieces of the box fly away and fall.
        const float a = props::chance(i * 3 + 1) * kTau;
        const float fast = 500.0f + 1100.0f * props::chance(i * 5 + 1);
        const float way = (1.0f - std::exp(-since * 1.6f)) / 1.6f * fast;
        const float px = x + std::cos(a) * way;
        const float py = y + std::sin(a) * way * 0.8f + since * since * 260.0f;
        if (py > high + 40.0f) {
            continue;
        }
        const float r = 7.0f + 17.0f * props::chance(i * 7 + 1);
        const float turn = since * (3.0f + 6.0f * props::chance(i * 11 + 1)) + a;
        const float flat = 0.35f + 0.65f * std::fabs(std::cos(since * 5.0f + a));
        const auto at = [&](float angle, float k) { return Point2{px + std::cos(turn + angle) * r * k, py + std::sin(turn + angle) * r * k * flat}; };
        const Color c = i % 3 == 0 ? colors::kGold : i % 3 == 1 ? own : mix(light, colors::kWhite, 0.4f);
        draw.polygon({at(0.0f, 1.2f), at(1.9f, 0.9f), at(3.5f, 1.0f)}, mix(c, colors::kWhite, 0.5f * flat));
    }
    if (strong >= 2) {
        for (int i = 0; i < 36; ++i) {
            // Golden leaves come down as long as the prize is shown.
            const float t = std::fmod(since * (0.13f + 0.08f * props::chance(i * 5)) + props::chance(i * 3), 1.0f);
            const float px = props::chance(i * 7) * width + 40.0f * std::sin(since * 1.4f + static_cast<float>(i));
            const float py = t * (high + 80.0f) - 40.0f;
            const float flat = std::cos(since * 3.0f + static_cast<float>(i) * 1.7f);
            const float r = 8.0f + 6.0f * props::chance(i * 11);
            draw.polygon({{px - r, py}, {px, py - r * 0.6f * flat - 1.0f}, {px + r, py}, {px, py + r * 0.6f * flat + 1.0f}}, mix(strong == 3 ? colors::kGoldLight : light, colors::kWhite, 0.3f + 0.3f * flat).withAlpha(0.85f * std::min(1.0f, since)));
        }
    }
    if (strong == 3 && since < 1.6f) {
        lightning(draw, x, y, since + 10.0f, light, 4, 800.0f);
    }
}

}  // namespace totoyo
