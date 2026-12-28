#include "render/pictures.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace totoyo {
namespace {

constexpr int kNoiseSize = 256;

float hash(int x, int y, int seed) {
    auto n = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u +
             static_cast<uint32_t>(seed) * 1274126177u;
    n = (n ^ (n >> 13)) * 1274126177u;
    n ^= n >> 16;
    return static_cast<float>(n & 0xFFFFu) / 65535.0f;
}

// Noise that repeats after cellsX and cellsY cells. x and y go from 0 to 1.
float tile(float x, float y, int cellsX, int cellsY, int seed) {
    const float px = x * static_cast<float>(cellsX);
    const float py = y * static_cast<float>(cellsY);
    const int ix = static_cast<int>(px);
    const int iy = static_cast<int>(py);
    const auto ease = [](float t) { return t * t * (3.0f - 2.0f * t); };
    const float u = ease(px - static_cast<float>(ix));
    const float v = ease(py - static_cast<float>(iy));
    const auto at = [&](int cx, int cy) { return hash((ix + cx) % cellsX, (iy + cy) % cellsY, seed); };
    const float top = at(0, 0) + (at(1, 0) - at(0, 0)) * u;
    const float bottom = at(0, 1) + (at(1, 1) - at(0, 1)) * u;
    return top + (bottom - top) * v;
}

uint8_t toByte(float value) {
    return static_cast<uint8_t>(std::clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f);
}

GLuint upload(int size, GLint format, GLenum channels, const std::vector<uint8_t>& pixels,
              GLint wrap) {
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, format, size, size, 0, channels, GL_UNSIGNED_BYTE, pixels.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    return texture;
}

}  // namespace

GLuint makeNoisePicture() {
    std::vector<uint8_t> pixels(static_cast<std::size_t>(kNoiseSize * kNoiseSize * 4));
    for (int row = 0; row < kNoiseSize; ++row) {
        for (int column = 0; column < kNoiseSize; ++column) {
            const float x = static_cast<float>(column) / kNoiseSize;
            const float y = static_cast<float>(row) / kNoiseSize;
            const float clouds = tile(x, y, 4, 4, 1) * 0.42f + tile(x, y, 8, 8, 2) * 0.27f +
                                 tile(x, y, 16, 16, 3) * 0.17f + tile(x, y, 32, 32, 4) * 0.14f;
            const float grain = tile(x, y, 64, 64, 5) * 0.5f + tile(x, y, 128, 128, 6) * 0.5f;
            const float fibers = tile(x, y, 4, 48, 7) * 0.55f + tile(x, y, 8, 128, 8) * 0.45f;
            // Cracks run where a wavy field crosses its middle.
            const float bend = tile(x, y, 8, 8, 9) * 0.65f + tile(x, y, 16, 16, 10) * 0.35f;
            const float cracks = std::min(1.0f, std::fabs(bend - 0.5f) * 16.0f);
            uint8_t* p = &pixels[static_cast<std::size_t>((row * kNoiseSize + column) * 4)];
            p[0] = toByte((clouds - 0.5f) * 1.7f + 0.5f);
            p[1] = toByte(grain);
            p[2] = toByte((fibers - 0.5f) * 1.5f + 0.5f);
            p[3] = toByte(cracks);
        }
    }
    return upload(kNoiseSize, GL_RGBA8, GL_RGBA, pixels, GL_REPEAT);
}

}  // namespace totoyo
