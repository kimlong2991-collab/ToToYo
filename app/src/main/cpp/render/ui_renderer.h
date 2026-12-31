#pragma once

#include <GLES3/gl3.h>

#include <string_view>
#include <vector>

#include "core/color.h"
#include "render/font.h"
#include "render/mesh.h"
#include "render/shader_program.h"

namespace totoyo {

struct Rect {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;

    bool contains(Point2 p) const { return p.x >= x && p.x < x + w && p.y >= y && p.y < y + h; }
    Rect grown(float by) const { return {x - by, y - by, w + 2.0f * by, h + 2.0f * by}; }
    float right() const { return x + w; }
    float bottom() const { return y + h; }
    float centerX() const { return x + w * 0.5f; }
    float centerY() const { return y + h * 0.5f; }
};

struct PanelStyle {
    Color top;
    Color bottom;
    Color border{255, 255, 255, 0};
    float borderWidth = 0.0f;
    float radius = 0.0f;
    float slant = 0.0f;  // how far the top edge leans to the right
};

// Painted signs, all on one sheet (see tools/build_icons.py).
enum class Art { kCoin, kDiamond, kKnockout, kHeadshot, kShop, kLucky, kEvents, kGift, kArmory, kFriends, kWardrobe, kShip };

enum class Align { kLeft, kCenter, kRight };

struct TextStyle {
    Face face = Face::kBody;
    float size = 28.0f;
    Color color;
    Align align = Align::kLeft;
    Color outline{0, 0, 0, 0};
    float outlineWidth = 0.0f;  // up to about a tenth of the size
};

// Draws panels, text and icons. Units are design units: the screen is 900 of them high
// (or more on squarer screens), with y going down.
class UiRenderer {
public:
    bool create(const Font& font);
    void destroy();

    void begin(int screenWidth, int screenHeight, float unitsPerPixel);
    void end();

    float pixelsPerUnit() const { return pixelsPerUnit_; }
    void panel(Rect rect, const PanelStyle& style);
    // Soft light or shadow around a panel.
    void glow(Rect rect, Color color, float size, float radius = 0.0f, float slant = 0.0f);
    void polygon(const std::vector<Point2>& convexCorners, Color color);
    // Four corners with their own colors, which run into each other.
    void quad(const Point2 (&corners)[4], const Color (&colors)[4]);
    // While on, everything adds light to what is behind it instead of covering it.
    void setLight(bool light) { light_ = light; }
    // y is the middle of the capital letters.
    void text(std::string_view text, float x, float y, const TextStyle& style);
    void icon(Icon icon, float centerX, float centerY, float size, Color color);
    // The sheet stays bound all the time, so these cost no more than letters.
    void setArt(GLuint texture) { art_ = texture; }
    void art(Art art, float centerX, float centerY, float size, float opacity = 1.0f);
    // Texture for the next pictures. Changing it often in one frame costs time.
    void setPicture(GLuint texture);
    // u and v go from 0 to 1. A see-through color makes the picture see-through too.
    void picture(Rect rect, float u0, float v0, float u1, float v1, Color color = {});
    // The same with four free corners, for pictures that bend and turn.
    void picture(const Point2 (&corners)[4], const Point2 (&uvs)[4], Color color = {});
    // Until unclip nothing is drawn outside of the rect.
    void clip(Rect rect);
    void unclip();
    // Round cut-out around a place in the picture.
    // turned: for pictures that were drawn by OpenGL, which start at the bottom.
    void pictureCircle(float centerX, float centerY, float radius, float u, float v, float reach, bool turned = false);

private:
    struct Vertex {
        float x, y;
        float u, v;
        Color color;
        float halfWidth, halfHeight, radius, border;
        float soft, mode;
    };

    void shape(Rect rect, float radius, float border, float soft, float slant, Color top,
               Color bottom);
    void glyph(const Glyph& glyph, float x, float y, float size, Color color, float grow);
    void add(const Vertex (&corners)[4]);
    void flush();

    const Font* font_ = nullptr;
    ShaderProgram program_;
    GLuint vertexArray_ = 0;
    GLuint vertexBuffer_ = 0;
    GLuint indexBuffer_ = 0;
    GLuint atlas_ = 0;
    GLuint picture_ = 0;
    GLuint art_ = 0;
    bool light_ = false;
    std::vector<Vertex> vertices_;
    float pixelsPerUnit_ = 1.0f;
    float width_ = 1.0f;
    float height_ = 1.0f;
};

}  // namespace totoyo
