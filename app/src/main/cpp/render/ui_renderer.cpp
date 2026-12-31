#include "render/ui_renderer.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace totoyo {
namespace {

constexpr std::size_t kMostQuads = 4096;
constexpr float kShapeMode = 0.0f;
constexpr float kTextMode = 1.0f;
constexpr float kPictureMode = 2.0f;
constexpr float kArtMode = 3.0f;

constexpr char kVertexShader[] = R"(#version 300 es
layout(location = 0) in vec2 aPosition;
layout(location = 1) in vec2 aPlace;
layout(location = 2) in vec4 aColor;
layout(location = 3) in vec4 aShape;
layout(location = 4) in vec2 aMode;
uniform vec2 uScreen;
out vec2 vPlace;
out vec4 vColor;
flat out vec4 vShape;
flat out vec2 vMode;
void main() {
    vPlace = aPlace;
    vColor = aColor;
    vShape = aShape;
    vMode = aMode;
    gl_Position = vec4(aPosition.x / uScreen.x * 2.0 - 1.0, 1.0 - aPosition.y / uScreen.y * 2.0,
                       0.0, 1.0);
}
)";

// Shapes: aPlace is the distance from the middle in pixels, so edges stay smooth at any size.
// Text: aPlace is the place in the atlas and vShape.x moves the edge outwards.
constexpr char kFragmentShader[] = R"(#version 300 es
precision highp float;
in vec2 vPlace;
in vec4 vColor;
flat in vec4 vShape;
flat in vec2 vMode;
uniform sampler2D uAtlas;
uniform sampler2D uPicture;
uniform sampler2D uArt;
out vec4 fragColor;
void main() {
    // 4 is added to the mode for things that only give light.
    float light = step(3.5, vMode.y);
    float mode = vMode.y - 4.0 * light;
    if (mode > 1.5) {
        vec4 c = (mode > 2.5 ? texture(uArt, vPlace) : texture(uPicture, vPlace)) * vColor;
        fragColor = vec4(c.rgb * c.a, c.a * (1.0 - light));
        return;
    }
    float alpha;
    if (mode > 0.5) {
        float d = texture(uAtlas, vPlace).r - 0.5 + vShape.x;
        alpha = clamp(d / max(fwidth(d), 0.0001) + 0.5, 0.0, 1.0);
    } else {
        vec2 q = abs(vPlace) - vShape.xy + vShape.z;
        float d = min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - vShape.z;
        if (vMode.x > 0.0) {
            float t = clamp(1.0 - max(d, 0.0) / vMode.x, 0.0, 1.0);
            alpha = t * t;
        } else {
            alpha = clamp(0.5 - d, 0.0, 1.0);
            if (vShape.w > 0.0) {
                alpha *= clamp(d + vShape.w + 0.5, 0.0, 1.0);
            }
        }
    }
    alpha *= vColor.a;
    fragColor = vec4(vColor.rgb * alpha, alpha * (1.0 - light));
}
)";

}  // namespace

bool UiRenderer::create(const Font& font) {
    font_ = &font;
    if (!program_.create(kVertexShader, kFragmentShader)) {
        return false;
    }
    std::vector<uint16_t> indices;
    for (std::size_t i = 0; i < kMostQuads; ++i) {
        const auto first = static_cast<uint16_t>(i * 4);
        for (const int corner : {0, 1, 2, 0, 2, 3}) {
            indices.push_back(static_cast<uint16_t>(first + corner));
        }
    }
    glGenVertexArrays(1, &vertexArray_);
    glGenBuffers(1, &vertexBuffer_);
    glGenBuffers(1, &indexBuffer_);
    glBindVertexArray(vertexArray_);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBuffer_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(indices.size() * 2),
                 indices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer_);
    const auto attribute = [](GLuint index, GLint count, GLenum type, GLboolean normalized,
                              std::size_t offset) {
        glEnableVertexAttribArray(index);
        glVertexAttribPointer(index, count, type, normalized, sizeof(Vertex),
                              reinterpret_cast<const void*>(offset));
    };
    attribute(0, 2, GL_FLOAT, GL_FALSE, offsetof(Vertex, x));
    attribute(1, 2, GL_FLOAT, GL_FALSE, offsetof(Vertex, u));
    attribute(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, offsetof(Vertex, color));
    attribute(3, 4, GL_FLOAT, GL_FALSE, offsetof(Vertex, halfWidth));
    attribute(4, 2, GL_FLOAT, GL_FALSE, offsetof(Vertex, soft));
    glBindVertexArray(0);

    glGenTextures(1, &atlas_);
    glBindTexture(GL_TEXTURE_2D, atlas_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, font.atlasSize(), font.atlasSize(), 0, GL_RED,
                 GL_UNSIGNED_BYTE, font.atlas().data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return true;
}

void UiRenderer::destroy() {
    glDeleteTextures(1, &atlas_);
    glDeleteBuffers(1, &vertexBuffer_);
    glDeleteBuffers(1, &indexBuffer_);
    glDeleteVertexArrays(1, &vertexArray_);
    atlas_ = vertexBuffer_ = indexBuffer_ = vertexArray_ = 0;
    program_.destroy();
}

void UiRenderer::begin(int screenWidth, int screenHeight, float unitsPerPixel) {
    width_ = static_cast<float>(screenWidth);
    height_ = static_cast<float>(screenHeight);
    pixelsPerUnit_ = 1.0f / unitsPerPixel;
    vertices_.clear();
    light_ = false;
}

void UiRenderer::setPicture(GLuint texture) {
    if (texture != picture_) {
        flush();
        picture_ = texture;
    }
}

void UiRenderer::end() {
    flush();
}

void UiRenderer::clip(Rect rect) {
    flush();
    glEnable(GL_SCISSOR_TEST);
    // OpenGL counts from the bottom of the screen.
    glScissor(static_cast<GLint>(rect.x * pixelsPerUnit_), static_cast<GLint>(height_ - rect.bottom() * pixelsPerUnit_),
              std::max(0, static_cast<GLsizei>(rect.w * pixelsPerUnit_)), std::max(0, static_cast<GLsizei>(rect.h * pixelsPerUnit_)));
}

void UiRenderer::unclip() {
    flush();
    glDisable(GL_SCISSOR_TEST);
}

void UiRenderer::flush() {
    if (vertices_.empty()) {
        return;
    }
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    program_.use();
    program_.set("uScreen", width_, height_);
    program_.set("uAtlas", 0);
    program_.set("uPicture", 1);
    program_.set("uArt", 2);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, art_);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, picture_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, atlas_);
    glBindVertexArray(vertexArray_);
    glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices_.size() * sizeof(Vertex)),
                 vertices_.data(), GL_STREAM_DRAW);
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(vertices_.size() / 4 * 6), GL_UNSIGNED_SHORT,
                   nullptr);
    glBindVertexArray(0);
    vertices_.clear();
}

void UiRenderer::add(const Vertex (&corners)[4]) {
    if (vertices_.size() / 4 >= kMostQuads) {
        flush();
    }
    vertices_.insert(vertices_.end(), corners, corners + 4);
    if (light_) {
        for (auto v = vertices_.end() - 4; v != vertices_.end(); ++v) {
            v->mode += 4.0f;
        }
    }
}

void UiRenderer::shape(Rect rect, float radius, float border, float soft, float slant, Color top,
                       Color bottom) {
    const float k = pixelsPerUnit_;
    const float halfWidth = rect.w * 0.5f * k;
    const float halfHeight = rect.h * 0.5f * k;
    const float margin = soft * k + 1.0f;
    const float centerX = rect.centerX() * k;
    const float centerY = rect.centerY() * k;
    const float lean = rect.h > 0.0f ? slant / rect.h : 0.0f;
    const auto corner = [&](float sideX, float sideY, Color color) {
        const float u = sideX * (halfWidth + margin);
        const float v = sideY * (halfHeight + margin);
        return Vertex{centerX + u - v * lean, centerY + v, u, v, color, halfWidth, halfHeight,
                      radius * k, border * k, soft * k, kShapeMode};
    };
    add({corner(-1.0f, -1.0f, top), corner(1.0f, -1.0f, top), corner(1.0f, 1.0f, bottom),
         corner(-1.0f, 1.0f, bottom)});
}

void UiRenderer::panel(Rect rect, const PanelStyle& style) {
    shape(rect, style.radius, 0.0f, 0.0f, style.slant, style.top, style.bottom);
    if (style.borderWidth > 0.0f) {
        shape(rect, style.radius, style.borderWidth, 0.0f, style.slant, style.border, style.border);
    }
}

void UiRenderer::glow(Rect rect, Color color, float size, float radius, float slant) {
    shape(rect, radius, 0.0f, size, slant, color, color);
}

void UiRenderer::polygon(const std::vector<Point2>& corners, Color color) {
    // Far inside a huge box, so the shape shader fills every pixel.
    const auto vertex = [&](Point2 p) {
        return Vertex{p.x * pixelsPerUnit_, p.y * pixelsPerUnit_, 0.0f, 0.0f, color,
                      1e4f, 1e4f, 0.0f, 0.0f, 0.0f, kShapeMode};
    };
    for (std::size_t i = 2; i < corners.size(); i += 2) {
        const Point2 last = corners[std::min(i + 1, corners.size() - 1)];
        add({vertex(corners[0]), vertex(corners[i - 1]), vertex(corners[i]), vertex(last)});
    }
}

void UiRenderer::quad(const Point2 (&corners)[4], const Color (&colors)[4]) {
    const auto vertex = [&](std::size_t i) {
        return Vertex{corners[i].x * pixelsPerUnit_, corners[i].y * pixelsPerUnit_, 0.0f, 0.0f, colors[i],
                      1e4f, 1e4f, 0.0f, 0.0f, 0.0f, kShapeMode};
    };
    add({vertex(0), vertex(1), vertex(2), vertex(3)});
}

void UiRenderer::glyph(const Glyph& glyph, float x, float y, float size, Color color, float grow) {
    if (glyph.width == 0) {
        return;
    }
    const float k = pixelsPerUnit_;
    const float atlas = static_cast<float>(font_->atlasSize());
    const float unitsPerTexel = size / font_->glyphPixels();
    const float left = (x + glyph.left * size) * k;
    const float top = (y + glyph.top * size) * k;
    const float right = left + static_cast<float>(glyph.width) * unitsPerTexel * k;
    const float bottom = top + static_cast<float>(glyph.height) * unitsPerTexel * k;
    const float u0 = static_cast<float>(glyph.x) / atlas;
    const float v0 = static_cast<float>(glyph.y) / atlas;
    const float u1 = static_cast<float>(glyph.x + glyph.width) / atlas;
    const float v1 = static_cast<float>(glyph.y + glyph.height) / atlas;
    const float edge = std::min(grow / unitsPerTexel / (2.0f * font_->spread()), 0.46f);
    const auto corner = [&](float px, float py, float u, float v) {
        return Vertex{px, py, u, v, color, edge, 0.0f, 0.0f, 0.0f, 0.0f, kTextMode};
    };
    add({corner(left, top, u0, v0), corner(right, top, u1, v0), corner(right, bottom, u1, v1),
         corner(left, bottom, u0, v1)});
}

void UiRenderer::text(std::string_view text, float x, float y, const TextStyle& style) {
    if (style.align != Align::kLeft) {
        const float width = font_->measure(style.face, style.size, text);
        x -= style.align == Align::kCenter ? width * 0.5f : width;
    }
    const float baseline = y + font_->capitalHeight(style.face) * style.size * 0.5f;
    const auto run = [&](Color color, float grow) {
        float pen = x;
        for (std::size_t i = 0; i < text.size(); ++i) {
            if (i > 0) {
                pen += font_->kerning(style.face, text[i - 1], text[i]) * style.size;
            }
            const Glyph& letter = font_->glyph(style.face, text[i]);
            glyph(letter, pen, baseline, style.size, color, grow);
            pen += letter.advance * style.size;
        }
    };
    if (style.outlineWidth > 0.0f) {
        run(style.outline, style.outlineWidth);
    }
    run(style.color, 0.0f);
}

void UiRenderer::picture(Rect rect, float u0, float v0, float u1, float v1, Color color) {
    const float k = pixelsPerUnit_;
    const auto corner = [&](float x, float y, float u, float v) {
        return Vertex{x * k, y * k, u, v, color, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, kPictureMode};
    };
    add({corner(rect.x, rect.y, u0, v0), corner(rect.right(), rect.y, u1, v0),
         corner(rect.right(), rect.bottom(), u1, v1), corner(rect.x, rect.bottom(), u0, v1)});
}

void UiRenderer::picture(const Point2 (&corners)[4], const Point2 (&uvs)[4], Color color) {
    const float k = pixelsPerUnit_;
    const auto corner = [&](int i) { return Vertex{corners[i].x * k, corners[i].y * k, uvs[i].x, uvs[i].y, color, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, kPictureMode}; };
    add({corner(0), corner(1), corner(2), corner(3)});
}

void UiRenderer::art(Art art, float centerX, float centerY, float size, float opacity) {
    if (art_ == 0) {
        return;
    }
    const float k = pixelsPerUnit_;
    const float half = size * 0.5f;
    const auto id = static_cast<int>(art);
    constexpr float kCell = 0.25f;
    const float u = static_cast<float>(id % 4) * kCell;
    const float v = static_cast<float>(id / 4) * kCell;
    const Color color = Color{}.withAlpha(opacity);
    const auto corner = [&](float x, float y, float right, float down) {
        return Vertex{x * k, y * k, u + right * kCell, v + down * kCell, color, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, kArtMode};
    };
    add({corner(centerX - half, centerY - half, 0.0f, 0.0f), corner(centerX + half, centerY - half, 1.0f, 0.0f),
         corner(centerX + half, centerY + half, 1.0f, 1.0f), corner(centerX - half, centerY + half, 0.0f, 1.0f)});
}

void UiRenderer::pictureCircle(float centerX, float centerY, float radius, float u, float v,
                               float reach, bool turned) {
    const float k = pixelsPerUnit_;
    constexpr int kSides = 64;
    const auto edge = [&](int side) {
        const float angle = static_cast<float>(side) / kSides * 6.2831853f;
        const float c = std::cos(angle);
        const float s = std::sin(angle);
        return Vertex{(centerX + c * radius) * k, (centerY + s * radius) * k, u + c * reach,
                      turned ? v - s * reach : v + s * reach, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, kPictureMode};
    };
    const Vertex middle{centerX * k, centerY * k, u, v, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                        kPictureMode};
    for (int i = 0; i < kSides; i += 2) {
        add({middle, edge(i), edge(i + 1), edge(i + 2)});
    }
}

void UiRenderer::icon(Icon icon, float centerX, float centerY, float size, Color color) {
    glyph(font_->glyph(Face::kIcons, static_cast<char>(icon)), centerX - size * 0.5f,
          centerY - size * 0.5f, size, color, 0.0f);
}

}  // namespace totoyo
