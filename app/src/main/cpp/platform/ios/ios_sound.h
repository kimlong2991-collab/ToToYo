#pragma once

#include <AudioToolbox/AudioToolbox.h>

#include <atomic>
#include <cstdint>
#include <vector>

#include "audio/mixer.h"

namespace totoyo {

// The speaker, and the microphone while voice chat is on. One audio unit does both, so that iOS can take the sound of
// the game out of the recording. Use it on the main thread.
class IosSound {
public:
    explicit IosSound(Mixer& mixer) : mixer_(mixer) {}
    ~IosSound() { stop(); }
    IosSound(const IosSound&) = delete;
    IosSound& operator=(const IosSound&) = delete;

    void start();
    void stop();
    // Starts again after a call or another headset, if that is needed.
    void keepAlive();
    void interrupted() { broken_.store(true); }

    // False if the phone does not open the microphone. The sound goes on in both cases.
    bool openMic();
    void closeMic();
    bool micOpen() const { return mic_ && unit_ != nullptr; }
    void micTake(std::vector<int16_t>* to);

private:
    bool open();
    void close();
    static OSStatus onPlay(void* self, AudioUnitRenderActionFlags* flags, const AudioTimeStamp* time, UInt32 bus, UInt32 frames, AudioBufferList* data);
    static OSStatus onRecord(void* self, AudioUnitRenderActionFlags* flags, const AudioTimeStamp* time, UInt32 bus, UInt32 frames, AudioBufferList* data);

    static constexpr std::size_t kRoom = 32768;  // a power of two
    static constexpr std::size_t kMostFrames = 8192;

    Mixer& mixer_;
    AudioUnit unit_ = nullptr;
    int rate_ = 48000;
    bool wanted_ = false;
    bool mic_ = false;
    int retries_ = 0;
    std::atomic<bool> broken_{false};
    std::vector<int16_t> piece_ = std::vector<int16_t>(kMostFrames);
    std::vector<int16_t> samples_ = std::vector<int16_t>(kRoom);
    std::atomic<std::size_t> written_{0};
    std::atomic<std::size_t> read_{0};
};

}  // namespace totoyo
