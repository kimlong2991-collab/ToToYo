#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace totoyo {

// Reads values from a file in memory. Never reads past the end: ok() turns false instead,
// so a damaged file is refused and cannot crash the game.
class ByteReader {
public:
    explicit ByteReader(const std::vector<uint8_t>& bytes) : bytes_(bytes) {}

    template <typename T>
    T read() {
        T value{};
        if (const uint8_t* source = skip(sizeof(T))) {
            std::memcpy(&value, source, sizeof(T));
        }
        return value;
    }

    // Returns the start of the next size bytes, or nullptr if there are not that many.
    const uint8_t* skip(std::size_t size) {
        if (!ok_ || size > bytes_.size() - position_) {
            ok_ = false;
            return nullptr;
        }
        const uint8_t* start = bytes_.data() + position_;
        position_ += size;
        return start;
    }

    bool ok() const { return ok_; }

private:
    const std::vector<uint8_t>& bytes_;
    std::size_t position_ = 0;
    bool ok_ = true;
};

}  // namespace totoyo
