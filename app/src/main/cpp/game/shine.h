#pragma once

#include <algorithm>
#include <cmath>

#include "render/ui_renderer.h"
#include "scenes/props.h"
#include "ui/ui.h"

// Lights that several screens draw.
namespace totoyo::shine {

constexpr float kTau = 6.2831853f;

inline float smooth(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// A star with four long points.
inline void sparkle(UiRenderer& draw, float x, float y, float size, Color color) {
    draw.polygon({{x, y - size}, {x + size * 0.13f, y}, {x, y + size}, {x - size * 0.13f, y}}, color);
    draw.polygon({{x - size, y}, {x, y - size * 0.13f}, {x + size, y}, {x, y + size * 0.13f}}, color);
}

inline void rays(UiRenderer& draw, float x, float y, float inner, float outer, int count, float turn, Color color) {
    draw.setLight(true);
    for (int i = 0; i < count; ++i) {
        const float a = turn + static_cast<float>(i) / static_cast<float>(count) * kTau;
        const float half = 0.42f / static_cast<float>(count) * kTau * (i % 2 == 0 ? 1.0f : 0.55f);
        const auto at = [&](float angle, float r) { return Point2{x + std::cos(angle) * r, y + std::sin(angle) * r}; };
        // Strong in the middle, gone at the end and at the sides.
        const Color none = color.withAlpha(0.0f);
        const Color weak = color.withAlpha(static_cast<float>(color.a) / 255.0f * 0.35f);
        const float between = inner + (outer - inner) * 0.55f;
        draw.quad({at(a, inner), at(a - half * 0.6f, between), at(a, between), at(a, inner)}, {color, none, weak, color});
        draw.quad({at(a, inner), at(a + half * 0.6f, between), at(a, between), at(a, inner)}, {color, none, weak, color});
        draw.quad({at(a - half * 0.6f, between), at(a - half, outer), at(a, outer), at(a, between)}, {none, none, none, weak});
        draw.quad({at(a + half * 0.6f, between), at(a + half, outer), at(a, outer), at(a, between)}, {none, none, none, weak});
    }
    draw.setLight(false);
}

inline void ring(UiRenderer& draw, float x, float y, float r, float width, Color c) {
    draw.panel({x - r, y - r, r * 2.0f, r * 2.0f}, {c.withAlpha(0.0f), c.withAlpha(0.0f), c, width, r, 0.0f});
}

// Rings of light with marks on them, like a seal of a sword master.
inline void seal(UiRenderer& draw, float x, float y, float radius, float turn, Color color) {
    ring(draw, x, y, radius, 3.0f, color);
    ring(draw, x, y, radius * 0.92f, 1.5f, color);
    ring(draw, x, y, radius * 0.66f, 2.5f, color);
    for (int k = 0; k < 2; ++k) {
        // Two squares make a star with eight corners.
        for (int i = 0; i < 4; ++i) {
            const float a = -turn * 0.7f + static_cast<float>(k) * kTau / 8.0f + static_cast<float>(i) * kTau / 4.0f;
            const float b = a + kTau / 4.0f;
            const Point2 p{x + std::cos(a) * radius * 0.92f, y + std::sin(a) * radius * 0.92f};
            const Point2 q{x + std::cos(b) * radius * 0.92f, y + std::sin(b) * radius * 0.92f};
            const float nx = std::cos((a + b) * 0.5f) * 1.6f;
            const float ny = std::sin((a + b) * 0.5f) * 1.6f;
            draw.polygon({{p.x - nx, p.y - ny}, {p.x + nx, p.y + ny}, {q.x + nx, q.y + ny}, {q.x - nx, q.y - ny}}, color.withAlpha(0.55f));
        }
    }
    for (int i = 0; i < 24; ++i) {
        const float a = turn + static_cast<float>(i) / 24.0f * kTau;
        const float r = radius * 0.79f;
        sparkle(draw, x + std::cos(a) * r, y + std::sin(a) * r, i % 3 == 0 ? 9.0f : 4.0f, color);
    }
}

// The diamond of the game: a cut stone with light and dark sides.
inline void gem(UiRenderer& draw, float x, float y, float size, float opacity = 1.0f) {
    const float s = size * 0.5f;
    const auto at = [&](float px, float py) { return Point2{x + px * s, y + py * s}; };
    const auto c = [opacity](uint32_t hex) { return rgb(hex).withAlpha(opacity); };
    draw.polygon({at(-0.62f, -0.82f), at(0.62f, -0.82f), at(1.0f, -0.22f), at(0.0f, 1.0f), at(-1.0f, -0.22f)}, c(0x1A62D8));
    draw.polygon({at(-0.55f, -0.72f), at(-0.20f, -0.72f), at(-0.42f, -0.22f), at(-0.88f, -0.22f)}, c(0xA8ECFF));
    draw.polygon({at(-0.20f, -0.72f), at(0.20f, -0.72f), at(0.42f, -0.22f), at(-0.42f, -0.22f)}, c(0xE8FBFF));
    draw.polygon({at(0.20f, -0.72f), at(0.55f, -0.72f), at(0.88f, -0.22f), at(0.42f, -0.22f)}, c(0x7AD4FF));
    draw.polygon({at(-0.86f, -0.14f), at(-0.42f, -0.14f), at(-0.04f, 0.84f)}, c(0x58BCFF));
    draw.polygon({at(-0.38f, -0.14f), at(0.38f, -0.14f), at(0.0f, 0.88f)}, c(0x9CE4FF));
    draw.polygon({at(0.42f, -0.14f), at(0.86f, -0.14f), at(0.04f, 0.84f)}, c(0x2E8CF4));
}

}  // namespace totoyo::shine
