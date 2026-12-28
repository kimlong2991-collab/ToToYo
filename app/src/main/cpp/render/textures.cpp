#include "render/textures.h"

#include <algorithm>
#include <cstring>
#include <string>

#include "core/log.h"

namespace totoyo {

void sharpenAslant(GLenum target, float most) {
    // Numbers of the extension GL_EXT_texture_filter_anisotropic, which almost every phone has.
    constexpr GLenum kAnisotropy = 0x84FE;
    constexpr GLenum kMostAnisotropy = 0x84FF;
    static const bool have = [] {
        const auto* names = reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
        return names != nullptr && std::strstr(names, "GL_EXT_texture_filter_anisotropic") != nullptr;
    }();
    if (have) {
        GLfloat limit = 1.0f;
        glGetFloatv(kMostAnisotropy, &limit);
        glTexParameterf(target, kAnisotropy, std::min(limit, most));
    }
}

namespace {

struct Picture {
    uint32_t width = 1;
    uint32_t height = 1;
    uint32_t layers = 1;
    uint32_t channels = 4;
    const uint8_t* pixels = nullptr;
};

// The average of every four pixels.
std::vector<uint8_t> half(const Picture& p) {
    std::vector<uint8_t> out;
    out.reserve(static_cast<std::size_t>(p.width / 2) * (p.height / 2) * p.layers * p.channels);
    const std::size_t row = static_cast<std::size_t>(p.width) * p.channels;
    for (uint32_t layer = 0; layer < p.layers; ++layer) {
        const uint8_t* first = p.pixels + row * p.height * layer;
        for (uint32_t y = 0; y + 1 < p.height; y += 2) {
            for (uint32_t x = 0; x + 1 < p.width; x += 2) {
                for (uint32_t c = 0; c < p.channels; ++c) {
                    const uint8_t* at = first + row * y + static_cast<std::size_t>(x) * p.channels + c;
                    out.push_back(static_cast<uint8_t>((at[0] + at[p.channels] + at[row] + at[row + p.channels] + 2) / 4));
                }
            }
        }
    }
    return out;
}

GLuint upload(Picture p, bool array, bool small, GLint wrap) {
    std::vector<uint8_t> smaller;
    if (small && p.width >= 256 && p.height >= 256) {
        smaller = half(p);
        p.width /= 2;
        p.height /= 2;
        p.pixels = smaller.data();
    }
    const GLenum target = array ? GL_TEXTURE_2D_ARRAY : GL_TEXTURE_2D;
    const GLenum inside = p.channels == 3 ? GL_RGB8 : GL_RGBA8;
    const GLenum format = p.channels == 3 ? GL_RGB : GL_RGBA;
    GLsizei levels = 1;
    for (uint32_t size = std::max(p.width, p.height); size > 1; size /= 2) {
        ++levels;
    }
    GLuint texture = 0;
    glActiveTexture(GL_TEXTURE0);
    glGenTextures(1, &texture);
    glBindTexture(target, texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    const auto w = static_cast<GLsizei>(p.width);
    const auto h = static_cast<GLsizei>(p.height);
    if (array) {
        glTexStorage3D(target, levels, inside, w, h, static_cast<GLsizei>(p.layers));
        glTexSubImage3D(target, 0, 0, 0, 0, w, h, static_cast<GLsizei>(p.layers), format, GL_UNSIGNED_BYTE, p.pixels);
    } else {
        glTexStorage2D(target, levels, inside, w, h);
        glTexSubImage2D(target, 0, 0, 0, w, h, format, GL_UNSIGNED_BYTE, p.pixels);
    }
    glGenerateMipmap(target);
    glTexParameteri(target, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(target, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(target, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(target, GL_TEXTURE_WRAP_T, wrap);
    sharpenAslant(target, small ? 2.0f : 4.0f);
    return texture;
}

}  // namespace

bool Textures::create(const std::vector<uint8_t>& file, bool small) {
    destroy();
    const auto find = [&](const char* name, uint32_t channels, uint32_t layers) {
        static constexpr uint8_t kPlain[4] = {0, 0, 0, 0};
        Picture none;
        // Faces and threads stay empty, hair is full.
        static constexpr uint8_t kFull[4] = {160, 255, 128, 255};
        none.pixels = std::strcmp(name, "hair") == 0 ? kFull : kPlain;
        none.channels = channels;
        none.layers = std::min(layers, 3u);
        if (file.size() < 8 || std::memcmp(file.data(), "TTX1", 4) != 0) {
            return none;
        }
        uint32_t count = 0;
        std::memcpy(&count, file.data() + 4, 4);
        std::size_t at = 8;
        for (uint32_t i = 0; i < count && at + 32 <= file.size(); ++i) {
            uint32_t head[4];
            std::memcpy(head, file.data() + at + 16, sizeof(head));
            const std::size_t size = static_cast<std::size_t>(head[0]) * head[1] * head[2] * head[3];
            if (head[0] > 4096 || head[1] > 4096 || head[2] > 16 || head[3] > 4 || at + 32 + size > file.size()) {
                break;
            }
            if (std::strncmp(reinterpret_cast<const char*>(file.data() + at), name, 16) == 0 && head[3] == channels && head[2] == layers) {
                return Picture{head[0], head[1], head[2], head[3], file.data() + at + 32};
            }
            at += 32 + size;
        }
        LOG_ERROR("Picture %s is missing or damaged", name);
        return none;
    };
    const Picture faces = find("face1", 4, 1);
    face1_ = upload(faces, false, small, GL_CLAMP_TO_EDGE);
    face2_ = upload(find("face2", 4, 1), false, small, GL_CLAMP_TO_EDGE);
    iris_ = upload(find("iris", 4, 1), false, small, GL_CLAMP_TO_EDGE);
    hair_ = upload(find("hair", 3, 1), false, small, GL_REPEAT);
    cloth_ = upload(find("cloth", 4, 1), false, small, GL_REPEAT);
    return faces.width > 1;
}

void Textures::destroy() {
    for (GLuint* texture : {&face1_, &face2_, &iris_, &hair_, &cloth_}) {
        glDeleteTextures(1, texture);
        *texture = 0;
    }
}

void Textures::bindCharacters() const {
    const GLuint list[] = {face1_, face2_, iris_, hair_, cloth_};
    for (int i = 0; i < 5; ++i) {
        glActiveTexture(static_cast<GLenum>(GL_TEXTURE0 + kFace1Unit + i));
        glBindTexture(GL_TEXTURE_2D, list[i]);
    }
}

}  // namespace totoyo
