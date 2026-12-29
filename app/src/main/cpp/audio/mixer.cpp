#include "audio/mixer.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace totoyo {

bool Mixer::load(const std::vector<uint8_t>& file) {
    samples_.clear();
    const auto number = [&file](std::size_t at) {
        uint32_t value = 0;
        std::memcpy(&value, file.data() + at, sizeof(value));
        return value;
    };
    constexpr std::size_t kHead = 12;
    if (file.size() < kHead || std::memcmp(file.data(), "TSND", 4) != 0 || number(4) < 8000 || number(4) > 96000 || number(8) < 1 || number(8) > 1000) {
        return false;
    }
    // The file comes from the server and can be newer or older than the app. New sounds are always added at
    // the end, so the ones that both know fit together, and a missing one stays silent.
    const std::size_t count = number(8);
    const std::size_t table = kHead + count * 8;
    if (file.size() < table) {
        return false;
    }
    clips_ = {};
    clipRate_ = number(4);
    std::size_t total = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const std::size_t length = number(kHead + i * 8);
        if (length < 2 || length > file.size()) {
            return false;
        }
        if (i < kSoundCount) {
            clips_[i] = {total, length, number(kHead + i * 8 + 4) != 0};
        }
        total += length;
    }
    if (file.size() != table + total * sizeof(int16_t)) {
        return false;
    }
    samples_.resize(total);
    std::memcpy(samples_.data(), file.data() + table, total * sizeof(int16_t));
    return true;
}

void Mixer::send(const Order& order) {
    const std::size_t at = written_.load(std::memory_order_relaxed);
    // When nobody listens, for example without a sound device, the queue stays full.
    if (!loaded() || at - read_.load(std::memory_order_acquire) >= kQueue) {
        return;
    }
    queue_[at % kQueue] = order;
    written_.store(at + 1, std::memory_order_release);
}

void Mixer::play(Sound sound, float volume, float side, float pitch, float clear) {
    if (volume > 0.004f && clips_[static_cast<std::size_t>(sound)].length > 0 && !clips_[static_cast<std::size_t>(sound)].repeats) {
        send({sound, volume, side, pitch, std::clamp(clear, 0.0f, 1.0f)});
    }
}

void Mixer::repeat(Sound sound, float volume, float pitch) {
    const auto id = static_cast<std::size_t>(sound);
    // Small changes are not worth a message.
    if (clips_[id].repeats && (std::fabs(volume - loops_[id].asked) > 0.02f ||
                               (volume <= 0.0f && loops_[id].asked > 0.0f) ||
                               std::fabs(pitch - loops_[id].askedPitch) > 0.015f)) {
        loops_[id].asked = volume;
        loops_[id].askedPitch = pitch;
        send({sound, volume, 0.0f, pitch});
    }
}

void Mixer::receive(double rateStep) {
    std::size_t at = read_.load(std::memory_order_relaxed);
    const std::size_t end = written_.load(std::memory_order_acquire);
    for (; at != end; ++at) {
        const Order& order = queue_[at % kQueue];
        const auto id = static_cast<std::size_t>(order.sound);
        const Clip& clip = clips_[id];
        if (clip.repeats) {
            loops_[id].wanted = order.volume;
            loops_[id].wantedPitch = order.pitch;
            continue;
        }
        // A free voice, or else the one that is closest to its end. A loud one counts more than a quiet one.
        Voice* best = &voices_[0];
        double leastLeft = 1e18;
        for (Voice& voice : voices_) {
            const double left =
                voice.clip == nullptr ? -1.0 : (static_cast<double>(voice.clip->length) - voice.at) * static_cast<double>(0.05f + voice.left + voice.right);
            if (left < leastLeft) {
                leastLeft = left;
                best = &voice;
            }
        }
        best->clip = &clip;
        best->at = 0.0;
        best->speed = rateStep * order.pitch;
        // Air swallows the high tones on a long way.
        const float cut = 700.0f * std::pow(17.0f, order.clear);
        best->clear = order.clear > 0.97f ? 1.0f : 1.0f - std::exp(-6.2831853f * cut * static_cast<float>(rateStep) / static_cast<float>(clipRate_));
        best->held = 0.0f;
        // Both sides together stay equally loud wherever the sound comes from.
        const float angle = (std::clamp(order.side, -1.0f, 1.0f) + 1.0f) * 0.7853982f;
        best->left = order.volume * std::cos(angle) * 1.4142136f;
        best->right = order.volume * std::sin(angle) * 1.4142136f;
    }
    read_.store(at, std::memory_order_release);
}

float Mixer::sampleAt(const Clip& clip, double at) const {
    const auto whole = static_cast<std::size_t>(at);
    const auto part = static_cast<float>(at - static_cast<double>(whole));
    std::size_t next = whole + 1;
    if (next >= clip.length) {
        next = clip.repeats ? 0 : whole;
    }
    const float a = samples_[clip.start + whole];
    const float b = samples_[clip.start + next];
    return (a + (b - a) * part) / 32768.0f;
}

void Mixer::render(float* out, int frames, int rate) {
    std::fill(out, out + frames * 2, 0.0f);
    if (rate <= 0) {
        return;
    }
    const double rateStep = clipRate_ / rate;
    receive(rateStep);
    for (Voice& voice : voices_) {
        for (int i = 0; i < frames && voice.clip != nullptr; ++i) {
            voice.held += (sampleAt(*voice.clip, voice.at) - voice.held) * voice.clear;
            const float sample = voice.held;
            out[i * 2] += sample * voice.left;
            out[i * 2 + 1] += sample * voice.right;
            voice.at += voice.speed;
            if (voice.at >= static_cast<double>(voice.clip->length)) {
                voice.clip = nullptr;
            }
        }
    }
    // About a sixth of a second to follow a change.
    const float ease = 1.0f - std::exp(-6.0f / static_cast<float>(rate));
    for (std::size_t id = 0; id < kSoundCount; ++id) {
        Loop& loop = loops_[id];
        if (loop.now < 0.0005f && loop.wanted <= 0.0f) {
            loop.now = 0.0f;
            loop.at = 0.0;  // it begins at its beginning, so a dance and its music fit together
            continue;
        }
        const Clip& clip = clips_[id];
        if (clip.length < 2 || clip.start + clip.length > samples_.size()) {
            continue;  // the file of the phone is older than the app
        }
        for (int i = 0; i < frames; ++i) {
            loop.now += (loop.wanted - loop.now) * ease;
            loop.pitch += (loop.wantedPitch - loop.pitch) * ease * 2.0f;
            const float sample = sampleAt(clip, loop.at) * loop.now;
            out[i * 2] += sample;
            out[i * 2 + 1] += sample;
            loop.at += rateStep * loop.pitch;
            if (loop.at >= static_cast<double>(clip.length)) {
                loop.at -= static_cast<double>(clip.length);
            }
        }
    }
    // Speech comes on top, and the game gets a little quieter below it.
    speech_.assign(static_cast<std::size_t>(frames) * 2, 0.0f);
    bool anybody = false;
    for (std::size_t i = 0; i < kSpeakers; ++i) {
        speakers_[i].render(speech_.data(), frames, rate);
    }
    for (const float s : speech_) {
        anybody = anybody || std::fabs(s) > 0.01f;
    }
    const float calm = 1.0f - std::exp(-(anybody ? 9.0f : 2.0f) / static_cast<float>(rate));
    for (int i = 0; i < frames; ++i) {
        duck_ += ((anybody ? 0.62f : 1.0f) - duck_) * calm;
        for (int side = 0; side < 2; ++side) {
            const auto at = static_cast<std::size_t>(i * 2 + side);
            out[at] = out[at] * duck_ + speech_[at];
        }
    }
    const float wanted = volume_.load(std::memory_order_relaxed);
    const float quick = 1.0f - std::exp(-60.0f / static_cast<float>(rate));
    for (int i = 0; i < frames; ++i) {
        volumeNow_ += (wanted - volumeNow_) * quick;
        for (int side = 0; side < 2; ++side) {
            float& sample = out[i * 2 + side];
            // Bends loud moments softly instead of cutting them off.
            const float x = sample * volumeNow_ * 0.8f;
            sample = x / std::sqrt(1.0f + 0.65f * x * x);
            sample = std::clamp(sample, -1.0f, 1.0f);
        }
    }
}

}  // namespace totoyo
