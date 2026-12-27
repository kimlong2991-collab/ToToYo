#pragma once

#include <aaudio/AAudio.h>

#include <atomic>

#include "audio/mixer.h"

namespace totoyo {

// Plays the mixer through the phone's speaker or headphones with little delay.
class AudioOutput {
public:
    explicit AudioOutput(Mixer& mixer) : mixer_(mixer) {}
    ~AudioOutput() { stop(); }
    AudioOutput(const AudioOutput&) = delete;
    AudioOutput& operator=(const AudioOutput&) = delete;

    void start();
    // The app is in the background: no sound and no battery use.
    void stop();
    // Call every frame. Opens the output again after headphones were connected or removed.
    void keepAlive();

private:
    static aaudio_data_callback_result_t onData(AAudioStream* stream, void* self, void* audio,
                                                int32_t frames);
    static void onError(AAudioStream* stream, void* self, aaudio_result_t error);

    Mixer& mixer_;
    AAudioStream* stream_ = nullptr;
    std::atomic<bool> lost_{false};
    int retries_ = 0;
};

}  // namespace totoyo
