#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <string_view>

#include "core/color.h"
#include "core/json.h"

namespace totoyo {

// How the lucky wheel and the lucky boxes look and move. The admin page chooses it (server/web/studio.js draws the same).
struct SpinStyle {
    enum class Shape { kPie, kPetals, kStar, kRound };
    enum class Motion { kSmooth, kLong, kBounce, kSteps, kBack, kTurbo };
    enum class Box { kChest, kLantern, kLotus, kEgg, kCrystal, kTemple, kNaga };
    enum class Open { kShake, kSpin, kFloat, kBurst, kUnlock, kDragon };

    // More things that fly around while a box opens. All of them can be used together.
    enum Layer : unsigned { kRings = 1, kDragons = 2, kBolts = 4, kBeam = 8, kPetals = 16, kStars = 32, kCoins = 64, kFire = 128, kSnow = 256 };
    static constexpr std::array<std::string_view, 9> kLayerWords{"rings", "dragons", "bolts", "beam", "petals", "stars", "coins", "fire", "snow"};

    Shape shape = Shape::kPie;
    Motion motion = Motion::kSmooth;
    Box box = Box::kChest;
    Open open = Open::kShake;
    float seconds = 5.2f;
    Color rim = rgb(0xFFE08A);
    Color deep = rgb(0xB06A14);
    Color hub = rgb(0xF08A10);
    Color lamp = rgb(0xE0483C);
    std::string back;  // effects behind the wheel or box, on the wheel, and when something is won
    std::string face;
    std::string win;
    // Of a box only. A picture of the box, one of the open box, and an effect that fills the screen while it opens.
    std::string picture;
    std::string opened;
    std::string show;
    unsigned layers = 0;
    float time = 2.9f;  // seconds until the prize comes out

    template <std::size_t N>
    static int placeOf(const std::array<std::string_view, N>& words, const std::string& word) {
        const auto at = std::find(words.begin(), words.end(), word);
        return at == words.end() ? 0 : static_cast<int>(at - words.begin());
    }
    static Color colorOf(const std::string& text, Color usual) {
        unsigned hex = 0;
        return text.size() == 7 && std::sscanf(text.c_str(), "#%6x", &hex) == 1 ? rgb(hex) : usual;
    }

    static SpinStyle of(const Json& j) {
        SpinStyle s;
        s.shape = static_cast<Shape>(placeOf<4>({"pie", "petals", "star", "round"}, j["shape"].text()));
        s.motion = static_cast<Motion>(placeOf<6>({"smooth", "long", "bounce", "steps", "back", "turbo"}, j["motion"].text()));
        s.box = static_cast<Box>(placeOf<7>({"chest", "lantern", "lotus", "egg", "crystal", "temple", "naga"}, j["box"].text()));
        s.open = static_cast<Open>(placeOf<6>({"shake", "spin", "float", "burst", "unlock", "dragon"}, j["open"].text()));
        if (j.has("seconds")) {
            s.seconds = std::clamp(static_cast<float>(j["seconds"].real()), 2.0f, 12.0f);
        }
        s.rim = colorOf(j["rim"].text(), s.rim);
        s.deep = colorOf(j["deep"].text(), s.deep);
        s.hub = colorOf(j["hub"].text(), s.hub);
        s.lamp = colorOf(j["lamp"].text(), s.lamp);
        s.back = j["back"].text();
        s.face = j["face"].text();
        s.win = j["win"].text();
        s.picture = j["picture"].text();
        s.opened = j["opened"].text();
        s.show = j["show"].text();
        for (const Json& word : j["layers"].list()) {
            for (std::size_t i = 0; i < kLayerWords.size(); ++i) {
                s.layers |= word.text() == kLayerWords[i] ? 1u << i : 0u;
            }
        }
        s.layers |= s.open == Open::kUnlock ? kRings : s.open == Open::kDragon ? kDragons : 0u;
        if (j.has("time")) {
            s.time = std::clamp(static_cast<float>(j["time"].real()), 1.0f, 8.0f);
        }
        return s;
    }

    // How far the wheel is after a part t of its time, from 0 to 1. slice: one prize, as a part of the whole way.
    float wayAt(float t, float slice) const {
        t = std::clamp(t, 0.0f, 1.0f);
        const float rest = 1.0f - t;
        switch (motion) {
            case Motion::kSmooth: break;
            case Motion::kLong: return 1.0f - std::pow(rest, 6.5f);
            case Motion::kBounce:
                // Goes a little too far and swings back.
                return 1.0f - std::pow(rest, 3.0f) + slice * 0.42f * std::sin(t * t * 6.2831853f * 1.5f) * t * rest * 4.0f;
            case Motion::kSteps: {
                // Falls from prize to prize like a heavy cog.
                const float way = (1.0f - std::pow(rest, 3.6f)) / slice;
                const float whole = std::floor(way);
                const float in = way - whole;
                return t >= 1.0f ? 1.0f : std::min(1.0f, (whole + in * in * in * in) * slice);
            }
            case Motion::kBack: {
                // Pulls back first, like a bow.
                constexpr float kPull = 0.16f;
                if (t < kPull) {
                    return -slice * 0.9f * std::sin(t / kPull * 1.5707963f);
                }
                const float r = 1.0f - (t - kPull) / (1.0f - kPull);
                const float way = 1.0f - r * r * r * r;
                return -slice * 0.9f * (1.0f - way) + way;
            }
            case Motion::kTurbo: return t < 0.55f ? t * 1.50f : 1.0f - 0.175f * std::pow(rest / 0.45f, 3.86f);
        }
        return 1.0f - rest * rest * rest * rest;
    }

    // How far the edge of a slice is from the middle, f from 0 to 1 across it.
    float edgeAt(float f) const {
        switch (shape) {
            case Shape::kPetals: return 0.80f + 0.20f * std::pow(std::sin(f * 3.1415927f), 0.6f);
            case Shape::kStar: return 1.0f - 0.24f * std::fabs(2.0f * f - 1.0f);
            default: return 1.0f;
        }
    }
};

}  // namespace totoyo
