// The head: one smooth surface. What is painted on it comes from the face pictures.
#include <algorithm>
#include <cmath>

#include "character/character_parts.h"

namespace totoyo::character {
namespace {

constexpr float kPi = 3.14159265f;
constexpr Vec3 kSkull{0.0f, 0.212f, 0.004f};

// Slices through the head from below the chin to the crown.
struct Slice {
    float y;      // of the front
    float wide;   // half of the width
    float front;
    float back;
    float rise;   // how much higher the sides are: the line of the jaw
};
constexpr Slice kWoman[] = {
    {-0.0740f, 0.0340f, 0.0240f, -0.030f, 0.0100f}, {-0.0890f, 0.0330f, 0.0520f, -0.032f, 0.0160f}, {-0.0965f, 0.0265f, 0.0690f, -0.034f, 0.0130f},
    {-0.0975f, 0.0270f, 0.0755f, -0.036f, 0.0135f}, {-0.0930f, 0.0355f, 0.0805f, -0.038f, 0.0180f}, {-0.0840f, 0.0455f, 0.0825f, -0.041f, 0.0195f},
    {-0.0720f, 0.0545f, 0.0830f, -0.046f, 0.0175f}, {-0.0580f, 0.0605f, 0.0838f, -0.054f, 0.0135f}, {-0.0410f, 0.0655f, 0.0842f, -0.066f, 0.0075f},
    {-0.0220f, 0.0695f, 0.0850f, -0.079f, 0.0025f}, {0.0000f, 0.0725f, 0.0855f, -0.089f, 0.0f},     {0.0220f, 0.0745f, 0.0882f, -0.095f, 0.0f},
    {0.0420f, 0.0752f, 0.0888f, -0.097f, 0.0f},     {0.0620f, 0.0735f, 0.0848f, -0.093f, 0.0f},     {0.0820f, 0.0670f, 0.0745f, -0.081f, 0.0f},
    {0.1010f, 0.0530f, 0.0560f, -0.060f, 0.0f},     {0.1150f, 0.0320f, 0.0320f, -0.034f, 0.0f},     {0.1220f, 0.0010f, 0.0010f, -0.001f, 0.0f}};
constexpr int kSlices = 18;

Slice sliceAt(float v, bool woman) {
    const float t = std::clamp(v, 0.0f, 1.0f) * static_cast<float>(kSlices - 1);
    const int i = std::min(static_cast<int>(t), kSlices - 2);
    const float f = t - static_cast<float>(i);
    const auto pick = [&](float Slice::*part) {
        const auto at = [&](int k) { return kWoman[std::clamp(k, 0, kSlices - 1)].*part; };
        const float p0 = at(i - 1);
        const float p1 = at(i);
        const float p2 = at(i + 1);
        const float p3 = at(i + 2);
        return p1 + 0.5f * f * (p2 - p0 + f * (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3 + f * (3.0f * (p1 - p2) + p3 - p0)));
    };
    Slice s{pick(&Slice::y), pick(&Slice::wide), pick(&Slice::front), pick(&Slice::back), pick(&Slice::rise)};
    if (!woman) {
        // A broad jaw with corners and a longer, wider chin.
        const float low = 1.0f - ramp(-0.070f, 0.0f, s.y);
        s.wide *= 1.030f + 0.115f * bell(s.y + 0.066f, 0.022f) + 0.10f * bell(s.y + 0.094f, 0.010f);
        s.y -= 0.0095f * low;
        s.front += 0.0030f * low;
    }
    return s;
}

struct Face {
    bool woman;

    // u goes once around, from the back over the right side to the front. In meters from the middle of the skull.
    Vec3 at(float u, float v) const {
        const float t = u * 2.0f - 1.0f;
        const float a = kPi * (0.40f * t + 0.60f * t * t * t);  // more points in front
        // More rows for the eyes, nose and mouth.
        const float w = v + 0.030f * std::sin(v * 2.0f * kPi) * (1.0f - v);
        const Slice s = sliceAt(w, woman);
        const float c = std::cos(a);
        const float n = std::sin(a);
        Vec3 p;
        p.x = s.wide * (n < 0.0f ? -1.0f : 1.0f) * std::pow(std::fabs(n), 0.94f);
        p.z = c >= 0.0f ? s.front * std::pow(c, 0.70f) : s.back * std::pow(-c, 0.84f);
        p.y = s.y + s.rise * (1.0f - c) * 0.80f + 0.040f * std::max(0.0f, -c) * (1.0f - ramp(-0.080f, -0.025f, s.y));
        if (c <= 0.05f) {
            return p;
        }
        return p + Vec3{0.0f, 0.0f, reliefAt(std::fabs(p.x), p.y) * ramp(0.05f, 0.40f, c)};
    }

    float reliefAt(float x, float y) const {
        const auto mm = [](float v) { return v * 0.001f; };
        float out = 0.0f;
        // Round eyes between soft lids.
        const float ex = (x - 0.033f) / 0.0215f;
        const float ey = (y + 0.0030f) / 0.0130f;
        out -= mm(4.6f) * std::exp(-(ex * ex * 0.62f + ey * ey * 0.55f));
        out += mm(3.0f) * std::sqrt(std::max(0.0f, 1.0f - ex * ex * 0.80f - ey * ey * 0.72f));
        out += mm(woman ? 1.9f : 3.8f) * bell(y - 0.0215f, 0.0080f) * bell(x - 0.030f, 0.019f);   // brow bone
        out -= mm(1.5f) * bell(y - 0.0060f, 0.0080f) * bell(x - 0.0135f, 0.0045f);  // corner beside the nose
        out += mm(1.6f) * bell(y + 0.0270f, 0.0130f) * bell(x - 0.0430f, 0.0150f);  // cheek
        // Nose: a fine straight bridge, a small tip that points up a little, soft wings.
        const float along_ = std::clamp((0.0100f - y) / 0.0440f, 0.0f, 1.0f);
        const float ends = ramp(-0.0415f, -0.0350f, y) * (1.0f - ramp(0.0060f, 0.0240f, y));
        out += (mm(woman ? 3.2f : 4.2f) + mm(woman ? 9.6f : 11.4f) * std::pow(along_, 1.55f)) * ends * bell(x, 0.0042f + 0.0014f * along_);
        out += mm(2.6f) * ends * std::pow(along_, 1.5f) * bell(x, 0.0100f);
        out += mm(3.0f) * bell(y + 0.0325f, 0.0044f) * bell(x, 0.0048f);
        out += mm(woman ? 2.2f : 3.0f) * bell(y + 0.0362f, 0.0040f) * bell(x - 0.0074f, 0.0032f);
        out -= mm(1.0f) * bell(y + 0.0405f, 0.0020f) * bell(x - 0.0052f, 0.0030f);
        // Lips.
        const float corner = (woman ? 0.0026f : 0.0013f) * std::min(1.0f, x * x / (0.0155f * 0.0155f));
        const float m = y + 0.0602f - corner;
        const float full = woman ? 1.0f : 0.72f;
        out += mm(1.8f) * bell(y + 0.0605f, 0.0100f) * bell(x, 0.0150f);
        out += mm(2.5f) * full * bell(m - 0.0026f, 0.0023f) * bell(x - 0.0034f, 0.0072f);
        out += mm(3.3f) * full * bell(m + 0.0036f, 0.0030f) * bell(x, 0.0078f);
        out -= mm(2.2f) * bell(m, 0.0010f) * bell(x, 0.0115f);
        out -= mm(1.0f) * bell(y + 0.0715f, 0.0030f) * bell(x, 0.0110f);
        out -= mm(0.7f) * bell(y + 0.0480f, 0.0040f) * bell(x, 0.0021f);
        out += mm(2.0f) * bell(y + 0.0870f, 0.0080f) * bell(x, 0.0105f);
        return out;
    }
};

}  // namespace

Vec3 skullAt(float around, float down, float lift) {
    const float y = std::cos(down) * 0.1225f;
    const float level = std::max(y, 0.0f);
    int i = 10;
    while (i < kSlices - 2 && kWoman[i + 1].y < level) {
        ++i;
    }
    const float t = std::clamp((level - kWoman[i].y) / (kWoman[i + 1].y - kWoman[i].y), 0.0f, 1.0f);
    const float f = t * (2.0f - t) * 0.5f + t * 0.5f;  // round between the slices
    const auto pick = [&](float Slice::*part) { return kWoman[i].*part + (kWoman[i + 1].*part - kWoman[i].*part) * f; };
    const float narrow = y < 0.0f ? 1.0f + y * 1.6f : 1.0f;
    const float s = std::sin(around);
    const float c = std::cos(around);
    const Vec3 out = normalize({s * std::sin(down), std::cos(down), c * std::sin(down)}, {0.0f, 1.0f, 0.0f});
    return kSkull + Vec3{pick(&Slice::wide) * (s < 0.0f ? -1.0f : 1.0f) * std::pow(std::fabs(s), 0.94f) * narrow * 1.015f, y,
                         (c >= 0.0f ? pick(&Slice::front) * std::pow(c, 0.70f) : pick(&Slice::back) * std::pow(-c, 0.84f)) * 1.01f} + out * (lift + 0.0010f);
}

Color skinOf(const Style& style) { return style.woman ? rgb(0xFFE6DC) : rgb(0xDFB8A8); }

void addHead(CharacterBuilder& b, const Style& s) {
    const Face face{s.woman};
    const Color skin = skinOf(s);
    const Weights head = Weights::one(kHead);
    b.in(kHead);
    if (!s.ownHead) b.sheet(Kind::kFace, [&](float u, float v) { return kSkull + face.at(u, v); }, [&](float u, float v) {
        const Vec3 p = face.at(u, v);
        const bool painted = p.z > 0.006f;
        return Point{skin.withAlpha(0.0f), painted ? p.x * 10.0f : u < 0.5f ? -1.0f : 1.0f, p.y * 10.0f, head};
    }, s.detail > 1 ? 66 : 38, s.detail > 1 ? 80 : 42);

    // Neck. Its lower end belongs to the chest.
    const float thick = s.woman ? 0.0290f : 0.0445f;
    // Short hair shows the neck up to the skull, so it goes further up and back.
    const float tall = s.woman ? 0.215f : 0.268f;
    const float back = s.woman ? 0.0f : 0.016f;
    b.sheet(Kind::kSkin, [&](float u, float v) {
        const float a = (u * 2.0f - 1.0f) * kPi;
        const float r = thick * (1.0f + 0.42f * std::pow(1.0f - v, 3.2f) - 0.03f * std::sin(v * kPi));
        const float cord = 0.0016f * bell(std::fabs(a) - 0.55f - 0.55f * v, 0.20f) * (1.0f - v);
        return Vec3{std::sin(a) * (r + cord), -0.062f + tall * v, std::cos(a) * (r + cord) - 0.014f + 0.018f * v - back * ramp(0.35f, 0.9f, v)};
    }, [&](float, float v) {
        // The head throws a soft shade on it.
        return Point{mix(skin, rgb(0xD69C8C), ramp(0.35f, 0.85f, v) * 0.50f).withAlpha(0.0f), 0.0f, 0.0f, Weights::two(kChest, kHead, ramp(0.05f, 0.55f, v))};
    }, 28, 12);

    if (s.detail == 0 || s.ownHead) {
        return;
    }
    // Ears: a shell with a rim.
    for (const float side : {-1.0f, 1.0f}) {
        b.in(kHead, Mat4::translation(kSkull + Vec3{0.0715f * side, -0.008f, -0.006f}) * Mat4::scaling({side, 1.0f, 1.0f}) * Mat4::rotationY(0.42f) * Mat4::rotationZ(-0.10f));
        b.sheet(Kind::kSkin, [](float u, float v) {
            const float a = u * 2.0f * kPi;
            const float r = v;
            const float shape = 1.0f - 0.26f * std::max(0.0f, -std::sin(a)) * std::fabs(std::cos(a));
            const float rim = 0.0060f * bell(r - 0.86f, 0.10f) - 0.0040f * bell(r - 0.55f, 0.18f) + 0.0030f * bell(r - 0.30f, 0.14f);
            return Vec3{0.0040f + rim + 0.0055f * r, std::sin(a) * r * 0.0285f * shape, -std::cos(a) * r * 0.0165f * shape - 0.004f * std::sin(a) * r};
        }, [&](float, float v) {
            return Point{mix(rgb(0xE0A090), skin, ramp(0.10f, 0.75f, v)).withAlpha(0.0f), 0.0f, 0.0f, Weights::one(kHead)};
        }, 20, 9);
    }
}

}  // namespace totoyo::character
