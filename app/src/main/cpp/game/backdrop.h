#pragma once

#include <GLES3/gl3.h>

#include <functional>
#include <string>
#include <vector>

#include "render/ui_renderer.h"

namespace totoyo {

// A painted picture that fills the screen behind loading screens and the title. It is there at once,
// because nothing has to be built for it.
class Backdrop {
public:
    using Load = std::function<std::vector<uint8_t>(const std::string& name)>;

    // Takes the first of these PNG files that can be read. Does nothing if it is shown already.
    void show(const std::vector<std::string>& names, const Load& load);
    void destroy();
    // Which part stays on screens of another shape: 0 left or top, 1 right or bottom.
    void setFocus(float x, float y) { focusX_ = x; focusY_ = y; }
    bool ready() const { return texture_ != 0; }
    GLuint texture() const { return texture_; }
    float shape() const { return shape_; }  // width by height

    // Covers the whole width and height. The camera moves in very slowly.
    void draw(UiRenderer& ui, float width, float height, float seconds) const;
    // Fills a small rectangle, for cards.
    void drawIn(UiRenderer& ui, Rect rect, float opacity = 1.0f) const;

private:
    void part(UiRenderer& ui, Rect rect, float zoom, float x, float y, float opacity) const;

    GLuint texture_ = 0;
    float shape_ = 2.0f;  // width by height
    std::string name_;
    float focusX_ = 0.5f;
    float focusY_ = 0.5f;
};

}  // namespace totoyo
