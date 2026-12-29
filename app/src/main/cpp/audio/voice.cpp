#include "audio/voice.h"

#include <algorithm>
#include <cmath>

namespace totoyo {
namespace {

constexpr int kSteps[89] = {7,    8,    9,    10,   11,   12,   13,   14,   16,   17,   19,   21,   23,   25,   28,   31,   34,   37,   41,    45,    50,    55,    60,
                            66,   73,   80,   88,   97,   107,  118,  130,  143,  157,  173,  190,  209,  230,  253,  279,  307,  337,  371,   408,   449,   494,   544,
                            598,  658,  724,  796,  876,  963,  1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327,  3660,  4026,  4428,  4871,
                            5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
constexpr int kNext[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

// Both sides do exactly the same steps, so the sound does not drift apart.
struct Guess {
    int value = 0;
    int index = 0;

    int read(int code) {
        const int step = kSteps[index];
        int change = step >> 3;
        change += (code & 1) != 0 ? step >> 2 : 0;
        change += (code & 2) != 0 ? step >> 1 : 0;
        change += (code & 4) != 0 ? step : 0;
        value = std::clamp(value + ((code & 8) != 0 ? -change : change), -32768, 32767);
        index = std::clamp(index + kNext[code & 7], 0, 88);
        return value;
    }
    int write(int sample) {
        const int step = kSteps[index];
        const int gap = sample - value;
        int code = std::min(7, std::abs(gap) * 4 / step) | (gap < 0 ? 8 : 0);
        read(code);
        return code;
    }
};

}  // namespace

void encodeVoice(const int16_t* samples, std::string* to) {
    // A step that fits the beginning, so that the first milliseconds are clean too.
    int change = 0;
    for (std::size_t i = 1; i < 24; ++i) {
        change = std::max(change, std::abs(samples[i] - samples[i - 1]));
    }
    Guess guess;
    guess.value = samples[0];
    while (guess.index < 88 && kSteps[guess.index] < change) {
        ++guess.index;
    }
    to->clear();
    to->push_back(static_cast<char>(guess.value & 0xFF));
    to->push_back(static_cast<char>((guess.value >> 8) & 0xFF));
    to->push_back(static_cast<char>(guess.index));
    for (std::size_t i = 0; i < kVoicePiece; i += 2) {
        const int low = guess.write(samples[i]);
        const int high = guess.write(samples[i + 1]);
        to->push_back(static_cast<char>(low | (high << 4)));
    }
}

bool decodeVoice(const uint8_t* data, std::size_t size, std::array<int16_t, kVoicePiece>* to) {
    if (size != kVoiceBytes || data[2] > 88) {
        return false;
    }
    Guess guess;
    guess.value = static_cast<int16_t>(static_cast<uint16_t>(data[0] | (data[1] << 8)));
    guess.index = data[2];
    for (std::size_t i = 0; i < kVoicePiece; i += 2) {
        const int both = data[3 + i / 2];
        (*to)[i] = static_cast<int16_t>(guess.read(both & 15));
        (*to)[i + 1] = static_cast<int16_t>(guess.read(both >> 4));
    }
    return true;
}

void VoiceEncoder::feed(const int16_t* samples, std::size_t count, int rate) {
    if (rate < 4000 || waiting_.size() > static_cast<std::size_t>(kVoiceRate)) {
        waiting_.clear();
        return;
    }
    const double step = static_cast<double>(kVoiceRate) / rate;
    // Faster microphones: the average of all samples that belong to one, so that no high tone folds back.
    const float soft = rate > kVoiceRate ? std::min(1.0f, 1.9f * static_cast<float>(step)) : 1.0f;
    for (std::size_t i = 0; i < count; ++i) {
        const float sample = static_cast<float>(samples[i]);
        const float now = last_ + (sample - last_) * soft;
        at_ += step;
        while (at_ >= 1.0) {
            at_ -= 1.0;
            const float part = static_cast<float>(1.0 - at_ / step);
            const float value = last_ + (now - last_) * std::clamp(part, 0.0f, 1.0f);
            low_ = 0.965f * (low_ + value - before_);  // below about 90 Hz
            before_ = value;
            waiting_.push_back(static_cast<int16_t>(std::clamp(low_, -32767.0f, 32767.0f)));
        }
        last_ = now;
    }
}

bool VoiceEncoder::take(std::string* piece) {
    while (waiting_.size() >= kVoicePiece) {
        std::array<int16_t, kVoicePiece> now;
        std::copy_n(waiting_.begin(), kVoicePiece, now.begin());
        waiting_.erase(waiting_.begin(), waiting_.begin() + static_cast<std::ptrdiff_t>(kVoicePiece));
        double sum = 0.0;
        int most = 1;
        for (const int16_t s : now) {
            sum += static_cast<double>(s) * s;
            most = std::max(most, std::abs(static_cast<int>(s)));
        }
        const float loud = static_cast<float>(std::sqrt(sum / static_cast<double>(kVoicePiece))) / 32768.0f;
        // The room gets quieter at once and louder only slowly.
        noise_ = std::clamp(loud < noise_ ? noise_ + (loud - noise_) * 0.30f : noise_ + (loud - noise_) * 0.006f, 0.0008f, 0.05f);
        const bool speech = loud > std::max(0.0045f, noise_ * 2.4f);
        hold_ = speech ? 7 : std::max(0, hold_ - 1);
        if (speech) {
            // Quiet speakers get louder, loud ones quieter.
            const float wanted = std::clamp(0.11f / loud, 0.5f, 7.0f);
            gain_ += (wanted - gain_) * (wanted < gain_ ? 0.5f : 0.12f);
        }
        const float gain = std::min(gain_, 31000.0f / static_cast<float>(most));
        level_ = level_ * 0.4f + 0.6f * std::min(1.0f, loud * gain * 6.0f) * (hold_ > 0 ? 1.0f : 0.3f);
        if (hold_ <= 0) {
            continue;
        }
        for (int16_t& s : now) {
            s = static_cast<int16_t>(std::clamp(static_cast<float>(s) * gain, -32767.0f, 32767.0f));
        }
        encodeVoice(now.data(), piece);
        return true;
    }
    return false;
}

void VoiceLine::push(const std::array<int16_t, kVoicePiece>& samples) {
    const std::size_t at = written_.load(std::memory_order_relaxed);
    if (at - read_.load(std::memory_order_acquire) + kVoicePiece > kRoom) {
        return;  // nobody plays it
    }
    for (std::size_t i = 0; i < kVoicePiece; ++i) {
        samples_[(at + i) % kRoom] = samples[i];
    }
    written_.store(at + kVoicePiece, std::memory_order_release);
}

void VoiceLine::place(float volume, float side) {
    volume_.store(volume, std::memory_order_relaxed);
    side_.store(side, std::memory_order_relaxed);
}

float VoiceLine::waiting() const {
    return static_cast<float>(written_.load(std::memory_order_relaxed) - read_.load(std::memory_order_relaxed)) / static_cast<float>(kVoiceRate);
}

void VoiceLine::render(float* out, int frames, int rate) {
    const std::size_t end = written_.load(std::memory_order_acquire);
    std::size_t at = read_.load(std::memory_order_relaxed);
    if (!running_) {
        if (end - at < kStart) {
            return;
        }
        running_ = true;
        part_ = 0.0;
        fade_ = 0.0f;
    }
    if (end - at > kMost) {
        at = end - kStart;  // too far behind: go on with what is new
    }
    const double step = static_cast<double>(kVoiceRate) / rate;
    const float angle = (std::clamp(side_.load(std::memory_order_relaxed), -1.0f, 1.0f) + 1.0f) * 0.7853982f;
    const float volume = volume_.load(std::memory_order_relaxed) * 1.4142136f / 32768.0f;
    const float left = volume * std::cos(angle);
    const float right = volume * std::sin(angle);
    for (int i = 0; i < frames; ++i) {
        if (end - at < 2) {
            running_ = false;
            break;
        }
        const auto a = static_cast<float>(samples_[at % kRoom]);
        const auto b = static_cast<float>(samples_[(at + 1) % kRoom]);
        // Soft at both ends, without a click.
        const float wanted = end - at < 200 ? 0.0f : 1.0f;
        fade_ += (wanted - fade_) * 0.02f;
        const float sample = (a + (b - a) * static_cast<float>(part_)) * fade_;
        out[i * 2] += sample * left;
        out[i * 2 + 1] += sample * right;
        part_ += step;
        while (part_ >= 1.0 && end - at >= 2) {
            part_ -= 1.0;
            ++at;
        }
    }
    read_.store(at, std::memory_order_release);
}

}  // namespace totoyo
