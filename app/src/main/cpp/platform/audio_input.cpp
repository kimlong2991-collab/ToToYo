#include "platform/audio_input.h"

#include <dlfcn.h>

#include <algorithm>

#include "audio/voice.h"
#include "core/log.h"

namespace totoyo {
namespace {

// Tells Android that this is speech, so that it takes the sound of the game out of it. Only since Android 9,
// so it is looked up while the game runs.
void useForSpeech(AAudioStreamBuilder* builder) {
    using SetPreset = void (*)(AAudioStreamBuilder*, int32_t);
    constexpr int32_t kVoiceCommunication = 7;  // AAUDIO_INPUT_PRESET_VOICE_COMMUNICATION
    void* library = dlopen("libaaudio.so", RTLD_NOW);
    if (library == nullptr) {
        return;
    }
    if (const auto set = reinterpret_cast<SetPreset>(dlsym(library, "AAudioStreamBuilder_setInputPreset")); set != nullptr) {
        set(builder, kVoiceCommunication);
    }
    dlclose(library);
}

}  // namespace

aaudio_data_callback_result_t AudioInput::onData(AAudioStream*, void* self, void* audio, int32_t frames) {
    auto& input = *static_cast<AudioInput*>(self);
    const auto* from = static_cast<const int16_t*>(audio);
    const std::size_t at = input.written_.load(std::memory_order_relaxed);
    const std::size_t free = kRoom - (at - input.read_.load(std::memory_order_acquire));
    const std::size_t count = std::min(free, static_cast<std::size_t>(frames));
    for (std::size_t i = 0; i < count; ++i) {
        input.samples_[(at + i) % kRoom] = from[i];
    }
    input.written_.store(at + count, std::memory_order_release);
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}

void AudioInput::onError(AAudioStream*, void* self, aaudio_result_t) {
    static_cast<AudioInput*>(self)->lost_.store(true);
}

bool AudioInput::start() {
    if (running()) {
        return true;
    }
    stop();
    AAudioStreamBuilder* builder = nullptr;
    if (AAudio_createStreamBuilder(&builder) != AAUDIO_OK) {
        LOG_ERROR("No microphone: AAudio is missing");
        return false;
    }
    AAudioStreamBuilder_setDirection(builder, AAUDIO_DIRECTION_INPUT);
    AAudioStreamBuilder_setSharingMode(builder, AAUDIO_SHARING_MODE_SHARED);
    AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_I16);
    AAudioStreamBuilder_setChannelCount(builder, 1);
    AAudioStreamBuilder_setSampleRate(builder, kVoiceRate);
    AAudioStreamBuilder_setDataCallback(builder, onData, this);
    AAudioStreamBuilder_setErrorCallback(builder, onError, this);
    useForSpeech(builder);
    aaudio_result_t result = AAudioStreamBuilder_openStream(builder, &stream_);
    if (result != AAUDIO_OK) {
        // Some phones only record at their own rate. The game turns it into the right one.
        AAudioStreamBuilder_setSampleRate(builder, AAUDIO_UNSPECIFIED);
        result = AAudioStreamBuilder_openStream(builder, &stream_);
    }
    AAudioStreamBuilder_delete(builder);
    if (result != AAUDIO_OK) {
        LOG_ERROR("No microphone: %s", AAudio_convertResultToText(result));
        stream_ = nullptr;
        return false;
    }
    rate_ = AAudioStream_getSampleRate(stream_);
    result = AAudioStream_requestStart(stream_);
    if (result != AAUDIO_OK) {
        LOG_ERROR("The microphone did not start: %s", AAudio_convertResultToText(result));
        stop();
        return false;
    }
    return true;
}

void AudioInput::stop() {
    if (stream_ != nullptr) {
        AAudioStream_requestStop(stream_);
        AAudioStream_close(stream_);
        stream_ = nullptr;
    }
    lost_.store(false);
    read_.store(written_.load());
}

void AudioInput::take(std::vector<int16_t>* to) {
    const std::size_t end = written_.load(std::memory_order_acquire);
    std::size_t at = read_.load(std::memory_order_relaxed);
    for (; at != end; ++at) {
        to->push_back(samples_[at % kRoom]);
    }
    read_.store(at, std::memory_order_release);
}

}  // namespace totoyo
