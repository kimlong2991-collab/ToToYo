// Clothes: a robe or gown of silk with embroidery, armor, belt, sleeves, skirt and boots.
#include <algorithm>
#include <cmath>
#include <string_view>

#include "character/character_parts.h"

namespace totoyo::character {
namespace {

constexpr float kPi = 3.14159265f;
const Color kInk = rgb(0x14101A);
const Color kWhite = rgb(0xFFFFFF);

struct Trunk {
    float wide;
    float deep;
    bool woman;

    // Point on the body, y from the waist (0) to the neck (0.47). a = 0 is the front.
    Vec3 at(float a, float y, float lift) const {
        const float t = std::clamp(y / 0.47f, 0.0f, 1.0f);
        float w = woman ? 0.635f + 0.330f * ramp(0.0f, 0.74f, t) : 0.72f + 0.31f * ramp(0.0f, 0.75f, t);
        float d = woman ? 0.76f + 0.18f * ramp(0.0f, 0.6f, t) : 0.87f + 0.15f * ramp(0.0f, 0.65f, t);
        const float close = ramp(0.74f, 1.0f, t);
        w *= 1.0f - 0.68f * close * close - 0.08f * close;
        d *= 1.0f - 0.46f * close;
        const float s = std::sin(a);
        const float c = std::cos(a);
        const float square = 1.0f + 0.055f * std::pow(std::sin(a * 2.0f), 2.0f);
        Vec3 p{s * (wide * w * square + lift), y, c * (deep * d * square + lift)};
        if (c > 0.0f) {
            p.z += woman ? 0.030f * bell(t - 0.60f, 0.125f) * (bell(s - 0.40f, 0.28f) + bell(s + 0.40f, 0.28f))
                         : 0.011f * bell(t - 0.66f, 0.13f) * (bell(s - 0.42f, 0.30f) + bell(s + 0.42f, 0.30f));
        } else {
            p.z += 0.008f * bell(s, 0.16f) * (1.0f - close);
        }
        return p;
    }
};

class Tailor {
public:
    Tailor(CharacterBuilder& b, const Style& s)
        : b_(b), s_(s), trunk_(s.woman ? Trunk{0.158f, 0.104f, true} : Trunk{0.196f, 0.127f, false}), deep_(mix(s.cloth, kInk, 0.35f)) {}

    void run() {
        const bool coat = s_.clothes == Style::Clothes::kCoat;
        coat ? coatChest() : s_.bare ? gownChest() : robeChest();
        hips();
        for (const float side : {1.0f, -1.0f}) {
            arm(side);
            hand(side);
            leg(side);
            foot(side);
        }
        // Men wear a short jacket over trousers and tall boots.
        skirt(s_.woman ? 0.845f : coat ? 0.560f : s_.warlord ? 0.360f : 0.400f, 0.0f, true);
        if (!coat) {
            // A shorter layer over it, open in front.
            skirt(s_.woman ? 0.580f : 0.265f, 0.012f, false);
            panel(0.0f, s_.woman ? 0.720f : s_.warlord ? 0.250f : 0.430f, s_.woman ? 0.27f : 0.24f);
        }
        if (s_.armored) {
            breastPlate();
        }
    }

private:
    using Shape = CharacterBuilder::Shape;
    using Paint = CharacterBuilder::Paint;

    // Light steel, or black iron for the warlord.
    Color iron(Color light) const { return s_.warlord ? rgb(0x141216) : light; }
    static Point plain(Color color, const Weights& w) { return {color.withAlpha(0.0f), 0.0f, 0.0f, w}; }
    // Embroidery. x in repeats of the picture, down inside of the row.
    static Point art(Color color, Art row, float x, float down, const Weights& w, float amount = 1.0f) {
        return {color.withAlpha(amount), std::remainder(x, 2.0f), artRow(row, std::clamp(down, 0.0f, 1.0f)), w};
    }
    // The body bends at the belt.
    static Weights bodyAt(float y) { return Weights::two(kHips, kChest, ramp(-0.03f, 0.09f, y)); }

    // A long narrow piece on the body. The path gives an angle and a height.
    void band(const std::vector<Vec3>& path, float width, float lift, Kind kind, const std::function<Point(float, float, float)>& paint, int steps) {
        const auto point = [&](float u, float v) {
            const Vec3 p = along(path, v);
            const Vec3 q = along(path, v + 0.02f) - along(path, v - 0.02f);
            const float dx = q.x * trunk_.wide;
            const float size = std::max(0.0001f, std::hypot(dx, q.y));
            const float away = (u - 0.5f) * width;
            // Rounded like a folded piece of cloth.
            return trunk_.at(p.x + q.y / size * away / trunk_.wide, p.y - dx / size * away, lift * (0.45f + 0.55f * std::sin(u * kPi)));
        };
        b_.in(kChest);
        b_.sheet(kind, point, [&](float u, float v) { return paint(u, v, point(u, v).y); }, 6, steps);
    }

    void neckSkin(float from) {
        const Color skin = skinOf(s_);
        b_.in(kChest);
        b_.sheet(Kind::kSkin, [&](float u, float v) {
            const float a = (u * 2.0f - 1.0f) * kPi;
            // Under the cloth of the sides it stays well below it.
            const float below = s_.bare ? 0.0f : 0.022f * ramp(0.70f, 1.15f, std::fabs(a)) * (1.0f - ramp(0.90f, 1.0f, v));
            Vec3 p = trunk_.at(a, from + (0.474f - from) * v, 0.0005f - below);
            // The two bones that run from the shoulders to the neck.
            if (std::cos(a) > 0.0f) {
                const float x = std::fabs(p.x);
                p.z += 0.0030f * bell(p.y - 0.418f - x * 0.10f, 0.0060f) * ramp(0.012f, 0.03f, x) - 0.0025f * bell(p.y - 0.432f, 0.008f) * bell(x - 0.045f, 0.02f);
            }
            return p;
        }, [&](float, float) { return plain(skin, Weights::one(kChest)); }, 40, 16);
    }

    void robeChest() {
        const auto opening = [](float a) { return 0.292f + 0.252f * std::pow(std::fabs(a), 0.90f); };
        neckSkin(0.27f);
        b_.in(kChest);
        b_.sheet(Kind::kSilk, [&](float u, float v) {
            const float a = (u * 2.0f - 1.0f) * kPi;
            const float top = std::fabs(a) < 0.90f ? std::min(0.464f, opening(a)) : 0.464f;
            const float y = -0.020f + (top + 0.020f) * v;
            const float fold = 0.0036f * std::sin(a * 9.0f + y * 22.0f) * (1.0f - ramp(0.0f, 0.22f, y)) + 0.0022f * std::sin(a * 6.0f - y * 34.0f) * bell(std::fabs(a) - 1.2f, 0.35f);
            return trunk_.at(a, y, 0.004f + fold);
        }, [&](float u, float v) {
            const float a = (u * 2.0f - 1.0f) * kPi;
            const float y = -0.020f + 0.484f * v;
            const Color c = mix(s_.cloth, deep_, 0.50f * std::pow(std::fabs(std::sin(a)), 3.0f) + 0.18f * (1.0f - v));
            // The animal or flower of this outfit climbs over the breast and the back.
            return art(c, s_.art, a * 0.24f + 0.40f, 1.0f - (y - 0.02f) / 0.33f, bodyAt(y), y > 0.02f && y < 0.35f ? 0.85f * ramp(0.02f, 0.08f, y) * (1.0f - ramp(0.27f, 0.35f, y)) : 0.0f);
        }, 56, 22);
        collars();
    }

    // Collars that cross over the chest: white below, then a woven one between two lines of gold.
    void collars() {
        struct Layer { float width; float shift; float lift; int kind; };
        const Layer layers[] = {{0.032f, -0.019f, 0.0050f, 0}, {0.040f, 0.006f, 0.0090f, 1}, {0.0055f, 0.0275f, 0.0120f, 2}, {0.0045f, -0.0145f, 0.0118f, 2}};
        for (const float side : {-1.0f, 1.0f}) {
            // The right side ends below the left one.
            const float end = side > 0.0f ? -0.70f : -0.10f;
            const float under = side > 0.0f ? 0.060f : 0.265f;
            for (const Layer& layer : layers) {
                const float x = layer.shift / trunk_.wide;
                const float over = side > 0.0f ? 0.0030f : 0.0f;
                const std::vector<Vec3> path{{side * (3.10f + x), 0.468f, 0.0f}, {side * (2.35f + x), 0.468f, 0.0f}, {side * (1.45f + x), 0.471f, 0.0f}, {side * (0.72f + x), 0.452f, 0.0f},
                                             {side * (0.36f + x), 0.395f - layer.shift * 0.5f, 0.0f}, {side * (0.02f + x), 0.300f - layer.shift, 0.0f},
                                             {side * (0.5f * (0.02f + end) + x), 0.5f * (0.300f + under) - layer.shift, 0.0f}, {side * (end + x), under - layer.shift, 0.0f}};
                band(path, layer.width, layer.lift + over, layer.kind == 2 ? Kind::kMetal : Kind::kSilk, [&](float u, float v, float y) {
                    if (layer.kind == 1) {
                        return art(mix(s_.accent, kInk, 0.10f), Art::kBand, v * 1.9f - 0.95f, u, bodyAt(y));
                    }
                    return plain(layer.kind == 2 ? s_.trim : mix(s_.inner, kInk, 0.10f * std::fabs(u * 2.0f - 1.0f)), bodyAt(y));
                }, 40);
            }
        }
    }

    // A tight top that leaves the shoulders free, with a border of gold.
    void gownChest() {
        neckSkin(0.20f);
        const auto edge = [](float a) { return 0.338f + 0.026f * std::pow(std::sin(std::min(std::fabs(a), kPi - std::fabs(a)) * 1.0f), 2.0f) - 0.022f * bell(a, 0.16f); };
        b_.in(kChest);
        b_.sheet(Kind::kSilk, [&](float u, float v) {
            const float a = (u * 2.0f - 1.0f) * kPi;
            const float y = -0.020f + (edge(a) + 0.020f) * v;
            return trunk_.at(a, y, 0.0045f + 0.0016f * std::sin(a * 11.0f) * (1.0f - ramp(0.0f, 0.25f, y)));
        }, [&](float u, float v) {
            const float a = (u * 2.0f - 1.0f) * kPi;
            const float y = -0.020f + 0.36f * v;
            const Color c = mix(mix(s_.cloth, s_.accent, 0.35f * bell(a, 0.45f)), deep_, 0.35f * std::pow(std::fabs(std::sin(a)), 3.0f));
            return art(c, s_.art, a * 0.24f + 0.62f, 1.0f - (y - 0.01f) / 0.33f, bodyAt(y), 0.9f * ramp(0.02f, 0.07f, y));
        }, 72, 24);
        for (int i = 0; i < 2; ++i) {
            const float wide = i == 0 ? 0.030f : 0.0055f;
            b_.sheet(i == 0 ? Kind::kSilk : Kind::kMetal, [&](float u, float v) {
                const float a = (u * 2.0f - 1.0f) * kPi;
                return trunk_.at(a, edge(a) - wide * (1.0f - v) + (i == 0 ? 0.002f : 0.004f), 0.0075f + 0.0025f * std::sin(v * kPi) + 0.001f * static_cast<float>(i));
            }, [&](float u, float v) {
                return i == 0 ? art(s_.accent, Art::kBand, u * 2.0f - 1.0f, 1.0f - v, Weights::one(kChest)) : plain(s_.trim, Weights::one(kChest));
            }, 72, 4);
        }
        // A necklace with a stone.
        std::vector<Vec3> chain;
        for (int i = 0; i <= 16; ++i) {
            const float t = static_cast<float>(i) / 8.0f - 1.0f;
            chain.push_back(trunk_.at(t * 1.25f, 0.395f + 0.062f * std::pow(std::fabs(t), 1.4f), 0.0035f));
        }
        b_.tube(Kind::kMetal, chain, [](float) { return 0.0016f; }, s_.trim.withAlpha(0.0f), 5);
        const Vec3 drop = trunk_.at(0.0f, 0.386f, 0.0050f);
        b_.ball(Kind::kGem, drop, {0.0062f, 0.0090f, 0.0045f}, s_.gem.withAlpha(0.0f), 12, 9);
        b_.ball(Kind::kMetal, drop + Vec3{0.0f, 0.011f, 0.0f}, {0.0040f, 0.0040f, 0.0040f}, s_.trim.withAlpha(0.0f), 9, 7);
    }

    void coatChest() {
        const Color dark = mix(s_.accent, kInk, 0.45f);
        neckSkin(0.30f);
        b_.in(kChest);
        b_.sheet(Kind::kCloth, [&](float u, float v) {
            const float a = (u * 2.0f - 1.0f) * kPi;
            const float top = std::fabs(a) < 0.42f ? 0.300f + 0.38f * std::fabs(a) : 0.464f;
            return trunk_.at(a, -0.020f + (top + 0.020f) * v, 0.006f);
        }, [&](float u, float v) {
            const float a = (u * 2.0f - 1.0f) * kPi;
            const float y = -0.020f + 0.484f * v;
            return art(mix(s_.cloth, dark, 0.18f * std::pow(std::fabs(std::sin(a)), 4.0f)), Art::kPanel, a * 0.30f, 1.0f - (y - 0.05f) / 0.26f, bodyAt(y), std::fabs(a) > 2.2f && y > 0.05f && y < 0.31f ? 0.8f : 0.0f);
        }, 60, 22);
        b_.sheet(Kind::kCloth, [&](float u, float v) { return trunk_.at((u * 2.0f - 1.0f) * 0.62f, 0.255f + 0.150f * v - 0.05f * (1.0f - std::fabs(u * 2.0f - 1.0f)) * v, 0.003f); },
                 [&](float, float) { return plain(rgb(0x1D1B26), Weights::one(kChest)); }, 14, 8);
        for (const float side : {-1.0f, 1.0f}) {
            const auto lapel = [&](float width, float shift, float lift, bool gold) {
                const float x = shift / trunk_.wide;
                band({{side * (3.1f + x), 0.470f, 0.0f}, {side * (2.3f + x), 0.470f, 0.0f}, {side * (1.5f + x), 0.472f, 0.0f}, {side * (0.70f + x), 0.448f, 0.0f}, {side * (0.42f + x), 0.380f, 0.0f},
                      {side * (0.10f + x), 0.262f, 0.0f}, {side * (0.02f + x), 0.150f, 0.0f}}, width, lift, gold ? Kind::kMetal : Kind::kSilk,
                     [&](float u, float v, float) { return gold ? plain(s_.trim, Weights::one(kChest)) : art(dark, Art::kBand, v * 1.8f - 0.9f, u, Weights::one(kChest)); }, 32);
            };
            lapel(0.062f, 0.018f, 0.0100f, false);
            lapel(0.0055f, 0.049f, 0.0135f, true);
            b_.in(kChest);
            for (int i = 0; i < 4; ++i) {
                b_.ball(Kind::kMetal, trunk_.at(0.42f * side, 0.225f - 0.052f * static_cast<float>(i), 0.009f), {0.0085f, 0.0085f, 0.0055f}, s_.trim.withAlpha(0.0f), 10, 8);
            }
        }
    }

    // Shells of steel over the breast and the ribs, with a stone between them.
    void breastPlate() {
        const Color steel = mix(s_.accent, iron(rgb(0xDCE6F2)), 0.66f);
        for (int layer = 0; layer < 3; ++layer) {
            const float l = static_cast<float>(layer);
            b_.in(kChest);
            b_.sheet(Kind::kMetal, [&](float u, float v) {
                const float x = u * 2.0f - 1.0f;
                const float side = std::fabs(x);
                const float a = x * (1.42f - 0.10f * l);
                // Every plate ends in a point in the middle and lies over the next one.
                const float top = layer == 0 ? 0.330f + 0.075f * ramp(0.05f, 0.65f, side) - 0.030f * ramp(0.75f, 1.0f, side) : 0.235f - 0.052f * l;
                const float low = (layer == 0 ? 0.205f : 0.170f - 0.052f * l) - 0.030f * (1.0f - side) + 0.012f * side;
                return trunk_.at(a, low + (top - low) * v, 0.0185f - 0.0030f * l + 0.0030f * std::sin(v * kPi) + 0.0025f * (1.0f - v));
            }, [&](float u, float v) {
                const float edge = std::max(std::fabs(u * 2.0f - 1.0f) * 1.02f, layer == 0 ? std::fabs(v * 2.0f - 1.0f) : 1.0f - 2.0f * v);
                const Weights w = Weights::two(kChest, kHips, 0.18f * l);
                return edge > (layer == 0 ? 0.93f : 0.84f) ? plain(s_.trim, w) : art(steel, layer == 0 ? s_.art : Art::kBand, u * 0.9f - 0.45f, 1.0f - v, w, 0.8f);
            }, 44, layer == 0 ? 16 : 7);
        }
        const Vec3 middle = trunk_.at(0.0f, 0.262f, 0.022f);
        b_.ball(Kind::kMetal, middle, {0.0230f, 0.0290f, 0.0080f}, s_.trim.withAlpha(0.0f), 18, 10);
        b_.ball(Kind::kGem, middle + Vec3{0.0f, 0.0f, 0.0050f}, {0.0150f, 0.0205f, 0.0085f}, s_.gem.withAlpha(0.0f), 16, 10);
    }

    void hips() {
        const bool coat = s_.clothes == Style::Clothes::kCoat;
        b_.in(kHips);
        b_.ball(Kind::kCloth, {0.0f, -0.045f, 0.0f}, {trunk_.wide * 0.70f, 0.085f, trunk_.deep * 0.80f}, rgb(0x1A181C).withAlpha(0.0f), 20, 12);
        // A wide woven sash between two cords of gold.
        const float high = coat ? 0.054f : s_.woman ? 0.112f : 0.100f;
        const auto sash = [&](float a, float v, float lift) {
            const float y = -0.022f + high * v;
            Vec3 p = trunk_.at(a, std::max(0.0f, y - 0.045f), 0.0120f + lift + 0.0025f * std::sin(v * kPi));
            p.y = y;
            return p;
        };
        const auto bend = [high](float v) { return Weights::two(kHips, kChest, 0.75f * ramp(0.35f, 1.0f, v) * std::min(1.0f, high * 10.0f)); };
        b_.sheet(Kind::kSilk, [&](float u, float v) { return sash((u * 2.0f - 1.0f) * kPi, v, 0.0f); },
                 [&](float u, float v) { return art(mix(s_.accent, kInk, coat ? 0.35f : 0.12f), Art::kBand, u * 2.0f - 1.0f, 1.0f - v, bend(v)); }, 64, 8);
        for (const float v : {0.02f, 0.98f}) {
            b_.sheet(Kind::kMetal, [&](float u, float k) {
                const float a = -k * 2.0f * kPi;
                Vec3 p = sash((u * 2.0f - 1.0f) * kPi, v, 0.0010f + 0.0036f * std::cos(a));
                p.y += 0.0042f * std::sin(a);
                return p;
            }, [&](float, float) { return plain(s_.trim, bend(v)); }, 56, 7);
        }
        // The buckle: a flower of gold around a stone.
        const Vec3 front = sash(0.0f, 0.5f, 0.0f);
        b_.sheet(Kind::kMetal, [&](float u, float v) {
            const float a = u * 2.0f * kPi;
            const float r = v * (0.0300f + 0.0065f * std::cos(a * 6.0f) * v);
            return front + Vec3{std::sin(a) * r * 1.15f, std::cos(a) * r * high * 10.0f * 0.95f, 0.0120f * std::sqrt(std::max(0.0f, 1.0f - v * v)) + 0.0035f * std::sin(v * 9.0f)};
        }, [&](float, float) { return plain(s_.trim, Weights::two(kHips, kChest, 0.25f)); }, 48, 9);
        b_.ball(Kind::kGem, front + Vec3{0.0f, 0.0f, 0.0110f}, {0.0140f, 0.0155f, 0.0080f}, s_.gem.withAlpha(0.0f), 16, 10);
        if (coat || s_.detail == 0) {
            return;
        }
        // Chains that swing over the hip, and a jade ring with a tassel on a cord.
        for (int k = 0; k < 2; ++k) {
            std::vector<Vec3> chain;
            for (int i = 0; i <= 10; ++i) {
                const float t = static_cast<float>(i) / 10.0f;
                Vec3 p = sash(0.20f + 1.25f * t, 0.0f, 0.010f);
                p.y -= (0.050f + 0.036f * static_cast<float>(k)) * std::sin(t * kPi);
                p.x += 0.016f * std::sin(t * kPi);
                p.z += 0.020f * std::sin(t * kPi);
                chain.push_back(p);
            }
            b_.tube(Kind::kMetal, chain, [](float v) { return 0.0018f + 0.0012f * std::fabs(std::sin(v * 40.0f)); }, s_.trim.withAlpha(0.0f), 5);
        }
        const Vec3 hang = sash(-0.62f, 0.0f, 0.016f);
        const Mat4 place = Mat4::translation(hang);
        b_.in(kSkirtFrontRight0, place);
        b_.tube(Kind::kSilk, {{0.0f, 0.020f, 0.0f}, {0.002f, -0.040f, 0.010f}, {0.0f, -0.080f, 0.014f}}, [](float) { return 0.0024f; }, s_.accent.withAlpha(0.0f), 6);
        b_.sheet(Kind::kGem, [](float u, float v) {
            const float a = u * 2.0f * kPi;
            const float c = v * 2.0f * kPi;
            const float r = 0.0185f + 0.0062f * std::cos(c);
            return Vec3{std::cos(a) * r, -0.104f + std::sin(a) * r, 0.016f + 0.0042f * std::sin(c)};
        }, [&](float, float) { return plain(mix(s_.gem, rgb(0xD8F4E6), 0.45f), Weights::one(kSkirtFrontRight0)); }, 24, 9);
        for (int i = 0; i < 9; ++i) {
            const float a = static_cast<float>(i) * 2.4f;
            const float r = 0.0024f * std::sqrt(static_cast<float>(i));
            b_.tube(Kind::kSilk, {{std::cos(a) * r, -0.130f, 0.016f + std::sin(a) * r}, {std::cos(a) * r * 1.3f, -0.180f, 0.020f + std::sin(a) * r * 1.3f}, {std::cos(a) * r * 1.6f, -0.236f, 0.026f + std::sin(a) * r * 1.6f}},
                    [](float v) { return 0.0026f - 0.0010f * v; }, mix(s_.accent, s_.trim, 0.25f * static_cast<float>(i % 3)).withAlpha(0.0f), 5);
        }
    }

    // y below the shoulder. One piece through the elbow.
    static Weights armAt(int side, float y) {
        if (y > 0.0f) {
            return Weights::two(kUpperArmLeft + side, kChest, ramp(0.0f, 0.07f, y) * 0.55f);
        }
        return Weights::two(kUpperArmLeft + side, kForearmLeft + side, ramp(-kUpperArmLength + 0.045f, -kUpperArmLength - 0.045f, y));
    }

    void arm(float sign) {
        const int side = sign > 0.0f ? 0 : 1;
        const bool coat = s_.clothes == Style::Clothes::kCoat;
        const Mat4 mirror = Mat4::scaling({sign, 1.0f, 1.0f});
        b_.in(kUpperArmLeft + side, mirror);
        const auto tube = [&](Kind kind, float top, float bottom, float cap, const std::function<float(float)>& radius, float folds, const std::function<Point(float, float, float)>& paint, int slices, int stacks) {
            b_.sheet(kind, [&](float u, float v) {
                const float a = u * 2.0f * kPi;
                const float y = top + (bottom - top) * v;
                const float close = cap > 0.0f && v < cap ? std::sqrt(std::max(0.0004f, 1.0f - std::pow((cap - v) / cap, 2.0f))) : 1.0f;
                const float fold = folds * (std::sin(a * 4.0f + v * 15.0f) * 0.6f + std::sin(v * 34.0f + a * 2.0f) * 0.7f) * (0.35f + bell(y + kUpperArmLength, 0.07f));
                const float r = close * radius(y) * (1.0f + fold);
                return Vec3{std::sin(a) * r - (y > 0.0f ? (s_.woman ? 0.036f : 0.010f) * y / 0.05f : 0.0f), y, std::cos(a) * r * 1.05f};
            }, [&](float u, float v) { return paint(u, v, top + (bottom - top) * v); }, slices, stacks);
        };
        const Color skin = skinOf(s_);
        const auto skinPaint = [&](float, float, float y) { return plain(skin, armAt(side, y)); };
        if (s_.woman && !coat) {
            // A slim arm, bare or under a tight sleeve.
            const auto slim = [&](float y) { return 0.0375f - 0.0150f * ramp(-0.02f, -0.50f, y) + 0.0050f * bell(y + 0.010f, 0.045f); };
            tube(Kind::kSkin, 0.036f, -0.500f, 0.20f, slim, 0.0f, skinPaint, 18, 22);
            if (!s_.bare) {
                tube(Kind::kSilk, 0.046f, -0.300f, 0.28f, [&](float y) { return slim(y) + 0.0085f + 0.006f * ramp(0.0f, -0.28f, y); }, 0.035f,
                     [&](float, float, float y) { return plain(mix(s_.cloth, deep_, 0.25f * ramp(-0.1f, -0.3f, y)), armAt(side, y)); }, 22, 18);
            }
            wideSleeve(side, s_.bare ? -0.120f : -0.205f);
            const auto ring = [&](float y, float wide, float more) {
                b_.in(kUpperArmLeft + side, mirror);
                b_.sheet(wide > 0.02f ? Kind::kSilk : Kind::kMetal, [&](float u, float v) {
                    const float a = u * 2.0f * kPi;
                    const float r = slim(y) + more + 0.0030f * std::sin(v * kPi);
                    return Vec3{std::sin(a) * r, y - wide * v, std::cos(a) * r * 1.05f};
                }, [&](float u, float v) { return wide > 0.02f ? art(s_.accent, Art::kBand, u * 0.5f, v, armAt(side, y)) : plain(s_.trim, armAt(side, y)); }, 26, 5);
            };
            for (const float y : {-0.470f, -0.484f, -0.499f}) {
                ring(y, 0.0055f, 0.0010f);
            }
            if (s_.bare) {
                ring(-0.092f, 0.032f, 0.0050f);
                ring(-0.088f, 0.0060f, 0.0072f);
            }
            if (s_.armored) {
                shoulder(side, mirror);
            }
            return;
        }
        if (coat) {
            const float slim = s_.woman ? 0.84f : 1.0f;
            tube(Kind::kCloth, 0.052f, -0.480f, 0.12f, [slim](float y) { return slim * (0.0475f + 0.012f * bell(y + 0.03f, 0.08f) - 0.002f * ramp(-0.3f, -0.45f, y)); }, 0.026f,
                 [&](float, float, float y) { return plain(mix(s_.cloth, kInk, 0.12f * ramp(-0.05f, -0.45f, y)), armAt(side, y)); }, 26, 30);
            tube(Kind::kSilk, -0.440f, -0.505f, 0.0f, [slim](float y) { return slim * (0.0535f + 0.004f * ramp(-0.44f, -0.505f, y)); }, 0.0f,
                 [&](float u, float v, float y) { return art(mix(s_.accent, kInk, 0.45f), Art::kBand, u * 0.6f, v, armAt(side, y)); }, 26, 6);
            // A golden shoulder piece with a fringe.
            b_.in(kUpperArmLeft + side, mirror * Mat4::translation({s_.woman ? -0.004f : 0.012f, 0.046f, 0.0f}) * Mat4::rotationZ(-0.42f) * Mat4::scaling({slim, slim, slim}));
            b_.sheet(Kind::kMetal, [](float u, float v) {
                const float a = u * 2.0f * kPi;
                return Vec3{std::sin(a) * v * 0.060f, 0.016f * std::sqrt(std::max(0.0f, 1.0f - v * v)) + 0.002f * std::sin(v * 18.0f), std::cos(a) * v * 0.056f};
            }, [&](float, float v) { return plain(v > 0.55f && v < 0.80f ? mix(s_.accent, kInk, 0.45f) : s_.trim, Weights::two(kUpperArmLeft + side, kChest, 0.35f)); }, 30, 10);
            for (int i = 0; i < 13; ++i) {
                const float a = -0.35f + 3.85f * static_cast<float>(i) / 12.0f;
                const Vec3 at{std::sin(a) * 0.056f, -0.002f, std::cos(a) * 0.053f};
                b_.tube(Kind::kMetal, {at, at * 1.10f + Vec3{0.0f, -0.018f, 0.0f}, at * 1.10f + Vec3{0.0f, -0.052f, 0.0f}}, [](float) { return 0.0042f; }, s_.trim.withAlpha(0.0f), 5);
            }
            return;
        }
        // Silk to below the elbow, gathered into a guard with gold.
        tube(Kind::kSilk, 0.052f, -0.385f, 0.14f, [](float y) { return 0.0500f + 0.0125f * bell(y + 0.06f, 0.09f) + 0.0075f * bell(y + 0.29f, 0.07f) - 0.012f * ramp(-0.33f, -0.385f, y); }, 0.040f,
             [&](float, float, float y) { return plain(mix(s_.cloth, deep_, 0.6f * ramp(-0.12f, -0.38f, y)), armAt(side, y)); }, 26, 30);
        const Color guard = s_.armored ? mix(s_.accent, iron(rgb(0xDCE6F2)), 0.60f) : mix(s_.accent, rgb(0x241E20), 0.62f);
        b_.in(kForearmLeft + side, mirror);
        b_.sheet(Kind::kMetal, [&](float u, float v) {
            const float a = u * 2.0f * kPi;
            const float flare = 0.0060f * ramp(0.80f, 1.0f, v);
            const float r = 0.0305f + 0.0125f * v + flare + 0.0045f * bell(std::remainder(a - kPi * 0.5f, 2.0f * kPi), 0.45f) * (0.4f + v);
            return Vec3{std::sin(a) * r, -0.245f + (0.155f + 0.022f * bell(std::remainder(a - kPi * 0.5f, 2.0f * kPi), 0.5f)) * v, std::cos(a) * r * 1.04f};
        }, [&](float u, float v) {
            const float edge = std::fabs(v * 2.0f - 1.0f);
            const Weights w = Weights::one(kForearmLeft + side);
            return edge > 0.88f ? plain(s_.trim, w) : art(guard, Art::kPanel, u, 1.0f - v, w, 0.9f);
        }, 30, 18);
        shoulder(side, mirror);
    }

    // Falls from the arm by its own weight.
    void wideSleeve(int side, float top) {
        const float sign = side == 0 ? 1.0f : -1.0f;
        b_.in(kUpperArmLeft + side, Mat4::scaling({sign, 1.0f, 1.0f}));
        // Dark cloth goes over into its strong color, light cloth into a soft one.
        const bool dark = s_.cloth.r + s_.cloth.g + s_.cloth.b < 330;
        const Color light = mix(s_.accent, kWhite, dark ? 0.08f : 0.50f);
        const Color start = dark ? mix(s_.cloth, deep_, 0.25f) : mix(s_.cloth, kWhite, 0.25f);
        const Color lining = dark ? mix(s_.accent, kInk, 0.35f) : s_.inner;
        for (int layer = 0; layer < 2; ++layer) {
            const float l = static_cast<float>(layer);
            const float bottom = -0.560f - 0.130f * (1.0f - l);
            const auto shape = [&](float u, float v) {
                const float a = u * 2.0f * kPi;
                const float open = std::pow(v, 1.5f);
                const float r = 0.034f + 0.004f * (1.0f - l) + (0.076f - 0.018f * l) * open;
                const float fold = 1.0f + 0.13f * open * std::sin(a * 6.0f + v * 2.5f + l) + 0.02f * std::sin(v * 40.0f) * (1.0f - v);
                // The back of the sleeve hangs lower.
                const float low = 0.075f * open * (0.5f - 0.5f * std::cos(a - 0.5f));
                return Vec3{std::sin(a) * r * fold, top + (bottom - top) * v - low, std::cos(a) * r * fold * 1.10f - 0.028f * open};
            };
            b_.sheet(Kind::kSilk, shape, [&](float u, float v) {
                const float y = top + (bottom - top) * v;
                Weights w = armAt(side, y);
                const float hang = ramp(-0.300f, -0.480f, y) * 0.85f;
                w.bone[2] = static_cast<uint8_t>(kSleeveLeft + side);
                w.part[0] *= 1.0f - hang;
                w.part[1] *= 1.0f - hang;
                w.part[2] = hang;
                const Color c = mix(start, layer == 0 ? light : lining, ramp(0.25f, 1.0f, v));
                if (v > 0.965f) {
                    return plain(s_.trim, w);
                }
                return layer == 0 ? art(c, s_.art, u * 0.75f, (v - 0.62f) / 0.34f, w, v > 0.62f ? 0.8f : 0.0f) : plain(c, w);
            }, 32, 18);
            if (s_.detail < 2) {
                break;
            }
        }
    }

    // Plates over the shoulder like the scales of a dragon, with a stone.
    void shoulder(int side, const Mat4& mirror) {
        const float big = (s_.armored ? 1.16f : 1.0f) * (s_.woman ? 0.80f : 1.0f);
        const Color steel = s_.armored ? mix(s_.accent, iron(rgb(0xE4ECF6)), 0.70f) : mix(s_.accent, rgb(0x2A2428), 0.50f);
        for (int i = 0; i < 4; ++i) {
            const float k = static_cast<float>(i);
            b_.in(kUpperArmLeft + side, mirror);
            b_.sheet(Kind::kMetal, [&](float u, float v) {
                const float x = u * 2.0f - 1.0f;
                const float a = kPi * 0.5f - x * (1.36f - 0.12f * k);
                const float c = 0.16f + (1.18f + 0.03f * k) * v;
                const float r = (0.0800f - 0.0035f * k + 0.012f * v * v) * big;
                // Every plate ends in three points and lifts away at its edge.
                const float point = (0.020f * bell(x, 0.20f) + 0.010f * (bell(x - 0.62f, 0.14f) + bell(x + 0.62f, 0.14f))) * std::pow(v, 3.0f);
                return Vec3{std::sin(a) * std::sin(c) * r - 0.010f, std::cos(c) * r * 0.92f - 0.034f * k * big - point - 0.002f, std::cos(a) * std::sin(c) * r};
            }, [&](float u, float v) {
                const Weights w = Weights::two(kUpperArmLeft + side, kChest, 0.45f - 0.13f * k);
                const float edge = std::max(v, std::fabs(u * 2.0f - 1.0f) * 1.01f);
                return edge > 0.90f ? plain(s_.trim, w) : art(steel, i == 0 ? s_.art : Art::kBand, u * 0.45f + 0.1f, i == 0 ? v : (v - 0.45f) / 0.42f, w, i == 0 || v > 0.45f ? 0.95f : 0.0f);
            }, 34, 12);
        }
        // A horn of gold that sweeps up, and the stone.
        const Weights hold = Weights::two(kUpperArmLeft + side, kChest, 0.45f);
        b_.in(kUpperArmLeft + side, mirror);
        const std::vector<Vec3> horn{{0.030f, 0.070f * big, 0.020f}, {0.062f * big, 0.092f * big, 0.010f}, {0.082f * big, 0.106f * big, -0.012f}, {0.094f * big, 0.128f * big, -0.034f}};
        b_.sheet(Kind::kMetal, [&](float u, float v) {
            const float a = -u * 2.0f * kPi;
            const float r = 0.0125f * std::pow(1.0f - v, 0.8f) + 0.0004f;
            return along(horn, v) + Vec3{std::cos(a) * r * 0.5f, std::cos(a) * r * 0.8f, std::sin(a) * r * 1.3f};
        }, [&](float, float) { return plain(s_.trim, hold); }, 10, 12);
        b_.sheet(Kind::kGem, [&](float u, float v) {
            const float a = u * 2.0f * kPi;
            const float d = 0.02f + v * (kPi - 0.04f);
            return Vec3{0.0760f * big, 0.036f * big, 0.0f} + Vec3{0.0110f * std::sin(a) * std::sin(d), -0.0165f * std::cos(d), 0.0130f * std::cos(a) * std::sin(d)};
        }, [&](float, float) { return plain(s_.gem, hold); }, 14, 10);
    }

    void hand(float sign) {
        const int side = sign > 0.0f ? 0 : 1;
        const float k = s_.woman ? 0.86f : 1.0f;
        const Color skin = skinOf(s_).withAlpha(0.0f);
        b_.in(kForearmLeft + side, Mat4::scaling({sign, 1.0f, 1.0f}));
        b_.tube(Kind::kSkin, {{0.0f, -0.205f, 0.0f}, {0.0f, -0.235f, 0.0f}, {0.0f, -0.262f, 0.001f}}, [k](float v) { return (0.0255f - 0.0040f * v) * k; }, skin, 14);
        b_.ball(Kind::kSkin, {0.0f, -0.280f, 0.003f}, {0.0170f * k, 0.040f, 0.0320f * k}, skin, 14, 10);
        for (int i = 0; i < 4; ++i) {
            const float z = (0.0262f - static_cast<float>(i) * 0.0160f) * k;
            const float low = i == 0 || i == 3 ? 0.006f : 0.0f;
            b_.tube(Kind::kSkin, {{0.004f, -0.300f, z}, {0.002f, -0.324f + low, z}, {-0.012f, -0.338f + low, z}, {-0.026f, -0.328f + low, z}, {-0.029f, -0.310f + low, z}},
                    [k](float v) { return (0.0078f - 0.0022f * v) * k; }, skin, 8);
        }
        b_.tube(Kind::kSkin, {{-0.004f, -0.264f, 0.026f * k}, {-0.014f, -0.286f, 0.038f * k}, {-0.026f, -0.304f, 0.034f * k}}, [k](float v) { return (0.0092f - 0.0030f * v) * k; }, skin, 8);
    }

    void leg(float sign) {
        const int side = sign > 0.0f ? 0 : 1;
        const float k = s_.woman ? 0.80f : 1.0f;
        const Color cloth = s_.clothes == Style::Clothes::kCoat ? rgb(0x17171C) : s_.woman ? mix(s_.inner, s_.accent, 0.15f) : mix(s_.cloth, rgb(0x2A2630), 0.60f);
        const Color leather = s_.woman && s_.clothes != Style::Clothes::kCoat ? mix(s_.accent, rgb(0xF0EAE8), 0.55f) : s_.armored ? mix(s_.accent, iron(rgb(0xD0DAE6)), s_.warlord ? 0.90f : 0.55f) : rgb(0x1E1A1C);
        const auto knee = [side](float y) { return Weights::two(kThighLeft + side, kShinLeft + side, ramp(-kThighLength + 0.06f, -kThighLength - 0.05f, y)); };
        b_.in(kThighLeft + side, Mat4::scaling({sign, 1.0f, 1.0f}));
        b_.sheet(Kind::kCloth, [&](float u, float v) {
            const float a = u * 2.0f * kPi;
            const float y = 0.060f - 0.560f * v;
            const float r = (0.0560f + 0.034f * std::pow(1.0f - v, 0.8f) - 0.045f * ramp(0.22f, 0.0f, v)) * k * (1.0f + 0.016f * std::sin(a * 5.0f + v * 11.0f) * v);
            return Vec3{std::sin(a) * r, y, std::cos(a) * r * 1.04f};
        }, [&](float, float v) { return plain(mix(cloth, kInk, 0.15f * v), knee(0.060f - 0.560f * v)); }, 20, 20);
        // A tall boot that follows the calf.
        b_.in(kShinLeft + side, Mat4::scaling({sign, 1.0f, 1.0f}));
        const auto calf = [k](float a, float v) {
            const float y = -0.392f + 0.360f * v;
            const float back = 0.0150f * bell(v - 0.70f, 0.20f) * (0.6f - 0.6f * std::cos(a));
            const float r = (0.0405f + 0.0180f * v + back + 0.0020f * std::sin(v * 52.0f + std::sin(a) * 2.0f) * bell(v - 0.10f, 0.09f)) * k;
            return Vec3{std::sin(a) * r, y + 0.030f * std::max(0.0f, std::cos(a)) * ramp(0.85f, 1.0f, v), std::cos(a) * r - 0.006f * std::sin(v * kPi)};
        };
        const Weights shin = Weights::one(kShinLeft + side);
        b_.sheet(Kind::kLeather, [&](float u, float v) { return calf(u * 2.0f * kPi, v); }, [&](float u, float v) {
            const Color c = mix(mix(leather, kInk, 0.30f), leather, v);
            const Weights w = v < 0.10f ? Weights::two(kFootLeft + side, kShinLeft + side, ramp(0.0f, 0.10f, v)) : shin;
            return v > 0.80f ? art(mix(s_.accent, kInk, 0.15f), Art::kBand, u * 0.7f, 1.0f - (v - 0.80f) / 0.20f, w) : plain(c, w);
        }, 26, 24);
        for (const float v : {0.80f, 0.995f, 0.17f}) {
            b_.sheet(Kind::kMetal, [&](float u, float t) {
                Vec3 p = calf(u * 2.0f * kPi, v);
                const float more = 1.0f + 0.055f * std::sin(t * kPi);
                return Vec3{p.x * more, p.y - 0.004f + 0.008f * t, p.z * more};
            }, [&](float, float) { return plain(s_.trim, shin); }, 26, 4);
        }
        if (!s_.woman) {
            const Color steel = s_.armored ? mix(s_.accent, iron(rgb(0xE4ECF6)), 0.70f) : mix(s_.accent, rgb(0x2A2428), 0.50f);
            b_.sheet(Kind::kMetal, [&](float u, float v) {
                const float a = (u * 2.0f - 1.0f) * 1.10f * std::sin(0.35f + v * 2.45f);
                return Vec3{std::sin(a) * 0.0700f, -0.200f + 0.235f * v, std::cos(a) * 0.0735f + 0.006f * std::sin(v * kPi) + 0.004f * bell(u - 0.5f, 0.08f)};
            }, [&](float u, float v) {
                const float edge = std::max(std::fabs(u * 2.0f - 1.0f), std::fabs(v * 2.0f - 1.0f));
                return edge > 0.86f ? plain(s_.trim, shin) : art(steel, Art::kPanel, u * 0.4f, 1.0f - v, shin, 0.9f);
            }, 18, 14);
        }
    }

    void foot(float sign) {
        const int side = sign > 0.0f ? 0 : 1;
        const float k = s_.woman ? 0.84f : 1.0f;
        const Color leather = s_.woman && s_.clothes != Style::Clothes::kCoat ? mix(s_.accent, rgb(0xF0EAE8), 0.55f) : s_.armored ? mix(s_.accent, iron(rgb(0xD0DAE6)), s_.warlord ? 0.90f : 0.45f) : rgb(0x1E1A1C);
        const Weights w = Weights::one(kFootLeft + side);
        b_.in(kFootLeft + side, Mat4::scaling({sign, 1.0f, 1.0f}));
        b_.ball(Kind::kLeather, {0.0f, -0.014f, -0.004f}, {0.0430f * k, 0.0500f, 0.0470f * k}, leather.withAlpha(0.0f), 16, 10);
        // Shoe with a raised tip on a flat sole, 0.092 below the ankle.
        b_.sheet(Kind::kLeather, [&](float u, float v) {
            const float a = u * 2.0f * kPi;
            const float d = 0.02f + v * (kPi - 0.04f);
            Vec3 p{std::sin(a) * std::sin(d), std::cos(d), std::cos(a) * std::sin(d)};
            if (p.y > 0.0f) {
                p.y *= 1.0f - 0.42f * std::max(0.0f, p.z);
            }
            p.x *= 1.0f - 0.18f * std::max(0.0f, p.z) * std::max(0.0f, p.z) + 0.10f * std::sin(p.z * 2.0f);
            p.y = std::max(p.y, -0.84f) + 0.30f * std::pow(std::max(0.0f, p.z), 4.0f);
            return Vec3{p.x * 0.0440f * k, -0.058f + p.y * 0.0400f, 0.040f + p.z * 0.1120f * k};
        }, [&](float, float v) { return plain(v > 0.62f && v < 0.72f ? s_.trim : v >= 0.72f ? rgb(0x121014) : leather, w); }, 24, 18);
    }

    // Four panels move the skirt. Neighbours share the cloth between them.
    static Weights skirtAt(float a, float down) {
        const float x = std::sin(a);
        const float z = std::cos(a);
        const float left = ramp(-0.34f, 0.34f, x);
        const float back = ramp(0.34f, -0.34f, z);
        const float low = ramp(kSkirtStep - 0.16f, kSkirtStep + 0.14f, down);
        const float held = 1.0f - ramp(0.0f, 0.07f, down);
        struct Share { int bone; float part; } all[4] = {{0, left * (1.0f - back)}, {1, (1.0f - left) * (1.0f - back)}, {2, left * back}, {3, (1.0f - left) * back}};
        std::sort(all, all + 4, [](const Share& p, const Share& q) { return p.part > q.part; });
        Weights w;
        if (held > 0.0f) {
            w.bone = {kHips, static_cast<uint8_t>(kSkirtFrontLeft0 + all[0].bone), static_cast<uint8_t>(kSkirtFrontLeft0 + all[1].bone), 0};
            w.part = {held, all[0].part * (1.0f - held), all[1].part * (1.0f - held), 0.0f};
            return w;
        }
        for (std::size_t i = 0; i < 2; ++i) {
            w.bone[i * 2] = static_cast<uint8_t>(kSkirtFrontLeft0 + all[i].bone);
            w.bone[i * 2 + 1] = static_cast<uint8_t>(kSkirtFrontLeft1 + all[i].bone);
            w.part[i * 2] = all[i].part * (1.0f - low);
            w.part[i * 2 + 1] = all[i].part * low;
        }
        return w;
    }

    Vec3 skirtPoint(float a, float down, float lift) const {
        const float t = down / 0.80f;
        const float flare = s_.woman ? 0.98f : s_.clothes == Style::Clothes::kCoat ? 0.50f : 0.66f;
        const float fold = 0.0145f * (std::sin(a * 11.0f) + 0.45f * std::sin(a * 23.0f + 1.0f)) * std::pow(t, 0.75f);
        const float hip = 1.0f - std::exp(-t * 13.0f);
        const float wide = 1.0f + flare * std::pow(t, 1.25f) * 0.85f;
        const Vec3 waist = trunk_.at(kPi * 0.5f, 0.0f, 0.0f);
        const Vec3 front = trunk_.at(0.0f, 0.0f, 0.0f);
        const float x = waist.x + ((s_.woman ? 0.182f : 0.196f) - waist.x) * hip;
        const float z = front.z + ((s_.woman ? 0.138f : 0.146f) - front.z) * hip;
        const float back = std::max(0.0f, -std::cos(a));
        return {std::sin(a) * (x * wide + fold + lift), 0.022f - down, std::cos(a) * (z * wide + 0.02f * t + 0.07f * back * t * t + fold + lift)};
    }

    void skirt(float length, float lift, bool lower) {
        const bool coat = s_.clothes == Style::Clothes::kCoat;
        const float open = lower ? (coat ? 0.40f : s_.warlord ? 0.62f : 0.0f) : s_.woman ? 0.62f : s_.warlord ? 0.85f : 0.50f;
        const Color top = lower && !coat ? mix(s_.cloth, s_.accent, s_.woman ? 0.10f : 0.30f) : s_.cloth;
        const Color hem = coat ? mix(s_.cloth, s_.accent, 0.60f) : lower ? mix(s_.cloth, s_.accent, s_.woman ? 0.62f : 0.55f) : mix(s_.cloth, s_.accent, s_.woman ? 0.28f : 0.10f);
        const auto angle = [open](float u) { return open + (2.0f * kPi - 2.0f * open) * u; };
        // Open layers end in a slanted line at the front.
        const auto longAt = [&](float a) {
            const float front = 0.5f + 0.5f * std::cos(a);
            return length * (1.0f + (lower ? 0.05f : 0.12f) * (1.0f - front) - (open > 0.0f ? 0.16f * std::pow(front, 4.0f) : 0.0f));
        };
        b_.in(kHips);
        const auto at = [&](float u, float v, float more) { return skirtPoint(angle(u), longAt(angle(u)) * v, lift + more); };
        const float high = (lower ? 0.210f : 0.165f) * (s_.woman || coat ? 1.0f : 0.62f);  // of the embroidery
        b_.sheet(Kind::kSilk, [&](float u, float v) { return at(u, v, 0.0f); }, [&](float u, float v) {
            const float a = angle(u);
            const float down = longAt(a) * v;
            const float shade = 0.20f * (0.5f - 0.5f * std::sin(a * 11.0f)) * v;
            const Color c = mix(mix(top, hem, ramp(0.35f, 1.0f, v)), kInk, shade);
            const float row = (down - (longAt(a) - high - 0.012f)) / high;
            return art(c, s_.art, (a - kPi) * (lower ? 0.300f : 0.310f), row, skirtAt(a, down), row > 0.0f ? 1.0f : 0.0f);
        }, 84, 18);
        // Lines of gold along the hem and the open edges.
        for (const float place : {0.004f, high + 0.016f}) {
            b_.sheet(Kind::kMetal, [&](float u, float v) {
                const float l = longAt(angle(u));
                return at(u, (l - place - 0.0065f * (1.0f - v)) / l, 0.0018f);
            }, [&](float u, float) { return plain(s_.trim, skirtAt(angle(u), longAt(angle(u)) - place)); }, 84, 1);
            if (s_.detail == 0) {
                break;
            }
        }
        if (open <= 0.0f) {
            return;
        }
        for (const float u : {0.0f, 1.0f}) {
            b_.sheet(Kind::kMetal, [&](float k, float v) {
                Vec3 p = at(u, v, 0.0020f + 0.002f * std::sin(k * kPi));
                p.x += (k - 0.5f) * 0.010f;
                return p;
            }, [&](float, float v) { return plain(s_.trim, skirtAt(angle(u), longAt(angle(u)) * v)); }, 3, 20);
        }
    }

    // The long panel that hangs from the belt in front.
    void panel(float turn, float length, float half) {
        b_.in(kHips);
        const auto at = [&](float u, float v, float lift) {
            const float x = u * 2.0f - 1.0f;
            const float a = turn + x * (half - 0.05f * v);
            const float down = length * v + 0.055f * (1.0f - std::fabs(x)) * v;
            Vec3 p = skirtPoint(a, down, 0.0f);
            // Flat in front of all folds.
            const float t = down / 0.80f;
            p.z = std::max(p.z, skirtPoint(0.0f, down, 0.0f).z * std::cos(a * 0.8f)) + 0.017f + 0.014f * t + lift;
            return p;
        };
        b_.sheet(Kind::kSilk, [&](float u, float v) { return at(u, v, 0.0f); }, [&](float u, float v) {
            const float a = turn + (u * 2.0f - 1.0f) * half;
            const Color c = mix(mix(s_.accent, kInk, 0.10f), s_.woman ? mix(s_.accent, kWhite, 0.4f) : mix(s_.accent, kInk, 0.35f), v);
            const Weights w = skirtAt(a, length * v);
            // The picture of the panel is wide, so it stands upright here.
            const float row = u;
            return art(c, Art::kPanel, v * 0.80f - 0.4f, row, w);
        }, 16, 30);
        for (const float u : {0.0f, 1.0f}) {
            b_.sheet(Kind::kMetal, [&](float k, float v) {
                Vec3 p = at(u, v, 0.0012f + 0.002f * std::sin(k * kPi));
                p.x += (k - 0.5f) * 0.009f;
                return p;
            }, [&](float, float v) { return plain(s_.trim, skirtAt(turn + (u * 2.0f - 1.0f) * half, length * v)); }, 3, 22);
        }
        b_.sheet(Kind::kMetal, [&](float u, float v) { return at(u, 0.988f + 0.012f * v, 0.0015f); },
                 [&](float u, float) { return plain(s_.trim, skirtAt(turn + (u * 2.0f - 1.0f) * half, length)); }, 14, 1);
        if (s_.detail < 2) {
            return;
        }
        // Three tassels at its point.
        for (int i = -1; i <= 1; ++i) {
            const Vec3 end = at(0.5f + 0.22f * static_cast<float>(i), 1.0f, 0.002f);
            const Weights w = skirtAt(0.0f, length);
            b_.sheet(Kind::kSilk, [&](float u, float v) {
                const float a = u * 2.0f * kPi;
                const float r = 0.0050f * (0.4f + bell(v - 0.18f, 0.10f)) + 0.0035f * v;
                return end + Vec3{std::sin(a) * r, -0.052f * v, std::cos(a) * r};
            }, [&](float, float v) { return plain(v < 0.25f ? s_.trim : s_.accent, w); }, 9, 8);
        }
    }

    CharacterBuilder& b_;
    const Style& s_;
    Trunk trunk_;
    Color deep_;
};

}  // namespace

float artRow(Art art, float down) {
    // Pixels from the upper edge of the picture, which is 1024 high.
    constexpr float kTop[] = {0.0f, 288.0f, 512.0f, 736.0f, 896.0f};
    constexpr float kHigh[] = {288.0f, 224.0f, 224.0f, 160.0f, 128.0f};
    const auto i = static_cast<std::size_t>(art);
    return 1.0f - (kTop[i] + 3.0f + (kHigh[i] - 6.0f) * down) / 1024.0f;
}

void addClothes(CharacterBuilder& b, const Style& s) { Tailor(b, s).run(); }

Style styleOf(const Item& outfit, const Item* hair, bool woman) {
    Style s;
    s.cloth = outfit.main;
    s.accent = outfit.accent;
    // Face, eyes and hair belong to the character, everything else to the clothes.
    s.woman = woman;
    s.hair = woman ? rgb(0x2A1B1E) : rgb(0x17141A);
    s.tips = woman ? rgb(0x4A2A34) : rgb(0x3A3038);
    s.iris = woman ? rgb(0x8A5CD8) : rgb(0x4A7AC0);
    const std::string_view id = outfit.shape();
    if (id == "crimson") {
        s.art = Art::kDragon;
        s.trim = rgb(0xE8B24C);
        s.inner = rgb(0xE8DCCB);
        s.gem = rgb(0xFF3A2E);
        s.energy = rgb(0xFF2A22);
        s.magic = Spark::Shape::kEmber;
    } else if (id == "azure") {
        s.armored = true;
        s.trim = rgb(0x9DB6D2);
        s.inner = rgb(0xF6F8FC);
        s.gem = rgb(0x3EB8FF);
        s.energy = rgb(0x48D0FF);
        s.magic = Spark::Shape::kShard;
    } else if (id == "jade") {
        s.art = Art::kLotus;
        s.gem = rgb(0x4ADCA0);
        s.energy = rgb(0x4AF0B0);
        s.magic = Spark::Shape::kPetal;
    } else if (id == "ink") {
        s.art = Art::kDragon;
        s.inner = rgb(0x3A3450);
        s.trim = rgb(0xB4A8D8);
        s.gem = rgb(0xA060FF);
        s.energy = rgb(0x9A4CFF);
        s.magic = Spark::Shape::kEmber;
    } else if (id == "sakura") {
        s.bare = woman;
        s.art = Art::kLotus;
        s.gem = rgb(0xFF7AB0);
        s.energy = rgb(0xFF78B4);
        s.magic = Spark::Shape::kPetal;
    } else if (id == "gold") {
        s.art = Art::kDragon;
        s.trim = rgb(0xF0BE50);
        s.inner = rgb(0xF4EAD6);
        s.gem = rgb(0xFF5A3A);
        s.energy = rgb(0xFFC640);
        s.magic = Spark::Shape::kEmber;
    } else if (id == "captain") {
        s.clothes = Style::Clothes::kCoat;
        s.art = Art::kBand;
        s.gem = rgb(0x6A6CFF);
        s.energy = rgb(0x7C80FF);
    } else if (id == "snow") {
        s.trim = rgb(0x8FB0D4);
        s.inner = rgb(0xFFFFFF);
        s.gem = rgb(0x58B8FF);
        s.energy = rgb(0x5AC8FF);
        s.magic = Spark::Shape::kSnow;
    } else if (id == "lotus") {
        s.bare = woman;
        s.art = Art::kLotus;
        s.gem = rgb(0xB468FF);
        s.energy = rgb(0xB050FF);
        s.magic = Spark::Shape::kPetal;
    } else if (id == "phoenix") {
        s.art = Art::kDragon;
        s.trim = rgb(0xF0BE50);
        s.gem = rgb(0xFF7A28);
        s.energy = rgb(0xFF7A28);
        s.magic = Spark::Shape::kEmber;
    } else if (id == "mage") {
        s.armored = true;
        s.warlord = !woman;
        s.art = Art::kDragon;
        s.trim = rgb(0xE8A23A);
        s.gem = rgb(0xFF4A1E);
        s.energy = rgb(0xFF6A1E);
        s.magic = Spark::Shape::kEmber;
    } else if (id == "angkor") {
        // These colors also stand in when the file of the model is missing.
        s.art = Art::kLotus;
        s.armored = true;
        s.trim = rgb(0xF0BE50);
        s.gem = rgb(0xFF3A2E);
        s.energy = rgb(0xFFC23A);
        s.magic = Spark::Shape::kStar;
    }
    if (hair != nullptr && std::string_view(hair->id) != "own") {
        s.hair = hair->main;
        s.tips = hair->accent;
    }
    return s;
}

}  // namespace totoyo::character
