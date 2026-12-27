#include "platform/audio_output.h"

#include "core/log.h"

namespace totoyo {

aaudio_data_callback_result_t AudioOutput::onData(AAudioStream* stream, void* self, void* audio,
                                                  int32_t frames) {
    static_cast<AudioOutput*>(self)->mixer_.render(static_cast<float*>(audio), frames,
                                                   AAudioStream_getSampleRate(stream));
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}

void AudioOutput::onError(AAudioStream*, void* self, aaudio_result_t) {
    // The stream must not be closed on this thread. keepAlive does it.
    static_cast<AudioOutput*>(self)->lost_.store(true);
}

void AudioOutput::start() {
    if (stream_ != nullptr) {
        return;
    }
    lost_.store(false);
    AAudioStreamBuilder* builder = nullptr;
    if (AAudio_createStreamBuilder(&builder) != AAUDIO_OK) {
        LOG_ERROR("No sound: AAudio is missing");
        return;
    }
    AAudioStreamBuilder_setDirection(builder, AAUDIO_DIRECTION_OUTPUT);
    AAudioStreamBuilder_setPerformanceMode(builder, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setSharingMode(builder, AAUDIO_SHARING_MODE_SHARED);
    AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_FLOAT);
    AAudioStreamBuilder_setChannelCount(builder, 2);
    AAudioStreamBuilder_setDataCallback(builder, onData, this);
    AAudioStreamBuilder_setErrorCallback(builder, onError, this);
    aaudio_result_t result = AAudioStreamBuilder_openStream(builder, &stream_);
    AAudioStreamBuilder_delete(builder);
    if (result != AAUDIO_OK) {
        LOG_ERROR("No sound: %s", AAudio_convertResultToText(result));
        stream_ = nullptr;
        return;
    }
    // Two bursts are the usual choice between little delay and no gaps.
    AAudioStream_setBufferSizeInFrames(stream_, AAudioStream_getFramesPerBurst(stream_) * 2);
    result = AAudioStream_requestStart(stream_);
    if (result != AAUDIO_OK) {
        LOG_ERROR("Sound did not start: %s", AAudio_convertResultToText(result));
        stop();
    }
}

void AudioOutput::stop() {
    if (stream_ != nullptr) {
        AAudioStream_requestStop(stream_);
        AAudioStream_close(stream_);
        stream_ = nullptr;
    }
    lost_.store(false);
    retries_ = 0;
}

void AudioOutput::keepAlive() {
    // A broken sound device must not cost time in every frame.
    constexpr int kMostRetries = 20;
    if (lost_.load() && retries_ < kMostRetries) {
        const int tried = retries_ + 1;
        stop();
        start();
        retries_ = tried;
    }
}

}  // namespace totoyo
