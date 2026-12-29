#pragma once

#include <aaudio/AAudio.h>

#include <atomic>
#include <cstdint>
#include <vector>

namespace totoyo {

// The microphone. It is only open between start() and stop(). Nothing is stored: what is not taken is lost.
class AudioInput {
public:
    AudioInput() = default;
    ~AudioInput() { stop(); }
    AudioInput(const AudioInput&) = delete;
    AudioInput& operator=(const AudioInput&) = delete;

    // The player must have allowed it before. False if the phone does not open it.
    bool start();
    void stop();
    bool running() const { return stream_ != nullptr && !lost_.load(); }
    // Adds what came since the last call.
    void take(std::vector<int16_t>* to);
    int rate() const { return rate_; }

private:
    static aaudio_data_callback_result_t onData(AAudioStream* stream, void* self, void* audio, int32_t frames);
    static void onError(AAudioStream* stream, void* self, aaudio_result_t error);

    static constexpr std::size_t kRoom = 32768;  // a power of two

    AAudioStream* stream_ = nullptr;
    int rate_ = 0;
    std::atomic<bool> lost_{false};
    std::vector<int16_t> samples_ = std::vector<int16_t>(kRoom);
    std::atomic<std::size_t> written_{0};
    std::atomic<std::size_t> read_{0};
};

}  // namespace totoyo
