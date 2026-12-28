// Hair: many curved cards with painted strands, over a cap that is always closed.
#include <algorithm>
#include <cmath>

#include "character/character_parts.h"

namespace totoyo::character {
namespace {

constexpr float kPi = 3.14159265f;
constexpr Vec3 kSkull{0.0f, 0.212f, 0.004f};

// A place over the skull. around 0 is the front, down 0 the crown.
Vec3 over(float around, float down, float lift) { return skullAt(around, down, lift); }

// The hair line: how far down the hair begins, all around.
float lineAt(float around) {
    const float a = std::fabs(around);
    // Like a heart over the forehead, down to the ears, low in the neck.
    const float point = 0.115f * bell(a, 0.15f);
    if (a < 0.95f) {
        return 0.730f + point * 0.6f + 0.48f * a * a;
    }
    if (a < 1.45f) {
        return 1.165f + (a - 0.95f) * 0.62f;
    }
    return 1.475f + 0.85f * ramp(1.45f, 2.35f, a);
}

struct Card {
    float width = 0.03f;
    float round = 0.30f;       // how much the card bends around the head
    float start = 0.75f;       // width at the root
    float across = 1.0f;       // part of the picture across the card: less for a single lock
    float point = 0.60f;       // how much narrower the tips are
    int look = 0;              // one of the four painted cards
    float from = 0.0f;         // part of the picture along the card
    float to = 0.93f;
    float tip0 = 0.0f;         // color from root (0) to tips (1)
    float tip1 = 1.0f;
    float wave = 0.0f;         // in meters
    int slices = 4;
    int stacks = 14;
};

class Hairdresser {
public:
    Hairdresser(CharacterBuilder& b, const Style& s) : b_(b), s_(s) {}

    // out: to which side the card looks at a place.
    void card(const std::vector<Vec3>& path, const Card& c, const std::function<Vec3(Vec3)>& out, const std::function<Weights(Vec3, float)>& weights) {
        b_.sheet(Kind::kHair, [&](float u, float v) {
            const Vec3 at = along(path, v) + wave(c, v);
            const Vec3 way = normalize(along(path, v + 0.02f) - along(path, v - 0.02f), {0.0f, -1.0f, 0.0f});
            const Vec3 face = normalize(out(at), {0.0f, 0.0f, 1.0f});
            const Vec3 side = normalize(cross(way, face), {1.0f, 0.0f, 0.0f});
            const Vec3 up = cross(side, way);
            const float x = u * 2.0f - 1.0f;
            const float w = c.width * 0.5f * (c.start + (1.0f - c.start) * std::sin(std::min(1.0f, v * 2.4f) * kPi * 0.5f)) * (1.0f - c.point * std::pow(v, 2.4f));
            return at + side * (x * w) - up * (x * x * w * c.round);
        }, [&](float u, float v) {
            Point p;
            p.color = Color{}.withAlpha(c.tip0 + (c.tip1 - c.tip0) * v);
            p.u = (static_cast<float>(c.look & 3) + 0.5f + 0.94f * (u - 0.5f) * c.across) * 0.25f;
            p.v = std::max(0.002f, c.from + (c.to - c.from) * v);
            p.weights = weights(along(path, v), v);
            return p;
        }, c.slices, c.stacks);
    }

    void run() {
        cap();
        combed();
        front();
        knot();
        back();
        if (!s_.woman) {
            tail();
        }
    }

private:
    // Long hair is never straight.
    static Vec3 wave(const Card& c, float v) {
        const float a = v * 9.0f + static_cast<float>(c.look) * 0.9f;
        return Vec3{std::sin(a), 0.0f, 0.6f * std::cos(a * 0.8f)} * (c.wave * v);
    }
    static Vec3 away(Vec3 at) { return at - kSkull; }
    static Weights stuck(Vec3, float) { return Weights::one(kHead); }

    void cap() {
        // Closed below everything else. The rows of strands run from the hair line to the knot.
        b_.in(kHead);
        b_.sheet(Kind::kHair, [](float u, float v) {
            const float a = (u * 2.0f - 1.0f) * kPi;
            return over(a, lineAt(a) * 0.955f * (1.0f - v) + 0.02f, 0.0045f * ramp(0.0f, 0.16f, v) - 0.0010f);
        }, [](float u, float v) {
            Point p;
            p.color = Color{}.withAlpha(0.0f);
            // Seven times around, inside the dense part of a card.
            const float k = u * 9.0f;
            const float f = k - std::floor(k);
            p.u = (static_cast<float>(static_cast<int>(k) & 3) + 0.34f + 0.32f * f) * 0.25f;
            p.v = -(0.05f + 0.40f * v);
            p.weights = Weights::one(kHead);
            return p;
        }, s_.detail > 0 ? 48 : 18, s_.detail > 0 ? 9 : 5);
    }

    void combed() {
        // Everything is brushed back and up to the knot. The fine ends of the cards lie on the skin.
        const int count = s_.detail > 1 ? 38 : s_.detail > 0 ? 18 : 0;
        for (int layer = 0; layer < 2; ++layer) {
            for (int i = 0; i < count; ++i) {
                const float t = (static_cast<float>(i) + 0.5f * static_cast<float>(layer)) / static_cast<float>(count);
                const float a = (t * 2.0f - 1.0f) * kPi;
                const float side = std::fabs(a);
                const float from = lineAt(a) + (layer == 0 ? 0.030f : -0.10f) + 0.035f * wildOf(i + layer * 50);
                const Vec3 start = over(a, from, 0.0012f);
                std::vector<Vec3> path{start};
                const float puff = (s_.woman ? 0.0085f : 0.0065f) + 0.0040f * static_cast<float>(layer) + 0.0025f * wildOf(i + 9);
                for (const float f : {0.20f, 0.45f, 0.72f}) {
                    const Vec3 d = normalize(mix(start - kSkull, (kKnot - kSkull) * 0.95f, f));
                    const float around = std::atan2(d.x, d.z);
                    const float down = std::acos(std::clamp(d.y, -1.0f, 1.0f));
                    path.push_back(over(around, down, puff * std::sin(std::min(1.0f, f * 1.9f) * kPi * 0.5f) + 0.0025f));
                }
                path.push_back(kKnot + Vec3{0.011f * std::sin(a), -0.004f, 0.010f * std::cos(a)});
                Card c;
                c.width = side > 1.9f ? 0.034f : 0.026f;
                c.point = 0.25f;
                c.look = i + layer;
                c.from = 0.93f;
                c.to = 0.12f;
                c.tip1 = 0.06f;
                c.start = 0.95f;
                c.stacks = 9;
                c.slices = 3;
                card(path, c, away, stuck);
            }
        }
    }

    // One side of the parting: long soft curves that frame the face.
    void front() {
        const bool woman = s_.woman;
        for (const float side : {-1.0f, 1.0f}) {
            const Vec3 root{kLockRoot.x * side, kLockRoot.y, kLockRoot.z};
            const int first = side < 0.0f ? kLockRight0 : kLockLeft0;
            const auto hang = [root, first](Vec3 at, float) {
                const float below = (root.y - at.y) / kLockStep;
                return below < 0.35f ? Weights::two(kHead, first, ramp(-0.20f, 0.35f, below) ) : Weights::two(first, first + 1, ramp(0.55f, 1.25f, below));
            };
            const int count = s_.detail > 1 ? 11 : s_.detail > 0 ? 6 : 3;
            for (int i = 0; i < count; ++i) {
                const float k = static_cast<float>(i) / static_cast<float>(count - 1);
                const float w = wildOf(i * 3 + (side > 0.0f ? 100 : 0));
                // From the parting over the forehead to the temple, then down beside the cheek.
                const float low = woman ? 0.140f - 0.055f * k * k + 0.030f * w : 0.170f - 0.030f * k + 0.040f * w;
                const float wide = 0.0785f + 0.0060f * k + 0.003f * w;
                const float deep = 0.062f - 0.030f * k;
                std::vector<Vec3> path{over(side * 0.02f, 0.28f + 0.34f * (1.0f - k), 0.006f),
                                       over(side * (0.13f + 0.27f * k), 0.60f + 0.16f * (1.0f - k), 0.015f + 0.004f * k),
                                       over(side * (0.36f + 0.40f * k), 0.89f + 0.07f * (1.0f - k), 0.018f),
                                       over(side * (0.72f + 0.34f * k), 1.16f + 0.05f * (1.0f - k), 0.014f),
                                       {side * wide, 0.196f, deep},
                                       {side * (wide + 0.002f), (0.196f + low) * 0.5f, deep + 0.004f},
                                       {side * (wide - 0.010f), low, deep + 0.012f}};
                Card c;
                c.width = (woman ? 0.024f : 0.021f) * (1.0f - 0.25f * k);
                c.look = i;
                c.tip1 = 0.45f;
                c.start = 0.55f;
                c.round = 0.45f;
                c.stacks = 20;
                card(path, c, away, hang);
            }
            // Fine strands that fall over the forehead.
            const int fine = s_.detail > 1 ? 6 : s_.detail > 0 ? 3 : 0;
            for (int i = 0; i < fine; ++i) {
                const float k = static_cast<float>(i) / 6.0f;
                const float w = wildOf(i * 7 + (side > 0.0f ? 31 : 3));
                const float x = 0.030f + 0.040f * k + 0.008f * w;
                std::vector<Vec3> path{over(side * 0.04f, 0.56f + 0.05f * k, 0.010f), over(side * (0.20f + 0.10f * k), 0.76f, 0.021f), over(side * (0.44f + 0.26f * k), 0.98f, 0.018f),
                                       {side * (x + 0.010f), 0.240f - 0.010f * k, 0.0945f - 0.022f * k * k}, {side * (x + 0.030f - 0.010f * k), (woman ? 0.186f : 0.176f) - 0.040f * k + 0.022f * w, 0.0830f - 0.026f * k}};
                Card c;
                c.width = 0.0075f + 0.0030f * w;
                c.across = 0.22f;
                c.look = i + 1;
                c.start = 0.3f;
                c.tip1 = 0.30f;
                c.from = 0.25f;
                c.to = 0.92f;
                c.point = 0.80f;
                c.slices = 2;
                c.stacks = 13;
                card(path, c, away, stuck);
            }
            // Long locks that reach the chest.
            const int locks = s_.detail > 1 ? 5 : s_.detail > 0 ? 3 : 1;
            for (int i = 0; i < locks; ++i) {
                const float k = static_cast<float>(i);
                const float w = wildOf(i * 5 + (side > 0.0f ? 60 : 17));
                const float end = (woman ? -0.150f : -0.060f) - 0.030f * w;
                std::vector<Vec3> path{over(side * (0.92f + 0.07f * k), 0.98f, 0.008f), over(side * (1.10f + 0.07f * k), 1.32f, 0.009f), {side * (0.0775f + 0.001f * k), 0.170f, 0.044f - 0.010f * k},
                                       {side * (0.0760f + 0.002f * k), 0.090f, 0.060f - 0.006f * k}, {side * (0.0810f + 0.004f * k), 0.035f, 0.100f - 0.010f * k},
                                       {side * (0.0800f + 0.006f * k), (0.035f + end) * 0.5f, (woman ? 0.128f : 0.126f) - 0.007f * k}, {side * (0.0700f + 0.012f * w), end, (woman ? 0.142f : 0.132f) - 0.006f * k}};
                Card c;
                c.width = 0.021f - 0.002f * k;
                c.look = i + 2;
                c.start = 0.4f;
                c.round = 0.5f;
                c.stacks = 18;
                card(path, c, [side](Vec3) { return Vec3{side * 0.8f, 0.0f, 0.6f}; }, hang);
            }
        }
    }

    void knot() {
        b_.in(kHead);
        const Color none{};
        if (s_.woman) {
            for (const float side : {-1.0f, 1.0f}) {
                // Two high loops.
                std::vector<Vec3> loop;
                for (int k = 0; k <= 16; ++k) {
                    const float a = static_cast<float>(k) / 16.0f * 2.0f * kPi;
                    loop.push_back(kKnot + Vec3{side * (0.029f - 0.029f * std::cos(a) + 0.004f), 0.006f + 0.036f * std::sin(a * 0.5f) + 0.013f * std::sin(a), -0.004f + 0.010f * std::sin(a)});
                }
                b_.tube(Kind::kHair, loop, [](float v) { return 0.0078f + 0.0052f * std::sin(v * kPi); }, none, s_.detail > 1 ? 14 : 8);
            }
            b_.tube(Kind::kHair, {kKnot + Vec3{0.0f, -0.010f, 0.0f}, kKnot + Vec3{0.0f, 0.004f, 0.0f}, kKnot + Vec3{0.0f, 0.016f, 0.0f}, kKnot + Vec3{0.0f, 0.021f, 0.0f}},
                    [](float v) { return 0.0215f * std::sqrt(std::max(0.02f, 1.0f - v * v * 0.98f)); }, none, 16);
            return;
        }
        b_.tube(Kind::kHair, {kKnot + Vec3{0.0f, -0.012f, 0.0f}, kKnot + Vec3{0.0f, 0.008f, 0.0f}, kKnot + Vec3{0.0f, 0.026f, -0.003f}, kKnot + Vec3{0.0f, 0.040f, -0.010f}},
                [](float v) { return 0.0230f * std::sqrt(std::max(0.03f, 1.0f - v * v * 0.94f)); }, none, 16);
    }

    static Weights chain(int first, float below, float step) {
        const float k = std::clamp(below / step, 0.0f, 3.0f);
        const int i = std::min(2, static_cast<int>(k));
        return Weights::two(first + i, first + i + 1, ramp(0.15f, 1.0f, k - static_cast<float>(i)));
    }

    // Long hair over the back, in layers.
    void back() {
        const float length = s_.woman ? 0.640f : 0.300f;
        const int layers = s_.detail > 1 ? 3 : s_.detail > 0 ? 2 : 1;
        const int count = s_.detail > 1 ? 10 : s_.detail > 0 ? 7 : 4;
        for (int layer = 0; layer < layers; ++layer) {
            for (int i = 0; i < count; ++i) {
                const float t = (static_cast<float>(i) + (layer % 2 == 0 ? 0.5f : 0.95f)) / static_cast<float>(count) * 2.0f - 1.0f;
                const float w = wildOf(i * 11 + layer * 37);
                const float l = static_cast<float>(layer);
                const float a = kPi - t * 1.18f;
                const float x = 0.064f * t;
                const float round = 0.030f * (1.0f - t * t);
                const float end = length * (0.86f + 0.16f * (1.0f - std::fabs(t)) + 0.16f * w);
                const float z = kSkull.z - 0.060f - round - 0.006f * l;
                std::vector<Vec3> path{over(a, 1.00f - 0.10f * l, 0.007f + 0.003f * l), over(a, 1.45f, 0.012f + 0.004f * l), {x * 1.02f, 0.140f, z - 0.008f},
                                       {x, 0.040f, z + 0.004f}, {x * 1.05f + 0.010f * w, 0.040f - end * 0.36f, z + 0.002f},
                                       {x * 1.18f - 0.012f * w, 0.040f - end * 0.70f, z - 0.010f}, {x * 1.02f + 0.03f * w, 0.040f - end, z - 0.022f}};
                Card c;
                c.width = (s_.detail > 1 ? 0.044f : 0.056f) + 0.008f * w;
                c.look = i + layer;
                c.round = 0.20f;
                c.start = 0.80f;
                c.wave = 0.010f;
                c.stacks = 18;
                c.slices = 4;
                card(path, c, [](Vec3 at) { return Vec3{at.x * 17.0f, 0.05f, -1.0f}; }, [](Vec3 at, float) {
                    const float below = kHairRoot.y - at.y;
                    return below < 0.02f ? Weights::one(kHead) : below < 0.09f ? Weights::two(kHead, kHair0, ramp(0.02f, 0.09f, below)) : chain(kHair0, below, kHairStep);
                });
            }
        }
    }

    // The high tail of warriors: it springs up from the knot and falls to the waist.
    void tail() {
        const int layers = s_.detail > 1 ? 3 : s_.detail > 0 ? 2 : 1;
        const int count = s_.detail > 1 ? 8 : s_.detail > 0 ? 6 : 4;
        for (int layer = 0; layer < layers; ++layer) {
            for (int i = 0; i < count; ++i) {
                const float a = (static_cast<float>(i) + 0.5f * static_cast<float>(layer)) / static_cast<float>(count) * 2.0f * kPi;
                const float w = wildOf(i * 13 + layer * 41);
                const float r = 0.020f + 0.012f * static_cast<float>(layer);
                const float x = std::sin(a);
                const float z = std::cos(a);
                const float end = 0.720f + 0.10f * w;
                std::vector<Vec3> path{kKnot + Vec3{0.010f * x, 0.020f, 0.008f * z - 0.006f}, kKnot + Vec3{0.016f * x, 0.038f + 0.004f * z, 0.008f * z - 0.034f},
                                       kKnot + Vec3{r * x * 1.1f, 0.012f + 0.006f * z, r * z - 0.078f}, kKnot + Vec3{r * x * 1.5f, -0.110f, r * z * 1.1f - 0.098f},
                                       kKnot + Vec3{r * x * 1.9f + 0.01f * w, -0.330f, r * z * 1.2f - 0.092f}, kKnot + Vec3{r * x * 1.8f - 0.015f * w, -0.54f, r * z - 0.094f},
                                       kKnot + Vec3{r * x * 1.1f, -end, r * z * 0.7f - 0.104f}};
                Card c;
                c.width = s_.detail > 1 ? 0.042f : 0.052f;
                c.look = i + layer;
                c.round = 0.40f;
                c.start = 0.30f;
                c.wave = 0.014f;
                c.point = 0.75f;
                c.stacks = 22;
                c.slices = 3;
                card(path, c, [a](Vec3) { return Vec3{std::sin(a), 0.15f, std::cos(a) - 0.25f}; }, [](Vec3 at, float v) {
                    const float below = kKnot.y - at.y;
                    return v < 0.24f ? Weights::two(kHead, kTail0, ramp(0.06f, 0.24f, v)) : chain(kTail0, std::max(0.0f, below), kTailStep);
                });
            }
        }
    }

    CharacterBuilder& b_;
    const Style& s_;
};

void jewels(CharacterBuilder& b, const Style& s) {
    const Weights head = Weights::one(kHead);
    b.in(kHead);
    const auto flower = [&](Vec3 at, float size, float turn, float nod, Color deep, Color light) {
        b.in(kHead, Mat4::translation(at) * Mat4::rotationY(turn) * Mat4::rotationX(nod));
        for (int layer = 0; layer < 3; ++layer) {
            const int petals = layer == 2 ? 5 : 7;
            for (int i = 0; i < petals; ++i) {
                const float a = (static_cast<float>(i) + 0.5f * static_cast<float>(layer)) / static_cast<float>(petals) * 2.0f * kPi;
                const float long_ = size * (1.0f - 0.24f * static_cast<float>(layer));
                b.sheet(Kind::kSilk, [&](float u, float v) {
                    const float x = (u * 2.0f - 1.0f);
                    const float across = x * long_ * 0.34f * std::pow(std::sin(std::pow(v, 0.80f) * kPi * 0.97f + 0.05f), 0.8f);
                    const float r = long_ * v;
                    const float cup = long_ * (0.16f + 0.24f * static_cast<float>(layer)) * v * v + long_ * 0.16f * x * x * std::sin(v * kPi);
                    return Vec3{std::cos(a) * r - std::sin(a) * across, std::sin(a) * r + std::cos(a) * across, 0.002f * static_cast<float>(layer) + cup};
                }, [&](float u, float v) {
                    const float vein = bell(u - 0.5f, 0.05f) * 0.25f;
                    return Point{mix(mix(light, deep, std::pow(v, 1.5f) * 0.85f), deep, vein).withAlpha(0.0f), 0.0f, 0.0f, head};
                }, 6, 7);
            }
        }
        b.ball(Kind::kMetal, {0.0f, 0.0f, size * 0.14f}, {size * 0.17f, size * 0.17f, size * 0.14f}, s.trim.withAlpha(0.0f), 12, 8);
    };
    // Earrings: a drop, a small flower and a tassel.
    const auto earring = [&](float side) {
        const float x = 0.0800f * side;
        b.in(kHead);
        b.tube(Kind::kMetal, {{x, 0.182f, 0.002f}, {x + 0.002f * side, 0.176f, 0.004f}, {x + 0.002f * side, 0.164f, 0.004f}}, [](float) { return 0.0011f; }, s.trim.withAlpha(0.0f), 6);
        flower({x + 0.002f * side, 0.156f, 0.005f}, 0.0105f, side * 0.9f, 0.0f, s.gem, mix(s.gem, rgb(0xFFFFFF), 0.6f));
        b.in(kHead);
        b.ball(Kind::kMetal, {x + 0.002f * side, 0.143f, 0.004f}, {0.0034f, 0.0034f, 0.0034f}, s.trim.withAlpha(0.0f), 10, 7);
        for (int i = 0; i < 7; ++i) {
            const float a = static_cast<float>(i) * 2.4f;
            const float r = 0.0011f * std::sqrt(static_cast<float>(i));
            const Vec3 at{x + 0.002f * side + std::cos(a) * r, 0.140f, 0.004f + std::sin(a) * r};
            b.tube(Kind::kSilk, {at, at + Vec3{std::cos(a) * r * 0.5f, -0.020f, std::sin(a) * r * 0.5f}, at + Vec3{std::cos(a) * r, -0.038f, std::sin(a) * r}}, [](float v) { return 0.0012f - 0.0004f * v; },
                   (s.woman ? s.trim : mix(s.gem, rgb(0xFFFFFF), 0.3f)).withAlpha(0.0f), 4);
        }
    };
    if (s.woman) {
        const Color light = mix(s.accent, rgb(0xFFFFFF), 0.72f);
        const Color deep = mix(s.accent, rgb(0xFFFFFF), 0.18f);
        flower({-0.0600f, 0.318f, 0.036f}, 0.0300f, -0.70f, -0.35f, deep, light);
        flower({-0.0760f, 0.288f, 0.016f}, 0.0195f, -1.05f, -0.10f, deep, light);
        flower({0.0f, 0.354f, -0.014f}, 0.0205f, 0.0f, -0.35f, deep, light);
        b.in(kHead);
        b.tube(Kind::kMetal, {{0.012f, 0.342f, 0.006f}, {0.046f, 0.336f, 0.012f}, {0.084f, 0.318f, 0.004f}}, [](float) { return 0.0024f; }, s.trim.withAlpha(0.0f), 8);
        b.ball(Kind::kMetal, {0.086f, 0.317f, 0.004f}, {0.0050f, 0.0050f, 0.0050f}, s.trim.withAlpha(0.0f), 12, 8);
        // Strings of pearls that hang from the pin.
        for (int k = 0; k < 3; ++k) {
            const auto t = static_cast<float>(k);
            const Vec3 at{0.070f + 0.008f * t, 0.324f - 0.003f * t, 0.006f};
            b.tube(Kind::kMetal, {at, at + Vec3{0.006f, -0.030f, 0.006f}, at + Vec3{0.010f, -0.062f - 0.012f * t, 0.004f}}, [](float) { return 0.0008f; }, s.trim.withAlpha(0.0f), 4);
            for (int i = 0; i < 3 + k; ++i) {
                const float down = -0.040f - 0.0095f * static_cast<float>(i);
                b.ball(Kind::kMetal, at + Vec3{0.0075f + 0.0008f * static_cast<float>(i), down, 0.0055f}, {0.0040f, 0.0044f, 0.0040f}, s.trim.withAlpha(0.0f), 9, 7);
            }
        }
        earring(-1.0f);
        earring(1.0f);
    } else {
        // A crown around the knot with leaves of silver or gold, a long pin through it and a stone in front.
        b.sheet(Kind::kMetal, [](float u, float v) {
            const float a = (u * 2.0f - 1.0f) * kPi;
            const float c = std::max(0.0f, std::cos(a));
            const float leaf = std::pow(std::fabs(std::cos(a * 3.0f)), 1.6f);
            const float tall = 0.017f + 0.030f * std::pow(c, 5.0f) + 0.012f * leaf * (0.4f + 0.6f * c);
            const float r = 0.0275f + 0.0055f * v * v;
            return kKnot + Vec3{std::sin(a) * r, -0.007f + tall * v, std::cos(a) * r - 0.002f};
        }, [&](float u, float v) { return Point{s.trim.withAlpha(1.0f), u * 0.5f, artRow(Art::kBand, 1.0f - v), head}; }, 60, 6);
        b.tube(Kind::kMetal, {kKnot + Vec3{-0.024f, -0.008f, 0.012f}, kKnot + Vec3{0.0f, -0.008f, 0.0265f}, kKnot + Vec3{0.024f, -0.008f, 0.012f}}, [](float) { return 0.0030f; }, s.trim.withAlpha(0.0f), 8);
        b.tube(Kind::kMetal, {kKnot + Vec3{-0.070f, 0.010f, -0.004f}, kKnot + Vec3{0.0f, 0.012f, -0.004f}, kKnot + Vec3{0.066f, 0.010f, -0.004f}}, [](float) { return 0.0022f; }, s.trim.withAlpha(0.0f), 8);
        b.ball(Kind::kMetal, kKnot + Vec3{-0.072f, 0.010f, -0.004f}, {0.0066f, 0.0060f, 0.0060f}, s.trim.withAlpha(0.0f), 12, 9);
        b.ball(Kind::kMetal, kKnot + Vec3{0.068f, 0.010f, -0.004f}, {0.0046f, 0.0040f, 0.0040f}, s.trim.withAlpha(0.0f), 10, 7);
        b.ball(Kind::kGem, kKnot + Vec3{0.0f, 0.013f, 0.0305f}, {0.0066f, 0.0094f, 0.0042f}, s.gem.withAlpha(0.0f), 14, 10);
        if (s.armored) {
            // Wings of ice beside the crown.
            for (const float side : {-1.0f, 1.0f}) {
                for (int i = 0; i < 3; ++i) {
                    const float k = static_cast<float>(i);
                    b.tube(Kind::kGem, {kKnot + Vec3{side * 0.024f, 0.002f, 0.006f}, kKnot + Vec3{side * (0.040f + 0.004f * k), 0.018f + 0.010f * k, 0.002f}, kKnot + Vec3{side * (0.050f + 0.004f * k), 0.044f + 0.012f * k, -0.012f}},
                           [](float v) { return 0.0042f * (1.0f - v) + 0.0003f; }, mix(s.gem, rgb(0xFFFFFF), 0.35f).withAlpha(0.0f), 5);
                }
            }
        }
        if (s.detail > 1) {
            earring(-1.0f);
        }
    }
    // Two silk ribbons fly from the knot.
    for (const float side : {-1.0f, 1.0f}) {
        b.in(kHead);
        b.sheet(Kind::kSilk, [side](float u, float v) {
            const float half = 0.010f + 0.006f * v;
            const float x = u * 2.0f - 1.0f;
            return kKnot + Vec3{side * (0.012f + 0.034f * v) + x * half, -0.004f - 0.450f * v + 0.012f * v * std::fabs(x), -0.030f - 0.010f * std::sin(v * 5.0f + side)};
        }, [&](float u, float v) {
            const float k = std::min(2.0f, v * 3.0f);
            const int i = std::min(1, static_cast<int>(k));
            return Point{mix(s.accent, mix(s.accent, rgb(0xFFFFFF), 0.30f), v).withAlpha(0.7f), u * 0.08f + 0.02f, artRow(Art::kBand, 0.1f + 0.8f * u),
                         v < 0.06f ? Weights::one(kRibbon0) : Weights::two(kRibbon0 + i, kRibbon0 + i + 1, k - static_cast<float>(i))};
        }, 4, 18);
    }
}

}  // namespace

Vec3 along(const std::vector<Vec3>& points, float v) {
    const float t = std::clamp(v, 0.0f, 1.0f) * static_cast<float>(points.size() - 1);
    const auto i = std::min(static_cast<std::size_t>(t), points.size() - 2);
    const float f = t - static_cast<float>(i);
    const Vec3 p0 = points[i == 0 ? 0 : i - 1];
    const Vec3 p1 = points[i];
    const Vec3 p2 = points[i + 1];
    const Vec3 p3 = points[std::min(i + 2, points.size() - 1)];
    return p1 + (p2 - p0) * (0.5f * f) + (p0 * 2.0f - p1 * 5.0f + p2 * 4.0f - p3) * (0.5f * f * f) + (p1 * 3.0f - p0 - p2 * 3.0f + p3) * (0.5f * f * f * f);
}

void addHair(CharacterBuilder& b, const Style& s) {
    b.in(kHead);
    Hairdresser(b, s).run();
    if (s.detail > 0) {
        jewels(b, s);
    }
}

}  // namespace totoyo::character
