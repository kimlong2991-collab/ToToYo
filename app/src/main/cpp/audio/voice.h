#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace totoyo {

// Speech on its way to other phones: 16000 samples in a second, 4 bits for each one (IMA ADPCM), in pieces of
// 60 milliseconds. That is about 8 kilobytes in a second, and nothing at all while nobody speaks.
constexpr int kVoiceRate = 16000;
constexpr std::size_t kVoicePiece = 960;                      // samples in a piece
constexpr std::size_t kVoiceBytes = 3 + kVoicePiece / 2;      // first sample, step, then two samples in each byte

// Turns what the microphone hears into pieces to send.
class VoiceEncoder {
public:
    void reset() { *this = VoiceEncoder(); }
    // Sound from the microphone, one channel. rate: its samples in a second.
    void feed(const int16_t* samples, std::size_t count, int rate);
    // The next piece with speech in it. False: nothing is said, or not enough has come yet.
    bool take(std::string* piece);
    // How loud it is now, 0 to 1, for a picture on the screen.
    float level() const { return level_; }
    bool speaking() const { return hold_ > 0; }

private:
    std::vector<int16_t> waiting_;
    double at_ = 0.0;        // place between two samples of another rate
    float last_ = 0.0f;
    float low_ = 0.0f;       // hum below the voice is taken away
    float before_ = 0.0f;
    float noise_ = 0.006f;   // how loud the room is without speech
    float gain_ = 1.5f;
    float level_ = 0.0f;
    int hold_ = 0;           // pieces that are still sent after the last word
};

void encodeVoice(const int16_t* samples, std::string* to);
// False if it is damaged.
bool decodeVoice(const uint8_t* data, std::size_t size, std::array<int16_t, kVoicePiece>* to);

// What one speaker says, between the game thread that receives it and the audio thread that plays it. It waits
// for a little store of sound first, so that pieces that come late make no holes.
class VoiceLine {
public:
    // Game thread.
    void push(const std::array<int16_t, kVoicePiece>& samples);
    void place(float volume, float side);
    // Seconds of sound that wait.
    float waiting() const;
    // Audio thread: adds to frames of left and right samples.
    void render(float* out, int frames, int rate);

private:
    static constexpr std::size_t kRoom = 16384;  // a power of two, about one second
    static constexpr std::size_t kStart = kVoicePiece * 2;
    static constexpr std::size_t kMost = kVoicePiece * 9;

    std::array<int16_t, kRoom> samples_{};
    std::atomic<std::size_t> written_{0};
    std::atomic<std::size_t> read_{0};
    std::atomic<float> volume_{1.0f};
    std::atomic<float> side_{0.0f};
    bool running_ = false;
    double part_ = 0.0;
    float fade_ = 0.0f;
};

}  // namespace totoyo
