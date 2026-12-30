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

// A bar full of moving light. amount: 0 to 1.
inline void energyBar(UiRenderer& draw, Rect bar, float amount, float seconds, bool moving, Color first, Color last) {
    const float radius = bar.h * 0.5f;
    draw.panel(bar.grown(4.0f), {Color{8, 14, 44, 255}, Color{16, 26, 70, 255}, mix(first, last, 0.5f).withAlpha(0.7f), 2.5f, radius + 4.0f, 0.0f});
    // Marks at every tenth.
    for (int i = 1; i < 10; ++i) {
        draw.panel({bar.x + bar.w * static_cast<float>(i) / 10.0f - 1.0f, bar.y + bar.h * 0.3f, 2.0f, bar.h * 0.4f}, {Color{120, 150, 220, 90}, Color{120, 150, 220, 90}});
    }
    amount = std::clamp(amount, 0.0f, 1.0f);
    if (amount <= 0.0f) {
        return;
    }
    const float wide = std::max(bar.h, bar.w * amount);
    const Rect full{bar.x, bar.y, wide, bar.h};
    draw.glow(full, last.withAlpha(0.40f + 0.12f * std::sin(seconds * 4.0f)), 22.0f, radius);
    // Round ends, with one run of color between them.
    draw.panel({bar.x, bar.y, bar.h, bar.h}, {first, first, {}, 0.0f, radius, 0.0f});
    const Color end = mix(first, last, std::min(1.0f, 0.25f + amount));
    draw.panel({full.right() - bar.h, bar.y, bar.h, bar.h}, {end, end, {}, 0.0f, radius, 0.0f});
    const float a = bar.x + radius;
    const float b = full.right() - radius;
    if (b > a) {
        draw.quad({{a, bar.y}, {b, bar.y}, {b, bar.bottom()}, {a, bar.bottom()}}, {first, end, end, first});
        draw.setLight(true);
        const auto stripe = [&](float x, float width, float lean, Color c) {
            const auto in = [&](float v) { return std::clamp(v, a, b); };
            const Color none = c.withAlpha(0.0f);
            draw.quad({{in(x), bar.y}, {in(x + width), bar.y}, {in(x + width - lean), bar.bottom()}, {in(x - lean), bar.bottom()}}, {none, c, c, none});
        };
        if (moving) {
            // Slanted stripes that flow to the end, and a bright light over them.
            constexpr float kStep = 54.0f;
            const float shift = std::fmod(seconds * 90.0f, kStep);
            for (float x = a - kStep + shift; x < b + 20.0f; x += kStep) {
                stripe(x, 26.0f, 16.0f, Color{255, 255, 255, 46});
            }
        }
        const float sweep = std::fmod(seconds * (moving ? 0.55f : 0.28f), 1.4f);
        stripe(a + (b - a + 180.0f) * sweep - 160.0f, 150.0f, 20.0f, Color{255, 255, 255, 120});
        draw.setLight(false);
        draw.quad({{a, bar.y + 4.0f}, {b, bar.y + 4.0f}, {b, bar.y + bar.h * 0.45f}, {a, bar.y + bar.h * 0.45f}}, {Color{255, 255, 255, 110}, Color{255, 255, 255, 110}, Color{255, 255, 255, 12}, Color{255, 255, 255, 12}});
    }
    if (moving && amount < 0.999f) {
        const float x = full.right() - radius;
        const float y = bar.centerY();
        draw.setLight(true);
        sparkle(draw, x, y, bar.h * (0.85f + 0.15f * std::sin(seconds * 11.0f)), Color{255, 255, 255, 220});
        // Sparks that fly off its head.
        for (int i = 0; i < 9; ++i) {
            const float own = static_cast<float>(i) * 0.618034f - std::floor(static_cast<float>(i) * 0.618034f);
            const float life = seconds * (0.9f + own) + own * 5.0f - std::floor(seconds * (0.9f + own) + own * 5.0f);
            const float up = (static_cast<float>(i % 5) - 2.0f) * 15.0f;
            sparkle(draw, x - life * (40.0f + 50.0f * own), y + up * life - 18.0f * life * (1.0f - life), 9.0f * (1.0f - life) + 1.0f, last.withAlpha(1.0f - life));
        }
        draw.setLight(false);
    }
}

// The money of the game.
inline void gem(UiRenderer& draw, float x, float y, float size, float opacity = 1.0f) { draw.art(Art::kDiamond, x, y, size * 1.16f, opacity); }
inline void coin(UiRenderer& draw, float x, float y, float size, float opacity = 1.0f) { draw.art(Art::kCoin, x, y, size * 1.06f, opacity); }

}  // namespace totoyo::shine
