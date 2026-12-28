#include "ui/ui.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>

namespace totoyo {
namespace {

// Everything is laid out for this size. The unit grows with the screen.
constexpr float kDesignHeight = 900.0f;
constexpr float kLeastWidth = 1560.0f;

}  // namespace

void Ui::begin(const ScreenSize& screen, const std::vector<PointerEvent>& events,
               float stepSeconds) {
    clicks_ = 0;
    fingerMove_ = {};
    unitsPerPixel_ = std::max(kDesignHeight / static_cast<float>(screen.height),
                              kLeastWidth / static_cast<float>(screen.width));
    width_ = static_cast<float>(screen.width) * unitsPerPixel_;
    height_ = static_cast<float>(screen.height) * unitsPerPixel_;
    left_ = std::max(static_cast<float>(screen.cutLeft) * unitsPerPixel_, 24.0f);
    right_ = width_ - std::max(static_cast<float>(screen.cutRight) * unitsPerPixel_, 24.0f);
    seconds_ += stepSeconds;
    freeDrag_ = 0.0f;
    claimed_ = false;
    enabled_ = true;

    // Menus follow one finger. Others are ignored until it is lifted.
    events_.clear();
    for (PointerEvent event : events) {
        if (event.type == PointerEvent::Type::kDown && pointer_ < 0) {
            pointer_ = event.id;
            fingerWay_ = 0.0f;
        }
        if (event.id != pointer_ && event.type != PointerEvent::Type::kCancel) {
            continue;
        }
        event.pixels = {event.pixels.x * unitsPerPixel_, event.pixels.y * unitsPerPixel_};
        events_.push_back(event);
        if (event.type == PointerEvent::Type::kMove) {
            fingerMove_.x += event.pixels.x - finger_.x;
            fingerMove_.y += event.pixels.y - finger_.y;
            fingerWay_ += std::fabs(event.pixels.x - finger_.x) + std::fabs(event.pixels.y - finger_.y);
        }
        if (event.type != PointerEvent::Type::kCancel) {
            finger_ = event.pixels;
        }
        if (event.type == PointerEvent::Type::kUp || event.type == PointerEvent::Type::kCancel) {
            pointer_ = -1;
        }
    }
    draw_.begin(screen.width, screen.height, unitsPerPixel_);
}

void Ui::end() {
    for (const PointerEvent& event : events_) {
        switch (event.type) {
            case PointerEvent::Type::kDown:
                dragging_ = !claimed_;
                lastDragX_ = event.pixels.x;
                break;
            case PointerEvent::Type::kMove:
                if (dragging_) {
                    freeDrag_ += event.pixels.x - lastDragX_;
                    lastDragX_ = event.pixels.x;
                }
                break;
            case PointerEvent::Type::kUp:
            case PointerEvent::Type::kCancel:
                dragging_ = false;
                active_ = 0;
                break;
        }
    }
    draw_.end();
}

Ui::Touch Ui::touch(std::string_view name, Rect rect) {
    Touch result;
    if (!enabled_) {
        return result;
    }
    const std::size_t id = std::hash<std::string_view>{}(name) | 1u;
    for (const PointerEvent& event : events_) {
        if (event.type == PointerEvent::Type::kDown && !claimed_ && rect.contains(event.pixels)) {
            active_ = id;
            claimed_ = true;
        } else if (event.type == PointerEvent::Type::kUp && active_ == id) {
            // A finger may slip a little off the button.
            result.clicked = rect.grown(24.0f).contains(event.pixels);
            clicks_ += result.clicked && rect.w < width_ * 0.4f && rect.h < 300.0f ? 1 : 0;
        }
    }
    result.held = active_ == id;
    return result;
}

void Ui::label(std::string_view text, float x, float y, float size, Color color, Align align,
               Face face) {
    TextStyle style;
    style.face = face;
    style.size = size;
    style.color = color;
    style.align = align;
    draw_.text(text, x, y, style);
}

void Ui::title(std::string_view text, float x, float y, float size, Color color, Align align) {
    TextStyle style;
    style.face = Face::kTitle;
    style.size = size;
    style.color = color;
    style.align = align;
    style.outline = colors::kInk;
    style.outlineWidth = size * 0.085f;
    draw_.text(text, x, y, style);
}

void Ui::glass(Rect rect, float slant, Color border) {
    PanelStyle style;
    style.top = colors::kNavyLight;
    style.bottom = colors::kNavy;
    style.border = border;
    style.borderWidth = 2.5f;
    style.radius = 8.0f;
    style.slant = slant;
    draw_.panel(rect, style);
}

bool Ui::goldButton(std::string_view name, std::string_view text, Rect rect, Icon icon,
                    float textSize) {
    const Touch t = touch(name, rect);
    const float slant = rect.h * 0.28f;
    const float pulse = 0.5f + 0.5f * std::sin(seconds_ * 3.0f);
    if (t.held) {
        rect = rect.grown(-5.0f);
    }
    draw_.glow(rect, colors::kGold.withAlpha(0.35f + 0.25f * pulse), 34.0f, 6.0f, slant);
    PanelStyle style;
    style.top = t.held ? colors::kGold : colors::kGoldLight;
    style.bottom = rgb(0xFFAE00);
    style.border = rgb(0xFFF6C8);
    style.borderWidth = 4.0f;
    style.radius = 5.0f;
    style.slant = slant;
    draw_.panel(rect, style);
    const float textWidth = font_.measure(Face::kTitle, textSize, text);
    const float iconSize = textSize * 0.72f;
    const float start = rect.centerX() - (textWidth + iconSize * 1.25f) * 0.5f;
    draw_.icon(icon, start + iconSize * 0.5f, rect.centerY(), iconSize, colors::kInk);
    label(text, start + iconSize * 1.25f, rect.centerY(), textSize, colors::kInk, Align::kLeft,
          Face::kTitle);
    return t.clicked;
}

bool Ui::button(std::string_view name, std::string_view text, Rect rect, Color border,
                float textSize) {
    const Touch t = touch(name, rect);
    PanelStyle style;
    style.top = mix(colors::kNavyLight, border, t.held ? 0.55f : 0.22f);
    style.bottom = mix(colors::kNavy, border, t.held ? 0.40f : 0.10f);
    style.border = border;
    style.borderWidth = 3.0f;
    style.radius = 6.0f;
    style.slant = rect.h * 0.22f;
    draw_.panel(rect, style);
    label(text, rect.centerX(), rect.centerY(), textSize, colors::kWhite, Align::kCenter,
          Face::kTitle);
    return t.clicked;
}

bool Ui::menuButton(std::string_view name, std::string_view text, Icon icon, Rect rect,
                    bool selected, bool dot) {
    const Touch t = touch(name, rect);
    const Color accent = selected ? colors::kLine.withAlpha(1.0f) : colors::kSoft.withAlpha(0.35f);
    if (selected) {
        draw_.glow(rect, colors::kLine.withAlpha(0.45f), 18.0f, 8.0f, 14.0f);
    }
    PanelStyle style;
    style.top = t.held || selected ? Color{34, 78, 150, 235} : colors::kNavyLight;
    style.bottom = t.held || selected ? Color{16, 38, 92, 235} : colors::kNavy;
    style.border = accent;
    style.borderWidth = selected ? 3.0f : 2.0f;
    style.radius = 8.0f;
    style.slant = 14.0f;
    draw_.panel(rect, style);
    draw_.icon(icon, rect.x + 46.0f, rect.centerY(), 40.0f,
               selected ? rgb(0x9BE4FF) : colors::kWhite);
    const float width = font_.measure(Face::kTitle, 28.0f, text);
    label(text, rect.x + 80.0f, rect.centerY(), 28.0f * std::min(1.0f, (rect.w - 96.0f) / width), colors::kWhite,
          Align::kLeft, Face::kTitle);
    if (dot) {
        draw_.panel({rect.right() - 14.0f, rect.y - 8.0f, 22.0f, 22.0f},
                    {colors::kRed, colors::kRed, colors::kWhite, 2.5f, 11.0f, 0.0f});
    }
    return t.clicked;
}

bool Ui::roundButton(std::string_view name, std::string_view text, Icon icon, float x, float y,
                     float radius) {
    const Rect rect{x - radius, y - radius, radius * 2.0f, radius * 2.0f};
    const Touch t = touch(name, rect);
    draw_.glow(rect, colors::kLine.withAlpha(t.held ? 0.7f : 0.35f), 20.0f, radius);
    PanelStyle style;
    style.top = t.held ? Color{34, 78, 150, 240} : colors::kNavyLight;
    style.bottom = colors::kNavy;
    style.border = colors::kLine;
    style.borderWidth = 4.0f;
    style.radius = radius;
    draw_.panel(rect, style);
    draw_.icon(icon, x, y - radius * 0.20f, radius * 0.78f, colors::kWhite);
    label(text, x, y + radius * 0.52f, radius * 0.30f, colors::kWhite, Align::kCenter);
    return t.clicked;
}

bool Ui::iconButton(std::string_view name, Icon icon, Rect rect, bool dot) {
    const Touch t = touch(name, rect);
    glass(rect, 0.0f, t.held ? colors::kLine.withAlpha(1.0f) : colors::kSoft.withAlpha(0.35f));
    draw_.icon(icon, rect.centerX(), rect.centerY(), rect.h * 0.60f,
               t.held ? rgb(0x9BE4FF) : colors::kWhite);
    if (dot) {
        draw_.panel({rect.right() - 14.0f, rect.y - 6.0f, 20.0f, 20.0f},
                    {colors::kRed, colors::kRed, colors::kWhite, 2.0f, 10.0f, 0.0f});
    }
    return t.clicked;
}

void Ui::progressBar(Rect rect, float amount) {
    const float slant = rect.h * 0.45f;
    draw_.panel(rect, {colors::kNavy, colors::kNavy, colors::kWhite, 3.0f, 3.0f, slant});
    const float full = rect.w - 12.0f;
    const Rect fill{rect.x + 6.0f, rect.y + 6.0f, full * std::clamp(amount, 0.0f, 1.0f),
                    rect.h - 12.0f};
    if (fill.w > 4.0f) {
        const float inner = slant * fill.h / rect.h;
        draw_.glow(fill, colors::kGold.withAlpha(0.45f), 14.0f, 2.0f, inner);
        draw_.panel(fill, {colors::kGoldLight, rgb(0xFFAE00), {}, 0.0f, 2.0f, inner});
    }
}

float Ui::slider(std::string_view name, Rect rect, float value) {
    const float radius = rect.h * 0.5f;
    if (touch(name, rect.grown(10.0f)).held) {
        value = std::clamp((finger_.x - rect.x - radius) / (rect.w - radius * 2.0f), 0.0f, 1.0f);
    }
    const Rect line{rect.x + radius, rect.centerY() - 6.0f, rect.w - radius * 2.0f, 12.0f};
    draw_.panel(line, {colors::kNavy, colors::kNavy, colors::kSoft.withAlpha(0.5f), 2.0f, 6.0f, 0.0f});
    draw_.panel({line.x, line.y, line.w * value, line.h}, {colors::kGoldLight, rgb(0xFFAE00), {}, 0.0f, 6.0f, 0.0f});
    const float x = line.x + line.w * value;
    draw_.panel({x - radius, rect.y, rect.h, rect.h}, {colors::kWhite, rgb(0xD8E2FF), colors::kInk, 2.0f, radius, 0.0f});
    return value;
}

int Ui::choices(std::string_view name, const std::vector<std::string_view>& texts, int chosen,
                Rect rect) {
    glass(rect, 0.0f, colors::kSoft.withAlpha(0.35f));
    const float each = rect.w / static_cast<float>(texts.size());
    int result = chosen;
    for (std::size_t i = 0; i < texts.size(); ++i) {
        const Rect part{rect.x + each * static_cast<float>(i), rect.y, each, rect.h};
        const bool on = static_cast<int>(i) == chosen;
        if (on) {
            draw_.panel(part.grown(-5.0f),
                        {colors::kGoldLight, rgb(0xFFAE00), {}, 0.0f, 6.0f, 0.0f});
        }
        // Long texts get smaller instead of leaving their place.
        const float size = rect.h * 0.42f;
        const float width = font_.measure(Face::kBody, size, texts[i]);
        label(texts[i], part.centerX(), part.centerY(), size * std::min(1.0f, (each - 22.0f) / width),
              on ? colors::kInk : colors::kWhite, Align::kCenter);
        if (touch(std::string(name) + "/" + std::string(texts[i]), part).clicked) {
            result = static_cast<int>(i);
        }
    }
    return result;
}

}  // namespace totoyo
