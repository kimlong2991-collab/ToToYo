#pragma once

#include <array>
#include <cstdint>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace totoyo {

enum class Face { kTitle, kBody, kIcons };

// Same order as ICONS in tools/build_font.py.
enum class Icon : uint8_t {
    kGear, kCart, kGift, kPerson, kSword, kPaw, kTeam, kDownload, kPlay, kBack, kCheck, kLock,
    kCoin, kPause, kClose, kSky, kInfo, kRun, kJump, kCrouch,
    kProne, kParachute, kMap, kBullet, kAim, kReload, kGrenade, kMedkit, kBag, kRifle, kPistol,
    kFist, kTarget, kShirt, kTurtle, kTrash, kPlus, kInfinity, kCan, kStar, kGem, kLeanLeft, kLeanRight, kMotorcycle,
    kHorn, kExit, kScope, kFootsteps, kAirdrop, kDoor, kBoat,
    kDance, kChat, kMic, kMicOff, kSpeaker, kSpeakerOff, kCount
};

struct Glyph {
    uint16_t x = 0, y = 0, width = 0, height = 0;  // place in the atlas, in pixels
    float left = 0.0f, top = 0.0f, advance = 0.0f;  // in font sizes, from the baseline
};

// Letters and icons from assets/ui.font, made by tools/build_font.py.
class Font {
public:
    bool parse(const std::vector<uint8_t>& file);

    const Glyph& glyph(Face face, char code) const;
    float kerning(Face face, char left, char right) const;
    // Height of a capital letter, in font sizes.
    float capitalHeight(Face face) const { return faces_[index(face)].capital; }
    float measure(Face face, float size, std::string_view text) const;

    int atlasSize() const { return atlasSize_; }
    float glyphPixels() const { return glyphPixels_; }
    float spread() const { return spread_; }
    const std::vector<uint8_t>& atlas() const { return atlas_; }

private:
    struct FaceData {
        std::array<Glyph, 128> glyphs{};
        std::unordered_map<uint16_t, float> kerning;
        float capital = 0.7f;
    };
    static std::size_t index(Face face) { return static_cast<std::size_t>(face); }

    std::array<FaceData, 3> faces_;
    std::vector<uint8_t> atlas_;
    int atlasSize_ = 0;
    float glyphPixels_ = 1.0f;
    float spread_ = 1.0f;
};

}  // namespace totoyo
