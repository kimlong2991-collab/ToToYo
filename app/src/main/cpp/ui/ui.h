#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

#include "render/ui_renderer.h"

namespace totoyo {

struct PointerEvent {
    enum class Type { kDown, kMove, kUp, kCancel };
    Type type = Type::kDown;
    int id = 0;
    Point2 pixels;
};

struct ScreenSize {
    int width = 0;
    int height = 0;
    // Parts at the left and right that a camera hole or rounded corner covers, in pixels.
    int cutLeft = 0;
    int cutRight = 0;
};

namespace colors {
constexpr Color kNavy{9, 16, 44, 225};
constexpr Color kNavyLight{26, 40, 88, 225};
constexpr Color kLine{94, 200, 255, 190};
constexpr Color kGold = rgb(0xFFC61A);
constexpr Color kGoldLight = rgb(0xFFE36B);
constexpr Color kRed = rgb(0xE5202B);
constexpr Color kInk = rgb(0x141A33);
constexpr Color kWhite = rgb(0xFFFFFF);
constexpr Color kSoft = rgb(0xB9C8EE);
constexpr Color kGreen = rgb(0x4FE08A);
}  // namespace colors

// Buttons and other controls that are drawn and checked in one call, every frame.
// A button is named by a text that must be unique on the screen.
class Ui {
public:
    explicit Ui(UiRenderer& renderer, const Font& font) : draw_(renderer), font_(font) {}

    void begin(const ScreenSize& screen, const std::vector<PointerEvent>& events, float stepSeconds);
    void end();

    float width() const { return width_; }
    float height() const { return height_; }
    float unitsPerPixel() const { return unitsPerPixel_; }
    float left() const { return left_; }    // first free place right of a camera hole
    float right() const { return right_; }

    // While off, controls are still drawn but do not react.
    void setEnabled(bool enabled) { enabled_ = enabled; }

    struct Touch {
        bool held = false;
        bool clicked = false;
    };
    Touch touch(std::string_view name, Rect rect);
    // How many controls were used in this frame. Large areas behind them do not count.
    int clicks() const { return clicks_; }
    // The finger that uses the menus, and how far it moved since the last frame.
    Point2 finger() const { return finger_; }
    Point2 fingerMove() const { return fingerMove_; }
    bool pressed() const { return pointer_ >= 0; }
    // The whole way of the finger since it went down.
    float fingerWay() const { return fingerWay_; }
    // A bar to drag. Returns the new value from 0 to 1.
    float slider(std::string_view name, Rect rect, float value);
    // Sideways finger movement that started on no button, in units.
    float freeDrag() const { return freeDrag_; }

    void label(std::string_view text, float x, float y, float size, Color color = colors::kWhite,
               Align align = Align::kLeft, Face face = Face::kBody);
    void title(std::string_view text, float x, float y, float size, Color color,
               Align align = Align::kCenter);
    void glass(Rect rect, float slant = 0.0f, Color border = colors::kLine);

    bool goldButton(std::string_view name, std::string_view text, Rect rect, Icon icon,
                    float textSize);
    bool button(std::string_view name, std::string_view text, Rect rect, Color border,
                float textSize = 28.0f);
    bool menuButton(std::string_view name, std::string_view text, Icon icon, Rect rect,
                    bool selected, bool dot = false);
    bool roundButton(std::string_view name, std::string_view text, Icon icon, float x, float y,
                     float radius);
    bool iconButton(std::string_view name, Icon icon, Rect rect, bool dot = false);
    void progressBar(Rect rect, float amount);
    // Row of choices. Returns the new choice.
    int choices(std::string_view name, const std::vector<std::string_view>& texts, int chosen,
                Rect rect);

    UiRenderer& draw() { return draw_; }
    const Font& font() const { return font_; }

private:
    UiRenderer& draw_;
    const Font& font_;
    std::vector<PointerEvent> events_;
    float unitsPerPixel_ = 1.0f;
    float width_ = 1600.0f;
    float height_ = 900.0f;
    float left_ = 0.0f;
    float right_ = 1600.0f;
    float seconds_ = 0.0f;
    float freeDrag_ = 0.0f;
    float lastDragX_ = 0.0f;
    int clicks_ = 0;
    Point2 finger_;
    Point2 fingerMove_;
    float fingerWay_ = 0.0f;
    int pointer_ = -1;
    std::size_t active_ = 0;
    bool enabled_ = true;
    bool claimed_ = false;
    bool dragging_ = false;
};

}  // namespace totoyo
