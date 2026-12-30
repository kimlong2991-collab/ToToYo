#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace totoyo {

// SHA-256 of data that comes in pieces.
class Sha256 {
public:
    void add(const void* data, std::size_t size) {
        const auto* bytes = static_cast<const uint8_t*>(data);
        length_ += size;
        while (size > 0) {
            const std::size_t part = std::min(size, block_.size() - held_);
            std::copy(bytes, bytes + part, block_.begin() + static_cast<std::ptrdiff_t>(held_));
            held_ += part;
            bytes += part;
            size -= part;
            if (held_ == block_.size()) {
                mix();
                held_ = 0;
            }
        }
    }
    // 64 letters. Nothing can be added after it.
    std::string text() {
        const uint64_t bits = length_ * 8;
        const uint8_t end = 0x80;
        const uint8_t zero = 0;
        add(&end, 1);
        while (held_ != 56) {
            add(&zero, 1);
        }
        std::array<uint8_t, 8> size{};
        for (std::size_t i = 0; i < 8; ++i) {
            size[i] = static_cast<uint8_t>(bits >> ((7 - i) * 8));
        }
        add(size.data(), size.size());
        std::string out;
        for (const uint32_t v : h_) {
            for (int i = 28; i >= 0; i -= 4) {
                out.push_back("0123456789abcdef"[(v >> i) & 15u]);
            }
        }
        return out;
    }

private:
    void mix() {
        static constexpr std::array<uint32_t, 64> k{
                0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
                0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
                0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
                0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
        const auto turn = [](uint32_t v, int n) { return (v >> n) | (v << (32 - n)); };
        std::array<uint32_t, 64> w{};
        for (std::size_t i = 0; i < 16; ++i) {
            for (std::size_t b = 0; b < 4; ++b) {
                w[i] = (w[i] << 8) | block_[i * 4 + b];
            }
        }
        for (std::size_t i = 16; i < 64; ++i) {
            const uint32_t a = turn(w[i - 15], 7) ^ turn(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const uint32_t b = turn(w[i - 2], 17) ^ turn(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + a + w[i - 7] + b;
        }
        std::array<uint32_t, 8> s = h_;
        for (std::size_t i = 0; i < 64; ++i) {
            const uint32_t a = s[7] + (turn(s[4], 6) ^ turn(s[4], 11) ^ turn(s[4], 25)) + ((s[4] & s[5]) ^ (~s[4] & s[6])) + k[i] + w[i];
            const uint32_t b = (turn(s[0], 2) ^ turn(s[0], 13) ^ turn(s[0], 22)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
            s = {a + b, s[0], s[1], s[2], s[3] + a, s[4], s[5], s[6]};
        }
        for (std::size_t i = 0; i < 8; ++i) {
            h_[i] += s[i];
        }
    }

    std::array<uint32_t, 8> h_{0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::array<uint8_t, 64> block_{};
    std::size_t held_ = 0;
    uint64_t length_ = 0;
};

inline std::string sha256(std::string_view text) {
    Sha256 sum;
    sum.add(text.data(), text.size());
    return sum.text();
}

}  // namespace totoyo
