#include "scenes/hero_body.h"

#include <algorithm>
#include <cmath>
#include <string_view>

namespace totoyo::body {
namespace {

constexpr float kPi = 3.14159265f;
const Color kInk = rgb(0x14101A);
const Color kLeather = rgb(0x1E1A1C);
const Color kWhite = rgb(0xFFFFFF);

float bell(float x, float width) {
    return std::exp(-(x * x) / (2.0f * width * width));
}
float step(float from, float to, float at) {
    const float t = std::clamp((at - from) / (to - from), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
float wild(int i) {
    const float v = std::sin(static_cast<float>(i) * 12.9898f) * 43758.547f;
    return v - std::floor(v) - 0.5f;
}
Color skinOf(const Style& s) { return s.woman ? rgb(0xF2CDB8) : rgb(0xE8BEA4); }

// ---------------------------------------------------------------- face

constexpr Vec3 kSkull{0.0f, 0.212f, 0.004f};
constexpr float kEyeX = 0.0330f;
constexpr float kEyeY = -0.0050f;

// The corners of the mouth go up a little.
float smile(float x) { return 0.0030f * std::min(1.0f, x * x / (0.0175f * 0.0175f)); }

struct Face {
    bool woman = false;

    // From a direction on a ball to the skin, in meters from the middle of the skull.
    Vec3 skin(Vec3 p) const {
        const float down = std::max(0.0f, -p.y);
        const float up = std::max(0.0f, p.y);
        const float ahead = std::max(0.0f, p.z);
        Vec3 at{p.x * 0.0785f, p.y * (p.y < 0.0f ? 0.1080f : 0.1220f), p.z * 0.0960f};
        // A long oval that ends in a fine chin.
        const float jaw = woman ? 0.60f : 0.52f;
        at.x *= 1.0f - jaw * std::pow(down, 2.5f) - 0.06f * up * up;
        at.z *= 1.0f - 0.40f * std::pow(down, 2.2f) * (1.0f - ahead * 0.55f);
        at.z += 0.013f * down * down * step(-0.2f, 0.7f, p.z);
        // The face is flatter than a ball.
        at.z -= 0.010f * std::pow(ahead, 3.0f) * (1.0f - 0.7f * std::fabs(p.x));
        const float front = step(0.15f, 0.60f, p.z);
        if (front <= 0.0f) {
            return at;
        }
        const float x = std::fabs(at.x);
        const float y = at.y;
        float out = 0.0f;
        out += 0.0022f * bell(y - 0.020f, 0.010f) * bell(x - 0.026f, 0.020f);                    // brow
        out -= 0.0062f * bell(y - kEyeY - 0.001f, 0.0120f) * bell(x - kEyeX + 0.002f, 0.0170f);  // eye socket
        out += 0.0026f * bell(y + 0.024f, 0.014f) * bell(x - 0.046f, 0.013f);                    // cheek
        // Nose: a straight bridge, a small tip and two soft wings.
        const float along = std::clamp((0.012f - y) / 0.048f, 0.0f, 1.0f);
        const float ends = step(-0.0445f, -0.0375f, y) * (1.0f - step(0.006f, 0.022f, y));
        out += (0.0042f + 0.0112f * std::pow(along, 1.35f)) * ends * bell(x, 0.0044f + 0.0016f * along);
        out += 0.0034f * bell(y + 0.0345f, 0.0048f) * bell(x, 0.0052f);
        out += 0.0026f * bell(y + 0.0375f, 0.0040f) * bell(x - 0.0074f, 0.0032f);
        // Lips with a line between them.
        const float full = woman ? 1.20f : 0.92f;
        const float m = y - smile(x);
        out += 0.0038f * full * bell(m + 0.0555f, 0.0038f) * bell(x - 0.0038f, 0.0070f);
        out += 0.0046f * full * bell(m + 0.0645f, 0.0040f) * bell(x, 0.0076f);
        out -= 0.0028f * bell(m + 0.0602f, 0.0013f) * bell(x, 0.0108f);
        out -= 0.0012f * bell(y + 0.0740f, 0.0040f) * bell(x, 0.0120f);
        out -= 0.0010f * bell(y + 0.0480f, 0.0050f) * bell(x, 0.0024f);
        out += 0.0036f * bell(y + 0.0880f, 0.0100f) * bell(x, 0.0120f);  // chin
        at.z += out * front;
        return at;
    }

    // The skin at a place seen from the front, lifted a little.
    Vec3 on(float x, float y, float lift) const {
        float px = x / 0.080f;
        float py = y / 0.122f;
        Vec3 at;
        for (int i = 0; i < 9; ++i) {
            const float flat = std::min(0.985f, px * px + py * py);
            at = skin({px, py, std::sqrt(1.0f - flat)});
            px += (x - at.x) / 0.080f;
            py += (y - at.y) / 0.122f;
        }
        return kSkull + Vec3{x, y, at.z + lift};
    }
};

// Upper and lower edge of the open eye. t goes from the nose (-1) to the temple (1).
float lidTop(float t, bool woman) {
    const float open = woman ? 0.0128f : 0.0102f;
    const float round = std::pow(std::max(0.0f, 1.0f - t * t), 0.62f);
    return round * open * (1.0f - 0.10f * t) + 0.0014f * t + 0.0010f * t * t;
}
float lidLow(float t, bool woman) {
    const float open = woman ? 0.0066f : 0.0054f;
    return -std::pow(std::max(0.0f, 1.0f - t * t), 0.80f) * open * (1.0f + 0.25f * t) + 0.0014f * t + 0.0010f * t * t;
}

void eyes(MeshBuilder& b, const Style& s, const Face& face) {
    const float wide = s.woman ? 0.0205f : 0.0200f;
    const Color iris = mix(s.accent, rgb(0x3A2230), 0.42f);
    b.material(Material::kPlain);
    for (const float side : {-1.0f, 1.0f}) {
        b.place(Mat4::scaling({side, 1.0f, 1.0f}));
        // Everything lies on a small ball that looks out between the lids.
        const auto at = [&](float x, float y, float lift) {
            const float r = std::min(1.0f, (x * x + y * y * 1.6f) / (0.0225f * 0.0225f));
            return face.on(kEyeX + x, kEyeY + y, lift + 0.0046f * std::sqrt(1.0f - r) - 0.0008f);
        };
        b.sheet([&](float u, float v) {
            const float t = u * 2.0f - 1.0f;
            return at(t * wide, lidLow(t, s.woman) + (lidTop(t, s.woman) - lidLow(t, s.woman)) * v, 0.0f);
        }, [&](float u, float v) {
            const float corner = std::pow(std::fabs(u * 2.0f - 1.0f), 4.0f);
            // The upper lid throws a shade.
            return mix(mix(rgb(0xF1EEEC), rgb(0xB9B2B4), step(0.55f, 1.0f, v)), rgb(0xD89A92), corner * 0.6f);
        }, 18, 6, 0.0f, 0.30f);
        const auto disc = [&](float radius, float lift, float x, float y, bool cut, const auto& color, float glow) {
            b.sheet([&, radius](float u, float v) {
                const float a = -u * 2.0f * kPi;
                const float px = x + std::cos(a) * radius * v;
                float py = y + std::sin(a) * radius * v;
                if (cut) {
                    const float t = std::clamp(px / wide, -0.98f, 0.98f);
                    py = std::clamp(py, lidLow(t, s.woman) + 0.0002f, lidTop(t, s.woman) - 0.0002f);
                }
                return at(px, py, lift);
            }, color, 20, 4, 0.0f, glow);
        };
        const float size = s.woman ? 0.0130f : 0.0112f;
        disc(size, 0.00035f, 0.0f, 0.0030f, true, [&](float u, float v) {
            const float rays = 0.5f + 0.5f * std::sin(u * 120.0f);
            const Color inner = mix(iris, mix(s.accent, kWhite, 0.35f), step(0.0f, 1.0f, 0.5f - 0.5f * std::sin(u * 2.0f * kPi)) * 0.75f);
            return mix(mix(inner, iris, rays * 0.35f), kInk, step(0.80f, 1.0f, v) * 0.9f);
        }, 0.35f);
        disc(size * 0.46f, 0.00065f, 0.0f, 0.0030f, true, [](float, float) { return rgb(0x08060A); }, 0.5f);
        disc(size * 0.30f, 0.00100f, -0.0036f * side, 0.0066f, false, [](float, float) { return kWhite; }, 1.0f);
        disc(size * 0.16f, 0.00100f, 0.0038f * side, -0.0016f, false, [](float, float) { return kWhite; }, 0.8f);
        // Lashes with a wing at the outer end, the fold above them and a thin lower line.
        const auto strip = [&](float from, float to, float lift, const auto& low, const auto& high, Color color, float glow) {
            b.sheet([&](float u, float v) {
                const float t = from + (to - from) * u;
                return at(t * wide, low(t) + (high(t) - low(t)) * v, lift);
            }, [color](float, float) { return color; }, 20, 2, 0.0f, glow);
        };
        const auto wing = [](float t) { return 0.0042f * std::max(0.0f, t - 0.80f) * 2.6f; };
        const auto top = [&](float t) { return lidTop(std::min(t, 1.0f), s.woman) + wing(t); };
        strip(-1.0f, s.woman ? 1.42f : 1.28f, 0.0011f, [&](float t) { return top(t) - 0.0005f; },
              [&](float t) { return top(t) + (0.0009f + 0.0023f * step(-1.0f, 0.7f, t)) * (1.0f - step(0.95f, 1.42f, t)); }, rgb(0x120C10), 0.2f);
        const Color fold = mix(skinOf(s), rgb(0x7A3A34), 0.55f);
        strip(-0.80f, 1.10f, 0.0002f, [&](float t) { return top(t) + 0.0040f; }, [&](float t) { return top(t) + 0.0040f + 0.0007f * (1.0f - t * t * 0.7f); }, fold, 0.0f);
        strip(-0.70f, 1.00f, 0.0004f, [&](float t) { return lidLow(t, s.woman) - 0.0008f * step(-0.6f, 0.8f, t); }, [&](float t) { return lidLow(t, s.woman); },
              mix(skinOf(s), rgb(0x3A1A1C), 0.75f), 0.0f);
        // Brows like a drawn sword, softer for women.
        const Color brow = mix(s.hair, rgb(0x241A1C), s.hair.r > 120 ? 0.68f : 0.7f);
        const float lift = s.woman ? 0.0030f : 0.0065f;
        b.sheet([&](float u, float v) {
            const float x = 0.0140f + 0.0410f * u;
            const float middle = 0.0222f + lift * u + 0.0045f * std::sin(u * kPi * 0.85f) - (s.woman ? 0.0010f : 0.0f);
            const float half = (s.woman ? 0.0015f : 0.0027f) * std::pow(1.0f - u, 0.55f) * (0.55f + 0.45f * step(0.0f, 0.22f, u)) + 0.0002f;
            return face.on(x, middle + (v * 2.0f - 1.0f) * half, 0.0010f);
        }, [&](float u, float) { return mix(mix(skinOf(s), brow, 0.75f), brow, step(0.0f, 0.3f, u)); }, 14, 2);
    }
    // A mark on the forehead, painted like a small flame.
    b.place(Mat4::identity());
    for (int i = -1; i <= 1; ++i) {
        const float x = 0.0042f * static_cast<float>(i);
        const float tall = i == 0 ? 0.0085f : 0.0052f;
        b.sheet([&](float u, float v) {
            const float half = 0.0014f * std::sin(std::pow(v, 0.7f) * kPi);
            return face.on(x * (0.4f + v * 0.9f) + (u * 2.0f - 1.0f) * half, 0.0330f + tall * v, 0.0008f);
        }, [&](float, float) { return mix(s.accent, rgb(0xC01830), 0.35f); }, 4, 8, 0.0f, 0.35f);
    }
}

void skull(MeshBuilder& b, const Style& s, const Face& face) {
    const Color skin = skinOf(s);
    b.material(Material::kSkin);
    b.place(Mat4::identity());
    const int across = s.detail > 1 ? 72 : 40;
    const int down = s.detail > 1 ? 84 : 46;
    // More points around the nose and the mouth.
    const auto direction = [](float u, float v) {
        const float t = u * 2.0f - 1.0f;
        const float a = kPi * (0.42f * t + 0.58f * t * t * t);
        const float w = 2.0f * v - 1.0f + 0.32f;
        const float low = -1.0f + 0.32f;
        const float high = 1.0f + 0.32f;
        const auto bend = [](float x) { return 0.45f * x + 0.55f * x * x * x; };
        const float c = -kPi * 0.5f + kPi * (bend(w) - bend(low)) / (bend(high) - bend(low));
        return Vec3{std::sin(a) * std::cos(c), std::sin(c), std::cos(a) * std::cos(c)};
    };
    b.sheet([&](float u, float v) { return kSkull + face.skin(direction(u, v)); }, [&](float u, float v) {
        const Vec3 p = face.skin(direction(u, v));
        if (p.z < 0.03f) {
            return skin;
        }
        const float x = std::fabs(p.x);
        Color color = skin;
        const float blush = bell(x - 0.044f, 0.014f) * bell(p.y + 0.022f, 0.012f);
        color = mix(color, rgb(0xE08A7C), blush * (s.woman ? 0.42f : 0.20f));
        const float shadow = bell(x - kEyeX - 0.004f, 0.017f) * bell(p.y - kEyeY - 0.006f, 0.0075f);
        color = mix(color, rgb(0xC0685E), shadow * (s.woman ? 0.55f : 0.32f));
        color = mix(color, rgb(0xD88878), bell(x, 0.010f) * bell(p.y + 0.036f, 0.008f) * 0.25f);
        const float half = s.woman ? 0.0150f : 0.0168f;
        const float mouth = x < half ? std::sqrt(1.0f - x * x / (half * half)) : 0.0f;
        const float y = p.y - smile(x);
        const float upper = -0.0602f + mouth * (0.0062f - 0.0018f * bell(x, 0.0030f));
        const float lower = -0.0602f - mouth * 0.0082f;
        const float lips = step(0.0f, 0.0016f, upper - y) * step(0.0f, 0.0018f, y - lower) * step(0.0f, 0.25f, mouth);
        color = mix(color, s.woman ? rgb(0xD0485A) : rgb(0xCC8478), lips * (s.woman ? 0.82f : 0.66f));
        return mix(color, rgb(0x5A2024), bell(y + 0.0602f, 0.0011f) * step(0.0f, 0.3f, mouth) * 0.8f);
    }, across, down);
    b.paint(skin);
    for (const float side : {-1.0f, 1.0f}) {
        b.place(Mat4::translation(kSkull + Vec3{0.0800f * side, -0.010f, -0.008f}) * Mat4::rotationY(0.35f * side) * Mat4::rotationZ(-0.10f * side));
        b.ball({}, {0.0085f, 0.0270f, 0.0165f}, 12, 10, true, [](Vec3 p) {
            p.z *= 1.0f + 0.25f * p.y;
            return p;
        });
    }
    // Neck with the two cords that run to the collar bones.
    b.place(Mat4::identity());
    const float thick = s.woman ? 0.0365f : 0.0430f;
    b.sheet([&](float u, float v) {
        const float a = u * 2.0f * kPi;
        const float r = thick * (1.0f + 0.22f * std::pow(1.0f - v, 3.0f) - 0.04f * std::sin(v * kPi));
        const float cord = 0.0024f * bell(std::remainder(a - 0.55f - 0.55f * v, 2.0f * kPi), 0.16f) + 0.0024f * bell(std::remainder(a + 0.55f + 0.55f * v, 2.0f * kPi), 0.16f);
        return Vec3{std::sin(a) * (r + cord), -0.060f + 0.200f * v, std::cos(a) * (r + cord) - 0.010f + 0.012f * v};
    }, [&](float, float v) { return mix(skin, rgb(0xB87A66), step(0.45f, 0.9f, v) * 0.35f); }, 24, 8);
}

// ---------------------------------------------------------------- hair

struct Strand {
    MeshBuilder& b;
    Color tips{};
    // A flat bundle of hair along a curve. out says to which side its broad face looks.
    void operator()(const std::vector<Vec3>& points, float width, Color color, const std::function<Vec3(Vec3)>& out, float tip = 0.12f, float start = 0.72f, bool ends = false) const {
        const auto spans = static_cast<float>(points.size() - 1);
        const auto on = [&](float v) {
            const float t = std::clamp(v, 0.0f, 1.0f) * spans;
            const auto i = std::min(static_cast<std::size_t>(t), points.size() - 2);
            const float f = t - static_cast<float>(i);
            // A smooth curve through all points.
            const Vec3 p0 = points[i == 0 ? 0 : i - 1];
            const Vec3 p1 = points[i];
            const Vec3 p2 = points[i + 1];
            const Vec3 p3 = points[std::min(i + 2, points.size() - 1)];
            return p1 + (p2 - p0) * (0.5f * f) + (p0 * 2.0f - p1 * 5.0f + p2 * 4.0f - p3) * (0.5f * f * f) +
                   (p1 * 3.0f - p0 - p2 * 3.0f + p3) * (0.5f * f * f * f);
        };
        const Color root = mix(color, kInk, 0.35f);
        b.sheet([&](float u, float v) {
            const Vec3 at = on(v);
            const Vec3 along = normalize(on(v + 0.02f) - on(v - 0.02f), {0.0f, -1.0f, 0.0f});
            const Vec3 face = normalize(out(at), {0.0f, 0.0f, 1.0f});
            const Vec3 side = normalize(cross(face, along), {1.0f, 0.0f, 0.0f});
            const Vec3 up = cross(along, side);
            const float a = u * 2.0f * kPi;
            const float w = width * (start + (1.0f - start) * std::sin(std::min(1.0f, v * 2.2f) * kPi * 0.5f)) * (1.0f - (1.0f - tip) * std::pow(v, 3.2f));
            return at + side * (std::cos(a) * w) + up * (std::sin(a) * w * 0.34f);
        }, [&](float, float v) {
            const Color all = mix(root, color, step(0.0f, 0.45f, v));
            return ends ? mix(all, tips, step(0.25f, 0.95f, v)) : all;
        }, 7, static_cast<int>(points.size()) * 3 - 2);
    }
};

Vec3 onSkull(const Face& face, float around, float down, float lift) {
    const Vec3 d{std::sin(around) * std::sin(down), std::cos(down), std::cos(around) * std::sin(down)};
    const Vec3 at = face.skin(d);
    return kSkull + at + d * lift;
}

Color shadeOf(const Style& s, int i) {
    const Color light = mix(s.hair, kWhite, s.hair.r > 120 ? 0.10f : 0.09f);
    return i % 3 == 0 ? mix(s.hair, kInk, 0.22f) : i % 3 == 1 ? s.hair : light;
}

constexpr Vec3 kKnot{0.0f, 0.352f, -0.052f};

void hair(MeshBuilder& b, const Style& s, const Face& face) {
    b.material(Material::kHair);
    b.place(Mat4::identity());
    const Strand strand{b, s.tips};
    const auto away = [](Vec3 at) { return at - kSkull; };
    // A cap below everything. Its edge is the hair line.
    const auto line = [&](float a) {
        const float side = std::fabs(a);
        const float peak = 0.075f * bell(a, 0.13f) - 0.030f * bell(side - 0.42f, 0.16f);
        return side < 1.15f ? 1.015f + 0.080f * side * side + peak : side < 1.9f ? 1.12f + (side - 1.15f) * 1.15f : 1.98f + 0.16f * step(1.9f, 2.6f, side);
    };
    b.sheet([&](float u, float v) {
        const float a = (u * 2.0f - 1.0f) * kPi;
        return onSkull(face, a, line(a) * (1.0f - v), 0.0065f * step(0.0f, 0.10f, v) - 0.002f);
    }, [&](float, float v) { return mix(mix(skinOf(s), s.hair, 0.55f), mix(s.hair, kInk, 0.18f), step(0.0f, 0.06f, v)); }, 72, 18);

    // The upper half is combed back to the knot.
    const int swept = s.detail > 1 ? 40 : 22;
    for (int i = 0; i < swept; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(swept - 1) * 2.0f - 1.0f;
        const float a = t * 2.30f;
        const float from = line(a) - 0.012f + 0.03f * wild(i);
        std::vector<Vec3> path;
        const Vec3 start = onSkull(face, a, from, 0.001f);
        path.push_back(start);
        for (const float f : {0.22f, 0.48f, 0.74f}) {
            Vec3 d = normalize(mix(start - kSkull, (kKnot - kSkull) * 0.9f, f));
            const Vec3 skin = face.skin(d);
            path.push_back(kSkull + skin + d * (0.0095f + 0.006f * std::sin(f * kPi) + 0.002f * wild(i + 7)));
        }
        path.push_back(kKnot + Vec3{0.010f * std::sin(a), -0.006f, 0.008f * std::cos(a)});
        strand(path, 0.0125f + 0.002f * wild(i + 31), shadeOf(s, i), away, 0.70f, 0.10f);
    }
    // The lower half at the back, before it falls down as long hair.
    const int lower = s.detail > 1 ? 15 : 9;
    for (int i = 0; i < lower; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(lower - 1) * 2.0f - 1.0f;
        const float a = kPi + t * 1.18f;
        strand({onSkull(face, a, 1.00f, 0.004f), onSkull(face, a, 1.35f, 0.011f), onSkull(face, a, 1.75f, 0.013f),
                onSkull(face, a - t * 0.10f, 2.10f, 0.012f) + Vec3{0.0f, -0.018f, -0.004f}},
               0.0165f, shadeOf(s, i + 1), away, 0.35f);
    }
    // Knot of hair on top.
    b.paint(s.hair);
    if (s.woman) {
        for (const float side : {-1.0f, 1.0f}) {
            // Two high loops.
            std::vector<Vec3> loop;
            for (int k = 0; k <= 10; ++k) {
                const float a = static_cast<float>(k) / 10.0f * 2.0f * kPi;
                loop.push_back(kKnot + Vec3{side * (0.026f - 0.026f * std::cos(a)), 0.012f + 0.030f * std::sin(a * 0.5f) + 0.010f * std::sin(a), -0.004f + 0.012f * std::sin(a)});
            }
            b.tube(loop, [](float v) { return 0.0085f + 0.0045f * std::sin(v * kPi); }, 10);
        }
        b.ball(kKnot + Vec3{0.0f, 0.004f, 0.0f}, {0.022f, 0.018f, 0.022f}, 14, 10);
    } else {
        b.ball(kKnot + Vec3{0.0f, 0.014f, -0.002f}, {0.0215f, 0.0250f, 0.0215f}, 16, 12);
        for (int i = 0; i < 6; ++i) {
            const float a = static_cast<float>(i) / 6.0f * 2.0f * kPi;
            strand({kKnot + Vec3{std::sin(a) * 0.018f, 0.000f, std::cos(a) * 0.018f}, kKnot + Vec3{std::sin(a + 0.5f) * 0.024f, 0.014f, std::cos(a + 0.5f) * 0.024f},
                    kKnot + Vec3{std::sin(a + 1.0f) * 0.012f, 0.036f, std::cos(a + 1.0f) * 0.012f}},
                   0.010f, shadeOf(s, i), [](Vec3 at) { return at - kKnot; }, 0.4f);
        }
    }
    // Long locks in front of the ears, and fine strands that part over the forehead.
    const float reach = s.woman ? 0.30f : 0.25f;
    for (const float side : {-1.0f, 1.0f}) {
        for (int i = 0; i < 3; ++i) {
            const float k = static_cast<float>(i);
            const Vec3 root = onSkull(face, side * (0.98f + 0.13f * k), 0.93f + 0.06f * k, 0.004f);
            const Vec3 low{side * (0.074f + 0.004f * k), 0.115f, 0.052f - 0.014f * k};
            strand({root, onSkull(face, side * (1.12f + 0.12f * k), 1.36f, 0.010f), {side * (0.0830f - 0.001f * k), 0.170f, 0.044f - 0.012f * k}, low,
                    {side * (0.080f + 0.010f * k), 0.115f - reach * 0.55f, 0.074f - 0.010f * k},
                    {side * (0.074f + 0.006f * k), 0.115f - reach - 0.03f * wild(i + 3), 0.084f - 0.010f * k}},
                   0.0062f - 0.0012f * k, shadeOf(s, i + 1), [side](Vec3) { return Vec3{side * 0.7f, 0.0f, 0.7f}; }, 0.05f, 0.72f, true);
        }
        // They sweep to the side: short over the nose, long beside the cheek.
        const int fine = s.detail > 1 ? 9 : 5;
        for (int i = 0; i < fine; ++i) {
            const float k = static_cast<float>(i) / static_cast<float>(fine - 1);
            const float end = side * (0.034f + 0.050f * std::pow(k, 0.7f));
            const float fall = 0.034f - 0.012f * k - 0.062f * k * k + 0.006f * wild(i + 50);
            strand({onSkull(face, side * (0.03f + 0.10f * k), 0.72f + 0.02f * wild(i), 0.004f), onSkull(face, side * (0.20f + 0.34f * k), 0.74f, 0.019f),
                    onSkull(face, side * (0.48f + 0.44f * k), 0.98f, 0.018f), kSkull + Vec3{end, fall, 0.080f - 0.036f * k * k},
                    kSkull + Vec3{end * 1.06f + side * 0.006f, fall - 0.016f - 0.030f * k, 0.074f - 0.034f * k * k}},
                   0.0046f - 0.0008f * static_cast<float>(i % 3), shadeOf(s, i), [side](Vec3) { return Vec3{side * 0.25f, 0.25f, 1.0f}; }, 0.03f);
        }
    }

    // Jewels.
    b.material(Material::kMetal);
    b.paint(s.trim);
    if (s.woman) {
        const auto flower = [&](Vec3 at, float size, float turn) {
            b.place(Mat4::translation(at) * Mat4::rotationY(turn) * Mat4::rotationX(-0.30f));
            b.material(Material::kCloth);
            for (int layer = 0; layer < 2; ++layer) {
                for (int i = 0; i < 6; ++i) {
                    const float a = (static_cast<float>(i) + 0.5f * static_cast<float>(layer)) / 6.0f * 2.0f * kPi;
                    const float long_ = size * (layer == 0 ? 1.0f : 0.62f);
                    b.sheet([&](float u, float v) {
                        const float across = (u * 2.0f - 1.0f) * long_ * 0.36f * std::sin(std::pow(v, 0.75f) * kPi * 0.94f + 0.12f);
                        const float r = long_ * v;
                        return Vec3{std::cos(a) * r - std::sin(a) * across, std::sin(a) * r + std::cos(a) * across,
                                    0.004f * static_cast<float>(layer) + long_ * 0.45f * v * v};
                    }, [&](float, float v) { return mix(mix(s.accent, kWhite, 0.65f), s.accent, v * 0.8f); }, 4, 5, 0.0006f);
                }
            }
            b.material(Material::kMetal);
            b.paint(s.trim);
            b.ball({0.0f, 0.0f, 0.005f}, {size * 0.17f, size * 0.17f, size * 0.14f}, 10, 8);
        };
        flower({-0.052f, 0.322f, 0.028f}, 0.026f, -0.75f);
        flower({-0.066f, 0.298f, 0.004f}, 0.017f, -1.15f);
        flower({0.0f, 0.352f, -0.014f}, 0.019f, 0.0f);
        b.place(Mat4::identity());
        // Hanging pearls on the other side.
        for (int k = 0; k < 3; ++k) {
            const float x = 0.066f + 0.005f * static_cast<float>(k);
            const float z = 0.018f - 0.012f * static_cast<float>(k);
            b.tube({{x - 0.012f, 0.316f, z}, {x + 0.006f, 0.290f, z}, {x + 0.010f, 0.210f, z}}, [](float) { return 0.0007f; }, 4);
            for (int i = 0; i < 4; ++i) {
                b.ball({x + 0.010f, 0.272f - 0.020f * static_cast<float>(i), z}, {0.0032f, 0.0036f, 0.0032f}, 7, 6);
            }
        }
        b.tube({{0.020f, 0.330f, 0.010f}, {0.066f, 0.318f, 0.004f}}, [](float) { return 0.0026f; }, 7);
        for (const float side : {-1.0f, 1.0f}) {
            b.ball({0.0850f * side, 0.168f, 0.000f}, {0.0034f, 0.0060f, 0.0034f}, 8, 8);
        }
    } else {
        // A crown around the knot, held by a long pin.
        b.sheet([&](float u, float v) {
            const float a = u * 2.0f * kPi;
            const float tall = 0.016f + 0.024f * std::pow(std::max(0.0f, std::cos(a)), 6.0f) + 0.009f * std::pow(std::max(0.0f, std::cos(a * 2.5f)), 4.0f);
            const float r = 0.0265f + 0.004f * v;
            return kKnot + Vec3{std::sin(a) * r, -0.006f + tall * v, std::cos(a) * r - 0.002f};
        }, [&](float, float v) { return mix(mix(s.trim, kInk, 0.35f), s.trim, v); }, 60, 4, 0.0016f);
        b.cylinder(kKnot + Vec3{0.0f, -0.009f, -0.002f}, 0.006f, 0.0295f, 0.0285f, 28);
        b.tube({kKnot + Vec3{-0.064f, 0.012f, -0.004f}, kKnot + Vec3{0.064f, 0.012f, -0.004f}}, [](float) { return 0.0019f; }, 8);
        b.ball(kKnot + Vec3{-0.066f, 0.012f, -0.004f}, {0.0060f, 0.0050f, 0.0050f}, 10, 8);
        b.ball(kKnot + Vec3{0.066f, 0.012f, -0.004f}, {0.0040f, 0.0030f, 0.0030f}, 8, 6);
        b.material(Material::kFloor);
        b.paint(s.accent, 0.35f);
        b.ball(kKnot + Vec3{0.0f, 0.013f, 0.0275f}, {0.0052f, 0.0075f, 0.0036f}, 12, 10);
    }
}

// ---------------------------------------------------------------- clothes

struct Trunk {
    float wide;
    float deep;
    bool woman;

    // Point on the body, y from the waist (0) to the neck (0.47). a = 0 is the front.
    Vec3 at(float a, float y, float lift) const {
        const float t = std::clamp(y / 0.47f, 0.0f, 1.0f);
        // Waist, ribs, then the round of the shoulders.
        float w = woman ? 0.665f + 0.300f * step(0.0f, 0.74f, t) : 0.79f + 0.22f * step(0.0f, 0.75f, t);
        float d = woman ? 0.78f + 0.16f * step(0.0f, 0.6f, t) : 0.88f + 0.14f * step(0.0f, 0.65f, t);
        const float close = step(0.74f, 1.0f, t);
        w *= 1.0f - 0.66f * close * close - 0.08f * close;
        d *= 1.0f - 0.44f * close;
        const float s = std::sin(a);
        const float c = std::cos(a);
        // A little square, not a tube.
        const float square = 1.0f + 0.055f * std::pow(std::sin(a * 2.0f), 2.0f);
        Vec3 p{s * (wide * w * square + lift), y, c * (deep * d * square + lift)};
        if (c > 0.0f) {
            const float breast = woman ? 0.034f * bell(t - 0.60f, 0.115f) * (bell(s - 0.42f, 0.26f) + bell(s + 0.42f, 0.26f))
                                       : 0.010f * bell(t - 0.66f, 0.13f) * (bell(s - 0.42f, 0.30f) + bell(s + 0.42f, 0.30f));
            p.z += breast;
        } else {
            p.z += 0.008f * bell(s, 0.16f) * (1.0f - close);  // the line of the spine
        }
        return p;
    }
};

Trunk trunkOf(const Style& s) { return s.woman ? Trunk{0.160f, 0.106f, true} : Trunk{0.182f, 0.120f, false}; }

// A long narrow piece on the body. The path gives an angle and a height.
void band(MeshBuilder& b, const Trunk& trunk, const std::vector<Point2>& path, float width, float lift, const std::function<Color(float, float)>& color, int steps = 18) {
    const auto spans = static_cast<float>(path.size() - 1);
    const auto on = [&](float v) {
        const float t = std::clamp(v, 0.0f, 1.0f) * spans;
        const auto i = std::min(static_cast<std::size_t>(t), path.size() - 2);
        const float f = t - static_cast<float>(i);
        const Point2 p0 = path[i == 0 ? 0 : i - 1];
        const Point2 p1 = path[i];
        const Point2 p2 = path[i + 1];
        const Point2 p3 = path[std::min(i + 2, path.size() - 1)];
        const auto curve = [f](float q0, float q1, float q2, float q3) {
            return q1 + 0.5f * f * (q2 - q0 + f * (2.0f * q0 - 5.0f * q1 + 4.0f * q2 - q3 + f * (3.0f * (q1 - q2) + q3 - q0)));
        };
        return Point2{curve(p0.x, p1.x, p2.x, p3.x), curve(p0.y, p1.y, p2.y, p3.y)};
    };
    b.sheet([&](float u, float v) {
        const Point2 p = on(v);
        const Point2 q = on(std::min(1.0f, v + 0.02f));
        const Point2 r = on(std::max(0.0f, v - 0.02f));
        const float dx = (q.x - r.x) * trunk.wide;
        const float dy = q.y - r.y;
        const float size = std::max(0.0001f, std::hypot(dx, dy));
        const float away = (u - 0.5f) * width;
        // Rounded like a folded piece of cloth.
        const float round = lift * (0.45f + 0.55f * std::sin(u * kPi));
        return trunk.at(p.x + dy / size * away / trunk.wide, p.y - dx / size * away, round);
    }, color, 6, steps);
}

void robeChest(MeshBuilder& b, const Style& s) {
    const Trunk trunk = trunkOf(s);
    const Color deep = mix(s.cloth, kInk, 0.35f);
    b.place(Mat4::identity());
    b.material(Material::kCloth);
    // Skin at the neck, then the robe with an open front like a V.
    const float low = s.woman ? 0.330f : 0.335f;
    const auto opening = [low](float a) { return low + 0.42f * std::pow(std::fabs(a), 1.15f); };
    b.sheet([&](float u, float v) {
        const float a = (u * 2.0f - 1.0f) * kPi;
        const float top = std::fabs(a) < 0.45f ? std::min(0.462f, opening(a)) : 0.462f;
        const float y = -0.020f + (top + 0.020f) * v;
        const float fold = 0.0035f * std::sin(a * 9.0f + y * 22.0f) * (1.0f - step(0.0f, 0.22f, y));
        return trunk.at(a, y, 0.004f + fold);
    }, [&](float u, float v) {
        const float a = (u * 2.0f - 1.0f) * kPi;
        // Cloth gets darker to the sides, like a dyed gown.
        return mix(s.cloth, deep, 0.55f * std::pow(std::fabs(std::sin(a)), 3.0f) + 0.20f * (1.0f - v));
    }, 56, 22);
    b.material(Material::kSkin);
    b.sheet([&](float u, float v) { return trunk.at((u * 2.0f - 1.0f) * 0.62f, 0.290f + 0.185f * v, 0.000f); }, [&](float, float) { return skinOf(s); }, 14, 10);
    b.material(Material::kCloth);
    // Three collars that cross over the chest: white below, then color, then the edge of gold.
    struct Layer { float width; float shift; float lift; Color color; };
    const Layer layers[] = {{0.030f, -0.016f, 0.0050f, s.inner}, {0.034f, 0.006f, 0.0085f, s.accent}, {0.0065f, 0.024f, 0.0120f, s.trim}, {0.0045f, -0.010f, 0.0115f, s.trim}};
    for (const float side : {-1.0f, 1.0f}) {
        // The right side ends below the left one.
        const float end = side > 0.0f ? -0.70f : -0.10f;
        const float under = side > 0.0f ? 0.060f : 0.265f;
        for (const Layer& layer : layers) {
            const float x = layer.shift / trunk.wide;
            const float over = side > 0.0f ? 0.0030f : 0.0f;
            band(b, trunk,
                 {{side * (2.6f + x), 0.462f}, {side * (1.55f + x), 0.468f}, {side * (0.72f + x), 0.452f}, {side * (0.36f + x), 0.395f - layer.shift * 0.5f},
                  {side * (0.02f + x), 0.300f - layer.shift}, {side * (0.5f * (0.02f + end) + x), 0.5f * (0.300f + under) - layer.shift}, {side * (end + x), under - layer.shift}},
                 layer.width, layer.lift + over, [&](float u, float) {
                     const float edge = std::fabs(u * 2.0f - 1.0f);
                     return layer.width > 0.02f ? mix(layer.color, kInk, 0.18f * edge * edge) : layer.color;
                 }, 30);
        }
    }
    // Woven pattern on the back: a round crest.
    b.material(Material::kMetal);
    for (int ring = 0; ring < 2; ++ring) {
        const float r = 0.052f - 0.013f * static_cast<float>(ring);
        b.sheet([&](float u, float v) {
            const float a = u * 2.0f * kPi;
            const float size = r + 0.0026f * v + 0.004f * std::sin(a * 8.0f) * static_cast<float>(ring);
            return trunk.at(kPi + std::cos(a) * size / trunk.wide, 0.270f + std::sin(a) * size, 0.0075f);
        }, [&](float, float) { return s.trim; }, 48, 1);
    }
}

void coatChest(MeshBuilder& b, const Style& s) {
    const Trunk trunk = trunkOf(s);
    const Color deep = mix(s.accent, kInk, 0.45f);
    b.place(Mat4::identity());
    b.material(Material::kCloth);
    b.sheet([&](float u, float v) {
        const float a = (u * 2.0f - 1.0f) * kPi;
        const float top = std::fabs(a) < 0.42f ? 0.300f + 0.38f * std::fabs(a) : 0.462f;
        return trunk.at(a, -0.020f + (top + 0.020f) * v, 0.006f);
    }, [&](float u, float) { return mix(s.cloth, deep, 0.18f * std::pow(std::fabs(std::sin((u * 2.0f - 1.0f) * kPi)), 4.0f)); }, 56, 20);
    b.sheet([&](float u, float v) { return trunk.at((u * 2.0f - 1.0f) * 0.62f, 0.255f + 0.150f * v, 0.002f); }, [](float, float) { return rgb(0x18171C); }, 14, 8);
    b.material(Material::kSkin);
    b.sheet([&](float u, float v) { return trunk.at((u * 2.0f - 1.0f) * 0.34f * (0.15f + 0.85f * v), 0.345f + 0.125f * v, 0.005f); }, [&](float, float) { return skinOf(s); }, 10, 8);
    for (const float side : {-1.0f, 1.0f}) {
        b.material(Material::kCloth);
        const auto lapel = [&](float width, float shift, float lift, Color color) {
            const float x = shift / trunk.wide;
            band(b, trunk, {{side * (2.7f + x), 0.468f}, {side * (1.5f + x), 0.470f}, {side * (0.70f + x), 0.448f}, {side * (0.42f + x), 0.380f}, {side * (0.10f + x), 0.262f}, {side * (0.02f + x), 0.150f}},
                 width, lift, [color](float, float) { return color; }, 26);
        };
        lapel(0.058f, 0.018f, 0.0100f, deep);
        lapel(0.0050f, 0.046f, 0.0135f, s.trim);
        b.material(Material::kMetal);
        b.paint(s.trim);
        for (int i = 0; i < 4; ++i) {
            const Vec3 at = trunk.at(0.42f * side, 0.225f - 0.052f * static_cast<float>(i), 0.009f);
            b.ball(at, {0.0085f, 0.0085f, 0.0055f}, 10, 8);
        }
    }
    b.material(Material::kMetal);
    b.paint(s.trim);
    for (int k = 0; k < 4; ++k) {
        const float a = static_cast<float>(k) * kPi * 0.5f;
        const auto at = [](float turn, float r) { return Point2{std::sin(turn) * r, std::cos(turn) * r}; };
        b.place(Mat4::translation({0.0f, 0.285f, -0.1330f}) * Mat4::rotationY(kPi));
        b.plate({{0.0f, 0.0f}, at(a + 0.7854f, 0.016f), at(a, k % 2 == 0 ? 0.072f : 0.046f), at(a - 0.7854f, 0.016f)}, 0.007f);
    }
    b.place(Mat4::identity());
}

// Simple round body of cloth from one height to another.
void sleeve(MeshBuilder& b, float top, float bottom, const std::function<float(float)>& radius, const std::function<Color(float)>& color, float folds, float depth = 1.05f, float cap = 0.0f) {
    b.sheet([&](float u, float v) {
        const float a = u * 2.0f * kPi;
        const float y = bottom + (top - bottom) * v;
        const float close = cap > 0.0f && v > 1.0f - cap ? std::sqrt(std::max(0.0f, 1.0f - std::pow((v - 1.0f + cap) / cap, 2.0f))) : 1.0f;
        const float r = close * radius(v) * (1.0f + folds * std::sin(a * 5.0f + v * 11.0f) * (1.0f - v) + folds * 0.7f * std::sin(v * 26.0f + a * 2.0f));
        return Vec3{std::sin(a) * r, y, std::cos(a) * r * depth};
    }, [&](float, float v) { return color(v); }, 24, 20);
}

void hand(MeshBuilder& b, const Style& s) {
    const float k = s.woman ? 0.88f : 1.0f;
    b.material(Material::kSkin);
    b.paint(skinOf(s));
    b.cylinder({0.0f, -0.262f, 0.0f}, 0.050f, 0.0215f * k, 0.0245f * k, 14);
    b.ball({0.0f, -0.280f, 0.003f}, {0.0175f * k, 0.040f, 0.0330f * k}, 14, 10);
    for (int i = 0; i < 4; ++i) {
        const float z = 0.0265f - static_cast<float>(i) * 0.0160f;
        const float low = i == 0 || i == 3 ? 0.005f : 0.0f;
        b.tube({{0.004f, -0.304f + low, z}, {0.000f, -0.326f + low, z}, {-0.015f, -0.335f + low, z}, {-0.027f, -0.324f + low, z}, {-0.028f, -0.308f + low, z}},
               [k](float v) { return (0.0078f - 0.0018f * v) * k; }, 8);
    }
    b.tube({{-0.004f, -0.266f, 0.028f}, {-0.014f, -0.286f, 0.040f}, {-0.026f, -0.304f, 0.036f}}, [k](float v) { return (0.0090f - 0.0024f * v) * k; }, 8);
}

}  // namespace

Style styleOf(const Item& outfit, const Item* hair) {
    Style s;
    s.cloth = outfit.main;
    s.accent = outfit.accent;
    const std::string_view id = outfit.id;
    const Color silver = rgb(0xD9DCE2);
    if (id == "crimson") {
        s.inner = rgb(0xD8D0C4);
    } else if (id == "azure") {
        s.hair = silver;
        s.trim = rgb(0xC4CCD6);
    } else if (id == "jade") {
        s.woman = true;
    } else if (id == "ink") {
        s.hair = rgb(0x1C1626);
        s.inner = rgb(0x2C2838);
        s.trim = rgb(0xA8A2B8);
    } else if (id == "sakura") {
        s.woman = true;
        s.hair = rgb(0x2E1E1C);
    } else if (id == "gold") {
        s.trim = rgb(0xE0B04A);
        s.inner = rgb(0xF0E6D0);
    } else if (id == "captain") {
        s.clothes = Style::Clothes::kCoat;
        s.hair = silver;
    } else if (id == "snow") {
        s.hair = rgb(0xE6E8EC);
        s.trim = rgb(0xB8C6D4);
        s.inner = rgb(0xF6F8FA);
    } else if (id == "lotus") {
        s.woman = true;
        s.hair = rgb(0x17131A);
    } else if (id == "phoenix") {
        s.woman = true;
        s.trim = rgb(0xE8B84C);
    }
    s.tips = s.hair;
    if (hair != nullptr && std::string_view(hair->id) != "own") {
        s.hair = hair->main;
        s.tips = hair->accent;
    }
    return s;
}

void head(MeshBuilder& b, const Style& s) {
    const Face face{s.woman};
    skull(b, s, face);
    eyes(b, s, face);
    hair(b, s, face);
    b.place(Mat4::identity());
}

void longHair(MeshBuilder& b, const Style& s) {
    b.material(Material::kHair);
    b.place(Mat4::identity());
    const Strand strand{b, s.tips};
    const float length = s.woman ? 0.66f : 0.56f;
    const auto back = [](Vec3 at) { return Vec3{at.x * 5.0f, 0.0f, -1.0f}; };
    const int count = s.detail > 1 ? 26 : 14;
    for (int i = 0; i < count; ++i) {
        // Two layers, the outer one covers the gaps of the inner one.
        const float layer = static_cast<float>(i % 2);
        const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(count) * 2.0f - 1.0f;
        const float x = 0.066f * t;
        const float round = -0.030f * (1.0f - t * t);
        const float end = length * (0.86f + 0.20f * (1.0f - std::fabs(t)) + 0.10f * wild(i));
        const float drift = 0.014f * wild(i + 9);
        strand({{x * 0.90f, -0.020f, 0.012f + round * 0.8f - layer * 0.006f}, {x, -0.110f, 0.000f + round - layer * 0.007f},
                {x * 1.02f + drift, -0.110f - end * 0.32f, 0.004f + round * 1.1f - layer * 0.008f},
                {x * 1.12f - drift, -0.110f - end * 0.66f, -0.006f + round * 0.9f - layer * 0.006f}, {x * 1.05f + drift * 2.0f, -0.110f - end, -0.016f + round * 0.4f}},
               0.0150f + 0.003f * wild(i + 4), shadeOf(s, i + i / 2), back, 0.05f, 0.72f, true);
    }
    // The tail that falls from the knot over it.
    const Vec3 knot = kKnot - kHairRoot;
    const int tail = s.woman ? 0 : (s.detail > 1 ? 9 : 5);
    for (int i = 0; i < tail; ++i) {
        const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(tail) * 2.0f - 1.0f;
        strand({knot + Vec3{0.008f * t, 0.018f, -0.006f}, knot + Vec3{0.016f * t, 0.016f, -0.040f}, {0.022f * t, 0.030f, -0.066f}, {0.030f * t, -0.120f, -0.058f},
                {0.034f * t + 0.01f * wild(i), -0.300f, -0.054f}, {0.026f * t, -0.430f - 0.05f * wild(i + 2), -0.060f}},
               0.0100f, shadeOf(s, i), [](Vec3 at) { return Vec3{at.x * 6.0f, 0.4f, -1.0f}; }, 0.05f, 0.72f, true);
    }
}

void ribbon(MeshBuilder& b, const Style& s) {
    // Silk that starts at the origin and flies along +z.
    b.material(Material::kCloth);
    b.place(Mat4::identity());
    b.sheet([](float u, float v) {
        const float half = 0.009f + 0.007f * v;
        return Vec3{(u * 2.0f - 1.0f) * half, 0.022f * std::sin(v * 7.5f) * v, 0.46f * v + 0.016f * v * std::fabs(u * 2.0f - 1.0f)};
    }, [&](float, float v) { return mix(s.accent, mix(s.accent, kWhite, 0.35f), v); }, 4, 22, 0.0008f);
}

void chest(MeshBuilder& b, const Style& s) {
    s.clothes == Style::Clothes::kCoat ? coatChest(b, s) : robeChest(b, s);
}

void hips(MeshBuilder& b, const Style& s) {
    const Trunk trunk = trunkOf(s);
    b.place(Mat4::identity());
    b.material(Material::kCloth);
    b.paint(rgb(0x1A181C));
    b.ball({0.0f, -0.045f, 0.0f}, {trunk.wide * 0.90f, 0.100f, trunk.deep * 0.98f}, 24, 14);
    // A wide sash with gold lines, a plate of jade in front and a cord with a tassel.
    const bool coat = s.clothes == Style::Clothes::kCoat;
    const float high = coat ? 0.050f : 0.092f;
    b.sheet([&](float u, float v) {
        const float a = (u * 2.0f - 1.0f) * kPi;
        Vec3 p = trunk.at(a, 0.0f, 0.0125f + 0.0025f * std::sin(v * kPi));
        p.y = -0.012f + high * v;
        return p;
    }, [&](float u, float v) {
        const float edge = std::fabs(v * 2.0f - 1.0f);
        const float weave = bell(std::remainder(u * 26.0f, 1.0f), 0.10f) * bell(v - 0.5f, 0.14f);
        return edge > 0.84f ? s.trim : mix(mix(s.accent, kInk, coat ? 0.35f : 0.10f), s.trim, weave * 0.7f);
    }, 64, 10);
    b.material(Material::kMetal);
    b.paint(s.trim);
    const float front = trunk.at(0.0f, 0.0f, 0.0f).z;
    b.place(Mat4::translation({0.0f, -0.012f + high * 0.5f, front + 0.016f}));
    b.ball({}, {0.036f, high * 0.52f, 0.010f}, 20, 12);
    b.material(Material::kFloor);
    b.paint(coat ? s.accent : mix(s.accent, rgb(0xBFE6D2), 0.45f), 0.10f);
    b.ball({0.0f, 0.0f, 0.006f}, {0.024f, high * 0.36f, 0.009f}, 18, 12);
    if (coat) {
        return;
    }
    const float x = -trunk.wide * 0.52f;
    b.place(Mat4::translation({x, -0.020f, front * 0.80f + 0.022f}));
    b.material(Material::kCloth);
    b.paint(s.accent);
    b.tube({{0.0f, 0.030f, 0.0f}, {0.002f, -0.030f, 0.004f}, {0.0f, -0.070f, 0.004f}}, [](float) { return 0.0024f; }, 6);
    b.material(Material::kFloor);
    b.paint(rgb(0x9CCFB4), 0.10f);
    b.sheet([](float u, float v) {
        const float a = u * 2.0f * kPi;
        const float c = v * 2.0f * kPi;
        const float r = 0.0170f + 0.0060f * std::cos(c);
        return Vec3{std::cos(a) * r, -0.092f + std::sin(a) * r, 0.004f + 0.0042f * std::sin(c)};
    }, [](float, float) { return rgb(0x9CCFB4); }, 24, 10, 0.0f, 0.10f);
    b.material(Material::kCloth);
    b.paint(s.trim);
    b.ball({0.0f, -0.119f, 0.004f}, {0.0065f, 0.0070f, 0.0065f}, 10, 8);
    for (int i = 0; i < 9; ++i) {
        const float a = static_cast<float>(i) * 2.4f;
        const float r = 0.0022f * std::sqrt(static_cast<float>(i));
        b.paint(mix(s.accent, kInk, 0.10f * static_cast<float>(i % 3)));
        b.tube({{std::cos(a) * r, -0.122f, 0.004f + std::sin(a) * r}, {std::cos(a) * r * 1.5f, -0.205f, 0.004f + std::sin(a) * r * 1.5f}}, [](float v) { return 0.0024f - 0.0008f * v; }, 5);
    }
    b.place(Mat4::identity());
}

void upperArm(MeshBuilder& b, const Style& s, const Mat4& mirror) {
    const bool coat = s.clothes == Style::Clothes::kCoat;
    const float k = s.woman ? 0.82f : 1.0f;
    b.place(mirror);
    b.material(Material::kCloth);
    const Color deep = mix(s.cloth, kInk, 0.30f);
    b.paint(s.cloth);
    b.ball({-0.012f, -0.012f, 0.0f}, {0.055f * k, 0.056f, 0.060f * k}, 18, 12);
    if (!coat && s.woman) {
        // Wide silk sleeve, open below the elbow.
        sleeve(b, 0.046f, -0.330f, [](float v) { return 0.053f + 0.050f * std::pow(1.0f - v, 1.7f); },
               [&](float v) { return v < 0.07f ? s.trim : mix(mix(s.accent, kWhite, 0.25f), s.cloth, step(0.05f, 0.55f, v)); }, 0.030f, 1.08f, 0.15f);
    } else {
        sleeve(b, 0.050f, -0.300f, [&](float v) { return (0.047f + 0.012f * std::sin(v * 2.4f)) * k; }, [&](float v) { return mix(deep, s.cloth, step(0.0f, 0.6f, v)); }, 0.024f, 1.05f, 0.16f);
    }
    if (s.woman) {
        // A silk band around the arm.
        b.material(Material::kMetal);
        b.paint(s.trim);
        b.cylinder({0.0f, -0.110f, 0.0f}, 0.010f, 0.0625f, 0.0625f, 22);
        return;
    }
    if (coat) {
        b.material(Material::kMetal);
        b.place(mirror * Mat4::translation({0.018f, 0.052f, 0.0f}) * Mat4::rotationZ(-0.42f));
        b.paint(s.trim);
        b.box({0.0f, 0.0f, 0.0f}, {0.112f, 0.014f, 0.100f}, 0.92f, 0.92f);
        b.paint(mix(s.accent, kInk, 0.45f));
        b.box({0.0f, 0.008f, 0.0f}, {0.092f, 0.010f, 0.080f});
        b.paint(s.trim);
        for (int i = 0; i < 9; ++i) {
            b.tube({{0.050f, 0.0f, -0.044f + 0.011f * static_cast<float>(i)}, {0.058f, -0.016f, -0.044f + 0.011f * static_cast<float>(i)}, {0.057f, -0.050f, -0.044f + 0.011f * static_cast<float>(i)}},
                   [](float) { return 0.0042f; }, 6);
        }
        b.place(mirror);
        return;
    }
    // Three plates of armor over the shoulder, each with a gold edge.
    b.material(Material::kMetal);
    const Color steel = mix(s.accent, rgb(0x2A2428), 0.58f);
    for (int i = 0; i < 3; ++i) {
        const float k2 = static_cast<float>(i);
        b.sheet([&](float u, float v) {
            const float a = kPi * 0.5f - (u * 2.0f - 1.0f) * (1.28f - 0.14f * k2);
            const float c = 0.20f + 1.18f * v;
            const float r = 0.078f - 0.003f * k2 + 0.008f * v;
            const float hang = 0.034f * k2;
            const float peak = 0.016f * bell(u - 0.5f, 0.16f) * v;
            return Vec3{std::sin(a) * std::sin(c) * r * 1.02f - 0.008f, std::cos(c) * r * 0.95f - hang - peak - 0.006f, std::cos(a) * std::sin(c) * r * 1.02f};
        }, [&](float u, float v) {
            const float edge = std::max(v, std::fabs(u * 2.0f - 1.0f) * 1.02f);
            const float line = bell(std::remainder(u * 7.0f, 1.0f), 0.06f) * step(0.2f, 0.6f, v);
            return edge > 0.86f ? s.trim : mix(steel, s.trim, line * 0.5f);
        }, 26, 8, 0.0030f);
    }
}

void forearm(MeshBuilder& b, const Style& s, const Mat4& mirror) {
    b.place(mirror);
    b.material(Material::kCloth);
    if (s.clothes == Style::Clothes::kCoat) {
        const Color deep = mix(s.accent, kInk, 0.45f);
        b.paint(s.cloth);
        b.ball({}, {0.045f, 0.043f, 0.047f}, 16, 10);
        sleeve(b, 0.0f, -0.190f, [](float v) { return 0.044f + 0.003f * v; }, [&](float) { return s.cloth; }, 0.012f);
        b.cylinder({0.0f, -0.232f, 0.0f}, 0.060f, 0.0510f, 0.0495f, 22);
        b.paint(deep);
        b.cylinder({0.0f, -0.236f, 0.0f}, 0.050f, 0.0525f, 0.0515f, 22);
        b.material(Material::kMetal);
        b.paint(s.trim);
        b.cylinder({0.0f, -0.190f, 0.0f}, 0.006f, 0.0535f, 0.0535f, 22);
    } else if (s.woman) {
        b.paint(s.inner);
        b.ball({}, {0.036f, 0.036f, 0.037f}, 14, 10);
        sleeve(b, 0.0f, -0.235f, [](float v) { return 0.0255f + 0.0105f * v; }, [&](float v) { return mix(s.accent, s.inner, step(0.25f, 0.6f, v)); }, 0.010f);
        b.material(Material::kMetal);
        b.paint(s.trim);
        for (const float y : {-0.232f, -0.215f, -0.135f}) {
            b.cylinder({0.0f, y, 0.0f}, 0.0055f, 0.0285f + 0.030f * (y + 0.235f), 0.0285f + 0.030f * (y + 0.235f), 20);
        }
    } else {
        // The sleeve is gathered into a guard of leather and gold.
        b.paint(s.cloth);
        b.ball({}, {0.045f, 0.043f, 0.047f}, 16, 10);
        sleeve(b, 0.0f, -0.105f, [](float v) { return 0.034f + 0.013f * std::sin(std::min(1.0f, v * 1.4f) * kPi * 0.5f); },
               [&](float v) { return mix(mix(s.cloth, kInk, 0.3f), s.cloth, v); }, 0.040f);
        b.material(Material::kMetal);
        const Color guard = mix(s.accent, rgb(0x241E20), 0.60f);
        b.sheet([&](float u, float v) {
            const float a = u * 2.0f * kPi;
            const float r = 0.0305f + 0.0115f * v + 0.0030f * bell(std::remainder(a - kPi * 0.5f, 2.0f * kPi), 0.5f);
            return Vec3{std::sin(a) * r, -0.245f + 0.155f * v, std::cos(a) * r * 1.04f};
        }, [&](float u, float v) {
            const float edge = std::fabs(v * 2.0f - 1.0f);
            const float vine = bell(std::remainder(u * 5.0f + 0.35f * std::sin(v * 14.0f), 1.0f), 0.055f);
            return edge > 0.86f || std::fabs(v - 0.42f) < 0.022f ? s.trim : mix(guard, s.trim, vine * 0.6f);
        }, 30, 24);
    }
    hand(b, s);
    b.place(mirror);
}

void thigh(MeshBuilder& b, const Style& s) {
    const float k = s.woman ? 0.86f : 1.0f;
    const Color cloth = s.clothes == Style::Clothes::kCoat ? rgb(0x17171C) : s.woman ? s.inner : mix(s.cloth, rgb(0x141216), 0.72f);
    b.material(Material::kCloth);
    b.paint(cloth);
    b.ball({0.0f, -0.030f, 0.0f}, {0.088f * k, 0.090f, 0.094f * k}, 18, 12);
    sleeve(b, -0.010f, -0.455f, [k](float v) { return (0.060f + 0.030f * std::pow(v, 0.8f)) * k; }, [cloth](float v) { return mix(mix(cloth, kInk, 0.15f), cloth, v); }, 0.016f);
}

void shin(MeshBuilder& b, const Style& s) {
    const float k = s.woman ? 0.84f : 1.0f;
    const Color leather = s.woman ? mix(s.accent, rgb(0xE8E0DC), 0.35f) : kLeather;
    b.material(Material::kFloor);
    // A tall boot that follows the calf.
    b.paint(leather);
    b.ball({0.0f, 0.004f, 0.002f}, {0.061f * k, 0.060f, 0.062f * k}, 18, 12);
    b.sheet([&](float u, float v) {
        const float a = u * 2.0f * kPi;
        const float y = -0.392f + 0.395f * v;
        const float calf = 0.0150f * bell(v - 0.66f, 0.20f) * (0.6f - 0.6f * std::cos(a));
        const float wrinkle = 0.0022f * std::sin(v * 60.0f + std::sin(a) * 2.0f) * bell(v - 0.10f, 0.09f);
        const float r = (0.0405f + 0.0185f * v + calf + wrinkle) * k;
        return Vec3{std::sin(a) * r, y, std::cos(a) * r - 0.006f * std::sin(v * kPi)};
    }, [&](float, float v) { return mix(mix(leather, kInk, 0.35f), leather, v); }, 26, 22);
    b.material(Material::kMetal);
    b.paint(s.trim);
    b.cylinder({0.0f, -0.052f, 0.0f}, 0.009f, 0.0655f * k, 0.0665f * k, 26);
    b.cylinder({0.0f, -0.330f, 0.0f}, 0.007f, 0.0470f * k, 0.0475f * k, 24);
    // Knee guard.
    if (!s.woman) {
        const Color steel = mix(s.accent, rgb(0x2A2428), 0.55f);
        b.sheet([&](float u, float v) {
            const float a = (u * 2.0f - 1.0f) * 1.10f * std::sin(0.35f + v * 2.45f);
            const float y = -0.165f + 0.200f * v;
            return Vec3{std::sin(a) * 0.0700f, y, std::cos(a) * 0.0730f + 0.004f * std::sin(v * kPi)};
        }, [&](float u, float v) { return std::max(std::fabs(u * 2.0f - 1.0f), std::fabs(v * 2.0f - 1.0f)) > 0.84f ? s.trim : steel; }, 18, 12, 0.0025f);
    }
}

void foot(MeshBuilder& b, const Style& s, const Mat4& mirror) {
    const float k = s.woman ? 0.86f : 1.0f;
    const Color leather = s.woman ? mix(s.accent, rgb(0xE8E0DC), 0.35f) : kLeather;
    b.place(mirror);
    b.material(Material::kFloor);
    b.paint(leather);
    b.ball({0.0f, -0.014f, -0.004f}, {0.0430f * k, 0.0500f, 0.0470f * k}, 18, 12);
    // Shoe with a slightly raised tip. The sole is 0.092 below the ankle.
    b.ball({0.0f, -0.058f, 0.040f}, {0.0440f * k, 0.0400f, 0.1120f * k}, 24, 16, true, [](Vec3 p) {
        if (p.y > 0.0f) {
            p.y *= 1.0f - 0.42f * std::max(0.0f, p.z);
        }
        p.x *= 1.0f - 0.18f * std::max(0.0f, p.z) * std::max(0.0f, p.z) + 0.10f * std::sin(p.z * 2.0f);
        p.y = std::max(p.y, -0.58f) + 0.20f * std::pow(std::max(0.0f, p.z), 4.0f);
        return p;
    });
    std::vector<Point2> outline;
    for (int i = 0; i < 26; ++i) {
        const float a = static_cast<float>(i) / 26.0f * 2.0f * kPi;
        const float along = std::sin(a);
        outline.push_back({std::cos(a) * (0.0420f + 0.0055f * along) * k, -(0.040f + along * 0.1130f * k)});
    }
    b.place(mirror * Mat4::translation({0.0f, -0.0850f, 0.0f}) * Mat4::rotationX(-kPi * 0.5f));
    b.material(Material::kCloth);
    b.paint(s.woman ? s.trim : rgb(0x121014));
    b.plate(outline, 0.014f);
    b.place(mirror);
}

void skirt(MeshBuilder& b, const Style& s, float from, float to, float length) {
    const Trunk trunk = trunkOf(s);
    const bool coat = s.clothes == Style::Clothes::kCoat;
    const Vec3 side = trunk.at(kPi * 0.5f, 0.0f, 0.0f);
    const Vec3 front = trunk.at(0.0f, 0.0f, 0.0f);
    const float flare = s.woman ? 0.95f : coat ? 0.55f : 0.72f;
    b.place(Mat4::identity());
    b.material(Material::kCloth);
    const auto at = [&](float u, float v, float lift) {
        const float a = from + (to - from) * u;
        // Deep soft folds that open towards the hem.
        const float fold = 0.012f * std::sin(a * 10.0f) * std::pow(v, 0.8f);
        // Over the hips first, then wider to the hem.
        const float hip = 1.0f - std::exp(-v * 15.0f);
        const float wide = 1.0f + flare * std::pow(v, 1.15f) * 0.85f;
        const float x = side.x + (0.198f - side.x) * hip;
        const float z = front.z + (0.146f - front.z) * hip;
        const float down = length * (1.0f - 0.07f * std::fabs(u - 0.5f));
        const float over = lift + (from < 0.0f && to > 0.5f ? 0.006f : 0.0f);
        return Vec3{std::sin(a) * (x * wide + fold + over), 0.030f - down * v, std::cos(a) * (z * wide + 0.02f * v + fold + over)};
    };
    const Color hem = coat ? mix(s.cloth, s.accent, 0.60f) : mix(s.cloth, s.accent, s.woman ? 0.75f : 0.55f);
    b.sheet([&](float u, float v) { return at(1.0f - u, v, 0.0f); }, [&](float u, float v) {
        const float a = from + (to - from) * (1.0f - u);
        const float shade = 0.22f * (0.5f - 0.5f * std::sin(a * 10.0f)) * v;
        return mix(mix(s.cloth, hem, step(0.40f, 1.0f, v)), kInk, shade);
    }, 26, 14, 0.004f);
    // Gold along the open edges and the hem.
    b.material(Material::kMetal);
    for (const float u : {0.0f, 1.0f}) {
        const float edge = std::fabs(from + (to - from) * u);
        if (edge > 1.0f && edge < 2.5f) {
            continue;  // hidden below the next part
        }
        std::vector<Vec3> line;
        for (int i = 0; i <= 8; ++i) {
            line.push_back(at(u, static_cast<float>(i) / 8.0f, 0.001f));
        }
        b.paint(s.trim);
        b.tube(line, [](float) { return 0.0034f; }, 5);
    }
    b.sheet([&](float u, float v) { return at(1.0f - u, 0.955f + 0.030f * v, 0.0025f); }, [&](float, float) { return s.trim; }, 22, 1);
    b.sheet([&](float u, float v) { return at(1.0f - u, 0.905f + 0.008f * v, 0.0025f); }, [&](float, float) { return s.trim; }, 22, 1);
    if (!coat && from < -0.10f) {
        // A long panel hangs from the belt in front, with diamonds of gold thread.
        const auto panel = [&](float u, float v, float lift) {
            const float a = (u * 2.0f - 1.0f) * (0.30f - 0.06f * v);
            const float point = 0.05f * (1.0f - std::fabs(u * 2.0f - 1.0f)) * v;
            const Vec3 below = at(std::clamp((a - from) / (to - from), 0.0f, 1.0f), 0.80f * v, lift);
            return Vec3{below.x, below.y - point, below.z};
        };
        b.material(Material::kCloth);
        b.sheet([&](float u, float v) { return panel(u, 1.0f - v, 0.013f); }, [&](float u, float v) {
            const float side2 = std::fabs(u * 2.0f - 1.0f);
            const float row = std::fabs(std::remainder(v * 7.0f, 1.0f)) * 2.0f;
            const float diamond = std::fabs(row + side2 * 1.25f - 0.62f);
            const bool gold = side2 > 0.86f || v < 0.035f || diamond < 0.085f || (row < 0.14f && side2 < 0.12f);
            return gold ? s.trim : mix(s.accent, kInk, 0.28f + 0.22f * v);
        }, 56, 100, 0.002f);
    }
}

}  // namespace totoyo::body
