#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "audio/sounds.h"
#include "audio/voice.h"

namespace totoyo {

// Mixes all sounds into one stereo signal. The game thread calls play, repeat and setVolume, the
// audio thread calls render. They only share a queue without locks, so sound never stutters
// because the game is busy.
class Mixer {
public:
    // Reads content/sounds.bin. Call once, before the first render.
    bool load(const std::vector<uint8_t>& file);
    bool loaded() const { return !samples_.empty(); }

    // side goes from -1 (left) to 1 (right). pitch 1 is the normal speed.
    // clear goes from 0 (dull, like from far away) to 1.
    void play(Sound sound, float volume = 1.0f, float side = 0.0f, float pitch = 1.0f, float clear = 1.0f);
    // Sets how loud a repeating sound is. It starts, changes and ends softly.
    void repeat(Sound sound, float volume, float pitch = 1.0f);
    void setVolume(float volume) { volume_.store(volume, std::memory_order_relaxed); }

    // Other players who speak. Each of them has a line of their own.
    static constexpr std::size_t kSpeakers = 6;
    VoiceLine& speaker(std::size_t i) { return speakers_[i]; }

    // Fills frames of left and right samples from -1 to 1.
    void render(float* out, int frames, int rate);

private:
    struct Clip {
        std::size_t start = 0;
        std::size_t length = 0;
        bool repeats = false;
    };
    struct Order {
        Sound sound = Sound::kClick;
        float volume = 0.0f;
        float side = 0.0f;
        float pitch = 1.0f;
        float clear = 1.0f;
    };
    struct Voice {
        const Clip* clip = nullptr;
        double at = 0.0;
        double speed = 1.0;
        float left = 0.0f;
        float right = 0.0f;
        float clear = 1.0f;  // part of a new sample that gets through
        float held = 0.0f;
    };
    struct Loop {
        double at = 0.0;
        float now = 0.0f;
        float wanted = 0.0f;
        float pitch = 1.0f;
        float wantedPitch = 1.0f;
        float asked = 0.0f;       // game thread only
        float askedPitch = 1.0f;  // game thread only
    };

    void send(const Order& order);
    void receive(double rateStep);
    float sampleAt(const Clip& clip, double at) const;

    static constexpr std::size_t kVoices = 24;
    static constexpr std::size_t kQueue = 128;  // a power of two

    std::vector<int16_t> samples_;
    std::array<Clip, kSoundCount> clips_;
    double clipRate_ = 24000.0;
    std::array<Voice, kVoices> voices_;
    std::array<Loop, kSoundCount> loops_;
    std::array<Order, kQueue> queue_;
    std::atomic<std::size_t> written_{0};
    std::atomic<std::size_t> read_{0};
    std::atomic<float> volume_{1.0f};
    // On the heap: the whole game lives on the small stack of its thread.
    std::unique_ptr<VoiceLine[]> speakers_ = std::make_unique<VoiceLine[]>(kSpeakers);
    std::vector<float> speech_;
    float duck_ = 1.0f;
    float volumeNow_ = 0.0f;
};

}  // namespace totoyo
