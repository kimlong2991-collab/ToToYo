#include "render/pictures.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace totoyo {
namespace {

constexpr int kNoiseSize = 256;
constexpr int kLeafSize = 1024;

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

namespace {

// One quarter of the leaf picture. Places go from 0 to 1, up is up.
class LeafPainter {
public:
    LeafPainter(std::vector<uint8_t>& pixels, int size, int column, int row)
        : pixels_(pixels), size_(size), half_(size / 2), left_(column * size / 2), low_(row * size / 2) {}

    // shape gives how far inside a point is (in pictures widths, negative outside) and its light.
    struct Dot {
        float inside;
        float light;
        float heart = 0.0f;
        float wood = 0.0f;
    };
    template <typename Shape>
    void paint(float cx, float cy, float reach, const Shape& shape, float shadow = 0.0f) {
        const auto n = static_cast<float>(half_);
        // What lies below gets darker near the edge.
        if (shadow > 0.0f) {
            each(cx, cy, reach + 0.02f, [&](float x, float y, uint8_t* p) {
                const float in = shape(x - 0.008f, y + 0.012f).inside;
                const float dark = std::clamp(1.0f + in * 45.0f, 0.0f, 1.0f) * shadow;
                p[0] = static_cast<uint8_t>(static_cast<float>(p[0]) * (1.0f - dark));
            });
        }
        each(cx, cy, reach, [&](float x, float y, uint8_t* p) {
            const Dot d = shape(x, y);
            const float part = std::clamp(d.inside * n + 0.5f, 0.0f, 1.0f);
            if (part <= 0.0f) {
                return;
            }
            const auto put = [part](uint8_t& to, float value) { to = toByte(static_cast<float>(to) / 255.0f * (1.0f - part) + value * part); };
            put(p[0], d.light);
            p[1] = std::max(p[1], toByte(part));
            put(p[2], d.heart);
            put(p[3], d.wood);
        });
    }

    // Pointed at both ends, with a rib, side veins and one half in the light.
    void leaf(float x, float y, float turn, float length, float wide, float light) {
        const float c = std::cos(turn);
        const float s = std::sin(turn);
        const float mx = x + c * length * 0.5f;
        const float my = y + s * length * 0.5f;
        paint(mx, my, length * 0.62f, [=](float px, float py) {
            const float along = ((px - x) * c + (py - y) * s) / length;
            const float across = (-(px - x) * s + (py - y) * c) / length;
            const float t = std::clamp(along, 0.0f, 1.0f);
            const float edge = wide * 1.9f * std::pow(t, 0.62f) * (1.0f - t) * 1.35f;
            const float side = std::fabs(across);
            float tone = light * (across > 0.0f ? 1.08f : 0.90f) * (0.86f + 0.24f * t);
            tone *= 1.0f - 0.10f * std::fabs(std::sin((along * 1.0f - side * 1.1f) * 24.0f));
            if (side < 0.022f) {
                tone *= 1.16f;
            }
            const float in = along < 0.0f || along > 1.0f ? -1.0f : (edge - side) * length;
            return Dot{in, tone};
        }, 0.34f);
    }

    void line(float x0, float y0, float x1, float y1, float w0, float w1, float light, float wood) {
        const float dx = x1 - x0;
        const float dy = y1 - y0;
        const float long2 = std::max(1e-6f, dx * dx + dy * dy);
        paint((x0 + x1) * 0.5f, (y0 + y1) * 0.5f, std::sqrt(long2) * 0.5f + w0 + w1, [=](float px, float py) {
            const float t = std::clamp(((px - x0) * dx + (py - y0) * dy) / long2, 0.0f, 1.0f);
            const float ox = px - x0 - dx * t;
            const float oy = py - y0 - dy * t;
            const float w = w0 + (w1 - w0) * t;
            return Dot{w - std::sqrt(ox * ox + oy * oy), light * (1.0f + 0.25f * (oy - ox) / w), 0.0f, wood};
        });
    }

    // Five petals with a notch, a dark throat and yellow pollen.
    void blossom(float x, float y, float radius, float turn, float light) {
        paint(x, y, radius * 1.1f, [=](float px, float py) {
            const float dx = (px - x) / radius;
            const float dy = (py - y) / radius;
            const float r = std::sqrt(dx * dx + dy * dy);
            const float a = std::atan2(dy, dx) - turn;
            const float slice = a / 6.2831853f * 5.0f;
            const float k = slice - std::floor(slice) - 0.5f;  // -0.5 to 0.5 inside one petal
            const float notch = 0.10f * std::exp(-k * k * 260.0f);
            const float edge = 0.52f + 0.48f * std::pow(std::max(0.0f, std::cos(k * 3.05f)), 0.55f) - notch;
            float tone = light * (0.66f + 0.42f * std::min(1.0f, r * 1.25f));
            tone *= 1.0f - 0.20f * std::exp(-(std::fabs(k) - 0.5f) * (std::fabs(k) - 0.5f) * 150.0f);
            tone *= 1.0f - 0.07f * std::fabs(std::sin(k * 26.0f)) * r;
            const float ray = std::fabs(std::sin((a * 6.0f + 0.7f)));
            const float heart = r < 0.15f ? 0.95f : r < 0.36f && ray > 0.90f ? 0.85f : 0.0f;
            return Dot{(edge - r) * radius, tone, heart};
        }, 0.30f);
    }

private:
    template <typename Work>
    void each(float cx, float cy, float reach, const Work& work) {
        const auto n = static_cast<float>(half_);
        // Three free pixels at the edge, so that small sizes do not mix with the next quarter.
        const auto low = [n](float v) { return std::max(4, static_cast<int>(v * n)); };
        const auto high = [n, this](float v) { return std::min(half_ - 5, static_cast<int>(v * n) + 1); };
        for (int row = low(cy - reach); row <= high(cy + reach); ++row) {
            for (int column = low(cx - reach); column <= high(cx + reach); ++column) {
                work((static_cast<float>(column) + 0.5f) / n, (static_cast<float>(row) + 0.5f) / n,
                     &pixels_[static_cast<std::size_t>(((row + low_) * size_ + column + left_) * 4)]);
            }
        }
    }

    std::vector<uint8_t>& pixels_;
    int size_;
    int half_;
    int left_;
    int low_;
};

}  // namespace

GLuint makeLeafPicture() {
    std::vector<uint8_t> pixels(static_cast<std::size_t>(kLeafSize * kLeafSize * 4), 0);
    for (std::size_t i = 0; i < pixels.size(); i += 4) {
        pixels[i] = 150;
    }
    const auto random = [](int a, int b) { return hash(a, b, 20); };

    // Lower left: a bough with many leaves. It is turned in all directions, so it grows out of its middle.
    LeafPainter broad(pixels, kLeafSize, 0, 0);
    for (int layer = 0; layer < 3; ++layer) {
        const int twigs = 9 - layer * 2;
        for (int i = 0; i < twigs; ++i) {
            const int id = layer * 20 + i;
            const float a = (static_cast<float>(i) + 0.7f * random(id, 1)) / static_cast<float>(twigs) * 6.2831853f + static_cast<float>(layer);
            const float far = (0.35f - 0.09f * static_cast<float>(layer)) * (0.85f + 0.25f * random(id, 2));
            const float light = 0.44f + 0.19f * static_cast<float>(layer);
            const float x1 = 0.5f + std::cos(a) * far;
            const float y1 = 0.5f + std::sin(a) * far;
            broad.line(0.5f, 0.5f, x1, y1, 0.008f, 0.003f, light, 1.0f);
            constexpr int kPairs = 5;
            for (int k = 0; k < kPairs; ++k) {
                const float t = (static_cast<float>(k) + 1.0f) / (kPairs + 0.6f);
                for (const float side : {-1.0f, 1.0f}) {
                    const int own = id * 16 + k * 2 + (side > 0.0f ? 1 : 0);
                    broad.leaf(0.5f + (x1 - 0.5f) * t, 0.5f + (y1 - 0.5f) * t, a + side * (0.95f - 0.35f * t + 0.3f * random(own, 3)), 0.105f + 0.030f * random(own, 4), 0.34f, light * (0.82f + 0.36f * random(own, 5)));
                }
            }
            broad.leaf(x1 - std::cos(a) * 0.02f, y1 - std::sin(a) * 0.02f, a, 0.12f, 0.32f, light * 1.12f);
        }
    }

    // Lower right: a cluster of blossoms with a few buds.
    LeafPainter bloom(pixels, kLeafSize, 1, 0);
    for (int i = 0; i < 118; ++i) {
        const float a = random(i, 6) * 6.2831853f;
        const float far = std::sqrt(random(i, 7)) * 0.40f;
        const float light = 0.56f + 0.36f * static_cast<float>(i) / 118.0f + 0.10f * random(i, 8);
        bloom.blossom(0.5f + std::cos(a) * far, 0.5f + std::sin(a) * far, (0.046f + 0.024f * random(i, 9)) * (1.1f - far * 0.6f), random(i, 10) * 6.28f, light);
    }

    // Upper left: a bough of needles that points up.
    LeafPainter needles(pixels, kLeafSize, 0, 1);
    const auto shoot = [&](float x0, float y0, float x1, float y1, float length, int id) {
        const float a = std::atan2(y1 - y0, x1 - x0);
        const float far = std::hypot(x1 - x0, y1 - y0);
        needles.line(x0, y0, x1, y1, 0.007f, 0.004f, 0.55f, 1.0f);
        const int count = static_cast<int>(far / 0.0125f);
        for (int k = 0; k <= count; ++k) {
            const float t = static_cast<float>(k) / static_cast<float>(count);
            for (const float side : {-1.0f, 1.0f}) {
                const int own = id * 64 + k * 2 + (side > 0.0f ? 1 : 0);
                const float turn = a + side * (0.95f - 0.55f * t + 0.25f * (random(own, 11) - 0.5f));
                const float l = length * (0.80f + 0.4f * random(own, 12)) * (1.0f - 0.35f * t);
                const float x = x0 + (x1 - x0) * t;
                const float y = y0 + (y1 - y0) * t;
                needles.line(x, y, x + std::cos(turn) * l, y + std::sin(turn) * l, 0.0052f, 0.0020f, 0.50f + 0.45f * random(own, 13), 0.0f);
            }
        }
    };
    for (int i = 0; i < 9; ++i) {
        const float t = static_cast<float>(i) / 8.0f;
        const float y = 0.05f + 0.70f * t;
        for (const float side : {-1.0f, 1.0f}) {
            const float reach = 0.40f * (1.0f - 0.72f * t) * (0.9f + 0.2f * random(i * 2 + (side > 0.0f ? 1 : 0), 14));
            shoot(0.5f, y, 0.5f + side * reach, y + reach * 0.62f + 0.03f, 0.075f, i * 2 + (side > 0.0f ? 1 : 0));
        }
    }
    shoot(0.5f, 0.02f, 0.5f, 0.94f, 0.07f, 30);

    // Upper right: a lotus leaf from above, cut to its middle.
    LeafPainter pad(pixels, kLeafSize, 1, 1);
    pad.paint(0.5f, 0.5f, 0.5f, [](float x, float y) {
        const float dx = x - 0.5f;
        const float dy = y - 0.5f;
        const float r = std::sqrt(dx * dx + dy * dy) / 0.475f;
        const float a = std::atan2(dy, dx);
        const float wave = 1.0f + 0.016f * std::sin(a * 9.0f + 1.0f) + 0.010f * std::sin(a * 17.0f);
        const float slit = std::fabs(a) - 0.045f - 0.16f * r * r;
        constexpr float kVeins = 18.0f;
        const float between = a / 6.2831853f * kVeins;
        const float k = std::fabs(between - std::floor(between) - 0.5f) * 2.0f;  // 1 on a vein
        // Veins get thin and open like a fork near the rim.
        const float vein = std::exp(-(1.0f - k) * (1.0f - k) * r * r * 420.0f) * (1.0f - 0.5f * r);
        const float fork = r > 0.62f ? std::exp(-(k - (r - 0.62f) * 1.5f) * (k - (r - 0.62f) * 1.5f) * 130.0f) * 0.35f : 0.0f;
        float light = 0.66f + 0.16f * (1.0f - r) + 0.10f * (1.0f - k) * r;
        light += 0.20f * vein + 0.10f * fork + 0.16f * std::exp(-r * r * 160.0f);
        light *= 0.92f + 0.12f * tile(x, y, 14, 14, 33) + 0.05f * tile(x, y, 60, 60, 34);
        const float rim = std::clamp((r / wave - 0.90f) * 10.0f, 0.0f, 1.0f);
        const float in = std::min((wave - r) * 0.475f, slit * r * 0.475f);
        return LeafPainter::Dot{in, light * (1.0f - 0.12f * rim), 0.10f + 0.16f * rim + 0.10f * vein};
    });
    return upload(kLeafSize, GL_RGBA8, GL_RGBA, pixels, GL_CLAMP_TO_EDGE);
}

}  // namespace totoyo
