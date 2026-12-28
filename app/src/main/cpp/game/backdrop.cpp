#include "game/backdrop.h"

#include <algorithm>
#include <cmath>

#include "character/gltf.h"
#include "core/log.h"

namespace totoyo {

void Backdrop::show(const std::vector<std::string>& names, const Load& load) {
    for (const std::string& name : names) {
        if (name == name_ && texture_ != 0) {
            return;
        }
        const std::vector<uint8_t> file = load(name);
        character::GltfPicture picture;
        if (file.empty() || !character::decodePng(file.data(), file.size(), &picture) || picture.width > 4096 || picture.height > 4096) {
            if (!file.empty()) {
                LOG_ERROR("%s is not a picture that can be used", name.c_str());
            }
            continue;
        }
        destroy();
        name_ = name;
        shape_ = static_cast<float>(picture.width) / static_cast<float>(std::max(1, picture.height));
        glActiveTexture(GL_TEXTURE0);
        glGenTextures(1, &texture_);
        glBindTexture(GL_TEXTURE_2D, texture_);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, picture.width, picture.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, picture.rgba.data());
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        return;
    }
}

void Backdrop::destroy() {
    if (texture_ != 0) {
        glDeleteTextures(1, &texture_);
    }
    texture_ = 0;
    name_.clear();
}

void Backdrop::part(UiRenderer& ui, Rect rect, float zoom, float x, float y, float opacity) const {
    if (texture_ == 0) {
        return;
    }
    // Cuts off what does not fit.
    const float wanted = rect.w / std::max(1.0f, rect.h);
    float u = 0.5f / zoom;
    float v = 0.5f / zoom;
    (wanted > shape_ ? v : u) *= wanted > shape_ ? shape_ / wanted : wanted / shape_;
    const float cx = u + x * (1.0f - 2.0f * u);
    const float cy = v + y * (1.0f - 2.0f * v);
    ui.setPicture(texture_);
    ui.picture(rect, cx - u, cy - v, cx + u, cy + v, Color{}.withAlpha(opacity));
}

void Backdrop::draw(UiRenderer& ui, float width, float height, float seconds) const {
    const float zoom = 1.022f + 0.018f * std::sin(seconds * 0.12f - 1.5f);
    part(ui, {-2.0f, -2.0f, width + 4.0f, height + 4.0f}, zoom, std::clamp(focusX_ + 0.3f * std::sin(seconds * 0.07f), 0.0f, 1.0f), focusY_, 1.0f);
}

void Backdrop::drawIn(UiRenderer& ui, Rect rect, float opacity) const { part(ui, rect, 1.0f, 0.5f, 0.5f, opacity); }

}  // namespace totoyo
