#include "render/font.h"

#include <cstring>

#include "core/byte_reader.h"

namespace totoyo {

bool Font::parse(const std::vector<uint8_t>& file) {
    ByteReader reader(file);
    const uint8_t* magic = reader.skip(4);
    if (magic == nullptr || std::memcmp(magic, "TFT1", 4) != 0) {
        return false;
    }
    atlasSize_ = reader.read<uint16_t>();
    const auto faceCount = reader.read<uint16_t>();
    glyphPixels_ = reader.read<float>();
    spread_ = reader.read<float>();
    if (faceCount != faces_.size()) {
        return false;
    }
    for (FaceData& face : faces_) {
        const auto glyphCount = reader.read<uint16_t>();
        const auto pairCount = reader.read<uint16_t>();
        face.capital = reader.read<float>();
        for (int i = 0; i < glyphCount && reader.ok(); ++i) {
            const auto code = reader.read<uint16_t>();
            Glyph glyph;
            glyph.x = reader.read<uint16_t>();
            glyph.y = reader.read<uint16_t>();
            glyph.width = reader.read<uint16_t>();
            glyph.height = reader.read<uint16_t>();
            glyph.left = reader.read<float>();
            glyph.top = reader.read<float>();
            glyph.advance = reader.read<float>();
            if (code < face.glyphs.size()) {
                face.glyphs[code] = glyph;
            }
        }
        for (int i = 0; i < pairCount && reader.ok(); ++i) {
            const auto left = reader.read<uint16_t>();
            const auto right = reader.read<uint16_t>();
            face.kerning[static_cast<uint16_t>(left << 8 | right)] = reader.read<float>();
        }
    }
    const auto size = static_cast<std::size_t>(atlasSize_) * static_cast<std::size_t>(atlasSize_);
    const uint8_t* pixels = reader.skip(size);
    if (pixels == nullptr) {
        return false;
    }
    atlas_.assign(pixels, pixels + size);
    return true;
}

const Glyph& Font::glyph(Face face, char code) const {
    const auto place = static_cast<unsigned char>(code);
    return faces_[index(face)].glyphs[place < 128 ? place : '?'];
}

float Font::kerning(Face face, char left, char right) const {
    const auto& pairs = faces_[index(face)].kerning;
    const auto found = pairs.find(static_cast<uint16_t>(static_cast<unsigned char>(left) << 8 |
                                                        static_cast<unsigned char>(right)));
    return found != pairs.end() ? found->second : 0.0f;
}

float Font::measure(Face face, float size, std::string_view text) const {
    float width = 0.0f;
    for (std::size_t i = 0; i < text.size(); ++i) {
        width += glyph(face, text[i]).advance;
        if (i > 0) {
            width += kerning(face, text[i - 1], text[i]);
        }
    }
    return width * size;
}

}  // namespace totoyo
